"""Trainer Team Editor for pokeemerald-expansion.

Edits the trainer .party files in src/data/ (the same files the game's build reads),
so changes show up in the ROM after the next `make`.
"""

import json
import os
import queue
import re
import shutil
import socket
import subprocess
import sys
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

import party_model as pm

APP_NAME = "Trainer Team Editor"
PARTY_FILES = ["trainers.party", "trainers_frlg.party", "battle_partners.party", "debug_trainers.party"]
GENDERS = ["", "M", "F"]
TRAINER_GENDERS = ["Male", "Female"]


# ---------------------------------------------------------------------------
# Porymap link.
#
# Porymap runs its "Goto Line Command" (Options > Edit Preferences) when you click the button next
# to an event's Script box. Setting that command to `TrainerEditor.exe --script %F %L` makes the
# button open the trainer that script battles; scripts without a trainer battle open in a text
# editor instead. If the editor is already open, the new copy hands the trainer to it and exits.
# ---------------------------------------------------------------------------

LINK_PORT = 47613
TRAINER_BATTLE_RE = re.compile(r"^\s*trainerbattle\w*\s+(?:\w+,\s*)?(TRAINER_\w+)")  # Lavaridge Gym puts a local ID first.
LABEL_RE = re.compile(r"^[A-Za-z_]\w*::?\s*$")


def parse_script_args(argv):
    """`--script FILE LINE` -> (file, line), or None when not started from Porymap."""
    if "--script" not in argv:
        return None
    rest = [a.strip('"') for a in argv[argv.index("--script") + 1:]]
    if not rest:
        return None
    line = int(rest[1]) if len(rest) > 1 and rest[1].isdigit() else 0
    return os.path.normpath(rest[0]), line


def trainer_in_script(path, line):
    """The first trainer battled by the script starting at `line` (1-based) of `path`, or None."""
    if line <= 0:
        return None
    try:
        with open(path, encoding="utf-8", errors="replace") as f:
            lines = f.readlines()
    except OSError:
        return None
    start = line - 1
    for i in range(start, min(len(lines), start + 300)):
        if i > start and LABEL_RE.match(lines[i]):
            break  # Reached the next script.
        m = TRAINER_BATTLE_RE.match(lines[i])
        if m:
            return m.group(1)
    return None


