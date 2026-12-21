static void PresentPoffinKitchenEdges()
{
    // The kitchen repeats every 32 DS pixels. Its top-left repeat is
    // clear of the pot and effects, so the extensions sample the same
    // composited tile, including the current palette and brightness.
    static const auto vertices = [] {
        std::array<float, 24 * 6 * 5> result{};
        auto output = result.begin();
        for (int side = 0; side < 2; ++side) {
            const int leftEdge = side ? 840 : 0;
            const int rightEdge = side ? 960 : 120;
            const int patternOrigin = side ? 840 : -60;
            for (int tileX = patternOrigin; tileX < rightEdge; tileX += 90) {
                const int left = tileX < leftEdge ? leftEdge : tileX;
                const int right = tileX + 90 > rightEdge ? rightEdge : tileX + 90;
                const float x0 = left / 480.0f - 1.0f;
                const float x1 = right / 480.0f - 1.0f;
                const float u0 = (left - tileX) / 720.0f;
                const float u1 = (right - tileX) / 720.0f;
                for (int row = 0; row < 6; ++row) {
                    const float y0 = 1.0f - (2 + (row + 1) * 90) / 272.0f;
                    const float y1 = 1.0f - (2 + row * 90) / 272.0f;
                    const float quad[] = {
                        x0,y0,0,u0,5.0f/6, x0,y1,0,u0,1, x1,y0,0,u1,5.0f/6,
                        x1,y0,0,u1,5.0f/6, x0,y1,0,u0,1, x1,y1,0,u1,1
                    };
                    output = std::copy(std::begin(quad), std::end(quad), output);
                }
            }
        }
        return result;
    }();
    FastBlitTexturedTriangles(sNativeSceneTexture, 0, 0, 960, 544,
        vertices.data(), vertices.size() / 5, false);
}

static void PresentPoffinResult()
{
    constexpr float backgroundU = 1.5f / 256;
    constexpr float backgroundV = 0.25f;
    FastBlitBattleQuad(sNativeSceneTexture, 0, 2, 120, 540,
        backgroundU, backgroundU, backgroundV, backgroundV, false);
    FastBlitBattleQuad(sNativeSceneTexture, 840, 2, 120, 540,
        backgroundU, backgroundU, backgroundV, backgroundV, false);
    if (!Vitanum_PoffinPromptActive())
        return;

    const int centers[] = {VITANUM_POFFIN_YES_X, VITANUM_POFFIN_NO_X};
    const int sourceRows[] = {VITANUM_POFFIN_YES_DS_Y, VITANUM_POFFIN_NO_DS_Y};
    // Cover both old button positions before copying the live animation frames.
    for (int top : sourceRows) {
        const int bottom = 542 - (top + 32) * 540 / 192;
        FastBlitBattleQuad(sNativeSceneTexture, 658, bottom - 2, 139, 94,
            backgroundU, backgroundU, backgroundV, backgroundV, false);
    }
    for (int i = 0; i < 2; ++i) {
        const int top = sourceRows[i];
        FastBlitBattleQuad(sNativeSceneTexture, centers[i] - VITANUM_POFFIN_BUTTON_W / 2,
            544 - VITANUM_POFFIN_BUTTON_Y - VITANUM_POFFIN_BUTTON_H,
            VITANUM_POFFIN_BUTTON_W, VITANUM_POFFIN_BUTTON_H,
            VITANUM_POFFIN_BUTTON_DS_X / 256.0f,
            (VITANUM_POFFIN_BUTTON_DS_X + 48) / 256.0f,
            1.0f - (top + 32) / 192.0f, 1.0f - top / 192.0f, false);
    }
}

static void PresentPoffinScreen()
{
    PresentNativeScene();
    if (s_reg_GX_DISPCNT & (1u << 8))
        PresentPoffinKitchenEdges();
    else
        PresentPoffinResult();
}
