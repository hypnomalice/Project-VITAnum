# Project VITAnum — Data-Driven Modding Guide

Project VITAnum includes a built-in, zero-recompile **Data-Driven Mod Loader** (`vitanum_mod_loader`). Anyone can create and share content mods — custom NPCs, single or double trainer battles, static wild encounters, custom overworld/battle sprites, custom maps/tilesets, looping OGG Vorbis music, weather/area labels, and text overrides — without touching C source code or patching `platinum.nds`.

---

## 1. Where Mods Live & Loading from the Main Menu

Drop each mod pack as a subfolder inside:

- **PS Vita:** `ux0:data/VITAnum/mods/<your_mod_id>/` (created automatically on launch)
- **Vita3K / Local Testing:** `mods/<your_mod_id>/` (or `ux0:data/VITAnum/mods/<your_mod_id>/`)

Then open **`MODS`** directly from the Platinum **Main Menu** (below `VITANUM OPTIONS`):

- Every folder containing a `mod.ini` appears in the Main Menu **`MODS`** list (sorted alphabetically by folder name).
- Toggle individual mods **ON / OFF** with `A` (or Left/Right / touch), press `SELECT` to rescan the `mods/` folder after dropping in new packs, and press **CONFIRM** (or `B` / `Start`) to save your selection and reload active mods before choosing **Continue** or **New Game**.
- Your ON/OFF choices are persisted separately in `ux0:data/VITAnum/mods_config.ini` (or `mods_config.ini` on PC), overriding each pack's default `enabled` value in `mod.ini`.

```text
ux0:data/VITAnum/mods/
└── my_sinnoh_pack/
    ├── mod.ini                 # Required: mod metadata & enable toggle
    ├── npcs.ini                # Optional: interactive NPCs, item gifts, coordinate warps
    ├── trainers.ini            # Optional: single/double trainer battles + custom sprites/BGM
    ├── wild_encounters.ini     # Optional: static overworld wild/legendary encounters
    ├── maps.ini                # Optional: map weather, area banner labels, BGM, tile warps
    ├── bgm.ini                 # Optional: replace vanilla SEQ music or bind map BGM
    ├── strings.ini             # Optional: override vanilla PL_MSG text entries
    ├── narc_overrides.ini      # Optional: replace raw NARC members (maps, textures, sprites)
    └── assets/                 # Optional: your mod's .nsbtx, .ncgr, .nclr, .ogg, .bin files
```

### Persistent Mod Flags

Mods never corrupt or resize your vanilla `save.bin`. Custom mod flags (`set_flag`, `set_flag_on_catch`, `set_flag_on_defeat`, `require_flag`, `hide_if_flag`) are stored separately in:

- **PS Vita:** `ux0:data/VITAnum/mods_flags.ini`
- **PC / Local:** `mods_flags.ini`

---

## 2. Manifest Reference

All manifest files use standard INI syntax (`[section]`, `key = value`, `#` or `;` comments). Use `\n` inside dialogue text for line breaks (keep lines <= ~34 characters so text stays comfortably inside the 216 px Platinum message box). All file paths inside manifests are resolved relative to your mod folder.

### `mod.ini` (Required)

```ini
[mod]
name = My Sinnoh Pack
author = YourName
version = 1.0
description = Adds new trainers and music to Sinnoh.
enabled = 1
```

---

### Condition Predicates (`require_flag` / `hide_if_flag`)

Any NPC, Trainer, Wild Encounter, or Warp supports `require_flag` and `hide_if_flag`:

| Syntax | Meaning |
| --- | --- |
| `my_flag_name` | Custom mod flag stored in `mods_flags.ini` |
| `hall_of_fame` | Player has entered the Hall of Fame |
| `badges:8` | Player has at least `N` Sinnoh Gym Badges (`0`–`8`) |
| `vanilla:2496` | Vanilla Platinum `VarsFlags` flag ID (decimal or `0x...`) |

---

### `npcs.ini`

Spawns interactive NPCs with multi-page dialogue, one-time item gifts, persistent flags, optional Yes/No confirmation prompts, and exact-coordinate map warps.

```ini
[npc.twinleaf_guide]
map = 411                     # MapHeaderID (411 = Twinleaf Town)
x = 110                       # World/map tile X coordinate
z = 873                       # World/map tile Z coordinate
dir = down                    # up / down / left / right
gfx = 17                      # Vanilla OBJ_EVENT_GFX_* ID (optional if mmodel is set)
# mmodel = assets/guide.nsbtx # Optional custom 96x128 Platinum mmodel .nsbtx
require_flag =
hide_if_flag =
set_flag = met_twinleaf_guide
give_item = 4                 # Optional Item ID (4 = Poke Ball)
give_item_count = 5
line1 = Welcome to Twinleaf Town!\nTake these Poke Balls for your journey.
post_line1 = Good luck out there in Sinnoh!
```

For warp NPCs (portals, guides, ferries), add:

