extern "C" void Vitanum_PrewarmReadOnlyNARCs(void);
#include "vita_platform.h"
#include "assets.h"
#include "first_run_settings.h"
#include <nitro.h>
#include <nitro/snd/common/exchannel.h>
#include <nitro/snd/common/seq.h>
#include <nitro/wm/ARM7/wm_sp.h>
#include <simulator/sim.h>
#include <simulator/sim_net.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>
#include <cerrno>
#include <psp2/power.h>

extern "C" void NitroMain(void);
extern "C" void GameSpeed_SetFixed30Hz(BOOL enabled);
extern "C" FILE *RomImport_OpenAsset(const char *);
extern "C" void RomImport_SetReadOnlyAssetRoot(const char *);
extern "C" int RomImport_InitDirectRom(const char *);
extern "C" void Vitanum_BootScreen_Init(int isFirstRun);
extern "C" void Vitanum_BootScreen_Update(int pct, const char *status, const char *subNote);
extern "C" void Vitanum_BootScreen_Shutdown(void);

extern "C" int Vitanum_AutoTestEnabled(void)
{
#ifdef VITANUM_AUTOTEST
    return 1;
#else
    return 0;
#endif
}
extern u8 s_mosaicTable[16][256];

extern "C" {
unsigned int _newlib_heap_size_user = 128 * 1024 * 1024;
unsigned int _pthread_stack_default_user = 256 * 1024;
unsigned int sceUserMainThreadStackSize = 4 * 1024 * 1024;
}

static bool EnsureDirectory(const char *path)
{
    struct stat info;
    if (stat(path, &info) == 0) return S_ISDIR(info.st_mode);
    return errno == ENOENT && mkdir(path, 0777) == 0;
}

static bool PrepareFirmware(void)
{
    /* Synthetic user settings, never a Nintendo firmware dump. Preserve an
     * existing settings file; the original DWC code owns its later updates. */
    struct stat info;
    if (stat("firmware.bin", &info) == 0) return info.st_size >= 1584;
    if (errno != ENOENT) return false;
    unsigned char bytes[1584] = {};
    bytes[0x20] = 0xc0;
    FILE *file = fopen("firmware.bin", "wb");
    if (!file) return false;
    bool ok = fwrite(bytes, 1, sizeof(bytes), file) == sizeof(bytes);
    return fclose(file) == 0 && ok;
}