def open_in_text_editor(path, line):
    """What Porymap's button would normally do: open the script in a text editor."""
    code = shutil.which("code")
    try:
        if code:
            subprocess.Popen([code, "-g", f"{path}:{max(line, 1)}"], creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        else:
            subprocess.Popen(["notepad.exe", path])
    except OSError as e:
        root = tk.Tk()
        root.withdraw()
        messagebox.showerror(APP_NAME, f"Couldn't open {path} in a text editor:\n{e}")
        root.destroy()


def send_to_running_editor(trainer):
    """Ask an already open editor to show `trainer`. True if one did."""
    try:
        with socket.create_connection(("127.0.0.1", LINK_PORT), timeout=1) as s:
            s.sendall(trainer.encode() + b"\n")
            return s.recv(16).startswith(b"ok")
    except OSError:
        return False


# ---------------------------------------------------------------------------
# Settings and project discovery.
# ---------------------------------------------------------------------------


def config_path():
    base = os.environ.get("APPDATA") or os.path.join(os.path.expanduser("~"), ".config")
    return os.path.join(base, "PokeTrainerEditor", "settings.json")


def load_settings():
    try:
        with open(config_path(), encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError):
        return {}


def save_settings(settings):
    try:
        os.makedirs(os.path.dirname(config_path()), exist_ok=True)
        with open(config_path(), "w", encoding="utf-8") as f:
            json.dump(settings, f, indent=2)
    except OSError:
        pass


def is_project(path):
    return bool(path) and os.path.isfile(os.path.join(path, "src", "data", "trainers.party"))


def find_project():
    """Look for the project next to (or above) the program, then in the saved settings."""
    starts = [os.path.dirname(os.path.abspath(sys.executable if getattr(sys, "frozen", False) else __file__)), os.getcwd()]
    for start in starts:
        d = start
        for _ in range(6):
            if is_project(d):
                return d
            parent = os.path.dirname(d)
            if parent == d:
                break
            d = parent
    saved = load_settings().get("project")
    return saved if is_project(saved) else None


def wsl_location(path):
    r"""\\wsl.localhost\Ubuntu\home\x -> ("Ubuntu", "/home/x"); None if not a WSL path."""
    m = re.match(r"^\\\\wsl(?:\.localhost|\$)\\([^\\]+)(\\.*)?$", path, re.I)
    if not m:
        return None
    return m.group(1), (m.group(2) or "\\").replace("\\", "/")


# ---------------------------------------------------------------------------
# Widgets.
# ---------------------------------------------------------------------------


class SearchCombo(ttk.Combobox):
    """Combobox whose dropdown narrows to entries containing what you've typed."""

    def __init__(self, master, values=(), **kw):
        super().__init__(master, **kw)
        self.all_values = list(values)
        self["values"] = self.all_values
        self.bind("<KeyRelease>", self._on_key)

    def set_values(self, values):
        self.all_values = list(values)
        self["values"] = self.all_values

    def _on_key(self, event):
        if event.keysym in ("Up", "Down", "Return", "Escape", "Tab", "ISO_Left_Tab"):
            return
        text = self.get().lower()
        self["values"] = [v for v in self.all_values if text in v.lower()] if text else self.all_values


def labeled(parent, text, row, col, widget, colspan=1, sticky="we"):
    ttk.Label(parent, text=text).grid(row=row, column=col, sticky="w", padx=(6, 2), pady=2)
    widget.grid(row=row, column=col + 1, columnspan=colspan, sticky=sticky, padx=(0, 6), pady=2)
    return widget


# ---------------------------------------------------------------------------
# Main window.
# ---------------------------------------------------------------------------


class App(tk.Tk):
    def __init__(self, trainer=None):
        super().__init__()
        self.title(APP_NAME)
        self.geometry("1180x760")
        self.minsize(980, 640)
        self.protocol("WM_DELETE_WINDOW", self.on_close)
        self.root_dir = None
        self.gd = None
        self.party = None
        self.party_name = PARTY_FILES[0]
        self.trainer = None  # Trainer being edited.
        self.mon_index = None  # Index of the Pokemon being edited.
        self.loading = False  # True while filling widgets, so traces don't write back.
        self.new_ids = []  # New trainers to register in the opponents header on save.
        self.visible_ids = []
        self.build_proc = None
        self.pending_trainer = trainer  # Trainer to show once a project is loaded (from Porymap).

        self._build_menu()
        self._build_ui()
        self.bind_all("<Control-s>", lambda e: self.save())
        self.bind_all("<Control-f>", lambda e: self.search_entry.focus_set())
        self.start_link_server()

        root = find_project()
        if root:
            self.after(50, lambda: self.open_project(root))
        else:
            self.after(50, self.choose_project)

    # ---- Layout -----------------------------------------------------------

    def _build_menu(self):
        mb = tk.Menu(self)
        fm = tk.Menu(mb, tearoff=False)
        fm.add_command(label="Open project folder…", command=self.choose_project)
        fm.add_command(label="Reload from disk", command=self.reload)
        fm.add_separator()
        fm.add_command(label="Save", accelerator="Ctrl+S", command=self.save)
        fm.add_command(label="Build ROM (make)", command=self.build)
        fm.add_separator()
        fm.add_command(label="Exit", command=self.on_close)
        mb.add_cascade(label="File", menu=fm)
        hm = tk.Menu(mb, tearoff=False)
        hm.add_command(label="How it works", command=self.show_help)
        hm.add_command(label="Connect to Porymap…", command=self.show_porymap_help)
        mb.add_cascade(label="Help", menu=hm)
        self.config(menu=mb)

    def _build_ui(self):
        top = ttk.Frame(self, padding=(6, 6, 6, 0))
        top.pack(fill="x")
        ttk.Label(top, text="File:").pack(side="left")
        self.file_combo = ttk.Combobox(top, values=PARTY_FILES, state="readonly", width=24)
        self.file_combo.set(self.party_name)
        self.file_combo.bind("<<ComboboxSelected>>", self.on_file_change)
        self.file_combo.pack(side="left", padx=4)
        ttk.Button(top, text="Save", command=self.save).pack(side="left", padx=4)
        ttk.Button(top, text="Build ROM", command=self.build).pack(side="left", padx=4)
        self.project_label = ttk.Label(top, text="", foreground="#666")
        self.project_label.pack(side="left", padx=10)

        pane = ttk.PanedWindow(self, orient="horizontal")
        pane.pack(fill="both", expand=True, padx=6, pady=6)

        # Trainer list.
        left = ttk.Frame(pane)
        pane.add(left, weight=1)
        sf = ttk.Frame(left)
        sf.pack(fill="x")
        ttk.Label(sf, text="Search:").pack(side="left")
        self.search_var = tk.StringVar()
        self.search_var.trace_add("write", lambda *a: self.refresh_list())
        self.search_entry = ttk.Entry(sf, textvariable=self.search_var)
        self.search_entry.pack(side="left", fill="x", expand=True, padx=4)
        self.search_mons = tk.BooleanVar(value=False)
        ttk.Checkbutton(left, text="Also search Pokémon and moves", variable=self.search_mons,
                        command=self.refresh_list).pack(anchor="w")
        lf = ttk.Frame(left)
        lf.pack(fill="both", expand=True)
        self.trainer_list = tk.Listbox(lf, activestyle="dotbox", exportselection=False, font=("Consolas", 10))
        sb = ttk.Scrollbar(lf, command=self.trainer_list.yview)
        self.trainer_list.config(yscrollcommand=sb.set)
        self.trainer_list.pack(side="left", fill="both", expand=True)
        sb.pack(side="right", fill="y")
        self.trainer_list.bind("<<ListboxSelect>>", self.on_trainer_select)
        bf = ttk.Frame(left)
        bf.pack(fill="x", pady=(4, 0))
        ttk.Button(bf, text="New trainer…", command=lambda: self.new_trainer(copy=False)).pack(side="left")
        ttk.Button(bf, text="Duplicate…", command=lambda: self.new_trainer(copy=True)).pack(side="left", padx=4)
        self.count_label = ttk.Label(left, text="", foreground="#666")
        self.count_label.pack(anchor="w")

        # Editor.
        right = ttk.Frame(pane)
        pane.add(right, weight=3)
        self.title_label = ttk.Label(right, text="", font=("Segoe UI", 12, "bold"))
        self.title_label.pack(anchor="w")
        self.nb = ttk.Notebook(right)
        self.nb.pack(fill="both", expand=True)
        self.nb.bind("<<NotebookTabChanged>>", self.on_tab_change)
        self.tab_trainer = ttk.Frame(self.nb, padding=6)
        self.tab_party = ttk.Frame(self.nb, padding=6)
        self.tab_raw = ttk.Frame(self.nb, padding=6)
        self.nb.add(self.tab_party, text="Party")
        self.nb.add(self.tab_trainer, text="Trainer info")
        self.nb.add(self.tab_raw, text="Text")
        self._build_trainer_tab()
        self._build_party_tab()
        self._build_raw_tab()

        self.status = ttk.Label(self, text="", relief="sunken", anchor="w", padding=(6, 2))
        self.status.pack(fill="x", side="bottom")

    def _build_trainer_tab(self):
        f = self.tab_trainer
        f.columnconfigure(1, weight=1)
        self.tv = {k: tk.StringVar() for k in ("Name", "Class", "Pic", "Gender", "Music", "Mugshot")}
        labeled(f, "Name", 0, 0, ttk.Entry(f, textvariable=self.tv["Name"], width=20), sticky="w")
        self.class_combo = labeled(f, "Class", 1, 0, SearchCombo(f, textvariable=self.tv["Class"], width=30), sticky="w")
        self.pic_combo = labeled(f, "Picture", 2, 0, SearchCombo(f, textvariable=self.tv["Pic"], width=30), sticky="w")
        labeled(f, "Gender", 3, 0, ttk.Combobox(f, textvariable=self.tv["Gender"], values=TRAINER_GENDERS, width=12), sticky="w")
        self.music_combo = labeled(f, "Music", 4, 0, SearchCombo(f, textvariable=self.tv["Music"], width=30), sticky="w")
        self.double_var = tk.BooleanVar()
        ttk.Checkbutton(f, text="Double battle", variable=self.double_var, command=self.commit_trainer).grid(
            row=5, column=1, sticky="w", pady=2)
        self.mugshot_combo = labeled(f, "Mugshot", 6, 0, ttk.Combobox(f, textvariable=self.tv["Mugshot"], width=12), sticky="w")

        ttk.Label(f, text="Items (used in battle)").grid(row=7, column=0, sticky="nw", padx=6, pady=(8, 2))
        itf = ttk.Frame(f)
        itf.grid(row=7, column=1, sticky="w", pady=(8, 2))
        self.item_vars = [tk.StringVar() for _ in range(4)]
        self.item_combos = []
        for i, v in enumerate(self.item_vars):
            c = SearchCombo(itf, textvariable=v, width=22)
            c.grid(row=i // 2, column=i % 2, padx=(0, 6), pady=2)
            self.item_combos.append(c)
            v.trace_add("write", lambda *a: self.commit_trainer())

        ttk.Label(f, text="AI").grid(row=8, column=0, sticky="nw", padx=6, pady=(8, 2))
        aif = ttk.Frame(f)
        aif.grid(row=8, column=1, sticky="nsew", pady=(8, 2))
        f.rowconfigure(8, weight=1)
        self.ai_list = tk.Listbox(aif, selectmode="multiple", exportselection=False, height=10)
        asb = ttk.Scrollbar(aif, command=self.ai_list.yview)
        self.ai_list.config(yscrollcommand=asb.set)
        self.ai_list.pack(side="left", fill="both", expand=True)
        asb.pack(side="left", fill="y")
        self.ai_list.bind("<<ListboxSelect>>", lambda e: self.commit_trainer())
        ttk.Label(aif, text="Click to toggle flags.\n'Basic Trainer' is the\nusual choice.",
                  foreground="#666", justify="left").pack(side="left", anchor="n", padx=8)

        self.extra_trainer = tk.Text(f, height=3, width=50, font=("Consolas", 9))
        ttk.Label(f, text="Other lines").grid(row=9, column=0, sticky="nw", padx=6, pady=(8, 2))
        self.extra_trainer.grid(row=9, column=1, sticky="we", pady=(8, 2))
        self.extra_trainer.bind("<KeyRelease>", lambda e: self.commit_trainer())
        for v in self.tv.values():
            v.trace_add("write", lambda *a: self.commit_trainer())

    def _build_party_tab(self):
        f = self.tab_party
        f.columnconfigure(1, weight=1)
        f.rowconfigure(0, weight=1)
        lf = ttk.Frame(f)
        lf.grid(row=0, column=0, sticky="ns", padx=(0, 8))
        self.mon_list = tk.Listbox(lf, exportselection=False, width=26, height=8, font=("Consolas", 10))
        self.mon_list.pack(fill="y", expand=True)
        self.mon_list.bind("<<ListboxSelect>>", self.on_mon_select)
        bf = ttk.Frame(lf)
        bf.pack(fill="x", pady=4)
        ttk.Button(bf, text="Add", width=7, command=self.add_mon).grid(row=0, column=0, padx=1, pady=1)
        ttk.Button(bf, text="Copy", width=7, command=self.copy_mon).grid(row=0, column=1, padx=1, pady=1)
        ttk.Button(bf, text="Remove", width=7, command=self.remove_mon).grid(row=0, column=2, padx=1, pady=1)
        ttk.Button(bf, text="▲ Up", width=7, command=lambda: self.move_mon(-1)).grid(row=1, column=0, padx=1, pady=1)
        ttk.Button(bf, text="▼ Down", width=7, command=lambda: self.move_mon(1)).grid(row=1, column=1, padx=1, pady=1)
        self.info_label = ttk.Label(lf, text="", justify="left", wraplength=210, foreground="#333")
        self.info_label.pack(fill="x", pady=(10, 0))

        self.mon_frame = ed = ttk.Frame(f)
        ed.grid(row=0, column=1, sticky="nsew")
        ed.columnconfigure(1, weight=1)
        ed.columnconfigure(3, weight=1)
        self.mv = {k: tk.StringVar() for k in ("species", "nickname", "gender", "item", "Level", "Nature",
                                                "Ball", "Happiness", "Ability")}
        self.species_combo = labeled(ed, "Species", 0, 0, SearchCombo(ed, textvariable=self.mv["species"], width=24))
        labeled(ed, "Level", 0, 2, ttk.Spinbox(ed, from_=1, to=100, textvariable=self.mv["Level"], width=6), sticky="w")
        self.item_combo = labeled(ed, "Held item", 1, 0, SearchCombo(ed, textvariable=self.mv["item"], width=24))
        labeled(ed, "Gender", 1, 2, ttk.Combobox(ed, textvariable=self.mv["gender"], values=["", "M", "F"],
                                                 width=5, state="readonly"), sticky="w")
        labeled(ed, "Nickname", 2, 0, ttk.Entry(ed, textvariable=self.mv["nickname"], width=24))
        self.nature_combo = labeled(ed, "Nature", 2, 2, ttk.Combobox(ed, textvariable=self.mv["Nature"], width=12), sticky="w")
        self.ball_combo = labeled(ed, "Ball", 3, 0, ttk.Combobox(ed, textvariable=self.mv["Ball"], width=24))
        labeled(ed, "Happiness", 3, 2, ttk.Spinbox(ed, from_=0, to=255, textvariable=self.mv["Happiness"], width=6), sticky="w")
        self.shiny_var = tk.BooleanVar()
        ttk.Checkbutton(ed, text="Shiny", variable=self.shiny_var, command=self.commit_mon).grid(
            row=4, column=1, sticky="w", pady=2)
        self.ability_combo = labeled(ed, "Ability", 4, 2, SearchCombo(ed, textvariable=self.mv["Ability"], width=16), sticky="w")

        # Moves.
        mf = ttk.LabelFrame(ed, text="Moves (leave all empty to use the last 4 level-up moves)", padding=6)
        mf.grid(row=5, column=0, columnspan=4, sticky="we", pady=(10, 4), padx=4)
        mf.columnconfigure(1, weight=1)
        mf.columnconfigure(3, weight=1)
        self.move_vars = [tk.StringVar() for _ in range(4)]
        self.move_combos = []
        for i, v in enumerate(self.move_vars):
            c = SearchCombo(mf, textvariable=v, width=24)
            labeled(mf, f"Move {i + 1}", i // 2, (i % 2) * 2, c)
            self.move_combos.append(c)
            v.trace_add("write", lambda *a: self.commit_mon())
        mbf = ttk.Frame(mf)
        mbf.grid(row=2, column=0, columnspan=4, sticky="w", pady=(4, 0))
        self.learnable_only = tk.BooleanVar(value=True)
        ttk.Checkbutton(mbf, text="Only list moves this species can learn", variable=self.learnable_only,
                        command=self.update_move_choices).pack(side="left")
        ttk.Button(mbf, text="Fill with level-up moves", command=self.fill_levelup_moves).pack(side="left", padx=10)
        ttk.Button(mbf, text="Clear moves", command=self.clear_moves).pack(side="left")

        # IVs / EVs.
        sf = ttk.LabelFrame(ed, text=f"IVs (0-{pm.MAX_IV}) and EVs (0-{pm.MAX_EV} each, {pm.MAX_TOTAL_EVS} total)", padding=6)
        sf.grid(row=6, column=0, columnspan=4, sticky="we", pady=4, padx=4)
        self.iv_vars, self.ev_vars = {}, {}
        ttk.Label(sf, text="IV").grid(row=1, column=0, sticky="e", padx=4)
        ttk.Label(sf, text="EV").grid(row=2, column=0, sticky="e", padx=4)
        for c, s in enumerate(pm.STATS, 1):
            ttk.Label(sf, text=s).grid(row=0, column=c)
            self.iv_vars[s] = tk.StringVar()
            self.ev_vars[s] = tk.StringVar()
            ttk.Spinbox(sf, from_=0, to=pm.MAX_IV, width=5, textvariable=self.iv_vars[s]).grid(row=1, column=c, padx=2, pady=1)
            ttk.Spinbox(sf, from_=0, to=pm.MAX_EV, width=5, increment=4, textvariable=self.ev_vars[s]).grid(row=2, column=c, padx=2, pady=1)
            self.iv_vars[s].trace_add("write", lambda *a: self.commit_mon())
            self.ev_vars[s].trace_add("write", lambda *a: self.commit_mon())
        qf = ttk.Frame(sf)
        qf.grid(row=1, column=7, rowspan=2, padx=(12, 0))
        ttk.Button(qf, text=f"IVs all {pm.MAX_IV}", command=lambda: self.set_all_ivs(pm.MAX_IV)).pack(fill="x")
        ttk.Button(qf, text="IVs all 0", command=lambda: self.set_all_ivs(0)).pack(fill="x", pady=2)
        self.ev_total_label = ttk.Label(sf, text="")
        self.ev_total_label.grid(row=3, column=0, columnspan=7, sticky="w", padx=4, pady=(4, 0))

        ttk.Label(ed, text="Other lines").grid(row=7, column=0, sticky="nw", padx=6, pady=(6, 2))
        self.extra_mon = tk.Text(ed, height=3, width=40, font=("Consolas", 9))
        self.extra_mon.grid(row=7, column=1, columnspan=3, sticky="we", pady=(6, 2), padx=(0, 6))
        self.extra_mon.bind("<KeyRelease>", lambda e: self.commit_mon())

        for k, v in self.mv.items():
            v.trace_add("write", lambda *a, k=k: self.on_mon_var(k))

    def _build_raw_tab(self):
        f = self.tab_raw
        ttk.Label(f, text="The trainer exactly as it will be written to the file. You can edit it here and press Apply.",
                  foreground="#666").pack(anchor="w")
        self.raw_text = tk.Text(f, font=("Consolas", 10), undo=True, wrap="none")
        self.raw_text.pack(fill="both", expand=True, pady=4)
        bf = ttk.Frame(f)
        bf.pack(fill="x")
        ttk.Button(bf, text="Apply text", command=self.apply_raw).pack(side="left")
        ttk.Button(bf, text="Discard text changes", command=self.refresh_raw).pack(side="left", padx=6)

    # ---- Project loading ----------------------------------------------------

    def choose_project(self):
        d = filedialog.askdirectory(title="Choose your pokeemerald-expansion folder")
        if not d:
            if not self.root_dir:
                self.set_status("No project open. Use File > Open project folder…")
            return
        d = os.path.normpath(d)
        if not is_project(d):
            messagebox.showerror(APP_NAME, "That folder doesn't contain src/data/trainers.party.\n"
                                           "Pick the top folder of the project.")
            return
        self.open_project(d)

    def open_project(self, root):
        if not self.confirm_discard():
            return
        self.set_status("Loading game data…")
        self.update_idletasks()
        try:
            self.gd = pm.GameData(root)
        except Exception as e:  # Show any problem rather than crash.
            messagebox.showerror(APP_NAME, f"Couldn't read the project's game data:\n{e}")
            return
        self.root_dir = root
        settings = load_settings()
        settings["project"] = root
        save_settings(settings)
        self.project_label.config(text=root)
        gd = self.gd
        self.species_display = sorted(set(gd.species_names.values()), key=str.lower)
        self.move_display_all = sorted(gd.move_names.values(), key=str.lower)
        self.item_display = [""] + sorted(gd.item_names.values(), key=str.lower)
        self.ability_display = [""] + sorted(gd.ability_names.values(), key=str.lower)
        self.species_combo.set_values(self.species_display)
        self.item_combo.set_values(self.item_display)
        self.ability_combo.set_values(self.ability_display)
        for c in self.item_combos:
            c.set_values(self.item_display)
        self.class_combo.set_values([pm.title_from_constant(c, "TRAINER_CLASS") for c in gd.classes])
        self.pic_combo.set_values([pm.title_from_constant(c, "TRAINER_PIC") for c in gd.pics])
        self.music_combo.set_values([pm.title_from_constant(c, "TRAINER_ENCOUNTER_MUSIC") for c in gd.music])
        self.mugshot_combo["values"] = [""] + [pm.title_from_constant(c, "MUGSHOT_COLOR") for c in gd.mugshots]
        self.nature_combo["values"] = [""] + [pm.title_from_constant(c, "NATURE") for c in gd.natures]
        self.ball_combo["values"] = [""] + [pm.title_from_constant(c, "BALL") for c in gd.balls]
        self.ai_names = [pm.title_from_constant(c, "AI_FLAG") for c in gd.ai_flags]
        self.ai_list.delete(0, "end")
        for n in self.ai_names:
            self.ai_list.insert("end", n)
        self.load_party(self.party_name)

    def load_party(self, name):
        path = os.path.join(self.root_dir, "src", "data", name)
        if not os.path.isfile(path):
            messagebox.showerror(APP_NAME, f"{path} doesn't exist.")
            return
        self.party = pm.PartyFile(path)
        self.party_name = name
        self.file_combo.set(name)
        self.new_ids = []
        self.trainer = None
        self.mon_index = None
        self.refresh_list()
        if self.visible_ids:
            self.select_trainer(self.visible_ids[0])
        self.set_status(f"Loaded {len(self.party.trainers)} trainers from {name}.")
        if self.pending_trainer:
            tid, self.pending_trainer = self.pending_trainer, None
            self.after_idle(lambda: self.jump_to_trainer(tid))

    # ---- Porymap link ---------------------------------------------------------

    def start_link_server(self):
        self.link_queue = queue.Queue()
        srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        try:
            srv.bind(("127.0.0.1", LINK_PORT))
            srv.listen()
        except OSError:
            srv.close()
            return  # Another copy of the editor is already listening.

        def serve():
            while True:
                conn, _ = srv.accept()
                with conn:
                    try:
                        conn.settimeout(2)
                        data = conn.recv(256).decode("ascii", "replace").strip()
                        if re.fullmatch(r"TRAINER_\w+", data):
                            self.link_queue.put(data)
                            conn.sendall(b"ok")
                    except OSError:
                        pass

        threading.Thread(target=serve, daemon=True).start()
        self.after(200, self.poll_link)

    def poll_link(self):
        try:
            while True:
                self.jump_to_trainer(self.link_queue.get_nowait())
        except queue.Empty:
            pass
        self.after(200, self.poll_link)

    def party_file_ids(self, name):
        try:
            with open(os.path.join(self.root_dir, "src", "data", name), encoding="utf-8") as f:
                return set(re.findall(r"^=== (\S+) ===", f.read(), re.M))
        except OSError:
            return set()

    def jump_to_trainer(self, tid):
        """Bring the window forward and show trainer `tid`, switching .party file if needed."""
        self.deiconify()
        self.lift()
        self.attributes("-topmost", True)
        self.after(300, lambda: self.attributes("-topmost", False))
        self.focus_force()
        if not self.party:
            self.pending_trainer = tid
            return
        if not self.find_trainer(tid):
            name = next((n for n in PARTY_FILES if n != self.party_name and tid in self.party_file_ids(n)), None)
            if not name:
                messagebox.showinfo(APP_NAME, f"{tid} isn't in any of the .party files.")
                return
            if not self.confirm_discard():
                return
            self.party = None
            self.load_party(name)
        if self.search_var.get():
            self.search_var.set("")
        self.select_trainer(tid)
        self.set_status(f"Opened {tid} from Porymap.")

    def show_porymap_help(self):
        if getattr(sys, "frozen", False):
            cmd = f'"{sys.executable}" --script %F %L'
        else:
            cmd = f'"{sys.executable}" "{os.path.abspath(__file__)}" --script %F %L'
        self.clipboard_clear()
        self.clipboard_append(cmd)
        messagebox.showinfo(
            APP_NAME,
            "To open trainers from Porymap:\n\n"
            "1. In Porymap, open Options > Edit Preferences.\n"
            "2. Paste this into \"Goto Line Command\" (it's already copied):\n\n"
            f"{cmd}\n\n"
            "3. Click a trainer NPC on a map and press the button next to its Script box. "
            "This editor opens (or comes to the front) on that NPC's trainer.\n\n"
            "Scripts without a trainer battle still open in a text editor "
            "(VS Code if it's installed, otherwise Notepad).",
        )

    def reload(self):
        if self.root_dir and self.confirm_discard():
            self.party = None
            self.open_project(self.root_dir)

    def on_file_change(self, event=None):
        name = self.file_combo.get()
        if name == self.party_name:
            return
        if not self.confirm_discard():
            self.file_combo.set(self.party_name)
            return
        self.party = None
        self.load_party(name)

    def confirm_discard(self):
        if self.party and self.party.dirty():
            r = messagebox.askyesnocancel(APP_NAME, "You have unsaved changes. Save them first?")
            if r is None:
                return False
            if r:
                return self.save()
        return True

    def on_close(self):
        if self.confirm_discard():
            self.destroy()

    # ---- Trainer list ---------------------------------------------------------

    def refresh_list(self):
        if not self.party:
            return
        q = self.search_var.get().strip().lower()
        deep = self.search_mons.get()
        self.visible_ids = []
        self.trainer_list.delete(0, "end")
        for t in self.party.trainers:
            label = ("* " if t.dirty else "  ") + t.display_name()
            hay = label.lower() + " " + t.id.lower()
            if deep and q:
                hay += " " + t.body_text().lower()
            if q and q not in hay:
                continue
            self.visible_ids.append(t.id)
            self.trainer_list.insert("end", label)
            if not t.structured:
                self.trainer_list.itemconfig("end", foreground="#a60")
        if self.trainer and self.trainer.id in self.visible_ids:
            i = self.visible_ids.index(self.trainer.id)
            self.trainer_list.selection_set(i)
            self.trainer_list.see(i)
        self.count_label.config(text=f"{len(self.visible_ids)} of {len(self.party.trainers)} trainers")

    def update_list_label(self):
        """Refresh the current trainer's row (e.g. to show the unsaved * marker)."""
        if not self.trainer or self.trainer.id not in self.visible_ids:
            return
        i = self.visible_ids.index(self.trainer.id)
        label = ("* " if self.trainer.dirty else "  ") + self.trainer.display_name()
        if self.trainer_list.get(i) != label:
            sel = self.trainer_list.curselection()
            self.trainer_list.delete(i)
            self.trainer_list.insert(i, label)
            if sel:
                self.trainer_list.selection_set(sel[0])

    def on_trainer_select(self, event=None):
        sel = self.trainer_list.curselection()
        if sel:
            self.select_trainer(self.visible_ids[sel[0]])

    def find_trainer(self, tid):
        return next((t for t in self.party.trainers if t.id == tid), None)

    def select_trainer(self, tid):
        if self.nb.index("current") == 2 and self.raw_modified():
            if not messagebox.askyesno(APP_NAME, "Discard the changes in the Text tab?"):
                self.refresh_list()
                return
        self.trainer = self.find_trainer(tid)
        self.mon_index = None
        self.load_trainer()
        self.refresh_list()

    # ---- Trainer tab ------------------------------------------------------------

    def load_trainer(self):
        t = self.trainer
        self.loading = True
        try:
            self.title_label.config(text=f"{t.id}" + ("" if t.structured else "   (edit in the Text tab)"))
            state = "normal" if t.structured else "hidden"
            self.nb.tab(0, state=state)
            self.nb.tab(1, state=state)
            if not t.structured:
                self.nb.select(2)
                self.set_status(f"{t.id}: {t.problem} It can only be edited in the Text tab.")
            for k, v in self.tv.items():
                v.set(t.get(k))
            bt = t.get("Battle Type")
            self.double_var.set(bt.lower().startswith("double") if bt else t.get("Double Battle").lower() == "yes")
            items = [i.strip() for i in t.get("Items").split("/") if i.strip()]
            for i, v in enumerate(self.item_vars):
                v.set(items[i] if i < len(items) else "")
            self.ai_list.selection_clear(0, "end")
            flags = [f.strip() for f in t.get("AI").split("/") if f.strip()]
            consts = [pm.mangle_constant("AI_FLAG", f) for f in flags]
            for i, c in enumerate(self.gd.ai_flags):
                if c in consts:
                    self.ai_list.selection_set(i)
            known = {"Name", "Class", "Pic", "Gender", "Music", "Mugshot", "Items", "AI", "Double Battle", "Battle Type"}
            self.extra_trainer.delete("1.0", "end")
            self.extra_trainer.insert("1.0", "\n".join(f"{k}: {v}" for k, v in t.fields if k not in known))
            self.unknown_ai = [f for f, c in zip(flags, consts) if c not in self.gd.ai_flags]
            self.refresh_mon_list()
            self.mon_index = 0 if t.mons else None
            if t.mons:
                self.mon_list.selection_set(0)
            self.load_mon()
            self.refresh_raw()
        finally:
            self.loading = False

    def commit_trainer(self):
        t = self.trainer
        if self.loading or not t or not t.structured:
            return
        for k, v in self.tv.items():
            t.set(k, v.get().strip())
        if t.get("Battle Type"):
            t.set("Battle Type", "Doubles" if self.double_var.get() else "Singles")
        else:
            t.set("Double Battle", "Yes" if self.double_var.get() else "No")
        t.set("Items", " / ".join(v.get().strip() for v in self.item_vars if v.get().strip()))
        flags = [self.ai_names[i] for i in self.ai_list.curselection()] + self.unknown_ai
        t.set("AI", " / ".join(flags))
        known = {"Name", "Class", "Pic", "Gender", "Music", "Mugshot", "Items", "AI", "Double Battle", "Battle Type"}
        extras = []
        for line in self.extra_trainer.get("1.0", "end").splitlines():
            m = re.match(r"^([A-Za-z][A-Za-z ]*?)\s*:\s*(.*?)\s*$", line)
            if m and m.group(1) not in known:
                extras.append([m.group(1), m.group(2)])
        t.fields = [kv for kv in t.fields if kv[0] in known]
        for k, v in extras:
            t.set(k, v)
        self.after_edit()

    def after_edit(self):
        self.update_list_label()
        if self.trainer:
            self.title_label.config(text=self.trainer.id + ("  (unsaved)" if self.trainer.dirty else ""))

    # ---- Party tab -----------------------------------------------------------------

    def mon_label(self, m):
        return f"Lv{m.get('Level', '100'):>3} {m.species}"

    def refresh_mon_list(self):
        self.mon_list.delete(0, "end")
        for m in self.trainer.mons:
            self.mon_list.insert("end", self.mon_label(m))
        if self.mon_index is not None and self.mon_index < len(self.trainer.mons):
            self.mon_list.selection_set(self.mon_index)

    def on_mon_select(self, event=None):
        sel = self.mon_list.curselection()
        if sel and sel[0] != self.mon_index:
            self.mon_index = sel[0]
            self.loading = True
            try:
                self.load_mon()
            finally:
                self.loading = False

    def current_mon(self):
        if self.trainer and self.mon_index is not None and self.mon_index < len(self.trainer.mons):
            return self.trainer.mons[self.mon_index]
        return None

    def set_mon_editor_state(self, enabled):
        def walk(w):
            for c in w.winfo_children():
                try:
                    c.state(["!disabled"] if enabled else ["disabled"])
                except (AttributeError, tk.TclError):
                    pass
                walk(c)
        walk(self.mon_frame)
        self.extra_mon.config(state="normal" if enabled else "disabled")

    def load_mon(self):
        m = self.current_mon()
        self.set_mon_editor_state(m is not None)
        if m is None:
            for v in list(self.mv.values()) + self.move_vars + list(self.iv_vars.values()) + list(self.ev_vars.values()):
                v.set("")
            self.shiny_var.set(False)
            self.info_label.config(text="No Pokémon. Press Add." if self.trainer and self.trainer.structured else "")
            return
        self.mv["species"].set(m.species)
        self.mv["nickname"].set(m.nickname)
        self.mv["gender"].set(m.gender)
        self.mv["item"].set(m.item)
        self.mv["Level"].set(m.get("Level", str(pm.DEFAULT_LEVEL)))
        for k in ("Nature", "Ball", "Happiness", "Ability"):
            self.mv[k].set(m.get(k))
        self.shiny_var.set(m.get("Shiny").lower() == "yes")
        ivs = pm.parse_stats(m.get("IVs"), pm.DEFAULT_IV)
        evs = pm.parse_stats(m.get("EVs"), 0)
        for s in pm.STATS:
            self.iv_vars[s].set(str(ivs[s]))
            self.ev_vars[s].set(str(evs[s]))
        for i, v in enumerate(self.move_vars):
            v.set(m.moves[i] if i < len(m.moves) else "")
        self.update_ev_total()
        known = set(self.mv) | {"Shiny", "IVs", "EVs"}
        self.extra_mon.delete("1.0", "end")
        self.extra_mon.insert("1.0", "\n".join(f"{k}: {v}" for k, v in m.fields if k not in known))
        self.update_move_choices()
        self.update_info()

    def on_mon_var(self, key):
        if self.loading:
            return
        self.commit_mon()
        if key in ("species", "Level"):
            self.update_move_choices()
            self.update_info()

    def commit_mon(self):
        m = self.current_mon()
        if self.loading or m is None:
            return
        m.species = self.mv["species"].get().strip()
        m.nickname = self.mv["nickname"].get().strip()
        m.gender = self.mv["gender"].get().strip()
        m.item = self.mv["item"].get().strip()
        m.set("Level", self.mv["Level"].get().strip())
        for k in ("Nature", "Ball", "Happiness", "Ability"):
            m.set(k, self.mv[k].get().strip())
        m.set("Shiny", "Yes" if self.shiny_var.get() else "")

        def stats(vars_, default):
            out = {}
            for s in pm.STATS:
                try:
                    out[s] = int(vars_[s].get())
                except ValueError:
                    out[s] = default
            return out
        m.set("IVs", pm.format_ivs(stats(self.iv_vars, pm.DEFAULT_IV)))
        m.set("EVs", pm.format_evs(stats(self.ev_vars, 0)))
        self.update_ev_total()
        m.moves = [v.get().strip() for v in self.move_vars if v.get().strip()]
        known = set(self.mv) | {"Shiny", "IVs", "EVs"}
        extras = []
        for line in self.extra_mon.get("1.0", "end").splitlines():
            km = re.match(r"^([A-Za-z][A-Za-z ]*?)\s*:\s*(.*?)\s*$", line)
            if km and km.group(1) not in known:
                extras.append([km.group(1), km.group(2)])
        m.fields = [kv for kv in m.fields if kv[0] in known]
        for k, v in extras:
            m.set(k, v)
        if self.mon_index is not None:
            label = self.mon_label(m)
            if self.mon_list.get(self.mon_index) != label:
                self.mon_list.delete(self.mon_index)
                self.mon_list.insert(self.mon_index, label)
                self.mon_list.selection_set(self.mon_index)
        self.after_edit()

    def update_ev_total(self):
        total, over = 0, False
        for s in pm.STATS:
            try:
                v = int(self.ev_vars[s].get())
            except ValueError:
                v = 0
            total += v
            over |= v > pm.MAX_EV
        bad = over or total > pm.MAX_TOTAL_EVS
        self.ev_total_label.config(text=f"EV total: {total} / {pm.MAX_TOTAL_EVS}" + ("   (too high)" if bad else ""),
                                   foreground="#c00" if bad else "#333")

    def species_const(self):
        return self.gd.resolve(pm.mangle_species(self.mv["species"].get()))

    def mon_level(self):
        try:
            return max(1, min(100, int(self.mv["Level"].get())))
        except ValueError:
            return pm.DEFAULT_LEVEL

    def update_move_choices(self):
        sp = self.species_const()
        if self.learnable_only.get() and sp in self.gd.species:
            learn = self.gd.learnable_moves(sp)
            values = sorted((self.gd.move_names[c] for c in learn if c in self.gd.move_names), key=str.lower)
        else:
            values = self.move_display_all
        for c in self.move_combos:
            c.set_values([""] + values)

    def update_info(self):
        sp = self.species_const()
        info = self.gd.species.get(sp)
        if not info:
            self.info_label.config(text="Unknown species." if self.mv["species"].get() else "")
            return
        types = " / ".join(self.gd.types.get(t, pm.title_from_constant(t, "TYPE")) for t in dict.fromkeys(info["types"]))
        abil = [self.gd.ability_names.get(a, a) for a in info["abilities"] if a != "ABILITY_NONE"]
        default = [self.gd.move_names.get(mv, mv) for mv in self.gd.default_moves(sp, self.mon_level())]
        self.info_label.config(text=f"Type: {types}\n\nAbilities (all active):\n  " + "\n  ".join(abil or ["none"])
                               + "\n\nDefault moves at this level:\n  " + "\n  ".join(default or ["none"]))

    def fill_levelup_moves(self):
        moves = [self.gd.move_names.get(mv, mv) for mv in self.gd.default_moves(self.species_const(), self.mon_level())]
        for i, v in enumerate(self.move_vars):
            v.set(moves[i] if i < len(moves) else "")

    def clear_moves(self):
        for v in self.move_vars:
            v.set("")

    def set_all_ivs(self, value):
        for v in self.iv_vars.values():
            v.set(str(value))

    def add_mon(self, mon=None):
        t = self.trainer
        if not t or not t.structured:
            return
        if len(t.mons) >= 6:
            messagebox.showinfo(APP_NAME, "A party can have at most 6 Pokémon.")
            return
        if mon is None:
            mon = pm.Mon()
            mon.species = "Wobbuffet"
            prev = t.mons[-1] if t.mons else None
            mon.set("Level", prev.get("Level", "5") if prev else "5")
            if prev and prev.get("IVs"):
                mon.set("IVs", prev.get("IVs"))
        t.mons.append(mon)
        self.mon_index = len(t.mons) - 1
        self.refresh_mon_list()
        self.loading = True
        try:
            self.load_mon()
        finally:
            self.loading = False
        self.after_edit()
        self.species_combo.focus_set()
        self.species_combo.select_range(0, "end")

    def copy_mon(self):
        m = self.current_mon()
        if m:
            self.add_mon(m.copy())

    def remove_mon(self):
        m = self.current_mon()
        if m is None:
            return
        self.trainer.mons.pop(self.mon_index)
        self.mon_index = min(self.mon_index, len(self.trainer.mons) - 1) if self.trainer.mons else None
        self.refresh_mon_list()
        self.loading = True
        try:
            self.load_mon()
        finally:
            self.loading = False
        self.after_edit()

    def move_mon(self, delta):
        t = self.trainer
        i = self.mon_index
        if i is None or not 0 <= i + delta < len(t.mons):
            return
        t.mons[i], t.mons[i + delta] = t.mons[i + delta], t.mons[i]
        self.mon_index = i + delta
        self.refresh_mon_list()
        self.after_edit()

    # ---- Text tab ---------------------------------------------------------------------

    def on_tab_change(self, event=None):
        if self.trainer and self.nb.index("current") == 2:
            self.refresh_raw()

    def refresh_raw(self):
        if not self.trainer:
            return
        self.raw_text.delete("1.0", "end")
        self.raw_text.insert("1.0", self.trainer.body_text())
        self.raw_text.edit_modified(False)
        self.raw_shown = self.trainer.body_text()

    def raw_modified(self):
        return self.trainer is not None and self.raw_text.get("1.0", "end-1c").rstrip("\n") != getattr(self, "raw_shown", "")

    def apply_raw(self):
        t = self.trainer
        text = self.raw_text.get("1.0", "end-1c").strip("\n")
        first = text.split("\n", 1)[0]
        m = re.match(r"^=== *(\S+) *===\s*$", first)
        if not m or m.group(1) != t.id:
            messagebox.showerror(APP_NAME, f"The first line must stay as:\n=== {t.id} ===")
            return
        new = pm.parse_trainer_block(text + "\n")
        t.fields, t.mons, t.structured, t.problem = new.fields, new.mons, new.structured, new.problem
        t.raw_edit = new.raw_edit
        self.mon_index = None
        self.load_trainer()
        self.nb.select(2)
        self.after_edit()
        self.set_status("Text applied." if t.structured else f"Text applied, but: {t.problem}")

    # ---- New trainers --------------------------------------------------------------------

    def new_trainer(self, copy):
        if not self.party:
            return
        slots = pm.trainer_slots(self.root_dir, self.party_name)
        if slots is None:
            messagebox.showinfo(APP_NAME, f"New trainers can't be added to {self.party_name} from here.")
            return
        count, mx = slots
        count += len(self.new_ids)
        if count >= mx:
            messagebox.showerror(APP_NAME, f"No free trainer slots ({count} of {mx} used).\n"
                                           "The game only has room for this many trainer flags.")
            return
        if copy and not self.trainer:
            return
        name = SimpleAsk.ask(self, "New trainer", "Trainer ID (used in scripts and Porymap), e.g. ROUTE101_JOE:\n"
                                                  f"{mx - count} free slot(s) left.")
        if not name:
            return
        tid = "TRAINER_" + re.sub(r"[^A-Z0-9_]", "_", name.strip().upper()).removeprefix("TRAINER_")
        if tid in self.party.ids() or self.id_defined(tid):
            messagebox.showerror(APP_NAME, f"{tid} already exists.")
            return
        if copy:
            if self.nb.index("current") == 2 and self.raw_modified():
                self.apply_raw()
            src = self.trainer.body_text().split("\n", 1)
            t = pm.parse_trainer_block(f"=== {tid} ===\n" + (src[1] if len(src) > 1 else "") + "\n")
        else:
            t = pm.parse_trainer_block(f"=== {tid} ===\nName: {name.strip().upper()[:10]}\nClass: Youngster\n"
                                       "Pic: Youngster\nGender: Male\nMusic: Male\nDouble Battle: No\n"
                                       "AI: Basic Trainer\n\nWobbuffet\nLevel: 5\n")
        t.is_new = True
        t.raw = ""
        self.party.trainers.append(t)
        self.new_ids.append(tid)
        self.search_var.set("")
        self.select_trainer(tid)
        self.set_status(f"Added {tid}. It's saved (and registered in the game's trainer list) when you press Save.")

    def id_defined(self, tid):
        rel = pm.OPPONENT_HEADERS.get(self.party_name, (None,))[0]
        if not rel:
            return False
        try:
            with open(os.path.join(self.root_dir, rel), encoding="utf-8") as f:
                return re.search(rf"#define\s+{tid}\s", f.read()) is not None
        except OSError:
            return False

    # ---- Saving and building ------------------------------------------------------------------

    def save(self):
        if not self.party:
            return False
        if self.nb.index("current") == 2 and self.raw_modified():
            if messagebox.askyesno(APP_NAME, "Apply the changes in the Text tab before saving?"):
                self.apply_raw()
        problems = []
        for t in self.party.trainers:
            if t.dirty:
                problems += [f"{t.id}: {e}" for e in pm.validate_trainer(t, self.gd)]
        if problems:
            shown = "\n".join(problems[:25]) + ("\n…" if len(problems) > 25 else "")
            if not messagebox.askyesno(APP_NAME, f"Some edited trainers have problems that may stop the game from "
                                                 f"building:\n\n{shown}\n\nSave anyway?"):
                return False
        try:
            if self.new_ids:
                pm.register_new_trainers(self.root_dir, self.party_name, self.new_ids)
            self.party.save()
        except Exception as e:
            messagebox.showerror(APP_NAME, f"Saving failed:\n{e}")
            return False
        added = len(self.new_ids)
        self.new_ids = []
        # Re-read the file so what's in memory matches what's on disk exactly.
        tid, mon_index = (self.trainer.id if self.trainer else None), self.mon_index
        self.party = pm.PartyFile(self.party.path)
        self.trainer = self.find_trainer(tid) if tid else None
        if self.trainer:
            self.load_trainer()
            if mon_index is not None and mon_index < len(self.trainer.mons):
                self.mon_index = mon_index
                self.mon_list.selection_clear(0, "end")
                self.mon_list.selection_set(mon_index)
                self.loading = True
                try:
                    self.load_mon()
                finally:
                    self.loading = False
        self.refresh_list()
        self.set_status(f"Saved {self.party_name}" + (f" and registered {added} new trainer(s)." if added else "."))
        return True

    def build(self):
        if not self.root_dir:
            return
        if self.party and self.party.dirty():
            if not messagebox.askyesno(APP_NAME, "Save your changes and build?"):
                return
            if not self.save():
                return
        if self.build_proc and self.build_proc.poll() is None:
            messagebox.showinfo(APP_NAME, "A build is already running.")
            return
        target = "firered" if self.party_name == "trainers_frlg.party" else ""
        make = f"make -j$(nproc) {target}".strip()
        wsl = wsl_location(self.root_dir)
        if os.name == "nt":
            if not wsl:
                messagebox.showerror(APP_NAME, "Building from here only works when the project is inside WSL\n"
                                               r"(a path like \\wsl.localhost\Ubuntu\home\...).")
                return
            cmd = ["wsl.exe", "-d", wsl[0], "--cd", wsl[1], "--", "bash", "-lc", make + " 2>&1"]
        else:
            cmd = ["bash", "-lc", f"cd '{self.root_dir}' && {make} 2>&1"]
        BuildWindow(self, cmd)

    # ---- Misc --------------------------------------------------------------------------------------

    def set_status(self, text):
        self.status.config(text=text)

    def show_help(self):
        messagebox.showinfo(APP_NAME, (
            "This edits the trainer files in src/data/ (trainers.party etc.).\n\n"
            "• Pick a trainer on the left. The Party tab edits their Pokémon; Trainer info edits name, "
            "picture, items and AI.\n"
            "• Dropdowns narrow down as you type.\n"
            "• Leaving all moves empty gives the Pokémon its last 4 level-up moves.\n"
            "• Trainers marked * have unsaved changes. Ctrl+S saves.\n"
            "• Only edited trainers are rewritten; everything else in the file stays exactly as it was.\n"
            "• Build ROM runs make so you can test the changes (it also checks the file for mistakes).\n"
            "• New trainer… adds a trainer you can then place on a map with Porymap "
            "(object type Trainer, script with trainerbattle_single)."))


class SimpleAsk(tk.Toplevel):
    @classmethod
    def ask(cls, parent, title, prompt):
        d = cls(parent, title, prompt)
        parent.wait_window(d)
        return d.result

    def __init__(self, parent, title, prompt):
        super().__init__(parent)
        self.title(title)
        self.transient(parent)
        self.result = None
        ttk.Label(self, text=prompt, justify="left").pack(padx=12, pady=(12, 4), anchor="w")
        self.var = tk.StringVar()
        e = ttk.Entry(self, textvariable=self.var, width=40)
        e.pack(padx=12, pady=4)
        e.focus_set()
        bf = ttk.Frame(self)
        bf.pack(pady=(4, 12))
        ttk.Button(bf, text="OK", command=self.ok).pack(side="left", padx=4)
        ttk.Button(bf, text="Cancel", command=self.destroy).pack(side="left", padx=4)
        self.bind("<Return>", lambda e: self.ok())
        self.bind("<Escape>", lambda e: self.destroy())
        self.grab_set()

    def ok(self):
        self.result = self.var.get().strip()
        self.destroy()


class BuildWindow(tk.Toplevel):
    def __init__(self, app, cmd):
        super().__init__(app)
        self.app = app
        self.title("Building ROM…")
        self.geometry("820x460")
        self.text = tk.Text(self, font=("Consolas", 9), wrap="none", bg="#111", fg="#ddd")
        self.text.pack(fill="both", expand=True)
        self.text.tag_config("err", foreground="#f66")
        self.text.tag_config("ok", foreground="#6f6")
        self.q = queue.Queue()
        self.text.insert("end", "$ " + " ".join(cmd) + "\n")
        try:
            flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
            app.build_proc = self.proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                                          stdin=subprocess.DEVNULL, creationflags=flags)
        except OSError as e:
            self.text.insert("end", f"Couldn't start the build: {e}\n", "err")
            return
        threading.Thread(target=self.reader, daemon=True).start()
        self.after(100, self.poll)

    def reader(self):
        for raw in self.proc.stdout:
            self.q.put(raw.decode("utf-8", errors="replace").replace("\r", ""))
        self.q.put(None)

    def poll(self):
        try:
            while True:
                line = self.q.get_nowait()
                if line is None:
                    code = self.proc.wait()
                    if code == 0:
                        self.text.insert("end", "\nBuild finished successfully.\n", "ok")
                        self.title("Build succeeded")
                    else:
                        self.text.insert("end", f"\nBuild FAILED (exit code {code}). See the errors above.\n", "err")
                        self.title("Build failed")
                    self.text.see("end")
                    return
                tag = "err" if re.search(r"error|Error", line) else None
                self.text.insert("end", line, tag)
                self.text.see("end")
        except queue.Empty:
            pass
        self.after(100, self.poll)


def main():
    trainer = None
    link = parse_script_args(sys.argv[1:])
    if link:
        trainer = trainer_in_script(*link)
        if not trainer:
            open_in_text_editor(*link)
            return
        if send_to_running_editor(trainer):
            return
    app = App(trainer)
    app.mainloop()


if __name__ == "__main__":
    main()
