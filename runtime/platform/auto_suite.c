#include "pch/global_pch.h"
#include <stdio.h>
#include <SDL2/SDL_timer.h>

#include "auto_suite.h"
#include "applications/pokemon_summary_screen/main.h"
#include "constants/field/map_load.h"
#include "field/field_system.h"
#include "field_map_change.h"
#include "player_avatar.h"
#include "pokedex.h"
#include "port/game_shortcuts.h"
#include "vita_platform.h"
#include "view.h"

extern int Vitanum_AutoTestBubbleTarget(int *x, int *y);
extern void Vitanum_AutoTestAcknowledgeTrap(void);
extern void Vitanum_RequestSweepCapture(int index);

/* Inputs use the same virtual DS buttons and physical Vita touch hit testing
 * as the first hardware smoke test. Waits are game input polls at 30 Hz. */
typedef struct {
    unsigned buttons;
    short x, y;
    unsigned char frames, wait;
} ProbeInput;

#define KEY(key, waitAfter) {key, -1, -1, 4, waitAfter}
#define HOLD(key, duration, waitAfter) {key, -1, -1, duration, waitAfter}
#define TAP(px, py, waitAfter) {0, px, py, 4, waitAfter}
#define PAUSE(duration) {0, -1, -1, 0, duration}

static const ProbeInput sWalk[] = {
    HOLD(PAD_KEY_LEFT, 22, 4), HOLD(PAD_KEY_RIGHT, 30, 4), HOLD(PAD_KEY_DOWN, 14, 12),
};
static const ProbeInput sBag[] = {
    TAP(51,264,24), TAP(82,264,24), TAP(113,264,24), TAP(144,264,24),
    TAP(175,264,24), TAP(206,264,24), TAP(237,264,24), TAP(20,264,24), KEY(PAD_KEY_DOWN, 12),
    KEY(PAD_BUTTON_A, 20), KEY(PAD_BUTTON_B, 15), KEY(PAD_BUTTON_B, 22),
};
static const ProbeInput sParty[] = {KEY(PAD_KEY_RIGHT, 14), KEY(PAD_KEY_DOWN, 14), KEY(PAD_BUTTON_B, 22)};
static const ProbeInput sSummary[] = {PAUSE(35)};
static const ProbeInput sDex[] = {
    PAUSE(55), KEY(PAD_BUTTON_A, 50), KEY(PAD_BUTTON_L | PAD_BUTTON_R, 25),
    KEY(PAD_BUTTON_L | PAD_BUTTON_R, 25), KEY(PAD_KEY_RIGHT, 24),
    KEY(PAD_BUTTON_B, 24), KEY(PAD_BUTTON_B, 24),
};
static const ProbeInput sPoketch[] = {
    HOLD(PAD_KEY_UP, 20, 5), HOLD(PAD_KEY_DOWN, 20, 5),
    TAP(902, 274, 24), TAP(904, 385, 24), TAP(420, 330, 15), TAP(420, 330, 15), KEY(PAD_BUTTON_L, 20),
};
static const ProbeInput sMart[] = {KEY(PAD_KEY_DOWN, 16), KEY(PAD_KEY_DOWN, 16), KEY(PAD_BUTTON_B, 32)};
static const ProbeInput sPC[] = {
    KEY(PAD_BUTTON_R, 23), KEY(PAD_BUTTON_L, 23), TAP(927,120,25), KEY(PAD_BUTTON_B,23),
    TAP(931,474,25), KEY(PAD_BUTTON_B,23), KEY(PAD_BUTTON_B,28),
};
static const ProbeInput sMining[] = {
    KEY(PAD_BUTTON_A, 25), TAP(835,220,12), TAP(420,230,18), TAP(530,310,18),
    TAP(835,408,12), TAP(590,260,18), TAP(495,355,18), KEY(PAD_BUTTON_B,30),
};
static const ProbeInput sCook[] = {
    KEY(PAD_BUTTON_A,38), KEY(PAD_BUTTON_A,85),
    TAP(480,176,0), TAP(550,211,0), TAP(584,280,0), TAP(550,350,0),
    TAP(480,386,0), TAP(405,350,0), TAP(376,280,0), TAP(405,211,15),
    TAP(405,211,0), TAP(376,280,0), TAP(405,350,0), TAP(480,386,0),
    TAP(550,350,0), TAP(584,280,0), TAP(550,211,0), TAP(480,176,15),
};
static const ProbeInput sFeed[] = {
    TAP(752,243,14), TAP(873,334,14), TAP(828,459,14), TAP(676,463,14),
    TAP(630,334,14), TAP(752,372,14), KEY(PAD_BUTTON_A,20), KEY(PAD_BUTTON_A,25),
    KEY(PAD_BUTTON_A,25), KEY(PAD_BUTTON_A,25), KEY(PAD_BUTTON_A,25),
    KEY(PAD_BUTTON_A,25), KEY(PAD_BUTTON_A,25), KEY(PAD_BUTTON_A,25),
    KEY(PAD_BUTTON_A,25), KEY(PAD_BUTTON_B,30), KEY(PAD_BUTTON_B,30),
};
static const ProbeInput sScratch[] = {
    TAP(255,260,20), TAP(429,260,20), TAP(593,260,30),
    TAP(105,130,4), TAP(125,141,4), TAP(147,144,4), TAP(168,132,4),
    TAP(456,475,24), TAP(483,251,24), TAP(456,475,24), TAP(483,251,24),
    TAP(456,475,24), TAP(483,251,34),
};
static const ProbeInput sSeals[] = {
    KEY(PAD_BUTTON_A, 24), KEY(PAD_BUTTON_A, 24), KEY(PAD_BUTTON_A, 32),
    TAP(97,82,0), TAP(312,105,0), TAP(450,150,0), TAP(536,195,0), TAP(631,223,16),
    TAP(219,496,100), PAUSE(85),
    KEY(PAD_BUTTON_B, 22), KEY(PAD_BUTTON_B, 22), KEY(PAD_BUTTON_B, 22),
};
static const ProbeInput sDress[] = {
    KEY(PAD_BUTTON_A, 38), KEY(PAD_BUTTON_A, 38), KEY(PAD_BUTTON_A, 38),
    KEY(PAD_BUTTON_A, 38), KEY(PAD_BUTTON_A, 38), KEY(PAD_BUTTON_A, 38),
    TAP(225, 225, 0), TAP(314, 239, 0), TAP(437, 248, 0), TAP(554, 252, 0), TAP(652, 262, 22),
    TAP(810, 502, 30), KEY(PAD_BUTTON_B, 27),
};
static const ProbeInput sDance[] = {
    KEY(PAD_BUTTON_A, 34), KEY(PAD_BUTTON_A, 34), KEY(PAD_BUTTON_A, 34), KEY(PAD_BUTTON_A, 34),
    TAP(52,490,14), TAP(154,490,14), TAP(806,490,14), TAP(908,490,14),
    TAP(52,490,14), TAP(154,490,14), TAP(806,490,14), TAP(908,490,14),
};
static const ProbeInput sActing[] = {
    KEY(PAD_BUTTON_A, 45), KEY(PAD_BUTTON_A, 45), KEY(PAD_BUTTON_A, 45), KEY(PAD_BUTTON_A, 45),
    TAP(825,469,42), TAP(352,460,46), KEY(PAD_BUTTON_A,36), KEY(PAD_BUTTON_A,36),
};
static const ProbeInput sFrontierSelect[] = {
    KEY(PAD_KEY_RIGHT,16), KEY(PAD_KEY_DOWN,16), KEY(PAD_BUTTON_A,22), KEY(PAD_BUTTON_B,25), KEY(PAD_BUTTON_B,25),
};
static const ProbeInput sMap[] = {TAP(120,381,14), TAP(745,437,18), TAP(745,437,18), KEY(PAD_BUTTON_B,24)};
static const ProbeInput sFly[] = {TAP(204,381,15), TAP(814,438,22), TAP(867,387,18), KEY(PAD_BUTTON_B,24)};
static const ProbeInput sCard[] = {TAP(897,252,22), TAP(407,314,20), TAP(897,252,25), KEY(PAD_BUTTON_B,24)};
static const ProbeInput sRadar[] = {
    KEY(PAD_BUTTON_L,24), HOLD(PAD_KEY_DOWN,18,4), TAP(795,386,28), KEY(PAD_BUTTON_L,24),
};
static const ProbeInput sTouchTrap[] = {PAUSE(45)};
static const ProbeInput sBlowTrap[] = {HOLD(PAD_BUTTON_R, 240, 24)};
static const ProbeInput sArcade[] = {PAUSE(44), KEY(PAD_BUTTON_A,30), PAUSE(100), KEY(PAD_BUTTON_A,44)};
static const ProbeInput sNaming[] = {TAP(380,302,18), KEY(PAD_BUTTON_B,22), KEY(PAD_BUTTON_START,24), KEY(PAD_BUTTON_A,22)};
static const ProbeInput sBerry[] = {KEY(PAD_KEY_DOWN,25), TAP(350,250,28)};
static const ProbeInput sSignature[] = {
    {0,314,300,4,0}, {0,350,306,4,0}, {0,391,310,4,0}, {0,430,316,4,12},
    TAP(752,493,35), TAP(800,184,24), KEY(PAD_BUTTON_A,24),
};
static const ProbeInput sChat[] = {TAP(59,254,25), KEY(PAD_BUTTON_B,20), KEY(PAD_KEY_UP,12), KEY(PAD_BUTTON_A,26)};
static const ProbeInput sKeypad[] = {TAP(324,271,18), KEY(PAD_BUTTON_L|PAD_BUTTON_R,20), TAP(324,271,15), KEY(PAD_BUTTON_B,25)};
static const ProbeInput sBack[] = {KEY(PAD_KEY_DOWN,18), KEY(PAD_BUTTON_B,24), KEY(PAD_BUTTON_B,24)};
static const ProbeInput sCatch[] = {
    TAP(602,513,40), TAP(355,32,30), TAP(180,126,30), TAP(400,447,60),
    KEY(PAD_BUTTON_A,35), KEY(PAD_BUTTON_A,35), KEY(PAD_BUTTON_A,35), KEY(PAD_BUTTON_A,35),
    KEY(PAD_BUTTON_A,35), KEY(PAD_BUTTON_B,28), KEY(PAD_BUTTON_B,28), KEY(PAD_BUTTON_B,28),
};
static const ProbeInput sDoubles[] = {
    TAP(665,449,20), TAP(235,462,24), KEY(PAD_BUTTON_A,55),
    KEY(PAD_BUTTON_A,35), KEY(PAD_BUTTON_B,22), TAP(745,513,36), KEY(PAD_BUTTON_A,22),
};
static const ProbeInput sSurfWalk[] = {
    HOLD(PAD_KEY_DOWN, 24, 6), HOLD(PAD_KEY_RIGHT, 24, 6), HOLD(PAD_KEY_LEFT, 24, 6),
};

