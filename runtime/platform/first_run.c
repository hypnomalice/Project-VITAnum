#include <nitro.h>
#include "pch/global_pch.h"
#include <stdio.h>
#include <string.h>
#include "constants/narc.h"
#include "bg_window.h"
#include "brightness_controller.h"
#include "font.h"
#include "game_options.h"
#include "gx_layers.h"
#include "heap.h"
#include "main.h"
#include "mods/runtime.h"
#include "narc.h"
#include "render_window.h"
#include "save_player.h"
#include "screen_fade.h"
#include "sound_playback.h"
#include "string_gf.h"
#include "system.h"
#include "text.h"
#include "res/graphics/options_menu/config_gra.naix"
#include "first_run_settings.h"
#include "vita_platform.h"

#define SETUP_PATH "first-run.cfg"
#define SETUP_HEAP HEAP_ID_OPTIONS_MENU

/* Exact tile layout from engine/src/applications/options_menu.c */
#define OPT_TITLE_BASE_TILE       10
#define OPT_TITLE_WIDTH           30
#define OPT_TITLE_HEIGHT          2
#define OPT_ENTRIES_BASE_TILE     (OPT_TITLE_BASE_TILE + OPT_TITLE_WIDTH * OPT_TITLE_HEIGHT)
#define OPT_ENTRIES_WIDTH         30
#define OPT_ENTRIES_HEIGHT        14
#define OPT_DESC_BASE_TILE        (OPT_ENTRIES_BASE_TILE + OPT_ENTRIES_WIDTH * OPT_ENTRIES_HEIGHT)
#define OPT_DESC_WIDTH            27
#define OPT_DESC_HEIGHT           4
#define OPT_STD_WINDOW_BASE_TILE  (OPT_DESC_BASE_TILE + OPT_DESC_WIDTH * OPT_DESC_HEIGHT)
#define OPT_MSG_BOX_BASE_TILE     (OPT_STD_WINDOW_BASE_TILE + 9)

#define OPT_ROW_HEIGHT            16
#define OPT_FIRST_ROW_Y           24
#define OPT_CHOICES_X             128
#define OPT_CHOICE_STEP           48

extern const ApplicationManagerTemplate Unk_020F8AB4;
static const ApplicationManagerTemplate sFirstRunTemplate;

/* Display order SLOW / MID / FAST / INST -> stored choices[0] index {1, 0, 2, 3} */
static const char *const sTextSpeedLabels[4] = {"SLOW", "MID", "FAST", "INST"};
static const u8 sSpeedDisplayToChoice[4] = {1, 0, 2, 3};
static const u8 sSpeedChoiceToDisplay[4] = {1, 0, 2, 3};

typedef struct {
    const char *label;
    const char *desc1;
    const char *desc2;
    uint32_t flag; /* 0 = Text Speed */
} SetupItem;

typedef struct {
    const char *title;
    u8 start;
    u8 count;
} SetupPage;

