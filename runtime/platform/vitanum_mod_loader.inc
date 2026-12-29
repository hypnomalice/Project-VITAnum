/* ============================================================================
 * Project VITAnum — Data-Driven External Mod Loader (v1)
 *
 * Allows anyone to add custom NPCs, trainer battles, static wild encounters,
 * NARC asset overrides (maps, textures, sprites, palettes), OGG Vorbis BGM,
 * weather/warps, and string overrides simply by dropping a folder with INI
 * manifests into `ux0:data/VITAnum/mods/<mod_name>/` (or `mods/<mod_name>/`).
 *
 * Pure C11, zero external parser dependencies, zero hardcoded third-party IP.
 * Included by custom_encounters.c after CustomOpenMsg / PopulateCompetitiveMon.
 * ============================================================================ */

#include "vitanum_mod_loader.h"

#ifdef __vita__
#include <psp2/io/dirent.h>
#include <psp2/io/stat.h>
#else
#include <dirent.h>
#endif
#include <ctype.h>

#define VMOD_MAX_MODS          16
#define VMOD_MAX_FLAGS         128
#define VMOD_MAX_BLOBS         128
#define VMOD_MAX_NARC_OVR      128
#define VMOD_MAX_MAP_CFG       48
#define VMOD_MAX_WARPS         48
#define VMOD_MAX_STRINGS       128
#define VMOD_MAX_NPCS          64
#define VMOD_MAX_TRAINERS      32
#define VMOD_MAX_WILDS         32
#define VMOD_MAX_LINES         8
#define VMOD_MAX_LINE_LEN      160
#define VMOD_PATH_LEN          256

typedef struct {
    char id[48];
    char name[64];
    char author[64];
    char version[24];
    char description[96];
    char rootDir[VMOD_PATH_LEN];
    int enabled;
    int npcCount;
    int trainerCount;
    int wildCount;
    int narcCount;
    int bgmCount;
} VModPack;

typedef struct {
    char id[48];
    int enabled;
} VModConfigEntry;

typedef struct {
    char name[48];
    int value;
} VModFlag;

typedef struct {
    char path[VMOD_PATH_LEN];
    u8 *data;
    u32 size;
    int status; /* 0=unused, 1=loaded, -1=missing */
} VModBlob;

typedef struct {
    int narcID;
    int memberIndex;
    int mapFilter; /* -1 = global, >=0 = only active on this mapHeaderID */
    char filePath[VMOD_PATH_LEN];
} VModNarcOverride;

typedef struct {
    int mapHeaderID;
    int weather;    /* -1 = unchanged */
    u16 bgmSeqID;   /* 0 = unchanged */
    int bgmSeamless;
    char label[48];
} VModMapConfig;

typedef struct {
    int srcMap;
    int srcX;
    int srcZ;
    int destMap;
    int destWarpID;
    int destX;
    int destZ;
    int destDir;
    char requireFlag[48];
    char hideIfFlag[48];
} VModWarp;

typedef struct {
    int narcID;
    u32 bankID;
    u32 entryID;
    char text[VMOD_MAX_LINE_LEN];
} VModStringOverride;

typedef struct {
    int mapHeaderID;
    int x;
    int z;
    int dir;
    int gfxID;      /* 0 = auto-assign donor when mmodelPath is set, else OBJ_EVENT_GFX_* */
    char mmodelPath[VMOD_PATH_LEN];
    char requireFlag[48];
    char hideIfFlag[48];
    char setFlag[48];
    int giveItem;
    int giveItemCount;
    int warpMap;    /* -1 = no warp */
    int warpX;
    int warpZ;
    int warpDir;
    char confirmText[VMOD_MAX_LINE_LEN];
    char lines[VMOD_MAX_LINES][VMOD_MAX_LINE_LEN];
    int lineCount;
    char postLines[4][VMOD_MAX_LINE_LEN];
    int postLineCount;
} VModNpc;

typedef struct {
    u16 species;
    u8 level;
    u8 nature;
    u16 ability;
    u16 item;
    u8 evs[6];
    u16 moves[4];
    char nickname[16];
} VModMonSpec;

typedef struct {
    int mapHeaderID;
    int x;
    int z;
    int dir;
    int gfxID;
    char mmodelPath[VMOD_PATH_LEN];
    char className[32];
    char trainerName[32];
    int isDoubles;
    int battleBg;
    int battleTerrain;
    u16 battleBgmSeqID;
    u32 pidSeed;
    char trTilesPath[VMOD_PATH_LEN];
    char trPalPath[VMOD_PATH_LEN];
    char trScanPath[VMOD_PATH_LEN];
    char trCellsPath[VMOD_PATH_LEN];
    char mugTilesPath[VMOD_PATH_LEN];
    char mugPalPath[VMOD_PATH_LEN];
    char bannerPalPath[VMOD_PATH_LEN];
    char requireFlag[48];
    char hideIfFlag[48];
    char setFlag[48];
    int rewardItem;
    int rewardItemCount;
    VModMonSpec party[6];
    int partyCount;
    char preLines[VMOD_MAX_LINES][VMOD_MAX_LINE_LEN];
    int preLineCount;
    char rematchLines[4][VMOD_MAX_LINE_LEN];
    int rematchLineCount;
    char winLines[VMOD_MAX_LINES][VMOD_MAX_LINE_LEN];
    int winLineCount;
    char rematchWinLines[4][VMOD_MAX_LINE_LEN];
    int rematchWinLineCount;
    char lastMonMsg[VMOD_MAX_LINE_LEN];
    char defeatMsg[VMOD_MAX_LINE_LEN];
} VModTrainer;

typedef struct {
    int mapHeaderID;
    int x;
    int z;
    int dir;
    int gfxID;
    char mmodelPath[VMOD_PATH_LEN];
    u16 species;
    u8 level;
    u8 form;
    int shiny;
    int fateful;
    int battleBg;
    int battleTerrain;
    u16 battleBgmSeqID;
    u16 moves[4];
    char requireFlag[48];
    char hideIfFlag[48];
    char setFlagOnCatch[48];
    char setFlagOnDefeat[48];
    char preLines[4][VMOD_MAX_LINE_LEN];
    int preLineCount;
} VModWild;

typedef struct {
    int donorMember; /* MMODEL_CYNTHIA_NSBTX, MMODEL_SOCIALITE_NSBTX, MMODEL_LADY_NSBTX */
    char path[VMOD_PATH_LEN];
} VModActiveMModel;

static int                sVModInit = 0;
static VModPack           sVMods[VMOD_MAX_MODS];
static int                sVModCount = 0;
static int                sVModActiveCount = 0;
static VModConfigEntry    sVModConfig[VMOD_MAX_MODS * 2];
static int                sVModConfigCount = 0;
static char               sVModConfigFile[VMOD_PATH_LEN];
static VModFlag           sVModFlags[VMOD_MAX_FLAGS];
static int                sVModFlagCount = 0;
static char               sVModFlagsFile[VMOD_PATH_LEN];
static VModBlob           sVModBlobs[VMOD_MAX_BLOBS];
static VModNarcOverride   sVModNarcs[VMOD_MAX_NARC_OVR];
static int                sVModNarcCount = 0;
static VModMapConfig      sVModMaps[VMOD_MAX_MAP_CFG];
static int                sVModMapCount = 0;
static VModWarp           sVModWarps[VMOD_MAX_WARPS];
static int                sVModWarpCount = 0;
static VModStringOverride sVModStrings[VMOD_MAX_STRINGS];
static int                sVModStringCount = 0;
static VModNpc            sVModNpcs[VMOD_MAX_NPCS];
static int                sVModNpcCount = 0;
static VModTrainer        sVModTrainers[VMOD_MAX_TRAINERS];
static int                sVModTrainerCount = 0;
static VModWild           sVModWilds[VMOD_MAX_WILDS];
static int                sVModWildCount = 0;

/* Runtime active state on current map / active mod trainer battle */
static int                sVModCurMapHeader = -1;
static VModActiveMModel   sVModCurMModels[3];
static int                sVModCurMModelCount = 0;
static int                sVModActiveTrainerIdx = -1;
static ObjectEvent        sVModCombinedObjects[96];
static WarpEvent          sVModCombinedWarps[48];

/* ---- String & INI Parsing Helpers ---- */
static void VMod_Trim(char *s)
{
    if (!s) return;
    char *p = s;
    while (*p && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' || s[n - 1] == '\n')) {
        s[--n] = '\0';
    }
}

static int VMod_StrEqI(const char *a, const char *b)
{
    if (!a || !b) return 0;
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        a++; b++;
    }
    return *a == '\0' && *b == '\0';
}

static void VMod_UnescapeText(const char *src, char *dst, size_t dstSize)
{
    if (!dst || dstSize == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    size_t out = 0;
    for (size_t i = 0; src[i] && out + 1 < dstSize; ++i) {
        if (src[i] == '\\' && src[i + 1] == 'n') {
            dst[out++] = '\n';
            i++;
        } else if (src[i] == '\\' && src[i + 1] == '\\') {
            dst[out++] = '\\';
            i++;
        } else {
            dst[out++] = src[i];
        }
    }
    dst[out] = '\0';
}

static int VMod_ParseInt(const char *val, int defVal)
{
    if (!val || !val[0]) return defVal;
    char *end = NULL;
    long v = strtol(val, &end, 0);
    return (end != val) ? (int)v : defVal;
}

static int VMod_ParseDir(const char *val, int defVal)
{
    if (!val || !val[0]) return defVal;
    if (VMod_StrEqI(val, "up") || VMod_StrEqI(val, "north"))   return DIR_NORTH;
    if (VMod_StrEqI(val, "down") || VMod_StrEqI(val, "south")) return DIR_SOUTH;
    if (VMod_StrEqI(val, "left") || VMod_StrEqI(val, "west"))  return DIR_WEST;
    if (VMod_StrEqI(val, "right") || VMod_StrEqI(val, "east")) return DIR_EAST;
    return VMod_ParseInt(val, defVal);
}

static void VMod_JoinPath(const char *modRoot, const char *rel, char *out, size_t outSize)
{
    if (!rel || !rel[0]) { out[0] = '\0'; return; }
    if (strstr(rel, ":/") || strstr(rel, ":") || rel[0] == '/') {
        snprintf(out, outSize, "%s", rel);
    } else {
        snprintf(out, outSize, "%s/%s", modRoot, rel);
    }
}

typedef void (*VModIniCallback)(const char *section, const char *key, const char *val, void *ctx);

static int VMod_ParseIniFile(const char *path, VModIniCallback cb, void *ctx)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    char line[512];
    char section[64] = "";
    while (fgets(line, sizeof(line), f)) {
        VMod_Trim(line);
        if (!line[0] || line[0] == '#' || line[0] == ';') continue;
        if (line[0] == '[') {
            char *end = strchr(line, ']');
            if (end) {
                *end = '\0';
                snprintf(section, sizeof(section), "%s", line + 1);
                VMod_Trim(section);
                cb(section, "__section__", "", ctx);
            }
            continue;
        }
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *k = line;
        char *v = eq + 1;
        VMod_Trim(k);
        VMod_Trim(v);
        if (k[0]) cb(section, k, v, ctx);
    }
    fclose(f);
    return 1;
}

