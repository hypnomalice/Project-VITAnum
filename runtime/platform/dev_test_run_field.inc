/* Native field/application launchers used by the guided test run. */
#include "applications/poffin_case/main.h"
#include "constants/field/map_load.h"
#include "constants/flavor.h"

extern const ApplicationManagerTemplate gPoffinCaseAppTemplate;

typedef struct {
    PoffinCase items;
    Party party;
    PoffinCaseAppData *app;
} DevTestPoffins;

static BOOL DevTestPoffinTask(FieldTask *task)
{
    DevTestPoffins *fixture = FieldTask_GetEnv(task);
    switch ((*FieldTask_GetState(task))++) {
    case 0:
        FieldTransition_FadeOutAndFinishMap(task);
        return FALSE;
    case 1:
        FieldTask_RunApplication(task, &gPoffinCaseAppTemplate, fixture->app);
        return FALSE;
    case 2:
        PoffinCaseAppData_Free(fixture->app);
        FieldTransition_StartMapAndFadeIn(task);
        return FALSE;
    default:
        Heap_Free(fixture);
        return TRUE;
    }
}

static BOOL DevTestLaunchPoffins(FieldSystem *field)
{
    DevTestPoffins *fixture = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*fixture));
    if (!fixture) return FALSE;
    Party_Init(&fixture->party);
    Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
    if (!mon) {
        Heap_Free(fixture);
        return FALSE;
    }
    Pokemon_InitWith(mon, SPECIES_TURTWIG, 10, 15, FALSE, 0, OTID_NOT_SHINY, 0);
    Party_AddPokemon(&fixture->party, mon);
    Heap_Free(mon);

    PoffinCase_Init(&fixture->items);
    u8 flavours[][FLAVOR_MAX] = {
        {24,0,0,0,0}, {0,19,0,0,0}, {0,0,16,0,0}, {0,0,0,20,0}, {0,0,0,0,22}, {16,11,0,0,0},
    };
    for (unsigned i = 0; i < sizeof(flavours) / sizeof(*flavours); ++i) {
        Poffin poffin;
        Poffin_MakePoffin(&poffin, flavours[i], 18 + i, FALSE);
        PoffinCase_AddPoffin(&fixture->items, &poffin);
    }
    fixture->app = PoffinCaseAppData_NewWithCase(field->saveData, &fixture->items, HEAP_ID_FIELD2);
    fixture->app->party = &fixture->party;
    FieldSystem_CreateTask(field, DevTestPoffinTask, fixture);
    return TRUE;
}

int Vitanum_AutoTestOpenPoffins(FieldSystem *field)
{
    return Vitanum_AutoTestEnabled() && DevTestLaunchPoffins(field);
}

static BOOL DevTestRouteTask(FieldTask *task)
{
    if ((*FieldTask_GetState(task))++ == 0) {
        FieldTask_StartMapChangeFull(task, MAP_HEADER_ROUTE_202, WARP_ID_NONE, 185, 829, FACE_DOWN);
        return FALSE;
    }
    return TRUE;
}

static BOOL DevTestWildTask(FieldTask *task)
{
    static int result;
    if ((*FieldTask_GetState(task))++ == 0) {
        result = 0;
        Encounter_NewVsSpeciesAtLevel(task, SPECIES_BIDOOF, 2, &result, FALSE);
        return FALSE;
    }
    return TRUE;
}

static void DevTestLaunchPending(FieldSystem *field)
{
    if (!sTestLaunch || sDev.active || sDev.releaseGate || !field || !field->playerAvatar
        || !field->runningFieldMap || !field->unk_04 || FieldSystem_IsRunningTask(field)) return;

    enum DevTestLaunch launch = sTestLaunch;
    sTestLaunch = TEST_MANUAL;
    if (field->mapLoadType != MAP_LOAD_TYPE_OVERWORLD) {
        sTestMessage = "Return to the regular overworld and press R to retry.";
        return;
    }
    if (launch == TEST_ROUTE) {
        FieldSystem_CreateTask(field, DevTestRouteTask, NULL);
    } else if (launch == TEST_WILD) {
        Party *party = SaveData_GetParty(field->saveData);
        unsigned needed = !strcmp(sTestChecks[sTestCursor].id, "battle-swap") ? 2 : 1;
        unsigned healthy = 0;
        for (int i = 0; i < Party_GetCurrentCount(party); ++i) {
            Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);
            if (!Pokemon_GetValue(mon, MON_DATA_IS_EGG, NULL) && Pokemon_GetValue(mon, MON_DATA_HP, NULL)) ++healthy;
        }
        if (healthy >= needed) FieldSystem_CreateTask(field, DevTestWildTask, NULL);
        else sTestMessage = "Heal or add Pokemon, then press R to retry.";
    } else if (launch == TEST_POFFINS) {
        if (!DevTestLaunchPoffins(field)) sTestMessage = "Could not allocate the Poffin fixture. Press R to retry.";
    } else if (!devRoomMap(field)) {
        if (launch != TEST_ROOM) sTestLaunch = launch;
        Vitanum_RequestDevRoomTeleport();
    } else if (launch != TEST_ROOM) {
        Vitanum_DevRoomScript(field, DEV_ROOM_SCRIPT + launch - TEST_COOK, NULL);
    }
}
