#include <nitro.h>
#include "pch/global_pch.h"
#include <stdio.h>
#include <string.h>
#include "bg_window.h"
#include "brightness_controller.h"
#include "font.h"
#include "game_options.h"
#include "gx_layers.h"
#include "heap.h"
#include "main.h"
#include "mods/runtime.h"
#include "render_window.h"
#include "save_player.h"
#include "screen_fade.h"
#include "string_gf.h"
#include "system.h"
#include "text.h"
#include "first_run_settings.h"
#include "vita_platform.h"

#define SETUP_PATH "first-run.cfg"
#define SETUP_HEAP HEAP_ID_OPTIONS_MENU
#define FRAME_TILE 700

extern const ApplicationManagerTemplate Unk_020F8AB4;
static const ApplicationManagerTemplate sFirstRunTemplate;
static const char *const sTextSpeeds[] = {"Normal", "Slow", "Fast", "Instant"};

typedef struct {
    const char *label;
    uint32_t flag; /* 0 = Text Speed dropdown */
} SetupItem;

static const SetupItem sSetupItems[] = {
    {"Text Speed",          0},
    {"Controls",            VITANUM_QOL_CLASSIC_CONTROLS},
    {"16:9 Widescreen 3D",  VITANUM_QOL_WIDESCREEN},
    {"Reusable TMs",        VITANUM_QOL_REUSABLE_TMS},

    {"2x HP Bar Speed",     VITANUM_QOL_FAST_HP_BAR},
    {"Decap Battle Names",  VITANUM_QOL_DECAP_BATTLE_NAMES},
    {"Nature Stat Hints",   VITANUM_QOL_NATURE_HINTS},
    {"BW2 Repel Prompt",    VITANUM_QOL_BW2_REPEL},

    {"Bag+Badge HMs",       VITANUM_QOL_BAG_HMS},
    {"Instant Honey Trees", VITANUM_QOL_INSTANT_HONEY},
    {"No-Trade Evolutions", VITANUM_QOL_NO_TRADE_EVOS},
    {"Instant Spiritomb",   VITANUM_QOL_INSTANT_SPIRITOMB},

    {"100% Fishing Rate",   VITANUM_QOL_FISHING_100},
    {"256-Step Egg Cycle",  VITANUM_QOL_FAST_EGGS_256},
    {"Route 218 Ditto",     VITANUM_QOL_ROUTE218_DITTO},
    {"D/P Exclusives",      VITANUM_QOL_DP_EXCLUSIVES},

    {"Pal Park Free+Start", VITANUM_QOL_PAL_PARK_FREE},
    {"Rowan Lab Starters",  VITANUM_QOL_ROWAN_STARTERS},
    {"Eterna Fossil Trade", VITANUM_QOL_FOSSIL_TRADER},
    {"Event Legendaries",   VITANUM_QOL_EVENT_LEGENDARIES},
};
#define SETUP_ITEM_COUNT ((int)(sizeof(sSetupItems) / sizeof(sSetupItems[0])))
#define SETUP_PAGE_SIZE 4
#define SETUP_PAGE_COUNT ((SETUP_ITEM_COUNT + SETUP_PAGE_SIZE - 1) / SETUP_PAGE_SIZE)

typedef struct FirstRun {
    BgConfig *bg;
    Window window;
    VitanumFirstRunSettings settings;
    int page, cursor, dropdown, option, previousScreen;
    BOOL saveError;
} FirstRun;

static int PageItemCount(int page)
{
    int rem = SETUP_ITEM_COUNT - page * SETUP_PAGE_SIZE;
    return rem > SETUP_PAGE_SIZE ? SETUP_PAGE_SIZE : (rem > 0 ? rem : 0);
}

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

const ApplicationManagerTemplate *Vitanum_StartMenuTemplate(SaveData *save)
{
    VitanumFirstRunSettings settings;
    if (Vitanum_ReadFirstRunSettings(SETUP_PATH, &settings)) {
        Vitanum_SetActiveQoLMask(settings.qolMask);
        return &Unk_020F8AB4;
    }
    if (!SaveData_DataExists(save))
        return &sFirstRunTemplate;
    return &Unk_020F8AB4;
}

static void Print(FirstRun *menu, const char *text, int x, int y, BOOL selected)
{
    String *string = Mods_StringFromUtf8(text, SETUP_HEAP);
    Text_AddPrinterWithParamsAndColor(&menu->window, FONT_SYSTEM, string, x, y,
        TEXT_SPEED_NO_TRANSFER, selected ? TEXT_COLOR(3, 4, 15) : TEXT_COLOR(1, 2, 15), NULL);
    String_Free(string);
}