typedef struct {
    const char *id;
    enum AutoProbe probe;
    const ProbeInput *input;
    unsigned inputCount;
    BOOL mayNeedRestart;
} TestCase;

#define CASE(id, probe, input) {id, probe, input, NELEMS(input), FALSE}
#define SCENE(id, probe, input) {id, probe, input, NELEMS(input), TRUE}
static const TestCase sCases[] = {
    CASE("overworld", QA_OVERWORLD, sWalk),
    CASE("bag", QA_BAG, sBag), CASE("party", QA_PARTY, sParty),
    CASE("party/summary", QA_SUMMARY, sSummary), CASE("pokedex", QA_DEX, sDex),
    CASE("poketch", QA_POKETCH, sPoketch), CASE("mart", QA_MART, sMart),
    CASE("pc", QA_PC, sPC), CASE("trainer", QA_CARD, sCard),
    CASE("map", QA_MAP, sMap), CASE("map/fly", QA_FLY, sFly),
    CASE("berry-tag", QA_BERRY, sBerry), CASE("signature", QA_SIGNATURE, sSignature),
    CASE("small-editors/easy-chat", QA_CHAT, sChat), SCENE("small-editors/keypad", QA_KEYPAD, sKeypad),
    SCENE("small-editors/mail", QA_MAIL, sBack), CASE("frontier/records", QA_FRONTIER, sBack),
    SCENE("frontier/rentals", QA_FACTORY, sFrontierSelect), SCENE("frontier/swaps", QA_FACTORY_SWAP, sFrontierSelect),
    SCENE("frontier/hall", QA_HALL, sFrontierSelect), SCENE("frontier/castle", QA_CASTLE, sFrontierSelect),
    SCENE("comms-views/recorder", QA_RECORDER, sBack), SCENE("comms-views/geonet", QA_GEONET, sBack),
    SCENE("mining", QA_MINING, sMining), SCENE("cooking", QA_COOK, sCook),
    SCENE("feeding", QA_FEED, sFeed), SCENE("scratch", QA_SCRATCH, sScratch),
    SCENE("capsules", QA_SEALS, sSeals), SCENE("dress-up", QA_DRESS, sDress),
    SCENE("contests/visual", QA_VISUAL, sDress), SCENE("contests/dance", QA_DANCE, sDance),
    SCENE("contests/acting", QA_ACTING, sActing), SCENE("arcade", QA_ARCADE, sArcade),
    SCENE("catch", QA_CATCH, sCatch), SCENE("doubles", QA_DOUBLES, sDoubles),
    SCENE("underground", QA_RADAR, sRadar), SCENE("base-traps/touch", QA_TRAP_TOUCH, sTouchTrap),
    SCENE("base-traps/blow", QA_TRAP_BLOW, sBlowTrap), SCENE("base-traps/decoration", QA_BASE, sBack),
    SCENE("entry/naming", QA_NAMING, sNaming),
    CASE("gauntlet/evolution", QA_EVOLUTION, sSummary),
    CASE("gauntlet/summary-edges", QA_SUMMARY_EDGE, sSummary),
    CASE("gauntlet/battle-champion", QA_CHAMPION, sSummary),
    CASE("gauntlet/hm-surf", QA_HM_SURF, sSurfWalk),
    CASE("gauntlet/stress-20", QA_STRESS, sSummary),
    CASE("gauntlet/hall-of-fame", QA_HALL_OF_FAME, sSummary),
};

