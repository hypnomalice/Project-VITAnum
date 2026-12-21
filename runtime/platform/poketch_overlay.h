#ifndef VITANUM_POKETCH_OVERLAY_H
#define VITANUM_POKETCH_OVERLAY_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void Vitanum_PoketchOverlayAvailable(int available);
int Vitanum_PoketchOverlayInput(unsigned buttons,int x,int y,int allow,int *dsX,int *dsY);
#ifdef __cplusplus
}
#endif
#endif
