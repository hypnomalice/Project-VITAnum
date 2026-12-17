static void DrawNativeScreenTint(float color, float alpha, GLuint framebuffer = 0, int width = 960, int height = 544)
{
    EnsureSolidFadeProgram();
    static const float quad[] = {-1,-1,0, -1,1,0, 1,-1,0, 1,-1,0, -1,1,0, 1,1,0};
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glViewport(0, 0, width, height);
    glUseProgram(sSolidFadeProgram);
    if (sSolidFadeColor >= 0) glUniform4f(sSolidFadeColor, color, color, color, alpha);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glEnableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), quad);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glDisable(GL_BLEND);
}

extern "C" int Vitanum_GetWindowFade(float *outColor, float *outAlpha);

static void DrawNativeMenuFade()
{
    const unsigned master = s_reg_GX_MASTER_BRIGHT;
    unsigned mode = (master >> 14) & 3, amount = master & 31;
    if (!mode) {
        const unsigned blend = s_reg_G2_BLDCNT, effect = (blend >> 6) & 3;
        if ((blend & 0x39u) == 0x39u && (effect == 2 || effect == 3)) {
            mode = effect == 2 ? 1 : 2;
            amount = s_reg_G2_BLDY & 31;
        }
    }
    if (mode && amount) {
        DrawNativeScreenTint(mode == 1 ? 1.0f : 0.0f, std::min(amount, 16u) / 16.0f);
        return;
    }
    float winColor = 0.0f, winAlpha = 0.0f;
    if (Vitanum_GetWindowFade(&winColor, &winAlpha)) {
        DrawNativeScreenTint(winColor, winAlpha);
    }
}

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
static void WideMenuRect(GLuint tex,int sx,int sy,int sw,int sh,int x,int y,int w,int h,bool mirrorX=false){
 int x0=(x*960+204)/408,x1=((x+w)*960+204)/408,y0=(y*544+116)/232,y1=((y+h)*544+116)/232;
 const float u0=(sw==1)?((sx+0.5f)/256.0f):(sx/256.0f);
 const float u1=(sw==1)?((sx+0.5f)/256.0f):((sx+sw)/256.0f);
 const float vTop=(sh==1)?(1.0f-(sy+0.5f)/192.0f):(1.0f-sy/192.0f);
 const float vBot=(sh==1)?(1.0f-(sy+0.5f)/192.0f):(1.0f-(sy+sh)/192.0f);
 const float ul=mirrorX?u1:u0, ur=mirrorX?u0:u1;
 const float nx0=(float)x0/480.0f-1.0f, nx1=(float)x1/480.0f-1.0f;
 const float ny0=(float)(544-y1)/272.0f-1.0f, ny1=(float)(544-y0)/272.0f-1.0f;
 const float quad[]={
  nx0,ny0,0, ul,vBot,  nx0,ny1,0, ul,vTop,  nx1,ny0,0, ur,vBot,
  nx1,ny0,0, ur,vBot,  nx0,ny1,0, ul,vTop,  nx1,ny1,0, ur,vTop
 };
 FastBlitTexturedTriangles(tex,0,0,960,544,quad,6,false);
}

/* Balanced 144px left Pokemon showcase (x=0..144) reused consistently across
 * every non-detail Summary page so the portrait and nameplate never jump.
 * Samples dsX=2 for the olive/amber/item-grey extensions to avoid DS x=0 bevel. */
static void DrawSummaryLeftShowcase(GLuint main)
{
    WideMenuRect(main, 2, 16, 1, 176, 0, 16, 22, 176);
    WideMenuRect(main, 2, 16, 101, 176, 22, 16, 101, 176);
    WideMenuRect(main, 2, 16, 1, 176, 123, 16, 21, 176);
}

