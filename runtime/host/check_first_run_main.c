#include "first_run_settings.h"
#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #test); return 1; } } while (0)

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    const char *path = argv[1];
    VitanumFirstRunSettings settings = {{0}}, loaded = {{0}};
    CHECK(!Vitanum_ReadFirstRunSettings(path, &loaded));
    const unsigned speeds[] = {1, 0, 2, 3};
    for (unsigned n = 0; n < 256; ++n) {
        for (unsigned i = 0; i < 4; ++i) settings.choices[i] = (n >> (i * 2)) & 3;
        CHECK(Vitanum_WriteFirstRunSettings(path, &settings));
        CHECK(Vitanum_ReadFirstRunSettings(path, &loaded));
        CHECK(memcmp(&settings, &loaded, sizeof(settings)) == 0);
        CHECK(Vitanum_FirstRunTextOption(&loaded) == speeds[settings.choices[0]]);
    }
    settings.choices[0] = 4;
    CHECK(!Vitanum_WriteFirstRunSettings(path, &settings));
    CHECK(Vitanum_ReadFirstRunSettings(path, &loaded));
    CHECK(loaded.choices[0] == 3); // Invalid writes preserve the completed setup.
    const char *bad[] = {"", "VITANUM_SETUP 2\n0 0 0 0\n", "VITANUM_SETUP 1\n0 0\n",
        "VITANUM_SETUP 1\n4 0 0 0\n", "VITANUM_SETUP 1\n0 -1 0 0\n",
        "VITANUM_SETUP 1\n0 0 0 0\nextra"};
    for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        FILE *file = fopen(path, "w");
        CHECK(file != NULL);
        CHECK(fputs(bad[i], file) >= 0);
        CHECK(fclose(file) == 0);
        loaded.choices[0] = 2;
        CHECK(!Vitanum_ReadFirstRunSettings(path, &loaded));
        CHECK(loaded.choices[0] == 2);
    }
    puts("First-run settings: all 256 selections round-trip; text-speed mapping, invalid writes and malformed-file handling passed.");
    return 0;
}