/* ---- Persistent Mod Flag Store ---- */
static void VMod_LoadFlags(void)
{
    sVModFlagCount = 0;
#ifdef __vita__
    snprintf(sVModFlagsFile, sizeof(sVModFlagsFile), "ux0:data/VITAnum/mods_flags.ini");
#else
    snprintf(sVModFlagsFile, sizeof(sVModFlagsFile), "mods_flags.ini");
#endif
    FILE *f = fopen(sVModFlagsFile, "rb");
    if (!f) return;
    char line[128];
    while (fgets(line, sizeof(line), f)) {
        VMod_Trim(line);
        if (!line[0] || line[0] == '#' || line[0] == '[') continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *k = line;
        char *v = eq + 1;
        VMod_Trim(k);
        VMod_Trim(v);
        if (k[0] && sVModFlagCount < VMOD_MAX_FLAGS) {
            snprintf(sVModFlags[sVModFlagCount].name, sizeof(sVModFlags[0].name), "%s", k);
            sVModFlags[sVModFlagCount].value = VMod_ParseInt(v, 0) ? 1 : 0;
            sVModFlagCount++;
        }
    }
    fclose(f);
}

static void VMod_SaveFlags(void)
{
    if (!sVModFlagsFile[0]) return;
    FILE *f = fopen(sVModFlagsFile, "wb");
    if (!f) return;
    fprintf(f, "[flags]\n");
    for (int i = 0; i < sVModFlagCount; ++i) {
        fprintf(f, "%s = %d\n", sVModFlags[i].name, sVModFlags[i].value ? 1 : 0);
    }
    fclose(f);
}

int VitanumMod_GetFlag(const char *flagName)
{
    if (!flagName || !flagName[0]) return 0;
    for (int i = 0; i < sVModFlagCount; ++i) {
        if (VMod_StrEqI(sVModFlags[i].name, flagName)) return sVModFlags[i].value;
    }
    return 0;
}

void VitanumMod_SetFlag(const char *flagName, int value)
{
    if (!flagName || !flagName[0]) return;
    int v = value ? 1 : 0;
    for (int i = 0; i < sVModFlagCount; ++i) {
        if (VMod_StrEqI(sVModFlags[i].name, flagName)) {
            if (sVModFlags[i].value != v) {
                sVModFlags[i].value = v;
                VMod_SaveFlags();
            }
            return;
        }
    }
    if (sVModFlagCount < VMOD_MAX_FLAGS) {
        snprintf(sVModFlags[sVModFlagCount].name, sizeof(sVModFlags[0].name), "%s", flagName);
        sVModFlags[sVModFlagCount].value = v;
        sVModFlagCount++;
        VMod_SaveFlags();
    }
}

static int VMod_EvalCondition(SaveData *save, const char *cond)
{
    if (!cond || !cond[0]) return 1;
    if (strncmp(cond, "vanilla:", 8) == 0) {
        int fid = VMod_ParseInt(cond + 8, -1);
        VarsFlags *vf = save ? SaveData_GetVarsFlags(save) : NULL;
        return (vf && fid >= 0 && VarsFlags_CheckFlag(vf, (u16)fid)) ? 1 : 0;
    }
    if (VMod_StrEqI(cond, "hall_of_fame")) {
        VarsFlags *vf = save ? SaveData_GetVarsFlags(save) : NULL;
        return (vf && SystemFlag_CheckGameCompleted(vf)) ? 1 : 0;
    }
    if (strncmp(cond, "badges:", 7) == 0) {
        int need = VMod_ParseInt(cond + 7, 0);
        TrainerInfo *ti = save ? SaveData_GetTrainerInfo(save) : NULL;
        if (!ti) return 0;
        int have = 0;
        for (int b = 0; b < 8; ++b) {
            if (TrainerInfo_HasBadge(ti, b)) have++;
        }
        return (have >= need) ? 1 : 0;
    }
    return VitanumMod_GetFlag(cond);
}

static int VMod_ShouldSpawn(SaveData *save, const char *reqFlag, const char *hideFlag)
{
    if (reqFlag && reqFlag[0] && !VMod_EvalCondition(save, reqFlag)) return 0;
    if (hideFlag && hideFlag[0] && VMod_EvalCondition(save, hideFlag)) return 0;
    return 1;
}

/* ---- Dynamic Blob Cache ---- */
static int VMod_LoadBlob(const char *path, const u8 **outData, u32 *outSize)
{
    if (!path || !path[0]) return 0;
    for (int i = 0; i < VMOD_MAX_BLOBS; ++i) {
        if (sVModBlobs[i].status != 0 && strcmp(sVModBlobs[i].path, path) == 0) {
            if (sVModBlobs[i].status == 1 && sVModBlobs[i].data && sVModBlobs[i].size > 0) {
                *outData = sVModBlobs[i].data;
                *outSize = sVModBlobs[i].size;
                return 1;
            }
            return 0;
        }
    }
    int slot = -1;
    for (int i = 0; i < VMOD_MAX_BLOBS; ++i) {
        if (sVModBlobs[i].status == 0) { slot = i; break; }
    }
    if (slot < 0) return 0;
    VModBlob *b = &sVModBlobs[slot];
    snprintf(b->path, sizeof(b->path), "%s", path);
    b->status = -1;

    FILE *f = fopen(path, "rb");
    if (f && fseek(f, 0, SEEK_END) == 0) {
        long sz = ftell(f);
        if (sz > 0 && sz <= 1024 * 1024 && fseek(f, 0, SEEK_SET) == 0) {
            u8 *buf = (u8 *)malloc((size_t)sz);
            if (buf && fread(buf, 1, (size_t)sz, f) == (size_t)sz) {
                b->data = buf;
                b->size = (u32)sz;
                b->status = 1;
                fprintf(stderr, "[vmod] loaded blob %s (%u B)\n", path, (unsigned)b->size);
            } else {
                free(buf);
            }
        }
    }
    if (f) fclose(f);
    if (b->status == 1) {
        *outData = b->data;
        *outSize = b->size;
        return 1;
    }
    return 0;
}

/* ---- INI Section Loaders ---- */
typedef struct {
    const char *modRoot;
    int curIdx;
} VModLoadCtx;

static void VMod_OnModIni(const char *sec, const char *k, const char *v, void *ctx)
{
    (void)sec;
    VModPack *p = (VModPack *)ctx;
    if (VMod_StrEqI(k, "name"))             snprintf(p->name, sizeof(p->name), "%s", v);
    else if (VMod_StrEqI(k, "author"))      snprintf(p->author, sizeof(p->author), "%s", v);
    else if (VMod_StrEqI(k, "version"))     snprintf(p->version, sizeof(p->version), "%s", v);
    else if (VMod_StrEqI(k, "description")) snprintf(p->description, sizeof(p->description), "%s", v);
    else if (VMod_StrEqI(k, "enabled"))     p->enabled = VMod_ParseInt(v, 1) ? 1 : 0;
}

/* ---- Persistent Mod Enable/Disable Config (mods_config.ini) ---- */
static void VMod_LoadConfig(void)
{
    sVModConfigCount = 0;
#ifdef __vita__
    snprintf(sVModConfigFile, sizeof(sVModConfigFile), "ux0:data/VITAnum/mods_config.ini");
#else
    snprintf(sVModConfigFile, sizeof(sVModConfigFile), "mods_config.ini");
#endif
    FILE *f = fopen(sVModConfigFile, "rb");
    if (!f) return;
    char line[128];
    while (fgets(line, sizeof(line), f)) {
        VMod_Trim(line);
        if (!line[0] || line[0] == '#' || line[0] == ';' || line[0] == '[') continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *k = line;
        char *v = eq + 1;
        VMod_Trim(k);
        VMod_Trim(v);
        if (k[0] && sVModConfigCount < (int)(sizeof(sVModConfig) / sizeof(sVModConfig[0]))) {
            snprintf(sVModConfig[sVModConfigCount].id, sizeof(sVModConfig[0].id), "%s", k);
            sVModConfig[sVModConfigCount].enabled = VMod_ParseInt(v, 1) ? 1 : 0;
            sVModConfigCount++;
        }
    }
    fclose(f);
}

static int VMod_LookupConfigOverride(const char *modId, int *outEnabled)
{
    if (!modId || !modId[0]) return 0;
    for (int i = 0; i < sVModConfigCount; ++i) {
        if (VMod_StrEqI(sVModConfig[i].id, modId)) {
            if (outEnabled) *outEnabled = sVModConfig[i].enabled ? 1 : 0;
            return 1;
        }
    }
    return 0;
}

static int VMod_SaveConfig(void)
{
    if (!sVModConfigFile[0]) {
#ifdef __vita__
        snprintf(sVModConfigFile, sizeof(sVModConfigFile), "ux0:data/VITAnum/mods_config.ini");
#else
        snprintf(sVModConfigFile, sizeof(sVModConfigFile), "mods_config.ini");
#endif
    }
    FILE *f = fopen(sVModConfigFile, "wb");
    if (!f) return 0;
    fprintf(f, "[enabled]\n");
    for (int i = 0; i < sVModCount; ++i) {
        fprintf(f, "%s = %d\n", sVMods[i].id, sVMods[i].enabled ? 1 : 0);
    }
    /* Preserve toggles for any temporarily absent packs in mods_config.ini. */
    for (int c = 0; c < sVModConfigCount; ++c) {
        int found = 0;
        for (int i = 0; i < sVModCount; ++i) {
            if (VMod_StrEqI(sVMods[i].id, sVModConfig[c].id)) { found = 1; break; }
        }
        if (!found) {
            fprintf(f, "%s = %d\n", sVModConfig[c].id, sVModConfig[c].enabled ? 1 : 0);
        }
    }
    fclose(f);
    return 1;
}