static const SetupItem sSetupItems[] = {
    /* Page 1: Core & Battle (5) */
    {"TEXT SPEED",     "Changes how fast text prints",    "in dialogue and battles.",           0},
    {"CONTROLS",       "VITA: Cross=A, Circle=B.",        "CLASSIC: Circle=A, Cross=B.",        VITANUM_QOL_CLASSIC_CONTROLS},
    {"REUSABLE TMs",   "Technical Machines stay in your", "Bag after teaching a move.",         VITANUM_QOL_REUSABLE_TMS},
    {"2x HP BAR",      "Doubles the speed of battle HP",  "and EXP bar animations.",            VITANUM_QOL_FAST_HP_BAR},
    {"DECAP NAMES",    "Shows Pokemon and move names",    "in natural Title Case.",             VITANUM_QOL_DECAP_BATTLE_NAMES},

    /* Page 2: Adventure QoL (5) */
    {"NATURE HINTS",   "Highlights boosted and lowered",  "stats on the Summary screen.",       VITANUM_QOL_NATURE_HINTS},
    {"BW2 REPEL",      "Prompts to use another Repel",    "right when the last one wears off.", VITANUM_QOL_BW2_REPEL},
    {"BAG+BADGE HMs",  "Use field HMs with the Badge",    "and HM in Bag, no slot needed.",     VITANUM_QOL_BAG_HMS},
    {"NO-TRADE EVOS",  "Lets trade-only evolutions work", "solo by level-up or item.",          VITANUM_QOL_NO_TRADE_EVOS},
    {"FAST EGGS",      "Reduces Egg hatch cycles to 256", "steps for faster breeding.",         VITANUM_QOL_FAST_EGGS_256},

    /* Page 3: Encounters (5) */
    {"INSTANT HONEY",  "Honey Trees attract wild Pokemon","immediately without waiting.",       VITANUM_QOL_INSTANT_HONEY},
    {"100% FISHING",   "Fishing rods always hook a wild", "Pokemon on the first bite.",         VITANUM_QOL_FISHING_100},
    {"FAST SPIRITOMB", "Unlocks the Hallowed Tower event","without Underground visits.",        VITANUM_QOL_INSTANT_SPIRITOMB},
    {"RT.218 DITTO",   "Adds wild Ditto encounters to",   "Route 218 before National Dex.",     VITANUM_QOL_ROUTE218_DITTO},
    {"D/P EXCLUSIVES", "Restores Diamond and Pearl wild", "exclusives across Sinnoh.",          VITANUM_QOL_DP_EXCLUSIVES},

    /* Page 4: Unlocks & Events (4) */
    {"PAL PARK FREE",  "Removes the 6-Pokemon limit and", "wait timer for Pal Park.",           VITANUM_QOL_PAL_PARK_FREE},
    {"ROWAN STARTERS", "Receive the remaining Sinnoh",    "starters from Professor Rowan.",     VITANUM_QOL_ROWAN_STARTERS},
    {"ETERNA FOSSILS", "Trade shards for Sinnoh and",     "classic fossils in Eterna City.",    VITANUM_QOL_FOSSIL_TRADER},
    {"EVENT LEGENDS",  "Enables key items for Darkrai,",  "Shaymin, and Arceus events.",        VITANUM_QOL_EVENT_LEGENDARIES},
};

static const SetupPage sSetupPages[] = {
    {"VITAnum Options",  0, 5},
    {"VITAnum Options",  5, 5},
    {"VITAnum Options", 10, 5},
    {"VITAnum Options", 15, 4},
};

#define SETUP_PAGE_COUNT ((int)(sizeof(sSetupPages) / sizeof(sSetupPages[0])))

typedef struct FirstRun {
    BgConfig *bg;
    void *nscrBuffer;
    NNSG2dScreenData *tilemapData;
    Window winTitle;
    Window winEntries;
    Window winDesc;
    VitanumFirstRunSettings settings;
    int page, cursor, previousScreen;
    BOOL saveError;
} FirstRun;

void Vitanum_SetClassicControls(int enabled)
{
    VitanumFirstRunSettings settings = {{0}, 0};
    Vitanum_ReadFirstRunSettings(SETUP_PATH, &settings);
    uint32_t mask = Vitanum_GetActiveQoLMask();
    if (enabled) mask |= VITANUM_QOL_CLASSIC_CONTROLS;
    else mask &= ~VITANUM_QOL_CLASSIC_CONTROLS;
    Vitanum_SetActiveQoLMask(mask);
    settings.qolMask = mask;
    Vitanum_WriteFirstRunSettings(SETUP_PATH, &settings);
}

void Vitanum_ApplyFirstRunOptions(SaveData *save)
{
    VitanumFirstRunSettings settings;
    if (Vitanum_ReadFirstRunSettings(SETUP_PATH, &settings)) {
        unsigned speed = Vitanum_FirstRunTextOption(&settings);
        Options_SetTextSpeed(SaveData_GetOptions(save), (enum OptionsTextSpeed)speed);
        Vitanum_SetActiveQoLMask(settings.qolMask);
        fprintf(stderr, "[vitanum] first-run text option=%u delay=%u qol=0x%08x\n", speed,
            Options_TextFrameDelay(SaveData_GetOptions(save)), (unsigned)settings.qolMask);
    }
}

