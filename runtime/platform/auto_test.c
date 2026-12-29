#include "pch/global_pch.h"
#include <stdio.h>
#include <SDL2/SDL_timer.h>

#include "auto_suite.h"
#include "battle_controls.h"
#include "port/game_shortcuts.h"
#include "battle_sub_menus/battle_party.h"
#include "constants/field/map_load.h"
#include "constants/battle/condition.h"
#include "encounter.h"
#include "field/field_system.h"
#include "field_map_change.h"
#include "field_system.h"
#include "field_task.h"
#include "heap.h"
#include "party.h"
#include "pokemon.h"
#include "save_player.h"
#include "savedata.h"
#include "trainer_info.h"
#include "vita_platform.h"

enum AutoStep {
    AUTO_FIELD, AUTO_ROUTE, AUTO_SANDGEM, AUTO_RETURN, AUTO_BATTLE,
    AUTO_MOVES, AUTO_CLOSE_MOVES, AUTO_BAG, AUTO_BAG_POCKETS, AUTO_CLOSE_BAG,
    AUTO_PARTY, AUTO_CLOSE_PARTY, AUTO_SWITCH_PARTY, AUTO_SWITCH_CONFIRM,
    AUTO_SWITCH_DONE, AUTO_USE_MOVE, AUTO_MOVE_TURN, AUTO_READ_PP, AUTO_EXIT_MOVES, AUTO_RUN, AUTO_SUITE, AUTO_DONE
};

static enum AutoStep sStep;
static u32 sDeadline, sCaptureAllowance;
static unsigned sActionFrames, sDelayFrames, sButton;
static int sTouchX = -1, sTouchY = -1;
static int sMode, sActiveSpecies, sPartyScreen, sPartyTarget = -1;
static unsigned sMoveCount, sRouteTrips, sPassed, sBagPockets;
static int sWithdrawSlot, sWithdrawPP, sBeforePP;
static int sSelectedMove, sSpentMove, sSpentCost;

static int sSwitchTo = SPECIES_STARLY;

#include "auto_sweep.inc"

static void Report(const char *result)
{
    FILE *log = fopen("auto-test.log", "a");
    if (log) {
        fprintf(log, "%u ms: %s\n", (unsigned)SDL_GetTicks(), result);
        fclose(log);
    }
    Vitanum_Log(result);
}

static void WaitFor(enum AutoStep step)
{
    sStep = step;
    sDeadline = SDL_GetTicks() + 20000 + sCaptureAllowance;
}

static void TouchNext(enum AutoStep step, int x, int y)
{
    sTouchX = x;
    sTouchY = y;
    sActionFrames = 6;
    sDelayFrames = 24;
    WaitFor(step);
}

static void PressNext(enum AutoStep step, unsigned button)
{
    sButton = button;
    sActionFrames = 6;
    sDelayFrames = 18;
    if (sStep != step) WaitFor(step);
}

static BOOL RouteTask(FieldTask *task)
{
    if ((*FieldTask_GetState(task))++ == 0) {
        FieldTask_StartMapChangeFull(task, MAP_HEADER_ROUTE_202, WARP_ID_NONE, 185, 829, FACE_DOWN);
        return FALSE;
    }
    return TRUE;
}

