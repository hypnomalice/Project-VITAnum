static float TrainerCaseEase(float position)
{
    position = std::clamp(position, 0.0f, 1.0f);
    return position * position * (3.0f - 2.0f*position);
}

static float TrainerCaseSlide()
{
    const float elapsed = (SDL_GetTicks() - sTrainerCaseChanged) / 200.0f;
    const float eased = TrainerCaseEase(elapsed);
    return sTrainerCaseOpen ? eased : 1.0f - eased;
}

static float RecordersCaseSlide()
{
    const float elapsed = (SDL_GetTicks() - sRecordersCaseChanged) / 200.0f;
    const float eased = TrainerCaseEase(elapsed);
    return Vitanum_RecordersListOpen() ? eased : 1.0f - eased;
}

static void DrawTrainerCard(GLuint card)
{
    const auto &center = VITANUM_CENTER_VIEW;
    // Repeat only case plastic. Keep the inner card and all of its text and affine flip at the original scale.
    ScratchBlit(card, {9, 184, 1, 8}, {0, 520, 960, 22});
    ScratchBlit(card, {5, 7, 1, 177}, {0, 22, 140, 498});
    ScratchBlit(card, {250, 7, 1, 177}, {820, 22, 140, 498});
    ScratchBlit(card, {7, 0, 242, 192}, {140, center.y, 680, center.height});
    ScratchBlit(card, {9, 0, 1, 7}, {0, 2, 960, 20});
    ScratchBlit(card, {0, 0, 7, 192}, {0, center.y, 20, center.height});
    ScratchBlit(card, {249, 0, 7, 192}, {940, center.y, 20, center.height});
}

