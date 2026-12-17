/* Explicit, unsaved battle fixture in the independent QA profile. This is
 * not story progression evidence. The original encounter owns all combat. */
#include "pch/global_pch.h"
#include <stdio.h>
#include "encounter.h"
#include "field/field_system.h"
#include "field_task.h"
#include "party.h"
#include "pokemon.h"
#include "pokedex.h"
#include "heap.h"
#include "port/autosave.h"
#include "vita_platform.h"
static int sFixtureResult;
static void AddFixtureMon(FieldBattleDTO *dto,int battler,int species,int level,const u16 *moves,BOOL nearLevel,BOOL oneHP) {
    Pokemon *mon=Pokemon_New(HEAP_ID_FIELD2);
    Pokemon_InitWith(mon,species,level,32,FALSE,0,OTID_NOT_SHINY,0);
    if (moves) for (int i=0;i<4;++i) Pokemon_ResetMoveSlot(mon,moves[i],i);
    if (nearLevel) {
        u32 exp=Pokemon_GetSpeciesBaseExpAt(species,level+1)-1;
        Pokemon_SetValue(mon,MON_DATA_EXPERIENCE,&exp);
    }
    if (oneHP) { u16 hp=1;Pokemon_SetValue(mon,MON_DATA_HP,&hp); }
    FieldBattleDTO_AddPokemonToBattler(dto,mon,battler);
    Heap_Free(mon);
}
void Vitanum_QAStartMenuFixture(FieldSystem *field,BOOL doubles,BOOL catchTest) {
    FieldBattleDTO *dto=FieldBattleDTO_New(HEAP_ID_FIELD2,doubles ? BATTLE_TYPE_DOUBLES : BATTLE_TYPE_WILD_MON);
    FieldBattleDTO_Init(dto,field);
    /* Only the independent fixture DTO is replaced. The original encounter
     * can copy its results into volatile QA state; never save this scenario. */
    Party_Init(dto->parties[BATTLER_PLAYER_1]);
    const u16 doubleMoves[]={MOVE_TACKLE,MOVE_RAZOR_LEAF,MOVE_SURF,MOVE_HELPING_HAND};
    const u16 learningMoves[]={MOVE_TACKLE,MOVE_WITHDRAW,MOVE_CURSE,MOVE_GROWTH};
    AddFixtureMon(dto,BATTLER_PLAYER_1,SPECIES_TURTWIG,doubles ? 13 : 8,doubles ? doubleMoves : learningMoves,!doubles,FALSE);
    if (doubles) AddFixtureMon(dto,BATTLER_PLAYER_1,SPECIES_PIPLUP,13,doubleMoves,FALSE,FALSE);
    AddFixtureMon(dto,BATTLER_ENEMY_1,SPECIES_BIDOOF,doubles ? 13 : 2,NULL,FALSE,!doubles);
    if (doubles) AddFixtureMon(dto,BATTLER_ENEMY_1,SPECIES_STARLY,13,NULL,FALSE,FALSE);
    Vitanum_Log(doubles ? "QA fixture: generated double-battle parties/moves; not story progress"
        : "QA fixture: generated four-move party near a level-up; not story progress");
    if (catchTest) {
        /* Explicit fixture only: RAM battle bag; autosave is required off. */
        Bag_Init(dto->bag);
        Bag_TryAddItem(dto->bag,ITEM_MASTER_BALL,1,HEAP_ID_FIELD2);
        /* Fresh battle-only Dex guarantees first-catch registration. */
        Pokedex_Init(dto->pokedex);
        Pokedex_ObtainPokedex(dto->pokedex);
        Vitanum_Log("QA fixture: unsaved capture/registration visual check");
    }
    Encounter_NewVsWild(field,dto);
}
static BOOL FixtureTask(FieldTask *task) {
    int *state=FieldTask_GetState(task);
    if (!*state) {
        *state=1;
        Vitanum_Log("QA fixture: original scripted level-2 Bidoof battle; not story progress");
        Encounter_NewVsSpeciesAtLevel(task,SPECIES_BIDOOF,2,&sFixtureResult,FALSE);
        return FALSE;
    }
    fprintf(stderr,"[qa battle fixture] original encounter returned result 0x%x\n",sFixtureResult);
    return TRUE;
}
void Vitanum_QABattleFixture(FieldSystem *field) {
    if (!Vitanum_QAEnabled() || !field || !field->saveData || !field->playerAvatar || FieldAutosave_IsEnabled()) return;
    FILE *enabled=fopen("qa-battle-fixture.enabled","rb");
    if (!enabled) return;
    fclose(enabled);
    FILE *request=fopen("qa-encounter.request","rb");
    if (!request) return;
    char scenario[16]={0};int fields=fscanf(request,"%15s",scenario);
    fclose(request);remove("qa-encounter.request");
    if (!Party_GetCurrentCount(SaveData_GetParty(field->saveData))) return;
    if (fields!=1) return;
    if (!strcmp(scenario,"double") || !strcmp(scenario,"learn") || !strcmp(scenario,"catch")) {
        Vitanum_QAStartMenuFixture(field,!strcmp(scenario,"double"),!strcmp(scenario,"catch"));return;
    }
    if (strcmp(scenario,"wild")) { Vitanum_Log("QA fixture: unknown scenario rejected");return; }
    sFixtureResult=0;
    FieldSystem_CreateTask(field,FixtureTask,NULL);
}
