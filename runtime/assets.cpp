#include "assets.h"
#include "rom.h"
#include "rom_import.h"
#include <cstdio>

int Vitanum_ImportGameData(const char *rom, const char *directory, char *error, size_t capacity)
{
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
    return RomImport_ExtractTo(rom, directory, error ? error : fallback, error ? capacity : sizeof(fallback));
}
