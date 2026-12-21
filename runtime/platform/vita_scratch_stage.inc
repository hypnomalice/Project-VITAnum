// Both DS engines are rasterized in their native orientation into the menu targets.
extern "C" const uint32_t *Vitanum_ScratchLabelPixels(void);

static void DrawScratchRaster(bool isSub, bool topHalf, const int *priority,
    const bool *plotted, unsigned objects, const float *backdrop)
{
    const GLuint fbo = sWideMenuFbos[isSub][sWideMenuSlot];
    const bool prompt = !isSub && Vitanum_ScratchMode() == VITANUM_SCRATCH_DIALOG && sScratchSettledSlot >= 0;
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glViewport(0, 0, 256, 192);
    glDisable(GL_SCISSOR_TEST);
    if (prompt || (!isSub && Vitanum_ScratchMode() == VITANUM_SCRATCH_SELECT)) glClearColor(0, 0, 0, 0);
    else if (isSub) glClearColor(0.7059f, 0.7059f, 1.0f, 1.0f);
    else glClearColor(backdrop[0], backdrop[1], backdrop[2], 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    const float lo = topHalf ? 0.5f : 0.0f;
    const float hi = lo + 0.5f;
    const float quad[] = {-1,-1,0, 0,lo, -1,1,0, 0,hi, 1,-1,0, 1,lo,
                           1,-1,0, 1,lo, -1,1,0, 0,hi, 1,1,0, 1,hi};
    if (prompt) {
        if (plotted[2]) FastBlitTexturedTriangles(s_bgTextureId[2], 0, 0, 256, 192, quad, 6, true, fbo);
        glUseProgram(g2shaderProgramID);
        return;
    }
    for (int prio = 3; prio >= 0; --prio) {
        for (int bg = 3; bg >= 0; --bg) {
            if (plotted[bg] && priority[bg] == prio)
                FastBlitTexturedTriangles(s_bgTextureId[bg], 0, 0, 256, 192, quad, 6, true, fbo);
        }
        if (objects & (1u << prio))
            FastBlitTexturedTriangles(s_objTextureId[prio], 0, 0, 256, 192, quad, 6, true, fbo);
    }
    glUseProgram(g2shaderProgramID);
}

static void ScratchBlit(GLuint texture, VitanumViewport from, VitanumViewport to, bool alpha = false)
{
    FastBlitBattleQuad(texture, to.x, 544 - to.y - to.height, to.width, to.height,
        from.x / 256.0f, (from.x + from.width) / 256.0f,
        1.0f - (from.y + from.height) / 192.0f, 1.0f - from.y / 192.0f, alpha);
}

static void DrawScratchStage(unsigned state, int slot)
{
    const unsigned mode = state & 3u;
    const unsigned color = (state >> 2) & 3u;
    const unsigned card = (state >> 4) & 3u;
    const GLuint touch = sWideMenuTextures[0][slot];
    const GLuint prize = sWideMenuTextures[1][slot];
    static GLuint frames[4];
    static GLuint labels;

    if (!frames[color]) {
        struct Palette { uint32_t body, light, dark; };
        // The original ticket palette variants supply the shared frame and bands.
        static constexpr Palette palettes[] = {
            {0xffd25b07, 0xffeea418, 0xffbd5a00},
            {0xff5b07af, 0xffa429ff, 0xff5a00ac},
            {0xff0062d2, 0xff08cdee, 0xff0062de},
            {0xff07772a, 0xff31bd08, 0xff007329},
        };
        const auto &p = palettes[color];
        auto *pixels = static_cast<uint32_t *>(malloc(480u * 272u * sizeof(uint32_t)));
        if (!pixels) Vitanum_Fatal("Could not allocate Scratch-Off frame pixels");
        std::fill_n(pixels, 480 * 272, 0xffffb4b4);
        auto rect = [&](int x, int y, int w, int h, uint32_t pixel) {
            for (int row = y; row < y + h; ++row)
                std::fill_n(pixels + (271 - row) * 480 + x, w, pixel);
        };
        rect(6, 7, 468, 257, 0xff313131);
        rect(11, 7, 458, 251, p.light);
        rect(18, 7, 444, 244, 0xff313131);
        rect(30, 14, 420, 234, p.body);
        rect(31, 18, 418, 25, p.dark);
        rect(31, 42, 418, 1, p.light);
        rect(31, 224, 418, 23, p.dark);
        rect(31, 224, 418, 1, p.light);
        rect(287, 51, 1, 161, p.dark);
        rect(288, 51, 1, 161, p.light);
        frames[color] = MakePCTexture(480, 272, pixels, false);
        free(pixels);
    }
    FastBlitBattleQuad(frames[color], 0, 0, 960, 544, 0, 1, 0, 1, false);

    if (mode == VITANUM_SCRATCH_SELECT) {
        // Extend an unobstructed swatch from the same ticket panel across the picker.
        FastBlitBattleQuad(frames[color], 62, 48, 836, 460, 0.1f, 0.1f, 0.5f, 0.5f, false);
        ScratchBlit(touch, {0, 0, 256, 192}, VITANUM_SCRATCH_PICK_VITA, true);
        if (state & VITANUM_SCRATCH_PICK_PROMPT)
            ScratchBlit(prize, {4, 145, 248, 47}, {205, 414, 550, 96});
    } else if (mode == VITANUM_SCRATCH_GAME) {
        if (!(state & VITANUM_SCRATCH_CARD_MOVING)) {
            ScratchBlit(touch, VITANUM_SCRATCH_BOARD_DS, VITANUM_SCRATCH_BOARD_VITA);
            ScratchBlit(prize, {25, 16, 206, 176}, {603, 100, 292, 336});
            ScratchBlit(touch, VITANUM_SCRATCH_FOOT_DS, VITANUM_SCRATCH_FOOT_VITA);
        }
        if (!labels)
            labels = MakePCTexture(128, 96, Vitanum_ScratchLabelPixels(), false);
        auto label = [&](unsigned row, int center, int top) {
            FastBlitBattleQuad(labels, center - 128, 544 - top - 32, 256, 32, 0, 1,
                row / 6.0f, (row + 1) / 6.0f, true);
        };
        label(card < 3 ? card : 2, 302, 46);
        label(3, 750, 46);
        label(4, 205, 458);
        label(5, 750, 458);
    } else {
        ScratchBlit(touch, {0, 0, 256, 192}, VITANUM_SCRATCH_FULL_VITA);
        ScratchBlit(prize, {0, 0, 256, 192}, {606, 166, 288, 216});
    }
    DrawNativeMenuFade();
}

static void PresentScratchScreen(unsigned state)
{
    const unsigned mode = state & 3u;
    if (state & VITANUM_SCRATCH_CARD_MOVING) {
        // The game can scroll off its DS canvases without showing their empty banks.
        if (sScratchSettledSlot >= 0) DrawScratchStage(sScratchSettledState, sScratchSettledSlot);
        else DrawScratchStage(state, sWideMenuSlot);
        sFast3DHandled = true;
        return;
    }

    EnsureWideMenuTargets();
    sWideMenuSlot = (sWideMenuSlot + 1) % 3;
    if (sWideMenuSlot == sScratchSettledSlot) sWideMenuSlot = (sWideMenuSlot + 1) % 3;
    sWideMenuRaster = 0;
    DrawEngine(FALSE);
    if (mode == VITANUM_SCRATCH_DIALOG && sScratchSettledSlot >= 0) {
        DrawScratchStage(sScratchSettledState, sScratchSettledSlot);
        constexpr int promptRows = 148;
        VitanumViewport prompt = VITANUM_SCRATCH_FULL_VITA;
        prompt.height = promptRows * prompt.height / 192;
        ScratchBlit(sWideMenuTextures[0][sWideMenuSlot], {0, 0, 256, promptRows}, prompt, true);
    } else {
        sWideMenuRaster = 1;
        DrawEngine(TRUE);
        DrawScratchStage(state, sWideMenuSlot);
        if (mode == VITANUM_SCRATCH_GAME || mode == VITANUM_SCRATCH_SELECT) {
            sScratchSettledState = state;
            sScratchSettledSlot = sWideMenuSlot;
        }
    }
    sWideMenuRaster = -1;
}
