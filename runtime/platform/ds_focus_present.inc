static void PresentFocusedApplication(int mode)
{
    const bool detail = sFocusDetail.load() && Vitanum_FocusHasDetail(mode);
    const bool mainOnTop = (s_reg_GX_POWCNT & 0x8000u) != 0;
    const bool sub = Vitanum_FocusUsesSub(mode, detail, mainOnTop);
    const VitanumFocusRegion *regions;
    const unsigned count = detail ? 0 : Vitanum_FocusRegions(mode, &regions);
    EnsureWideMenuTargets();
    sWideMenuSlot = (sWideMenuSlot + 1) % 3;
    sFocusRaster = true;
    sWideMenuRaster = sub;
    DrawEngine(sub);
    if (count) {
        sWideMenuRaster = !sub;
        DrawEngine(!sub);
    }
    sWideMenuRaster = -1;
    sFocusRaster = false;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    const GLuint canvas = sWideMenuTextures[sub][sWideMenuSlot];
    const auto &view = VITANUM_CENTER_VIEW;
    glViewport(0, 0, 960, 544);
    if (mode == VITANUM_FOCUS_MAIL) {
        /* Warm Platinum slate-indigo stationery mat (modulated by screen fade)
         * instead of harsh black 4:3 pillarboxes around the mail card. */
        float r = 0x24 / 255.0f, g = 0x2B / 255.0f, b = 0x3E / 255.0f;
        const unsigned master = sub ? s_reg_GXS_DB_MASTER_BRIGHT : s_reg_GX_MASTER_BRIGHT;
        unsigned mbMode = (master >> 14) & 3u, mbAmt = master & 31u;
        if (!mbMode || !mbAmt) {
            const unsigned bld = sub ? s_reg_G2S_DB_BLDCNT : s_reg_G2_BLDCNT;
            const unsigned eff = (bld >> 6) & 3u;
            if ((bld & 63u) && (eff == 2u || eff == 3u)) {
                mbMode = (eff == 2u) ? 1u : 2u;
                mbAmt = (sub ? s_reg_G2S_DB_BLDY : s_reg_G2_BLDY) & 31u;
            }
        }
        const float mbFac = (float)std::min(mbAmt, 16u) / 16.0f;
        if (mbMode == 1u) { r += (1.0f - r) * mbFac; g += (1.0f - g) * mbFac; b += (1.0f - b) * mbFac; }
        else if (mbMode == 2u) { r *= (1.0f - mbFac); g *= (1.0f - mbFac); b *= (1.0f - mbFac); }
        glClearColor(r, g, b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    } else {
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
    }

    const int rightX = view.x + view.width;
    const int rightW = 960 - rightX;
    if (mode == VITANUM_FOCUS_HALL) {
        /* Battle Hall: fill margins with clean unobstructed top-left steel-blue
         * backdrop (1.5, 1.5) and clean bottom dark border (y=184..191) so the
         * orange GRASS cursor and right card shadows NEVER smear into margins. */
        const int barH = (view.height * 8 + 96) / 192;
        FastBlitBattleQuad(canvas, 0, view.y + barH, view.x, view.height - barH,
            1.5f / 256.0f, 1.5f / 256.0f, 190.5f / 192.0f, 190.5f / 192.0f, false);
        FastBlitBattleQuad(canvas, rightX, view.y + barH, rightW, view.height - barH,
            1.5f / 256.0f, 1.5f / 256.0f, 190.5f / 192.0f, 190.5f / 192.0f, false);
        FastBlitBattleQuad(canvas, 0, view.y, view.x, barH,
            1.5f / 256.0f, 1.5f / 256.0f, 0.0f, 8.0f / 192.0f, false);
        FastBlitBattleQuad(canvas, rightX, view.y, rightW, barH,
            1.5f / 256.0f, 1.5f / 256.0f, 0.0f, 8.0f / 192.0f, false);
    } else if (mode == VITANUM_FOCUS_CHAT) {
        /* Easy Chat: fill both margins with Easy Chat's clean cream backdrop
         * sampled above the top banner (128.5, 1.5) so GROUP/ABC mode buttons
         * sit cleanly with zero smeared category text or pink box behind them. */
        FastBlitBattleQuad(canvas, 0, view.y, view.x, view.height,
            128.5f / 256.0f, 128.5f / 256.0f, 190.5f / 192.0f, 190.5f / 192.0f, false);
        FastBlitBattleQuad(canvas, rightX, view.y, rightW, view.height,
            128.5f / 256.0f, 128.5f / 256.0f, 190.5f / 192.0f, 190.5f / 192.0f, false);
    } else if (mode == VITANUM_FOCUS_GEONET && !detail) {
        /* Geonet: tile the real 16-DS-px (= exact 45 Vita px) green square grid
         * seamlessly across both margins in exact phase with VITANUM_CENTER_VIEW. */
        const float cellU = 16.0f / 256.0f;
        FastBlitBattleQuad(canvas, 0, view.y, 30, view.height, cellU / 3.0f, cellU, 0.0f, 1.0f, false);
        FastBlitBattleQuad(canvas, 30, view.y, 45, view.height, 0.0f, cellU, 0.0f, 1.0f, false);
        FastBlitBattleQuad(canvas, 75, view.y, 45, view.height, 0.0f, cellU, 0.0f, 1.0f, false);
        FastBlitBattleQuad(canvas, 840, view.y, 45, view.height, 0.0f, cellU, 0.0f, 1.0f, false);
        FastBlitBattleQuad(canvas, 885, view.y, 45, view.height, 0.0f, cellU, 0.0f, 1.0f, false);
        FastBlitBattleQuad(canvas, 930, view.y, 30, view.height, 0.0f, cellU * (2.0f / 3.0f), 0.0f, 1.0f, false);
    } else if (mode == VITANUM_FOCUS_FACTORY) {
        /* Battle Factory (Rentals & Swaps): mirror the clean left sky/conveyor/floor
         * column on both sides so right-edge light-rays and CANCEL/YES-NO popups
         * never smear across the right margin. */
        FastBlitBattleQuad(canvas, 0, view.y, view.x, view.height, 0.5f / 256.0f, 0.5f / 256.0f, 0, 1, false);
        FastBlitBattleQuad(canvas, rightX, view.y, rightW, view.height, 0.5f / 256.0f, 0.5f / 256.0f, 0, 1, false);
    } else if (mode == VITANUM_FOCUS_ROWAN) {
        /* Rowan Intro Yes/No prompt: match full-height 960x544 widescreen framing
         * with zero top/bottom hairline jump when Yes/No buttons appear/disappear. */
        FastBlitBattleQuad(canvas, 0, 0, 120, 544, 0.5f / 256.0f, 0.5f / 256.0f, 0, 1, false);
        FastBlitBattleQuad(canvas, 840, 0, 120, 544, 255.5f / 256.0f, 255.5f / 256.0f, 0, 1, false);
        ScratchBlit(canvas, {0, 0, 256, 192}, {117, 0, 726, 544});
    } else if (mode != VITANUM_FOCUS_MAIL) {
        FastBlitBattleQuad(canvas, 0, view.y, view.x, view.height, 0.5f/256, 0.5f/256, 0, 1, false);
        const float rightEdge = mode == VITANUM_FOCUS_SIGNATURE ? 0.5f/256 : 255.5f/256;
        FastBlitBattleQuad(canvas, rightX, view.y, rightW, view.height,
            rightEdge, rightEdge, 0, 1, false);
    }
    if (mode != VITANUM_FOCUS_ROWAN) {
        ScratchBlit(canvas, {0, 0, 256, 192}, view);
    }

    const GLuint controls = sWideMenuTextures[!sub][sWideMenuSlot];
    for (unsigned i = 0; i < count; ++i) {
        const auto &source = regions[i].original;
        const auto &target = regions[i].vita;
        // Chat's mode tabs are BG tiles. Its page arrows are separately animated sprites.
        if (mode == VITANUM_FOCUS_CHAT && i >= 2) {
            if (sFocusChatArrows)
                BlitPCRegion(s_objTextureId[0], !mainOnTop, source.x, source.y, source.width, source.height,
                    target.x, target.y, target.width, target.height);
        } else {
            ScratchBlit(controls, source, target);
        }
    }

    if (Vitanum_FocusHasDetail(mode) || mode == VITANUM_FOCUS_BLOW_TRAP) {
        const int labelMode = mode == VITANUM_FOCUS_BLOW_TRAP ? 2 : detail ? 1 : 0;
        static GLuint labels[3];
        if (!labels[labelMode]) {
            labels[labelMode] = MakePCTexture(VITANUM_FOCUS_LABEL_W, VITANUM_FOCUS_LABEL_H,
                Vitanum_FocusLabelPixels(labelMode), false);
        }
        FastBlitBattleQuad(labels[labelMode], 840, 16, 112, 58, 0, 1, 0, 1, true);
    }
    sFast3DHandled = true;
}
