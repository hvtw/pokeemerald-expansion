# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

`pokeemerald-expansion` (RHH) is a GBA ROM-hack base built on pret's `pokeemerald` decompilation. It is C (gnu17) + ARM assembly compiled with `arm-none-eabi` (devkitARM or system toolchain), always the "modern" toolchain (`-DMODERN=1`). It also supports building FireRed/LeafGreen variants from the same source. See `INSTALL.md` for toolchain setup and `docs/` (published at https://rh-hideout.github.io/pokeemerald-expansion/) for tutorials.

## Commands

```sh
make -j$(nproc)                 # build pokeemerald.gba (Emerald)
make firered -j$(nproc)         # FireRed build (GAME_VERSION=FIRERED); leafgreen likewise
make debug -j$(nproc)           # -Og -g build, separate obj dir
make release -j$(nproc)         # optimized, -DRELEASE (NDEBUG, disables debug features)
make check -j$(nproc)           # build pokeemerald-test.elf and run all tests headlessly via mgba-rom-test-hydra
make check TESTS="Stun Spore"   # run only tests whose name starts with the given prefix
make pokeemerald-test.elf TESTS="Spikes"   # build a test ROM to step through in mGBA
make tidy                       # remove build outputs (keeps tools/generated assets); `make clean` removes everything
```

CI (`.github/workflows/build.yml`) runs: `make all`, `make firered`, `make leafgreen`, `make release`, `make check`. Each build mode uses its own object dir under `build/` (`<name>-test`, `-debug`, `-release`), so switching modes doesn't force a full rebuild.

## Architecture

- `src/` — game C code. `include/` — headers; `include/constants/` holds IDs/enums (species, moves, abilities, items, flags, vars).
- `include/config/*.h` — feature toggles and generation-behaviour configs (e.g. `B_*` battle configs in `battle.h`, `P_*` in `pokemon.h`, `OW_*` in `overworld.h`, AI in `ai.h`, test settings in `test.h`). Per the style guide, check config defines inside normal control flow (`if (B_FOO >= GEN_6)`) rather than `#if`, unless a data structure must change.
- **Data tables** live in `src/data/`: `moves_info.h` (gMovesInfo, all move data), `abilities.h`, `items.h`, `pokemon/species_info/gen_N_families.h` (species data grouped by family), learnsets, `battle_move_effects.h` (maps `EFFECT_*` to battle scripts).
- **Generated files — do not edit directly**: `src/data/trainers.h`, `trainers_frlg.h`, `battle_partners.h`, `debug_trainers.h`, and `test/battle/*_control.h` are generated from the matching `.party` files by `tools/trainerproc`. Map headers/events are generated from `data/maps/*/map.json` and `data/layouts/` JSON (`map_data_rules.mk`). Other generated assets are listed in the `*_rules.mk` files.
- **Battle engine**:
  - `battle_main.c` (turn loop/action order), `battle_script_commands.c` (`gBattleScriptingCommandsTable`, the bytecode interpreter for `data/battle_scripts_*.s`), `battle_util.c` (abilities/items/shared helpers), plus split-out modules (`battle_move_resolution.c`, `battle_end_turn.c`, `battle_switch_in.c`, `battle_hold_effects.c`, `battle_stat_change.c`, gimmicks: `battle_dynamax.c`, `battle_terastal.c`, `battle_z_move.c`, `battle_gimmick.c`).
  - Battle scripts are assembly macros (`asm/macros/battle_script.inc`) in `data/battle_scripts_1.s`.
  - Controllers (`battle_controller_*.c`) handle per-battler UI/input and communicate via buffered commands; tests rely on this to observe player-visible output.
  - AI: `battle_ai_main.c`, `battle_ai_util.c`, `battle_ai_switch.c`, `battle_ai_items.c`; see `docs/tutorials/ai_*.md`.
- **Scripts/maps**: overworld event scripts are `.inc` files under `data/maps/` and `data/scripts/`; script commands in `data/script_cmd_table.inc`, specials in `data/specials.inc`.

## Tests

Tests live in `test/` (battle tests under `test/battle/`, organized by ability, move_effect, hold_effect, etc.) and run inside the ROM on mGBA. Full guide: `docs/tutorials/how_to_testing_system.md`. Key conventions:

