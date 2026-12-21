/* Included by auto_test.c. This runner only activates in the private Auto Test app. */
#define SWEEP_PLAN "auto-sweep.plan"
#define SWEEP_LOG "auto-sweep.log"

typedef struct SweepCase {
    char kind, name[104];
    int map, x, z, method, slot, variant, species, low, high;
} SweepCase;

enum SweepStep { SWEEP_IDLE, SWEEP_ARRIVE, SWEEP_BATTLE, SWEEP_STOPPED };
static enum SweepStep sSweepStep;
static SweepCase sSweep;
static FILE *sSweepPlan;
static unsigned sSweepIndex, sSweepPass, sSweepFail, sSweepReview;
static unsigned sSweepArrived, sSweepDeadline, sSweepInputFrame, sSweepSettled;
static int sSweepObservedSpecies, sSweepObservedLevel, sSweepBattleResult;
static int sSweepRequested = -1, sSweepFeaturesFirst;
static BOOL sSweepFirstParty;

extern BOOL Vitanum_AutoSweepWild(FieldSystem *, int method, int slot, int variant);
extern int Vitanum_AutoSuiteFinished(void);
extern void Vitanum_RequestSweepCapture(int index);
static BOOL sSweepBattleCaptured;

static BOOL SweepFileExists(const char *path)
{
    FILE *file = fopen(path, "r");
    if (!file) return FALSE;
    fclose(file);
    return TRUE;
}

static BOOL SweepFeaturesComplete(void)
{
    FILE *file = fopen("auto-suite.log", "r");
    if (!file) return FALSE;
    char line[288];
    BOOL complete = FALSE;
    while (fgets(line, sizeof(line), file)) {
        if (!strncmp(line, "COMPLETE suite ", 15)) {
            complete = TRUE;
            break;
        }
    }
    fclose(file);
    return complete;
}

static BOOL SweepRequested(void)
{
    if (sSweepRequested < 0) {
        sSweepRequested = SweepFileExists(SWEEP_PLAN);
        sSweepFeaturesFirst = sSweepRequested && SweepFileExists("auto-sweep.features")
            && !SweepFileExists(SWEEP_LOG) && !SweepFeaturesComplete();
    }
    return sSweepRequested;
}

static void SweepLog(const char *status, const char *detail)
{
    FILE *file = fopen(SWEEP_LOG, "a");
    if (!file) {
        Vitanum_Log("Auto sweep could not open its journal");
        sSweepStep = SWEEP_STOPPED;
        return;
    }
    fprintf(file, "%s %u %s %s\n", status, sSweepIndex, sSweep.name, detail);
    fclose(file);
}

static BOOL SweepRead(void)
{
    char line[224];
    if (!fgets(line, sizeof(line), sSweepPlan)) return FALSE;
    return sscanf(line, " %c %103s %d %d %d %d %d %d %d %d %d",
        &sSweep.kind, sSweep.name, &sSweep.map, &sSweep.x, &sSweep.z, &sSweep.method,
        &sSweep.slot, &sSweep.variant, &sSweep.species, &sSweep.low, &sSweep.high) == 11;
}

static void SweepOutcome(char status, const char *detail)
{
    SweepLog(status == 'P' ? "PASS" : status == 'F' ? "FAIL" : "REVIEW", detail);
    if (sSweepStep == SWEEP_STOPPED) return;
    if (status == 'P') ++sSweepPass;
    if (status == 'F') ++sSweepFail;
    if (status == 'V') ++sSweepReview;
    ++sSweepIndex;
    sSweepStep = SWEEP_IDLE;
}

static BOOL SweepOpen(void)
{
    sSweepPlan = fopen(SWEEP_PLAN, "r");
    if (!sSweepPlan) return FALSE;
    FILE *journal = fopen(SWEEP_LOG, "r");
    if (!journal) return TRUE;
    char line[256], state[16], name[104];
    unsigned index;
    BOOL interrupted = FALSE;
    while (fgets(line, sizeof(line), journal)) {
        if (sscanf(line, "%15s %u %103s", state, &index, name) != 3 || index != sSweepIndex) break;
        if (!strcmp(state, "COMPLETE")) {
            sSweepStep = SWEEP_STOPPED;
            break;
        }
        if (!interrupted && !SweepRead()) break;
        if (strcmp(name, sSweep.name)) break;
        if (!strcmp(state, "BEGIN")) {
            interrupted = TRUE;
            continue;
        }
        if (!strcmp(state, "PASS")) ++sSweepPass;
        else if (!strcmp(state, "FAIL")) ++sSweepFail;
        else if (!strcmp(state, "REVIEW")) ++sSweepReview;
        else break;
        ++sSweepIndex;
        interrupted = FALSE;
    }
    const BOOL valid = feof(journal) || sSweepStep == SWEEP_STOPPED;
    fclose(journal);
    if (interrupted && valid) SweepOutcome('F', "interrupted before recording a result");
    return valid;
}

