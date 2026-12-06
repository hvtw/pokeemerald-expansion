#!/usr/bin/env python3

"""
Copies data from the Pokémon Tracker (the hack's design notes) into the game's
data files.

Usage: python3 tools/tracker_import/import_tracker.py [options]

  --tracker DIR     Path to the tracker folder (default: the Windows Downloads copy).
  --species NAME    Only import these tracker Pokémon (repeatable), e.g. bulbasaur.
  --gen N           Generation to import (default: 3). Data from earlier
                    generations is used where generation N doesn't change it,
                    the same way the tracker displays it.
  --dry-run         Print what would change without writing anything.

Run it from the repository root. The tracker is only read, never written.

  --only WHAT       Import only "stats", "abilities" or "ability-text" (default: all).

Currently imports, into src/data/pokemon/species_info/*.h:
  - base stats
  - ability slots I-III (.abilities). Every ability in every slot is active at
    once. A slot is left empty (ABILITY_NONE) when its ability debuts after
    --gen or isn't in the game yet; those are listed at the end.
  - ability descriptions (src/data/abilities.h) from each ability's flavor
    text, for abilities that exist in the game and debut by --gen.
Tracker Pokémon that debut after --gen, or have no SPECIES_ constant in the
game, are skipped and listed at the end.
"""

import argparse
import glob
import json
import os
import re
import sys

SPECIES_INFO_GLOB = "src/data/pokemon/species_info/*.h"
ABILITY_CONSTANTS_PATH = "include/constants/abilities.h"
NUM_ABILITY_SLOTS = 3

# Tracker stat key -> game field. Gen I trackers store one Special stat ("spc"),
# which fills both Sp. Atk and Sp. Def when no later generation splits it.
STAT_FIELDS = [
    ("hp", ".baseHP"),
    ("atk", ".baseAttack"),
    ("def", ".baseDefense"),
    ("spe", ".baseSpeed"),
    ("spa", ".baseSpAttack"),
    ("spd", ".baseSpDefense"),
]


def merged_gen_data(entry, gen):
    """Mirrors the tracker's eff(): later generations override earlier ones."""
    out = {}
    for g in sorted(entry.get("gens", {}), key=int):
        if int(g) <= gen:
            out.update(entry["gens"][g])
    return out


def tracker_stats(entry, gen):
    s = merged_gen_data(entry, gen).get("stats")
    if not s:
        return None
    stats = {
        "hp": s.get("hp"),
        "atk": s.get("atk"),
        "def": s.get("def"),
        "spe": s.get("spe"),
        "spa": s.get("spa", s.get("spc")),
        "spd": s.get("spd", s.get("spc")),
    }
    if any(v is None for v in stats.values()):
        return None
    return stats


# Tracker names that don't turn into the game's constant by the usual rule
# (lowercase-hyphen -> SPECIES_UPPER_UNDERSCORE). Add to this as needed.
SPECIES_ALIASES = {
    "castform": "SPECIES_CASTFORM_NORMAL",
    "darmanitan": "SPECIES_DARMANITAN_STANDARD",
    "deoxys": "SPECIES_DEOXYS_NORMAL",
    "farfetch-d": "SPECIES_FARFETCHD",
    "feraligator": "SPECIES_FERALIGATR",
    "victreebell": "SPECIES_VICTREEBEL",
}


def species_constant(tracker_id):
    if tracker_id in SPECIES_ALIASES:
        return SPECIES_ALIASES[tracker_id]
    return "SPECIES_" + re.sub(r"[^A-Za-z0-9]", "_", tracker_id).upper()


def find_species_block(text, constant):
    """Returns (start, end) of the { ... } initializer for [constant], or None."""
    m = re.search(r"\[" + re.escape(constant) + r"\]\s*=\s*", text)
    if not m:
        return None
    i = m.end()
    if i >= len(text) or text[i] != "{":
        # Initialised by a shared macro (e.g. Unown); stats live in the macro.
        return (i, i)
    depth = 0
    for j in range(i, len(text)):
        if text[j] == "{":
            depth += 1
        elif text[j] == "}":
            depth -= 1
            if depth == 0:
                return (i, j + 1)
    return None


def set_stats_in_block(block, stats):
    """Replaces every stat field's value in the block. Returns (new_block, changes)."""
    changes = []
    for key, field in STAT_FIELDS:
        # Keep the alignment and anything after the comma (e.g. a macro's "\").
        pat = re.compile(r"(^[ \t]*" + re.escape(field) + r"\s*=\s*)([^,\n]+)(,)", re.MULTILINE)
        found = False

        def repl(m):
            nonlocal found
            found = True
            old = m.group(2).strip()
            new = str(stats[key])
            if old != new:
                changes.append((field, old, new))
            return m.group(1) + new + m.group(3)

        block = pat.sub(repl, block)
        if not found:
            changes.append((field, None, None))
    return block, changes