- `SINGLE_BATTLE_TEST` / `DOUBLE_BATTLE_TEST` with `GIVEN` (parties) → `WHEN` (`TURN { MOVE(...) }`) → `SCENE` (player-visible checks: `ANIMATION`, `MESSAGE`, `HP_BAR`, `STATUS_ICON`, `ABILITY_POPUP`, `NOT ...`) → optional `THEN`/`FINALLY`.
- Test names should start with a shared prefix (e.g. the move/ability name) so `TESTS="..."` filters them.
- Put data dependencies in `ASSUMPTIONS { ASSUME(...); }` or `ASSUME` inside `GIVEN`, so hacks that change data skip rather than fail.
- Prefer asserting on what the player sees (SCENE) over internal state like `gBattleMons`.
- `PARAMETRIZE` for variants; `PASSES_RANDOMLY(successes, trials, tag)` for RNG (slow — prefer forcing RNG via `WITH_RNG`/tags where possible).
- Use `SPECIES_WOBBUFFET` as the neutral default mon.

## Style (docs/STYLEGUIDE.md)

- 4 spaces in `.c`/`.h`; tabs in `.s` and `.inc`.
- `PascalCase` functions/structs, `camelCase` variables/fields, `gGlobal`, `sStatic`, `CAPS_WITH_UNDERSCORES` macros/constants.
- Allman braces; `switch` cases aligned with the `switch`; one space after `if`/`for`/`while`.
- Comments explain *why*, are capitalized and end with a period.

## Working rules

- After every change, run `make -j$(nproc)` and fix all errors before stopping.
- Make one feature per commit, with a clear commit message.
- Never edit files under `tools/` unless the user asks.

## Design decisions

The hack's design decisions are listed here. Add entries only when the user specifies them.

- **Mechanics are limited to Gen III.** Don't add or adapt later-generation mechanics (Z-Moves, Dynamax/Max Moves, Terastal, Mega Evolution, etc.) unless the user asks for a specific one; ignore them when implementing changes.
- **MP replaces PP (core feature; every future change must respect it).** Pokémon have an MP pool instead of per-move PP. Max MP is level × 20 for fully evolved and single-stage Pokémon, level × 15 with one evolution left and level × 10 with two left (`GetMaxMP`; counted along the longest evolution path, so Pichu is ×10 and Raichu ×20); evolving raises current MP by the same amount max MP rises. Current MP is 12 bits (up to 4095: the 12th bit is `mpHighBit`). A move's MP cost is the tracker's "pp" value for that move (`.mpCost` in `gMovesInfo`; e.g. Tackle = 1, Ember = 10, Flamethrower = 55, Hyper Beam = 150, Explosion = 200). Gen III moves the tracker gives no cost were filled in by analogy with similar moves; moves outside the tracker cost 35 minus their PP (minimum 1). Moves that share a type with the user (STAB) cost half, rounded down (`STAB_MP_COST_PERCENT`), so a 1 MP STAB move is free; in battle this uses the battler's current types. The discount is hidden: the battle menu and summary screen show the undiscounted cost, like STAB's extra power isn't shown. MP items (`UseMPItem` in `src/mp.c`): **MP Up** (the old Elixir) raises max MP by 10% of the base per use, up to 5 uses (+50%; 3000 MP for a fully evolved level 100 Pokémon), and raises current MP by the same amount; **MP Max** (the old Max Elixir) goes straight to +50%. **PP Down** (the old PP Up) cuts one move's MP cost by 10% per use, up to 5 uses (-50%); **PP Min** (the old PP Max) goes straight to -50%. A move's PP Down count is the old 2-bit PP Up count plus a 3rd bit in `MON_DATA_PP_DOWNS_HIGH` that must follow the move when moves are swapped, forgotten or shifted (`SwapBoxMonPPDownsHigh` etc.). PP Downs stack with STAB and are shown in the move costs; MP Ups are shown in max MP. **Ether**, **Super Ether** and **Hyper Ether** restore a fixed 100, 300 and 700 MP (like potions, so the small ones get weaker as Pokémon grow) and **Max Ether** all of it, in or out of battle (used on a Pokémon, not a move). They cost 300 / 1000 / 2000 / 3000 and Poké Marts sell each one wherever they sell its potion counterpart (Potion, Super Potion, Hyper Potion, Max Potion). New moves, items, abilities and UI must work in terms of MP, not PP. In battle, an MP bar is shown with the HP/EXP bars and the move menu shows each move's MP cost; the summary screen's moves page also shows MP costs (black text) instead of PP, plus the Pokémon's current/max MP and an MP bar under the moves. MP doesn't recover by walking: only Pokémon Centers and items restore it.
  - Implementation: MP rules and costs live in `include/mp.h` / `src/mp.c` (cost lookup and fallback formula, PP Up reduction); the battle MP bar is `src/battle_mp_bar.c`. Keep MP logic in these files and call into them from engine code with small, commented hooks (marked `MP system`) so merges from upstream stay manageable.
  - Storage: current MP and MP Ups are in `PokemonSubstruct1` (where the four PP fields used to be), read/written via `MON_DATA_MP` / `MON_DATA_MP_UPS`; in battle, `gBattleMons[b].mp` / `.maxMP`.
  - `MON_DATA_PP1..4` still exist so upstream code compiles, but reads always return full PP and writes are ignored. Anything that should block or limit a move must check MP (`CanBattlerAffordMove`), not PP. `MonRestorePP`/`BoxMonRestorePP` refill MP.
  - Tests for the system are in `test/battle/mp.c`; `MP(n)` sets a test Pokémon's current MP.
