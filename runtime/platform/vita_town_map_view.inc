static void PresentTownMap(const VitanumTownMapFrame &frame)
{
    const bool zoom = (frame.state & TOWN_VITA_ZOOM) != 0;
    EnsureWideMenuTargets();
    sWideMenuSlot = (sWideMenuSlot + 1) % 3;
    sWideMenuRaster = zoom;
    DrawEngine(zoom);
    sWideMenuRaster = -1;

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(98.0f/255, 131.0f/255, 213.0f/255, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    const GLuint map = sWideMenuTextures[zoom][sWideMenuSlot];
    ScratchBlit(map, {TOWN_MAP_SRC_X, TOWN_MAP_SRC_Y, TOWN_MAP_SRC_W, TOWN_MAP_SRC_H},
        {TOWN_MAP_X, TOWN_MAP_Y, TOWN_MAP_SRC_W*TOWN_MAP_SCALE, TOWN_MAP_SRC_H*TOWN_MAP_SCALE});
    if (zoom && frame.cursor) {
        static GLuint cursor;
        if (!cursor) cursor = MakePCTexture(16, 16, frame.cursor, false);
        const int x = TOWN_MAP_X + (frame.cursorX - TOWN_MAP_SRC_X - 8)*TOWN_MAP_SCALE;
        const int y = TOWN_MAP_Y + (frame.cursorY - TOWN_MAP_SRC_Y - 8)*TOWN_MAP_SCALE;
        const int size = 16*TOWN_MAP_SCALE;
        if (x >= TOWN_MAP_X && x + size <= TOWN_MAP_X + TOWN_MAP_SRC_W*TOWN_MAP_SCALE
            && y >= TOWN_MAP_Y && y + size <= TOWN_MAP_Y + TOWN_MAP_SRC_H*TOWN_MAP_SCALE)
            FastBlitBattleQuad(cursor, x, 544-y-size, size, size, 0, 1, 0, 1, true);
    }
    static GLuint panelTextures[3], footer;
    static unsigned previousRevision = ~0u, panelSlot;
    if (!footer) {
        const uint32_t gold = 0xff31b4eeu;
        footer = MakePCTexture(1, 1, &gold, false);
    }
    FastBlitBattleQuad(footer, 0, 0, 960, 544 - TOWN_MAP_FOOTER_Y, 0, 1, 0, 1, false);

    if (frame.revision != previousRevision) {
        panelSlot = (panelSlot + 1) % 3;
        if (!panelTextures[panelSlot]) {
            panelTextures[panelSlot] = MakePCTexture(TOWN_MAP_PANEL_W, TOWN_MAP_PANEL_H, frame.pixels, false);
        } else {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, panelTextures[panelSlot]);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, TOWN_MAP_PANEL_W, TOWN_MAP_PANEL_H,
                GL_RGBA, GL_UNSIGNED_BYTE, frame.pixels);
        }
        previousRevision = frame.revision;
    }
    FastBlitBattleQuad(panelTextures[panelSlot], TOWN_MAP_PANEL_X, 0, TOWN_MAP_PANEL_W,
        TOWN_MAP_PANEL_H, 0, 1, 0, 1, false);
    DrawNativeMenuFade();
    sFast3DHandled = true;
}
