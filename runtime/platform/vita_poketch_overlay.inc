#include "poketch_raster_cache.inc"
#include "poketch_case.inc"
extern "C" int G2SIM_RenderPoketchRGBA(u32 *out);
/* Independent watch textures: never rotate or upload the world's BG rings. */
static void EnsurePoketchTargets(){
 EnsurePoketchRasterCache();if(sPoketchTextures[0])return;
 sPoketchNativePixels=(u32 *)calloc(256*192,4);sPoketchCasePixels=(u32 *)calloc(280*216,4);sPoketchCaseBase=(u32 *)calloc(280*216,4);
 if(!sPoketchNativePixels||!sPoketchCasePixels||!sPoketchCaseBase)Vitanum_Fatal("Poketch pixels allocation failed");
 glActiveTexture(GL_TEXTURE0);glGenTextures(3,sPoketchTextures);
 for(unsigned i=0;i<3;++i){glBindTexture(GL_TEXTURE_2D,sPoketchTextures[i]);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,280,216,0,GL_RGBA,GL_UNSIGNED_BYTE,sPoketchCasePixels);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);}
}
static void DrawPoketchOverlay(){
 const u32 now=SDL_GetTicks();float value=VitanumPoketch_Value(&sPoketchOverlay,now);
 if(value<=0){sPoketchInputsValid=false;return;}
 if(!PoketchOverlayContext()){sPoketchOverlay.open=0;sPoketchOverlay.from=0;sPoketchOverlay.gate=1;sPoketchInputsValid=false;return;}
 EnsurePoketchTargets();BeginPresentationRaster();u64 started=SDL_GetPerformanceCounter();bool reused=ReusePoketchRaster(),changed=!reused;
 if(changed){g_vitanumBattleWideStage=0;if(!G2SIM_RenderPoketchRGBA(sPoketchNativePixels)){sPoketchInputsValid=false;G2SIM_EndRaster();return;}++sPoketchDraws;}else ++sPoketchReuses;
 if(changed||sPoketchGlassPainted!=(sPoketchOverlay.transparent!=0)){
  PaintPoketchCase(sPoketchOverlay.transparent!=0);sPoketchSlot=(sPoketchSlot+1)%3;glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,sPoketchTextures[sPoketchSlot]);
  if(void *p=vglGetTexDataPointer(GL_TEXTURE_2D))memcpy(p,sPoketchCasePixels,280*216*4);else glTexSubImage2D(GL_TEXTURE_2D,0,0,0,280,216,GL_RGBA,GL_UNSIGNED_BYTE,sPoketchCasePixels);
 }
 G2SIM_EndRaster();u64 elapsed=SDL_GetPerformanceCounter()-started;sPoketchRasterTicks+=elapsed;if(elapsed>sPoketchMaxRasterTicks)sPoketchMaxRasterTicks=elapsed;
 int y=VitanumPoketch_Top(&sPoketchOverlay,SDL_GetTicks());
 if(y<544){int bottom=y+VITANUM_POKETCH_H,clipped=bottom>544?bottom-544:0;
  FastBlitBattleQuad(sPoketchTextures[sPoketchSlot],VITANUM_POKETCH_X,544-bottom+clipped,VITANUM_POKETCH_W,VITANUM_POKETCH_H-clipped,0,1,1.0f-(float)clipped/VITANUM_POKETCH_H,0,true);
 }
}
