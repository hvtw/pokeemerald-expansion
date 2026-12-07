"""Reading and writing trainer .party files, plus game data lookups.

Kept free of any GUI code so it can be tested on its own.

The .party format is documented at the top of src/data/trainers.party and is
parsed by tools/trainerproc. Name -> constant conversion here mirrors
trainerproc's fprint_constant / fprint_species so validation matches the build.
"""

import os
import re

# ---------------------------------------------------------------------------
# Name <-> constant conversion (mirrors tools/trainerproc/main.c).
# ---------------------------------------------------------------------------


def _is_constant(s, prefix):
    return s.startswith(prefix + "_")


def mangle_constant(prefix, s):
    """Same as trainerproc's fprint_constant: 'Double-Edge' -> MOVE_DOUBLE_EDGE."""
    s = s.strip()
    out = "" if _is_constant(s, prefix) else prefix + "_"
    b = s.encode("utf-8")
    if not b:
        return out + "NONE"
    for c in b:
        ch = chr(c)
        if "A" <= ch <= "Z" or "0" <= ch <= "9":
            out += ch
        elif "a" <= ch <= "z":
            out += ch.upper()
        elif ch == "'":
            pass
        else:
            out += "_"
    return out


def mangle_species(s):
    """Same as trainerproc's fprint_species: 'Mr. Mime' -> SPECIES_MR_MIME."""
    s = s.strip()
    out = "" if _is_constant(s, "SPECIES") else "SPECIES_"
    if not s:
        return out + "NONE"
    underscore = False
    for ch in s:
        if ch.isascii() and ch.isalnum():
            if underscore:
                out += "_"
            underscore = False
            out += ch.upper()
        elif ch in "'%’":
            pass
        elif ch == "♂":  # Male sign.
            underscore = False
            out += "_M"
        elif ch == "♀":  # Female sign.
            underscore = False
            out += "_F"
        elif ch == "é":  # e with acute accent.
            if underscore:
                out += "_"
            underscore = False
            out += "E"
        else:
            underscore = True
    return out


def title_from_constant(const, prefix):
    """TRAINER_PIC_AQUA_GRUNT_M -> 'Aqua Grunt M'. Always round-trips."""
    body = const[len(prefix) + 1:] if const.startswith(prefix + "_") else const
    return " ".join(w.capitalize() if not w.isdigit() else w for w in body.split("_"))


# ---------------------------------------------------------------------------
# Party file model.
# ---------------------------------------------------------------------------

STATS = ["HP", "Atk", "Def", "SpA", "SpD", "Spe"]
# The game's limits (include/constants/pokemon.h). With no IVs line, trainerproc gives 31,
# which the game lowers to the maximum of 30, so a missing IVs line means all 30.
MAX_IV = 30
DEFAULT_IV = MAX_IV
MAX_EV = 300
MAX_TOTAL_EVS = 1000
DEFAULT_LEVEL = 100
TRAINER_FIELD_ORDER = [
    "Name", "Class", "Pic", "Back Pic", "Gender", "Music", "Items", "Double Battle",
    "Battle Type", "AI", "Mugshot", "Starting Status", "Difficulty", "Party Size",
    "Multi Party", "Pool Rules", "Pool Pick Functions", "Pool Prune", "Copy Pool", "Macro",
]
MON_FIELD_ORDER = [
    "Level", "Ability", "IVs", "EVs", "Ball", "Happiness", "Nature", "Shiny",
    "Dynamax Level", "Gigantamax", "Tera Type", "Tags",
]
_KV_RE = re.compile(r"^([A-Za-z][A-Za-z ]*?)\s*:\s*(.*?)\s*$")
_NATURE_LINE_RE = re.compile(r"^([A-Za-z_]+)\s+Nature\s*$")
_HEADER_RE = re.compile(r"^=== *(\S+) *===\s*$")


