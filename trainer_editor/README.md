# Trainer Team Editor

A Windows program for editing trainer teams. It edits `src/data/trainers.party` (and the other
`.party` files), which the game's build turns into trainer data, so changes appear in the ROM after
the next build.

## Running it

Double-click `TrainerEditor.exe` in this folder. It finds the project automatically when it's run
from here; otherwise it asks for the project folder once and remembers it.

To run from source instead: `python trainer_editor.py` (Python for Windows with Tkinter).

## What it does

- **Party tab**: species, level, held item, nickname, gender, nature, ball, happiness, shiny,
  IVs/EVs and moves. Dropdowns narrow as you type. The move list can be limited to moves the species
  can learn; "Fill with level-up moves" picks what the game would give it by default. The side panel
  shows the species' types, all of its active abilities and its default moves.
- **Trainer info tab**: name, class, picture, gender, music, double battle, held items (up to 4),
  AI flags and mugshot.
- **Text tab**: the trainer exactly as written to the file, for anything the forms don't cover.
- **New trainer… / Duplicate…** add a trainer and register its ID in
  `include/constants/opponents.h`. Place it on a map with Porymap (trainer object + a
  `trainerbattle_single` script). Emerald has room for 9 new trainers before trainer flags run out.
- **Save** (Ctrl+S) checks edited trainers for mistakes and rewrites only the trainers you changed.
- **Build ROM** saves and runs `make` in WSL, showing the output (this also catches any mistakes in
  the file).

## Opening trainers from Porymap

In Porymap, open **Options > Edit Preferences** and set **Goto Line Command** to:

```
"\\wsl.localhost\Ubuntu\home\hvtw\decomps\pokeemerald-expansion\trainer_editor\TrainerEditor.exe" --script %F %L
```

(**Help > Connect to Porymap…** in the editor copies this command for you.) Then select a trainer NPC
on a map and press the button next to its **Script** box: the editor opens on that NPC's trainer, or
jumps to it if it's already open, switching to `trainers_frlg.party` for FireRed maps. Scripts
without a fixed trainer (Battle Pyramid, ordinary NPCs) open in a text editor as before (VS Code if
installed, otherwise Notepad).

## Rebuilding the .exe

Run `build_exe.bat` (needs `python -m pip install --user pyinstaller` once).

`party_model.py` holds the file parsing/validation and has no GUI code.