static void DrawSummaryMovePanel(GLuint main, unsigned detailWidth)
{
    /* Clean olive canvas across y=16..192 so there are no dark gaps. */
    WideMenuRect(main, 103, 29, 1, 1, 0, 16, 408, 176);

    const int split = detailWidth > 108 ? std::min(132u, detailWidth - 4) : 104;
    const int panelX = detailWidth ? 168 : 160;
    const int panelRight = 392;

    /* Left side: either the exact same 144px Pokemon Showcase (browsing) or
     * the anchored Move Details drawer (inspecting) with the yellow nameplate
     * locked at x=20..124 so nothing jumps horizontally on A/B. */
    if (!detailWidth) {
        DrawSummaryLeftShowcase(main);
    } else {
        WideMenuRect(main, 2, 16, 1, 24, 0, 16, 22, 24);
        WideMenuRect(main, 2, 16, 101, 24, 22, 16, 101, 24);
        WideMenuRect(main, 2, 40, 1, 152, 0, 40, 22, 152);
        WideMenuRect(main, 2, 40, split - 2, 152, 22, 40, split - 2, 152);
    }

    /* Right side: unified salmon Move List card (panelX..392) with symmetric
     * 16px outer olive margins and native moves centered cleanly inside at
     * destX = dsX + 86 (zero horizontal jitter between browsing & details). */
    WideMenuRect(main, 112, 16, 1, 18, panelX + 8, 16, panelRight - panelX - 16, 18);
    WideMenuRect(main, 104, 16, 8, 18, panelX, 16, 8, 18);
    WideMenuRect(main, 104, 16, 8, 18, panelRight - 8, 16, 8, 18, true);

    /* Fill body rows y=34..192 using guaranteed cursor-free & drawer-free pixels at y=39
     * (above Move Details drawer y>=40 and left of red cursor x>=132): (110,39)=dark, (105,39)=light. */
    static const int bandY[10] = {34, 50, 64, 82, 96, 114, 128, 146, 160, 178};
    static const int bandH[10] = {16, 14, 18, 14, 18, 14, 18, 14, 18, 14};
    WideMenuRect(main, 104, 39, 1, 1, panelX, 34, 1, 158);
    for (int b = 0; b < 10; ++b) {
        const int srcX = (b & 1) ? 105 : 110;
        WideMenuRect(main, srcX, 39, 1, 1, panelX + 1, bandY[b], panelRight - panelX - 2, bandH[b]);
    }
    WideMenuRect(main, 104, 39, 1, 1, panelRight - 1, 34, 1, 158);

    /* Overlay native top-of-Move-1 / cursor strip (y=31..40) and move body (y=40..192). */
    WideMenuRect(main, 112, 31, 143, 9, 112 + 86, 31, 143, 9);
    const int moveSrcX = (split > 104) ? split : 108;
    WideMenuRect(main, moveSrcX, 40, 255 - moveSrcX, 152, moveSrcX + 86, 40, 255 - moveSrcX, 152);
}
static void DrawWideMenu(){
 const VitanumWideMenu *v=Vitanum_WideMenu();if(!v->kind||!v->pixels||!Vitanum_FieldUIAllowed())return;
 const GLuint main=sWideMenuTextures[0][sWideMenuSlot];
 static GLuint canvas[3]={};static unsigned slot=0,uploaded=0;glActiveTexture(GL_TEXTURE0);
 if(!canvas[0]){glGenTextures(3,canvas);for(int i=0;i<3;++i){glBindTexture(GL_TEXTURE_2D,canvas[i]);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,408,232,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);}}
 if(uploaded!=v->revision){slot=(slot+1)%3;glBindTexture(GL_TEXTURE_2D,canvas[slot]);uint32_t *dst=(uint32_t *)vglGetTexDataPointer(GL_TEXTURE_2D);if(dst){memcpy(dst,v->pixels,408u*232u*4u);}else glTexSubImage2D(GL_TEXTURE_2D,0,0,0,408,232,GL_RGBA,GL_UNSIGNED_BYTE,v->pixels);uploaded=v->revision;}
 FastBlitBattleQuad(canvas[slot],0,0,960,544,0,1,1,0,false);
 if(v->kind==1){
  if(v->custom){
   DrawSummaryLeftShowcase(main);
   if(v->page==0)WideMenuRect(main,180,72,72,16,300,72,72,16);
   else if(v->page==2)WideMenuRect(main,176,48,68,8,296,48,68,8);
   if(v->page==0)WideMenuRect(main,170,184,73,8,290,184,73,8);
  }else if (v->battleMoves) {
   DrawSummaryMovePanel(main, v->moveDetailWidth);
  }else {
   WideMenuRect(main, 103, 16, 1, 176, 144, 16, 264, 176);
   WideMenuRect(main, 104, 16, 152, 176, 198, 16, 152, 176);
   WideMenuRect(main, 104, 16, 5, 176, 350, 16, 5, 176, true);
   DrawSummaryLeftShowcase(main);
  }
  /* A clean title strip crosses the entire width; title & [A] prompt remain 1:1. */
  WideMenuRect(main,248,0,8,16,0,0,408,16);
  WideMenuRect(main,0,0,144,16,0,0,144,16);
  WideMenuRect(main,192,0,64,16,344,0,64,16);
 }else if (!v->custom) {
  const GLuint sub = sWideMenuTextures[1][sWideMenuSlot];
  const GLuint body = v->page ? sub : main;
  if (!v->page) {
   // Main Pokédex entry (INFO / AREA / CRY / SIZE):
   // 1. Seamless top brown header bar (y=0..17) without the orphan right-edge DS divider at x=241.
   WideMenuRect(body, 128, 0, 1, 17, 0, 0, 408, 17);
   WideMenuRect(body, 0, 0, 236, 17, 76, 0, 236, 17);
   // 2. Seamless 8x8 tiled checkerboard wings (y=17..192) preserving vertical band shading:
   //    Fill each wing cleanly with unshifted dsX=0 first (zero 1px seams between columns!),
   //    then overdraw only the alternating +4px vertically shifted 4px checker columns.
   WideMenuRect(body, 0, 17, 1, 175, 0, 17, 76, 175);
   WideMenuRect(body, 0, 17, 1, 175, 332, 17, 76, 175);
   for (int x = 0; x < 76; x += 4) {
    if ((((76 - x) / 4) & 1) != 0) {
     WideMenuRect(body, 0, 21, 1, 171, x, 17, 4, 171);
     WideMenuRect(body, 0, 184, 1, 4, x, 188, 4, 4);
    }
   }
   for (int x = 332; x < 408; x += 4) {
    if ((((x - 332) / 4) & 1) != 0) {
     WideMenuRect(body, 0, 21, 1, 171, x, 17, 4, 171);
     WideMenuRect(body, 0, 184, 1, 4, x, 188, 4, 4);
    }
   }
   // 3. Center native 256x175 body cleanly unstretched.
   WideMenuRect(body, 0, 17, 256, 175, 76, 17, 256, 175);
   // 4. Close the right end of the yellow species name banner (dsY=22..62) with
   //    a 4px mirrored copy of its native rounded left corner when present on INFO.
   const bool mainOnTop = (s_reg_GX_POWCNT & 0x8000u) != 0;
   const size_t baseRow = mainOnTop ? 192u : 0u;
   /* bg3tex rows are stored bottom-up (row 0 = DS y=191), so DS y=36 is row 155. */
   const u8 *px = bg3tex + ((baseRow + (191u - 36u)) * 256u + 255u) * 4u;
   if (px[0] > 210 && px[1] > 210 && px[2] > 140) {
    WideMenuRect(body, 107, 22, 4, 40, 332, 22, 4, 40, true);
   }
  } else {
   // Sub Pokédex controls view (BACK / NEXT / AREA / CRY / SIZE controls):
   // Clean top brown strip + clean solid olive margins, full unclipped 0..256 center.
   WideMenuRect(body, 0, 0, 1, 40, 0, 0, 76, 40);
   WideMenuRect(body, 255, 0, 1, 40, 332, 0, 76, 40);
   WideMenuRect(body, 4, 48, 1, 1, 0, 40, 76, 152);
   WideMenuRect(body, 4, 48, 1, 1, 332, 40, 76, 152);
   WideMenuRect(body, 0, 0, 256, 192, 76, 0, 256, 192);
  }
  // 5. Seamless bottom tab bar (y=192..232): clean solid brown wings + centered tabs.
  WideMenuRect(sub, 0, 0, 1, 40, 0, 192, 76, 40);
  WideMenuRect(sub, 255, 0, 1, 40, 332, 192, 76, 40);
  WideMenuRect(sub, 0, 0, 256, 40, 76, 192, 256, 40);
 }else{
  // Pokédex List: crop portrait tightly to its rounded frame (no dark halo),
  // fill SEEN/OBTAINED footer from clean gold dsX=2 (no white stripe smear),
  // omit the right-edge DS olive gutter (x>=216), and keep the scrollbar inside.
  WideMenuRect(main, 10, 34, 92, 92, 10, 34, 92, 92);
  WideMenuRect(main, 2, 148, 1, 44, 0, 148, 408, 44);
  WideMenuRect(main, 4, 148, 108, 44, 48, 148, 108, 44);
  WideMenuRect(main, 128, 148, 88, 44, 248, 148, 88, 44);
  WideMenuRect(main, 248, 56, 8, 72, 394, 56, 8, 72);
 }
 DrawNativeMenuFade();
}
