#include "rom.h"
#include <cstdio>

int main(int argc, char **argv)
{
    if (argc != 2) {
        std::fprintf(stderr, "Usage: vitanum-check-rom ROM\n");
        return 2;
    }
    VitanumRomReport report;
    const VitanumRomStatus result = Vitanum_VerifyRom(argv[1], &report);
    std::printf("SHA-256 %s\nBytes %llu\n%s\n", report.sha256,
        static_cast<unsigned long long>(report.size), report.message);
    return result == VITANUM_ROM_SUPPORTED ? 0 : 1;
}
