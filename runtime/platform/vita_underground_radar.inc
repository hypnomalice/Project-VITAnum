static void DrawUndergroundRadar()
{
    const float value = VitanumPoketch_Value(&sUndergroundRadar, SDL_GetTicks());
    if (value <= 0 || !UndergroundRadarContext()) return;
    const int top = UndergroundRadarTop(value);
    if (top >= 544) return;

    EnsureWideMenuTargets();
    BeginPresentationRaster();
    sWideMenuSlot = (sWideMenuSlot + 1) % 3;
    sWideMenuRaster = 1;
    sUndergroundRadarRaster = true;
    DrawEngine(TRUE);
    sUndergroundRadarRaster = false;
    sWideMenuRaster = -1;
    G2SIM_EndRaster();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // These spans are the original rounded rim in UNDERG_RADAR, including its yellow edge.
    // Restrict only the outside pixels. The original map and live player/secret-base sprites share the same texture.
    constexpr VitanumViewport spans[] = {
        {60, 5, 136, 1}, {58, 6, 140, 1}, {57, 7, 142, 2},
        {56, 9, 144, 127}, {57, 136, 142, 2}, {59, 138, 138, 1},
    };
    const GLuint map = sWideMenuTextures[1][sWideMenuSlot];
    for (const auto &from : spans) {
        const int y = top + (from.y - 5)*2;
        const int height = std::min(from.height*2, 544 - y);
        if (height <= 0) break;
        const int x = VITANUM_RADAR_X + (from.x - 56)*2;
        FastBlitBattleQuad(map, x, 544-y-height, from.width*2, height,
            from.x/256.0f, (from.x+from.width)/256.0f,
            1.0f-(from.y+height*0.5f)/192.0f, 1.0f-from.y/192.0f, false);
    }
}
