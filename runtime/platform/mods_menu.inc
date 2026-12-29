/* Native Pokémon Platinum-styled Main Menu "MODS" manager screen.
 * Included by first_run.c so it shares the exact CONFIG_GRA layout, fonts,
 * window frames, and audio cues as VITAnum Options. */

#include "vitanum_mod_loader.h"

#define MODS_PER_PAGE 5

typedef struct ModsMenu {
    BgConfig *bg;
    void *nscrBuffer;
    NNSG2dScreenData *tilemapData;
    Window winTitle;
    Window winEntries;
    Window winDesc;
    int modCount;
    int page;
    int pageCount;
    int cursor;
    int previousScreen;
    BOOL saveError;
    BOOL rescannedMsg;
    BOOL dirty;
} ModsMenu;

static const ApplicationManagerTemplate sModsMenuTemplate;

const ApplicationManagerTemplate *Vitanum_ModsMenuTemplate(void)
{
    return &sModsMenuTemplate;
}

static int ModsMenu_PageItemCount(const ModsMenu *menu)
{
    if (menu->modCount <= 0) return 0;
    int start = menu->page * MODS_PER_PAGE;
    int rem = menu->modCount - start;
    if (rem <= 0) return 0;
    return rem > MODS_PER_PAGE ? MODS_PER_PAGE : rem;
}

static int ModsMenu_RowYForCursor(const ModsMenu *menu)
{
    if (menu->modCount <= 0) {
        /* Empty state: rows 0..2 are instructions, row 4 = RESCAN, row 5 = CONFIRM */
        return OPT_FIRST_ROW_Y + (menu->cursor == 0 ? 4 : 5) * OPT_ROW_HEIGHT;
    }
    return OPT_FIRST_ROW_Y + menu->cursor * OPT_ROW_HEIGHT;
}

static void ModsMenu_UpdateHighlightBar(ModsMenu *menu)
{
    Bg_ScheduleScroll(menu->bg, BG_LAYER_MAIN_0, BG_OFFSET_UPDATE_SET_Y,
        -ModsMenu_RowYForCursor(menu));
}

static void ModsMenu_DrawTitle(ModsMenu *menu)
{
    const TextColor titleCol = TEXT_COLOR(1, 2, 0);
    Window_FillTilemap(&menu->winTitle, PIXEL_FILL(0));

    char title[40];
    int active = 0;
    for (int i = 0; i < menu->modCount; ++i) {
        VitanumModInfo info;
        if (VitanumMod_GetModInfo(i, &info) && info.enabled) active++;
    }
    if (menu->modCount > 0) {
        snprintf(title, sizeof(title), "Mods (%d/%d ON)", active, menu->modCount);
    } else {
        snprintf(title, sizeof(title), "Mods");
    }
    PrintText(&menu->winTitle, FONT_SYSTEM, title, 2, 2, titleCol);

    char hint[32];
    if (menu->pageCount > 1) {
        snprintf(hint, sizeof(hint), "L/R: Page %d/%d", menu->page + 1, menu->pageCount);
    } else {
        snprintf(hint, sizeof(hint), "SELECT: Rescan");
    }
    String *hintStr = Mods_StringFromUtf8(hint, SETUP_HEAP);
    int hintW = Font_CalcStringWidth(FONT_SYSTEM, hintStr, 0);
    Text_AddPrinterWithParamsAndColor(&menu->winTitle, FONT_SYSTEM, hintStr,
        OPT_TITLE_WIDTH * 8 - hintW - 2, 2, TEXT_SPEED_NO_TRANSFER, titleCol, NULL);
    String_Free(hintStr);
    Window_CopyToVRAM(&menu->winTitle);
}

