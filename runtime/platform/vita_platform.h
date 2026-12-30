#ifndef VITANUM_VITA_PLATFORM_H
#define VITANUM_VITA_PLATFORM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int Vitanum_PlatformInit(void);
void Vitanum_PollInput(void);
void Vitanum_PollInputPreVBlank(void);
void Vitanum_SetRowanBallTouch(int active);
void Vitanum_SetRowanIntroScreen(int active);
void Vitanum_SetNamingScreen(int active);
void Vitanum_SetFirstRunScreen(int active);
void Vitanum_SetDevMenuScreen(int active);
void Vitanum_SetBattleSubmenuScreen(int active);
void Vitanum_SetMiningScreen(int active);
void Vitanum_SetScratchScreen(unsigned mode, unsigned color, unsigned card, int prompt, int moving);
unsigned Vitanum_ScratchMode(void);
int Vitanum_FieldUIAllowed(void);
void Vitanum_SetDressScreen(unsigned mode, unsigned used, unsigned total);
unsigned Vitanum_DressMode(void);
void Vitanum_SetCapsuleScreen(unsigned mode, unsigned fade);
unsigned Vitanum_CapsuleMode(void);
void Vitanum_SetCapsuleDrag(int dragging);
int Vitanum_CapsuleDragging(void);
int Vitanum_GetCapsuleDragPoint(int *x, int *y);
void Vitanum_SetPCStorageScreen(int mode);
void Vitanum_SetPCDialActive(int active);
int Vitanum_PCStorageMode(void);
int Vitanum_PCDialActive(void);
void Vitanum_SetPoffinScreen(int active);
void Vitanum_SetPoffinPrompt(int active);
int Vitanum_PoffinPromptActive(void);
int Vitanum_GetPoffinStick(uint16_t *x, uint16_t *y);
int Vitanum_MiningLayoutActive(void);
void Vitanum_SetMiningShake(int x, int y);
void Vitanum_GetMiningShake(int *x, int *y);
void Vitanum_SetBattleActive(int active);
void Vitanum_ReleaseBagFrameCache(void);
void Vitanum_SetBagScreen(int active);
void Vitanum_SetMenuScreen(unsigned kind,int active);
void Vitanum_SummaryMenuFrame(void *owner,unsigned state,unsigned allowedPads,int tabsReady,int keepTabs);
int Vitanum_DevReplayEnabled(void);
void Vitanum_StartDevReplay(void);
void Vitanum_SeedDevReplay(void);
int Vitanum_DevReplayTick(void);
int Vitanum_QAStartChoice(void);
int Vitanum_QAEnabled(void);
int Vitanum_AutoTestEnabled(void);
unsigned Vitanum_AutoTestInput(int *x, int *y);
void Vitanum_AutoTestBattle(int mode, int activeSpecies, unsigned moveCount, int withdrawSlot, int withdrawPP);
void Vitanum_AutoTestBag(unsigned pocket);
int Vitanum_AutoTestTargetSpecies(void);
void Vitanum_AutoTestParty(int screen, int target);
void Vitanum_Fatal(const char *message);
void Vitanum_Log(const char *message);
unsigned Vitanum_CompilePostProgram(const char *vertex,const char *fragment);
unsigned Vitanum_CompileGeometryProgram(const char *vertex,const char *fragment);
void Vitanum_InitializeRegisters(void);

#ifdef __cplusplus
}
#endif
#endif