- **Pressure** lowers the Attack and Special Attack of the Pressure Pokémon's opponents by 1/3 (×2/3) while it's on the field, instead of increasing PP use (per the tracker).
- **Frostbite and Drowsy statuses (per the tracker).** Ice Beam, Blizzard, Powder Snow, Ice Fang and Tri Attack cause Frostbite (1/16 HP per turn, special damage halved); Ice Punch still freezes; harsh sunlight prevents freeze and frostbite. Drowsy (`STATUS1_DROWSY`, `MOVE_EFFECT_DROWSY`) is a major status: 25% chance each turn to nod off and lose the turn, and critical hits against it are one stage more likely (the user may tune these after playtesting). Sing, Hypnosis, Sleep Powder, Grass Whistle and Yawn cause Drowsy; Spore, Lovely Kiss and Rest still cause Sleep. Whatever blocks or cures sleep (Uproar, Insomnia, Vital Spirit, Chesto Berry, Awakening) also blocks or cures Drowsy.
- **Type chart follows the Pokémon Tracker's Gen III chart** (`config.json` → `typechart`, Gen I cells overridden by Gen II): Water→Ice, Electric→Rock, Psychic→Bug, Bug→Rock, Rock→Rock, Ghost→Bug, Dark→Bug and Dark→Steel are resisted; Electric→Steel, Poison→Water and Psychic→Normal are super effective. Fairy matchups come from the tracker's Gen IV chart (Bug→Fairy is neutral). Edit `src/data/types_info.h` to match the tracker; tests are in `test/battle/type_chart.c`.
- **Species typings, gender ratios, egg groups and vitals (Pokédex category, height, weight, growth rate) follow the tracker's Gen IV data** for Gen I–III Pokémon (Gen IV is the first tracker generation with Fairy). The tracker's egg groups replace the game's for those species (new `EGG_GROUP_*` constants for Creature, Reptile, Plant, Beast, Bird, Fish, Amphibian, Mollusk, Ghost, Crustacean, Invertebrate); its "None" group works the same as Undiscovered (`EGG_GROUP_NO_EGGS_DISCOVERED`, can't breed). A missing tracker gender ratio leaves the game's. Category names can be 15 characters and weight is a u32.
- **Evolutions of Gen I–III Pokémon follow the tracker** (`evolvesFrom` / `evoMethod`). Hail counts as the tracker's Snowstorm for now; "Desert" = Route 111, "Spiritual Environment" = Mt. Pyre, "Deep Sea" = underwater maps. Evolution items (Metal Coat, King's Rock…) are used from the bag like stones. Tracker-specific conditions are `IF_MIN_LEVEL`, `IF_MAX_EV`, `IF_SPATK_GT_ATK`/`IF_SPATK_EQ_ATK`/`IF_SPATK_LT_ATK` (Kirlia: on a tie, males become Gallade and females Gardevoir), `IF_SPECIES_BEHIND_IN_PARTY`/`IF_SPECIES_IN_FRONT_IN_PARTY` and `IF_MAP_TYPE`; tests are in `test/tracker_evolutions.c`. Diglett and Magnemite evolve at Lv. 20 only with two more of their species at Lv. 20+ in the party (`IF_MERGE_SAME_SPECIES`); when the evolution finishes the three merge (`MergeEvolutionPartners` in `src/evolution_scene.c`): the evolved Pokémon takes each IV, each EV, nature, held item and each move at random from the three, is shiny if any of them is, and the other two leave the party.
- **Intimidate and Unnerve** lower every opponent's Attack (Intimidate) or Special Attack (Unnerve) by one stage on switch-in, as normal stat drops; Unnerve no longer blocks Berries (As One still does). Tests in `test/battle/ability/unnerve.c`.
- **Moves follow the Pokémon Tracker's Gen III data** (`data/moves.json`): type, power, accuracy, category (set per move), priority, contact, move flags, secondary effects and MP cost. Effects the tracker redesigns are implemented on top in stages; see the "Moves:" commits.
- **TMs are reusable** (`I_REUSABLE_TMS`).
- **Statuses wear off while walking.** Every 100 steps, each party Pokémon's major status has a 20% chance to be cured, with a message on the overworld (e.g. "Pikachu's burn healed!") (`STATUS_FADE_STEPS` / `STATUS_FADE_CHANCE` in `include/status_fade.h`, `src/status_fade.c`; counter `VAR_STATUS_FADE_STEP_COUNTER`; tests in `test/status_fade.c`).
- **EV rules.** A stat's EVs can't go past 100 (`EV_UNBRACED_CAP`) unless the Pokémon holds that stat's Power item (Weight = HP, Bracer = Atk, Belt = Def, Lens = SpA, Band = SpD, Anklet = Spe); with it they go up to 300 (`MAX_PER_STAT_EVS`), and 1000 in total (`MAX_TOTAL_EVS`). Applies to battle EVs and vitamins; EVs already above 100 stay when the item is removed. Trainer Pokémon can be given up to 300 EVs per stat in `.party` files (`TRAINER_PARTY_EVS` is u16; set with `SetMonEVsFromTrainerData`). EVs are 9 bits: the 9th bit lives in `PokemonSubstruct1.evHighBits`, so write EVs that can exceed 255 with `SetMonEV` (`include/ev_rules.h`, `src/ev_rules.c`); tests in `test/ev_rules.c`.
- **IVs go from 0 to 30** (`MAX_PER_STAT_IVS`). The 5-bit fields can still hold 31, so `GetBoxMonData`/`SetBoxMonData` clamp IVs to 30 (old data, upstream code and trainer files that say 31 all end up 30); random IVs roll 0–30 evenly. `USE_RANDOM_IVS` is 32. Tests in `test/iv_cap.c`.
- **Spite and Grudge are deleted from the game** (move data, learnsets, trainer teams, Battle Frontier sets).
- **Ability slots (core feature).** Each species has up to three ability slots (I–III, the species' `.abilities` array) and *every* ability in every slot is active at once; a Pokémon no longer has "one" ability. Empty slots are `ABILITY_NONE` (e.g. Treecko has only Overgrow; Sceptile has Overgrow, Run Away, Sharpness). Slot data comes from the Pokémon Tracker (`tools/tracker_import/import_tracker.py --only abilities`); abilities the tracker marks as debuting after Gen III, or that aren't implemented yet, are left as empty slots for now.
  - Anything that asks "does this Pokémon have ability X?" must check all slots: `MonHasAbility` / `SpeciesHasAbility` (`include/ability_slots.h`, `src/ability_slots.c`). Keep slot logic there, with small `Ability slots:` hooks in engine code.
  - When two abilities on one Pokémon trigger at the same moment, they activate in slot order (I, then II, then III), each with its normal effect: e.g. two weather abilities both activate and the later one replaces the first; effects that both lower a stat stack.
  - Trace copies a random one of the target's abilities. Role Play copies a random one of the target's abilities into the user's first empty slot; if the user has 3 abilities, it replaces slots in order (first use replaces slot I, the next slot II, …). Skill Swap swaps one random ability of the user with one random ability of the target. These last until the battle ends.
  - The summary screen lists all of a Pokémon's abilities; pressing R on the info page shows each one's full description in the memo box in turn, then returns to the memo.
  - Ability Capsule and Ability Patch are removed (their item IDs remain as blank `?????` entries).
  - Ability descriptions/behaviour for new and changed abilities come from the tracker's `data/abilities.json`.
- **Ability effects follow the Pokémon Tracker.** New abilities and changed effects of existing ones are implemented as described in the tracker's `data/abilities.json` (Gen III entries). Engine changes are marked with `// Hack:` comments. New ability constants are named `ABILITY_<TRACKER_ID>` so `tools/tracker_import` fills species slots automatically. Move groups the tracker uses (Punching, Kicking, Biting, Sound, Slicing, Mental) are move flags (`kickingMove` and `mentalMove` are hack additions).
  - Multi-hit abilities (Twin Beat, Triple Threat) don't split moves that deal set damage (Seismic Toss, Night Shade, Dragon Rage, Sonic Boom, Super Fang, Psywave, Counter, Mirror Coat, Endeavor, Bide); those hit once, so the abilities aren't busted.
- **Terrains follow the Pokémon Tracker** (`include/terrain.h`, `src/terrain.c`, hooks marked `Hack: terrains`; tests in `test/battle/terrain_tracker.c`). Terrains are Grassy, Electric, Fiery, Sandy, Watery, Icy and Underwater; Misty and Psychic Terrain have no effects. Each powers up its types' moves by 50% against grounded targets (Sandy: Ground and Rock). Sandy Terrain lowers the Speed of grounded non-Ground/Rock Pokémon by 25%, Watery Terrain that of grounded non-Water Pokémon by 50%, and Electric Terrain raises the Speed of every grounded Pokémon by 25%; raised Pokémon are spared. Grounded Pokémon are protected from statuses: Electric Terrain prevents and cures sleep and Drowsy, Fiery Terrain prevents and cures freeze and frostbite (cures happen when the terrain starts or the Pokémon enters it), Watery and Underwater Terrain prevent burns but don't cure them. The other Gen VII side effects (Grassy healing, halved Earthquake…) are gone. Underwater Terrain is always active in underwater battles (diving), counts every Pokémon as grounded and can't be changed or removed. Icy Terrain is always active in Regice's cave (Island Cave) and Shoal Cave. Fiery, Sandy and Watery Terrain show the cave, desert and surfing battle backgrounds. Mud Sport removes Electric Terrain and Water Sport removes Fiery Terrain instead of their usual effect. Moves: Fiery, Sandy and Watery Terrain (5 turns).
  - Abilities: Grassy/Electric/Fiery/Sandy/Watery/Icy Surge start their terrain on entry; it lasts until 5 turns after the Pokémon leaves battle, and two different Surges in battle cancel each other out (no terrain). Swift Swim (Watery/Underwater), Sand Rush (Sandy) and Slush Rush (Icy) give ×1.5 Speed in terrain instead of weather. Ferry: ×1.5 Speed in Watery Terrain, and slower allies use its Speed. Sand Veil (sandstorm or Sandy) and Water Veil (Watery/Underwater) give 20% evasion; Water Veil no longer prevents burns. Hydration cures status in Watery/Underwater Terrain (rain stands in for the tracker's Heavy Rain for now). Arena Trap traps only in Sandy Terrain and traps grounded foes in a Sand Tomb. Camouflage (ability) changes the Pokémon's type with the terrain, like Mimicry. Down to Earth suppresses all of these terrain effects.
- **No affection effects in battle** (`B_AFFECTION_MECHANICS` is FALSE): high-friendship Pokémon don't shake off status "so you wouldn't worry", endure hits, dodge, land extra critical hits or get bonus EXP.

## Contribution branches

PRs that fix bugs present in `master` target `master`; everything else (features, refactors) targets `upcoming`. See `CONTRIBUTING.md`; version migration scripts for downstream hacks live in `migration_scripts/`.
