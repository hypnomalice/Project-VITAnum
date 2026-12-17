static void DrawActingControls(GLuint menu, int mode, bool subTop)
{
    // Tile the live sub-engine BG2 pattern beneath the cards in a single draw.
    constexpr int footerHeight = 170, tileHeight = 32;
    const float top = subTop ? 1.0f : 0.5f;
    float fabric[((footerHeight + tileHeight - 1) / tileHeight) * 2 * 30];
    size_t offset = 0;
    for (int y = 0; y < footerHeight; y += tileHeight) {
        const int bottom = std::min(y + tileHeight, footerHeight);
        const float topY = 1.0f - 2.0f * y / footerHeight;
        const float bottomY = 1.0f - 2.0f * bottom / footerHeight;
        const float v = top - (bottom - y) / 768.0f;
        for (int x = -1; x < 1; ++x) {
            const float left = float(x), right = float(x + 1), u = 240.0f / 256.0f;
            const float quad[] = {left,bottomY,0,0,v, left,topY,0,0,top, right,bottomY,0,u,v,
                right,bottomY,0,u,v, left,topY,0,0,top, right,topY,0,u,top};
            std::copy_n(quad, 30, fabric + offset);
            offset += 30;
        }
    }
    FastBlitTexturedTriangles(s_bgTextureId[2], 0, 0, 960, footerHeight, fabric, offset / 5, false);

    const auto *controls = mode == VITANUM_ACTING_MOVES ? VITANUM_ACTING_MOVE_CARDS : VITANUM_ACTING_JUDGE_CARDS;
    for (int i = 0; i < VITANUM_ACTING_CONTROL_COUNT; ++i) {
        const auto &src = controls[i].art;
        const auto &dest = controls[i].screen;
        if (mode == VITANUM_ACTING_JUDGES && i == 3) {
            // Shorten the original Exit bar around the label. Keep its cursor corners and font legible.
            ScratchBlit(menu, {0, src.y, 100, src.h}, {dest.x, dest.y, 49, dest.h});
            ScratchBlit(menu, {156, src.y, 100, src.h}, {dest.x + 173, dest.y, 49, dest.h});
            ScratchBlit(menu, {96, src.y, 64, src.h}, {dest.x + 47, dest.y, 128, dest.h});
        } else {
            ScratchBlit(menu, {src.x, src.y, src.w, src.h}, {dest.x, dest.y, dest.w, dest.h});
        }
    }
}

extern "C" int G2SIM_RenderActingWings(u32 *out);

static GLuint CaptureActingWings()
{
    constexpr int width = 96, height = 192;
    static u32 pixels[width * height];
    static GLuint textures[3];
    if (!G2SIM_RenderActingWings(pixels)) return 0;
    GLuint &texture = textures[sWideMenuSlot];
    if (!texture) texture = MakePCTexture(width, height, nullptr, false);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    return texture;
}

static void DrawActingWings(GLuint wings, bool mainTop, int height)
{
    if (wings) {
        FastBlitBattleQuad(wings, 0, 544-height, 132, height, 0.0f, 0.5f, 0.25f, 1.0f, false);
        FastBlitBattleQuad(wings, 828, 544-height, 132, height, 0.5f, 1.0f, 0.25f, 1.0f, false);
    } else {
        BlitPCRegion(s_bgTextureId[3], mainTop, 48, 0, -48, 144, 0, 0, 132, height);
        BlitPCRegion(s_bgTextureId[3], mainTop, 256, 0, -48, 144, 828, 0, 132, height);
    }
}

static void PresentActing()
{
    const int mode = Vitanum_ActingMenu();
    const bool choosing = mode == VITANUM_ACTING_MOVES || mode == VITANUM_ACTING_JUDGES;
    const bool roster = sActingRoster.load();
    const int height = choosing ? 374 : 432;
    const bool mainTop = (s_reg_GX_POWCNT & 0x8000u) != 0;

    EnsureWideMenuTargets();
    sWideMenuSlot = (sWideMenuSlot + 1) % 3;
    sWideMenuRaster = 0;
    DrawEngine(FALSE);
    sWideMenuRaster = -1;

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    const GLuint stage = sWideMenuTextures[0][sWideMenuSlot];
    const GLuint wings = roster ? 0 : CaptureActingWings();
    if (roster) {
        // BG3 contains the audience and the stage beneath the roster. Extend it in the wings.
        BlitPCRegion(s_bgTextureId[3], mainTop, 48, 0, -48, 144, 0, 0, 132, height);
        BlitPCRegion(s_bgTextureId[3], mainTop, 0, 0, 80, 144, 130, 0, 221, height);
        BlitPCRegion(s_bgTextureId[3], mainTop, 256, 0, -48, 144, 828, 0, 132, height);
        ScratchBlit(stage, {80, 0, 176, 144}, {349, 0, 481, height});
        ScratchBlit(stage, {0, 0, 80, 192}, {0, 0, 178, height});
    } else {
        DrawActingWings(wings, mainTop, height);
        ScratchBlit(stage, {0, 0, 256, 144}, {130, 0, 700, height});
    }

    if (choosing) {
        ScratchBlit(stage, {80, 144, 176, 48}, {258, 260, 444, 112});
        glUseProgram(g2shaderProgramID);
        sWideMenuRaster = 1;
        DrawEngine(TRUE);
        sWideMenuRaster = -1;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        DrawActingControls(sWideMenuTextures[1][sWideMenuSlot], mode, !mainTop);
    } else if (roster) {
        // Sample the floor layer before compositing Pokémon or particles into it.
        BlitPCRegion(s_bgTextureId[3], mainTop, 96, 143, 1, 1, 0, height, 960, 544-height);
        ScratchBlit(stage, {80, 144, 176, 48}, {258, 432, 444, 112});
    } else {
        if (wings) {
            FastBlitBattleQuad(wings, 0, 0, 114, 544-height, 0.0f, 0.4375f, 0.0f, 0.25f, false);
            FastBlitBattleQuad(wings, 846, 0, 114, 544-height, 0.5625f, 1.0f, 0.0f, 0.25f, false);
        } else {
            BlitPCRegion(s_bgTextureId[3], mainTop, 42, 144, -42, 48, 0, height, 114, 544-height);
            BlitPCRegion(s_bgTextureId[3], mainTop, 256, 144, -42, 48, 846, height, 114, 544-height);
        }
        ScratchBlit(stage, {0, 144, 256, 48}, {112, height, 736, 544-height});
    }

    DrawNativeMenuFade();
    sFast3DHandled = true;
}
