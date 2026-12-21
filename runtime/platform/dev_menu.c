/* Opt-in local test launcher. Original applications own game initialization. */
#include <nitro.h>
#include "pch/global_pch.h"
#include <stdio.h>
#include <string.h>
#include "bg_window.h"
#include "brightness_controller.h"
#include "font.h"
#include "field_overworld_state.h"
#include "game_start.h"
#include "gx_layers.h"
#include "heap.h"
#include "main.h"
#include "location.h"
#include "mods/runtime.h"
#include "render_window.h"
#include "save_player.h"
#include "savedata_misc.h"
#include "screen_fade.h"
#include "string_gf.h"
#include "system.h"
#include "text.h"
#include "trainer_info.h"
#include "vita_platform.h"

#define DEV_HEAP HEAP_ID_OPTIONS_MENU
#define DEV_FRAME_TILE 700

extern const ApplicationManagerTemplate gRowanIntroAppTemplate;
extern const ApplicationManagerTemplate gTitleScreenAppTemplate;
static BOOL sSkipRowan;
static BOOL sStartOutside;

typedef struct DevMenu {
    BgConfig *bg;
    Window window;
    SaveData *save;
    int cursor, previousScreen, submenu;
    BOOL waitForRelease;
    const ApplicationManagerTemplate *next;
} DevMenu;

/* Called before the original game-start heap is destroyed. The one-shot
 * choice only skips Rowan; both original new-save initialization stages run. */
const ApplicationManagerTemplate *Vitanum_AfterNewGameSetup(SaveData *save)
{
    if (!sSkipRowan) return &gRowanIntroAppTemplate;
    sSkipRowan = FALSE;
    String *player = Mods_StringFromUtf8("LUCAS", HEAP_ID_GAME_START);
    String *rival = Mods_StringFromUtf8("BARRY", HEAP_ID_GAME_START);
    if (!player || !rival) Vitanum_Fatal("Unable to initialize test trainer names");
    TrainerInfo_SetNameFromString(SaveData_GetTrainerInfo(save), player);
    TrainerInfo_SetGender(SaveData_GetTrainerInfo(save), 0); /* Original male avatar. */
    MiscSaveBlock_SetRivalName(SaveData_MiscSaveBlock(save), rival);
    String_Free(player);
    String_Free(rival);
    if (sStartOutside) {
        SetPlayerFirstRespawnLocation(FieldOverworldState_GetPlayerLocation(SaveData_GetFieldOverworldState(save)));
        sStartOutside = FALSE;
        Vitanum_Log("dev menu: outside spawn at original Twinleaf first-respawn location");
        Vitanum_StartDevReplay();
    }
    Vitanum_Log("dev menu: Rowan skipped; original new-save initialization next (LUCAS/BARRY)");
    return &gGameStartNewSaveAppTemplate;
}

static void Print(DevMenu *menu, const char *text, int y, BOOL selected)
{
    String *string = Mods_StringFromUtf8(text, DEV_HEAP);
    Text_AddPrinterWithParamsAndColor(&menu->window, FONT_SYSTEM, string, 4, y,
        TEXT_SPEED_NO_TRANSFER, selected ? TEXT_COLOR(3, 4, 15) : TEXT_COLOR(1, 2, 15), NULL);
    String_Free(string);
}

static void Draw(DevMenu *menu)
{
    Window_FillTilemap(&menu->window, PIXEL_FILL(15));
    Print(menu, menu->submenu ? "New start" : "Dev Menu", 0, FALSE);
    const char *quick = SaveData_LoadCheckStatus(menu->save) ? "Save needs review"
        : SaveData_DataExists(menu->save) ? "Continue saved game" : "Skip to gameplay";
    Print(menu, menu->submenu ? "Bedroom" : quick, 28, menu->cursor == 0);
    Print(menu, menu->submenu ? "Outside" : "Outside", 52, menu->cursor == 1);
    Print(menu, menu->submenu ? "Back" : "New start", 76, menu->cursor == 2);
    if (!menu->submenu) Print(menu, "Start normally", 100, menu->cursor == 3);
    Print(menu, "Arrows + A, or tap a choice.", 120, FALSE);
    Print(menu, "Test: LUCAS / BARRY", 140, FALSE);
    Window_CopyToVRAM(&menu->window);
}