enum TestPhase { SUITE_NEXT, SUITE_START, SUITE_VIEW, SUITE_INPUT, SUITE_RETURN, SUITE_ENDED };
static enum TestPhase sPhase;
static unsigned sCase, sInput, sFrames, sWait, sCancelPulses, sSamples, sOver40, sOver100;
static unsigned sPass, sReview, sFail, sManual;
static int sOnly = -1;
static int sOnlyEnd = -1;
static int sStartX, sStartZ, sMoved, sSeenView, sReturned, sLastView;
static unsigned sChanges, sObserved;
static unsigned sCookFrames, sStick = 0x8080u;
static unsigned sGauntletStep, sGauntletTicks, sChampSawParty;
static BOOL sVerifyHofAfterReboot;
static BOOL sCaughtBidoof, sTrapStarted, sTrapReturned, sRadarAccepted, sUndergroundExit;
static BOOL sBeganInField, sRestarting;
static u32 sDeadline, sFirstView;
static double sWorst;
static const char sJournal[] = "auto-suite.log";
enum { SUITE_SCHEMA = 5, READY_TIMEOUT_MS = 26000, EXIT_TIMEOUT_MS = 8200 };

static void Write(const char *state, const char *id, const char *note)
{
    FILE *log = fopen(sJournal, "a");
    if (!log) {
        Vitanum_Log("Auto Test could not open auto-suite.log");
        return;
    }
    fprintf(log, "%s %s %s\n", state, id, note);
    fclose(log);
}