def set_kv(fields, key, value, order, keep_empty=False):
    """Set key in an ordered [[key, value], ...] list, inserting in canonical order."""
    for kv in fields:
        if kv[0] == key:
            if value == "" and not keep_empty:
                fields.remove(kv)
            else:
                kv[1] = value
            return
    if value == "" and not keep_empty:
        return
    rank = order.index(key) if key in order else len(order)
    pos = len(fields)
    for i, (k, _) in enumerate(fields):
        if (order.index(k) if k in order else len(order)) > rank:
            pos = i
            break
    fields.insert(pos, [key, value])


def get_kv(fields, key, default=""):
    for k, v in fields:
        if k == key:
            return v
    return default


def parse_stats(text, default):
    stats = {s: default for s in STATS}
    for part in text.split("/"):
        m = re.match(r"^\s*(\d+)\s+([A-Za-z]+)\s*$", part)
        if m and m.group(2) in stats:
            stats[m.group(2)] = int(m.group(1))
    return stats


def format_ivs(stats):
    if all(stats[s] == DEFAULT_IV for s in STATS):
        return ""
    return " / ".join(f"{stats[s]} {s}" for s in STATS)


def format_evs(stats):
    return " / ".join(f"{stats[s]} {s}" for s in STATS if stats[s])


class Mon:
    def __init__(self):
        self.nickname = ""
        self.species = ""
        self.gender = ""  # "", "M" or "F".
        self.item = ""
        self.fields = []  # Ordered [[key, value]], excluding moves.
        self.nature_style = "kv"  # "kv" = "Nature: X", "line" = "X Nature".
        self.moves = []

    def header(self):
        s = f"{self.nickname} ({self.species})" if self.nickname else self.species
        if self.gender:
            s += f" ({self.gender})"
        if self.item:
            s += f" @ {self.item}"
        return s

    def text(self):
        lines = [self.header()]
        for k, v in self.fields:
            if k == "Nature" and self.nature_style == "line":
                lines.append(f"{v} Nature")
            else:
                lines.append(f"{k}: {v}".rstrip())
        lines += [f"- {m}" for m in self.moves if m.strip()]
        return "\n".join(lines)

    def get(self, key, default=""):
        return get_kv(self.fields, key, default)

    def set(self, key, value):
        set_kv(self.fields, key, value, MON_FIELD_ORDER)

    def copy(self):
        m = Mon()
        m.nickname, m.species, m.gender, m.item = self.nickname, self.species, self.gender, self.item
        m.fields = [list(kv) for kv in self.fields]
        m.nature_style = self.nature_style
        m.moves = list(self.moves)
        return m


def parse_mon_header(line):
    """Mirrors trainerproc's parse_pokemon_header. Returns (nick, species, gender, item) or None."""
    left, at, item = line.partition("@")
    item = item.strip()
    if at and not item:
        return None
    m = re.match(r"^\s*([^()]+?)\s*(?:\(([^()]+)\))?\s*(?:\(([^()]+)\))?\s*$", left)
    if not m:
        return None
    first, second, third = m.group(1), m.group(2), m.group(3)
    if second is None:
        return "", first.strip(), "", item
    if third is not None:
        return first.strip(), second.strip(), third.strip(), item
    if len(second.strip()) == 1:
        return "", first.strip(), second.strip(), item
    return first.strip(), second.strip(), "", item


class Trainer:
    def __init__(self, tid):
        self.id = tid
        self.fields = []
        self.mons = []
        self.structured = True  # False if we couldn't fully understand the block.
        self.problem = ""
        self.raw = ""  # Original text of the block, header included, trailing newlines included.
        self.raw_edit = None  # Raw text override (used for blocks we can't parse).
        self.baseline = ""
        self.is_new = False

    def get(self, key, default=""):
        return get_kv(self.fields, key, default)

    def set(self, key, value):
        set_kv(self.fields, key, value, TRAINER_FIELD_ORDER, keep_empty=(key == "Name"))

    def body_text(self):
        """Block text without trailing blank lines."""
        if self.raw_edit is not None:
            return self.raw_edit.rstrip("\n")
        parts = [f"=== {self.id} ===\n" + "\n".join(f"{k}: {v}".rstrip() for k, v in self.fields)]
        parts += [m.text() for m in self.mons]
        return "\n\n".join(parts)

    @property
    def dirty(self):
        return self.is_new or self.body_text() != self.baseline

    def display_name(self):
        name = self.get("Name")
        cls = self.get("Class")
        return f"{self.id[len('TRAINER_'):] if self.id.startswith('TRAINER_') else self.id}  -  {cls} {name}".rstrip()