static void ModsMenu_FormatModSummary(const VitanumModInfo *info, char *out, size_t outSize)
{
    if (info->description[0]) {
        snprintf(out, outSize, "%.38s", info->description);
        return;
    }
    if (!info->enabled) {
        snprintf(out, outSize, "Disabled. Press A to enable.");
        return;
    }
    char parts[96];
    parts[0] = '\0';
    size_t pos = 0;
    if (info->npcCount > 0)
        pos += (size_t)snprintf(parts + pos, sizeof(parts) - pos, "%s%d NPC%s", pos ? ", " : "", info->npcCount, info->npcCount == 1 ? "" : "s");
    if (info->trainerCount > 0)
        pos += (size_t)snprintf(parts + pos, sizeof(parts) - pos, "%s%d Trainer%s", pos ? ", " : "", info->trainerCount, info->trainerCount == 1 ? "" : "s");
    if (info->wildCount > 0)
        pos += (size_t)snprintf(parts + pos, sizeof(parts) - pos, "%s%d Wild", pos ? ", " : "", info->wildCount);
    if (info->narcCount > 0)
        pos += (size_t)snprintf(parts + pos, sizeof(parts) - pos, "%s%d Asset%s", pos ? ", " : "", info->narcCount, info->narcCount == 1 ? "" : "s");
    if (info->bgmCount > 0)
        pos += (size_t)snprintf(parts + pos, sizeof(parts) - pos, "%s%d BGM", pos ? ", " : "", info->bgmCount);
    if (pos == 0) {
        snprintf(out, outSize, "Enabled. Ready to load in game.");
    } else {
        snprintf(out, outSize, "%.38s", parts);
    }
}

static void ModsMenu_DrawDescription(ModsMenu *menu)
{
    char line1[64];
    char line2[64];

    if (menu->saveError) {
        snprintf(line1, sizeof(line1), "Could not save mods_config.ini.");
        snprintf(line2, sizeof(line2), "Press A on CONFIRM to retry.");
    } else if (menu->rescannedMsg) {
        snprintf(line1, sizeof(line1), "Rescanned %s", VitanumMod_GetModsDirDisplay());
        snprintf(line2, sizeof(line2), "Found %d mod pack%s.", menu->modCount, menu->modCount == 1 ? "" : "s");
    } else if (menu->modCount <= 0) {
        if (menu->cursor == 0) {
            snprintf(line1, sizeof(line1), "Rescan the mods folder for");
            snprintf(line2, sizeof(line2), "newly added mod packs.");
        } else {
            snprintf(line1, sizeof(line1), "Return to the Main Menu");
            snprintf(line2, sizeof(line2), "with vanilla Platinum.");
        }
    } else {
        int pageItems = ModsMenu_PageItemCount(menu);
        if (menu->cursor < pageItems) {
            VitanumModInfo info;
            int idx = menu->page * MODS_PER_PAGE + menu->cursor;
            if (VitanumMod_GetModInfo(idx, &info)) {
                const char *ver = info.version[0] ? info.version : "1.0";
                if (info.author[0]) {
                    snprintf(line1, sizeof(line1), "v%.8s by %.24s", ver, info.author);
                } else {
                    snprintf(line1, sizeof(line1), "%.22s (v%.8s)", info.id, ver);
                }
                ModsMenu_FormatModSummary(&info, line2, sizeof(line2));
            } else {
                line1[0] = '\0';
                line2[0] = '\0';
            }
        } else {
            snprintf(line1, sizeof(line1), "Apply selected mods and return");
            snprintf(line2, sizeof(line2), "to the Main Menu.");
        }
    }

    Window_FillTilemap(&menu->winDesc, PIXEL_FILL(15));
    PrintText(&menu->winDesc, FONT_MESSAGE, line1, 4, 0, TEXT_COLOR(1, 2, 15));
    PrintText(&menu->winDesc, FONT_MESSAGE, line2, 4, 16, TEXT_COLOR(1, 2, 15));
    Window_ScheduleCopyToVRAM(&menu->winDesc);
}