static void BeginBattle(FieldSystem *field)
{
    FieldBattleDTO *dto = FieldBattleDTO_New(HEAP_ID_FIELD2, BATTLE_TYPE_WILD_MON);
    FieldBattleDTO_Init(dto, field);
    Party_Init(dto->parties[BATTLER_PLAYER_1]);
    Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
    const u16 moves[] = {MOVE_TACKLE, MOVE_WITHDRAW, MOVE_CURSE, MOVE_GROWTH};
    const u16 species[] = {SPECIES_TURTWIG, SPECIES_STARLY, SPECIES_SHINX, SPECIES_BUIZEL, SPECIES_ZUBAT, SPECIES_GEODUDE};
    const u32 conditions[] = {0, 0, MON_CONDITION_PARALYSIS, MON_CONDITION_FREEZE, MON_CONDITION_POISON, 0};
    const unsigned partyCount = SweepFileExists("auto-party-status.enabled") ? NELEMS(species) : 2;
    const TrainerInfo *trainer = SaveData_GetTrainerInfo(field->saveData);
    const u8 trainerGender = TrainerInfo_Gender(trainer);
    for (unsigned slot = 0; slot < partyCount; ++slot) {
        Pokemon_InitWith(mon, species[slot], 30, 32, TRUE, 0, OTID_SET, TrainerInfo_ID(trainer));
        Pokemon_SetValue(mon, MON_DATA_OT_NAME, TrainerInfo_Name(trainer));
        Pokemon_SetValue(mon, MON_DATA_OT_GENDER, &trainerGender);
        if (species[slot] == SPECIES_TURTWIG) {
            for (unsigned i = 0; i < NELEMS(moves); ++i) Pokemon_ResetMoveSlot(mon, moves[i], i);
        }
        if (conditions[slot]) Pokemon_SetValue(mon, MON_DATA_STATUS, &conditions[slot]);
        if (slot == 5) {
            const u16 hp = 0;
            Pokemon_SetValue(mon, MON_DATA_HP, &hp);
        }
        FieldBattleDTO_AddPokemonToBattler(dto, mon, BATTLER_PLAYER_1);
    }
    Pokemon_InitWith(mon, SPECIES_BIDOOF, 2, 0, TRUE, 0, OTID_NOT_SHINY, 0);
    FieldBattleDTO_AddPokemonToBattler(dto, mon, BATTLER_ENEMY_1);
    Heap_Free(mon);
    Bag_TryAddItem(dto->bag, ITEM_POKE_BALL, 1, HEAP_ID_FIELD2);
    Encounter_NewVsWild(field, dto);
}

void Vitanum_AutoTestUndergroundTick(FieldSystem *field)
{
    if (Vitanum_AutoTestEnabled() && sStep == AUTO_SUITE) Vitanum_AutoSuiteField(field);
}

void Vitanum_AutoTestField(FieldSystem *field)
{
    { extern int Vitanum_CaptureDemoEnabled(void); if (Vitanum_CaptureDemoEnabled()) return; }
    if (SweepRequested() && (!sSweepFeaturesFirst || Vitanum_AutoSuiteFinished())) {
        SweepField(field);
        return;
    }
    if (sStep == AUTO_SUITE) { Vitanum_AutoSuiteField(field); return; }
    switch (sStep) {
    case AUTO_FIELD:
        if (Vitanum_AutoSuiteResume()) {
            sStep = AUTO_SUITE;
            return;
        }
        // Renderer readback stalls Vita3K. Keep normal timeouts for timing runs.
        sCaptureAllowance = SweepFileExists("capture.enabled") ? 25000 : 0;
        remove("auto-test.log");
        Report("START: VITAnum route and battle smoke test");
        WaitFor(AUTO_ROUTE);
        FieldSystem_CreateTask(field, RouteTask, NULL);
        break;
    case AUTO_ROUTE:
        if (field->location->mapHeaderID == MAP_HEADER_ROUTE_202) WaitFor(AUTO_SANDGEM);
        break;
    case AUTO_SANDGEM:
        if (field->location->mapHeaderID == MAP_HEADER_SANDGEM_TOWN) {
            Report("PASS: Route 202 to Sandgem Town");
            sDelayFrames = 16;
            WaitFor(AUTO_RETURN);
        }
        break;
    case AUTO_RETURN:
        if (field->location->mapHeaderID == MAP_HEADER_ROUTE_202) {
            Report("PASS: Sandgem Town to Route 202");
            if (++sRouteTrips < 3) {
                sDelayFrames = 10;
                WaitFor(AUTO_SANDGEM);
            } else {
                sPassed |= AUTO_PASS_ROUTE;
                WaitFor(AUTO_BATTLE);
                sDeadline += 15000;
                BeginBattle(field);
            }
        }
        break;
    case AUTO_RUN:
        Report("PASS: returned to overworld");
        Report("PASS: initial route and battle checks complete; starting the full suite");
        Vitanum_AutoSuiteStart(sPassed);
        sStep = AUTO_SUITE;
        break;
    default:
        break;
    }
}

void Vitanum_AutoSweepObserve(int mode, int species, int level)
{
    if (sSweepStep == SWEEP_BATTLE && mode == VITANUM_BATTLE_ACTIONS) {
        sSweepObservedSpecies = species;
        sSweepObservedLevel = level;
    }
}

