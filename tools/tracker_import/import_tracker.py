#!/usr/bin/env python3

"""
Copies data from the Pokémon Tracker (the hack's design notes) into the game's
data files.

Usage: python3 tools/tracker_import/import_tracker.py [options]

  --tracker DIR     Path to the tracker folder (default: ~/decomps/pokemon-tracker).
  --species NAME    Only import these tracker Pokémon (repeatable), e.g. bulbasaur.
  --gen N           Generation to import (default: 3). Data from earlier
                    generations is used where generation N doesn't change it,
                    the same way the tracker displays it.
  --dry-run         Print what would change without writing anything.

Run it from the repository root. The tracker is only read, never written.

Currently imports: base stats (src/data/pokemon/species_info/*.h).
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


def import_base_stats(pokemon, gen, only, dry_run):
    files = {path: open(path, encoding="utf-8").read() for path in sorted(glob.glob(SPECIES_INFO_GLOB))}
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

    if not dry_run:
        for path, text in files.items():
            if text != original[path]:
                with open(path, "w", encoding="utf-8") as f:
                    f.write(text)

    print("\nBase stats: %d changed, %d already matched, %d skipped%s." %
          (changed, unchanged, len(skipped), " (dry run, nothing written)" if dry_run else ""))
    for tid, why in skipped:
        print("    skipped %s: %s" % (tid, why))


def main():
    parser = argparse.ArgumentParser(description="Import Pokémon Tracker data into the game.")
    parser.add_argument("--tracker", default=os.path.expanduser("~/decomps/pokemon-tracker"))
    parser.add_argument("--species", action="append", default=[])
    parser.add_argument("--gen", type=int, default=3)
    parser.add_argument("--dry-run", action="store_true")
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

    import_base_stats(pokemon, args.gen, only, args.dry_run)


if __name__ == "__main__":
    main()