static void ModsMenu_DrawRowChoice(ModsMenu *menu, int row)
{
    int pageItems = ModsMenu_PageItemCount(menu);
    if (row < 0 || row >= pageItems) return;
    VitanumModInfo info;
    if (!VitanumMod_GetModInfo(menu->page * MODS_PER_PAGE + row, &info)) return;

    const TextColor darkGray = TEXT_COLOR(1, 2, 15);
    const TextColor red = TEXT_COLOR(3, 4, 15);
    const int y = row * OPT_ROW_HEIGHT;
    const int choicesX = 160;
    const int choiceStep = 36;

    Window_FillRectWithColor(&menu->winEntries, PIXEL_FILL(15), choicesX - 4, y,
        OPT_ENTRIES_WIDTH * 8 - (choicesX - 4), OPT_ROW_HEIGHT);
    PrintText(&menu->winEntries, FONT_SYSTEM, "ON", choicesX, y, info.enabled ? red : darkGray);
    PrintText(&menu->winEntries, FONT_SYSTEM, "OFF", choicesX + choiceStep, y, info.enabled ? darkGray : red);
}

static void ModsMenu_DrawClippedLabel(Window *win, const char *text, int y, TextColor color)
{
    char buf[48];
    snprintf(buf, sizeof(buf), "%s", text ? text : "");
    const int maxW = 148;
    String *s = Mods_StringFromUtf8(buf, SETUP_HEAP);
    if (Font_CalcStringWidth(FONT_SYSTEM, s, 0) > maxW) {
        String_Free(s);
        size_t len = strlen(buf);
        while (len > 3) {
            len--;
            buf[len] = '\0';
            char ell[52];
            snprintf(ell, sizeof(ell), "%s...", buf);
            s = Mods_StringFromUtf8(ell, SETUP_HEAP);
            if (Font_CalcStringWidth(FONT_SYSTEM, s, 0) <= maxW) break;
            String_Free(s);
            s = NULL;
        }
        if (!s) s = Mods_StringFromUtf8(buf, SETUP_HEAP);
    }
    Text_AddPrinterWithParamsAndColor(win, FONT_SYSTEM, s, 4, y, TEXT_SPEED_NO_TRANSFER, color, NULL);
    String_Free(s);
}

static void ModsMenu_DrawAllEntries(ModsMenu *menu)
{
    const TextColor darkGray = TEXT_COLOR(1, 2, 15);
    Window_FillTilemap(&menu->winEntries, PIXEL_FILL(15));

    if (menu->modCount <= 0) {
        PrintText(&menu->winEntries, FONT_SYSTEM, "No mods found.", 4, 0 * OPT_ROW_HEIGHT, darkGray);
        PrintText(&menu->winEntries, FONT_SYSTEM, "Drop mod folders with mod.ini in:", 4, 1 * OPT_ROW_HEIGHT, darkGray);
        PrintText(&menu->winEntries, FONT_SYSTEM, VitanumMod_GetModsDirDisplay(), 4, 2 * OPT_ROW_HEIGHT, TEXT_COLOR(3, 4, 15));
        PrintText(&menu->winEntries, FONT_SYSTEM, "RESCAN", 4, 4 * OPT_ROW_HEIGHT, darkGray);
        PrintText(&menu->winEntries, FONT_SYSTEM, "CONFIRM", 4, 5 * OPT_ROW_HEIGHT, darkGray);
    } else {
        int pageItems = ModsMenu_PageItemCount(menu);
        for (int i = 0; i < pageItems; ++i) {
            VitanumModInfo info;
            if (VitanumMod_GetModInfo(menu->page * MODS_PER_PAGE + i, &info)) {
                ModsMenu_DrawClippedLabel(&menu->winEntries, info.name, i * OPT_ROW_HEIGHT, darkGray);
                ModsMenu_DrawRowChoice(menu, i);
            }
        }
        PrintText(&menu->winEntries, FONT_SYSTEM, "CONFIRM", 4, pageItems * OPT_ROW_HEIGHT, darkGray);
    }
    Window_CopyToVRAM(&menu->winEntries);
}

static void ModsMenu_RedrawPage(ModsMenu *menu)
{
    ModsMenu_DrawTitle(menu);
    ModsMenu_DrawAllEntries(menu);
    ModsMenu_UpdateHighlightBar(menu);
    ModsMenu_DrawDescription(menu);
}