def parse_trainer_block(text):
    """Parse one block of text starting with '=== TRAINER_X ==='."""
    lines = text.rstrip("\n").split("\n")
    m = _HEADER_RE.match(lines[0])
    t = Trainer(m.group(1) if m else lines[0].strip("= "))
    t.raw = text
    body = "\n".join(lines[1:])
    if "/*" in body or "*/" in body:
        t.structured = False
        t.problem = "This trainer contains comments."
    paragraphs = []
    cur = []
    for line in lines[1:]:
        if line.strip() == "":
            if cur:
                paragraphs.append(cur)
                cur = []
        else:
            cur.append(line.rstrip())
    if cur:
        paragraphs.append(cur)

    if t.structured and paragraphs:
        # First paragraph is trainer fields if its first line is "Key: value" with a known key.
        first = paragraphs[0]
        km = _KV_RE.match(first[0])
        if km and km.group(1) in TRAINER_FIELD_ORDER:
            for line in first:
                km = _KV_RE.match(line)
                if not km:
                    t.structured = False
                    t.problem = f"Couldn't read trainer line: {line!r}"
                    break
                t.fields.append([km.group(1), km.group(2)])
            paragraphs = paragraphs[1:]
        for para in paragraphs:
            if not t.structured:
                break
            hdr = parse_mon_header(para[0])
            if hdr is None:
                t.structured = False
                t.problem = f"Couldn't read Pokémon line: {para[0]!r}"
                break
            mon = Mon()
            mon.nickname, mon.species, mon.gender, mon.item = hdr
            for line in para[1:]:
                if line.startswith("-"):
                    mon.moves.append(line[1:].strip())
                    continue
                nm = _NATURE_LINE_RE.match(line)
                if nm:
                    mon.fields.append(["Nature", nm.group(1)])
                    mon.nature_style = "line"
                    continue
                km = _KV_RE.match(line)
                if km:
                    mon.fields.append([km.group(1), km.group(2)])
                    continue
                t.structured = False
                t.problem = f"Couldn't read Pokémon line: {line!r}"
                break
            t.mons.append(mon)

    if not t.structured:
        t.fields, t.mons = [], []
        t.raw_edit = text.rstrip("\n")
    t.baseline = t.body_text()
    # Blocks that don't round-trip exactly (unusual spacing) are still edited structurally;
    # they are only rewritten when the user changes something.
    return t


class PartyFile:
    def __init__(self, path):
        self.path = path
        with open(path, encoding="utf-8", newline="") as f:
            text = f.read()
        self.newline = "\r\n" if "\r\n" in text else "\n"
        text = text.replace("\r\n", "\n")
        lines = text.split("\n")
        starts = [i for i, l in enumerate(lines) if l.startswith("===")]
        if not starts:
            self.preamble = text
            self.trainers = []
            return
        self.preamble = "\n".join(lines[:starts[0]]) + ("\n" if starts[0] else "")
        self.trainers = []
        for n, s in enumerate(starts):
            e = starts[n + 1] if n + 1 < len(starts) else len(lines)
            block = "\n".join(lines[s:e])
            if e != len(lines):
                block += "\n"
            self.trainers.append(parse_trainer_block(block))
        self.deleted = []

    def ids(self):
        return {t.id for t in self.trainers}

    def dirty(self):
        return any(t.dirty for t in self.trainers)

    def render(self):
        out = self.preamble
        for i, t in enumerate(self.trainers):
            last = i == len(self.trainers) - 1
            if t.dirty and out and not out.endswith("\n\n"):
                # Edited and new trainers always start after a blank line.
                out += "\n" if out.endswith("\n") else "\n\n"
            if not t.dirty:
                out += t.raw
                continue
            trailing = t.raw[len(t.raw.rstrip("\n")):] if t.raw else ""
            if not last and trailing.count("\n") < 2:
                trailing = "\n\n"
            if last and not trailing:
                trailing = "\n"
            out += t.body_text() + trailing
        if not out.endswith("\n"):
            out += "\n"
        return out.replace("\n", self.newline)

    def save(self):
        text = self.render()
        with open(self.path, "w", encoding="utf-8", newline="") as f:
            f.write(text)