static void VMod_OnNarcIni(const char *sec, const char *k, const char *v, void *ctx)
{
    (void)sec;
    VModLoadCtx *c = (VModLoadCtx *)ctx;
    if (strcmp(k, "__section__") == 0) {
        if (sVModNarcCount < VMOD_MAX_NARC_OVR) {
            c->curIdx = sVModNarcCount++;
            memset(&sVModNarcs[c->curIdx], 0, sizeof(VModNarcOverride));
            sVModNarcs[c->curIdx].narcID = -1;
            sVModNarcs[c->curIdx].memberIndex = -1;
            sVModNarcs[c->curIdx].mapFilter = -1;
        } else {
            c->curIdx = -1;
        }
        return;
    }
    if (c->curIdx < 0) return;
    VModNarcOverride *o = &sVModNarcs[c->curIdx];
    if (VMod_StrEqI(k, "narc"))        o->narcID = VMod_ParseInt(v, -1);
    else if (VMod_StrEqI(k, "member")) o->memberIndex = VMod_ParseInt(v, -1);
    else if (VMod_StrEqI(k, "map"))    o->mapFilter = VMod_ParseInt(v, -1);
    else if (VMod_StrEqI(k, "file"))   VMod_JoinPath(c->modRoot, v, o->filePath, sizeof(o->filePath));
}

typedef struct {
    const char *modRoot;
    int seq;
    int map;
    int seamless;
    char file[VMOD_PATH_LEN];
} VModBgmCtx;

static void VMod_FlushBgm(VModBgmCtx *b)
{
    if (!b->file[0]) return;
    if (b->seq >= 0 && b->seq < 4096) {
        Vitanum_CustomBGM_RegisterSeqOverride((u16)b->seq, b->file);
    }
    if (b->map >= 0) {
        u16 dynId = Vitanum_CustomBGM_RegisterTrackPath(b->file);
        if (dynId != 0) {
            int idx = -1;
            for (int i = 0; i < sVModMapCount; ++i) {
                if (sVModMaps[i].mapHeaderID == b->map) { idx = i; break; }
            }
            if (idx < 0 && sVModMapCount < VMOD_MAX_MAP_CFG) {
                idx = sVModMapCount++;
                memset(&sVModMaps[idx], 0, sizeof(VModMapConfig));
                sVModMaps[idx].mapHeaderID = b->map;
                sVModMaps[idx].weather = -1;
            }
            if (idx >= 0) {
                sVModMaps[idx].bgmSeqID = dynId;
                sVModMaps[idx].bgmSeamless = b->seamless;
            }
        }
    }
    b->seq = -1; b->map = -1; b->seamless = 0; b->file[0] = '\0';
}

static void VMod_OnBgmIni(const char *sec, const char *k, const char *v, void *ctx)
{
    (void)sec;
    VModBgmCtx *b = (VModBgmCtx *)ctx;
    if (strcmp(k, "__section__") == 0) {
        VMod_FlushBgm(b);
        return;
    }
    if (VMod_StrEqI(k, "seq"))           b->seq = VMod_ParseInt(v, -1);
    else if (VMod_StrEqI(k, "map"))      b->map = VMod_ParseInt(v, -1);
    else if (VMod_StrEqI(k, "seamless")) b->seamless = VMod_ParseInt(v, 0) ? 1 : 0;
    else if (VMod_StrEqI(k, "file"))     VMod_JoinPath(b->modRoot, v, b->file, sizeof(b->file));
}

typedef struct {
    const char *modRoot;
    int isWarp;
    int curIdx;
} VModMapsCtx;

static void VMod_OnMapsIni(const char *sec, const char *k, const char *v, void *ctx)
{
    VModMapsCtx *c = (VModMapsCtx *)ctx;
    if (strcmp(k, "__section__") == 0) {
        c->isWarp = (strncmp(sec, "warp", 4) == 0 || strncmp(sec, "WARP", 4) == 0) ? 1 : 0;
        if (c->isWarp) {
            if (sVModWarpCount < VMOD_MAX_WARPS) {
                c->curIdx = sVModWarpCount++;
                memset(&sVModWarps[c->curIdx], 0, sizeof(VModWarp));
                sVModWarps[c->curIdx].srcMap = -1;
                sVModWarps[c->curIdx].destMap = -1;
                sVModWarps[c->curIdx].destWarpID = 0;
                sVModWarps[c->curIdx].destDir = DIR_SOUTH;
            } else c->curIdx = -1;
        } else {
            if (sVModMapCount < VMOD_MAX_MAP_CFG) {
                c->curIdx = sVModMapCount++;
                memset(&sVModMaps[c->curIdx], 0, sizeof(VModMapConfig));
                sVModMaps[c->curIdx].mapHeaderID = -1;
                sVModMaps[c->curIdx].weather = -1;
            } else c->curIdx = -1;
        }
        return;
    }
    if (c->curIdx < 0) return;
    if (c->isWarp) {
        VModWarp *w = &sVModWarps[c->curIdx];
        if (VMod_StrEqI(k, "src_map"))           w->srcMap = VMod_ParseInt(v, -1);
        else if (VMod_StrEqI(k, "src_x"))        w->srcX = VMod_ParseInt(v, 0);
        else if (VMod_StrEqI(k, "src_z"))        w->srcZ = VMod_ParseInt(v, 0);
        else if (VMod_StrEqI(k, "dest_map"))     w->destMap = VMod_ParseInt(v, -1);
        else if (VMod_StrEqI(k, "dest_warp"))    w->destWarpID = VMod_ParseInt(v, 0);
        else if (VMod_StrEqI(k, "dest_x"))       w->destX = VMod_ParseInt(v, 0);
        else if (VMod_StrEqI(k, "dest_z"))       w->destZ = VMod_ParseInt(v, 0);
        else if (VMod_StrEqI(k, "dest_dir"))     w->destDir = VMod_ParseDir(v, DIR_SOUTH);
        else if (VMod_StrEqI(k, "require_flag")) snprintf(w->requireFlag, sizeof(w->requireFlag), "%s", v);
        else if (VMod_StrEqI(k, "hide_if_flag")) snprintf(w->hideIfFlag, sizeof(w->hideIfFlag), "%s", v);
    } else {
        VModMapConfig *m = &sVModMaps[c->curIdx];
        if (VMod_StrEqI(k, "map"))            m->mapHeaderID = VMod_ParseInt(v, -1);
        else if (VMod_StrEqI(k, "weather"))   m->weather = VMod_ParseInt(v, -1);
        else if (VMod_StrEqI(k, "label"))     snprintf(m->label, sizeof(m->label), "%s", v);
        else if (VMod_StrEqI(k, "seamless"))  m->bgmSeamless = VMod_ParseInt(v, 0) ? 1 : 0;
        else if (VMod_StrEqI(k, "bgm")) {
            char p[VMOD_PATH_LEN];
            VMod_JoinPath(c->modRoot, v, p, sizeof(p));
            m->bgmSeqID = Vitanum_CustomBGM_RegisterTrackPath(p);
        }
    }
}

static void VMod_OnStringsIni(const char *sec, const char *k, const char *v, void *ctx)
{
    (void)sec;
    VModLoadCtx *c = (VModLoadCtx *)ctx;
    if (strcmp(k, "__section__") == 0) {
        if (sVModStringCount < VMOD_MAX_STRINGS) {
            c->curIdx = sVModStringCount++;
            memset(&sVModStrings[c->curIdx], 0, sizeof(VModStringOverride));
            sVModStrings[c->curIdx].narcID = NARC_INDEX_MSGDATA__PL_MSG;
        } else c->curIdx = -1;
        return;
    }
    if (c->curIdx < 0) return;
    VModStringOverride *s = &sVModStrings[c->curIdx];
    if (VMod_StrEqI(k, "narc"))        s->narcID = VMod_ParseInt(v, NARC_INDEX_MSGDATA__PL_MSG);
    else if (VMod_StrEqI(k, "bank"))   s->bankID = (u32)VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "entry"))  s->entryID = (u32)VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "text"))   VMod_UnescapeText(v, s->text, sizeof(s->text));
}

static void VMod_OnNpcsIni(const char *sec, const char *k, const char *v, void *ctx)
{
    (void)sec;
    VModLoadCtx *c = (VModLoadCtx *)ctx;
    if (strcmp(k, "__section__") == 0) {
        if (sVModNpcCount < VMOD_MAX_NPCS) {
            c->curIdx = sVModNpcCount++;
            memset(&sVModNpcs[c->curIdx], 0, sizeof(VModNpc));
            sVModNpcs[c->curIdx].mapHeaderID = -1;
            sVModNpcs[c->curIdx].dir = DIR_SOUTH;
            sVModNpcs[c->curIdx].warpMap = -1;
            sVModNpcs[c->curIdx].warpDir = DIR_SOUTH;
            sVModNpcs[c->curIdx].giveItemCount = 1;
        } else c->curIdx = -1;
        return;
    }
    if (c->curIdx < 0) return;
    VModNpc *n = &sVModNpcs[c->curIdx];
    if (VMod_StrEqI(k, "map"))                  n->mapHeaderID = VMod_ParseInt(v, -1);
    else if (VMod_StrEqI(k, "x"))               n->x = VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "z"))               n->z = VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "dir"))             n->dir = VMod_ParseDir(v, DIR_SOUTH);
    else if (VMod_StrEqI(k, "gfx"))             n->gfxID = VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "mmodel"))          VMod_JoinPath(c->modRoot, v, n->mmodelPath, sizeof(n->mmodelPath));
    else if (VMod_StrEqI(k, "require_flag"))    snprintf(n->requireFlag, sizeof(n->requireFlag), "%s", v);
    else if (VMod_StrEqI(k, "hide_if_flag"))    snprintf(n->hideIfFlag, sizeof(n->hideIfFlag), "%s", v);
    else if (VMod_StrEqI(k, "set_flag"))        snprintf(n->setFlag, sizeof(n->setFlag), "%s", v);
    else if (VMod_StrEqI(k, "give_item"))       n->giveItem = VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "give_item_count")) n->giveItemCount = VMod_ParseInt(v, 1);
    else if (VMod_StrEqI(k, "warp_map"))        n->warpMap = VMod_ParseInt(v, -1);
    else if (VMod_StrEqI(k, "warp_x"))          n->warpX = VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "warp_z"))          n->warpZ = VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "warp_dir"))        n->warpDir = VMod_ParseDir(v, DIR_SOUTH);
    else if (VMod_StrEqI(k, "confirm_text"))    VMod_UnescapeText(v, n->confirmText, sizeof(n->confirmText));
    else if (strncmp(k, "line", 4) == 0 && n->lineCount < VMOD_MAX_LINES) {
        VMod_UnescapeText(v, n->lines[n->lineCount++], VMOD_MAX_LINE_LEN);
    } else if (strncmp(k, "post_line", 9) == 0 && n->postLineCount < 4) {
        VMod_UnescapeText(v, n->postLines[n->postLineCount++], VMOD_MAX_LINE_LEN);
    }
}