def read_species_files():
    return {path: open(path, encoding="utf-8").read() for path in sorted(glob.glob(SPECIES_INFO_GLOB))}


def write_species_files(files, original, dry_run):
    if dry_run:
        return
    for path, text in files.items():
        if text != original[path]:
            with open(path, "w", encoding="utf-8") as f:
                f.write(text)


def import_base_stats(pokemon, gen, only, dry_run):
    files = read_species_files()
    original = dict(files)
    skipped = []
    unchanged = 0
    changed = 0

    for tid, entry in pokemon.items():
        if only and tid not in only:
            continue
        if entry.get("debut", 1) > gen:
            skipped.append((tid, "debuts after Gen %d" % gen))
            continue
        stats = tracker_stats(entry, gen)
        if stats is None:
            skipped.append((tid, "base stats not filled in"))
            continue
        constant = species_constant(tid)
        for path, text in files.items():
            span = find_species_block(text, constant)
            if span:
                break
        else:
            skipped.append((tid, "no %s in the game" % constant))
            continue
        start, end = span
        if start == end:
            skipped.append((tid, "%s gets its stats from a shared macro; edit it by hand" % constant))
            continue
        new_block, changes = set_stats_in_block(text[start:end], stats)
        missing = [f for f, old, _ in changes if old is None]
        if missing:
            skipped.append((tid, "%s has no %s line" % (constant, ", ".join(missing))))
            continue
        if not changes:
            unchanged += 1
            continue
        changed += 1
        files[path] = text[:start] + new_block + text[end:]
        print("%s (%s):" % (entry.get("name", tid), os.path.basename(path)))
        for field, old, new in changes:
            print("    %-15s %s -> %s" % (field, old, new))

    write_species_files(files, original, dry_run)

    print("\nBase stats: %d changed, %d already matched, %d skipped%s." %
          (changed, unchanged, len(skipped), " (dry run, nothing written)" if dry_run else ""))
    for tid, why in skipped:
        print("    skipped %s: %s" % (tid, why))


def ability_constant(tracker_id):
    return "ABILITY_" + re.sub(r"[^A-Za-z0-9]", "_", tracker_id).upper()


def tracker_ability_slots(entry, gen, abilities, game_abilities, left_out):
    """Returns the 3 ability constants for a Pokémon, or None if it has none set.

    Each tracker slot is a list of options; Gen III never has more than one.
    Abilities that debut after `gen`, or don't exist in the game yet, leave
    their slot empty and are recorded in left_out."""
    slots = merged_gen_data(entry, gen).get("abilitySlots")
    if not slots:
        return None
    out = []
    for slot in slots[:NUM_ABILITY_SLOTS]:
        constant = "ABILITY_NONE"
        if slot:
            aid = slot[0]
            info = abilities.get(aid, {})
            if info.get("debut", 1) > gen:
                left_out.setdefault(aid, "debuts after Gen %d" % gen)
            elif ability_constant(aid) not in game_abilities:
                left_out.setdefault(aid, "not in the game yet")
            else:
                constant = ability_constant(aid)
        out.append(constant)
    while len(out) < NUM_ABILITY_SLOTS:
        out.append("ABILITY_NONE")
    return out


ABILITIES_FIELD = re.compile(r"(^[ \t]*\.abilities\s*=\s*\{)([^}]*)(\})", re.MULTILINE)


def import_abilities(pokemon, abilities, gen, only, dry_run):
    game_abilities = set(re.findall(r"\b(ABILITY_[A-Z0-9_]+)\b", open(ABILITY_CONSTANTS_PATH, encoding="utf-8").read()))
    files = read_species_files()
    original = dict(files)
    skipped = []
    left_out = {}
    unchanged = 0
    changed = 0

    for tid, entry in pokemon.items():
        if only and tid not in only:
            continue
        if entry.get("debut", 1) > gen:
            continue
        slots = tracker_ability_slots(entry, gen, abilities, game_abilities, left_out)
        if slots is None:
            skipped.append((tid, "ability slots not filled in"))
            continue
        constant = species_constant(tid)
        for path, text in files.items():
            span = find_species_block(text, constant)
            if span:
                break
        else:
            continue  # Already reported by the base stats import.
        start, end = span
        block = text[start:end]
        m = ABILITIES_FIELD.search(block)
        if start == end or not m:
            skipped.append((tid, "%s has no .abilities line; edit it by hand" % constant))
            continue
        old = [a.strip() for a in m.group(2).split(",") if a.strip()]
        if old == slots:
            unchanged += 1
            continue
        changed += 1
        new_block = block[:m.start(2)] + " " + ", ".join(slots) + " " + block[m.end(2):]
        files[path] = text[:start] + new_block + text[end:]
        print("%s: %s -> %s" % (entry.get("name", tid), ", ".join(old), ", ".join(slots)))

    write_species_files(files, original, dry_run)

    print("\nAbility slots: %d changed, %d already matched, %d skipped%s." %
          (changed, unchanged, len(skipped), " (dry run, nothing written)" if dry_run else ""))
    for tid, why in skipped:
        print("    skipped %s: %s" % (tid, why))
    if left_out:
        print("Abilities left out (their slots are empty for now):")
        for aid, why in sorted(left_out.items()):
            print("    %s: %s" % (aid, why))


