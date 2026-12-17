static void PresentDance()
{
    EnsureWideMenuTargets();
    sWideMenuSlot = (sWideMenuSlot + 1) % 3;
    sWideMenuRaster = 0;
    DrawEngine(FALSE);
    sWideMenuRaster = -1;

    const bool controlsVisible = Vitanum_DanceControls();
    constexpr int stageRows = 153, stageHeight = 438;
    const VitanumViewport field = controlsVisible ? VitanumViewport{120, 0, 720, stageHeight} : VITANUM_CENTER_VIEW;
    const int sourceRows = controlsVisible ? stageRows : 192;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(45.0f/255.0f, 48.0f/255.0f, 66.0f/255.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    const bool mainTop = (s_reg_GX_POWCNT & 0x8000u) != 0;
    const GLuint stage = sWideMenuTextures[0][sWideMenuSlot];
    // Extend the live gradient and floor without repeating the dancers or feedback sprites.
    BlitPCRegion(s_bgTextureId[3], mainTop, 0, 0, 1, sourceRows,
        0, field.y, 120, field.height);
    BlitPCRegion(s_bgTextureId[3], mainTop, 255, 0, 1, sourceRows,
        840, field.y, 120, field.height);
    ScratchBlit(stage, {0, 0, 256, sourceRows}, field);

    if (controlsVisible) {
        ScratchBlit(stage, {0, stageRows, 256, 192-stageRows}, {VITANUM_DANCE_BEAT_X, 453, VITANUM_DANCE_BEAT_W, 84});
        glUseProgram(g2shaderProgramID);
        sWideMenuRaster = 1;
        DrawEngine(TRUE);
        sWideMenuRaster = -1;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        const GLuint pads = sWideMenuTextures[1][sWideMenuSlot];
        constexpr int half = VITANUM_DANCE_PAD_SIZE / 2;
        for (const auto &pad : VITANUM_DANCE_PADS) {
            ScratchBlit(pads, {pad.sourceX, pad.sourceY, 80, 80}, {pad.x-half,
                VITANUM_DANCE_PAD_Y-half, VITANUM_DANCE_PAD_SIZE, VITANUM_DANCE_PAD_SIZE}, true);
        }
    }
    DrawNativeMenuFade();
    sFast3DHandled = true;
}