void Vitanum_AutoTestBattle(int mode, int activeSpecies, unsigned moveCount, int withdrawSlot, int withdrawPP)
{
    sMode = mode;
    sActiveSpecies = activeSpecies;
    sMoveCount = moveCount;
    sWithdrawSlot = withdrawSlot;
    sWithdrawPP = withdrawPP;
}

void Vitanum_AutoTestMoveSelection(int move)
{
    if (sStep == AUTO_MOVE_TURN) sSelectedMove = move;
}

void Vitanum_AutoTestMoveCost(int move, int cost)
{
    if ((sStep == AUTO_MOVE_TURN || sStep == AUTO_READ_PP) && move == MOVE_WITHDRAW) {
        sSpentMove = move;
        sSpentCost = cost;
    }
}

void Vitanum_AutoTestBag(unsigned pocket)
{
    if ((sStep == AUTO_BAG || sStep == AUTO_BAG_POCKETS) && pocket < 4) sBagPockets |= 1u << pocket;
}

int Vitanum_AutoTestTargetSpecies(void)
{
    return sSwitchTo;
}

void Vitanum_AutoTestParty(int screen, int target)
{
    sPartyScreen = screen;
    sPartyTarget = target;
}

static void AdvanceBattle(void)
{
    int submenu = Vitanum_BattleSubmenu()->active;
    int actions = sMode == VITANUM_BATTLE_ACTIONS && !submenu && Vitanum_BattleControls()->lifetime;
    switch (sStep) {
    case AUTO_BATTLE:
        if (actions) TouchNext(AUTO_MOVES, 665, 449);
        break;
    case AUTO_MOVES:
        if (sMode == VITANUM_BATTLE_MOVES && sMoveCount == 4) {
            Report("PASS: command dock opened all four moves");
            PressNext(AUTO_CLOSE_MOVES, PAD_BUTTON_B);
        }
        break;
    case AUTO_CLOSE_MOVES:
        if (actions) TouchNext(AUTO_BAG, 602, 513);
        break;
    case AUTO_BAG:
        if (submenu == VITANUM_SUBMENU_BAG) PressNext(AUTO_BAG_POCKETS, PAD_BUTTON_R);
        break;
    case AUTO_BAG_POCKETS:
        if (submenu == VITANUM_SUBMENU_BAG) {
            if (sBagPockets == 15) {
                Report("PASS: all four Battle Bag pockets opened");
                PressNext(AUTO_CLOSE_BAG, PAD_BUTTON_B);
            } else PressNext(AUTO_BAG_POCKETS, PAD_BUTTON_R);
        }
        break;
    case AUTO_CLOSE_BAG:
        if (actions) {
            Report("PASS: widescreen Battle Bag and return to arena");
            sPassed |= AUTO_PASS_BAG;
            TouchNext(AUTO_PARTY, 882, 513);
        } else if (submenu == VITANUM_SUBMENU_BAG) {
            PressNext(AUTO_CLOSE_BAG, PAD_BUTTON_B);
        }
        break;
    case AUTO_PARTY:
        if (submenu == VITANUM_SUBMENU_PARTY) TouchNext(AUTO_CLOSE_PARTY, 900, 490);
        break;
    case AUTO_CLOSE_PARTY:
        if (actions) {
            Report("PASS: widescreen Battle Party and return to arena");
            sPartyTarget = -1;
            TouchNext(AUTO_SWITCH_PARTY, 882, 513);
        }
        break;
    case AUTO_SWITCH_PARTY:
        if (submenu == VITANUM_SUBMENU_PARTY && sPartyScreen == BATTLE_PARTY_SCREEN_POKEMON_PARTY && sPartyTarget >= 0) {
            const int col = sPartyTarget % 2;
            const int row = sPartyTarget / 2;
            TouchNext(AUTO_SWITCH_CONFIRM, 180 + 450 * col, 65 + 16 * col + 136 * row);
        }
        break;
    case AUTO_SWITCH_CONFIRM:
        if (submenu == VITANUM_SUBMENU_PARTY && sPartyScreen == BATTLE_PARTY_SCREEN_SELECT_POKEMON) {
            TouchNext(AUTO_SWITCH_DONE, 448, 250);
        }
        break;
    case AUTO_SWITCH_DONE:
        if (actions && sActiveSpecies == sSwitchTo) {
            if (sSwitchTo == SPECIES_STARLY) {
                Report("PASS: Starly swapped in and command dock returned");
                sSwitchTo = SPECIES_TURTWIG;
                sPartyTarget = -1;
                TouchNext(AUTO_SWITCH_PARTY, 882, 513);
            } else {
                Report("PASS: Turtwig swapped back in and command dock returned");
                sPassed |= AUTO_PASS_SWAP;
                TouchNext(AUTO_USE_MOVE, 665, 449);
            }
        }
        break;
    case AUTO_USE_MOVE:
        if (sMode == VITANUM_BATTLE_MOVES && sWithdrawSlot >= 0 && sWithdrawPP > 0) {
            const VitanumBattleDockRect rect = Vitanum_BattleDockCell(VITANUM_BATTLE_MOVES, sWithdrawSlot);
            sBeforePP = sWithdrawPP;
            TouchNext(AUTO_MOVE_TURN, rect.x + rect.w / 2, 420 + rect.y + rect.h / 2);
        }
        break;
    case AUTO_MOVE_TURN:
        if (actions && sSpentMove == MOVE_WITHDRAW) TouchNext(AUTO_READ_PP, 665, 449);
        break;
    case AUTO_READ_PP:
        if (sMode == VITANUM_BATTLE_MOVES && sSpentCost == 1 && sWithdrawPP == sBeforePP - 1) {
            Report("PASS: Withdraw completed a battle turn and consumed one PP");
            sPassed |= AUTO_PASS_MOVE;
            PressNext(AUTO_EXIT_MOVES, PAD_BUTTON_B);
        }
        break;
    case AUTO_EXIT_MOVES:
        if (actions) TouchNext(AUTO_RUN, 745, 513);
        break;
    default:
        break;
    }
}

