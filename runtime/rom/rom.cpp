#include "rom.h"
#include "supported_rom.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <memory>
#include <picosha2.h>

VitanumRomStatus Vitanum_VerifyRom(const char *path, VitanumRomReport *report)
{
    if (!report) return VITANUM_ROM_IO_ERROR;
    *report = {};
    if (!path) {
        std::snprintf(report->message, sizeof(report->message), "No ROM path supplied.");
        return VITANUM_ROM_IO_ERROR;
    }
    std::unique_ptr<std::FILE, decltype(&std::fclose)> file(std::fopen(path, "rb"), std::fclose);
    if (!file) {
        std::snprintf(report->message, sizeof(report->message), "Cannot open ROM: %s", std::strerror(errno));
        return VITANUM_ROM_IO_ERROR;
    }

    picosha2::hash256_one_by_one hasher;
    unsigned char buffer[32 * 1024];
    unsigned char header[32] = {};
    while (const size_t count = std::fread(buffer, 1, sizeof(buffer), file.get())) {
        if (report->size == 0) std::memcpy(header, buffer, count < sizeof(header) ? count : sizeof(header));
        hasher.process(buffer, buffer + count);
        report->size += count;
    }
    if (std::ferror(file.get())) {
        std::snprintf(report->message, sizeof(report->message), "Failed while reading ROM.");
        return VITANUM_ROM_IO_ERROR;
    }
    hasher.finish();
    unsigned char digest[32];
    hasher.get_hash_bytes(digest, digest + sizeof(digest));
    const char hex[] = "0123456789abcdef";
    for (size_t index = 0; index < sizeof(digest); ++index) {
        report->sha256[2 * index] = hex[digest[index] >> 4];
        report->sha256[2 * index + 1] = hex[digest[index] & 15];
    }

    if (report->size != VITANUM_ROM_SIZE
        || std::memcmp(header + 12, VITANUM_ROM_GAME_CODE, 4) != 0
        || header[30] != VITANUM_ROM_REVISION
        || std::strcmp(report->sha256, VITANUM_ROM_SHA256) != 0) {
        std::snprintf(report->message, sizeof(report->message), "Unsupported dump. Requires Europe English revision 10 with the exact supported SHA-256.");
        return VITANUM_ROM_UNSUPPORTED;
    }
    std::snprintf(report->message, sizeof(report->message), "Supported Platinum dump verified.");
    return VITANUM_ROM_SUPPORTED;
}