const ApplicationManagerTemplate *Vitanum_OptionsMenuTemplate(void)
{
    return &sFirstRunTemplate;
}

const ApplicationManagerTemplate *Vitanum_StartMenuTemplate(SaveData *save)
{
    (void)save;
    if (Vitanum_AutoTestEnabled()) return &Unk_020F8AB4;
    VitanumFirstRunSettings settings;
    if (Vitanum_ReadFirstRunSettings(SETUP_PATH, &settings)) {
        Vitanum_SetActiveQoLMask(settings.qolMask);
    }
    return &Unk_020F8AB4;
}

static void PrintText(Window *win, u8 font, const char *text, int x, int y, TextColor color)
{
    String *str = Mods_StringFromUtf8(text, SETUP_HEAP);
    Text_AddPrinterWithParamsAndColor(win, font, str, x, y, TEXT_SPEED_NO_TRANSFER, color, NULL);
    String_Free(str);
}

static void UpdateHighlightBar(FirstRun *menu)
{
    Bg_ScheduleScroll(menu->bg, BG_LAYER_MAIN_0, BG_OFFSET_UPDATE_SET_Y,
        -(OPT_FIRST_ROW_Y + menu->cursor * OPT_ROW_HEIGHT));
}

static void DrawTitle(FirstRun *menu)
{
    const TextColor titleCol = TEXT_COLOR(1, 2, 0);
    Window_FillTilemap(&menu->winTitle, PIXEL_FILL(0));
    PrintText(&menu->winTitle, FONT_SYSTEM, sSetupPages[menu->page].title, 2, 2, titleCol);

    char hint[32];
    snprintf(hint, sizeof(hint), "L/R: Page %d/%d", menu->page + 1, SETUP_PAGE_COUNT);
    String *hintStr = Mods_StringFromUtf8(hint, SETUP_HEAP);
    int hintW = Font_CalcStringWidth(FONT_SYSTEM, hintStr, 0);
    Text_AddPrinterWithParamsAndColor(&menu->winTitle, FONT_SYSTEM, hintStr,
        OPT_TITLE_WIDTH * 8 - hintW - 2, 2, TEXT_SPEED_NO_TRANSFER, titleCol, NULL);
    String_Free(hintStr);
    Window_CopyToVRAM(&menu->winTitle);
}

static void DrawDescription(FirstRun *menu)
{
    const SetupPage *pg = &sSetupPages[menu->page];
    const char *line1, *line2;
    if (menu->saveError) {
        line1 = "Could not save settings file.";
        line2 = "Press A on CONFIRM to retry.";
    } else if (menu->cursor < pg->count) {
        line1 = sSetupItems[pg->start + menu->cursor].desc1;
        line2 = sSetupItems[pg->start + menu->cursor].desc2;
    } else {
        line1 = "Save all VITAnum Options and";
        line2 = "return to the title menu.";
    }
    Window_FillTilemap(&menu->winDesc, PIXEL_FILL(15));
    PrintText(&menu->winDesc, FONT_MESSAGE, line1, 4, 0, TEXT_COLOR(1, 2, 15));
    PrintText(&menu->winDesc, FONT_MESSAGE, line2, 4, 16, TEXT_COLOR(1, 2, 15));
    Window_ScheduleCopyToVRAM(&menu->winDesc);
}