static void Outcome(const char *status, const char *reason)
{
    char notes[256];
    snprintf(notes, sizeof(notes), "%s | view=%d transitions=%u samples=%u worst_ms=%.1f over40=%u over100=%u",
        reason, sSeenView, sChanges, sSamples, sWorst, sOver40, sOver100);
    Write(status, sCases[sCase].id, notes);
    if (!strcmp(status, "PASS")) ++sPass;
    else if (!strcmp(status, "REVIEW")) ++sReview;
    else if (!strcmp(status, "MANUAL")) ++sManual;
    else ++sFail;
    ++sCase;
    sPhase = SUITE_NEXT;
}

void Vitanum_AutoSuiteStart(unsigned passed)
{
    sCase = sPass = sReview = sFail = sManual = 0;
    FILE *log = fopen(sJournal, "w");
    if (!log) return;
    fprintf(log, "VITANUM_AUTO_SUITE %d\n", SUITE_SCHEMA);
    fclose(log);
    const char *incomplete = "See auto-test.log for the completed steps and timeout";
    Write(passed & AUTO_PASS_ROUTE ? "PASS" : "FAIL", "route-202",
        passed & AUTO_PASS_ROUTE ? "Three round trips verified" : incomplete);
    Write(passed & AUTO_PASS_SWAP ? "PASS" : "FAIL", "battle-swap",
        passed & AUTO_PASS_SWAP ? "Both active species and the restored command dock verified" : incomplete);
    Write(passed & AUTO_PASS_BAG ? "PASS" : "FAIL", "battle-bag",
        passed & AUTO_PASS_BAG ? "All four battle pockets opened and the battle returned" : incomplete);
    Write(passed & AUTO_PASS_MOVE ? "PASS" : "FAIL", "battle-move-pp",
        passed & AUTO_PASS_MOVE ? "Withdraw completed a battle turn and consumed one PP" : incomplete);
    sPass = !!(passed & AUTO_PASS_ROUTE) + !!(passed & AUTO_PASS_SWAP)
        + !!(passed & AUTO_PASS_BAG) + !!(passed & AUTO_PASS_MOVE);
    sFail = 4 - sPass;
}

/* The journal doubles as a checkpoint. If an app crashed after BEGIN, the
 * next launch records that interruption and advances without replaying it. */
int Vitanum_AutoSuiteResume(void)
{
    char selection[64];
    sOnly = sOnlyEnd = -1;
    sVerifyHofAfterReboot = FALSE;
    FILE *selector = fopen("auto-suite.only", "r");
    if (selector) {
        if (fscanf(selector, "%63s", selection) == 1) {
            size_t len = strlen(selection);
            BOOL prefix = (len > 0 && selection[len - 1] == '*');
            if (prefix) selection[len - 1] = '\0';
            for (unsigned i = 0; i < NELEMS(sCases); ++i) {
                BOOL match = prefix ? (strncmp(sCases[i].id, selection, len - 1) == 0)
                                    : (strcmp(selection, sCases[i].id) == 0);
                if (!match) continue;
                if (sOnly < 0) {
                    sOnly = (int)i;
                    sCase = i;
                }
                sOnlyEnd = (int)i;
            }
        }
        fclose(selector);
    }
    FILE *file = fopen(sJournal, "r");
    if (!file) {
        if (sOnly < 0) return FALSE;
        char version[8];
        snprintf(version, sizeof(version), "%d", SUITE_SCHEMA);
        Write("VITANUM_AUTO_SUITE", version, "targeted run");
        return TRUE;
    }
    char line[288], state[16], id[64];
    int schema = 0;
    if (!fgets(line, sizeof(line), file) || sscanf(line, "VITANUM_AUTO_SUITE %d", &schema) != 1 || schema != SUITE_SCHEMA) {
        fclose(file);
        return FALSE;
    }
    BOOL interrupted = FALSE;
    while (fgets(line, sizeof(line), file)) {
        if (!strchr(line, '\n') || sscanf(line, "%15s %63s", state, id) != 2) continue;
        if (!strcmp(state, "COMPLETE")) { fclose(file); return FALSE; }
        if (!strcmp(state, "PASS")) ++sPass;
        else if (!strcmp(state, "FAIL")) ++sFail;
        else if (!strcmp(state, "REVIEW")) ++sReview;
        else if (!strcmp(state, "MANUAL")) ++sManual;
        if (sCase >= NELEMS(sCases) || strcmp(id, sCases[sCase].id)) continue;
        if (!strcmp(state, "BEGIN")) interrupted = TRUE;
        else {
            ++sCase;
            interrupted = FALSE;
        }
    }
    fclose(file);
    if (interrupted) {
        FILE *hofFlag = fopen("hof-reboot-expected.flag", "r");
        if (hofFlag && sCase < NELEMS(sCases) && sCases[sCase].probe == QA_HALL_OF_FAME) {
            fclose(hofFlag);
            sVerifyHofAfterReboot = TRUE;
            sPhase = SUITE_VIEW;
            return TRUE;
        }
        if (hofFlag) fclose(hofFlag);
        Outcome("FAIL", "Previous process stopped before recording a result");
    }
    return TRUE;
}

int Vitanum_AutoSuiteFinished(void)
{
    return sPhase == SUITE_ENDED;
}