/* Parse CSV mon spec:
 * species,level,nature,ability,item,hp_ev,atk_ev,def_ev,spe_ev,spa_ev,spd_ev,m1,m2,m3,m4[,nickname] */
static int VMod_ParseMonCsv(const char *csv, VModMonSpec *out)
{
    if (!csv || !out) return 0;
    memset(out, 0, sizeof(*out));
    char buf[256];
    snprintf(buf, sizeof(buf), "%s", csv);
    char *toks[16];
    int nt = 0;
    char *p = buf;
    while (nt < 16) {
        toks[nt++] = p;
        char *comma = strchr(p, ',');
        if (!comma) break;
        *comma = '\0';
        p = comma + 1;
    }
    if (nt < 2) return 0;
    for (int i = 0; i < nt; ++i) VMod_Trim(toks[i]);
    out->species = (u16)VMod_ParseInt(toks[0], 0);
    out->level   = (u8)VMod_ParseInt(toks[1], 50);
    if (out->species == 0) return 0;
    if (nt > 2)  out->nature  = (u8)(VMod_ParseInt(toks[2], 0) % 25);
    if (nt > 3)  out->ability = (u16)VMod_ParseInt(toks[3], 0);
    if (nt > 4)  out->item    = (u16)VMod_ParseInt(toks[4], 0);
    for (int e = 0; e < 6; ++e) {
        if (nt > 5 + e) out->evs[e] = (u8)VMod_ParseInt(toks[5 + e], 0);
    }
    for (int m = 0; m < 4; ++m) {
        if (nt > 11 + m) out->moves[m] = (u16)VMod_ParseInt(toks[11 + m], 0);
    }
    if (nt > 15 && toks[15][0]) {
        snprintf(out->nickname, sizeof(out->nickname), "%s", toks[15]);
    }
    return 1;
}

static void VMod_OnTrainersIni(const char *sec, const char *k, const char *v, void *ctx)
{
    (void)sec;
    VModLoadCtx *c = (VModLoadCtx *)ctx;
    if (strcmp(k, "__section__") == 0) {
        if (sVModTrainerCount < VMOD_MAX_TRAINERS) {
            c->curIdx = sVModTrainerCount++;
            VModTrainer *t = &sVModTrainers[c->curIdx];
            memset(t, 0, sizeof(*t));
            t->mapHeaderID = -1;
            t->dir = DIR_SOUTH;
            t->battleBg = BACKGROUND_PLAIN;
            t->battleTerrain = TERRAIN_PLAIN;
            t->battleBgmSeqID = BATTLE_TRAINER_sseq;
            t->pidSeed = 0x564D4F00u + (u32)c->curIdx * 0x101u;
            t->rewardItemCount = 1;
            snprintf(t->className, sizeof(t->className), "Trainer");
            snprintf(t->trainerName, sizeof(t->trainerName), "Challenger");
        } else c->curIdx = -1;
        return;
    }
    if (c->curIdx < 0) return;
    VModTrainer *t = &sVModTrainers[c->curIdx];
    if (VMod_StrEqI(k, "map"))                    t->mapHeaderID = VMod_ParseInt(v, -1);
    else if (VMod_StrEqI(k, "x"))                 t->x = VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "z"))                 t->z = VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "dir"))               t->dir = VMod_ParseDir(v, DIR_SOUTH);
    else if (VMod_StrEqI(k, "gfx"))               t->gfxID = VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "mmodel"))            VMod_JoinPath(c->modRoot, v, t->mmodelPath, sizeof(t->mmodelPath));
    else if (VMod_StrEqI(k, "class"))             snprintf(t->className, sizeof(t->className), "%s", v);
    else if (VMod_StrEqI(k, "name"))              snprintf(t->trainerName, sizeof(t->trainerName), "%s", v);
    else if (VMod_StrEqI(k, "doubles"))           t->isDoubles = VMod_ParseInt(v, 0) ? 1 : 0;
    else if (VMod_StrEqI(k, "bg"))                t->battleBg = VMod_ParseInt(v, BACKGROUND_PLAIN);
    else if (VMod_StrEqI(k, "terrain"))           t->battleTerrain = VMod_ParseInt(v, TERRAIN_PLAIN);
    else if (VMod_StrEqI(k, "bgm_seq"))           t->battleBgmSeqID = (u16)VMod_ParseInt(v, BATTLE_TRAINER_sseq);
    else if (VMod_StrEqI(k, "bgm")) {
        char p[VMOD_PATH_LEN];
        VMod_JoinPath(c->modRoot, v, p, sizeof(p));
        u16 id = Vitanum_CustomBGM_RegisterTrackPath(p);
        if (id != 0) t->battleBgmSeqID = id;
    }
    else if (VMod_StrEqI(k, "tr_tiles"))          VMod_JoinPath(c->modRoot, v, t->trTilesPath, sizeof(t->trTilesPath));
    else if (VMod_StrEqI(k, "tr_pal"))            VMod_JoinPath(c->modRoot, v, t->trPalPath, sizeof(t->trPalPath));
    else if (VMod_StrEqI(k, "tr_scan"))           VMod_JoinPath(c->modRoot, v, t->trScanPath, sizeof(t->trScanPath));
    else if (VMod_StrEqI(k, "tr_cells"))          VMod_JoinPath(c->modRoot, v, t->trCellsPath, sizeof(t->trCellsPath));
    else if (VMod_StrEqI(k, "mug_tiles"))         VMod_JoinPath(c->modRoot, v, t->mugTilesPath, sizeof(t->mugTilesPath));
    else if (VMod_StrEqI(k, "mug_pal"))           VMod_JoinPath(c->modRoot, v, t->mugPalPath, sizeof(t->mugPalPath));
    else if (VMod_StrEqI(k, "banner_pal"))        VMod_JoinPath(c->modRoot, v, t->bannerPalPath, sizeof(t->bannerPalPath));
    else if (VMod_StrEqI(k, "require_flag"))      snprintf(t->requireFlag, sizeof(t->requireFlag), "%s", v);
    else if (VMod_StrEqI(k, "hide_if_flag"))      snprintf(t->hideIfFlag, sizeof(t->hideIfFlag), "%s", v);
    else if (VMod_StrEqI(k, "set_flag"))          snprintf(t->setFlag, sizeof(t->setFlag), "%s", v);
    else if (VMod_StrEqI(k, "reward_item"))       t->rewardItem = VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "reward_item_count")) t->rewardItemCount = VMod_ParseInt(v, 1);
    else if (VMod_StrEqI(k, "last_mon_msg"))      VMod_UnescapeText(v, t->lastMonMsg, sizeof(t->lastMonMsg));
    else if (VMod_StrEqI(k, "defeat_msg"))        VMod_UnescapeText(v, t->defeatMsg, sizeof(t->defeatMsg));
    else if (strncmp(k, "mon", 3) == 0 && t->partyCount < 6) {
        if (VMod_ParseMonCsv(v, &t->party[t->partyCount])) t->partyCount++;
    } else if (strncmp(k, "pre", 3) == 0 && t->preLineCount < VMOD_MAX_LINES) {
        VMod_UnescapeText(v, t->preLines[t->preLineCount++], VMOD_MAX_LINE_LEN);
    } else if (strncmp(k, "rematch_win", 11) == 0 && t->rematchWinLineCount < 4) {
        VMod_UnescapeText(v, t->rematchWinLines[t->rematchWinLineCount++], VMOD_MAX_LINE_LEN);
    } else if (strncmp(k, "rematch", 7) == 0 && t->rematchLineCount < 4) {
        VMod_UnescapeText(v, t->rematchLines[t->rematchLineCount++], VMOD_MAX_LINE_LEN);
    } else if (strncmp(k, "win", 3) == 0 && t->winLineCount < VMOD_MAX_LINES) {
        VMod_UnescapeText(v, t->winLines[t->winLineCount++], VMOD_MAX_LINE_LEN);
    }
}

static void VMod_OnWildsIni(const char *sec, const char *k, const char *v, void *ctx)
{
    (void)sec;
    VModLoadCtx *c = (VModLoadCtx *)ctx;
    if (strcmp(k, "__section__") == 0) {
        if (sVModWildCount < VMOD_MAX_WILDS) {
            c->curIdx = sVModWildCount++;
            VModWild *w = &sVModWilds[c->curIdx];
            memset(w, 0, sizeof(*w));
            w->mapHeaderID = -1;
            w->dir = DIR_SOUTH;
            w->level = 50;
            w->battleBg = BACKGROUND_PLAIN;
            w->battleTerrain = TERRAIN_PLAIN;
            w->battleBgmSeqID = BATTLE_WILD_POKEMON_sseq;
        } else c->curIdx = -1;
        return;
    }
    if (c->curIdx < 0) return;
    VModWild *w = &sVModWilds[c->curIdx];
    if (VMod_StrEqI(k, "map"))                     w->mapHeaderID = VMod_ParseInt(v, -1);
    else if (VMod_StrEqI(k, "x"))                  w->x = VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "z"))                  w->z = VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "dir"))                w->dir = VMod_ParseDir(v, DIR_SOUTH);
    else if (VMod_StrEqI(k, "gfx"))                w->gfxID = VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "mmodel"))             VMod_JoinPath(c->modRoot, v, w->mmodelPath, sizeof(w->mmodelPath));
    else if (VMod_StrEqI(k, "species"))            w->species = (u16)VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "level"))              w->level = (u8)VMod_ParseInt(v, 50);
    else if (VMod_StrEqI(k, "form"))               w->form = (u8)VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "shiny"))              w->shiny = VMod_ParseInt(v, 0) ? 1 : 0;
    else if (VMod_StrEqI(k, "fateful"))            w->fateful = VMod_ParseInt(v, 0) ? 1 : 0;
    else if (VMod_StrEqI(k, "bg"))                 w->battleBg = VMod_ParseInt(v, BACKGROUND_PLAIN);
    else if (VMod_StrEqI(k, "terrain"))            w->battleTerrain = VMod_ParseInt(v, TERRAIN_PLAIN);
    else if (VMod_StrEqI(k, "bgm_seq"))            w->battleBgmSeqID = (u16)VMod_ParseInt(v, BATTLE_WILD_POKEMON_sseq);
    else if (VMod_StrEqI(k, "bgm")) {
        char p[VMOD_PATH_LEN];
        VMod_JoinPath(c->modRoot, v, p, sizeof(p));
        u16 id = Vitanum_CustomBGM_RegisterTrackPath(p);
        if (id != 0) w->battleBgmSeqID = id;
    }
    else if (VMod_StrEqI(k, "move1"))              w->moves[0] = (u16)VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "move2"))              w->moves[1] = (u16)VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "move3"))              w->moves[2] = (u16)VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "move4"))              w->moves[3] = (u16)VMod_ParseInt(v, 0);
    else if (VMod_StrEqI(k, "require_flag"))       snprintf(w->requireFlag, sizeof(w->requireFlag), "%s", v);
    else if (VMod_StrEqI(k, "hide_if_flag"))       snprintf(w->hideIfFlag, sizeof(w->hideIfFlag), "%s", v);
    else if (VMod_StrEqI(k, "set_flag_on_catch"))  snprintf(w->setFlagOnCatch, sizeof(w->setFlagOnCatch), "%s", v);
    else if (VMod_StrEqI(k, "set_flag_on_defeat")) snprintf(w->setFlagOnDefeat, sizeof(w->setFlagOnDefeat), "%s", v);
    else if (strncmp(k, "pre", 3) == 0 && w->preLineCount < 4) {
        VMod_UnescapeText(v, w->preLines[w->preLineCount++], VMOD_MAX_LINE_LEN);
    }
}

