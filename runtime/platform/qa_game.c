/* Read-only snapshots at the original field's input boundary. The separately
 * gated QA battle fixture explicitly starts an unsaved original encounter;
 * its results must never be presented as story progression evidence. */
#include <stdio.h>
#include "pch/global_pch.h"
#include "field/field_system.h"
#include "field_system.h"
#include "game_options.h"
#include "party.h"
#include "pokemon.h"
#include "player_avatar.h"
#include "save_player.h"
#include "savedata.h"
#include "trainer_info.h"
#include "vita_platform.h"

int Vitanum_QAWeather(int weather)
{
    extern int Vitanum_CustomWeatherOverride(int weather);
    weather = Vitanum_CustomWeatherOverride(weather);
    if (!Vitanum_AutoTestEnabled()) return weather;
    static int clearWeather = -1;
    if (clearWeather < 0) {
        FILE *flag = fopen("auto-sweep.clear-weather", "r");
        clearWeather = flag != NULL;
        if (flag) fclose(flag);
    }
    if (clearWeather && weather != 0) {
        char line[80];
        snprintf(line, sizeof(line), "[qa] diagnostic weather override %d -> clear", weather);
        Vitanum_Log(line);
        return 0;
    }
    return weather;
}

void Vitanum_QAFieldTick(FieldSystem *field)
{
    if (Vitanum_AutoTestEnabled()) {
        extern void Vitanum_AutoTestField(FieldSystem *);
        Vitanum_AutoTestField(field);
        return;
    }
    if (!Vitanum_QAEnabled()) return;
    extern void Vitanum_QABattleFixture(FieldSystem *);
    Vitanum_QABattleFixture(field);
    FILE *request=fopen("qa-state.request","rb");
    if (!request) return;
    fclose(request);
    if (!field || !field->location || !field->playerAvatar || !field->saveData) return;
    FILE *out=fopen("qa-state.json.pending","w");
    if (!out) return;
    const TrainerInfo *trainer=SaveData_GetTrainerInfo(field->saveData);
    const charcode_t *name=TrainerInfo_Name(trainer);
    fprintf(out,"{\"map\":%d,\"x\":%d,\"z\":%d,\"facing\":%d,\"party\":%d,\"money\":%u,\"text_speed\":%d,\"save_exists\":%d,\"load_status\":%d,\"name\":[",
        field->location->mapHeaderID,PlayerAvatar_GetXPos(field->playerAvatar),
        PlayerAvatar_GetZPos(field->playerAvatar),PlayerAvatar_GetFacingDir(field->playerAvatar),
        Party_GetCurrentCount(SaveData_GetParty(field->saveData)),(unsigned)TrainerInfo_Money(trainer),
        Options_TextSpeed(SaveData_GetOptions(field->saveData)),
        SaveData_DataExists(field->saveData),SaveData_LoadCheckStatus(field->saveData));
    for (unsigned i=0;i<8;++i) fprintf(out,"%s%u",i ? "," : "",(unsigned)name[i]);
    fputs("],\"pokemon\":[",out);
    Party *party=SaveData_GetParty(field->saveData);
    for (int slot=0;slot<Party_GetCurrentCount(party);++slot) {
        Pokemon *mon=Party_GetPokemonBySlotIndex(party,slot);
        fprintf(out,"%s{\"species\":%u,\"personality\":%u,\"level\":%u,\"hp\":%u,\"max_hp\":%u,\"experience\":%u,\"held_item\":%u,\"checksum_failed\":%u,\"moves\":[",
            slot ? "," : "",(unsigned)Pokemon_GetValue(mon,MON_DATA_SPECIES,NULL),
            (unsigned)Pokemon_GetValue(mon,MON_DATA_PERSONALITY,NULL),
            (unsigned)Pokemon_GetValue(mon,MON_DATA_LEVEL,NULL),
            (unsigned)Pokemon_GetValue(mon,MON_DATA_HP,NULL),
            (unsigned)Pokemon_GetValue(mon,MON_DATA_MAX_HP,NULL),
            (unsigned)Pokemon_GetValue(mon,MON_DATA_EXPERIENCE,NULL),
            (unsigned)Pokemon_GetValue(mon,MON_DATA_HELD_ITEM,NULL),
            (unsigned)Pokemon_GetValue(mon,MON_DATA_CHECKSUM_FAILED,NULL));
        for (int move=0;move<4;++move) {
            fprintf(out,"%s{\"id\":%u,\"pp\":%u,\"max_pp\":%u}",move ? "," : "",
                (unsigned)Pokemon_GetValue(mon,MON_DATA_MOVE1+move,NULL),
                (unsigned)Pokemon_GetValue(mon,MON_DATA_MOVE1_PP+move,NULL),
                (unsigned)Pokemon_GetValue(mon,MON_DATA_MOVE1_MAX_PP+move,NULL));
        }
        fputs("]}",out);
    }
    fputs("]}\n",out);
    BOOL ok=!ferror(out);
    if (fclose(out)!=0) ok=FALSE;
    if (ok) {
        remove("qa-state.json");
        if (rename("qa-state.json.pending","qa-state.json")==0) remove("qa-state.request");
    }
}