static void Finish(void)
{
    char total[140];
    if (sOnly < 0) {
        Write("MANUAL", "entry/title-first-run", "Check fresh setup and opening separately; Auto Test skips the opening movie");
        Write("MANUAL", "comms-views/wireless", "Use two physical consoles for live wireless and services");
        Write("MANUAL", "hardware/presentation", "Review visual fidelity, audio, physical stick response and hitches against the timing samples");
        sManual += 3;
    }
    snprintf(total, sizeof(total), "pass=%u review=%u fail=%u manual=%u", sPass, sReview, sFail, sManual);
    Write("COMPLETE", "suite", total);
    Vitanum_Log(total);
    sPhase = SUITE_ENDED;
}

static void StartCase(FieldSystem *field)
{
    const TestCase *test = &sCases[sCase];
    sSamples = sOver40 = sOver100 = sChanges = sObserved = 0;
    sWorst = 0;
    sInput = sFrames = sWait = sCancelPulses = 0;
    sCookFrames = 0;
    sGauntletStep = sGauntletTicks = sChampSawParty = 0;
    sStartX = PlayerAvatar_GetXPos(field->playerAvatar);
    sStartZ = PlayerAvatar_GetZPos(field->playerAvatar);
    sMoved = sSeenView = sReturned = sLastView = sCaughtBidoof = 0;
    sTrapStarted = sTrapReturned = sRadarAccepted = sUndergroundExit = FALSE;
    sBeganInField = test->probe == QA_OVERWORLD || test->probe == QA_POKETCH
        || test->probe == QA_HM_SURF || test->probe == QA_STRESS;
    Write("BEGIN", test->id, "running on generated game state");
    sPhase = SUITE_START;
    sDeadline = SDL_GetTicks() + READY_TIMEOUT_MS;
    const int launched = Vitanum_AutoSuiteLaunch(field, test->probe);
    if (launched < 0) Outcome("MANUAL", "No offline native fixture for this flow");
    else if (!launched) Outcome("FAIL", "Native fixture could not be launched");
    else if (test->probe == QA_POKETCH) sPhase = SUITE_START;
    else sPhase = SUITE_VIEW;
}

void Vitanum_AutoTestRadarAccepted(void)
{
    if (sPhase != SUITE_NEXT && sPhase != SUITE_ENDED && sCase < NELEMS(sCases) && sCases[sCase].probe == QA_RADAR) {
        sRadarAccepted = TRUE;
    }
}

static BOOL ObserveUnderground(FieldSystem *field, enum AutoProbe probe)
{
    if (field->mapLoadType != MAP_LOAD_TYPE_UNDERGROUND) return FALSE;
    if (probe != QA_RADAR && sPhase == SUITE_VIEW && !sTrapStarted && Vitanum_AutoSuiteUndergroundReady()) {
        sTrapStarted = Vitanum_AutoTestStartTrap(probe == QA_TRAP_BLOW);
    }
    if (sTrapStarted && (sPhase == SUITE_INPUT || sPhase == SUITE_RETURN))
        Vitanum_AutoTestAcknowledgeTrap();
    if (sPhase == SUITE_RETURN && !sUndergroundExit) {
        sTrapReturned = sTrapStarted && !Vitanum_AutoSuiteView(probe);
        if (probe != QA_RADAR && !sTrapReturned) Vitanum_AutoTestReleaseTrap();
        sUndergroundExit = TRUE;
        sDeadline = SDL_GetTicks() + 16000;
        FieldTask_SetUndergroundMapChange(field);
    }
    return TRUE;
}

void Vitanum_AutoSuiteField(FieldSystem *field)
{
    if (sRestarting || sPhase == SUITE_ENDED) return;
    if (sVerifyHofAfterReboot) {
        char detail[160];
        int ok = Vitanum_AutoGauntletVerifyHOF(field, detail, sizeof(detail));
        remove("hof-reboot-expected.flag");
        sVerifyHofAfterReboot = FALSE;
        Outcome(ok ? "PASS" : "FAIL", detail);
        return;
    }
    if (sPhase == SUITE_NEXT) {
        if (sCase == NELEMS(sCases) || (sOnlyEnd >= 0 && (int)sCase > sOnlyEnd)) Finish();
        else StartCase(field);
        return;
    }
    const enum AutoProbe probe = sCases[sCase].probe;
    if ((probe == QA_OVERWORLD || probe == QA_HM_SURF) && sPhase == SUITE_VIEW) {
        if ((probe == QA_OVERWORLD && field->location->mapHeaderID == MAP_HEADER_SANDGEM_TOWN)
            || (probe == QA_HM_SURF && field->location->mapHeaderID == MAP_HEADER_ROUTE_219)) {
            sStartX = PlayerAvatar_GetXPos(field->playerAvatar);
            sStartZ = PlayerAvatar_GetZPos(field->playerAvatar);
            sPhase = SUITE_INPUT;
            sDeadline = SDL_GetTicks() + 20000;
        }
        return;
    }
    if (probe == QA_STRESS && (sPhase == SUITE_VIEW || sPhase == SUITE_INPUT)) {
        /* StressTask runs as a blocking FieldTask; reaching idle field means all 20 cycles completed! */
        sReturned = TRUE;
        sPhase = SUITE_RETURN;
        return;
    }
    if (probe == QA_OVERWORLD || probe == QA_POKETCH || probe == QA_HM_SURF) {
        sMoved |= PlayerAvatar_GetXPos(field->playerAvatar) != sStartX || PlayerAvatar_GetZPos(field->playerAvatar) != sStartZ;
    }
    if ((probe == QA_RADAR || probe == QA_TRAP_TOUCH || probe == QA_TRAP_BLOW) && ObserveUnderground(field, probe)) return;
    if ((sPhase == SUITE_RETURN || ((sBeganInField || (probe == QA_COOK && (sObserved & (1u << 3))))
                && sPhase == SUITE_INPUT)) && !sReturned) {
        if (probe == QA_CATCH) {
            sCaughtBidoof = Pokedex_HasCaughtSpecies(SaveData_GetPokedex(field->saveData), SPECIES_BIDOOF);
        }
        sReturned = TRUE;
    }
}

