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

typedef struct FirstRun {
    BgConfig *bg;
    Window window;
    VitanumFirstRunSettings settings;
    int cursor, dropdown, option, previousScreen;
    BOOL saveError;
} FirstRun;

void Vitanum_ApplyFirstRunOptions(SaveData *save)
{
    VitanumFirstRunSettings settings;
    if (Vitanum_ReadFirstRunSettings(SETUP_PATH, &settings)) {
        unsigned speed = Vitanum_FirstRunTextOption(&settings);
        Options_SetTextSpeed(SaveData_GetOptions(save), (enum OptionsTextSpeed)speed);
        fprintf(stderr, "[vitanum] first-run text option=%u delay=%u\n", speed,
            Options_TextFrameDelay(SaveData_GetOptions(save)));
    }
}

const ApplicationManagerTemplate *Vitanum_StartMenuTemplate(SaveData *save)
{
    VitanumFirstRunSettings settings;
    if (!SaveData_DataExists(save) && !Vitanum_ReadFirstRunSettings(SETUP_PATH, &settings))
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
        Print(menu, menu->cursor ? "Placeholder" : "Text Speed", 4, 0, FALSE);
        for (int i = 0; i < 4; ++i)
            Print(menu, menu->cursor ? "Placeholder" : sTextSpeeds[i], 12, 28 + i * 24, menu->option == i);
        Print(menu, "Back", 12, 132, FALSE);
    } else {
        Print(menu, "First-run Setup", 4, 0, FALSE);
        for (int i = 0; i < 4; ++i) {
            Print(menu, i ? "Placeholder" : "Text Speed", 4, 28 + i * 24, menu->cursor == i);
            Print(menu, i ? "Placeholder" : sTextSpeeds[menu->settings.choices[0]], 124, 28 + i * 24, menu->cursor == i);
        }
        Print(menu, menu->saveError ? "Save failed - retry" : "Continue", 4, 132, menu->cursor == 4);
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
    int move = JOY_NEW(PAD_KEY_DOWN) ? 1 : JOY_NEW(PAD_KEY_UP) ? -1 : 0;
    BOOL accept = JOY_NEW(PAD_BUTTON_A);
    BOOL finish = !menu->dropdown && JOY_NEW(PAD_BUTTON_START);
    if (gSystem.touchPressed && gSystem.touchX >= 16 && gSystem.touchX < 240) {
        int y = gSystem.touchY - 16;
        if (y >= 28 && y < 124) {
            int row = (y - 28) / 24;
            if (menu->dropdown) menu->option = row;
            else menu->cursor = row;
            accept = TRUE;
        } else if (y >= 128 && y < 160) {
            if (menu->dropdown) { menu->dropdown = FALSE; Draw(menu); return FALSE; }
            menu->cursor = 4;
            accept = TRUE;
        }
    }
    if (move) {
        if (menu->dropdown) menu->option = (menu->option + move + 4) % 4;
        else menu->cursor = (menu->cursor + move + 5) % 5;
        Draw(menu);
    }
    if (menu->dropdown) {
        if (accept) {
            menu->settings.choices[menu->cursor] = menu->option;
            menu->dropdown = FALSE;
            Draw(menu);
        } else if (JOY_NEW(PAD_BUTTON_B)) { menu->dropdown = FALSE; Draw(menu); }
    } else if (accept && menu->cursor < 4) {
        menu->dropdown = TRUE;
        menu->option = menu->settings.choices[menu->cursor];
        Draw(menu);
    } else if (finish || (accept && menu->cursor == 4)) {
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
