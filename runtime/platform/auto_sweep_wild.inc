extern int Vitanum_AutoTestEnabled(void);
/* Called only by VITAQA001 when a private sweep plan is present. */
static BOOL SweepSpecialWild(FieldSystem *field, int method, int slot, int variant)
{
    if ((method == 5 && (slot < 0 || slot >= 6 || variant < 0 || variant >= NUM_HONEY_TREES * 3))
        || (method == 6 && !MapHeader_HasFeebasTiles(field->location->mapHeaderID))
        || (method == 7 && (slot < 0 || slot >= ROAMING_SLOT_MAX))) return FALSE;
    FieldBattleDTO *dto = FieldBattleDTO_New(HEAP_ID_FIELD2, method == 7 ? BATTLE_TYPE_ROAMER : BATTLE_TYPE_WILD_MON);
    FieldBattleDTO_Init(dto, field);
    SpecialEncounter *special = SaveData_GetSpecialEncounters(field->saveData);
    if (method == 5) {
        HoneyTree *tree = SpecialEncounter_GetHoneyTree(variant / 3, SpecialEncounter_GetPlayerHoneyTreeStates(special));
        HoneyTree previous = *tree;
        tree->encounterTableIndex = variant % 3;
        tree->encounterSlot = slot;
        CreateWildMon_HoneyTree(field, dto);
        *tree = previous;
    } else if (method == 6) {
        u8 low, high;
        int species;
        LoadFeebasLevelRange(&high, &low);
        LoadFeebasFromNARC(&species);
        FieldBattleDTO_SetWaterTerrain(dto);
        CreateWildMon_Scripted(field, species, low + LCRNG_RandMod(high - low + 1), dto);
    } else {
        Roamer *roamer = SpecialEncounter_GetRoamer(special, slot);
        Roamer previous = *roamer;
        const int route = SpecialEncounter_GetRoamerRouteIndex(special, slot);
        RoamingPokemon_ActivateSlot(field->saveData, slot);
        AddRoamerToEnemyParty(TrainerInfo_ID(SaveData_GetTrainerInfo(field->saveData)), roamer, dto);
        *roamer = previous;
        SpecialEncounter_SetRoamerRouteIndex(special, slot, route);
    }
    Encounter_NewVsWild(field, dto);
    return TRUE;
}

BOOL Vitanum_AutoSweepWild(FieldSystem *field, int method, int slot, int variant)
{
    if (!Vitanum_AutoTestEnabled()) return FALSE;
    if (method >= 5 && method <= 7) return SweepSpecialWild(field, method, slot, variant);
    const WildEncounters *data = MapHeaderData_GetWildEncounters(field);
    if (!data) return FALSE;
    const WaterEncounters *water[] = { &data->surfEncounters, &data->oldRodEncounters,
        &data->goodRodEncounters, &data->superRodEncounters };
    const int *grassVariants[] = { NULL, data->swarmEncounters, data->dayEncounters,
        data->nightEncounters, data->radarEncounters, data->dualSlotRubyEncounters,
        data->dualSlotSapphireEncounters, data->dualSlotEmeraldEncouters,
        data->dualSlotFireredEncounters, data->dualSlotLeafgreenEncounters };
    const int variantSlots[][4] = {{-1}, {0, 1, -1}, {2, 3, -1}, {2, 3, -1},
        {4, 5, 10, 11}, {8, 9, -1}, {8, 9, -1}, {8, 9, -1}, {8, 9, -1}, {8, 9, -1}};
    if (method < 0 || method > 4 || variant < 0 || variant == 10 || variant > 74 || slot < 0
        || slot >= (method ? MAX_WATER_ENCOUNTERS : MAX_GRASS_ENCOUNTERS)) return FALSE;
    EncounterSlot table[MAX_GRASS_ENCOUNTERS];
    int type = ENCOUNTER_TYPE_GRASS;
    if (method == 0) {
        if (!data->grassEncounters.encounterRate) return FALSE;
        for (int i = 0; i < MAX_GRASS_ENCOUNTERS; ++i) {
            const GrassEncounter *mon = &data->grassEncounters.encounters[i];
            table[i] = (EncounterSlot){mon->species, mon->level, mon->level};
        }
        if (variant >= 11) {
            const int daily = variant - 11;
            if (slot != 6 && slot != 7) return FALSE;
            if (MapHeader_IsTrophyGarden(field->location->mapHeaderID) && daily < 16) {
                int *species = NARC_AllocAtEndAndReadWholeMemberByIndexPair(NARC_INDEX_ARC__ENCDATA_EX, 8, HEAP_ID_FIELD1);
                table[slot].species = species[daily];
                Heap_Free(species);
            } else if (daily < 64 && field->location->mapHeaderID >= MAP_HEADER_GREAT_MARSH_1
                && field->location->mapHeaderID <= MAP_HEADER_GREAT_MARSH_6) {
                const unsigned area = field->location->mapHeaderID - MAP_HEADER_GREAT_MARSH_1;
                ReplaceGreatMarshDailyEncounters((daily % 32) << (5 * area), daily >= 32,
                    field->location->mapHeaderID, &table[6].species, &table[7].species);
            } else {
                return FALSE;
            }
        } else if (variant) {
            for (int i = 0; i < 4 && variantSlots[variant][i] >= 0; ++i)
                table[variantSlots[variant][i]].species = grassVariants[variant][i];
        }
    } else {
        const WaterEncounters *source = water[method - 1];
        if (!source->encounterRate) return FALSE;
        type = method == 1 ? ENCOUNTER_TYPE_SURF : ENCOUNTER_TYPE_FISHING;
        for (int i = 0; i < MAX_WATER_ENCOUNTERS; ++i) {
            const WaterEncounter *mon = &source->encounters[i];
            table[i] = (EncounterSlot){mon->species, mon->maxLevel, mon->minLevel};
        }
    }
    if (!table[slot].species || !table[slot].minLevel) return FALSE;
    Pokemon *lead = Party_GetPokemonBySlotIndex(SaveData_GetParty(field->saveData), 0);
    WildEncounters_FieldParams params;
    InitEncounterFieldParams(field, lead, (WildEncounters *)data, &params);
    params.repelActive = FALSE;
    params.ignoreAbilityBlock = TRUE;
    FieldBattleDTO *dto = FieldBattleDTO_New(HEAP_ID_FIELD2, BATTLE_TYPE_WILD_MON);
    FieldBattleDTO_Init(dto, field);
    if (method) FieldBattleDTO_SetWaterTerrain(dto);
    sAutoSweepSlot = slot;
    BOOL generated = TryGenerateWildMon(lead, method >= 2 ? method - 2 : 0xff, &params, table, type, 1, dto);
    sAutoSweepSlot = -1;
    if (generated) Encounter_NewVsWild(field, dto);
    else FieldBattleDTO_Free(dto);
    return generated;
}