static void VMod_DiscoverModDir(const char *modRoot, const char *folderName)
{
    if (sVModCount >= VMOD_MAX_MODS) return;
    /* Deduplicate by folder id across fallback scan roots. */
    for (int i = 0; i < sVModCount; ++i) {
        if (VMod_StrEqI(sVMods[i].id, folderName)) return;
    }
    char iniPath[VMOD_PATH_LEN];
    snprintf(iniPath, sizeof(iniPath), "%s/mod.ini", modRoot);
    FILE *chk = fopen(iniPath, "rb");
    if (!chk) return;
    fclose(chk);

    VModPack *p = &sVMods[sVModCount++];
    memset(p, 0, sizeof(*p));
    snprintf(p->id, sizeof(p->id), "%s", folderName);
    snprintf(p->name, sizeof(p->name), "%s", folderName);
    snprintf(p->rootDir, sizeof(p->rootDir), "%s", modRoot);
    p->enabled = 1;
    VMod_ParseIniFile(iniPath, VMod_OnModIni, p);
    int cfgEnabled = 0;
    if (VMod_LookupConfigOverride(p->id, &cfgEnabled)) {
        p->enabled = cfgEnabled;
    }
}

static void VMod_MountDiscoveredPack(VModPack *p)
{
    if (!p || !p->enabled) return;
    const char *modRoot = p->rootDir;
    char iniPath[VMOD_PATH_LEN];

    const int narcBefore    = sVModNarcCount;
    const int mapBefore     = sVModMapCount;
    const int npcBefore     = sVModNpcCount;
    const int trainerBefore = sVModTrainerCount;
    const int wildBefore    = sVModWildCount;

    VModLoadCtx lctx = { modRoot, -1 };
    snprintf(iniPath, sizeof(iniPath), "%s/narc_overrides.ini", modRoot);
    VMod_ParseIniFile(iniPath, VMod_OnNarcIni, &lctx);

    VModBgmCtx bctx;
    memset(&bctx, 0, sizeof(bctx));
    bctx.modRoot = modRoot; bctx.seq = -1; bctx.map = -1;
    snprintf(iniPath, sizeof(iniPath), "%s/bgm.ini", modRoot);
    int hadBgmIni = VMod_ParseIniFile(iniPath, VMod_OnBgmIni, &bctx);
    if (hadBgmIni) VMod_FlushBgm(&bctx);

    VModMapsCtx mctx = { modRoot, 0, -1 };
    snprintf(iniPath, sizeof(iniPath), "%s/maps.ini", modRoot);
    VMod_ParseIniFile(iniPath, VMod_OnMapsIni, &mctx);

    lctx.curIdx = -1;
    snprintf(iniPath, sizeof(iniPath), "%s/strings.ini", modRoot);
    VMod_ParseIniFile(iniPath, VMod_OnStringsIni, &lctx);

    lctx.curIdx = -1;
    snprintf(iniPath, sizeof(iniPath), "%s/npcs.ini", modRoot);
    VMod_ParseIniFile(iniPath, VMod_OnNpcsIni, &lctx);

    lctx.curIdx = -1;
    snprintf(iniPath, sizeof(iniPath), "%s/trainers.ini", modRoot);
    VMod_ParseIniFile(iniPath, VMod_OnTrainersIni, &lctx);

    lctx.curIdx = -1;
    snprintf(iniPath, sizeof(iniPath), "%s/wild_encounters.ini", modRoot);
    VMod_ParseIniFile(iniPath, VMod_OnWildsIni, &lctx);

    p->narcCount    = sVModNarcCount - narcBefore;
    p->npcCount     = sVModNpcCount - npcBefore;
    p->trainerCount = sVModTrainerCount - trainerBefore;
    p->wildCount    = sVModWildCount - wildBefore;
    p->bgmCount     = (sVModMapCount - mapBefore) + (hadBgmIni ? 1 : 0);
    sVModActiveCount++;

    fprintf(stderr, "[vmod] mounted mod '%s' v%s by %s (%s)\n",
        p->name, p->version[0] ? p->version : "1.0",
        p->author[0] ? p->author : "unknown", modRoot);
}

static void VMod_SortDiscovered(void)
{
    for (int i = 1; i < sVModCount; ++i) {
        VModPack key = sVMods[i];
        int j = i - 1;
        while (j >= 0 && strcmp(sVMods[j].id, key.id) > 0) {
            sVMods[j + 1] = sVMods[j];
            j--;
        }
        sVMods[j + 1] = key;
    }
}

static void VMod_ScanBaseDir(const char *baseDir)
{
#ifdef __vita__
    SceUID dfd = sceIoDopen(baseDir);
    if (dfd < 0) return;
    SceIoDirent ent;
    while (sceIoDread(dfd, &ent) > 0) {
        if (ent.d_name[0] == '.') continue;
        if (SCE_S_ISDIR(ent.d_stat.st_mode)) {
            char sub[VMOD_PATH_LEN];
            snprintf(sub, sizeof(sub), "%s/%s", baseDir, ent.d_name);
            VMod_DiscoverModDir(sub, ent.d_name);
        }
    }
    sceIoDclose(dfd);
#else
    DIR *dir = opendir(baseDir);
    if (!dir) return;
    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        if (ent->d_name[0] == '.') continue;
        char sub[VMOD_PATH_LEN];
        snprintf(sub, sizeof(sub), "%s/%s", baseDir, ent->d_name);
        VMod_DiscoverModDir(sub, ent->d_name);
    }
    closedir(dir);
#endif
}

static void VMod_ClearAllRuntimeData(void)
{
    for (int i = 0; i < VMOD_MAX_BLOBS; ++i) {
        if (sVModBlobs[i].data) {
            free(sVModBlobs[i].data);
        }
        memset(&sVModBlobs[i], 0, sizeof(sVModBlobs[i]));
    }
    sVModCount = 0;
    sVModActiveCount = 0;
    sVModNarcCount = 0;
    sVModMapCount = 0;
    sVModWarpCount = 0;
    sVModStringCount = 0;
    sVModNpcCount = 0;
    sVModTrainerCount = 0;
    sVModWildCount = 0;
    sVModCurMapHeader = -1;
    sVModCurMModelCount = 0;
    sVModActiveTrainerIdx = -1;
    Vitanum_CustomBGM_ResetModTracks();
}

static void VMod_ScanAndMountAll(void)
{
#ifdef __vita__
    sceIoMkdir("ux0:data/VITAnum", 0777);
    sceIoMkdir("ux0:data/VITAnum/mods", 0777);
#endif
    VMod_LoadConfig();
#ifdef __vita__
    VMod_ScanBaseDir("ux0:data/VITAnum/mods");
#else
    VMod_ScanBaseDir("mods");
    VMod_ScanBaseDir("ux0:data/VITAnum/mods");
#endif
    VMod_SortDiscovered();
    for (int i = 0; i < sVModCount; ++i) {
        if (sVMods[i].enabled) {
            VMod_MountDiscoveredPack(&sVMods[i]);
        } else {
            fprintf(stderr, "[vmod] discovered disabled mod '%s' (%s)\n", sVMods[i].name, sVMods[i].id);
        }
    }
    fprintf(stderr, "[vmod] initialized: %d/%d mod(s) active, %d narc, %d maps, %d warps, %d strings, %d npcs, %d trainers, %d wilds\n",
        sVModActiveCount, sVModCount, sVModNarcCount, sVModMapCount, sVModWarpCount,
        sVModStringCount, sVModNpcCount, sVModTrainerCount, sVModWildCount);
}

void VitanumMod_Init(void)
{
    if (sVModInit) return;
    sVModInit = 1;
    VMod_LoadFlags();
    VMod_ScanAndMountAll();
}

void VitanumMod_Reload(void)
{
    sVModInit = 1;
    VMod_ClearAllRuntimeData();
    VMod_LoadFlags();
    VMod_ScanAndMountAll();
}

int VitanumMod_GetModCount(void)
{
    VitanumMod_Init();
    return sVModCount;
}

int VitanumMod_GetLoadedModCount(void)
{
    VitanumMod_Init();
    return sVModActiveCount;
}

int VitanumMod_GetModInfo(int index, VitanumModInfo *out)
{
    VitanumMod_Init();
    if (!out || index < 0 || index >= sVModCount) return 0;
    const VModPack *p = &sVMods[index];
    memset(out, 0, sizeof(*out));
    snprintf(out->id, sizeof(out->id), "%s", p->id);
    snprintf(out->name, sizeof(out->name), "%s", p->name);
    snprintf(out->author, sizeof(out->author), "%s", p->author);
    snprintf(out->version, sizeof(out->version), "%s", p->version);
    snprintf(out->description, sizeof(out->description), "%s", p->description);
    out->enabled      = p->enabled ? 1 : 0;
    out->npcCount     = p->npcCount;
    out->trainerCount = p->trainerCount;
    out->wildCount    = p->wildCount;
    out->narcCount    = p->narcCount;
    out->bgmCount     = p->bgmCount;
    return 1;
}

void VitanumMod_SetModEnabled(int index, int enabled)
{
    VitanumMod_Init();
    if (index < 0 || index >= sVModCount) return;
    sVMods[index].enabled = enabled ? 1 : 0;
}

int VitanumMod_SaveAndApplyConfig(void)
{
    VitanumMod_Init();
    if (!VMod_SaveConfig()) return 0;
    VitanumMod_Reload();
    return 1;
}