```ini
confirm_text = Travel to Jubilife City?
warp_map = 3                  # Destination MapHeaderID (3 = Jubilife City)
warp_x = 174
warp_z = 782
warp_dir = down
```

---

### `trainers.ini`

Spawns single or double trainer battles with full 6-Pokemon competitive specs (species, level, nature, ability, held item, EVs, moves, nickname), optional custom overworld sprite, custom 5-frame battle sprite, custom VS mugshot/banner, custom OGG battle theme, first-clear vs rematch dialogue, and item rewards.

```ini
[trainer.sinnoh_veteran]
map = 411
x = 114
z = 873
dir = left
gfx = 41                      # Vanilla OBJ_EVENT_GFX_* ID (or set mmodel = ...)
class = Veteran
name = Rowan's Aide
doubles = 0                   # 0 = Single Battle, 1 = Double Battle
bg = 0                        # Battle background ID (0 = plain, 1 = water, 2 = cave, etc.)
terrain = 0                   # Battle terrain ID
bgm = assets/battle.ogg       # Optional looping OGG Vorbis (or bgm_seq = 1110)
require_flag = badges:1
set_flag = beat_sinnoh_veteran
reward_item = 50              # Optional first-clear reward (50 = Rare Candy)
reward_item_count = 1

# Optional custom battle & VS cut-in assets (Platinum native formats):
# mmodel     = assets/veteran_ow.nsbtx
# tr_tiles   = assets/veteran_tr_tiles.ncgr
# tr_pal     = assets/veteran_tr_pal.nclr
# tr_scan    = assets/veteran_tr_scan.bin
# tr_cells   = assets/veteran_tr_cells.bin
# mug_tiles  = assets/veteran_mug_tiles.ncgr
# mug_pal    = assets/veteran_mug_pal.nclr
# banner_pal = assets/veteran_banner_pal.nclr

# Party format (up to 6):
# species,level,nature,ability,item,hp_ev,atk_ev,def_ev,spe_ev,spa_ev,spd_ev,m1,m2,m3,m4[,nickname]
mon1 = 398,55,13,22,234,0,252,0,252,0,4,413,370,369,98
mon2 = 445,58,13,8,220,0,252,0,252,0,4,89,200,444,14

pre1 = Let's test how well your team\nhas grown since leaving home!
rematch1 = Back for another round?\nLet's give it everything!
win1 = Well fought! Here's a little\nsomething for your team.
rematch_win1 = Sharp as ever. Come back\nanytime you want a spar.
last_mon_msg = Down to my final partner!\nNo holding back now!
defeat_msg = What a match! You've got real\ncomposure under pressure.
```

---

### `wild_encounters.ini`

Spawns static overworld Pokemon encounters (legendaries, roaming bosses, or special shiny encounters).

```ini
[wild.lake_guardian_echo]
map = 411
x = 112
z = 868
dir = down
gfx = 113                     # Overworld sprite ID (or mmodel = assets/mon_ow.nsbtx)
species = 151                 # National Dex species ID
level = 50
form = 0
shiny = 0                     # 1 = forced shiny
fateful = 1                   # 1 = fateful encounter flag
bg = 0
terrain = 0
bgm_seq = 1117                # Or bgm = assets/wild.ogg
move1 = 144
move2 = 94
move3 = 247
move4 = 396
require_flag = hall_of_fame
hide_if_flag = caught_echo_mon
set_flag_on_catch = caught_echo_mon
pre1 = A mysterious aura hums quietly...
```

---

### `maps.ini`

Overrides map weather, area popup & met-location labels, map BGM, and appends walk-on tile warps.

```ini
[map.twinleaf_custom]
map = 411
weather = 0                   # Vanilla OVERWORLD_WEATHER_* ID (0 = clear, 2 = rain, 14 = fog)
label = Twinleaf Glade        # Custom area popup & met-location name (max 40 custom labels)
bgm = assets/glade.ogg        # Optional looping OGG Vorbis
seamless = 1                  # 1 = keep playing seamlessly across linked maps using same track

[warp.secret_door]
src_map = 411
src_x = 115
src_z = 870
dest_map = 3                  # Destination MapHeaderID (3 = Jubilife City)
dest_warp = 0                 # Destination warp ID on dest_map
require_flag = badges:1
```

---

### `bgm.ini`

Replaces any vanilla Platinum sound sequence (`seq`) globally or assigns an OGG Vorbis file to a map header (`map`).

```ini
[bgm.replace_trainer]
seq = 1110                    # Vanilla SEQ ID (e.g. SEQ_BA_TRAIN)
file = assets/my_trainer.ogg

[bgm.twinleaf_theme]
map = 411
seamless = 0
file = assets/my_town.ogg
```

**Looping OGG Vorbis:** Add standard Vorbis comment tags `LOOPSTART=<sample>` and `LOOPLENGTH=<samples>` (44100 Hz stereo recommended) for seamless infinite looping with zero stutter.

---

### `strings.ini`

Overrides any text entry in `pl_msg.narc` (or another message NARC) without rebuilding the ROM.