static void VBlank(void *data) { Bg_RunScheduledUpdates(((DevMenu *)data)->bg); }

static BOOL Init(ApplicationManager *app, int *state)
{
    sSkipRowan = FALSE;
    sStartOutside = FALSE;
    Heap_Create(HEAP_ID_APPLICATION, DEV_HEAP, 0x28000);
    DevMenu *menu = ApplicationManager_NewData(app, sizeof(*menu), DEV_HEAP);
    memset(menu, 0, sizeof(*menu));
    menu->save = ((ApplicationArgs *)ApplicationManager_Args(app))->saveData;
    menu->previousScreen = gSystem.whichScreenIs3D;
    menu->waitForRelease = TRUE;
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
    menu->bg = BgConfig_New(DEV_HEAP);
    const BgTemplate bg = {.bufferSize=0x800, .screenSize=BG_SCREEN_SIZE_256x256,
        .colorMode=GX_BG_COLORMODE_16, .screenBase=GX_BG_SCRBASE_0x0000,
        .charBase=GX_BG_CHARBASE_0x10000, .bgExtPltt=GX_BG_EXTPLTT_01, .priority=1};
    Bg_InitFromTemplate(menu->bg, BG_LAYER_MAIN_0, &bg, BG_TYPE_STATIC);
    Bg_ClearTilemap(menu->bg, BG_LAYER_MAIN_0);
    Bg_ClearTilesRange(BG_LAYER_MAIN_0, 32, 0, DEV_HEAP);
    Bg_MaskPalette(BG_LAYER_MAIN_0, GX_RGB(12, 12, 31));
    LoadStandardWindowGraphics(menu->bg, BG_LAYER_MAIN_0, DEV_FRAME_TILE, 14, STANDARD_WINDOW_SYSTEM, DEV_HEAP);
    Font_LoadTextPalette(PAL_LOAD_MAIN_BG, PLTT_OFFSET(13), DEV_HEAP);
    Text_ResetAllPrinters();
    Window_Add(menu->bg, &menu->window, BG_LAYER_MAIN_0, 2, 2, 28, 20, 13, 1);
    Window_DrawStandardFrame(&menu->window, TRUE, DEV_FRAME_TILE, 14);
    Draw(menu);
    Bg_ToggleLayer(BG_LAYER_MAIN_0, TRUE);
    gSystem.whichScreenIs3D = DS_SCREEN_SUB;
    GXLayers_SwapDisplay();
    Vitanum_SetDevMenuScreen(TRUE);
    SetAutorepeat(4, 8);
    SetVBlankCallback(VBlank, menu);
    GXLayers_TurnBothDispOn();
    ResetScreenMasterBrightness(DS_SCREEN_MAIN);
    ResetScreenMasterBrightness(DS_SCREEN_SUB);
    BrightnessController_SetScreenBrightness(0, GX_BLEND_PLANEMASK_BG0 | GX_BLEND_PLANEMASK_BG1
        | GX_BLEND_PLANEMASK_BG2 | GX_BLEND_PLANEMASK_BG3 | GX_BLEND_PLANEMASK_OBJ
        | GX_BLEND_PLANEMASK_BD, BRIGHTNESS_BOTH_SCREENS);
    StartScreenFade(FADE_BOTH_SCREENS, FADE_TYPE_BRIGHTNESS_IN, FADE_TYPE_BRIGHTNESS_IN, COLOR_BLACK, 6, 1, DEV_HEAP);
    Vitanum_Log("dev menu opened: gameplay shortcut or normal title");
    *state = 0;
    return TRUE;
}