static void PresentTrainerCase()
{
    const float slide = TrainerCaseSlide();
    const float recSlide = Vitanum_CustomEnc_HasRecordersListActive() ? RecordersCaseSlide() : 0.0f;
    EnsureWideMenuTargets();
    sWideMenuSlot = (sWideMenuSlot + 1) % 3;
    // The original overlay swaps Main to the touch screen. The card lives on Sub.
    sWideMenuRaster = 1;
    DrawEngine(TRUE);
    if (slide > 0.0f) {
        sWideMenuRaster = 0;
        DrawEngine(FALSE);
    }
    sWideMenuRaster = -1;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    DrawTrainerCard(sWideMenuTextures[1][sWideMenuSlot]);

    const auto *art = Vitanum_TrainerCaseTextures();
    static GLuint tray, closedLid, openLid, latch;
    static GLuint recTray, recClosedLid, recOpenLid, recBtn;
    static unsigned recArtUploadedRev = 0;
    if (!latch) {
        tray = MakePCTexture(VITANUM_CASE_DS_W, VITANUM_CASE_DS_H, art->tray, false);
        closedLid = MakePCTexture(VITANUM_CASE_DS_W, VITANUM_CASE_DS_H, art->closedLid, false);
        openLid = MakePCTexture(VITANUM_CASE_DS_W, VITANUM_CASE_LID_H, art->openLid, false);
        latch = MakePCTexture(VITANUM_CASE_BUTTON_W, VITANUM_CASE_BUTTON_H, art->button, false);
        recClosedLid = MakePCTexture(VITANUM_CASE_DS_W, VITANUM_CASE_DS_H, art->recClosedLid, false);
        recBtn = MakePCTexture(VITANUM_CASE_BUTTON_W, VITANUM_CASE_BUTTON_H, art->recordersButton, false);
    }
    const int caseW = VITANUM_CASE_DS_W * VITANUM_CASE_SCALE;
    const int caseH = VITANUM_CASE_DS_H * VITANUM_CASE_SCALE;
    if (slide > 0.0f) {
        DrawNativeScreenTint(0.0f, slide * 0.21f);
        const int y = VITANUM_CASE_Y + int((1.0f-slide)*(544-VITANUM_CASE_Y+12));
        const int lidH = int(VITANUM_CASE_LID_H*VITANUM_CASE_SCALE * TrainerCaseEase((slide-0.26f)/0.74f));
        if (lidH > 0) {
            FastBlitBattleQuad(openLid, VITANUM_CASE_X, 544-y-4, caseW, lidH, 0, 1, 0, 1, true);
        }
        FastBlitBattleQuad(tray, VITANUM_CASE_X, 544-y-caseH, caseW, caseH, 0, 1, 0, 1, true);
        ScratchBlit(sWideMenuTextures[0][sWideMenuSlot], {0, 16, 256, 136},
            {VITANUM_CASE_X, y+32, caseW, 272}, true);
        const int coverH = int(caseH * (1.0f - TrainerCaseEase(slide/0.67f)));
        if (coverH > 0) {
            FastBlitBattleQuad(closedLid, VITANUM_CASE_X, 544-y-coverH, caseW, coverH, 0, 1, 0, 1, true);
        }
    }
    if (recSlide > 0.0f) {
        const unsigned rev = Vitanum_RefreshRecordersCaseArt();
        if (!recTray) {
            recTray = MakePCTexture(VITANUM_CASE_DS_W, VITANUM_CASE_DS_H, art->recTray, false);
            recOpenLid = MakePCTexture(VITANUM_CASE_DS_W, VITANUM_CASE_LID_H, art->recOpenLid, false);
            recArtUploadedRev = rev;
        } else if (rev != recArtUploadedRev) {
            glBindTexture(GL_TEXTURE_2D, recTray);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, VITANUM_CASE_DS_W, VITANUM_CASE_DS_H,
                GL_RGBA, GL_UNSIGNED_BYTE, art->recTray);
            glBindTexture(GL_TEXTURE_2D, recOpenLid);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, VITANUM_CASE_DS_W, VITANUM_CASE_LID_H,
                GL_RGBA, GL_UNSIGNED_BYTE, art->recOpenLid);
            recArtUploadedRev = rev;
        }
        DrawNativeScreenTint(0.0f, recSlide * 0.24f);
        const int rx = (960 - caseW) / 2;
        const int ry = VITANUM_CASE_Y + int((1.0f - recSlide) * (544 - VITANUM_CASE_Y + 12));
        const int lidH = int(VITANUM_CASE_LID_H * VITANUM_CASE_SCALE * TrainerCaseEase((recSlide - 0.26f) / 0.74f));
        if (lidH > 0) {
            FastBlitBattleQuad(recOpenLid, rx, 544 - ry - 4, caseW, lidH, 0, 1, 0, 1, true);
        }
        FastBlitBattleQuad(recTray, rx, 544 - ry - caseH, caseW, caseH, 0, 1, 0, 1, true);
        const int coverH = int(caseH * (1.0f - TrainerCaseEase(recSlide / 0.67f)));
        if (coverH > 0) {
            FastBlitBattleQuad(recClosedLid, rx, 544 - ry - coverH, caseW, coverH, 0, 1, 0, 1, true);
        }
    }
    const int latchHeight = VITANUM_CASE_BUTTON_H*VITANUM_CASE_SCALE;
    const int push = SDL_GetTicks()-sTrainerCaseChanged < 60u ? 2 : 0;
    FastBlitBattleQuad(latch, VITANUM_CASE_BUTTON_X, 544-VITANUM_CASE_BUTTON_Y-latchHeight-push,
        VITANUM_CASE_BUTTON_W*VITANUM_CASE_SCALE, latchHeight, 0, 1, 0, 1, true);
    if (Vitanum_CustomEnc_HasRecordersListActive()) {
        const int recPush = SDL_GetTicks() - sRecordersCaseChanged < 60u ? 2 : 0;
        FastBlitBattleQuad(recBtn, VITANUM_RECORDERS_BUTTON_X, 544 - VITANUM_RECORDERS_BUTTON_Y - latchHeight - recPush,
            VITANUM_CASE_BUTTON_W * VITANUM_CASE_SCALE, latchHeight, 0, 1, 0, 1, true);
    }
    DrawNativeMenuFade();
    sFast3DHandled = true;
}