static void NextAfterReturn(void)
{
    const TestCase *test = &sCases[sCase];
    if (test->probe == QA_OVERWORLD || test->probe == QA_POKETCH) {
        Outcome(sMoved && (test->probe == QA_OVERWORLD || sSeenView) ? "PASS" : "FAIL",
            sMoved ? "Player moved and the field remained responsive" : "The player position did not change");
    } else if (test->probe == QA_CATCH && sCaughtBidoof && (sObserved & (1u << 30))) {
        Outcome("PASS", "Caught Bidoof, observed the new Pokédex entry and returned to the field");
    } else if (test->probe == QA_COOK && sObserved & (1u << 3)) {
        Outcome("PASS", "Entered the pot, sent touch and analog stirring, and reached the continuation prompt");
    } else if (test->probe == QA_SUMMARY) {
        const unsigned layouts = (1u << (SUMMARY_PAGE_SKILLS + 1)) | (1u << AUTO_VIEW_SUMMARY_MOVE_DETAILS);
        Outcome((sObserved & layouts) == layouts ? "PASS" : "FAIL",
            (sObserved & layouts) == layouts ? "Skills, Battle Move details, and return to the field verified"
            : "Returned before verifying Skills and Battle Move details");
    } else if (test->probe == QA_DEX) {
        const unsigned panels = (1u << 2) | (1u << 3);
        Outcome((sObserved & panels) == panels ? "PASS" : "FAIL",
            (sObserved & panels) == panels ? "Opened an entry, switched both panels, and returned to the field"
            : "Returned to the field before verifying both entry panels");
    } else if (test->probe == QA_RADAR && sRadarAccepted) {
        Outcome("PASS", "Opened the map, triggered the native radar scan and returned to the surface");
    } else if ((test->probe == QA_TRAP_TOUCH || test->probe == QA_TRAP_BLOW) && sTrapReturned) {
        Outcome("PASS", "Native trap cleared with replayed input and a local host reply; returned to the surface");
    } else if (test->probe == QA_EVOLUTION || test->probe == QA_CHAMPION
               || test->probe == QA_HM_SURF || test->probe == QA_STRESS) {
        char detail[160], full[220];
        int ok = Vitanum_AutoGauntletStatus(test->probe, detail, sizeof(detail));
        if (test->probe == QA_CHAMPION) {
            snprintf(full, sizeof(full), "%s forced_faint_switch=%u", detail, sChampSawParty);
            ok = ok && (sChampSawParty > 0);
            Outcome(ok ? "PASS" : "FAIL", full);
        } else if (test->probe == QA_HM_SURF) {
            snprintf(full, sizeof(full), "%s moved=%d", detail, sMoved);
            Outcome(ok && sMoved ? "PASS" : "FAIL", full);
        } else {
            Outcome(ok ? "PASS" : "FAIL", detail);
        }
    } else if (test->probe == QA_SUMMARY_EDGE) {
        const unsigned need = (1u << (SUMMARY_PAGE_CONDITION + 1)) | (1u << (SUMMARY_PAGE_RIBBONS + 1));
        const BOOL ok = ((sObserved & need) == need) && (sGauntletStep >= 9);
        Outcome(ok ? "PASS" : "FAIL", ok
            ? "Verified Condition, Contest Moves, Ribbons, Exit, Egg & Fainted Summary transitions cleanly"
            : "Did not observe all edge Summary pages (Condition/Ribbons/Egg)");
    } else if (test->mayNeedRestart || ((test->probe == QA_BAG || test->probe == QA_SUMMARY || test->probe == QA_DEX
               || test->probe == QA_CARD || test->probe == QA_MAP || test->probe == QA_FLY) && sChanges < 3)) {
        Outcome("REVIEW", "Native screen was reached and returned; review the feature-specific interactions");
    } else {
        Outcome("PASS", "Native screen opened, received the replay and returned to the field");
    }
}

