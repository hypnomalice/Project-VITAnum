# VITAnum Custom Content & Legendaries Specification

> **Status:** Living Design Spec (Draft — subject to expansion; additional custom areas, NPCs, variants, and encounters may be added later).  
> **Priority Rule:** Base Pokémon Platinum on PS Vita (16:9 widescreen, core gameplay, menus, audio, save/load, and physical Vita hardware stability) comes **first**. Implementation of this spec begins once the base game is fully verified and stable.

---

## 1. Guiding Rules & Architecture

- **Toggleable in `VITANUM OPTIONS`:** All custom areas, NPCs, variants, and extra legendaries are controlled by switches under **Main Menu → `VITANUM OPTIONS`** (never blocking game launch).
- **16:9 Widescreen Always On:** Widescreen 3D and custom UI layouts are permanent and untoggleable across both base and custom content.
- **No `.nds` ROM Patching:** All custom hooks, dialogue, battles, variants, and overrides live in VITAnum's compiled C engine (`runtime/` + `patches/`) and external asset override folders (`ux0:data/VITAnum/custom/`), leaving the user's verified `platinum.nds` untouched.
- **Save-Safe Sidecar Persistence:** Custom progression flags (NPC encounters, Live☆Twin gift choice, defeated superbosses, caught extra legendaries, and custom variant tags keyed by PID/OTID) should be stored cleanly (e.g., `ux0:data/VITAnum/custom-progress.bin`) so vanilla Platinum saves remain uncorrupted if custom content is toggled off.
- **Custom Variant Display (Approach B):**
  - Keep base species names (`Shuppet`, `Roselia`, `Gallade`) intact inside vanilla 10-character `MON_NAME_LEN` buffers to avoid text overflow or truncation in battle logs/PC boxes.
  - Display custom variant badges (`SHADE`, `LUNAR TEAR`, `CHLORINATED`) in the **Pokérus status badge slot** on the Summary screen (stacking cleanly if a Pokémon also contracts Pokérus).
  - Override 16-color palettes in RAM (battle front/back, summary, icon) and override `type1`/`type2` in `SpeciesData_GetSpeciesValue` so STAB, weaknesses, immunities, and Summary badges work natively.
  - Block evolution cleanly in `Pokemon_GetEvolutionTargetSpecies` for time-frozen variants (matching Devola's lore).

---

## 2. Custom NPCs, Trainers & Story Encounters

### Pre-Elite 4

| # | Character(s) | Location | Trigger / Flow | Battle / Interaction | Reward / Notes |
|---|---|---|---|---|---|
| 1 | **Yoshiko Tsushima (`Yohane`)** | Early-game secret spot *(TBD)* | Secret early encounter; introduces herself as Yohane | Trainer battle featuring her nicknamed **Mightyena (`"Lailaps"`)** | **Lv. 20 Umbreon** knowing a **custom move** *(name/type/effect TBD)*; also acts as an **alternate path to encounter Darkrai** (linked cleanly with Newmoon Island caught flag unless duplicate desired). |
| 2 | **Live☆Twin Ki-sikil & Lil-la** *(Part 1)* | Early-game *(TBD)* | Secret early-game action; both twins appear together to wish the player luck and say they'll be watching | Gift dialogue (no battle in Part 1) | Player chooses **one** perfect-IV, optimal-nature **Lv. 15 Mawile** or **Lv. 15 Ralts** *(exact natures/gender TBD)*. Choice recorded in sidecar save. |
| 3 | **Rina Tennoji** *(Part 1)* | **Rina's Room** *(custom house in Sinnoh, TBD)* | Pre-E4 visit | Friendly dialogue | Gifts **Lv. 35 Porygon**. |
| 4 | **Rina Tennoji** *(Part 2 — Rematch)* | **Rina's Room** | Unlocks after beating the **8th Gym Leader** | Trainer battle: cutesy team with **Porygon-Z** as ace | **Dubious Disc** *(pairs with `No-Trade Evolutions` QoL, which already evolves Porygon/Porygon2 on level-up while holding Up-Grade / Dubious Disc)*. |
| 5 | **Maya Fey** (*Ace Attorney*) | **Jubilife City** | Unlocks after beating the **8th Gym Leader** | Native Poké Mart shop UI with custom dialogue | Sells Psychic-oriented items (evolution items such as Dawn Stone, Mind Plate, TwistedSpoon, battle/stat items, Psychic TMs — *exact inventory TBD*). |

### Post-Elite 4 & Endgame Superbosses

| # | Character(s) | Location | Unlock Condition | Battle / Interaction | Reward / Notes |
|---|---|---|---|---|---|
| 6 | **Evil★Twin Ki-sikil & Lil-la** *(Part 2)* | *(TBD)* | Post-Elite 4 *(and Part 1 completed)* | **Lv. 80 Double Battle** in Evil★Twin form | Gifts the **other** perfect-IV/nature Pokémon (`Mawile` or `Ralts`) the player did not pick in Part 1, then both **disappear permanently**. |
| 7 | **Devola & Popola** (*NieR: Replicant*) | **Replicant Village** | Post-Elite 4 | *NieR: Replicant*-inspired dialogue; Devola explains the area's creatures are frozen in time (explaining why custom variants cannot evolve) | World-building + hints toward the **Chlorinated Gallade** trigger chain *(TBD)*. |
| 8 | **Suisei Hoshimachi** | **Hidden Sea Mountain** | Post-Elite 4 *(reached via Surf on a Sinnoh sea route, TBD)* | Dialogue asking for the player's help | Agreeing grants access to **Stellar Comet**, where **Lv. 80 Jirachi** hovers as a static encounter. |
| 9 | **Rukia Kuchiki** (*BLEACH*) | *(Sinnoh location TBD)* | Post-Elite 4 | **Lv. 70** Ice/Fighting team, ace **Lv. 80 Froslass (`"Shirayuki"`)** | **Icicle Plate**; defeating Rukia unlocks **Aizen Sosuke**. |
| 10 | **Zero** (*Drakengard 3*) | **Ruined City** | Ultra Endgame *(unlock TBD)* | **Lv. 95** full Dragon team, ace **Lv. 100 Salamence (`"Mikhail"`)** with perfect 31×6 IVs | **Lv. 1 Bagon** + **Draco Plate**. |
| 11 | **Aizen Sosuke** (*BLEACH*) | **Distortion World** | **Rukia defeated** AND **Giratina caught / defeated / fled** | **Lv. 100** Psychic/Fighting team, ace **Lv. 101 Gallade** (final superboss) | Custom Key Item **Hogyoku** *(does nothing — endgame trophy)*. |

---

## 3. Custom Pokémon Variants & Special Encounters

| Variant / Encounter | Base Species | Badge (Pokérus Slot) | Typing | Palette / Visual | Level & Location | Evolution & Notes |
|---|---|---|---|---|---|---|
| **Shade Shuppet** | `SPECIES_SHUPPET` | `SHADE` | **Ghost / Dark** | *NieR: Replicant* Shade dark/crimson palette | Lv. 50 wild grass in **Replicant Village** | **Evolution locked** (frozen in time). Note: Ghost/Dark has 0 weaknesses in Gen 4 (balanced by Post-E4 Lv. 50 gating). |
| **Lunar Tear Roselia** | `SPECIES_ROSELIA` | `LUNAR TEAR` | **Psychic / Grass** | Pure white Lunar Tear flowers | Lv. 50 wild grass in **Replicant Village** | **Evolution locked** (frozen in time). |
| **Chlorinated Gallade** | `SPECIES_GALLADE` | `CHLORINATED` | *(TBD)* | White / salt palette (White Chlorination Syndrome) | Lv. 70 static encounter in **Replicant Village** | Triggered by a special chain of actions *(TBD)*. Typing, moveset, and lore to be fleshed out later. |
| **Devil's Palm Shedinja** | `SPECIES_SHEDINJA` | *(Standard)* | Bug / Ghost | Standard | Lv. 1 static encounter in **Devil's Palm** | Eerie post-E4 encounter following the entry warning text. |
| **Yohane's Umbreon** | `SPECIES_UMBREON` | *(Standard)* | Dark | Standard | Lv. 20 gift from **Yohane** | Knows a **custom move** *(ID `468+`; name, type, power, effect, animation TBD)*. |

---

## 4. Custom Areas

### Original Custom 3D Areas
1. **Rina's Room** *(Pre-E4)* — A new house placed in Sinnoh filled with tech, monitors, cables, and screens for **Rina Tennoji**.
2. **Yohane's Secret Spot** *(Early Pre-E4)* — Secret hideout/nook for **Yohane** and **Lailaps** *(exact area/map TBD)*.
3. **Replicant Village** *(Post-E4)* — Inspired by *NieR: Replicant*'s village plaza (ruined brick arches, fountain, grassy hills, Library overlooking the ridge). Hosts **Devola & Popola**, Lv. 50 grass patches (`Shade` Shuppet, `Lunar Tear` Roselia), and the hidden Lv. 70 `Chlorinated` Gallade encounter.
4. **Hidden Sea Mountain** *(Post-E4)* — Small island mountain tucked into one of Sinnoh's ocean Surf routes. Hosts **Suisei Hoshimachi**.
5. **Stellar Comet** *(Post-E4)* — Cosmic/starry area unlocked by helping Suisei. Hosts hovering **Lv. 80 Jirachi**.
6. **Ruined City** *(Ultra Endgame)* — Inspired by *Drakengard 3*'s final ruined cathedral city. Hosts **Zero** and **Mikhail**.
7. **Devil's Palm** *(Post-E4)* — Inspired by *JoJo's Bizarre Adventure: Steel Ball Run*. Entering immediately displays `"You feel as if you shouldn't be here"` and contains a static **Lv. 1 Shedinja**.

### Classic Remade Legendary Areas (Emerald & GSC in Platinum 3D Style)
> *Travel method to these classic areas (e.g., special ferry, Dimensional Rifts, or warp hub) is TBD.*

- **Platinum Native Events (already in `platinum.nds`, need in-world item placements / mini-stories):**
  - **Darkrai** (`Member Card` → Canalave Harbor Inn → Newmoon Island; *plus Yohane alternate route*)
  - **Shaymin** (`Oak's Letter` → Route 224 → Seabreak Path → Flower Paradise)
  - **Arceus** (`Azure Flute` → Spear Pillar → Hall of Origin)
  - **Rotom Forms** (`Secret Key` → Eterna Galactic Building room)
  - **Regirock / Regice / Registeel + Regigigas** (unlock the 3 Platinum ruins via an in-world item/mini-story rather than requiring a fateful-encounter event Regigigas)
  - **Manaphy & Phione** (new mini-story/NPC gifting the **Manaphy Egg**, since Platinum has no native Manaphy overworld encounter)
- **Classic Gen 1–3 Legendaries & Mythicals (via remade Emerald / GSC areas or thematic Sinnoh spots — exact split TBD):**
  - *Emerald:* **Sky Pillar** (Rayquaza), **Marine Cave** (Kyogre), **Terra Cave** (Groudon), **Birth Island** (Deoxys), **Faraway Island** (Mew), **Southern Island** (Latias & Latios)
  - *GSC:* **Whirl Islands** (Lugia), **Bell/Tin Tower** (Ho-Oh), **Ilex Forest Shrine** (Celebi), **Burned Tower / Shrines** (Raikou, Entei, Suicune), **Cerulean Cave** (Mewtwo)
  - *(Note: Articuno, Zapdos, and Moltres are already native post-National-Dex roamers in Platinum via Prof. Oak in Eterna City; Jirachi is placed in **Stellar Comet** via Suisei.)*

---

## 5. Known Technical Considerations to Handle During Implementation

1. **Level 101 Boss (`Aizen`'s Gallade):** Vanilla `MAX_POKEMON_LEVEL` is `100` (`sExpTables` indexes `0..100`). Requires a safe boss-only `level > 100` stat calculation path that avoids out-of-bounds XP table reads (the battle healthbox already supports 3-digit levels like `Lv100`).
2. **Distortion World Re-entry for Aizen:** After Giratina leaves Spear Pillar, vanilla Platinum closes the main Spear Pillar Distortion World; only the Turnback Cave Distortion World chamber (Griseous Orb room) stays accessible. Decide whether Aizen waits in that Turnback Cave room or whether beating Rukia re-opens a Spear Pillar portal.
3. **Custom Move (`468+`) & Custom Key Item (`468`, Hogyoku):** Vanilla Platinum ends at move `467` (`Shadow Force`) and item `467` (`Gracidea`). `u16` fields support `468+` inside VITAnum, with custom metadata/name/description/icon/effect hooks; saves carrying IDs `>= 468` are VITAnum-specific.
4. **Custom Overworld & Trainer Sprites:** Platinum does not ship overworld sprites for custom characters (Yohane, Live☆Twin/Evil★Twin, Rina, Maya, Devola, Popola, Suisei, Rukia, Zero, Aizen) or Gen 1–3 legendaries (Jirachi, Shedinja, Rayquaza, Kyogre, Groudon, Lugia, Ho-Oh, Mew, Deoxys, Celebi, Mewtwo, Lati@s, Beasts). All will be loaded via a native asset override layer (`ux0:data/VITAnum/custom/sprites/`).
5. **Custom 3D Map Safety:** Every custom map (`NSBMD`/`NSBTX`/collision `.per`, e.g., authored via Pokemon DS Map Studio) must handle save/reload inside the map, Fly/Teleport/Escape Rope rules, whiteout return points, and full 16:9 widescreen camera bounds (verifiable with `vitanum-fast`).

---

## 6. Phased Implementation Plan (Post-Base-Game Stability)

- **Phase 1 — Custom Content Core:** `VITANUM OPTIONS` toggle, sidecar progression save, unified `Vitanum_CustomVariant` system (palette, typing, Pokérus-slot badge, evolution lock), custom move/item `468+` hooks, Lv. 101 boss support, and external custom map/sprite loader.
- **Phase 2 — Existing-Map NPCs & Platinum Native Events:** Maya Fey, Rukia Kuchiki, Aizen Sosuke, Yohane (`Lailaps` + Umbreon + alt Darkrai), Live☆Twin / Evil★Twin Ki-sikil & Lil-la, and all Platinum native event legendaries + Manaphy Egg.
- **Phase 3 — Original Custom 3D Areas:** Build & verify one map at a time in Vita3K + Vita hardware (`Rina's Room` → `Devil's Palm` → `Replicant Village` → `Hidden Sea Mountain / Stellar Comet` → `Ruined City`).
- **Phase 4 — Classic Emerald & GSC Legendary Areas:** Travel hub/method + remade classic maps for all remaining Gen 1–3 legendaries.

---

## 7. Open TBDs to Flesh Out Later

- Additional custom areas, NPCs, or variant Pokémon not yet added.
- Exact map placement/entry points for Yohane, Rina's Room, Live☆Twin / Evil★Twin, Rukia, Replicant Village, Hidden Sea Mountain, Ruined City, Devil's Palm, and Aizen's Distortion World room.
- Umbreon's custom move (name, type, category, power/PP, effect, animation).
- Chlorinated Gallade's trigger action chain, typing, and moveset.
- Live☆Twin Mawile/Ralts exact natures & genders, plus Evil★Twin Lv. 80 team.
- Full team compositions for Rina, Rukia, Zero, and Aizen, and Maya Fey's exact shop stock.
- Travel method to the remade Emerald & GSC legendary areas.
