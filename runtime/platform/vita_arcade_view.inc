static void PresentBattleArcade()
{
    EnsureWideMenuTargets();
    sWideMenuSlot = (sWideMenuSlot + 1) % 3;
    sWideMenuRaster = 0;
    DrawEngine(FALSE);
    sWideMenuRaster = 1;
    DrawEngine(TRUE);
    sWideMenuRaster = -1;

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);

    const GLuint board = sWideMenuTextures[0][sWideMenuSlot];
    const GLuint controls = sWideMenuTextures[1][sWideMenuSlot];
    const VitanumViewport center = VITANUM_CENTER_VIEW;
    // Sample the top row of the native side panels to extend their stripes
    // without repeating the team slots or obscuring either lineup.
    ScratchBlit(board, {0, 0, 1, 1}, {0, center.y, center.x, center.height});
    ScratchBlit(board, {255, 0, 1, 1}, {840, center.y, 120, center.height});
    ScratchBlit(board, {0, 0, 8, 1}, {0, center.y, 24, center.height});
    ScratchBlit(board, {248, 0, 8, 1}, {936, center.y, 24, center.height});
    ScratchBlit(board, {0, 0, 256, 192}, center);

    constexpr int half = VITANUM_ARCADE_STOP_SIZE / 2;
    ScratchBlit(controls, {73, 41, 110, 110}, {VITANUM_ARCADE_STOP_X - half,
        VITANUM_ARCADE_STOP_Y - half, VITANUM_ARCADE_STOP_SIZE, VITANUM_ARCADE_STOP_SIZE}, true);
    static GLuint label;
    if (!label) label = MakePCTexture(VITANUM_ARCADE_LABEL_W, VITANUM_ARCADE_LABEL_H, Vitanum_ArcadeLabelPixels(), false);
    constexpr int labelWidth = 120, labelHeight = 40;
    FastBlitBattleQuad(label, VITANUM_ARCADE_STOP_X - labelWidth / 2,
        544 - (VITANUM_ARCADE_STOP_Y + half + labelHeight), labelWidth, labelHeight,
        0, 1, 0, 1, true);
    DrawNativeMenuFade();
    sFast3DHandled = true;
}