static void ModsMenu_VBlank(void *data)
{
    ModsMenu *menu = data;
    Bg_RunScheduledUpdates(menu->bg);
}

static void ModsMenu_RefreshStateFromLoader(ModsMenu *menu)
{
    menu->modCount = VitanumMod_GetModCount();
    menu->pageCount = (menu->modCount > 0) ? ((menu->modCount + MODS_PER_PAGE - 1) / MODS_PER_PAGE) : 1;
    if (menu->page >= menu->pageCount) menu->page = 0;
    if (menu->modCount <= 0) {
        menu->cursor = 1; /* Default focus on CONFIRM when no mods installed */
    } else {
        int pageItems = ModsMenu_PageItemCount(menu);
        if (menu->cursor > pageItems) menu->cursor = 0;
    }
}

static BOOL ModsMenu_Init(ApplicationManager *app, int *state)
{
    Heap_Create(HEAP_ID_APPLICATION, SETUP_HEAP, 0x28000);
    ModsMenu *menu = ApplicationManager_NewData(app, sizeof(*menu), SETUP_HEAP);
    memset(menu, 0, sizeof(*menu));
    menu->previousScreen = gSystem.whichScreenIs3D;

    /* Rescan mods folder on entry so freshly added packs appear immediately. */
    VitanumMod_Reload();
    ModsMenu_RefreshStateFromLoader(menu);

    SetVBlankCallback(NULL, NULL);
    DisableHBlank();
    GXLayers_DisableEngineALayers();
    GXLayers_DisableEngineBLayers();
    GX_SetVisiblePlane(0);
    GXS_SetVisiblePlane(0);
    GX_SetVisibleWnd(GX_WNDMASK_NONE);
    GXS_SetVisibleWnd(GX_WNDMASK_NONE);
    G2_BlendNone();
    G2S_BlendNone();

    const GXBanks banks = {
        GX_VRAM_BG_128_A, GX_VRAM_BGEXTPLTT_NONE,
        GX_VRAM_SUB_BG_128_C, GX_VRAM_SUB_BGEXTPLTT_NONE,
        GX_VRAM_OBJ_NONE, GX_VRAM_OBJEXTPLTT_NONE,
        GX_VRAM_SUB_OBJ_NONE, GX_VRAM_SUB_OBJEXTPLTT_NONE,
        GX_VRAM_TEX_NONE, GX_VRAM_TEXPLTT_NONE,
    };
    GXLayers_SetBanks(&banks);

    const GraphicsModes modes = {GX_DISPMODE_GRAPHICS, GX_BGMODE_0, GX_BGMODE_0, GX_BG0_AS_2D};
    SetAllGraphicsModes(&modes);

    menu->bg = BgConfig_New(SETUP_HEAP);
    static const BgTemplate bgTemplates[4] = {
        {
            .bufferSize = 0x800, .screenSize = BG_SCREEN_SIZE_256x256,
            .colorMode = GX_BG_COLORMODE_16, .screenBase = GX_BG_SCRBASE_0xf800,
            .charBase = GX_BG_CHARBASE_0x00000, .bgExtPltt = GX_BG_EXTPLTT_01, .priority = 1,
        },
        {
            .bufferSize = 0x800, .screenSize = BG_SCREEN_SIZE_256x256,
            .colorMode = GX_BG_COLORMODE_16, .screenBase = GX_BG_SCRBASE_0xf000,
            .charBase = GX_BG_CHARBASE_0x00000, .bgExtPltt = GX_BG_EXTPLTT_01, .priority = 2,
        },
        {
            .bufferSize = 0x800, .screenSize = BG_SCREEN_SIZE_256x256,
            .colorMode = GX_BG_COLORMODE_16, .screenBase = GX_BG_SCRBASE_0xe800,
            .charBase = GX_BG_CHARBASE_0x00000, .bgExtPltt = GX_BG_EXTPLTT_01, .priority = 3,
        },
        {
            .bufferSize = 0x800, .screenSize = BG_SCREEN_SIZE_256x256,
            .colorMode = GX_BG_COLORMODE_16, .screenBase = GX_BG_SCRBASE_0xf800,
            .charBase = GX_BG_CHARBASE_0x00000, .bgExtPltt = GX_BG_EXTPLTT_01, .priority = 0,
        },
    };
    static const int sLayers[4] = {BG_LAYER_MAIN_0, BG_LAYER_MAIN_1, BG_LAYER_MAIN_2, BG_LAYER_SUB_0};
    for (int i = 0; i < 4; ++i) {
        Bg_InitFromTemplate(menu->bg, sLayers[i], &bgTemplates[i], BG_TYPE_STATIC);
        Bg_ClearTilemap(menu->bg, sLayers[i]);
    }
    Bg_ClearTilesRange(BG_LAYER_MAIN_0, 32, 0, SETUP_HEAP);
    Bg_ClearTilesRange(BG_LAYER_SUB_0, 32, 0, SETUP_HEAP);

    /* Load identical Platinum Options graphics (CONFIG_GRA). */
    NNSG2dCharacterData *charData;
    NNSG2dPaletteData *palData;
    NARC *narc = NARC_ctor(NARC_INDEX_GRAPHIC__CONFIG_GRA, SETUP_HEAP);
    u32 sz = NARC_GetMemberSize(narc, tiles_NCGR);
    void *buf = Heap_AllocAtEnd(SETUP_HEAP, sz);
    NARC_ReadWholeMember(narc, tiles_NCGR, buf);
    NNS_G2dGetUnpackedCharacterData(buf, &charData);
    Bg_LoadTiles(menu->bg, BG_LAYER_MAIN_0, charData->pRawData, charData->szByte, 0);
    Bg_LoadTiles(menu->bg, BG_LAYER_SUB_0, charData->pRawData, charData->szByte, 0);
    Heap_Free(buf);

    sz = NARC_GetMemberSize(narc, tiles_NCLR);
    buf = Heap_AllocAtEnd(SETUP_HEAP, sz);
    NARC_ReadWholeMember(narc, tiles_NCLR, buf);
    NNS_G2dGetUnpackedPaletteData(buf, &palData);
    Bg_LoadPalette(BG_LAYER_MAIN_0, palData->pRawData, PALETTE_SIZE_BYTES, 0);
    Bg_LoadPalette(BG_LAYER_SUB_0, palData->pRawData, PALETTE_SIZE_BYTES, 0);
    Heap_Free(buf);

    sz = NARC_GetMemberSize(narc, tilemap_bin);
    menu->nscrBuffer = Heap_Alloc(SETUP_HEAP, sz);
    NARC_ReadWholeMember(narc, tilemap_bin, menu->nscrBuffer);
    NNS_G2dGetUnpackedScreenData(menu->nscrBuffer, &menu->tilemapData);
    NARC_dtor(narc);

    Bg_FillTilemapRect(menu->bg, BG_LAYER_MAIN_2, 1, 0, 0, 32, 32, TILEMAP_FILL_VAL_INCLUDES_PALETTE);
    Bg_FillTilemapRect(menu->bg, BG_LAYER_SUB_0, 1, 0, 0, 32, 32, TILEMAP_FILL_VAL_INCLUDES_PALETTE);
    Bg_CopyRectToTilemapRect(menu->bg, BG_LAYER_MAIN_0, 0, 0, 32, 2,
        menu->tilemapData->rawData, 0, 0,
        menu->tilemapData->screenWidth / 8, menu->tilemapData->screenHeight / 8);
    Bg_SetOffset(menu->bg, BG_LAYER_MAIN_0, BG_OFFSET_UPDATE_SET_Y, -ModsMenu_RowYForCursor(menu));
    Bg_ScheduleTilemapTransfer(menu->bg, BG_LAYER_MAIN_2);
    Bg_ScheduleTilemapTransfer(menu->bg, BG_LAYER_MAIN_0);
    Bg_ScheduleTilemapTransfer(menu->bg, BG_LAYER_SUB_0);

    Window_Add(menu->bg, &menu->winTitle, BG_LAYER_MAIN_1, 1, 0,
        OPT_TITLE_WIDTH, OPT_TITLE_HEIGHT, 13, OPT_TITLE_BASE_TILE);
    Window_Add(menu->bg, &menu->winEntries, BG_LAYER_MAIN_1, 1, 3,
        OPT_ENTRIES_WIDTH, OPT_ENTRIES_HEIGHT, 13, OPT_ENTRIES_BASE_TILE);
    Window_Add(menu->bg, &menu->winDesc, BG_LAYER_MAIN_1, 2, 19,
        OPT_DESC_WIDTH, OPT_DESC_HEIGHT, 12, OPT_DESC_BASE_TILE);

    LoadStandardWindowGraphics(menu->bg, BG_LAYER_MAIN_1, OPT_STD_WINDOW_BASE_TILE, 14, STANDARD_WINDOW_SYSTEM, SETUP_HEAP);
    LoadMessageBoxGraphics(menu->bg, BG_LAYER_MAIN_1, OPT_MSG_BOX_BASE_TILE, 15, 0, SETUP_HEAP);
    Font_LoadTextPalette(PAL_LOAD_MAIN_BG, PLTT_OFFSET(13), SETUP_HEAP);
    Font_LoadTextPalette(PAL_LOAD_SUB_BG, PLTT_OFFSET(13), SETUP_HEAP);
    Font_LoadScreenIndicatorsPalette(PAL_LOAD_MAIN_BG, PLTT_OFFSET(12), SETUP_HEAP);
    Font_LoadScreenIndicatorsPalette(PAL_LOAD_SUB_BG, PLTT_OFFSET(12), SETUP_HEAP);

    Text_ResetAllPrinters();
    Window_FillTilemap(&menu->winTitle, PIXEL_FILL(0));
    Window_FillTilemap(&menu->winEntries, PIXEL_FILL(15));
    Window_FillTilemap(&menu->winDesc, PIXEL_FILL(15));
    Window_DrawStandardFrame(&menu->winEntries, TRUE, OPT_STD_WINDOW_BASE_TILE, 14);
    Window_DrawMessageBoxWithScrollCursor(&menu->winDesc, TRUE, OPT_MSG_BOX_BASE_TILE, 15);

    ModsMenu_RedrawPage(menu);

    Bg_ToggleLayer(BG_LAYER_MAIN_0, TRUE);
    Bg_ToggleLayer(BG_LAYER_MAIN_1, TRUE);
    Bg_ToggleLayer(BG_LAYER_MAIN_2, TRUE);
    Bg_ToggleLayer(BG_LAYER_SUB_0, TRUE);

    gSystem.whichScreenIs3D = DS_SCREEN_SUB;
    GXLayers_SwapDisplay();
    Vitanum_SetFirstRunScreen(TRUE);
    SetAutorepeat(4, 8);
    SetVBlankCallback(ModsMenu_VBlank, menu);
    GXLayers_TurnBothDispOn();
    ResetScreenMasterBrightness(DS_SCREEN_MAIN);
    ResetScreenMasterBrightness(DS_SCREEN_SUB);
    BrightnessController_SetScreenBrightness(0, GX_BLEND_PLANEMASK_BG0 | GX_BLEND_PLANEMASK_BG1
        | GX_BLEND_PLANEMASK_BG2 | GX_BLEND_PLANEMASK_BG3 | GX_BLEND_PLANEMASK_OBJ
        | GX_BLEND_PLANEMASK_BD, BRIGHTNESS_BOTH_SCREENS);
    StartScreenFade(FADE_BOTH_SCREENS, FADE_TYPE_BRIGHTNESS_IN, FADE_TYPE_BRIGHTNESS_IN, COLOR_BLACK, 6, 1, SETUP_HEAP);
    *state = 0;
    return TRUE;
}

