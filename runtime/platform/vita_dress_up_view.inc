extern "C" const uint32_t *Vitanum_DressCountPixels(unsigned used, unsigned total);

static void DrawDressWindow(GLuint source, VitanumViewport to, int sourceY, int sourceH, int textWidth, int fillColumn = -1)
{
    constexpr int cap = 22;
    const int scale = 2;
    const int textDisplayWidth = std::min(textWidth * scale, to.width - cap * scale - 4);
    const int start = to.x + textDisplayWidth;
    const int end = to.x + to.width - cap * scale;
    ScratchBlit(source, {fillColumn >= 0 ? fillColumn : textWidth, sourceY, 1, sourceH},
        {start - 2, to.y, end - start + 4, to.height});
    ScratchBlit(source, {0, sourceY, textWidth, sourceH},
        {to.x, to.y, textDisplayWidth, to.height});
    ScratchBlit(source, {256 - cap, sourceY, cap, sourceH},
        {end, to.y, cap * scale, to.height});
}

static void DrawDressTimer(GLuint source)
{
    // Sample the native timer, with its animated digits inside the heart's original silhouette.
    static const auto mesh = [] {
        constexpr std::array<VitanumTouchPoint, 28> outline = {{
            {83,60},{88,49},{95,42},{104,37},{113,37},{119,40},{123,36},
            {129,35},{133,38},{138,35},{144,36},{149,40},{155,38},{163,42},
            {170,50},{173,58},{174,69},{171,78},{165,86},{156,94},{146,99},
            {139,95},{133,94},{122,94},{114,99},{105,96},{97,90},{86,76}
        }};
        std::array<float, 400 * 6 * 5> vertices{};
        unsigned count = 0;
        auto vertex = [&](float x, float y) {
            const float displayX = 413 + (x - 82) * (134.0f / 93);
            const float displayY = 3 + (y - 33) * (92.0f / 68);
            for (const float value : {displayX / 480 - 1, 1 - displayY / 272, 0.0f,
                    x / 256, 1 - y / 192})
                vertices[count++] = value;
        };
        for (int row = 35; row < 99; ++row) {
            std::array<float, outline.size()> crossings{};
            unsigned n = 0;
            const float y = row + 0.5f;
            for (unsigned i = 0; i < outline.size(); ++i) {
                const auto a = outline[i], b = outline[(i + 1) % outline.size()];
                if ((a.y <= y && y < b.y) || (b.y <= y && y < a.y))
                    crossings[n++] = a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y);
            }
            std::sort(crossings.begin(), crossings.begin() + n);
            for (unsigned i = 0; i + 1 < n; i += 2) {
                const float a = crossings[i], b = crossings[i + 1];
                vertex(a,row); vertex(a,row+1); vertex(b,row);
                vertex(b,row); vertex(a,row+1); vertex(b,row+1);
            }
        }
        return std::make_pair(vertices, count / 5);
    }();
    FastBlitTexturedTriangles(source, 0, 0, 960, 544, mesh.first.data(), mesh.second, false);
}

static void DrawDressCounter(GLuint title, bool spritesOnTop, unsigned used, unsigned total)
{
    DrawDressWindow(title, {558, 16, 365, 64}, 145, 46, 13, 210);
    // The top screen's native OBJ contains the animated filled and empty slot sprites.
    const int perRow = std::min(total, 10u);
    const int rows = total > 10 ? 2 : 1;
    if (perRow) {
        for (int p = 3; p >= 0; --p) {
            if (!(sDressTopObjects & (1u << p))) continue;
            BlitPCRegion(s_objTextureId[p], spritesOnTop, 28, 100, perRow * 18 + 7, 20 + 18 * (rows - 1),
                578, rows == 1 ? 36 : 24, perRow * 19 + 7, rows == 1 ? 24 : 47);
        }
    }

    static GLuint digits;
    static unsigned previous = ~0u;
    const unsigned packed = used | (total << 5);
    if (!digits) {
        digits = MakePCTexture(64, 16, Vitanum_DressCountPixels(used, total), false);
        previous = packed;
    } else if (packed != previous) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, digits);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 64, 16, GL_RGBA, GL_UNSIGNED_BYTE,
            Vitanum_DressCountPixels(used, total));
        previous = packed;
    }
    FastBlitBattleQuad(digits, 782, 544 - 34 - 28, 119, 28, 0, 1, 0, 1, true);
}

static void DrawDressWorkspace(GLuint touch)
{
    // One continuous gameplay viewport keeps the original software sprites and stylus in sync.
    ScratchBlit(touch, {126, 0, 1, 144}, {0, 0, 960, 458});
    ScratchBlit(touch, {1, 145, 1, 47}, {0, 458, 960, 86});
    ScratchBlit(touch, {0, 0, 256, 144}, VITANUM_DRESS_WORKSPACE);

    // Reuse their 2D edge strips to extend both frames into the widescreen margins.
    ScratchBlit(touch, {10, 14, 1, 130}, {76, 120, 82, 338});
    ScratchBlit(touch, {5, 14, 5, 130}, {63, 120, 13, 338});
    ScratchBlit(touch, {245, 14, 1, 130}, {801, 120, 63, 338});
    ScratchBlit(touch, {246, 14, 5, 130}, {864, 120, 14, 338});

    for (const auto &region : VITANUM_DRESS_BUTTONS)
        ScratchBlit(touch, region.ds, region.vita);
}

static void PresentDressScreen(unsigned state)
{
    const unsigned mode = state & 7u;
    const bool mainTop = (s_reg_GX_POWCNT & 0x8000u) != 0;
    const bool hasWorkspace = mode == VITANUM_DRESS_STUDIO || mode == VITANUM_DRESS_CONTEST;
    sWideMenuSlot = (sWideMenuSlot + 1) % 3;
    if (hasWorkspace || mode == VITANUM_DRESS_PREVIEW) {
        sWideMenuRaster = mainTop;
        DrawEngine(mainTop);
    }
    if (mode != VITANUM_DRESS_PREVIEW) {
        sDressTopObjects = 0;
        sWideMenuRaster = !mainTop;
        DrawEngine(!mainTop);
    }
    sWideMenuRaster = -1;

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    const GLuint top = sWideMenuTextures[!mainTop][sWideMenuSlot];
    const GLuint touch = sWideMenuTextures[mainTop][sWideMenuSlot];
    if (hasWorkspace) {
        DrawDressWorkspace(touch);
        if (mode == VITANUM_DRESS_CONTEST) {
            DrawDressWindow(top, {36, 16, 369, 64}, 0, 31, 170);
            DrawDressTimer(top);
            DrawDressWindow(top, {223, 473, 236, 56}, 143, 48, 90);
        } else {
            DrawDressWindow(top, {36, 16, 369, 64}, 143, 48, 154);
        }
        DrawDressCounter(top, true, (state >> 3) & 31u, (state >> 8) & 31u);
    } else {
        const GLuint visible = mode == VITANUM_DRESS_PREVIEW ? touch : top;
        if (mode == VITANUM_DRESS_PREVIEW) {
            ScratchBlit(visible, {1, 0, 1, 192}, {0, 0, 960, 544});
        } else {
            /* Visual Contest stage: sample clean mid-height stage pink (dsX=2, dsY=64..128)
             * so top/bottom theme banners never smear horizontally into the wings. */
            ScratchBlit(visible, {2, 64, 1, 64}, {0, 0, 960, 544});
        }
        ScratchBlit(visible, {0, 0, 256, 192}, VITANUM_CENTER_VIEW);
    }
    DrawNativeMenuFade();
    sFast3DHandled = true;
}
