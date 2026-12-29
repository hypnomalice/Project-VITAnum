#ifndef VITANUM_TRAINER_CASE_VIEW_H
#define VITANUM_TRAINER_CASE_VIEW_H

#include <stdint.h>

enum {
    VITANUM_CASE_X = 320, VITANUM_CASE_Y = 194,
    VITANUM_CASE_DS_W = 256, VITANUM_CASE_DS_H = 168,
    VITANUM_CASE_SCALE = 2, VITANUM_CASE_VISIBLE_TRAY = 154,
    VITANUM_CASE_LID_H = 55, VITANUM_CASE_BUTTON_W = 46, VITANUM_CASE_BUTTON_H = 54,
    VITANUM_CASE_BUTTON_X = 850, VITANUM_CASE_BUTTON_Y = 212,
    VITANUM_EXTRACASE_BUTTON_X = 18, VITANUM_EXTRACASE_BUTTON_Y = 212,
};

typedef struct {
    const uint32_t *tray, *closedLid, *openLid, *button;
    const uint32_t *extraTray, *extraClosedLid, *extraOpenLid, *extraButton;
} VitanumTrainerCaseArt;

#ifdef __cplusplus
extern "C" {
#endif
int Vitanum_TrainerCaseActive(void);
int Vitanum_TrainerCaseTouchReady(void);
void Vitanum_SetTrainerCaseActive(int active);
void Vitanum_SetTrainerCaseOpen(int open);
int Vitanum_ExtraCaseOpen(void);
void Vitanum_SetExtraCaseOpen(int open);
int Vitanum_CustomEnc_HasExtraCaseActive(void);
unsigned Vitanum_RefreshExtraCaseArt(void);
const VitanumTrainerCaseArt *Vitanum_TrainerCaseTextures(void);
#ifdef __cplusplus
}
#endif
#endif