static void ModsMenu_ToggleRow(ModsMenu *menu, int row)
{
    int pageItems = ModsMenu_PageItemCount(menu);
    if (row < 0 || row >= pageItems) return;
    int idx = menu->page * MODS_PER_PAGE + row;
    VitanumModInfo info;
    if (!VitanumMod_GetModInfo(idx, &info)) return;
    VitanumMod_SetModEnabled(idx, info.enabled ? 0 : 1);
    menu->dirty = TRUE;
    menu->saveError = FALSE;
    menu->rescannedMsg = FALSE;
    ModsMenu_DrawTitle(menu);
    ModsMenu_DrawRowChoice(menu, row);
    Window_CopyToVRAM(&menu->winEntries);
    ModsMenu_DrawDescription(menu);
    Sound_PlayEffect(SE_CONFIRM_sseq_3);
}

static void ModsMenu_DoRescan(ModsMenu *menu)
{
    if (menu->dirty && menu->modCount > 0) {
        VitanumMod_SaveAndApplyConfig();
        menu->dirty = FALSE;
    } else {
        VitanumMod_Reload();
    }
    ModsMenu_RefreshStateFromLoader(menu);
    menu->saveError = FALSE;
    menu->rescannedMsg = TRUE;
    ModsMenu_RedrawPage(menu);
    Sound_PlayEffect(SE_CONFIRM_sseq_3);
}