# ---------------------------------------------------------------------------
# Game data read from the project's sources.
# ---------------------------------------------------------------------------


def _read(path):
    try:
        with open(path, encoding="utf-8", errors="replace") as f:
            return f.read()
    except OSError:
        return ""


def _blocks(text, prefix):
    """Yield (CONSTANT, block_text) for '[PREFIX_X] =' entries in a data table."""
    pat = re.compile(r"^\s*\[(" + prefix + r"_\w+)\]\s*=", re.M)
    ms = list(pat.finditer(text))
    for i, m in enumerate(ms):
        end = ms[i + 1].start() if i + 1 < len(ms) else len(text)
        yield m.group(1), text[m.end():end]


def _enum_constants(text, prefix):
    found = []
    for m in re.finditer(r"\b(" + prefix + r"_[A-Z0-9_]+)\b\s*(?:=|,|\s+\(?\d|\s+AI_FLAG|\s+\()", text):
        c = m.group(1)
        if c not in found:
            found.append(c)
    return found


class GameData:
    def __init__(self, root):
        self.root = root
        p = lambda *a: os.path.join(root, *a)
        self.species = {}  # CONST -> dict(name, types, abilities, levelup, teachable, egg)
        self.moves = {}  # CONST -> display name
        self.items = {}
        self.abilities = {}
        self.types = {}

        # Species.
        sdir = p("src", "data", "pokemon", "species_info")
        files = sorted(f for f in os.listdir(sdir) if f.endswith(".h")) if os.path.isdir(sdir) else []
        for fn in files:
            for const, blk in _blocks(_read(os.path.join(sdir, fn)), "SPECIES"):
                if const in self.species:
                    continue
                nm = re.search(r'\.speciesName\s*=\s*_\("([^"]*)"\)', blk)
                ty = re.search(r"\.types\s*=\s*MON_TYPES\(([^)]*)\)", blk)
                ab = re.search(r"\.abilities\s*=\s*\{([^}]*)\}", blk)
                lu = re.search(r"\.levelUpLearnset\s*=\s*(\w+)", blk)
                te = re.search(r"\.teachableLearnset\s*=\s*(\w+)", blk)
                eg = re.search(r"\.eggMoveLearnset\s*=\s*(\w+)", blk)
                self.species[const] = {
                    "name": nm.group(1) if nm else "",
                    "types": [x.strip() for x in ty.group(1).split(",")] if ty else [],
                    "abilities": [x.strip() for x in ab.group(1).split(",") if x.strip()] if ab else [],
                    "levelup": lu.group(1) if lu else "",
                    "teachable": te.group(1) if te else "",
                    "egg": eg.group(1) if eg else "",
                }
        self.species.pop("SPECIES_NONE", None)

        for const, blk in _blocks(_read(p("src", "data", "moves_info.h")), "MOVE"):
            nm = re.search(r"\.name\s*=\s*([^\n]*)", blk)
            self.moves.setdefault(const, re.findall(r'"([^"]*)"', nm.group(1)) if nm else [])
        self.moves.pop("MOVE_NONE", None)
        for const, blk in _blocks(_read(p("src", "data", "items.h")), "ITEM"):
            nm = re.search(r'\.name\s*=\s*ITEM_NAME\("([^"]*)"\)', blk)
            self.items.setdefault(const, [nm.group(1)] if nm else [])
        self.items.pop("ITEM_NONE", None)
        for const, blk in _blocks(_read(p("src", "data", "abilities.h")), "ABILITY"):
            nm = re.search(r'\.name\s*=\s*_\("([^"]*)"\)', blk)
            self.abilities.setdefault(const, [nm.group(1)] if nm else [])
        self.abilities.pop("ABILITY_NONE", None)
        for const, blk in _blocks(_read(p("src", "data", "types_info.h")), "TYPE"):
            nm = re.search(r'\.name\s*=\s*_\("([^"]*)"\)', blk)
            self.types[const] = nm.group(1) if nm else title_from_constant(const, "TYPE")

        # Old names kept as aliases, e.g. SPECIES_CASTFORM = SPECIES_CASTFORM_NORMAL.
        self.aliases = {}
        for fn, prefix in (("species.h", "SPECIES"), ("moves.h", "MOVE"), ("items.h", "ITEM"), ("abilities.h", "ABILITY")):
            for a, b in re.findall(r"^\s*(" + prefix + r"_\w+)\s*=\s*(" + prefix + r"_\w+)", _read(p("include", "constants", fn)), re.M):
                self.aliases[a] = b

        trainers_h = _read(p("include", "constants", "trainers.h"))
        self.classes = [c for c in _enum_constants(trainers_h, "TRAINER_CLASS") if c != "TRAINER_CLASS_COUNT"]
        self.pics = [c for c in _enum_constants(trainers_h, "TRAINER_PIC") if not c.endswith("_COUNT")]
        self.pics = [c for c in self.pics if not c.startswith("TRAINER_PIC_FRONT") and not c.startswith("TRAINER_PIC_BACK")]
        self.music = [c for c in _enum_constants(trainers_h, "TRAINER_ENCOUNTER_MUSIC") if not c.endswith("_COUNT")]
        ai_h = _read(p("include", "constants", "battle_ai.h"))
        self.ai_flags = [c for c in re.findall(r"^#define (AI_FLAG_[A-Z0-9_]+)\s", ai_h, re.M)
                         if c not in ("AI_FLAG_COUNT",) and not c.startswith("AI_FLAG_DYNAMIC")]
        self.natures = re.findall(r"^#define (NATURE_[A-Z]+)\s+\d+", _read(p("include", "constants", "pokemon.h")), re.M)
        self.balls = [c for c in _enum_constants(_read(p("include", "constants", "pokeball.h")), "BALL")
                      if c not in ("BALL_STRANGE",) and not c.endswith("COUNT")]
        self.mugshots = [c for c in _enum_constants(_read(p("include", "battle_transition.h")), "MUGSHOT_COLOR")
                         if not c.endswith("COUNT") and c != "MUGSHOT_COLOR_NONE"]

        # Learnsets.
        cfg = _read(p("include", "config", "pokemon.h"))
        gm = re.search(r"#define\s+P_LVL_UP_LEARNSETS\s+GEN_(\w+)", cfg)
        gen = "9" if not gm or gm.group(1) == "LATEST" else gm.group(1)
        self.levelup = {}
        lu_text = _read(p("src", "data", "pokemon", "level_up_learnsets", f"gen_{gen}.h"))
        for m in re.finditer(r"struct LevelUpMove (\w+)\[\]\s*=\s*\{(.*?)\};", lu_text, re.S):
            if m.group(1) not in self.levelup:
                self.levelup[m.group(1)] = [(int(a), b) for a, b in re.findall(r"LEVEL_UP_MOVE\(\s*(\d+)\s*,\s*(MOVE_\w+)\s*\)", m.group(2))]
        self.movelists = {}
        for fn in ("teachable_learnsets.h", "egg_moves.h"):
            for m in re.finditer(r"u16 (\w+)\[\]\s*=\s*\{(.*?)\};", _read(p("src", "data", "pokemon", fn)), re.S):
                self.movelists.setdefault(m.group(1), re.findall(r"MOVE_\w+", m.group(2)))

        self.species_names = self._display(self.species, "SPECIES", lambda c: [self.species[c]["name"]], mangle_species)
        self.move_names = self._display(self.moves, "MOVE", lambda c: self.moves[c])
        self.item_names = self._display(self.items, "ITEM", lambda c: self.items[c])
        self.ability_names = self._display(self.abilities, "ABILITY", lambda c: self.abilities[c])

    @staticmethod
    def _display(table, prefix, names_of, mangler=None):
        """Map CONST -> the name to write in the .party file (game name when it round-trips)."""
        mangler = mangler or (lambda s: mangle_constant(prefix, s))
        out = {}
        for c in table:
            chosen = None
            for n in names_of(c):
                if n and mangler(n) == c:
                    chosen = n
                    break
            out[c] = chosen or title_from_constant(c, prefix)
        # Several forms can share a game name; keep only one per name.
        seen = {}
        for c, n in out.items():
            if n in seen:
                out[c] = title_from_constant(c, prefix)
            else:
                seen[n] = c
        return out

    def resolve(self, const):
        return self.aliases.get(const, const)

    def default_moves(self, species_const, level):
        """The moves a trainer Pokemon gets when none are listed: last 4 level-up moves at its level."""
        sp = self.species.get(species_const)
        if not sp:
            return []
        moves = []
        for lvl, mv in self.levelup.get(sp["levelup"], []):
            if lvl <= level and mv not in moves:
                moves.append(mv)
        return moves[-4:]

    def learnable_moves(self, species_const):
        sp = self.species.get(species_const)
        if not sp:
            return set()
        s = {mv for _, mv in self.levelup.get(sp["levelup"], [])}
        s |= set(self.movelists.get(sp["teachable"], []))
        s |= set(self.movelists.get(sp["egg"], []))
        return s