int main(int, char **)
{
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    const char *data = Vitanum_AutoTestEnabled() ? "ux0:data/VITAnumQA" : "ux0:data/VITAnum";
    if (!EnsureDirectory(data) || chdir(data) != 0) return EXIT_FAILURE;
    FILE *log = fopen("boot.log", "w");
    if (!log || fclose(log) != 0) return EXIT_FAILURE;
    if (!freopen("boot.log", "a", stdout) || !freopen("boot.log", "a", stderr)) return EXIT_FAILURE;
    setvbuf(stdout, nullptr, _IONBF, 0);
    setvbuf(stderr, nullptr, _IONBF, 0);
    Vitanum_Log(Vitanum_AutoTestEnabled() ? "isolated test startup in ux0:data/VITAnumQA"
        : "native startup; ROM and saves remain in ux0:data/VITAnum");

    const u64 tBoot0 = SDL_GetPerformanceCounter();
    const double tInv = 1000.0 / (double)SDL_GetPerformanceFrequency();
    if (!Vitanum_PlatformInit()) Vitanum_Fatal("Platform initialization failed");
    fprintf(stderr, "[boot] platformInit=%.1fms\n", (SDL_GetPerformanceCounter() - tBoot0) * tInv);
    const int isFirstBoot = Vitanum_AutoTestEnabled() ? 0 : !Vitanum_HasVerifiedGameData("platinum.nds", ".");
    Vitanum_BootScreen_Init(isFirstBoot);
    char error[512];
    if (Vitanum_AutoTestEnabled()) {
        if (!Vitanum_HasVerifiedGameData("ux0:data/VITAnum/platinum.nds", "ux0:data/VITAnum")) {
            Vitanum_Fatal("The Auto Test requires VITAnum's existing verified game resources.");
        }
        RomImport_SetReadOnlyAssetRoot("ux0:data/VITAnum/assets/");
        RomImport_InitDirectRom("ux0:data/VITAnum/platinum.nds");
    } else {
        if (!Vitanum_ImportGameData("platinum.nds", ".", error, sizeof(error))) {
            Vitanum_Fatal(error);
        }
        RomImport_InitDirectRom("ux0:data/VITAnum/platinum.nds");
    }
    fprintf(stderr, "[boot] importGameData=%.1fms\n", (SDL_GetPerformanceCounter() - tBoot0) * tInv);
    Vitanum_Log("supported ROM verified and game resources prepared");
    Vitanum_BootScreen_Update(isFirstBoot ? 82 : 35, "Preloading game archives...", nullptr);
    Vitanum_PrewarmReadOnlyNARCs();
    {
        VitanumFirstRunSettings frs;
        if (Vitanum_ReadFirstRunSettings("first-run.cfg", &frs)) {
            Vitanum_SetActiveQoLMask(frs.qolMask);
            fprintf(stderr, "[vitanum] loaded first-run QoL flags: 0x%08x\n", (unsigned)frs.qolMask);
        }
    }
    if (!PrepareFirmware()) Vitanum_Fatal("Unable to prepare local user settings");

    Vitanum_InitializeRegisters();
    FILE *header = RomImport_OpenAsset("header.bin");
    if (!header) Vitanum_Fatal("Missing verified game header");
    bool headerOK = fread((void *)HW_ROM_HEADER_BUF, 1, 0x160, header) == 0x160;
    fclose(header);
    if (!headerOK) Vitanum_Fatal("Truncated game header");

    SIM_config_type *config = SIM_GetConfigPtr();
    memset(config, 0, sizeof(*config));
    config->internalResolutionScale = 1;
    config->vsyncEnabled = TRUE;
    config->frameRateMode = SIM_CONFIG_FRAME_RATE_30;
    config->movementSpeed = 0; // Upstream setting zero means x1 (units = value + 2).
    config->battleSpeed = 0;
    config->cameraDistance = 1;
    config->monitor = 1;
    config->skipIntroMode = SIM_CONFIG_SKIP_INTRO_NONE;
    SIM_Config_LoadGameConfigFile(config);
    /* Vita uses a fixed 1x internal scale (2x vertical G3), 1x camera zoom, and 30Hz logic lock. */
    config->internalResolutionScale = 1;
    config->frameRateMode = SIM_CONFIG_FRAME_RATE_30;
    config->cameraDistance = 1;
    config->monitor = 1;
    config->macAddr[0] = 0x02; // Local identifier; no physical or network MAC is read.
    config->macAddr[5] = 1;
    const u16 nickname[] = {'P', 'l', 'a', 'y', 'e', 'r', 0};
    memcpy(config->osNvramConfig.ncd.owner.nickname.str, nickname, sizeof(nickname));
    config->osNvramConfig.ncd.owner.nickname.length = 6;
    config->osNvramConfig.ncd.option.language = 1;
    config->osNvramConfig.ncd.option.input_nickname = TRUE;
    config->osNvramConfig.ncd.option.input_favoriteColor = TRUE;
    config->osNvramConfig.ncd.option.input_language = TRUE;
    config->osNvramConfig.ncd.option.input_tp = TRUE;
    config->osNvramConfig.ncd.option.input_rtc = TRUE;
    SIM_Config_SetOSNVRAMConfig(config);

    for (unsigned int size = 0; size < 16; ++size)
        for (unsigned int position = 0; position < 256; ++position)
            s_mosaicTable[size][position] = position % (size + 1);
    SIM_pxiInit();
    SND_ExChannelInit();
    SND_SeqInit();
    if (!SDL_CreateThread(SIM_procPxiThread, "PXI", nullptr)
        || !SDL_CreateThread(SIM_procPxi7to9Thread, "PXI7to9", nullptr)) {
        Vitanum_Fatal("Unable to start game system workers");
    }
    WM_sp_SIM_init();
    SIM_Net_Init(); // Disconnected state only; no socket, server, or network worker is started.
    SIM_RenderInit(nullptr);
    fprintf(stderr, "[boot] renderInit=%.1fms\n", (SDL_GetPerformanceCounter() - tBoot0) * tInv);
    GameSpeed_SetFixed30Hz(TRUE);
    FILE *profileFlag = fopen("verbose-profile.enabled", "rb");
    if (profileFlag) {
        fclose(profileFlag);
        setenv("LIBNTR_PERF_LOG", "1", 1);
    }
    Vitanum_Log("timing: 30 game updates/s, 60 VBlanks/s, normal movement and battles");
    Vitanum_Log("entering original NitroMain");
    NitroMain();
    Vitanum_Fatal("The original game main loop returned unexpectedly");
    return EXIT_FAILURE;
}