const char *VitanumMod_GetModsDirDisplay(void)
{
#ifdef __vita__
    return "ux0:data/VITAnum/mods/";
#else
    return "mods/";
#endif
}

/* ---- Runtime Hook Integration ---- */
static int VMod_AssignMapMModelDonor(const char *mmodelPath)
{
    static const int kDonorGfx[3] = {
        OBJ_EVENT_GFX_CYNTHIA,
        OBJ_EVENT_GFX_SOCIALITE,
        OBJ_EVENT_GFX_LADY,
    };
    static const int kDonorMember[3] = {
        MMODEL_CYNTHIA_NSBTX,
        MMODEL_SOCIALITE_NSBTX,
        MMODEL_LADY_NSBTX,
    };
    for (int i = 0; i < sVModCurMModelCount; ++i) {
        if (strcmp(sVModCurMModels[i].path, mmodelPath) == 0) {
            return kDonorGfx[i];
        }
    }
    if (sVModCurMModelCount < 3) {
        int idx = sVModCurMModelCount++;
        sVModCurMModels[idx].donorMember = kDonorMember[idx];
        snprintf(sVModCurMModels[idx].path, sizeof(sVModCurMModels[0].path), "%s", mmodelPath);
        return kDonorGfx[idx];
    }
    return OBJ_EVENT_GFX_CYNTHIA;
}

static int VMod_NarcOverride(int narcID, int memberIndex, const u8 **outData, u32 *outSize)
{
    VitanumMod_Init();
    if (sVModActiveCount == 0) return 0;

    /* 1. Active mod trainer battle graphics (5-frame sprite, mugshot, banner) */
    if (sVModActiveTrainerIdx >= 0 && sVModActiveTrainerIdx < sVModTrainerCount) {
        const VModTrainer *t = &sVModTrainers[sVModActiveTrainerIdx];
        if (narcID == NARC_INDEX_POKETOOL__TRGRA__TRFGRA) {
            if (memberIndex == TRFGRA_CYNTHIA_TILES && t->trTilesPath[0]) return VMod_LoadBlob(t->trTilesPath, outData, outSize);
            if (memberIndex == TRFGRA_CYNTHIA_PAL   && t->trPalPath[0])   return VMod_LoadBlob(t->trPalPath, outData, outSize);
            if (memberIndex == TRFGRA_CYNTHIA_SCAN  && t->trScanPath[0])  return VMod_LoadBlob(t->trScanPath, outData, outSize);
            if (memberIndex == TRFGRA_CYNTHIA_CELLS && t->trCellsPath[0]) return VMod_LoadBlob(t->trCellsPath, outData, outSize);
        } else if (narcID == NARC_INDEX_GRAPHIC__FIELD_ENCOUNTEFFECT) {
            if (memberIndex == ENCEFF_CYNTHIA_BANNER_PAL  && t->bannerPalPath[0]) return VMod_LoadBlob(t->bannerPalPath, outData, outSize);
            if (memberIndex == ENCEFF_CYNTHIA_MUGSHOT_PAL && t->mugPalPath[0])    return VMod_LoadBlob(t->mugPalPath, outData, outSize);
            if (memberIndex == ENCEFF_CYNTHIA_MUGSHOT_GFX && t->mugTilesPath[0])  return VMod_LoadBlob(t->mugTilesPath, outData, outSize);
        }
    }

    /* 2. Active map custom mmodel donors */
    if (narcID == NARC_INDEX_DATA__MMODEL__MMODEL) {
        for (int i = 0; i < sVModCurMModelCount; ++i) {
            if (memberIndex == sVModCurMModels[i].donorMember) {
                if (VMod_LoadBlob(sVModCurMModels[i].path, outData, outSize)) return 1;
            }
        }
    }

    /* 3. Explicit narc_overrides.ini entries (last loaded mod wins) */
    for (int i = sVModNarcCount - 1; i >= 0; --i) {
        const VModNarcOverride *o = &sVModNarcs[i];
        if (o->narcID == narcID && o->memberIndex == memberIndex) {
            if (o->mapFilter < 0 || o->mapFilter == sVModCurMapHeader) {
                if (VMod_LoadBlob(o->filePath, outData, outSize)) return 1;
            }
        }
    }
    return 0;
}

static u16 VMod_FieldBGM(int mapHeaderID)
{
    VitanumMod_Init();
    for (int i = sVModMapCount - 1; i >= 0; --i) {
        if (sVModMaps[i].mapHeaderID == mapHeaderID && sVModMaps[i].bgmSeqID != 0) {
            if (sVModMaps[i].bgmSeamless) Vitanum_CustomBGM_SetSeamless(sVModMaps[i].bgmSeqID);
            return sVModMaps[i].bgmSeqID;
        }
    }
    return 0;
}

static int VMod_WeatherOverride(int mapHeaderID, int weather)
{
    VitanumMod_Init();
    for (int i = sVModMapCount - 1; i >= 0; --i) {
        if (sVModMaps[i].mapHeaderID == mapHeaderID && sVModMaps[i].weather >= 0) {
            return sVModMaps[i].weather;
        }
    }
    return weather;
}

static const char *VMod_FindStringOverride(int narcID, u32 bankID, u32 entryID)
{
    VitanumMod_Init();
    for (int i = sVModStringCount - 1; i >= 0; --i) {
        if (sVModStrings[i].narcID == narcID
            && sVModStrings[i].bankID == bankID
            && sVModStrings[i].entryID == entryID) {
            return sVModStrings[i].text;
        }
    }
    return NULL;
}

static int VMod_HasActiveTrainer(void)
{
    return (sVModActiveTrainerIdx >= 0 && sVModActiveTrainerIdx < sVModTrainerCount) ? 1 : 0;
}

static int VMod_CurMapHeader(void)
{
    return sVModCurMapHeader;
}

#define VITANUM_MOD_METLOC_BASE 2950u

static u32 VMod_MapLabelTextID(int mapHeaderID)
{
    VitanumMod_Init();
    for (int i = sVModMapCount - 1; i >= 0; --i) {
        if (sVModMaps[i].mapHeaderID == mapHeaderID && sVModMaps[i].label[0]) {
            if (i < 40) return VITANUM_MOD_METLOC_BASE + (u32)i;
        }
    }
    return 0;
}

static const char *VMod_FindLocationName(u32 location)
{
    VitanumMod_Init();
    if (location >= VITANUM_MOD_METLOC_BASE && location < VITANUM_MOD_METLOC_BASE + (u32)sVModMapCount) {
        int idx = (int)(location - VITANUM_MOD_METLOC_BASE);
        if (idx >= 0 && idx < sVModMapCount && sVModMaps[idx].label[0]) {
            return sVModMaps[idx].label;
        }
    }
    return NULL;
}

static int VMod_BattleClassName(String *dst)
{
    if (sVModActiveTrainerIdx >= 0 && sVModActiveTrainerIdx < sVModTrainerCount && dst) {
        CopyAsciiToString(dst, sVModTrainers[sVModActiveTrainerIdx].className);
        return 1;
    }
    return 0;
}

static int VMod_BattleTrainerName(String *dst)
{
    if (sVModActiveTrainerIdx >= 0 && sVModActiveTrainerIdx < sVModTrainerCount && dst) {
        CopyAsciiToString(dst, sVModTrainers[sVModActiveTrainerIdx].trainerName);
        return 1;
    }
    return 0;
}

static int VMod_BattleHasMessage(int msgType)
{
    if (sVModActiveTrainerIdx < 0 || sVModActiveTrainerIdx >= sVModTrainerCount) return 0;
    const VModTrainer *t = &sVModTrainers[sVModActiveTrainerIdx];
    if (msgType == TRMSG_LAST_BATTLER && t->lastMonMsg[0]) return 1;
    if (msgType == TRMSG_DEFEAT && t->defeatMsg[0]) return 1;
    return 0;
}

static int VMod_BattleLoadMessage(int msgType, String *dst)
{
    if (sVModActiveTrainerIdx < 0 || sVModActiveTrainerIdx >= sVModTrainerCount || !dst) return 0;
    const VModTrainer *t = &sVModTrainers[sVModActiveTrainerIdx];
    if (msgType == TRMSG_LAST_BATTLER && t->lastMonMsg[0]) {
        CopyAsciiToString(dst, t->lastMonMsg);
        return 1;
    }
    if (msgType == TRMSG_DEFEAT && t->defeatMsg[0]) {
        CopyAsciiToString(dst, t->defeatMsg);
        return 1;
    }
    return 0;
}

