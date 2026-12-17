/* Exact, bounded snapshot of every byte the original Sub renderer can read.
 * Original application updates continue even when its final pixels are reused. */
extern "C" unsigned G2SIM_SubRasterStateBytes(void);
extern "C" void G2SIM_CopySubRasterState(void *out);
static u8 *sPoketchCurrentInputs,*sPoketchPreviousInputs;
static size_t sPoketchInputBytes;
static bool sPoketchInputsValid;
static void EnsurePoketchRasterCache(){
 if(sPoketchCurrentInputs&&sPoketchPreviousInputs)return;
 size_t n=G2SIM_SubRasterStateBytes()+sizeof(s_HW_DB_BG_VRAM)+sizeof(s_HW_DB_OBJ_VRAM)+sizeof(s_HW_DB_OAM)+sizeof(s_HW_DB_BG_PLTT)+sizeof(s_HW_DB_OBJ_PLTT)+8+sizeof(s_SIM_DBG_BGSenable)+sizeof(s_SIM_DBG_OAMSenable);
 u8 *a=(u8 *)malloc(n),*b=(u8 *)malloc(n);if(!a||!b){free(a);free(b);return;}
 sPoketchCurrentInputs=a;sPoketchPreviousInputs=b;sPoketchInputBytes=n;sPoketchInputsValid=false;
}
static bool ReusePoketchRaster(){
 EnsurePoketchRasterCache();if(!sPoketchCurrentInputs||!sPoketchPreviousInputs)return false;
 const size_t subBytes=G2SIM_SubRasterStateBytes();
 const u32 pow=s_reg_GX_POWCNT,master=s_reg_GXS_DB_MASTER_BRIGHT;
 /* Fast in-place comparison against sPoketchPreviousInputs (small hot regions first):
  * avoids copying 282 KB into sPoketchCurrentInputs on every cache-hit frame! */
 if(sPoketchInputsValid){
  const u8 *prev=sPoketchPreviousInputs;
  const size_t offBgVram=subBytes;
  const size_t offObjVram=offBgVram+sizeof(s_HW_DB_BG_VRAM);
  const size_t offOam=offObjVram+sizeof(s_HW_DB_OBJ_VRAM);
  const size_t offBgPltt=offOam+sizeof(s_HW_DB_OAM);
  const size_t offObjPltt=offBgPltt+sizeof(s_HW_DB_BG_PLTT);
  const size_t offPow=offObjPltt+sizeof(s_HW_DB_OBJ_PLTT);
  const size_t offMaster=offPow+sizeof(pow);
  const size_t offDbgBg=offMaster+sizeof(master);
  const size_t offDbgOam=offDbgBg+sizeof(s_SIM_DBG_BGSenable);
  G2SIM_CopySubRasterState(sPoketchCurrentInputs);
  if(memcmp(prev+offPow,&pow,sizeof(pow))==0
   && memcmp(prev+offMaster,&master,sizeof(master))==0
   && memcmp(prev+offDbgBg,s_SIM_DBG_BGSenable,sizeof(s_SIM_DBG_BGSenable))==0
   && memcmp(prev+offDbgOam,&s_SIM_DBG_OAMSenable,sizeof(s_SIM_DBG_OAMSenable))==0
   && memcmp(prev+offBgPltt,(const void *)&s_HW_DB_BG_PLTT,sizeof(s_HW_DB_BG_PLTT))==0
   && memcmp(prev+offObjPltt,(const void *)&s_HW_DB_OBJ_PLTT,sizeof(s_HW_DB_OBJ_PLTT))==0
   && memcmp(prev+offOam,(const void *)&s_HW_DB_OAM,sizeof(s_HW_DB_OAM))==0
   && memcmp(prev,sPoketchCurrentInputs,subBytes)==0
   && memcmp(prev+offBgVram,(const void *)&s_HW_DB_BG_VRAM,sizeof(s_HW_DB_BG_VRAM))==0
   && memcmp(prev+offObjVram,(const void *)&s_HW_DB_OBJ_VRAM,sizeof(s_HW_DB_OBJ_VRAM))==0){
   return true;
  }
 } else {
  G2SIM_CopySubRasterState(sPoketchCurrentInputs);
 }
 u8 *p=sPoketchPreviousInputs;
 memcpy(p,sPoketchCurrentInputs,subBytes);p+=subBytes;
#define POKETCH_SNAPSHOT(region) do{memcpy(p,(const void *)&(region),sizeof(region));p+=sizeof(region);}while(0)
 POKETCH_SNAPSHOT(s_HW_DB_BG_VRAM);POKETCH_SNAPSHOT(s_HW_DB_OBJ_VRAM);POKETCH_SNAPSHOT(s_HW_DB_OAM);POKETCH_SNAPSHOT(s_HW_DB_BG_PLTT);POKETCH_SNAPSHOT(s_HW_DB_OBJ_PLTT);
 POKETCH_SNAPSHOT(pow);POKETCH_SNAPSHOT(master);POKETCH_SNAPSHOT(s_SIM_DBG_BGSenable);POKETCH_SNAPSHOT(s_SIM_DBG_OAMSenable);
#undef POKETCH_SNAPSHOT
 if((size_t)(p-sPoketchPreviousInputs)!=sPoketchInputBytes){sPoketchInputsValid=false;return false;}
 sPoketchInputsValid=true;return false;
}