static BOOL ModsMenu_Main(ApplicationManager *app, int *state)
{
    ModsMenu *menu = ApplicationManager_Data(app);
    if (!IsScreenFadeDone()) return FALSE;
    if (*state == 1) return TRUE;

    int pageMove = 0;
    if (menu->pageCount > 1) {
        if (gSystem.pressedKeysRaw & PAD_BUTTON_R) pageMove = 1;
        else if (gSystem.pressedKeysRaw & PAD_BUTTON_L) pageMove = -1;
    }

    int move = JOY_NEW(PAD_KEY_DOWN) ? 1 : JOY_NEW(PAD_KEY_UP) ? -1 : 0;
    int valueDir = JOY_NEW(PAD_KEY_RIGHT) ? 1 : JOY_NEW(PAD_KEY_LEFT) ? -1 : 0;
    BOOL accept = JOY_NEW(PAD_BUTTON_A);
    BOOL finish = JOY_NEW(PAD_BUTTON_START) || JOY_NEW(PAD_BUTTON_B);
    BOOL rescan = JOY_NEW(PAD_BUTTON_SELECT);

    int pageItems = ModsMenu_PageItemCount(menu);
    int totalSlots = (menu->modCount <= 0) ? 2 : (pageItems + 1);

    if (gSystem.touchPressed) {
        if (gSystem.touchY < 20) {
            if (menu->pageCount > 1) {
                pageMove = (gSystem.touchX < 128) ? -1 : 1;
            } else if (gSystem.touchX >= 140) {
                rescan = TRUE;
            }
        } else if (gSystem.touchX >= 8 && gSystem.touchX < 248 && gSystem.touchY >= OPT_FIRST_ROW_Y) {
            int rawRow = (gSystem.touchY - OPT_FIRST_ROW_Y) / OPT_ROW_HEIGHT;
            if (menu->modCount <= 0) {
                if (rawRow == 4) { menu->cursor = 0; accept = TRUE; }
                else if (rawRow == 5) { menu->cursor = 1; accept = TRUE; }
            } else if (rawRow >= 0 && rawRow <= pageItems) {
                BOOL sameRow = (menu->cursor == rawRow);
                menu->cursor = rawRow;
                menu->rescannedMsg = FALSE;
                ModsMenu_UpdateHighlightBar(menu);
                ModsMenu_DrawDescription(menu);
                if (rawRow == pageItems) {
                    accept = TRUE;
                } else if (sameRow || gSystem.touchX >= 152) {
                    valueDir = 1;
                } else {
                    Sound_PlayEffect(SE_CONFIRM_sseq_3);
                }
            }
        }
    }

    if (rescan) {
        ModsMenu_DoRescan(menu);
        return FALSE;
    }

    if (pageMove && menu->pageCount > 1) {
        menu->page = (menu->page + pageMove + menu->pageCount) % menu->pageCount;
        menu->cursor = 0;
        menu->saveError = FALSE;
        menu->rescannedMsg = FALSE;
        ModsMenu_RedrawPage(menu);
        Sound_PlayEffect(SE_CONFIRM_sseq_3);
        return FALSE;
    }

    if (move) {
        menu->cursor = (menu->cursor + move + totalSlots) % totalSlots;
        menu->saveError = FALSE;
        menu->rescannedMsg = FALSE;
        ModsMenu_UpdateHighlightBar(menu);
        ModsMenu_DrawDescription(menu);
        Sound_PlayEffect(SE_CONFIRM_sseq_3);
    }

    if (menu->modCount <= 0) {
        if (accept && menu->cursor == 0) {
            ModsMenu_DoRescan(menu);
            return FALSE;
        }
        if (finish || (accept && menu->cursor == 1)) {
            Sound_PlayEffect(SE_CONFIRM_sseq_3);
            StartScreenFade(FADE_BOTH_SCREENS, FADE_TYPE_BRIGHTNESS_OUT, FADE_TYPE_BRIGHTNESS_OUT, COLOR_BLACK, 6, 1, SETUP_HEAP);
            *state = 1;
        }
        return FALSE;
    }

    if ((valueDir || accept) && menu->cursor < pageItems) {
        ModsMenu_ToggleRow(menu, menu->cursor);
    } else if (finish || (accept && menu->cursor == pageItems)) {
        if (menu->dirty) {
            if (!VitanumMod_SaveAndApplyConfig()) {
                menu->saveError = TRUE;
                menu->rescannedMsg = FALSE;
                ModsMenu_DrawDescription(menu);
                return FALSE;
            }
            menu->dirty = FALSE;
            Sound_PlayEffect(SEQ_SE_DP_SAVE_sseq);
        } else {
            Sound_PlayEffect(SE_CONFIRM_sseq_3);
        }
        StartScreenFade(FADE_BOTH_SCREENS, FADE_TYPE_BRIGHTNESS_OUT, FADE_TYPE_BRIGHTNESS_OUT, COLOR_BLACK, 6, 1, SETUP_HEAP);
        *state = 1;
    }
    return FALSE;
}