static void DrawEntryRowChoices(FirstRun *menu, int row)
{
    const SetupPage *pg = &sSetupPages[menu->page];
    if (row < 0 || row >= pg->count) return;
    const SetupItem *item = &sSetupItems[pg->start + row];
    const TextColor darkGray = TEXT_COLOR(1, 2, 15);
    const TextColor red = TEXT_COLOR(3, 4, 15);
    const int y = row * OPT_ROW_HEIGHT;

    Window_FillRectWithColor(&menu->winEntries, PIXEL_FILL(15), 104, y, OPT_ENTRIES_WIDTH * 8 - 104, OPT_ROW_HEIGHT);

    if (item->flag == 0) {
        u32 disp = sSpeedChoiceToDisplay[menu->settings.choices[0] & 3u];
        int x = 104;
        for (u32 i = 0; i < 4; ++i) {
            String *s = Mods_StringFromUtf8(sTextSpeedLabels[i], SETUP_HEAP);
            Text_AddPrinterWithParamsAndColor(&menu->winEntries, FONT_SYSTEM, s,
                x, y, TEXT_SPEED_NO_TRANSFER, (i == disp) ? red : darkGray, NULL);
            x += Font_CalcStringWidth(FONT_SYSTEM, s, 0) + 9;
            String_Free(s);
        }
    } else if (item->flag == VITANUM_QOL_CLASSIC_CONTROLS) {
        BOOL classic = (menu->settings.qolMask & item->flag) != 0;
        PrintText(&menu->winEntries, FONT_SYSTEM, "VITA", OPT_CHOICES_X, y, classic ? darkGray : red);
        PrintText(&menu->winEntries, FONT_SYSTEM, "CLASSIC", OPT_CHOICES_X + OPT_CHOICE_STEP, y, classic ? red : darkGray);
    } else {
        BOOL on = (menu->settings.qolMask & item->flag) != 0;
        PrintText(&menu->winEntries, FONT_SYSTEM, "ON", OPT_CHOICES_X, y, on ? red : darkGray);
        PrintText(&menu->winEntries, FONT_SYSTEM, "OFF", OPT_CHOICES_X + OPT_CHOICE_STEP, y, on ? darkGray : red);
    }
}

static void DrawAllEntries(FirstRun *menu)
{
    const SetupPage *pg = &sSetupPages[menu->page];
    const TextColor darkGray = TEXT_COLOR(1, 2, 15);
    Window_FillTilemap(&menu->winEntries, PIXEL_FILL(15));

    for (int i = 0; i < pg->count; ++i) {
        const SetupItem *item = &sSetupItems[pg->start + i];
        PrintText(&menu->winEntries, FONT_SYSTEM, item->label, 4, i * OPT_ROW_HEIGHT, darkGray);
        DrawEntryRowChoices(menu, i);
    }
    PrintText(&menu->winEntries, FONT_SYSTEM, "CONFIRM", 4, pg->count * OPT_ROW_HEIGHT, darkGray);
    Window_CopyToVRAM(&menu->winEntries);
}

static void RedrawPage(FirstRun *menu)
{
    DrawTitle(menu);
    DrawAllEntries(menu);
    DrawDescription(menu);
    UpdateHighlightBar(menu);
}

static void VBlank(void *data)
{
    Bg_RunScheduledUpdates(((FirstRun *)data)->bg);
}

static void LoadOptionsGraphics(FirstRun *menu)
{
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

    Bg_SetOffset(menu->bg, BG_LAYER_MAIN_0, BG_OFFSET_UPDATE_SET_Y, -OPT_FIRST_ROW_Y);
    Bg_ScheduleTilemapTransfer(menu->bg, BG_LAYER_MAIN_2);
    Bg_ScheduleTilemapTransfer(menu->bg, BG_LAYER_MAIN_0);
    Bg_ScheduleTilemapTransfer(menu->bg, BG_LAYER_SUB_0);
}

