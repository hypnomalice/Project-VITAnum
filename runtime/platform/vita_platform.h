#ifndef VITANUM_VITA_PLATFORM_H
#define VITANUM_VITA_PLATFORM_H

#ifdef __cplusplus
extern "C" {
#endif

int Vitanum_PlatformInit(void);
void Vitanum_PollInput(void);
void Vitanum_PollInputPreVBlank(void);
void Vitanum_SetRowanBallTouch(int active);
void Vitanum_SetNamingScreen(int active);
void Vitanum_SetFirstRunScreen(int active);
void Vitanum_SetDevMenuScreen(int active);
void Vitanum_SetBattleSubmenuScreen(int active);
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
void Vitanum_Fatal(const char *message);
void Vitanum_Log(const char *message);
unsigned Vitanum_CompilePostProgram(const char *vertex,const char *fragment);
unsigned Vitanum_CompileGeometryProgram(const char *vertex,const char *fragment);
void Vitanum_InitializeRegisters(void);

#ifdef __cplusplus
}
#endif
#endif