static BOOL ModsMenu_Exit(ApplicationManager *app, int *state)
{
    (void)state;
    ModsMenu *menu = ApplicationManager_Data(app);
    SetVBlankCallback(NULL, NULL);
    Window_EraseStandardFrame(&menu->winEntries, FALSE);
    Window_EraseMessageBox(&menu->winDesc, FALSE);
    Window_ClearAndCopyToVRAM(&menu->winTitle);
    Window_ClearAndCopyToVRAM(&menu->winEntries);
    Window_ClearAndCopyToVRAM(&menu->winDesc);
    Window_Remove(&menu->winDesc);
    Window_Remove(&menu->winEntries);
    Window_Remove(&menu->winTitle);

    static const int sLayers[4] = {BG_LAYER_MAIN_0, BG_LAYER_MAIN_1, BG_LAYER_MAIN_2, BG_LAYER_SUB_0};
    for (int i = 0; i < 4; ++i) {
        Bg_ClearTilemap(menu->bg, sLayers[i]);
        Bg_ToggleLayer(sLayers[i], FALSE);
        Bg_FreeTilemapBuffer(menu->bg, sLayers[i]);
    }
    if (menu->nscrBuffer) Heap_Free(menu->nscrBuffer);
    MI_CpuClear32((void *)(uintptr_t)HW_BG_VRAM, 0x20000);
    Heap_Free(menu->bg);
    gSystem.whichScreenIs3D = menu->previousScreen;
    GXLayers_SwapDisplay();
    Vitanum_SetFirstRunScreen(FALSE);
    ApplicationManager_FreeData(app);
    Heap_Destroy(SETUP_HEAP);
    EnqueueApplication(FS_OVERLAY_ID_NONE, &Unk_020F8AB4);
    return TRUE;
}

static const ApplicationManagerTemplate sModsMenuTemplate = {ModsMenu_Init, ModsMenu_Main, ModsMenu_Exit, FS_OVERLAY_ID_NONE};
