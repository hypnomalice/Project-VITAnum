// Compose Platinum's live capsule layers without scaling the editor across the gap.
static void DrawCapsuleRaster(bool isSub, bool topHalf, bool bg0Is3D,
    const int *priority, const bool *plotted, unsigned objects, const float *backdrop, bool transparent, float bg1Opacity)
{
    const GLuint fbo = sWideMenuFbos[sWideMenuRaster][sWideMenuSlot];
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glViewport(0, 0, 256, 192);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(backdrop[0], backdrop[1], backdrop[2], transparent ? 0.0f : 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    const float lo = topHalf ? 0.5f : 0.0f;
    const float hi = lo + 0.5f;
    const float quad[] = {-1,-1,0, 0,lo, -1,1,0, 0,hi, 1,-1,0, 1,lo,
                           1,-1,0, 1,lo, -1,1,0, 0,hi, 1,1,0, 1,hi};
    const bool prompt = Vitanum_CapsuleMode() == VITANUM_CAPSULE_PROMPT;
    for (int prio = 3; prio >= 0; --prio) {
        for (int bg = 3; bg >= 0; --bg) {
            if (prompt && bg == 0) continue;
            const bool geometry = !isSub && bg == 0 && bg0Is3D;
            if ((plotted[bg] || geometry) && priority[bg] == prio) {
                const GLuint layer = geometry ? g3RenderTextureId : s_bgTextureId[bg];
                FastBlitTexturedTriangles(layer, 0, 0, 256, 192, quad, 6, true, fbo, bg == 1 ? bg1Opacity : 1.0f);
            }
        }
        if (objects & (1u << prio))
            FastBlitTexturedTriangles(s_objTextureId[prio], 0, 0, 256, 192, quad, 6, true, fbo);
    }
    glUseProgram(g2shaderProgramID);
}

static void DrawCapsuleEditor(GLuint texture)
{
    // Swatches are sampled from the live editor, so palette changes also fill the widescreen margins.
    ScratchBlit(texture, {0, 2, 1, 1}, {0, 0, 960, 435});
    ScratchBlit(texture, {18, 142, 1, 5}, {0, 435, 960, 15});
    ScratchBlit(texture, {54, 150, 1, 32}, {36, 450, 888, 94});
    ScratchBlit(texture, {0, 150, 12, 32}, {0, 450, 36, 94});
    // Mirror the rail at the right; the original right edge holds the drag-only OAM cell.
    FastBlitBattleQuad(texture, 924, 0, 36, 94, 12.0f / 256.0f, 0.0f,
        1.0f - 182.0f / 192.0f, 1.0f - 150.0f / 192.0f, false);
    for (const auto &region : VITANUM_CAPSULE_REGIONS)
        ScratchBlit(texture, region.ds, region.vita);
    for (const auto &region : VITANUM_CAPSULE_BUTTONS)
        ScratchBlit(texture, region.ds, region.vita);
}

static void DrawCapsuleTest(GLuint texture)
{
    // All geometry, particles and OBJ frames keep their DS proportions and share one translation.
    ScratchBlit(texture, {0, 6, 1, 150}, {0, 0, 960, 450});
    ScratchBlit(texture, {30, 6, 226, 150}, {0, 0, 678, 450});
    ScratchBlit(texture, {255, 6, 1, 150}, {678, 0, 282, 450});
    ScratchBlit(texture, {0, 157, 1, 1}, {0, 450, 960, 94});

    // Tile the original message-box fill between the live text and the right cap.
    ScratchBlit(texture, {104, 161, 1, 31}, {387, 435, 423, 93});
    ScratchBlit(texture, {0, 161, 104, 31}, {78, 435, 312, 93});
    ScratchBlit(texture, {231, 161, 25, 31}, {807, 435, 75, 93});
}

static void PresentCapsuleScreen(unsigned mode)
{
    const bool test = mode == VITANUM_CAPSULE_TEST;
    const bool mainTop = (s_reg_GX_POWCNT & 0x8000u) != 0;
    const bool sub = test ? !mainTop : mainTop;
    const bool topHalf = test;
    sWideMenuSlot = (sWideMenuSlot + 1) % 3;
    sWideMenuRaster = sub;
    DrawEngine(sub);
    sWideMenuRaster = -1;

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    const GLuint texture = sWideMenuTextures[sub][sWideMenuSlot];
    if (test) DrawCapsuleTest(texture);
    else DrawCapsuleEditor(texture);

    if (mode == VITANUM_CAPSULE_PROMPT) {
        const auto &view = VITANUM_CENTER_VIEW;
        BlitPCRegion(s_bgTextureId[0], topHalf, 0, 0, 256, 192, view.x, view.y, view.width, view.height);
    }

    int x, y;
    if (mode == VITANUM_CAPSULE_EDITOR && sCapsuleDrag.load() && Vitanum_GetCapsuleDragPoint(&x, &y)) {
        // Only the actively held OBJ uses the parking cell. Draw its original pixels at the live touch.
        BlitPCRegion(s_objTextureId[1], topHalf, 232, 168, 16, 16, x - 24, y - 24, 48, 48);
    }
    DrawNativeMenuFade();
    if (const unsigned fade = sCapsuleScreen.load() >> 2)
        DrawNativeScreenTint(0.0f, fade / 3.0f);
    sFast3DHandled = true;
}