/* ---- Map Entity & Warp Injection ---- */
static void VMod_InjectMapData(FieldSystem *f)
{
    VitanumMod_Init();
    if (!f || !f->location || !f->mapHeaderData) return;
    sVModCurMapHeader = f->location->mapHeaderID;
    sVModCurMModelCount = 0;
    sVModActiveTrainerIdx = -1;
    if (sVModCount == 0) return;

    MapHeaderData *d = f->mapHeaderData;
    const int header = sVModCurMapHeader;
    SaveData *save = f->saveData;

    /* Count mod objects to append */
    int addObjs = 0;
    for (int i = 0; i < sVModNpcCount; ++i)
        if (sVModNpcs[i].mapHeaderID == header && VMod_ShouldSpawn(save, sVModNpcs[i].requireFlag, sVModNpcs[i].hideIfFlag)) addObjs++;
    for (int i = 0; i < sVModTrainerCount; ++i)
        if (sVModTrainers[i].mapHeaderID == header && VMod_ShouldSpawn(save, sVModTrainers[i].requireFlag, sVModTrainers[i].hideIfFlag)) addObjs++;
    for (int i = 0; i < sVModWildCount; ++i)
        if (sVModWilds[i].mapHeaderID == header && VMod_ShouldSpawn(save, sVModWilds[i].requireFlag, sVModWilds[i].hideIfFlag)) addObjs++;

    if (addObjs > 0) {
        int baseCnt = (int)d->numObjectEvents;
        if (baseCnt > 64) baseCnt = 64;
        if (baseCnt > 0 && d->objectEvents) {
            memcpy(sVModCombinedObjects, d->objectEvents, (size_t)baseCnt * sizeof(ObjectEvent));
        }
        int cur = baseCnt;
        u16 nextLocal = VITANUM_MOD_LOCAL_ID_BASE;

        for (int i = 0; i < sVModNpcCount && cur < 96 && nextLocal <= VITANUM_MOD_LOCAL_ID_MAX; ++i) {
            const VModNpc *n = &sVModNpcs[i];
            if (n->mapHeaderID != header || !VMod_ShouldSpawn(save, n->requireFlag, n->hideIfFlag)) continue;
            ObjectEvent *o = &sVModCombinedObjects[cur++];
            memset(o, 0, sizeof(*o));
            o->localID = nextLocal++;
            o->graphicsID = (u16)(n->gfxID > 0 ? n->gfxID : (n->mmodelPath[0] ? VMod_AssignMapMModelDonor(n->mmodelPath) : OBJ_EVENT_GFX_YOUNGSTER));
            o->movementType = MOVEMENT_TYPE_NONE;
            o->dir = (u16)n->dir;
            o->script = (u16)(VITANUM_MOD_SCRIPT_NPC_BASE + i);
            o->x = (u16)n->x;
            o->z = (u16)n->z;
        }
        for (int i = 0; i < sVModTrainerCount && cur < 96 && nextLocal <= VITANUM_MOD_LOCAL_ID_MAX; ++i) {
            const VModTrainer *t = &sVModTrainers[i];
            if (t->mapHeaderID != header || !VMod_ShouldSpawn(save, t->requireFlag, t->hideIfFlag)) continue;
            ObjectEvent *o = &sVModCombinedObjects[cur++];
            memset(o, 0, sizeof(*o));
            o->localID = nextLocal++;
            o->graphicsID = (u16)(t->gfxID > 0 ? t->gfxID : (t->mmodelPath[0] ? VMod_AssignMapMModelDonor(t->mmodelPath) : OBJ_EVENT_GFX_CYNTHIA));
            o->movementType = MOVEMENT_TYPE_NONE;
            o->dir = (u16)t->dir;
            o->script = (u16)(VITANUM_MOD_SCRIPT_TRAINER_BASE + i);
            o->x = (u16)t->x;
            o->z = (u16)t->z;
        }
        for (int i = 0; i < sVModWildCount && cur < 96 && nextLocal <= VITANUM_MOD_LOCAL_ID_MAX; ++i) {
            const VModWild *w = &sVModWilds[i];
            if (w->mapHeaderID != header || !VMod_ShouldSpawn(save, w->requireFlag, w->hideIfFlag)) continue;
            ObjectEvent *o = &sVModCombinedObjects[cur++];
            memset(o, 0, sizeof(*o));
            o->localID = nextLocal++;
            o->graphicsID = (u16)(w->gfxID > 0 ? w->gfxID : (w->mmodelPath[0] ? VMod_AssignMapMModelDonor(w->mmodelPath) : OBJ_EVENT_GFX_LADY));
            o->movementType = MOVEMENT_TYPE_NONE;
            o->dir = (u16)w->dir;
            o->script = (u16)(VITANUM_MOD_SCRIPT_WILD_BASE + i);
            o->x = (u16)w->x;
            o->z = (u16)w->z;
        }
        d->localObjectEvents = sVModCombinedObjects;
        d->numLocalObjectEvents = (u32)cur;
        d->objectEvents = sVModCombinedObjects;
        d->numObjectEvents = (u32)cur;
        d->objectViewX = -1;
        d->objectViewZ = -1;
        d->objectViewRadius = -1;
    }

    /* Append custom warps on this map */
    int addWarps = 0;
    for (int i = 0; i < sVModWarpCount; ++i)
        if (sVModWarps[i].srcMap == header && VMod_ShouldSpawn(save, sVModWarps[i].requireFlag, sVModWarps[i].hideIfFlag)) addWarps++;
    if (addWarps > 0) {
        int baseW = (int)d->numWarpEvents;
        if (baseW > 32) baseW = 32;
        if (baseW > 0 && d->warpEvents) {
            memcpy(sVModCombinedWarps, d->warpEvents, (size_t)baseW * sizeof(WarpEvent));
        }
        int curW = baseW;
        for (int i = 0; i < sVModWarpCount && curW < 48; ++i) {
            const VModWarp *w = &sVModWarps[i];
            if (w->srcMap != header || !VMod_ShouldSpawn(save, w->requireFlag, w->hideIfFlag)) continue;
            WarpEvent *we = &sVModCombinedWarps[curW++];
            memset(we, 0, sizeof(*we));
            we->x = (u16)w->srcX;
            we->z = (u16)w->srcZ;
            we->destHeaderID = (u16)w->destMap;
            we->destWarpID = (u16)w->destWarpID;
        }
        d->warpEvents = sVModCombinedWarps;
        d->numWarpEvents = (u32)curW;
    }
}

/* ---- Generic Map Warp FieldTask for Mod NPCs ---- */
typedef struct {
    int state;
    enum MapHeaderID destMap;
    int destX;
    int destZ;
    int destDir;
    Location nextLoc;
} VModWarpEnv;

static BOOL FieldTask_VModMapWarp(FieldTask *task)
{
    VModWarpEnv *w = FieldTask_GetEnv(task);
    switch (w->state) {
    case 0:
        Sound_PlayEffect(SEQ_SE_DP_KAIDAN2_sseq);
        Location_Set(&w->nextLoc, w->destMap, WARP_ID_NONE, w->destX, w->destZ, w->destDir);
        FieldTransition_FadeOutAndFinishMap(task);
        w->state = 1;
        return FALSE;
    case 1:
        FieldTask_ChangeMapByLocation(task, &w->nextLoc);
        w->state = 2;
        return FALSE;
    case 2:
        FieldTransition_StartMapAndFadeIn(task);
        w->state = 3;
        return FALSE;
    default:
        Heap_Free(w);
        return TRUE;
    }
}

/* ---- Generic Interactive FieldTasks for Mod NPCs, Trainers, and Wild Encounters ---- */
static BOOL FieldTask_VModNpc(FieldTask *task)
{
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    CustomEncounterTaskEnv *env = FieldTask_GetEnv(task);
    if (env->auxFlags < 0 || env->auxFlags >= sVModNpcCount) {
        Heap_Free(env);
        return TRUE;
    }
    const VModNpc *n = &sVModNpcs[env->auxFlags];
    const int usePost = (n->setFlag[0] && VitanumMod_GetFlag(n->setFlag) && n->postLineCount > 0) ? 1 : 0;
    const int count = usePost ? n->postLineCount : n->lineCount;

    switch (env->state) {
    case 0:
        MapObjectMan_PauseAllMovement(f->mapObjMan);
        if (env->npcObj && f->playerAvatar) {
            ov5_021ECDFC(env->npcObj, OppositeDir(PlayerAvatar_GetFacingDir(f->playerAvatar)));
        }
        Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
        if (count > 0) {
            env->page = 0;
            CustomOpenMsg(env, f, usePost ? n->postLines[0] : n->lines[0]);
            env->state = 1;
        } else if (n->warpMap >= 0 && n->confirmText[0]) {
            CustomOpenMsg(env, f, n->confirmText);
            env->state = 4;
        } else {
            env->state = 3;
        }
        break;
    case 1:
        if (FieldMessage_FinishedPrinting(env->printerID)) env->state = 2;
        break;
    case 2:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < count) {
                CustomOpenMsg(env, f, usePost ? n->postLines[env->page] : n->lines[env->page]);
                env->state = 1;
            } else if (n->warpMap >= 0 && n->confirmText[0]) {
                CustomOpenMsg(env, f, n->confirmText);
                env->state = 4;
            } else {
                CustomCloseMsg(env);
                env->state = 3;
            }
        }
        break;
    case 3:
        if (!usePost && n->giveItem > 0 && f->saveData) {
            Bag *bag = SaveData_GetBag(f->saveData);
            if (bag) Bag_TryAddItem(bag, (u16)n->giveItem, (u16)(n->giveItemCount > 0 ? n->giveItemCount : 1), HEAP_ID_FIELD2);
        }
        if (n->setFlag[0]) VitanumMod_SetFlag(n->setFlag, 1);
        if (n->warpMap >= 0) {
            VModWarpEnv *we = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*we));
            if (we) {
                memset(we, 0, sizeof(*we));
                we->destMap = (enum MapHeaderID)n->warpMap;
                we->destX = n->warpX;
                we->destZ = n->warpZ;
                we->destDir = n->warpDir;
                Heap_Free(env);
                FieldTask_InitJump(task, FieldTask_VModMapWarp, we);
                return FALSE;
            }
        }
        MapObjectMan_UnpauseAllMovement(f->mapObjMan);
        Heap_Free(env);
        return TRUE;
    case 4:
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->yesNoMenu = CustomOpenYesNoMenu(f);
            env->state = 5;
        }
        break;
    case 5:
        switch (Menu_ProcessInputAndHandleExit(env->yesNoMenu, HEAP_ID_FIELD2)) {
        case MENU_YES:
            env->yesNoMenu = NULL;
            CustomCloseMsg(env);
            env->state = 3;
            break;
        case MENU_CANCEL:
            env->yesNoMenu = NULL;
            CustomCloseMsg(env);
            MapObjectMan_UnpauseAllMovement(f->mapObjMan);
            Heap_Free(env);
            return TRUE;
        default:
            break;
        }
        break;
    }
    return FALSE;
}

static FieldBattleDTO *VMod_BuildTrainerBattleDTO(FieldSystem *f, const VModTrainer *t)
{
    RadarChain_Clear(f->chain);
    const u32 btype = t->isDoubles ? BATTLE_TYPE_TRAINER_DOUBLES : BATTLE_TYPE_TRAINER;
    FieldBattleDTO *dto = FieldBattleDTO_New(HEAP_ID_FIELD2, btype);
    FieldBattleDTO_Init(dto, f);
    dto->background = t->battleBg;
    dto->terrain = t->battleTerrain;
    dto->trainerIDs[BATTLER_ENEMY_1] = TRAINER_CHAMPION_CYNTHIA;
    dto->trainerIDs[BATTLER_ENEMY_2] = 0;
    dto->trainerIDs[BATTLER_PLAYER_2] = 0;

    Trainer *tr = &dto->trainer[BATTLER_ENEMY_1];
    memset(tr, 0, sizeof(*tr));
    tr->header.monDataType = TRDATATYPE_WITH_MOVES_AND_ITEM;
    tr->header.trainerType = TRAINER_CLASS_CHAMPION_CYNTHIA;
    tr->header.sprite = TRAINER_CLASS_CHAMPION_CYNTHIA;
    tr->header.partySize = (u8)(t->partyCount > 0 ? t->partyCount : 1);
    tr->header.items[0] = ITEM_FULL_RESTORE;
    tr->header.items[1] = ITEM_FULL_RESTORE;
    tr->header.aiMask = AI_FLAG_BASIC | AI_FLAG_EVAL_ATTACK | AI_FLAG_EXPERT | (t->isDoubles ? AI_FLAG_TAG_STRATEGY : 0);
    tr->header.battleType = t->isDoubles ? BATTLE_TYPE_DOUBLES : BATTLE_TYPE_SINGLES;
    AsciiToCharCodes(t->trainerName, tr->name, TRAINER_NAME_LEN + 1);

    Party_InitWithCapacity(dto->parties[BATTLER_ENEMY_1], MAX_PARTY_SIZE);
    Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
    for (int i = 0; i < t->partyCount && i < 6; ++i) {
        CompetitiveMonSpec cs;
        cs.species = t->party[i].species;
        cs.level = t->party[i].level;
        cs.nature = t->party[i].nature;
        cs.ability = t->party[i].ability;
        cs.item = t->party[i].item;
        memcpy(cs.evs, t->party[i].evs, 6);
        memcpy(cs.moves, t->party[i].moves, sizeof(cs.moves));
        cs.nickname = t->party[i].nickname[0] ? t->party[i].nickname : NULL;
        PopulateCompetitiveMon(mon, &cs, t->pidSeed + (u32)i * 0x13579u);
        Party_AddPokemon(dto->parties[BATTLER_ENEMY_1], mon);
    }
    Heap_Free(mon);
    return dto;
}

