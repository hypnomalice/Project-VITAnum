#ifndef VITANUM_FIELD_UI_H
#define VITANUM_FIELD_UI_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
struct PartyMenuApplication;
struct BagController;
int Vitanum_FieldUITouch(int x,int y);
int Vitanum_FieldUITakeTouch(uintptr_t owner,int *x,int *y);
int Vitanum_FieldUIActive(void);
int Vitanum_FieldUIKind(void);
int Vitanum_FieldUIAllowed(void);
void Vitanum_FieldUIClear(uintptr_t owner);
const uint32_t *Vitanum_FieldUIPixels(unsigned *revision);
void Vitanum_FieldPartyFrame(struct PartyMenuApplication *app,int state);
void Vitanum_FieldBagFrame(struct BagController *app,int state);
void Vitanum_FieldBagInput(struct BagController *app,int state);
#ifdef __cplusplus
}
#endif
#endif