```ini
[str.custom_sign]
narc = 26                     # Default: NARC_INDEX_MSGDATA__PL_MSG
bank = 433                    # Message bank ID
entry = 0                     # Entry index inside bank
text = Welcome to a modded Sinnoh!
```

---

### `narc_overrides.ini`

Replaces any raw NARC member dynamically at runtime (custom `land_data` 3D maps, tileset `.nsbtx`, building models, Pokemon sprites/palettes, UI graphics, etc.).

```ini
[narc.custom_map_chunk]
narc = 67                     # NARC index (from constants/narc.h; 67 = land_data.narc)
member = 444                  # Member index inside that NARC
map = -1                      # -1 = global, or a specific MapHeaderID to scope the override
file = assets/custom_444.bin
```

---

## 3. Verifying Your Mod Loaded

1. Open **`MODS`** from the Platinum **Main Menu** — you'll see every discovered pack, its ON/OFF toggle, version/author, and a live summary of loaded NPCs, Trainers, Wild Encounters, Assets, and BGM.
2. You can also open the in-game **Dev Menu** (`R + Start`) and switch to the **INFO** tab — the `Mods: N` counter displays how many enabled mod packs are active.
3. Check stderr/log output for `[vmod]` lines listing every mounted pack, asset count, and loaded blob.
4. Load order: mods are mounted alphabetically by folder ID; later-mounted mods override earlier ones on conflicting `narc_overrides.ini`, `strings.ini`, `maps.ini`, or `bgm.ini` entries.

---

## 4. Quick Reference & Best Practices

### Common Sinnoh `MapHeaderID`s

| Location | `MapHeaderID` | Location | `MapHeaderID` |
| --- | ---: | --- | ---: |
| Twinleaf Town | `411` | Solaceon Town | `433` |
| Sandgem Town | `418` | Celestic Town | `442` |
| Sandgem Lab | `422` | Canalave City | `33` |
| Jubilife City | `3` | Snowpoint City | `165` |
| Jubilife TV 2F | `12` | Sunyshore City | `150` |
| Oreburgh City | `45` | Lost Tower 1F / 5F | `357` / `361` |
| Floaroma Town | `426` | Spear Pillar | `220` |
| Eterna City | `65` | Battle Frontier | `559` |
| Hearthome City | `86` | Pokemon League | `172` |

### Common NARC Indices (`narc_overrides.ini`)

| NARC Index | Archive | Typical Contents |
| ---: | --- | --- |
| `4` | `poketool/pokegra/pl_pokegra.narc` | Battle Pokemon sprites & palettes |
| `19` | `poketool/icongra/pl_poke_icon.narc` | Party & PC box Pokemon icons |
| `26` | `msgdata/pl_msg.narc` | Dialogue, item, move, and location text banks |
| `44` | `fielddata/areadata/area_map_tex/map_tex_set.narc` | 3D map tileset `.nsbtx` texture sets |
| `60` | `poketool/trgra/trfgra.narc` | Trainer front battle sprites & palettes |
| `67` | `fielddata/land_data/land_data.narc` | 3D overworld map chunks + collision/BDHC |
| `81` | `data/mmodel/mmodel.narc` | 32x32 / 64x64 overworld character `.nsbtx` sprites |
| `112` | `graphic/field_encounteffect.narc` | VS cut-in mugshots & banner palettes |

### Save-Safety & Formatting Guidelines

- **Never touch `platinum.nds` or vanilla `save.bin` layout:** Use `mods_flags.ini` predicates (`set_flag`, `require_flag`, `hide_if_flag`) for all custom progression. If you compile custom C extensions, never pass flag IDs `>= 2912` to `VarsFlags_*Flag` (`NUM_FLAGS` is `2912`; `2912+` overflows into the adjacent `Poketch` save block) — use unused `VAR_UNUSED_0x40FA..0x411F` save variables instead.
- **Platinum dialogue box width:** Standard `FONT_MESSAGE` boxes fit **2 lines** (`<= ~34` characters per line) without scrolling or clipping.
- **OGG Vorbis BGM:** Encode at **44,100 Hz stereo** with `LOOPSTART` and `LOOPLENGTH` (in samples) aligned on exact musical barlines, with a short cosine crossfade at the wrap point to prevent clicks.

### Advanced: Custom C Extension Hooks (Source Builds)

Modders compiling their own VPK can plug directly into the public hook layer in [custom_encounters.c](../runtime/platform/custom_encounters.c) without modifying core decomp logic:

- **Custom Pokemon Forms:** Override battle sprites, palettes, icons, base stats/types/abilities, and display names per `(species, form)`.
- **Custom Key Items:** Override bag item names, descriptions, and `Use` actions (`Vitanum_CustomItem_*`).
- **Native Poke Mart Shops:** Launch Platinum's built-in shop UI from any custom `FieldTask` via `Shop_Start(task, fieldSystem, itemArray, MART_TYPE_NORMAL, FALSE)`.
- **Example Templates:** Ready-to-edit templates for every supported INI manifest live in [docs/example_mod/](example_mod/).