#include "vars_flags.h"

// The normal entry scripts start battles or a cutscene before field input.
// Use their post-scene values only in the private generated test world.
// Older plans picked empty land padding instead of the cave's 0x08 floor.
static BOOL SweepPrepareStarkRoom(FieldSystem *field)
{
    if (sSweep.map != MAP_HEADER_STARK_MOUNTAIN_ROOM_1
        && sSweep.map != MAP_HEADER_STARK_MOUNTAIN_ROOM_3) return FALSE;
    VarsFlags *vars = SaveData_GetVarsFlags(field->saveData);
    if (sSweep.map == MAP_HEADER_STARK_MOUNTAIN_ROOM_1) {
        *VarsFlags_GetVarAddress(vars, VAR_STARK_MOUNTAIN_ROOM_1_STATE) = 1;
        VarsFlags_SetFlag(vars, FLAG_HIDE_STARK_MOUNTAIN_ROOM_1_TEAM_GALACTIC);
        if (sSweep.x == 42 && sSweep.z == 29) { sSweep.x = 20; sSweep.z = 27; }
    } else {
        *VarsFlags_GetVarAddress(vars, VAR_STARK_MOUNTAIN_ROOM_3_STATE) = 1;
        VarsFlags_SetFlag(vars, FLAG_HIDE_STARK_MOUNTAIN_ROOM_3_TEAM_GALACTIC);
        if (sSweep.x == 7 && sSweep.z == 23) sSweep.z = 15;
    }
    return TRUE;
}

static BOOL SweepMapTask(FieldTask *task)
{
    if ((*FieldTask_GetState(task))++ == 0) {
        FieldTask_StartMapChangeFull(task, sSweep.map, WARP_ID_NONE, sSweep.x, sSweep.z, FACE_DOWN);
        return FALSE;
    }
    return TRUE;
}

static BOOL SweepStaticTask(FieldTask *task)
{
    if ((*FieldTask_GetState(task))++ != 0) return TRUE;
    if (sSweep.method == 3)
        Encounter_NewVsGiratinaOrigin(task, sSweep.species, sSweep.low, &sSweepBattleResult, TRUE);
    else if (sSweep.method == 2)
        Encounter_NewFatefulVsSpeciesAtLevel(task, sSweep.species, sSweep.low, &sSweepBattleResult, TRUE);
    else
        Encounter_NewVsSpeciesAtLevel(task, sSweep.species, sSweep.low, &sSweepBattleResult, sSweep.method == 1);
    return FALSE;
}

static void SweepPrepareParty(FieldSystem *field)
{
    if (sSweepFirstParty) return;
    Party *party = SaveData_GetParty(field->saveData);
    Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
    Pokemon_InitWith(mon, SPECIES_CROBAT, 100, 31, TRUE, 0, OTID_NOT_SHINY, 0);
    Party_Init(party);
    Party_AddPokemon(party, mon);
    Heap_Free(mon);
    sSweepFirstParty = TRUE;
}