static BOOL Init(ApplicationManager *app, int *state)
{
    Heap_Create(HEAP_ID_APPLICATION, SETUP_HEAP, 0x28000);
    FirstRun *menu = ApplicationManager_NewData(app, sizeof(*menu), SETUP_HEAP);
    memset(menu, 0, sizeof(*menu));
    if (!Vitanum_ReadFirstRunSettings(SETUP_PATH, &menu->settings)) {
        menu->settings.qolMask = Vitanum_GetActiveQoLMask();
    }
    menu->previousScreen = gSystem.whichScreenIs3D;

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
        { /* BG_LAYER_MAIN_0: sliding highlight bar (priority 1) */
            .bufferSize = 0x800, .screenSize = BG_SCREEN_SIZE_256x256,
            .colorMode = GX_BG_COLORMODE_16, .screenBase = GX_BG_SCRBASE_0xf800,
            .charBase = GX_BG_CHARBASE_0x00000, .bgExtPltt = GX_BG_EXTPLTT_01, .priority = 1,
        },
        { /* BG_LAYER_MAIN_1: title, entries, description windows (priority 2) */
            .bufferSize = 0x800, .screenSize = BG_SCREEN_SIZE_256x256,
            .colorMode = GX_BG_COLORMODE_16, .screenBase = GX_BG_SCRBASE_0xf000,
            .charBase = GX_BG_CHARBASE_0x00000, .bgExtPltt = GX_BG_EXTPLTT_01, .priority = 2,
        },
        { /* BG_LAYER_MAIN_2: Platinum options tile-1 backdrop (priority 3) */
            .bufferSize = 0x800, .screenSize = BG_SCREEN_SIZE_256x256,
            .colorMode = GX_BG_COLORMODE_16, .screenBase = GX_BG_SCRBASE_0xe800,
            .charBase = GX_BG_CHARBASE_0x00000, .bgExtPltt = GX_BG_EXTPLTT_01, .priority = 3,
        },
        { /* BG_LAYER_SUB_0: matching sub-screen backdrop (priority 0) */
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

    LoadOptionsGraphics(menu);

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

    RedrawPage(menu);

    Bg_ToggleLayer(BG_LAYER_MAIN_0, TRUE);
    Bg_ToggleLayer(BG_LAYER_MAIN_1, TRUE);
    Bg_ToggleLayer(BG_LAYER_MAIN_2, TRUE);
    Bg_ToggleLayer(BG_LAYER_SUB_0, TRUE);

    gSystem.whichScreenIs3D = DS_SCREEN_SUB;
    GXLayers_SwapDisplay();
    Vitanum_SetFirstRunScreen(TRUE);
    SetAutorepeat(4, 8);
    SetVBlankCallback(VBlank, menu);
    GXLayers_TurnBothDispOn();
    ResetScreenMasterBrightness(DS_SCREEN_MAIN);
    ResetScreenMasterBrightness(DS_SCREEN_SUB);
    BrightnessController_SetScreenBrightness(0, GX_BLEND_PLANEMASK_BG0 | GX_BLEND_PLANEMASK_BG1
        | GX_BLEND_PLANEMASK_BG2 | GX_BLEND_PLANEMASK_BG3 | GX_BLEND_PLANEMASK_OBJ
        | GX_BLEND_PLANEMASK_BD, BRIGHTNESS_BOTH_SCREENS);
    StartScreenFade(FADE_BOTH_SCREENS, FADE_TYPE_BRIGHTNESS_IN, FADE_TYPE_BRIGHTNESS_IN, COLOR_BLACK, 6, 1, SETUP_HEAP);
    Vitanum_Log("first-run setup opened: native Platinum options layout");
    *state = 0;
    return TRUE;
}

static void AdjustRowValue(FirstRun *menu, int row, int dir)
{
    const SetupPage *pg = &sSetupPages[menu->page];
    if (row < 0 || row >= pg->count) return;
    const SetupItem *item = &sSetupItems[pg->start + row];
    if (item->flag == 0) {
        u32 disp = sSpeedChoiceToDisplay[menu->settings.choices[0] & 3u];
        disp = (disp + 4u + (u32)(dir < 0 ? 3 : 1)) & 3u;
        menu->settings.choices[0] = sSpeedDisplayToChoice[disp];
    } else {
        menu->settings.qolMask ^= item->flag;
    }
    menu->saveError = FALSE;
    DrawEntryRowChoices(menu, row);
    Window_CopyToVRAM(&menu->winEntries);
    Sound_PlayEffect(SE_CONFIRM_sseq_3);
}

static BOOL Main(ApplicationManager *app, int *state)
{
    FirstRun *menu = ApplicationManager_Data(app);
    if (!IsScreenFadeDone()) return FALSE;
    if (*state == 1) return TRUE;

    const SetupPage *pg = &sSetupPages[menu->page];
    const int count = pg->count;
    int pageMove = 0;
    if (gSystem.pressedKeysRaw & PAD_BUTTON_R) pageMove = 1;
    else if (gSystem.pressedKeysRaw & PAD_BUTTON_L) pageMove = -1;

    int move = JOY_NEW(PAD_KEY_DOWN) ? 1 : JOY_NEW(PAD_KEY_UP) ? -1 : 0;
    int valueDir = JOY_NEW(PAD_KEY_RIGHT) ? 1 : JOY_NEW(PAD_KEY_LEFT) ? -1 : 0;
    BOOL accept = JOY_NEW(PAD_BUTTON_A);
    BOOL finish = JOY_NEW(PAD_BUTTON_START) || JOY_NEW(PAD_BUTTON_B);

    if (gSystem.touchPressed) {
        if (gSystem.touchY < 20) {
            pageMove = (gSystem.touchX < 128) ? -1 : 1;
        } else if (gSystem.touchX >= 8 && gSystem.touchX < 248 && gSystem.touchY >= OPT_FIRST_ROW_Y) {
            int row = (gSystem.touchY - OPT_FIRST_ROW_Y) / OPT_ROW_HEIGHT;
            if (row >= 0 && row <= count) {
                BOOL sameRow = (menu->cursor == row);
                menu->cursor = row;
                UpdateHighlightBar(menu);
                DrawDescription(menu);
                if (row == count) {
                    accept = TRUE;
                } else if (sameRow || gSystem.touchX >= 112) {
                    valueDir = 1;
                } else {
                    Sound_PlayEffect(SE_CONFIRM_sseq_3);
                }
            }
        }
    }

    if (pageMove) {
        menu->page = (menu->page + pageMove + SETUP_PAGE_COUNT) % SETUP_PAGE_COUNT;
        menu->cursor = 0;
        menu->saveError = FALSE;
        RedrawPage(menu);
        Sound_PlayEffect(SE_CONFIRM_sseq_3);
        return FALSE;
    }

    if (JOY_NEW(PAD_BUTTON_SELECT)) {
        uint32_t pageMask = 0;
        for (int i = 0; i < count; ++i) pageMask |= sSetupItems[pg->start + i].flag;
        if (pageMask) {
            if ((menu->settings.qolMask & pageMask) == pageMask) menu->settings.qolMask &= ~pageMask;
            else menu->settings.qolMask |= pageMask;
            menu->saveError = FALSE;
            DrawAllEntries(menu);
            Sound_PlayEffect(SE_CONFIRM_sseq_3);
        }
        return FALSE;
    }

    if (move) {
        menu->cursor = (menu->cursor + move + count + 1) % (count + 1);
        menu->saveError = FALSE;
        UpdateHighlightBar(menu);
        DrawDescription(menu);
        Sound_PlayEffect(SE_CONFIRM_sseq_3);
    }

    if (valueDir && menu->cursor < count) {
        AdjustRowValue(menu, menu->cursor, valueDir);
    } else if (accept && menu->cursor < count) {
        AdjustRowValue(menu, menu->cursor, 1);
    } else if (finish || (accept && menu->cursor == count)) {
        if (!Vitanum_WriteFirstRunSettings(SETUP_PATH, &menu->settings)) {
            menu->saveError = TRUE;
            DrawDescription(menu);
            return FALSE;
        }
        Vitanum_ApplyFirstRunOptions(((ApplicationArgs *)ApplicationManager_Args(app))->saveData);
        Sound_PlayEffect(SEQ_SE_DP_SAVE_sseq);
        StartScreenFade(FADE_BOTH_SCREENS, FADE_TYPE_BRIGHTNESS_OUT, FADE_TYPE_BRIGHTNESS_OUT, COLOR_BLACK, 6, 1, SETUP_HEAP);
        *state = 1;
    }
    return FALSE;
}

static BOOL Exit(ApplicationManager *app, int *state)
{
    (void)state;
    FirstRun *menu = ApplicationManager_Data(app);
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

static const ApplicationManagerTemplate sFirstRunTemplate = {Init, Main, Exit, FS_OVERLAY_ID_NONE};

#include "mods_menu.inc"
