/* Opt-in deterministic SDK input replay. No saves are written. Each row is
 * a 60 Hz VBlank count and a hexadecimal original PAD mask. */
typedef struct VitanumReplayStep { unsigned frames, mask; } VitanumReplayStep;
static VitanumReplayStep sReplaySteps[32];
static unsigned sReplayStepCount;
static int sReplayConfigured = -1, sReplayTick = -1;

int Vitanum_DevReplayEnabled(void)
{
    if (sReplayConfigured >= 0) return sReplayConfigured;
    sReplayConfigured = 0;
    FILE *file = fopen("movement-replay.txt", "r");
    if (!file) return 0;
    unsigned frames, mask;
    while (sReplayStepCount < 32 && fscanf(file, "%u %x", &frames, &mask) == 2) {
        if (!frames || frames > 3600 || mask > 0x0fff) {
            fclose(file);
            Vitanum_Fatal("Invalid local movement replay");
            return 0;
        }
        sReplaySteps[sReplayStepCount++] = (VitanumReplayStep){frames,mask};
    }
    fclose(file);
    sReplayConfigured = sReplayStepCount != 0;
    return sReplayConfigured;
}

void Vitanum_StartDevReplay(void)
{
    if (Vitanum_DevReplayEnabled()) {
        sReplayTick = 0;
        Vitanum_Log("movement replay armed after original new-game setup");
    }
}

/* New-save initialization calls InitRNG after the replay is armed. Apply this
 * only at its exit, before field objects are created. Normal games, Continue,
 * and unarmed replays retain the original clock-derived RNG state. */
void Vitanum_SeedDevReplay(void)
{
    if(sReplayTick<0 || !Vitanum_QAEnabled() || !Vitanum_DevReplayEnabled())return;
    extern void LCRNG_SetSeed(u32 seed);
    extern void MTRNG_SetSeed(u32 seed);
    const u32 seed=0x56495441u;
    LCRNG_SetSeed(seed);MTRNG_SetSeed(seed);
    Vitanum_Log("QA replay RNG seed 0x56495441 after new-save initialization");
    FILE *file=fopen("movement-replay-seed.json","w");
    if(file){fprintf(file,"{\"seed\":%u,\"replayTick\":%d,\"boundary\":\"new-save-exit\"}\n",(unsigned)seed,sReplayTick);fclose(file);}
}

int Vitanum_DevReplayTick(void) { return sReplayTick; }

static unsigned Vitanum_ReplayButtons(unsigned physical)
{
    if (sReplayTick < 0) return physical;
    unsigned time = sReplayTick++;
    for (unsigned i = 0; i < sReplayStepCount; ++i) {
        if (time < sReplaySteps[i].frames) return sReplaySteps[i].mask;
        time -= sReplaySteps[i].frames;
    }
    return physical;
}