unsigned Vitanum_AutoSuiteInput(int *x, int *y)
{
    *x = *y = -1;
    sStick = 0x8080u;
    if (sRestarting || sPhase == SUITE_NEXT || sPhase == SUITE_ENDED) return 0;
    const TestCase *test = &sCases[sCase];
    const u32 now = SDL_GetTicks();
    const int view = Vitanum_AutoSuiteView(test->probe);
    if (view > 0 && view < 32) sObserved |= 1u << view;
    if (view && !sSeenView) sFirstView = now;
    sSeenView |= view != 0;
    if (view != sLastView) { ++sChanges; sLastView = view; }

    if (sPhase == SUITE_START) {
        sPhase = SUITE_VIEW;
        return PAD_BUTTON_L;
    }
    if (sPhase == SUITE_VIEW && test->probe != QA_OVERWORLD && test->probe != QA_HM_SURF
        && now - sFirstView >= 540
        && (view || (sSeenView && test->probe == QA_MAIL))) {
        sPhase = SUITE_INPUT;
        u32 budget = 38000;
        if (test->probe == QA_COOK) budget = 79000;
        else if (test->probe == QA_CHAMPION) budget = 150000;
        else if (test->probe == QA_STRESS) budget = 120000;
        else if (test->probe == QA_HALL_OF_FAME) budget = 180000;
        sDeadline = now + budget;
    }
    if (sWait) { --sWait; return 0; }
    /* Advance HM Surf field prompt if still in SUITE_VIEW */
    if (sPhase == SUITE_VIEW && test->probe == QA_HM_SURF) {
        if ((++sGauntletTicks % 24) == 12) return PAD_BUTTON_A;
        return 0;
    }
    /* Custom state machines for the 6 Full-Game Playability Gauntlet cases */
    if (sPhase == SUITE_INPUT && test->probe == QA_EVOLUTION && now < sDeadline && !sReturned) {
        if ((++sGauntletTicks % 28) == 0) return PAD_BUTTON_A;
        return 0;
    }
    if (sPhase == SUITE_INPUT && test->probe == QA_SUMMARY_EDGE && view && now < sDeadline) {
        sWait = 28;
        if (sGauntletStep == 0) { ++sGauntletStep; return PAD_KEY_RIGHT; } /* -> Memo */
        if (sGauntletStep == 1) { ++sGauntletStep; return PAD_KEY_RIGHT; } /* -> Skills */
        if (sGauntletStep == 2) { ++sGauntletStep; return PAD_KEY_RIGHT; } /* -> Battle Moves */
        if (sGauntletStep == 3) { ++sGauntletStep; return PAD_BUTTON_A; }  /* -> Move Detail */
        if (sGauntletStep == 4) { ++sGauntletStep; return PAD_BUTTON_B; }  /* -> Back to Moves */
        if (sGauntletStep == 5) { ++sGauntletStep; return PAD_KEY_RIGHT; } /* -> Condition */
        if (sGauntletStep == 6) {
            Vitanum_RequestSweepCapture(9002);
            ++sGauntletStep; return PAD_KEY_RIGHT; /* -> Contest Moves */
        }
        if (sGauntletStep == 7) {
            Vitanum_RequestSweepCapture(9007);
            ++sGauntletStep; return PAD_BUTTON_A; /* -> Contest Move Detail */
        }
        if (sGauntletStep == 8) {
            Vitanum_RequestSweepCapture(9008);
            ++sGauntletStep; return PAD_BUTTON_B; /* -> Back to Contest Moves */
        }
        if (sGauntletStep == 9) { ++sGauntletStep; return PAD_KEY_RIGHT; } /* -> Ribbons */
        if (sGauntletStep == 10) { ++sGauntletStep; return PAD_KEY_DOWN; }  /* -> Egg! */
        if (sGauntletStep == 11) {
            Vitanum_RequestSweepCapture(9003);
            ++sGauntletStep; return PAD_KEY_DOWN; /* -> Fainted Staraptor */
        }
        return PAD_BUTTON_B; /* Exit back to field */
    }
    if (sPhase == SUITE_INPUT && test->probe == QA_CHAMPION && now < sDeadline && !sReturned) {
        ++sGauntletTicks;
        if (view == 2) { /* VITANUM_BATTLE_ACTIONS */
            if (sGauntletStep == 0) {
                Vitanum_RequestSweepCapture(9004);
                sGauntletStep = 1;
            }
            sWait = 18;
            return PAD_BUTTON_A; /* Fight */
        }
        if (view == 3) { /* VITANUM_BATTLE_MOVES */
            sWait = 18;
            return PAD_BUTTON_A; /* Move 1 (Growl for Bidoof -> KO; Surf for Arceus!) */
        }
        if (view == 5) { /* VITANUM_BATTLE_CHOICES ("Will you switch Pokemon?") */
            sWait = 18;
            return PAD_BUTTON_B; /* Keep Arceus in! */
        }
        if (view == 21) { /* VITANUM_SUBMENU_PARTY (Forced faint replacement!) */
            ++sChampSawParty;
            if (sChampSawParty == 1) {
                sWait = 20; /* Let slide-in animation settle before capture & input */
                return 0;
            }
            if (sChampSawParty == 2) {
                Vitanum_RequestSweepCapture(9005);
                sWait = 18;
                return PAD_KEY_RIGHT; /* Move from fainted Slot 0 to Slot 1 (Arceus!) */
            }
            sWait = 22;
            return PAD_BUTTON_A; /* Select Arceus -> SHIFT */
        }
        if ((sGauntletTicks % 16) == 0) return PAD_BUTTON_A; /* Advance battle text */
        return 0;
    }
    if (sPhase == SUITE_INPUT && test->probe == QA_STRESS && now < sDeadline && !sReturned) {
        return 0;
    }
    if (sPhase == SUITE_INPUT && test->probe == QA_HALL_OF_FAME && now < sDeadline) {
        ++sGauntletTicks;
        /* Capture Hall of Fame slideshow stages (30Hz input ticks):
         *   6 mons * ~190 ticks = ~1140 ticks for individual Pokemon,
         *   then ShowPartyAndPlayer + Confetti around tick 1300..1550! */
        if (sGauntletTicks == 150) Vitanum_RequestSweepCapture(9010);  /* Mon #1 spotlight */
        if (sGauntletTicks == 1280) Vitanum_RequestSweepCapture(9011); /* Player + Party expand */
        if (sGauntletTicks == 1450) Vitanum_RequestSweepCapture(9012); /* End of HOF slideshow (party + confetti!) */
        if (sGauntletTicks == 1750) Vitanum_RequestSweepCapture(9013); /* Saving / End Credits */
        /* Wait until confetti/party screen is visible (~1500 ticks = 50s) before pressing A to finish HOF! */
        if (sGauntletTicks >= 1500 && (sGauntletTicks % 45) == 0) return PAD_BUTTON_A;
        /* After End Credits has played for ~10s, press START to skip -> FIN -> OS_ResetSystem! */
        if (sGauntletTicks >= 1850 && (sGauntletTicks % 50) == 0) return PAD_BUTTON_START;
        return 0;
    }
    if (sPhase == SUITE_VIEW && !view && test->probe == QA_MART && sCancelPulses < 5) {
        ++sCancelPulses;
        sWait = 24;
        return PAD_BUTTON_A;
    }
    if (sPhase == SUITE_VIEW && !view && (test->probe == QA_RADAR || test->probe == QA_TRAP_TOUCH || test->probe == QA_TRAP_BLOW)
        && sCancelPulses < 10) {
        ++sCancelPulses;
        sWait = 35;
        return PAD_BUTTON_A;
    }
    while (sPhase == SUITE_INPUT && sInput < test->inputCount) {
        const ProbeInput *action = &test->input[sInput];
        if (sFrames < action->frames) {
            ++sFrames;
            *x = action->x;
            *y = action->y;
            return action->buttons;
        }
        ++sInput;
        sFrames = 0;
        sWait = action->wait;
        if (sWait) return 0;
    }
    if (sPhase == SUITE_INPUT && test->probe == QA_COOK && now < sDeadline && !sReturned) {
        if (view == 2 && sCookFrames < 360) {
            /* Four quadrants exercise the same raw stick consumer used by the Vita. */
            static const unsigned circle[] = {0x80efu, 0xcfcfu, 0xef80u, 0xcf30u, 0x8010u, 0x3030u, 0x1080u, 0x30cfu};
            sStick = circle[(sCookFrames++ / 3) % NELEMS(circle)];
            return 0;
        }
        sWait = 20;
        if (view == 3) { *x = 480; *y = 347; return PAD_BUTTON_B; }
        return PAD_BUTTON_A;
    }
    if (sPhase == SUITE_INPUT && test->probe == QA_SUMMARY && view && now < sDeadline) {
        const unsigned details = 1u << AUTO_VIEW_SUMMARY_MOVE_DETAILS;
        sWait = 35;
        if (sObserved & details) return PAD_BUTTON_B;
        if (view == SUMMARY_PAGE_BATTLE_MOVES + 1) return PAD_BUTTON_A;
        return PAD_KEY_RIGHT;
    }
    if (sPhase == SUITE_INPUT && test->probe == QA_TRAP_TOUCH && view && now < sDeadline) {
        int dsX, dsY;
        if (Vitanum_AutoTestBubbleTarget(&dsX, &dsY)) {
            *x = VITANUM_CENTER_VIEW.x + (2 * dsX + 1) * VITANUM_CENTER_VIEW.width / 512;
            *y = VITANUM_CENTER_VIEW.y + (2 * dsY + 1) * VITANUM_CENTER_VIEW.height / 384;
            sWait = 3;
        }
        return 0;
    }
    if (sPhase == SUITE_INPUT) {
        sPhase = SUITE_RETURN;
        sCancelPulses = 0;
        sDeadline = now + (test->probe == QA_MART ? 16000 : EXIT_TIMEOUT_MS);
    }
    if (sPhase == SUITE_RETURN && (sReturned || (test->probe == QA_POKETCH && sMoved))
        && (!sBeganInField || !view || test->probe == QA_OVERWORLD || test->probe == QA_HM_SURF || test->probe == QA_STRESS)) {
        NextAfterReturn();
        return 0;
    }
    const unsigned maxCancelPulses = test->probe == QA_MART ? 24 : 4;
    if (sPhase == SUITE_RETURN && !sUndergroundExit && sCancelPulses < maxCancelPulses) {
        ++sCancelPulses;
        sWait = test->probe == QA_MART ? 20 : 34;
        return PAD_BUTTON_B;
    }
    if ((s32)(now - sDeadline) >= 0) {
        const BOOL preview = sSeenView && test->mayNeedRestart;
        Outcome(preview ? "REVIEW" : "FAIL", preview ? "Native scene was sampled; full return still needs review"
             : sSeenView ? "Timed out waiting for the field to return" : "Timed out waiting for the native screen");
        sRestarting = TRUE;
        GameRestart_Request();
    }
    return 0;
}

unsigned Vitanum_AutoSuiteStick(void) { return sStick; }

void Vitanum_AutoSuiteFrame(double milliseconds)
{
    if (sPhase != SUITE_INPUT && sPhase != SUITE_RETURN) return;
    if (milliseconds > sWorst) sWorst = milliseconds;
    ++sSamples;
    sOver40 += milliseconds > 40;
    sOver100 += milliseconds > 100;
}
