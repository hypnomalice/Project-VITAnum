#include "first_run_settings.h"
#include <ctype.h>
#include <stdio.h>

static uint32_t sActiveQoLMask = 0;

void Vitanum_SetActiveQoLMask(uint32_t mask) { sActiveQoLMask = mask; }
uint32_t Vitanum_GetActiveQoLMask(void) { return sActiveQoLMask; }
bool Vitanum_QoLEnabled(uint32_t flag) { return (sActiveQoLMask & flag) != 0; }

static bool Valid(const VitanumFirstRunSettings *settings)
{
    if (!settings) return false;
    for (unsigned i = 0; i < 4; ++i) if (settings->choices[i] > 3) return false;
    return true;
}

bool Vitanum_ReadFirstRunSettings(const char *path, VitanumFirstRunSettings *settings)
{
    if (!path || !settings) return false;
    FILE *file = fopen(path, "r");
    if (!file) return false;
    unsigned version = 0, values[4] = {0}, qol = 0;
    int read = fscanf(file, "VITANUM_SETUP %u %u %u %u %u", &version,
        &values[0], &values[1], &values[2], &values[3]);
    bool ok = (read == 5) && (version == 1 || version == 2);
    if (ok && version == 2) {
        ok = fscanf(file, " %u", &qol) == 1;
    }
    int next;
    while ((next = fgetc(file)) != EOF) if (!isspace((unsigned char)next)) ok = false;
    if (ferror(file)) ok = false;
    fclose(file);
    VitanumFirstRunSettings parsed = {{0}, 0};
    if (ok) {
        for (unsigned i = 0; i < 4; ++i) parsed.choices[i] = values[i];
        parsed.qolMask = qol;
    }
    if (!ok || !Valid(&parsed)) return false;
    *settings = parsed;
    return true;
}

bool Vitanum_WriteFirstRunSettings(const char *path, const VitanumFirstRunSettings *settings)
{
    if (!path || !Valid(settings)) return false;
    char pending[512];
    int length = snprintf(pending, sizeof(pending), "%s.pending", path);
    if (length < 0 || (unsigned)length >= sizeof(pending)) return false;
    FILE *file = fopen(pending, "w");
    if (!file) return false;
    bool ok;
    if (settings->qolMask != 0) {
        ok = fprintf(file, "VITANUM_SETUP 2\n%u %u %u %u %u\n", (unsigned)settings->choices[0],
            (unsigned)settings->choices[1], (unsigned)settings->choices[2], (unsigned)settings->choices[3],
            (unsigned)settings->qolMask) > 0;
    } else {
        ok = fprintf(file, "VITANUM_SETUP 1\n%u %u %u %u\n", (unsigned)settings->choices[0],
            (unsigned)settings->choices[1], (unsigned)settings->choices[2], (unsigned)settings->choices[3]) > 0;
    }
    if (fflush(file) != 0) ok = false;
    if (fclose(file) != 0) ok = false;
    if (!ok) { remove(pending); return false; }
    return rename(pending, path) == 0;
}

unsigned Vitanum_FirstRunTextOption(const VitanumFirstRunSettings *settings)
{
    static const unsigned values[4] = {1, 0, 2, 3};
    return Valid(settings) ? values[settings->choices[0]] : 1;
}