static void Draw(FirstRun *menu)
{
    Window_FillTilemap(&menu->window, PIXEL_FILL(15));
    if (menu->dropdown) {
        Print(menu, "Text Speed", 4, 0, FALSE);
        for (int i = 0; i < 4; ++i)
            Print(menu, sTextSpeeds[i], 12, 28 + i * 24, menu->option == i);
        Print(menu, "Back", 12, 132, FALSE);
    } else {
        char header[48];
        snprintf(header, sizeof(header), "Setup (%d/%d)  L/R:Page", menu->page + 1, SETUP_PAGE_COUNT);
        Print(menu, header, 4, 0, FALSE);
        int count = PageItemCount(menu->page);
        for (int i = 0; i < count; ++i) {
            const SetupItem *item = &sSetupItems[menu->page * SETUP_PAGE_SIZE + i];
            Print(menu, item->label, 4, 28 + i * 24, menu->cursor == i);
            const char *val = item->flag == 0
                ? sTextSpeeds[menu->settings.choices[0]]
                : (item->flag == VITANUM_QOL_CLASSIC_CONTROLS
                    ? ((menu->settings.qolMask & item->flag) ? "Classic(O=A)" : "Vita (X=A)")
                    : ((menu->settings.qolMask & item->flag) ? "ON" : "OFF"));
            Print(menu, val, 146, 28 + i * 24, menu->cursor == i);
        }
        Print(menu, menu->saveError ? "Save failed - retry" : "Continue (START)", 4, 132, menu->cursor == count);
    }
    Window_CopyToVRAM(&menu->window);
}

static void VBlank(void *data) { Bg_RunScheduledUpdates(((FirstRun *)data)->bg); }

static BOOL Init(ApplicationManager *app, int *state)
{
    Heap_Create(HEAP_ID_APPLICATION, SETUP_HEAP, 0x28000);
    FirstRun *menu = ApplicationManager_NewData(app, sizeof(*menu), SETUP_HEAP);
    memset(menu, 0, sizeof(*menu));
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
    const GXBanks banks = {GX_VRAM_BG_128_A, GX_VRAM_BGEXTPLTT_NONE,
        GX_VRAM_SUB_BG_128_C, GX_VRAM_SUB_BGEXTPLTT_NONE, GX_VRAM_OBJ_NONE,
        GX_VRAM_OBJEXTPLTT_NONE, GX_VRAM_SUB_OBJ_NONE, GX_VRAM_SUB_OBJEXTPLTT_NONE,
        GX_VRAM_TEX_NONE, GX_VRAM_TEXPLTT_NONE};
    GXLayers_SetBanks(&banks);
    const GraphicsModes modes = {GX_DISPMODE_GRAPHICS, GX_BGMODE_0, GX_BGMODE_0, GX_BG0_AS_2D};
    SetAllGraphicsModes(&modes);
    menu->bg = BgConfig_New(SETUP_HEAP);
    const BgTemplate bg = {.bufferSize=0x800, .screenSize=BG_SCREEN_SIZE_256x256,
        .colorMode=GX_BG_COLORMODE_16, .screenBase=GX_BG_SCRBASE_0x0000,
        .charBase=GX_BG_CHARBASE_0x10000, .bgExtPltt=GX_BG_EXTPLTT_01, .priority=1};
    Bg_InitFromTemplate(menu->bg, BG_LAYER_MAIN_0, &bg, BG_TYPE_STATIC);
    Bg_ClearTilemap(menu->bg, BG_LAYER_MAIN_0);
    Bg_ClearTilesRange(BG_LAYER_MAIN_0, 32, 0, SETUP_HEAP);
    Bg_MaskPalette(BG_LAYER_MAIN_0, GX_RGB(12, 12, 31));
    LoadStandardWindowGraphics(menu->bg, BG_LAYER_MAIN_0, FRAME_TILE, 14, STANDARD_WINDOW_SYSTEM, SETUP_HEAP);
    Font_LoadTextPalette(PAL_LOAD_MAIN_BG, PLTT_OFFSET(13), SETUP_HEAP);
    Text_ResetAllPrinters();
    Window_Add(menu->bg, &menu->window, BG_LAYER_MAIN_0, 2, 2, 28, 20, 13, 1);
    Window_DrawStandardFrame(&menu->window, TRUE, FRAME_TILE, 14);
    Draw(menu);
    Bg_ToggleLayer(BG_LAYER_MAIN_0, TRUE);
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
    Vitanum_Log("first-run setup opened: text speed and three placeholders");
    *state = 0;
    return TRUE;
}

