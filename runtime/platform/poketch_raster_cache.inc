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
 u8 *p=sPoketchCurrentInputs;G2SIM_CopySubRasterState(p);p+=G2SIM_SubRasterStateBytes();
#define POKETCH_SNAPSHOT(region) do{memcpy(p,(const void *)&(region),sizeof(region));p+=sizeof(region);}while(0)
 POKETCH_SNAPSHOT(s_HW_DB_BG_VRAM);POKETCH_SNAPSHOT(s_HW_DB_OBJ_VRAM);POKETCH_SNAPSHOT(s_HW_DB_OAM);POKETCH_SNAPSHOT(s_HW_DB_BG_PLTT);POKETCH_SNAPSHOT(s_HW_DB_OBJ_PLTT);
 u32 pow=s_reg_GX_POWCNT,master=s_reg_GXS_DB_MASTER_BRIGHT;POKETCH_SNAPSHOT(pow);POKETCH_SNAPSHOT(master);POKETCH_SNAPSHOT(s_SIM_DBG_BGSenable);POKETCH_SNAPSHOT(s_SIM_DBG_OAMSenable);
#undef POKETCH_SNAPSHOT
 if((size_t)(p-sPoketchCurrentInputs)!=sPoketchInputBytes){sPoketchInputsValid=false;return false;}
 if(sPoketchInputsValid&&!memcmp(sPoketchCurrentInputs,sPoketchPreviousInputs,sPoketchInputBytes))return true;
 memcpy(sPoketchPreviousInputs,sPoketchCurrentInputs,sPoketchInputBytes);sPoketchInputsValid=true;return false;
}