static BOOL FieldTask_VModTrainer(FieldTask *task)
{
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    CustomEncounterTaskEnv *env = FieldTask_GetEnv(task);
    if (env->auxFlags < 0 || env->auxFlags >= sVModTrainerCount) {
        Heap_Free(env);
        return TRUE;
    }
    const VModTrainer *t = &sVModTrainers[env->auxFlags];
    const int preCount = (env->isRematch && t->rematchLineCount > 0) ? t->rematchLineCount : t->preLineCount;
    const int winCount = (env->isRematch && t->rematchWinLineCount > 0) ? t->rematchWinLineCount : t->winLineCount;

    switch (env->state) {
    case 0:
        MapObjectMan_PauseAllMovement(f->mapObjMan);
        env->isRematch = (t->setFlag[0] && VitanumMod_GetFlag(t->setFlag)) ? 1 : 0;
        if (env->npcObj && f->playerAvatar) {
            ov5_021ECDFC(env->npcObj, OppositeDir(PlayerAvatar_GetFacingDir(f->playerAvatar)));
        }
        Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
        if (t->isDoubles && CountAblePlayerMons(f->saveData) < 2) {
            CustomOpenMsg(env, f, "You need at least two able Pok\xC3\xA9mon\nfor a Double Battle.");
            env->state = 10;
            break;
        }
        if (preCount > 0) {
            env->page = 0;
            CustomOpenMsg(env, f, (env->isRematch && t->rematchLineCount > 0) ? t->rematchLines[0] : t->preLines[0]);
            env->state = 1;
        } else {
            env->state = 3;
        }
        break;
    case 1:
        if (FieldMessage_FinishedPrinting(env->printerID)) env->state = 2;
        break;
    case 2:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < preCount) {
                CustomOpenMsg(env, f, (env->isRematch && t->rematchLineCount > 0) ? t->rematchLines[env->page] : t->preLines[env->page]);
                env->state = 1;
            } else {
                CustomCloseMsg(env);
                env->state = 3;
            }
        }
        break;
    case 3: {
        sVModActiveTrainerIdx = env->auxFlags;
        FieldBattleDTO *dto = VMod_BuildTrainerBattleDTO(f, t);
        GameRecords_IncrementRecordValue(SaveData_GetGameRecords(f->saveData), RECORD_TRAINER_BATTLES_FOUGHT);
        env->state = 4;
        Encounter_NewCustom(task, dto, ENCEFF_CUTIN_CHAMPION_CYNTHIA, t->battleBgmSeqID, &env->battleResult);
        return FALSE;
    }
    case 4:
        sVModActiveTrainerIdx = -1;
        if (CheckPlayerWonBattle(env->battleResult)) {
            if (!env->isRematch && t->rewardItem > 0 && f->saveData) {
                Bag *bag = SaveData_GetBag(f->saveData);
                if (bag) Bag_TryAddItem(bag, (u16)t->rewardItem, (u16)(t->rewardItemCount > 0 ? t->rewardItemCount : 1), HEAP_ID_FIELD2);
            }
            if (t->setFlag[0]) VitanumMod_SetFlag(t->setFlag, 1);
            if (winCount > 0) {
                MapObjectMan_PauseAllMovement(f->mapObjMan);
                env->page = 0;
                CustomOpenMsg(env, f, (env->isRematch && t->rematchWinLineCount > 0) ? t->rematchWinLines[0] : t->winLines[0]);
                env->state = 5;
            } else {
                MapObjectMan_UnpauseAllMovement(f->mapObjMan);
                Heap_Free(env);
                return TRUE;
            }
        } else {
            MapObjectMan_UnpauseAllMovement(f->mapObjMan);
            Heap_Free(env);
            return TRUE;
        }
        break;
    case 5:
        if (FieldMessage_FinishedPrinting(env->printerID)) env->state = 6;
        break;
    case 6:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < winCount) {
                CustomOpenMsg(env, f, (env->isRematch && t->rematchWinLineCount > 0) ? t->rematchWinLines[env->page] : t->winLines[env->page]);
                env->state = 5;
            } else {
                CustomCloseMsg(env);
                MapObjectMan_UnpauseAllMovement(f->mapObjMan);
                Heap_Free(env);
                return TRUE;
            }
        }
        break;
    case 10:
        if (FieldMessage_FinishedPrinting(env->printerID)) env->state = 11;
        break;
    case 11:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            CustomCloseMsg(env);
            MapObjectMan_UnpauseAllMovement(f->mapObjMan);
            Heap_Free(env);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static BOOL FieldTask_VModWild(FieldTask *task)
{
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    CustomEncounterTaskEnv *env = FieldTask_GetEnv(task);
    if (env->auxFlags < 0 || env->auxFlags >= sVModWildCount) {
        Heap_Free(env);
        return TRUE;
    }
    const VModWild *w = &sVModWilds[env->auxFlags];

    switch (env->state) {
    case 0:
        MapObjectMan_PauseAllMovement(f->mapObjMan);
        if (w->species > 0) Sound_PlayPokemonCry(w->species, w->form);
        if (w->preLineCount > 0) {
            env->page = 0;
            CustomOpenMsg(env, f, w->preLines[0]);
            env->state = 1;
        } else {
            env->state = 3;
        }
        break;
    case 1:
        if (FieldMessage_FinishedPrinting(env->printerID)) env->state = 2;
        break;
    case 2:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < w->preLineCount) {
                CustomOpenMsg(env, f, w->preLines[env->page]);
                env->state = 1;
            } else {
                CustomCloseMsg(env);
                env->state = 3;
            }
        }
        break;
    case 3: {
        RadarChain_Clear(f->chain);
        FieldBattleDTO *dto = FieldBattleDTO_New(HEAP_ID_FIELD2, BATTLE_TYPE_WILD_MON);
        FieldBattleDTO_Init(dto, f);
        dto->background = w->battleBg;
        dto->terrain = w->battleTerrain;
        Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
        if (mon) {
            Pokemon_InitWith(mon, w->species, w->level, 32,
                w->shiny ? TRUE : FALSE, 0,
                w->shiny ? OTID_SET : OTID_NOT_SHINY, 0);
            if (w->form > 0) {
                u8 fm = w->form;
                Pokemon_SetValue(mon, MON_DATA_FORM, &fm);
            }
            if (w->fateful) {
                u8 ft = 1;
                Pokemon_SetValue(mon, MON_DATA_FATEFUL_ENCOUNTER, &ft);
            }
            for (int m = 0; m < 4; ++m) {
                if (w->moves[m] > 0) Pokemon_SetMoveSlot(mon, w->moves[m], m);
            }
            Pokemon_CalcLevelAndStats(mon);
            Party_AddPokemon(dto->parties[BATTLER_ENEMY_1], mon);
            Heap_Free(mon);
        }
        env->state = 4;
        Encounter_NewCustom(task, dto, ENCEFF_CUTIN_LEGENDARY, w->battleBgmSeqID, &env->battleResult);
        return FALSE;
    }
    case 4:
        if (env->battleResult == BATTLE_RESULT_CAPTURED_MON && w->setFlagOnCatch[0]) {
            VitanumMod_SetFlag(w->setFlagOnCatch, 1);
            if (env->npcObj) MapObject_Delete(env->npcObj);
        } else if (env->battleResult == BATTLE_RESULT_WIN && w->setFlagOnDefeat[0]) {
            VitanumMod_SetFlag(w->setFlagOnDefeat, 1);
            if (env->npcObj) MapObject_Delete(env->npcObj);
        }
        MapObjectMan_UnpauseAllMovement(f->mapObjMan);
        Heap_Free(env);
        return TRUE;
    }
    return FALSE;
}

static int VMod_HandleScript(FieldSystem *f, unsigned script, void *object)
{
    VitanumMod_Init();
    if (!f || FieldSystem_IsRunningTask(f)) return 0;

    if (script >= VITANUM_MOD_SCRIPT_NPC_BASE && script < VITANUM_MOD_SCRIPT_NPC_BASE + (unsigned)sVModNpcCount) {
        CustomEncounterTaskEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
        if (!env) return 1;
        memset(env, 0, sizeof(*env));
        env->npcObj = (MapObject *)object;
        env->auxFlags = (int)(script - VITANUM_MOD_SCRIPT_NPC_BASE);
        FieldSystem_CreateTask(f, FieldTask_VModNpc, env);
        return 1;
    }
    if (script >= VITANUM_MOD_SCRIPT_TRAINER_BASE && script < VITANUM_MOD_SCRIPT_TRAINER_BASE + (unsigned)sVModTrainerCount) {
        CustomEncounterTaskEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
        if (!env) return 1;
        memset(env, 0, sizeof(*env));
        env->npcObj = (MapObject *)object;
        env->auxFlags = (int)(script - VITANUM_MOD_SCRIPT_TRAINER_BASE);
        FieldSystem_CreateTask(f, FieldTask_VModTrainer, env);
        return 1;
    }
    if (script >= VITANUM_MOD_SCRIPT_WILD_BASE && script < VITANUM_MOD_SCRIPT_WILD_BASE + (unsigned)sVModWildCount) {
        CustomEncounterTaskEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
        if (!env) return 1;
        memset(env, 0, sizeof(*env));
        env->npcObj = (MapObject *)object;
        env->auxFlags = (int)(script - VITANUM_MOD_SCRIPT_WILD_BASE);
        FieldSystem_CreateTask(f, FieldTask_VModWild, env);
        return 1;
    }
    return 0;
}