unsigned Vitanum_AutoTestInput(int *x, int *y)
{
    static const char *const waitingFor[] = {
        "field", "Route 202 setup", "walking into Sandgem", "walking back to Route 202",
        "battle dock", "four moves", "closing moves", "Battle Bag", "four battle pockets", "closing Battle Bag",
        "Battle Party", "closing Battle Party", "switch party", "switch confirmation",
        "switch and battle dock", "move grid", "battle turn", "PP confirmation", "closing moves after use",
        "leaving battle", "suite", "done"
    };
    { extern int Vitanum_CaptureDemoEnabled(void); if (Vitanum_CaptureDemoEnabled()) { *x = *y = -1; return 0; } }
    if (SweepRequested() && (!sSweepFeaturesFirst || Vitanum_AutoSuiteFinished()))
        return SweepInput(x, y);
    if (sStep == AUTO_SUITE) return Vitanum_AutoSuiteInput(x, y);
    if (sStep == AUTO_FIELD && !sDeadline) sDeadline = SDL_GetTicks() + 40000;
    if (sStep != AUTO_DONE && (s32)(SDL_GetTicks() - sDeadline) >= 0) {
        char failure[120];
        snprintf(failure, sizeof(failure), "FAIL: timed out waiting for %s", waitingFor[sStep]);
        Report(failure);
        if (sStep == AUTO_READ_PP || sStep == AUTO_MOVE_TURN) {
            snprintf(failure, sizeof(failure), "Withdraw PP: before=%d after=%d slot=%d selected=%d executed=%d cost=%d",
                sBeforePP, sWithdrawPP, sWithdrawSlot, sSelectedMove, sSpentMove, sSpentCost);
            Report(failure);
        }
        Vitanum_AutoSuiteStart(sPassed);
        WaitFor(AUTO_DONE);
        GameRestart_Request();
    }
    *x = *y = -1;
    if (sStep == AUTO_DONE) return 0;
    if (sActionFrames) {
        --sActionFrames;
        *x = sTouchX;
        *y = sTouchY;
        unsigned button = sButton;
        if (!sActionFrames) { sTouchX = sTouchY = -1; sButton = 0; }
        return button;
    }
    if (sDelayFrames) { --sDelayFrames; return 0; }
    if (sStep == AUTO_SANDGEM) return PAD_KEY_DOWN;
    if (sStep == AUTO_RETURN) return PAD_KEY_UP;
    AdvanceBattle();
    return 0;
}
