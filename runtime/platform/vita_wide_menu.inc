/* Recompose live original pixels. Native glyphs/sprites never stretch. A full
 * 192-row native page remains available above the 40-row bottom controls. */
static void EnsureWideMenuTargets(){
 if(sWideMenuTextures[0][0])return;GLint fbo=0,vp[4];glGetIntegerv(GL_FRAMEBUFFER_BINDING,&fbo);glGetIntegerv(GL_VIEWPORT,vp);
 for(int engine=0;engine<2;++engine){glGenTextures(3,sWideMenuTextures[engine]);glGenFramebuffers(3,sWideMenuFbos[engine]);for(int i=0;i<3;++i){
  glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,sWideMenuTextures[engine][i]);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,256,192,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
  glBindFramebuffer(GL_FRAMEBUFFER,sWideMenuFbos[engine][i]);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,sWideMenuTextures[engine][i],0);if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)Vitanum_Fatal("Wide menu framebuffer incomplete");
  glViewport(0,0,256,192);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
 }}glBindFramebuffer(GL_FRAMEBUFFER,fbo);glViewport(vp[0],vp[1],vp[2],vp[3]);
}
static void WideMenuRect(GLuint tex,int sx,int sy,int sw,int sh,int x,int y,int w,int h){
 int x0=x*960/408,x1=(x+w)*960/408,y0=y*544/232,y1=(y+h)*544/232;
 FastBlitBattleQuad(tex,x0,544-y1,x1-x0,y1-y0,sx/256.0f,(sx+sw)/256.0f,1.0f-(sy+sh)/192.0f,1.0f-sy/192.0f,false);
}
static void WideMenuButton(GLuint tex,int sx,int sy,int sw,int sh,int x,int y,int w,int h){
 const int c=4;
 WideMenuRect(tex,sx,sy,c,c,x,y,c,c);WideMenuRect(tex,sx+sw-c,sy,c,c,x+w-c,y,c,c);
 WideMenuRect(tex,sx,sy+sh-c,c,c,x,y+h-c,c,c);WideMenuRect(tex,sx+sw-c,sy+sh-c,c,c,x+w-c,y+h-c,c,c);
 WideMenuRect(tex,sx+c,sy,1,c,x+c,y,w-2*c,c);WideMenuRect(tex,sx+c,sy+sh-c,1,c,x+c,y+h-c,w-2*c,c);
 WideMenuRect(tex,sx,sy+c,c,1,x,y+c,c,h-2*c);WideMenuRect(tex,sx+sw-c,sy+c,c,1,x+w-c,y+c,c,h-2*c);
 WideMenuRect(tex,sx+sw/2,sy+8,1,1,x+c,y+c,w-2*c,h-2*c);
}
static void DrawWideMenu(){
 const VitanumWideMenu *v=Vitanum_WideMenu();if(!v->kind||!v->pixels||!Vitanum_FieldUIAllowed())return;
 const GLuint main=sWideMenuTextures[0][sWideMenuSlot];
 static GLuint canvas[3]={};static unsigned slot=0,uploaded=0;glActiveTexture(GL_TEXTURE0);
 if(!canvas[0]){glGenTextures(3,canvas);for(int i=0;i<3;++i){glBindTexture(GL_TEXTURE_2D,canvas[i]);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,408,232,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);}}
 if(uploaded!=v->revision){slot=(slot+1)%3;glBindTexture(GL_TEXTURE_2D,canvas[slot]);uint32_t *dst=(uint32_t *)vglGetTexDataPointer(GL_TEXTURE_2D);if(dst){for(int row=0;row<232;++row)memcpy(dst+(231-row)*408,v->pixels+row*408,408u*4u);}else for(int row=0;row<232;++row)glTexSubImage2D(GL_TEXTURE_2D,0,0,231-row,408,1,GL_RGBA,GL_UNSIGNED_BYTE,v->pixels+row*408);uploaded=v->revision;}
 FastBlitBattleQuad(canvas[slot],0,0,960,544,0,1,0,1,false);
 if(v->kind==1){
  if(v->custom){
   WideMenuRect(main,0,0,104,192,0,0,104,192);
   if(v->page==0)WideMenuRect(main,176,72,80,16,328,72,80,16);
   else if(v->page==2)WideMenuRect(main,176,48,80,8,328,48,80,8);
   if(v->page==0)WideMenuRect(main,168,184,88,8,320,184,88,8);
  }else {WideMenuRect(main,0,32,256,160,76,32,256,160);WideMenuRect(main,0,16,104,16,76,16,104,16);}
  /* A clean title strip crosses the entire width; title glyphs remain 1:1. */
  WideMenuRect(main,248,0,8,16,0,0,408,16);WideMenuRect(main,0,0,144,16,0,0,144,16);
 }else{
  WideMenuRect(main,0,24,104,112,0,24,104,112);WideMenuRect(main,128,148,1,44,0,148,408,44);WideMenuRect(main,0,148,112,44,32,148,112,44);WideMenuRect(main,128,148,128,44,248,148,128,44);WideMenuRect(main,248,56,8,72,400,56,8,72);

 }
 unsigned reg=s_reg_GX_MASTER_BRIGHT,mode=(reg>>14)&3,amount=reg&31;
 if(!mode){unsigned bld=s_reg_G2_BLDCNT,m=(bld>>6)&3;if((bld&63)==63&&(m==2||m==3)){mode=m==2?1:2;amount=s_reg_G2_BLDY&31;}}
 if(mode&&amount){EnsureSolidFadeProgram();static const float q[]={-1,-1,0,-1,1,0,1,-1,0,1,-1,0,-1,1,0,1,1,0};glBindFramebuffer(GL_FRAMEBUFFER,0);glViewport(0,0,960,544);glUseProgram(sSolidFadeProgram);float color=mode==1?1.0f:0.0f;if(sSolidFadeColor>=0)glUniform4f(sSolidFadeColor,color,color,color,(amount>16?16:amount)/16.0f);glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);glEnableVertexAttribArray(0);glDisableVertexAttribArray(1);glDisableVertexAttribArray(2);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,3*sizeof(float),q);glDrawArrays(GL_TRIANGLES,0,6);glDisable(GL_BLEND);}
}