static void SweepField(FieldSystem *field)
{
    if (sSweepStep == SWEEP_STOPPED) return;
    if (!sSweepPlan && !SweepOpen()) {
        Vitanum_Log("Invalid sweep plan or journal");
        sSweepStep = SWEEP_STOPPED;
        return;
    }
    if (sSweepStep == SWEEP_STOPPED) return;
    if (sSweepStep == SWEEP_BATTLE) {
        char detail[100];
        snprintf(detail, sizeof(detail), "expected=%d:%d-%d observed=%d:%d returned-to-field boot-ms=%u",
            sSweep.species, sSweep.low, sSweep.high, sSweepObservedSpecies, sSweepObservedLevel,
            (unsigned)SDL_GetTicks());
        const BOOL ok = sSweepObservedSpecies == sSweep.species
            && sSweepObservedLevel >= sSweep.low && sSweepObservedLevel <= sSweep.high;
        SweepOutcome(ok ? 'P' : 'F', detail);
        return;
    }
    if (sSweepStep == SWEEP_IDLE) {
        if (!SweepRead()) {
            char total[100];
            strcpy(sSweep.name, "sweep");
            snprintf(total, sizeof(total), "pass=%u fail=%u review=%u", sSweepPass, sSweepFail, sSweepReview);
            SweepLog(feof(sSweepPlan) ? "COMPLETE" : "INVALID", total);
            fclose(sSweepPlan);
            sSweepPlan = NULL;
            sSweepStep = SWEEP_STOPPED;
            return;
        }
        if (sSweep.kind == 'V') {
            SweepOutcome('V', "needs a dedicated fixture");
            return;
        }
        sSweepDeadline = SDL_GetTicks() + 24000;
        sSweepArrived = SDL_GetTicks();
        sSweepSettled = 0;
        sSweepStep = SWEEP_ARRIVE;
        SweepLog("BEGIN", SweepPrepareStarkRoom(field) ? "post-scene fixture" : "running");
        if (sSweepStep == SWEEP_STOPPED) return;
        if (sSweep.kind == 'A' || field->location->mapHeaderID != sSweep.map)
            FieldSystem_CreateTask(field, SweepMapTask, NULL);
        return;
    }
    if (field->location->mapHeaderID != sSweep.map) {
        SweepOutcome('F', "destination map did not match");
        return;
    }
    if (!Vitanum_AutoSuiteView(QA_OVERWORLD) || ++sSweepSettled < 5) return;
    if (sSweep.kind == 'A') {
        if (sSweepSettled == 5) {
            Vitanum_RequestSweepCapture((int)sSweepIndex);
            return;
        }
        if (sSweepSettled < 7) return;
        char detail[96];
        snprintf(detail, sizeof(detail), "map=%d idle-field-ms=%u", sSweep.map,
            (unsigned)(SDL_GetTicks() - sSweepArrived));
        SweepOutcome('P', detail);
        return;
    }
    SweepPrepareParty(field);
    sSweepObservedSpecies = sSweepObservedLevel = 0;
    sSweepBattleResult = 0;
    sSweepBattleCaptured = FALSE;
    sSweepInputFrame = 0;
    sSweepDeadline = SDL_GetTicks() + 45000;
    sSweepStep = SWEEP_BATTLE;
    if (sSweep.kind == 'S')
        FieldSystem_CreateTask(field, SweepStaticTask, NULL);
    else if (!Vitanum_AutoSweepWild(field, sSweep.method, sSweep.slot, sSweep.variant))
        SweepOutcome('F', "loaded encounter table could not start battle");
}

static unsigned SweepInput(int *x, int *y)
{
    *x = *y = -1;
    if ((sSweepStep == SWEEP_ARRIVE || sSweepStep == SWEEP_BATTLE)
        && (s32)(SDL_GetTicks() - sSweepDeadline) >= 0) {
        SweepOutcome('F', "timeout waiting for the map or battle to return control");
        sSweepStep = SWEEP_STOPPED;
        GameRestart_Request();
        return 0;
    }
    if (sSweepStep != SWEEP_BATTLE) return 0;
    const unsigned phase = sSweepInputFrame++ % 24;
    if (sSweepObservedSpecies && sMode == VITANUM_BATTLE_ACTIONS
        && Vitanum_BattleControls()->lifetime) {
        if (!sSweepBattleCaptured) {
            Vitanum_RequestSweepCapture((int)sSweepIndex);
            sSweepBattleCaptured = TRUE;
        }
        if (phase < 4) {
            const VitanumBattleDockRect rect = Vitanum_BattleDockCell(VITANUM_BATTLE_ACTIONS, 3);
            *x = rect.x + rect.w / 2;
            *y = 420 + rect.y + rect.h / 2;
        }
        return 0;
    }
    return sSweepObservedSpecies && phase >= 8 && phase < 12 ? PAD_BUTTON_A : 0;
}