static BOOL Main(ApplicationManager *app, int *state)
{
    FirstRun *menu = ApplicationManager_Data(app);
    if (!IsScreenFadeDone()) return FALSE;
    if (*state == 1) return TRUE;
    int count = PageItemCount(menu->page);
    int move = JOY_NEW(PAD_KEY_DOWN) ? 1 : JOY_NEW(PAD_KEY_UP) ? -1 : 0;
    int pageMove = 0;
    if (!menu->dropdown) {
        if (JOY_NEW(PAD_KEY_RIGHT) || JOY_NEW(PAD_BUTTON_R)) pageMove = 1;
        else if (JOY_NEW(PAD_KEY_LEFT) || JOY_NEW(PAD_BUTTON_L)) pageMove = -1;
    }
    BOOL accept = JOY_NEW(PAD_BUTTON_A);
    BOOL finish = !menu->dropdown && JOY_NEW(PAD_BUTTON_START);
    if (gSystem.touchPressed && gSystem.touchX >= 16 && gSystem.touchX < 240) {
        int y = gSystem.touchY - 16;
        if (!menu->dropdown && y >= 0 && y < 24) {
            pageMove = (gSystem.touchX < 128) ? -1 : 1;
        } else if (y >= 28 && y < 28 + (menu->dropdown ? 4 : count) * 24) {
            int row = (y - 28) / 24;
            if (menu->dropdown) menu->option = row;
            else menu->cursor = row;
            accept = TRUE;
        } else if (y >= 128 && y < 160) {
            if (menu->dropdown) { menu->dropdown = FALSE; Draw(menu); return FALSE; }
            menu->cursor = count;
            accept = TRUE;
        }
    }
    if (pageMove) {
        menu->page = (menu->page + pageMove + SETUP_PAGE_COUNT) % SETUP_PAGE_COUNT;
        count = PageItemCount(menu->page);
        if (menu->cursor > count) menu->cursor = count;
        Draw(menu);
        return FALSE;
    }
    if (!menu->dropdown && JOY_NEW(PAD_BUTTON_SELECT)) {
        uint32_t pageMask = 0;
        for (int i = 0; i < count; ++i) pageMask |= sSetupItems[menu->page * SETUP_PAGE_SIZE + i].flag;
        if (pageMask) {
            if ((menu->settings.qolMask & pageMask) == pageMask) menu->settings.qolMask &= ~pageMask;
            else menu->settings.qolMask |= pageMask;
            Draw(menu);
        }
        return FALSE;
    }
    if (move) {
        if (menu->dropdown) menu->option = (menu->option + move + 4) % 4;
        else menu->cursor = (menu->cursor + move + count + 1) % (count + 1);
        Draw(menu);
    }
    if (menu->dropdown) {
        if (accept) {
            menu->settings.choices[0] = menu->option;
            menu->dropdown = FALSE;
            Draw(menu);
        } else if (JOY_NEW(PAD_BUTTON_B)) { menu->dropdown = FALSE; Draw(menu); }
    } else if (accept && menu->cursor < count) {
        const SetupItem *item = &sSetupItems[menu->page * SETUP_PAGE_SIZE + menu->cursor];
        if (item->flag == 0) {
            menu->dropdown = TRUE;
            menu->option = menu->settings.choices[0];
        } else {
            menu->settings.qolMask ^= item->flag;
        }
        Draw(menu);
    } else if (finish || (accept && menu->cursor == count)) {
        if (!Vitanum_WriteFirstRunSettings(SETUP_PATH, &menu->settings)) {
            menu->saveError = TRUE;
            Draw(menu);
            return FALSE;
        }
        Vitanum_ApplyFirstRunOptions(((ApplicationArgs *)ApplicationManager_Args(app))->saveData);
        StartScreenFade(FADE_BOTH_SCREENS, FADE_TYPE_BRIGHTNESS_OUT, FADE_TYPE_BRIGHTNESS_OUT, COLOR_BLACK, 6, 1, SETUP_HEAP);
        *state = 1;
    }
    return FALSE;
}

static BOOL Exit(ApplicationManager *app, int *state)
{
    FirstRun *menu = ApplicationManager_Data(app);
    SetVBlankCallback(NULL, NULL);
    Window_Remove(&menu->window);
    Bg_ToggleLayer(BG_LAYER_MAIN_0, FALSE);
    Bg_FreeTilemapBuffer(menu->bg, BG_LAYER_MAIN_0);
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