static BOOL Main(ApplicationManager *app, int *state)
{
    DevMenu *menu = ApplicationManager_Data(app);
    if (!IsScreenFadeDone()) return FALSE;
    if (*state == 1) return TRUE;
    if (menu->waitForRelease) {
        if (!gSystem.touchHeld && !(gSystem.heldKeys & (PAD_BUTTON_A | PAD_BUTTON_B | PAD_BUTTON_START)))
            menu->waitForRelease = FALSE;
        return FALSE;
    }
    if (JOY_NEW(PAD_BUTTON_B) && menu->submenu) {
        menu->submenu = FALSE;
        menu->cursor = 2;
        menu->waitForRelease = TRUE;
        Draw(menu);
        return FALSE;
    }
    if (JOY_NEW(PAD_KEY_UP) || JOY_NEW(PAD_KEY_DOWN)) {
        int count = menu->submenu ? 3 : 4;
        menu->cursor = (menu->cursor + (JOY_NEW(PAD_KEY_DOWN) ? 1 : count - 1)) % count;
        Draw(menu);
    }
    BOOL accept = JOY_NEW(PAD_BUTTON_A) || JOY_NEW(PAD_BUTTON_START);
    if (gSystem.touchPressed && gSystem.touchX >= 16 && gSystem.touchX < 240) {
        int y = gSystem.touchY - 16;
        int count = menu->submenu ? 3 : 4;
        if (y >= 24 && y < 24 + count * 24) { menu->cursor = (y - 24) / 24; accept = TRUE; }
    }
    if (Vitanum_DevReplayEnabled() && !menu->submenu) {
        menu->cursor = 1;
        accept = TRUE;
    }
    int qaChoice=Vitanum_QAStartChoice();
    if (qaChoice>=0 && !menu->submenu) {
        menu->cursor=qaChoice;
        accept=TRUE;
    }
    if (!accept) return FALSE;
    if (menu->submenu && menu->cursor == 2) {
        menu->submenu = FALSE;
        menu->cursor = 2;
        menu->waitForRelease = TRUE;
        Draw(menu);
        return FALSE;
    }
    if (!menu->submenu && menu->cursor == 2) {
        menu->submenu = TRUE;
        menu->cursor = 0;
        menu->waitForRelease = TRUE;
        Draw(menu);
        return FALSE;
    }
    if (menu->submenu || menu->cursor == 1) {
        if (SaveData_LoadCheckStatus(menu->save)) return FALSE;
        sSkipRowan = TRUE;
        sStartOutside = menu->cursor == 1;
        menu->next = &gGameStartRowanIntroAppTemplate;
        Vitanum_Log(sStartOutside ? "dev menu: New start -> Outside" : "dev menu: New start -> Bedroom");
    } else if (menu->cursor == 0) {
        if (SaveData_LoadCheckStatus(menu->save)) return FALSE;
        if (SaveData_DataExists(menu->save)) {
            menu->next = &gGameStartLoadSaveAppTemplate;
            Vitanum_Log("dev menu: continuing existing save through original loader");
        } else {
            sSkipRowan = TRUE;
            menu->next = &gGameStartRowanIntroAppTemplate;
            Vitanum_Log("dev menu: fresh gameplay test through original new-game setup");
        }
    } else menu->next = &gTitleScreenAppTemplate;
    StartScreenFade(FADE_BOTH_SCREENS, FADE_TYPE_BRIGHTNESS_OUT, FADE_TYPE_BRIGHTNESS_OUT, COLOR_BLACK, 6, 1, DEV_HEAP);
    *state = 1;
    return FALSE;
}

static BOOL Exit(ApplicationManager *app, int *state)
{
    DevMenu *menu = ApplicationManager_Data(app);
    const ApplicationManagerTemplate *next = menu->next;
    SetVBlankCallback(NULL, NULL);
    Window_ClearAndCopyToVRAM(&menu->window);
    Window_Remove(&menu->window);
    Bg_ClearTilemap(menu->bg, BG_LAYER_MAIN_0);
    Bg_ToggleLayer(BG_LAYER_MAIN_0, FALSE);
    Bg_FreeTilemapBuffer(menu->bg, BG_LAYER_MAIN_0);
    MI_CpuClear32((void *)(uintptr_t)HW_BG_VRAM, 0x20000);
    Heap_Free(menu->bg);
    gSystem.whichScreenIs3D = menu->previousScreen;
    GXLayers_SwapDisplay();
    Vitanum_SetDevMenuScreen(FALSE);
    ApplicationManager_FreeData(app);
    Heap_Destroy(DEV_HEAP);
    EnqueueApplication(FS_OVERLAY_ID_NONE, next);
    return TRUE;
}

const ApplicationManagerTemplate gVitanumDevMenuTemplate = {Init, Main, Exit, FS_OVERLAY_ID_NONE};