# ---------------------------------------------------------------------------
# Validation.
# ---------------------------------------------------------------------------


def validate_trainer(t, gd):
    """Return a list of human-readable problems with a trainer."""
    errs = []
    if not t.structured:
        return errs
    def check(value, prefix, valid, what):
        if value and gd.resolve(mangle_constant(prefix, value)) not in valid:
            errs.append(f"{what} '{value}' doesn't exist")

    if not t.get("Pic"):
        errs.append("Pic is required")
    name = t.get("Name")
    if len(name) > 10:
        errs.append(f"Name '{name}' is longer than 10 characters and will be cut off")
    check(t.get("Class"), "TRAINER_CLASS", set(gd.classes), "Class")
    check(t.get("Pic"), "TRAINER_PIC", set(gd.pics), "Pic")
    check(t.get("Music"), "TRAINER_ENCOUNTER_MUSIC", set(gd.music), "Music")
    check(t.get("Mugshot"), "MUGSHOT_COLOR", set(gd.mugshots), "Mugshot")
    items = [i.strip() for i in t.get("Items").split("/") if i.strip()]
    if len(items) > 4:
        errs.append("A trainer can hold at most 4 items")
    for it in items:
        check(it, "ITEM", gd.items, "Item")
    for flag in [f.strip() for f in t.get("AI").split("/") if f.strip()]:
        check(flag, "AI_FLAG", set(gd.ai_flags), "AI flag")
    if len(t.mons) > 6:
        errs.append("A trainer can have at most 6 Pokémon")
    if not t.mons and not t.id.endswith("_NONE") and not t.get("Copy Pool"):
        errs.append("The party is empty")
    for i, m in enumerate(t.mons, 1):
        pre = f"Pokémon {i} ({m.species or '?'})"
        if gd.resolve(mangle_species(m.species)) not in gd.species:
            errs.append(f"{pre}: species '{m.species}' doesn't exist")
        if m.gender not in ("", "M", "F"):
            errs.append(f"{pre}: gender must be M or F")
        if m.item and gd.resolve(mangle_constant("ITEM", m.item)) not in gd.items:
            errs.append(f"{pre}: item '{m.item}' doesn't exist")
        if len(m.nickname) > 12:
            errs.append(f"{pre}: nickname is longer than 12 characters")
        lvl = m.get("Level", str(DEFAULT_LEVEL))
        if not lvl.isdigit() or not 1 <= int(lvl) <= 100:
            errs.append(f"{pre}: level must be 1-100")
        if m.get("Ability") and gd.resolve(mangle_constant("ABILITY", m.get("Ability"))) not in gd.abilities:
            errs.append(f"{pre}: ability '{m.get('Ability')}' doesn't exist")
        if m.get("Nature") and mangle_constant("NATURE", m.get("Nature")) not in gd.natures:
            errs.append(f"{pre}: nature '{m.get('Nature')}' doesn't exist")
        if m.get("Ball") and mangle_constant("BALL", m.get("Ball")) not in gd.balls:
            errs.append(f"{pre}: ball '{m.get('Ball')}' doesn't exist")
        hap = m.get("Happiness")
        if hap and (not hap.isdigit() or not 0 <= int(hap) <= 255):
            errs.append(f"{pre}: happiness must be 0-255")
        for s, v in parse_stats(m.get("IVs"), DEFAULT_IV).items():
            if not 0 <= v <= MAX_IV:
                errs.append(f"{pre}: {s} IV must be 0-{MAX_IV}")
        evs = parse_stats(m.get("EVs"), 0)
        for s, v in evs.items():
            if not 0 <= v <= MAX_EV:
                errs.append(f"{pre}: {s} EV must be 0-{MAX_EV}")
        if sum(evs.values()) > MAX_TOTAL_EVS:
            errs.append(f"{pre}: EVs add up to {sum(evs.values())}; the most is {MAX_TOTAL_EVS}")
        moves = [mv for mv in m.moves if mv.strip()]
        if len(moves) > 4:
            errs.append(f"{pre}: more than 4 moves")
        for mv in moves:
            if gd.resolve(mangle_constant("MOVE", mv)) not in gd.moves:
                errs.append(f"{pre}: move '{mv}' doesn't exist")
    return errs


