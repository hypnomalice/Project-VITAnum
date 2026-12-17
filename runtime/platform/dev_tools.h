#ifndef VITANUM_DEV_TOOLS_H
#define VITANUM_DEV_TOOLS_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
int Vitanum_DevToolsInput(unsigned buttons);
int Vitanum_DevToolsActive(void);
int Vitanum_DevToolsContext(void);
const uint32_t *Vitanum_DevToolsPixels(unsigned *revision);
void Vitanum_DevToolsBindSave(void *save);
void Vitanum_DevToolsFieldTick(void *save);
void Vitanum_DevToolsBattleTick(void *battle);
int Vitanum_DevTestPausesAutosave(void);
int Vitanum_DevTestTiming(void);
void Vitanum_DevTestFrame(double ms);
int Vitanum_DevToolsInfiniteHP(void);
int Vitanum_DevToolsInfinitePP(void);
int Vitanum_DevToolsCatchRate(void);
int Vitanum_DevToolsNoEncounters(void);
int Vitanum_DevToolsWalkThroughWalls(void);
void Vitanum_DevMenuFieldTick(void *fieldSystem);
#ifdef __cplusplus
}
#endif
#endif
