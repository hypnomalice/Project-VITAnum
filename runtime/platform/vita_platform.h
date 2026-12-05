#ifndef VITANUM_VITA_PLATFORM_H
#define VITANUM_VITA_PLATFORM_H

#ifdef __cplusplus
extern "C" {
#endif

int Vitanum_PlatformInit(void);
void Vitanum_PollInput(void);
void Vitanum_SetRowanBallTouch(int active);
void Vitanum_SetNamingScreen(int active);
void Vitanum_SetFirstRunScreen(int active);
void Vitanum_Fatal(const char *message);
void Vitanum_Log(const char *message);
void Vitanum_InitializeRegisters(void);

#ifdef __cplusplus
}
#endif
#endif
