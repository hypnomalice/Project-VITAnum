// Keep the original PC layer ordering, but give its two work areas their own
// Vita viewports. The DS app still owns the wallpaper, sprites and animation.
extern "C" const uint32_t *Vitanum_PCLabelPixels(void);

static void BlitPCRegion(GLuint texture, bool topHalf, int sx, int sy, int sw,
    int sh, int x, int y, int w, int h)
{
    const float top = topHalf ? 1.0f : 0.5f;
    FastBlitBattleQuad(texture, x, 544 - y - h, w, h, sx / 256.0f,
        (sx + sw) / 256.0f, top - (sy + sh) / 384.0f, top - sy / 384.0f, true);
}

static GLuint MakePCTexture(int width, int height, const uint32_t *pixels, bool repeat)
{
    GLuint texture;
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0,
        GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    return texture;
}

static void BlitPCBoxLayer(GLuint texture, bool topHalf, int bg)
{
    if (bg != 3) {
        BlitPCRegion(texture, topHalf, 0, 0, 88, 192, 0, 24, 226, 496);
        BlitPCRegion(texture, topHalf, 88, 161, 24, 31, 226, 440, 62, 80);
    }

    BlitPCRegion(texture, topHalf, 88, 0, 168, 161, 313, 24, 521, 448);
    if (bg != 3) {
        // The held-item plate and its fill cross the original box boundary.
        BlitPCRegion(texture, topHalf, 112, 161, 144, 31, 387, 472, 447, 72);
    }
}

static void DrawPCStorageEngine(bool isSub, bool topHalf, bool bg0Is3D,
    const int *bgPrio, const bool *bgPlotted, unsigned oamDrawnMask, int mode)
{
    const bool compare = mode == 2;
    const bool dial = Vitanum_PCDialActive();
    const bool wideOverlay = sPCWideOverlayActive.load();
    const int cornerPriority = compare ? 1 : 3;
    if (!isSub) {
        static GLuint stripeTexture;
        if (!stripeTexture) {
            uint32_t stripes[8 * 4];
            for (int y = 0; y < 4; ++y)
                for (int x = 0; x < 8; ++x)
                    stripes[y * 8 + x] = (y == 1 || y == 2) ? 0xffcbc47e : 0xff93c470;
            stripeTexture = MakePCTexture(8, 4, stripes, true);
        }
        // Keep the stripe period and phase continuous with the box's BG3.
        constexpr float stripeHeight = 4.0f * 448 / 161;
        FastBlitBattleQuad(stripeTexture, 0, 0, 960, 544, 0, 1,
            48 - 520 / stripeHeight, 48 + 24 / stripeHeight, false);
    }

    if (!isSub || compare || dial) {
        const int x = isSub ? (compare ? VITANUM_PC_COMPARE_X : VITANUM_PC_DIAL_X) : 0;
        const int y = (compare || isSub) ? (compare ? VITANUM_PC_COMPARE_Y : VITANUM_PC_DIAL_Y) : 0;
        const int w = compare ? VITANUM_PC_COMPARE_W : VITANUM_PC_DIAL_W;
        const int h = compare ? VITANUM_PC_COMPARE_H : VITANUM_PC_DIAL_H;
        for (int priority = 3; priority >= 0; --priority) {
            for (int bg = 3; bg >= 0; --bg) {
                const bool is3D = bg == 0 && bg0Is3D;
                if (bgPrio[bg] != priority || (!bgPlotted[bg] && !is3D))
                    continue;
                const GLuint texture = is3D ? g3RenderTextureId : s_bgTextureId[bg];
                if (!isSub && !compare && bg == 1)
                    // Main BG1 is the native dialogue and popup canvas.
                    BlitPCRegion(texture, topHalf, 0, 0, 256, 192, 34, 24, 784, 496);
                else if (!isSub && !compare)
                    BlitPCBoxLayer(texture, topHalf, bg);
                else
                    BlitPCRegion(texture, topHalf, 0, 0, 256, 192, x, y, w, h);
            }
            if (!(oamDrawnMask & (1u << priority)))
                continue;
            const GLuint texture = s_objTextureId[priority];
            if (!isSub && !compare) {
                if (wideOverlay && priority == 0)
                    BlitPCRegion(texture, topHalf, 0, 0, 256, 192, 34, 24, 784, 496);
                else
                    BlitPCBoxLayer(texture, topHalf, -1);
            } else if (isSub && priority == cornerPriority) {
                // The left and right bottom corners are presented separately.
                const int splitY = 135 * h / 192;
                const int splitBottom = 184 * h / 192;
                const int splitX = 49 * w / 256;
                BlitPCRegion(texture, topHalf, 0, 0, 256, 135, x, y, w, splitY);
                BlitPCRegion(texture, topHalf, 49, 135, 158, 49,
                    x + splitX, y + splitY, w - 2 * splitX, splitBottom - splitY);
                BlitPCRegion(texture, topHalf, 0, 184, 256, 8,
                    x, y + splitBottom, w, h - splitBottom);
            } else {
                BlitPCRegion(texture, topHalf, 0, 0, 256, 192, x, y, w, h);
            }
        }
    }

    if (!isSub)
        return;

    const float top = topHalf ? 1.0f : 0.5f;
    if (oamDrawnMask & (1u << cornerPriority)) {
        const GLuint texture = s_objTextureId[cornerPriority];
        FastBlitBattleQuad(texture, VITANUM_PC_BUTTON_X, 544 - VITANUM_PC_BUTTON_H,
            VITANUM_PC_BUTTON_W, VITANUM_PC_BUTTON_H, 49 / 256.0f, 0,
            top - 135 / 384.0f, top - 184 / 384.0f, true);
        BlitPCRegion(texture, topHalf, 207, 135, 49, 49, VITANUM_PC_BUTTON_X,
            VITANUM_PC_LOWER_Y, VITANUM_PC_BUTTON_W, VITANUM_PC_BUTTON_H);
    }

    static GLuint labelTexture;
    if (!labelTexture)
        labelTexture = MakePCTexture(64, 64, Vitanum_PCLabelPixels(), false);
    for (int button = 0; button < 2; ++button) {
        const int label = (compare ? 2 : 0) + button;
        const int y = (button ? VITANUM_PC_LOWER_Y : VITANUM_PC_UPPER_Y) + VITANUM_PC_BUTTON_H;
        FastBlitBattleQuad(labelTexture, VITANUM_PC_BUTTON_X,
            544 - y - VITANUM_PC_BUTTON_LABEL_H, VITANUM_PC_BUTTON_W,
            VITANUM_PC_BUTTON_LABEL_H, 0, 1, label / 4.0f, (label + 1) / 4.0f, true);
    }

    DrawNativeMenuFade();
}
