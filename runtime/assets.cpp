#include "assets.h"
#include "rom.h"
#include "rom_import.h"
#include <cstdio>
#include <cstring>
#include <sys/stat.h>

int Vitanum_ImportGameData(const char *rom, const char *directory, char *error, size_t capacity)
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
