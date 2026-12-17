#include "assets.h"
#include "rom.h"
#include "rom_import.h"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <sys/stat.h>
#include <vector>
#ifdef __vita__
#include <psp2/io/fcntl.h>
#endif

int Vitanum_HasVerifiedGameData(const char *rom, const char *directory)
{
    if (rom && directory) {
        struct stat romStat, hdrStat;
        char markerPath[512], headerPath[512];
        std::snprintf(markerPath, sizeof(markerPath), "%s/.verified", directory);
        std::snprintf(headerPath, sizeof(headerPath), "%s/assets/header.bin", directory);
        if (stat(rom, &romStat) == 0 && stat(headerPath, &hdrStat) == 0) {
            char expected[128], actual[128] = {};
            std::snprintf(expected, sizeof(expected), "%lld:%lld\n",
                (long long)romStat.st_size, (long long)romStat.st_mtime);
            FILE *mf = std::fopen(markerPath, "rb");
            if (mf) {
                size_t n = std::fread(actual, 1, sizeof(actual) - 1, mf);
                std::fclose(mf);
                actual[n] = '\0';
                if (std::strcmp(actual, expected) == 0) return 1;
            }
        }
    }
    return 0;
}

int Vitanum_ImportGameData(const char *rom, const char *directory, char *error, size_t capacity)
{
    if (Vitanum_HasVerifiedGameData(rom, directory)) return 1;
    VitanumRomReport report;
    if (Vitanum_VerifyRom(rom, &report) != VITANUM_ROM_SUPPORTED) {
        if (capacity && error) std::snprintf(error, capacity, "%s", report.message);
        return 0;
    }
    if (!directory) {
        if (capacity && error) std::snprintf(error, capacity, "No game-data directory supplied.");
        return 0;
    }
    char fallback[1];
    int ok = RomImport_ExtractTo(rom, directory, error ? error : fallback, error ? capacity : sizeof(fallback));
    if (ok && rom) {
        struct stat romStat;
        if (stat(rom, &romStat) == 0) {
            char markerPath[512];
            std::snprintf(markerPath, sizeof(markerPath), "%s/.verified", directory);
            FILE *mf = std::fopen(markerPath, "wb");
            if (mf) {
                std::fprintf(mf, "%lld:%lld\n", (long long)romStat.st_size, (long long)romStat.st_mtime);
                std::fclose(mf);
            }
        }
    }
    return ok;
}

namespace {
struct DirectRomEntry {
    std::string path;
    uint32_t offset;
    uint32_t size;
};
std::vector<DirectRomEntry> sDirectRomEntries;
#ifdef __vita__
SceUID sDirectRomFd = -1;
#else
FILE *sDirectRomFp = nullptr;
#endif

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); }
static uint32_t rd32(const uint8_t *p) { return (uint32_t)rd16(p) | ((uint32_t)rd16(p + 2) << 16); }

static std::string toLowerPath(const char *s) {
    while (*s == '/' || *s == '\\') ++s;
    if (s[0] == '.' && (s[1] == '/' || s[1] == '\\')) s += 2;
    std::string out;
    out.reserve(std::strlen(s));
    for (; *s; ++s) {
        char c = (*s == '\\') ? '/' : (char)std::tolower((unsigned char)*s);
        out.push_back(c);
    }
    return out;
}

static bool directReadRaw(uint32_t offset, void *dst, uint32_t len) {
#ifdef __vita__
    if (sDirectRomFd < 0) return false;
    uint8_t *out = (uint8_t *)dst;
    uint32_t done = 0;
    while (done < len) {
        int r = sceIoPread(sDirectRomFd, out + done, len - done, (SceOff)(offset + done));
        if (r <= 0) return false;
        done += (uint32_t)r;
    }
    return true;
#else
    if (!sDirectRomFp) return false;
    if (std::fseek(sDirectRomFp, (long)offset, SEEK_SET) != 0) return false;
    return std::fread(dst, 1, len, sDirectRomFp) == len;
#endif
}
} // namespace

