/* Opt-in hardware hang breadcrumbs. No game input, resource or save writes.
 * Main-thread phase labels are static literals; a separate low-priority thread
 * records progress even when the main thread is stuck in I/O or GPU waits. */
#include <psp2/kernel/threadmgr.h>
#include "trace_queue.h"
static VitanumTraceQueue sFreezeTraceQueue;

static int sFreezeTraceEnabled;
static SDL_atomic_t sFreezeFrames, sFreezeMap, sFreezeX, sFreezeZ;
static SDL_atomic_t sFreezeOldMap, sFreezeNewMap;
static void *sFreezePhase = (void *)"startup";
static void *sFreezeZonePhase = (void *)"no-zone-change";
static SceUID sFreezeMainThread;

void Vitanum_FreezePoint(const char *phase)
{
    if (sFreezeTraceEnabled) SDL_AtomicSetPtr(&sFreezePhase, (void *)phase);
}

void Vitanum_FreezeFrameComplete(void)
{
    if (!sFreezeTraceEnabled) return;
    SDL_AtomicSetPtr(&sFreezePhase, (void *)"frame-complete");
    SDL_AtomicAdd(&sFreezeFrames, 1);
}

void Vitanum_FreezeField(int map, int x, int z)
{
    if (!sFreezeTraceEnabled) return;
    SDL_AtomicSet(&sFreezeMap, map);
    SDL_AtomicSet(&sFreezeX, x);
    SDL_AtomicSet(&sFreezeZ, z);
}

int Vitanum_QueueFreezeLine(unsigned stream, const char *line)
{
    if (!sFreezeTraceEnabled) return 0;
    VitanumTraceQueue_Push(&sFreezeTraceQueue, stream, line);
    return 1; /* Active writer; a full queue drops diagnostics, never blocks. */
}

int Vitanum_FreezeMap(void) { return SDL_AtomicGet(&sFreezeMap); }

void Vitanum_FreezeZone(const char *phase, int oldMap, int newMap)
{
    if (!sFreezeTraceEnabled) return;
    SDL_AtomicSet(&sFreezeOldMap, oldMap);
    SDL_AtomicSet(&sFreezeNewMap, newMap);
    SDL_AtomicSetPtr(&sFreezeZonePhase, (void *)phase);
    Vitanum_FreezePoint(phase);
    char line[VITANUM_TRACE_LINE_BYTES];
    snprintf(line, sizeof(line), "[zone] ticks=%llu %s %d->%d position=%d,%d\n",
        (unsigned long long)SDL_GetPerformanceCounter(), phase, oldMap, newMap,
        SDL_AtomicGet(&sFreezeX), SDL_AtomicGet(&sFreezeZ));
    Vitanum_QueueFreezeLine(0, line);
}

static int FreezeTraceWorker(void *unused)
{
    (void)unused;
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
    FILE *file = fopen("area-freeze.log", "w");
    if (!file) { Vitanum_Log("area trace: unable to open watchdog log"); return -1; }
    setvbuf(file, NULL, _IOFBF, 4096);
    FILE *profile = NULL;
    fprintf(file, "VITAnum area-freeze diagnostic; suspension can also pause main-thread progress.\n");
    fprintf(file, "counter_frequency=%llu\n", (unsigned long long)SDL_GetPerformanceFrequency());
    fflush(file);
    Uint32 lastProgress = SDL_GetTicks(), lastReport = lastProgress;
    int lastFrames = SDL_AtomicGet(&sFreezeFrames);
    for (;;) {
        SDL_Delay(500);
        int wrote = 0, wroteProfile = 0;
        VitanumTraceLine line;
        while (VitanumTraceQueue_Pop(&sFreezeTraceQueue, &line)) {
            if (line.stream == 1) {
                if (!profile) profile = fopen("render-profile.csv", "w");
                if (profile) { fputs(line.text, profile); wroteProfile = 1; }
            } else { fputs(line.text, file); wrote = 1; }
        }
        if (wrote) fflush(file);
        if (wroteProfile) fflush(profile);
        Uint32 now = SDL_GetTicks();
        int frames = SDL_AtomicGet(&sFreezeFrames);
        if (frames != lastFrames) { lastFrames = frames; lastProgress = now; }
        Uint32 stalled = now - lastProgress;
        if (now - lastReport < (stalled >= 3000 ? 2000u : 5000u)) continue;
        SceKernelThreadInfo info = {0};
        info.size = sizeof(info);
        int rc = sceKernelGetThreadInfo(sFreezeMainThread, &info);
        fprintf(file, "ticks=%u frames=%u idle_ms=%u phase=%s map=%d x=%d z=%d zone=%d->%d zone_phase=%s thread_info=%d status=0x%x wait_type=%u wait_id=0x%x dropped=%u\n",
            now, (unsigned)frames, stalled, (const char *)SDL_AtomicGetPtr(&sFreezePhase),
            SDL_AtomicGet(&sFreezeMap), SDL_AtomicGet(&sFreezeX), SDL_AtomicGet(&sFreezeZ),
            SDL_AtomicGet(&sFreezeOldMap), SDL_AtomicGet(&sFreezeNewMap),
            (const char *)SDL_AtomicGetPtr(&sFreezeZonePhase), rc,
            (unsigned)info.status, (unsigned)info.waitType, (unsigned)info.waitId,
            atomic_load_explicit(&sFreezeTraceQueue.dropped, memory_order_relaxed));
        fflush(file);
        lastReport = now;
    }
    return 0;
}

static void Vitanum_StartFreezeTrace(void)
{
    FILE *flag = fopen("area-freeze-trace.enabled", "r");
    if (!flag) return;
    fclose(flag);
    sFreezeMainThread = sceKernelGetThreadId();
    sFreezeTraceEnabled = 1;
    SDL_Thread *thread = SDL_CreateThread(FreezeTraceWorker, "VITAnum hang trace", NULL);
    if (!thread) { sFreezeTraceEnabled = 0; Vitanum_Log("area trace: watchdog thread failed"); return; }
    SDL_DetachThread(thread);
    Vitanum_Log("area trace: hardware phase/watchdog logging enabled");
}
