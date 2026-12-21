/* Native DS pixel grid: original palette, bezel profile and animated buttons.
 * Only the watch extension is drawn here; the native app owns every LCD pixel. */
static u32 *sPoketchNativePixels,*sPoketchCasePixels,*sPoketchCaseBase;
static u32 sPoketchCaseKey[24];static bool sPoketchCaseValid,sPoketchGlassPainted;
static bool PoketchRound(int x,int y,int l,int t,int w,int h,int r){if(x<l||y<t||x>=l+w||y>=t+h)return false;int dx=x<l+r?l+r-1-x:x>=l+w-r?x-(l+w-r):0,dy=y<t+r?t+r-1-y:y>=t+h-r?y-(t+h-r):0;return dx*dx+dy*dy<=r*r;}
static void PoketchCaseRect(int l,int t,int w,int h,int radius,u32 c){for(int y=t;y<t+h;++y)for(int x=l;x<l+w;++x)if(PoketchRound(x,y,l,t,w,h,radius))sPoketchCaseBase[y*280+x]=c;}
static u32 PoketchCaseColor(unsigned c){unsigned r=c&31,g=(c>>5)&31,b=(c>>10)&31;return (r<<3|r>>2)|((g<<3|g>>2)<<8)|((b<<3|b>>2)<<16)|0xff000000u;}
static void PaintPoketchCase(bool transparent){
 u32 key[24];for(unsigned i=0;i<16;++i)key[i]=PoketchCaseColor(((const u16 *)s_HW_DB_BG_PLTT)[240+i]);for(unsigned i=0;i<8;++i)key[16+i]=sPoketchNativePixels[96*256+8+i];
 if(!sPoketchCaseValid||memcmp(key,sPoketchCaseKey,sizeof(key))){
  memcpy(sPoketchCaseKey,key,sizeof(key));sPoketchCaseValid=true;memset(sPoketchCaseBase,0,280*216*4);
  PoketchCaseRect(80,0,89,214,8,0xff181818u);PoketchCaseRect(85,0,79,214,5,0xff505050u);PoketchCaseRect(91,0,67,214,2,0xff303030u);PoketchCaseRect(92,0,1,214,0,0xff808080u);
  PoketchCaseRect(6,14,271,191,40,key[1]);PoketchCaseRect(8,16,267,187,38,key[7]);PoketchCaseRect(10,17,263,184,37,key[8]);PoketchCaseRect(13,19,257,180,36,key[9]);PoketchCaseRect(16,21,251,176,34,key[4]);
  for(unsigned i=0;i<8;++i)PoketchCaseRect(20+i,22+i,208-2*i,176-2*i,26-i,key[16+i]);
  for(int y=30;y<190;++y)for(int x=28;x<220;++x)if(PoketchRound(x,y,28,30,192,160,18))sPoketchCaseBase[y*280+x]=0;
  PoketchCaseRect(9,94,11,27,3,key[1]);PoketchCaseRect(11,95,8,24,2,key[14]);PoketchCaseRect(12,96,5,1,0,key[9]);PoketchCaseRect(12,104,5,8,0,key[4]);PoketchCaseRect(13,105,3,6,0,key[14]);
  /* A short shadow beneath both original buttons makes the controls sit in
   * front of the outer rim. The live native pixels are copied LAST. */
  PoketchCaseRect(247,48,32,64,8,0xff303030u);PoketchCaseRect(247,112,32,64,8,0xff303030u);
 }
 memcpy(sPoketchCasePixels,sPoketchCaseBase,280*216*4);
 static u8 sLcdInset[160];static bool sLcdInsetReady=false;
 if(!sLcdInsetReady){
  for(int y=0;y<160;++y){int x0=0;while(x0<96&&!PoketchRound(x0,y,0,0,192,160,18))++x0;sLcdInset[y]=(u8)x0;}
  sLcdInsetReady=true;
 }
 if(!transparent){
  for(int y=0;y<160;++y){int x0=sLcdInset[y],w=192-2*x0;if(w>0)memcpy(&sPoketchCasePixels[(y+30)*280+28+x0],&sPoketchNativePixels[(y+16)*256+16+x0],(size_t)w*4u);}
 } else {
  for(int y=0;y<160;++y){
   int x0=sLcdInset[y],x1=192-x0;
   u32 *dst=&sPoketchCasePixels[(y+30)*280+28];
   const u32 *src=&sPoketchNativePixels[(y+16)*256+16];
   for(int x=x0;x<x1;++x){u32 c=src[x];int a=520-(int)(((c&255u)+((c>>8)&255u)+((c>>16)&255u))*110u/100u);if(a<0)a=0;else if(a>255)a=255;dst[x]=(c&0xffffffu)|((u32)a<<24);}
  }
 }
 for(int y=0;y<128;++y){
  u32 *dst=&sPoketchCasePixels[(y+46)*280+246];
  const u32 *src=&sPoketchNativePixels[(y+32)*256+224];
  for(int x=0;x<32;++x){u32 c=src[x];unsigned r=c&255u,g=(c>>8)&255u,b=(c>>16)&255u;if(!(r>160&&g>160&&b>160&&abs((int)r-(int)g)<8&&abs((int)g-(int)b)<8))dst[x]=c;}
 }
 sPoketchGlassPainted=transparent;
}