extern "C" int RomImport_InitDirectRom(const char *romPath)
{
    if (!romPath || !*romPath) return 0;
    /* Allow loose assets/ overrides whenever a future mods.enabled flag is present. */
    if (FILE *mf = std::fopen("mods.enabled", "rb")) {
        std::fclose(mf);
        return 0;
    }
#ifdef __vita__
    if (sDirectRomFd >= 0) return 1;
    sDirectRomFd = sceIoOpen(romPath, SCE_O_RDONLY, 0);
    if (sDirectRomFd < 0) return 0;
    SceOff romLen = sceIoLseek(sDirectRomFd, 0, SCE_SEEK_END);
#else
    if (sDirectRomFp) return 1;
    sDirectRomFp = std::fopen(romPath, "rb");
    if (!sDirectRomFp) return 0;
    std::fseek(sDirectRomFp, 0, SEEK_END);
    long romLen = std::ftell(sDirectRomFp);
#endif
    if (romLen < 512) goto fail;
    {
        uint8_t hdr[512];
        if (!directReadRaw(0, hdr, sizeof(hdr))) goto fail;
        if (std::memcmp(hdr, "POKEMON PL", 10) != 0 || std::memcmp(hdr + 12, "CPU", 3) != 0) goto fail;
        const uint32_t fntOff = rd32(hdr + 0x40), fntSize = rd32(hdr + 0x44);
        const uint32_t fatOff = rd32(hdr + 0x48), fatSize = rd32(hdr + 0x4c);
        if (fntSize < 8 || fntSize > 16u * 1024u * 1024u || !fatSize || (fatSize & 7u)) goto fail;
        if ((uint64_t)fntOff + fntSize > (uint64_t)romLen || (uint64_t)fatOff + fatSize > (uint64_t)romLen) goto fail;
        std::vector<uint8_t> fnt(fntSize), fat(fatSize);
        if (!directReadRaw(fntOff, fnt.data(), fntSize) || !directReadRaw(fatOff, fat.data(), fatSize)) goto fail;
        const unsigned dirs = rd16(fnt.data() + 6);
        if (!dirs || dirs > 4096 || dirs * 8u > fntSize) goto fail;
        const unsigned fatCount = fatSize / 8u;
        std::vector<bool> visited(dirs, false);
        sDirectRomEntries.clear();
        sDirectRomEntries.reserve(fatCount);

        static const struct { const char *src; const char *dst; } localized[] = {
            {"b_plist/b_plist_gra.narc", "battle/graphic/b_plist_gra.narc"},
            {"b_plist/pl_b_plist_gra.narc", "battle/graphic/pl_b_plist_gra.narc"},
            {"bag/bag_gra.narc", "graphic/bag_gra.narc"},
            {"bag/pl_bag_gra.narc", "graphic/pl_bag_gra.narc"},
            {"batt_rec/batt_rec_gra.narc", "resource/eng/batt_rec/batt_rec_gra.narc"},
            {"battle_graphic/batt_obj.narc", "battle/graphic/batt_obj.narc"},
            {"battle_graphic/pl_batt_obj.narc", "battle/graphic/pl_batt_obj.narc"},
            {"box/box.narc", "graphic/box.narc"},
            {"contest_graphic/contest_bg.narc", "contest/graphic/contest_bg.narc"},
            {"contest_graphic/contest_obj.narc", "contest/graphic/contest_obj.narc"},
            {"dress_up_graphic/imageclip.narc", "graphic/imageclip.narc"},
            {"frontier_graphic/frontier_bg.narc", "resource/eng/frontier_graphic/frontier_bg.narc"},
            {"frontier_graphic/frontier_obj.narc", "resource/eng/frontier_graphic/frontier_obj.narc"},
            {"mysterycard/mystery.narc", "graphic/mystery.narc"},
            {"nameinput/namein.narc", "data/namein.narc"},
            {"nutmixer/nutmixer.narc", "graphic/nutmixer.narc"},
            {"opening_demo/op_demo.narc", "demo/title/op_demo.narc"},
            {"p_status/pl_pst_gra.narc", "graphic/pl_pst_gra.narc"},
            {"p_status/pst_gra.narc", "graphic/pst_gra.narc"},
            {"pms_aikotoba/pms_aikotoba.narc", "resource/eng/pms_aikotoba/pms_aikotoba.narc"},
            {"pokelist/pl_plist_gra.narc", "graphic/pl_plist_gra.narc"},
            {"pokelist/plist_gra.narc", "graphic/plist_gra.narc"},
            {"pokemon_trade/fld_trade.narc", "fielddata/pokemon_trade/fld_trade.narc"},
            {"poketch/poketch.narc", "graphic/poketch.narc"},
            {"scratch/scratch.narc", "resource/eng/scratch/scratch.narc"},
            {"slot/slot.narc", "data/slot.narc"},
            {"title/titledemo.narc", "demo/title/titledemo.narc"},
            {"touch_subwindow/touch_subwindow.narc", "graphic/touch_subwindow.narc"},
            {"trainer_case/trainer_case.narc", "graphic/trainer_case.narc"},
            {"vs_demo/vs_demo_gra.narc", "battle/graphic/vs_demo_gra.narc"},
            {"wifi_lobby_minigame/wlmngm_tool.narc", "resource/eng/wifi_lobby_minigame/wlmngm_tool.narc"},
            {"zukan/zukan.narc", "resource/eng/zukan/zukan.narc"},
        };

        bool okWalk = true;
        std::function<void(unsigned, const std::string &, unsigned)> visit =
            [&](unsigned id, const std::string &prefix, unsigned depth) {
            if (!okWalk || id >= dirs || visited[id] || depth > 64) { okWalk = false; return; }
            visited[id] = true;
            size_t off = rd32(fnt.data() + id * 8u);
            unsigned fileId = rd16(fnt.data() + id * 8u + 4u);
            if (off < dirs * 8u || off >= fntSize) { okWalk = false; return; }
            while (off < fntSize) {
                unsigned type = fnt[off++], len = type & 127u;
                if (!type) break;
                if (!len || off + len > fntSize) { okWalk = false; return; }
                std::string name((const char *)fnt.data() + off, len);
                off += len;
                std::string full = prefix.empty() ? name : (prefix + "/" + name);
                if (type & 128u) {
                    if (off + 2u > fntSize) { okWalk = false; return; }
                    unsigned child = rd16(fnt.data() + off);
                    off += 2u;
                    if (child < 0xf000u || child - 0xf000u >= dirs) { okWalk = false; return; }
                    visit(child - 0xf000u, full, depth + 1u);
                } else {
                    if (fileId >= fatCount) { okWalk = false; return; }
                    uint32_t st = rd32(fat.data() + fileId * 8u);
                    uint32_t en = rd32(fat.data() + fileId * 8u + 4u);
                    ++fileId;
                    if (en < st || (uint64_t)en > (uint64_t)romLen) { okWalk = false; return; }
                    std::string mapped = full;
                    std::string rel = full;
                    if (rel.compare(0, 9, "resource/") == 0) {
                        size_t slash = rel.find('/', 9);
                        if (slash != std::string::npos) rel.erase(0, slash + 1);
                    }
                    for (const auto &e : localized) {
                        if (rel == e.src) { mapped = e.dst; break; }
                    }
                    sDirectRomEntries.push_back({toLowerPath(mapped.c_str()), st, en - st});
                }
            }
        };
        visit(0, "", 0);
        if (!okWalk || sDirectRomEntries.empty()) goto fail;
        sDirectRomEntries.push_back({"header.bin", 0u, 512u});
        std::sort(sDirectRomEntries.begin(), sDirectRomEntries.end(),
            [](const DirectRomEntry &a, const DirectRomEntry &b) { return a.path < b.path; });
        std::fprintf(stderr, "[vitanum] direct ROM index ready (%u files from %s)\n",
            (unsigned)sDirectRomEntries.size(), romPath);
        return 1;
    }
fail:
    sDirectRomEntries.clear();
#ifdef __vita__
    if (sDirectRomFd >= 0) { sceIoClose(sDirectRomFd); sDirectRomFd = -1; }
#else
    if (sDirectRomFp) { std::fclose(sDirectRomFp); sDirectRomFp = nullptr; }
#endif
    return 0;
}