ABILITIES_DATA_PATH = "src/data/abilities.h"


def import_ability_text(abilities, gen, dry_run):
    text = open(ABILITIES_DATA_PATH, encoding="utf-8").read()
    original = text
    changed = 0
    unchanged = 0
    skipped = []

    for aid, info in sorted(abilities.items()):
        if info.get("debut", 1) > gen:
            continue
        flavor = merged_gen_data(info, gen).get("flavor")
        if not flavor:
            skipped.append((aid, "no flavor text"))
            continue
        constant = ability_constant(aid)
        span = find_species_block(text, constant)  # Same [CONSTANT] = { ... } shape.
        if not span or span[0] == span[1]:
            continue  # Not in the game yet.
        start, end = span
        block = text[start:end]
        m = re.search(r'(\.description\s*=\s*COMPOUND_STRING\()("(?:[^"\\]|\\.)*")(\))', block)
        new = '"%s"' % flavor.strip().replace("\\", "\\\\").replace('"', '\\"')
        if not m:
            # Description chosen by #if on a config: replace the whole thing.
            cm = re.search(r"(^[ \t]*)\.description\s*=.*?(?=^[ \t]*\.(?!description))", block, re.MULTILINE | re.DOTALL)
            if not cm:
                skipped.append((aid, "%s has no description line" % constant))
                continue
            changed += 1
            line = "%s.description = COMPOUND_STRING(%s),\n" % (cm.group(1), new)
            text = text[:start] + block[:cm.start()] + line + block[cm.end():] + text[end:]
            print("%s: (config-dependent) -> %s" % (info.get("name", aid), new))
            continue
        if m.group(2) == new:
            unchanged += 1
            continue
        changed += 1
        text = text[:start] + block[:m.start(2)] + new + block[m.end(2):] + text[end:]
        print("%s: %s -> %s" % (info.get("name", aid), m.group(2), new))

    if not dry_run and text != original:
        with open(ABILITIES_DATA_PATH, "w", encoding="utf-8") as f:
            f.write(text)

    print("\nAbility text: %d changed, %d already matched, %d skipped%s." %
          (changed, unchanged, len(skipped), " (dry run, nothing written)" if dry_run else ""))
    for aid, why in skipped:
        print("    skipped %s: %s" % (aid, why))


def main():
    parser = argparse.ArgumentParser(description="Import Pokémon Tracker data into the game.")
    parser.add_argument("--tracker", default="/mnt/c/Users/hjgij/Downloads/pokemon-tracker")
    parser.add_argument("--species", action="append", default=[])
    parser.add_argument("--gen", type=int, default=3)
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--only", choices=["stats", "abilities", "ability-text"])
    args = parser.parse_args()

    if not os.path.isdir("src/data/pokemon/species_info"):
        sys.exit("Run this from the root of the pokeemerald-expansion repository.")
    pokemon_path = os.path.join(args.tracker, "data", "pokemon.json")
    if not os.path.isfile(pokemon_path):
        sys.exit("Can't find %s. Pass the tracker folder with --tracker." % pokemon_path)

    with open(pokemon_path, encoding="utf-8") as f:
        pokemon = json.load(f)
    only = set(args.species)
    unknown = only - pokemon.keys()
    if unknown:
        sys.exit("Not in the tracker: %s" % ", ".join(sorted(unknown)))

    if args.only in (None, "stats"):
        import_base_stats(pokemon, args.gen, only, args.dry_run)
    with open(os.path.join(args.tracker, "data", "abilities.json"), encoding="utf-8") as f:
        abilities = json.load(f)
    if args.only in (None, "abilities"):
        import_abilities(pokemon, abilities, args.gen, only, args.dry_run)
    if args.only in (None, "ability-text"):
        import_ability_text(abilities, args.gen, args.dry_run)


if __name__ == "__main__":
    main()