# ---------------------------------------------------------------------------
# Registering new trainers in the opponents header.
# ---------------------------------------------------------------------------

OPPONENT_HEADERS = {
    "trainers.party": ("include/constants/opponents.h", "EMERALD"),
    "trainers_frlg.party": ("include/constants/opponents_frlg.h", "FRLG"),
}


def trainer_slots(root, party_name):
    """Return (count, max) for the party file's trainer list, or None if it can't take new trainers."""
    info = OPPONENT_HEADERS.get(party_name)
    if not info:
        return None
    text = _read(os.path.join(root, info[0]))
    c = re.search(rf"#define\s+TRAINERS_COUNT_{info[1]}\s+(\d+)", text)
    mx = re.search(rf"#define\s+MAX_TRAINERS_COUNT_{info[1]}\s+(\d+)", text)
    if not c or not mx:
        return None
    return int(c.group(1)), int(mx.group(1))


def register_new_trainers(root, party_name, new_ids):
    """Add #defines for new trainer IDs and bump TRAINERS_COUNT. Returns the header path."""
    rel, suffix = OPPONENT_HEADERS[party_name]
    path = os.path.join(root, rel)
    with open(path, encoding="utf-8", newline="") as f:
        text = f.read()
    nl = "\r\n" if "\r\n" in text else "\n"
    m = re.search(rf"(#define\s+TRAINERS_COUNT_{suffix}\s+)(\d+)", text)
    count = int(m.group(2))
    last = None
    for dm in re.finditer(r"^#define\s+TRAINER_\w+\s+(\d+)[^\S\n]*\r?$", text, re.M):
        if int(dm.group(1)) == count - 1:
            last = dm
    if last is None:
        raise ValueError(f"Couldn't find the last trainer #define in {rel}")
    new_lines = "".join(f"{nl}#define {tid:<35} {count + i}" for i, tid in enumerate(new_ids))
    end = last.end()
    if text[end - 1] == "\r":
        end -= 1
    text = text[:end] + new_lines + text[end:]
    text = re.sub(rf"(#define\s+TRAINERS_COUNT_{suffix}\s+)\d+", lambda mm: mm.group(1) + str(count + len(new_ids)), text, count=1)
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(text)
    return path