extern "C" int RomImport_LookupRomSpan(const char *path, uint32_t *outOffset, uint32_t *outSize)
{
    if (!path || sDirectRomEntries.empty()) return 0;
    std::string key = toLowerPath(path);
    auto it = std::lower_bound(sDirectRomEntries.begin(), sDirectRomEntries.end(), key,
        [](const DirectRomEntry &e, const std::string &k) { return e.path < k; });
    if (it == sDirectRomEntries.end() || it->path != key) return 0;
    if (outOffset) *outOffset = it->offset;
    if (outSize) *outSize = it->size;
    return 1;
}

extern "C" int32_t RomImport_ReadRomAt(uint32_t romOffset, void *dst, uint32_t len)
{
#ifdef __vita__
    if (sDirectRomFd < 0 || !dst || !len) return 0;
    uint8_t *out = (uint8_t *)dst;
    uint32_t total = 0;
    while (total < len) {
        int r = sceIoPread(sDirectRomFd, out + total, len - total, (SceOff)(romOffset + total));
        if (r <= 0) break;
        total += (uint32_t)r;
    }
    return (int32_t)total;
#else
    if (!sDirectRomFp || !dst || !len) return 0;
    if (std::fseek(sDirectRomFp, (long)romOffset, SEEK_SET) != 0) return 0;
    return (int32_t)std::fread(dst, 1, len, sDirectRomFp);
#endif
}
