/* Opt-in wall-clock phase timings, without GPU readbacks or synchronization.
 * The active hang-trace worker writes records off the rendering thread. */
extern "C" int Vitanum_QueueFreezeLine(unsigned stream, const char *line);
extern "C" int Vitanum_FreezeMap(void);
extern "C" {
extern u32 gVitanumFsOpens,gVitanumFsMisses;
extern u32 gVitanumBagRebuilds,gVitanumBagFrameCacheHits;
extern u64 gVitanumBagPaintTicks,gVitanumBagMaxPaintTicks;
extern u64 gVitanumWidePaintTicks,gVitanumWideMaxPaintTicks;extern u32 gVitanumWidePaintFrames;
extern u64 gVitanumFieldPaintTicks,gVitanumFieldMaxPaintTicks;
extern u32 gVitanumFieldPaintFrames,gVitanumFieldTextureChanges;
}
enum RenderPhase { PROFILE_G3, PROFILE_COMPOSE, PROFILE_IRQ, PROFILE_CAPTURE,
    PROFILE_PACE, PROFILE_SWAP, PROFILE_RESTORE, PROFILE_PHASE_COUNT };

static bool RenderProfileEnabled() {
    static const bool enabled = FlagFileExists("profile.enabled");
    return enabled;
}

struct RenderProfile {
    u64 windowStart, previousEnd, mark, frameStart;
    u64 outside, phases[PROFILE_PHASE_COUNT], longest;
    u32 count, over40ms, over100ms;
    u32 fsOpensStart,fsMissesStart,bagRebuildsStart,bagHitsStart;
    u64 bagTicksStart,fieldTicksStart,wideTicksStart,watchTicksStart;u32 wideFramesStart,watchDrawsStart,watchReusesStart;
    u32 fieldFramesStart,fieldUploadsStart;
    u64 frameOutside, framePhases[PROFILE_PHASE_COUNT], waitStart, waitTicks;
    u32 previousOpens, previousMisses;
    bool deferred;
    FILE *file;
};
static RenderProfile sRenderProfile = {};

static void RenderProfileBegin() {
    if (!RenderProfileEnabled()) return;
    auto &p = sRenderProfile;
    const u64 now = SDL_GetPerformanceCounter();
    if (!p.windowStart) {
        p.windowStart = now;
        p.fsOpensStart=gVitanumFsOpens;p.fsMissesStart=gVitanumFsMisses;
        p.bagRebuildsStart=gVitanumBagRebuilds;p.bagHitsStart=gVitanumBagFrameCacheHits;
        p.bagTicksStart=gVitanumBagPaintTicks;gVitanumBagMaxPaintTicks=0;
        p.watchTicksStart=sPoketchRasterTicks;p.watchDrawsStart=sPoketchDraws;p.watchReusesStart=sPoketchReuses;sPoketchMaxRasterTicks=0;
        p.wideTicksStart=gVitanumWidePaintTicks;p.wideFramesStart=gVitanumWidePaintFrames;gVitanumWideMaxPaintTicks=0;p.fieldTicksStart=gVitanumFieldPaintTicks;p.fieldFramesStart=gVitanumFieldPaintFrames;p.fieldUploadsStart=gVitanumFieldTextureChanges;gVitanumFieldMaxPaintTicks=0;
        const char *header = "frame,seconds,fps,outside_ms,g3_ms,compose_ms,irq_ms,capture_ms,pace_ms,swap_ms,restore_ms,max_frame_ms,over_40ms,over_100ms,scene,map,fs_opens,fs_misses,bag_rebuilds,bag_cache_hits,bag_paint_ms,bag_max_paint_ms,field_paint_ms,field_max_paint_ms,field_frames,field_uploads,wide_paint_ms,wide_max_paint_ms,wide_frames,watch_paint_ms,watch_max_paint_ms,watch_draws,watch_reuses\n";
        p.deferred = Vitanum_QueueFreezeLine(1, header) != 0;
        if (!p.deferred) {
            p.file = fopen("render-profile.csv", "w");
            if (p.file) { fputs(header, p.file); fflush(p.file); }
        }
    }
    p.frameStart = p.previousEnd ? p.previousEnd : now;
    p.frameOutside = now - p.frameStart;
    p.outside += p.frameOutside;
    memset(p.framePhases, 0, sizeof(p.framePhases));
    p.waitTicks = 0;
    if (!p.previousEnd) {
        p.previousOpens = gVitanumFsOpens;
        p.previousMisses = gVitanumFsMisses;
    }
    p.mark = now;
}

static void RenderProfileMark(RenderPhase phase) {
    if (!RenderProfileEnabled()) return;
    const u64 now = SDL_GetPerformanceCounter();
    sRenderProfile.framePhases[phase] += now - sRenderProfile.mark;
    sRenderProfile.phases[phase] += now - sRenderProfile.mark;
    sRenderProfile.mark = now;
}

static int RenderProfileScene() {
        const int fieldKind=Vitanum_FieldUIKind();
        const int wideKind=Vitanum_WideMenu()->kind;
        return Vitanum_DevToolsActive() ? 5 : wideKind ? (wideKind==1?8:9) : fieldKind ? (fieldKind==1?6:7) : (sMenuScreens.load() & (1u << 2)) ? 4 : sBattleSubmenuScreenActive.load() ? 2
            : sPoketchOverlay.open ? 10 : sShopScreenActive.load() ? 3 : sBattleActive.load() ? 1 : 0;
}

static void RenderProfileEnd() {
    if (!RenderProfileEnabled()) return;
    auto &p = sRenderProfile;
    const u64 now = SDL_GetPerformanceCounter();
    p.previousEnd = now;
    const u64 duration = now - p.frameStart;
    if (duration > p.longest) p.longest = duration;
    ++p.count;
    const u64 tickFrequency = SDL_GetPerformanceFrequency();
    const u32 opens = gVitanumFsOpens, misses = gVitanumFsMisses;
    if (p.deferred && duration > tickFrequency / 25u) {
        const double ms = 1000.0 / (double)tickFrequency;
        char record[320];
        snprintf(record, sizeof(record),
            "[slow-frame] frame=%u scene=%d map=%d total=%.2f outside=%.2f g3=%.2f compose=%.2f irq=%.2f present=%.2f vblank=%.2f opens=%u misses=%u\n",
            (unsigned)sRenderFrame, RenderProfileScene(), Vitanum_FreezeMap(), duration*ms,
            p.frameOutside*ms, p.framePhases[PROFILE_G3]*ms, p.framePhases[PROFILE_COMPOSE]*ms,
            p.framePhases[PROFILE_IRQ]*ms, (p.framePhases[PROFILE_SWAP]-p.waitTicks)*ms,
            p.waitTicks*ms, opens-p.previousOpens, misses-p.previousMisses);
        Vitanum_QueueFreezeLine(0, record);
    }
    p.previousOpens = opens;
    p.previousMisses = misses;
    if (duration > tickFrequency * 40u / 1000u) ++p.over40ms;
    if (duration > tickFrequency / 10u) ++p.over100ms;
    const double frequency = (double)SDL_GetPerformanceFrequency();
    const double seconds = (double)(now - p.windowStart) / frequency;
    if (seconds < 1.0) return;
    const double msPerTick = 1000.0 / frequency / (double)p.count;
    if (p.file || p.deferred) {
        char line[640];
        int n = snprintf(line, sizeof(line), "%u,%.6f,%.3f,%.3f", (unsigned)sRenderFrame,
            seconds, (double)p.count / seconds, p.outside * msPerTick);
        for (u32 i = 0; i < PROFILE_PHASE_COUNT && n > 0 && n < (int)sizeof(line) - 100; ++i)
            n += snprintf(line + n, sizeof(line) - n, ",%.3f", p.phases[i] * msPerTick);
        const int scene = RenderProfileScene();
        if (n > 0 && n < (int)sizeof(line) - 160) {
            snprintf(line + n, sizeof(line) - n, ",%.3f,%u,%u,%d,%d,%u,%u,%u,%u,%.3f,%.3f\n",
                (double)p.longest * 1000.0 / frequency, p.over40ms, p.over100ms, scene, Vitanum_FreezeMap(),
                gVitanumFsOpens-p.fsOpensStart,gVitanumFsMisses-p.fsMissesStart,
                gVitanumBagRebuilds-p.bagRebuildsStart,gVitanumBagFrameCacheHits-p.bagHitsStart,
                (gVitanumBagPaintTicks-p.bagTicksStart)*msPerTick,(double)gVitanumBagMaxPaintTicks*1000.0/frequency);
            size_t end=strlen(line);if(end&&line[end-1]=='\n')--end;
            snprintf(line+end,sizeof(line)-end,",%.3f,%.3f,%u,%u\n",
                (gVitanumFieldPaintTicks-p.fieldTicksStart)*msPerTick,
                (double)gVitanumFieldMaxPaintTicks*1000.0/frequency,
                gVitanumFieldPaintFrames-p.fieldFramesStart,gVitanumFieldTextureChanges-p.fieldUploadsStart);
            end=strlen(line);if(end&&line[end-1]=='\n')--end;
            snprintf(line+end,sizeof(line)-end,",%.3f,%.3f,%u\n",(gVitanumWidePaintTicks-p.wideTicksStart)*msPerTick,(double)gVitanumWideMaxPaintTicks*1000.0/frequency,gVitanumWidePaintFrames-p.wideFramesStart);
            end=strlen(line);if(end&&line[end-1]=='\n')--end;
            snprintf(line+end,sizeof(line)-end,",%.3f,%.3f,%u,%u\n",(sPoketchRasterTicks-p.watchTicksStart)*msPerTick,(double)sPoketchMaxRasterTicks*1000.0/frequency,sPoketchDraws-p.watchDrawsStart,sPoketchReuses-p.watchReusesStart);
            if (p.deferred) Vitanum_QueueFreezeLine(1, line);
            else { fputs(line, p.file); fflush(p.file); }
        }
    }
    p.fsOpensStart=gVitanumFsOpens;p.fsMissesStart=gVitanumFsMisses;
    p.bagRebuildsStart=gVitanumBagRebuilds;p.bagHitsStart=gVitanumBagFrameCacheHits;
    p.bagTicksStart=gVitanumBagPaintTicks;gVitanumBagMaxPaintTicks=0;
        p.watchTicksStart=sPoketchRasterTicks;p.watchDrawsStart=sPoketchDraws;p.watchReusesStart=sPoketchReuses;sPoketchMaxRasterTicks=0;
        p.wideTicksStart=gVitanumWidePaintTicks;p.wideFramesStart=gVitanumWidePaintFrames;gVitanumWideMaxPaintTicks=0;p.fieldTicksStart=gVitanumFieldPaintTicks;p.fieldFramesStart=gVitanumFieldPaintFrames;p.fieldUploadsStart=gVitanumFieldTextureChanges;gVitanumFieldMaxPaintTicks=0;
    p.over40ms = p.over100ms = 0;
    p.windowStart = now;
    p.outside = p.longest = p.count = 0;
    for (u32 i = 0; i < PROFILE_PHASE_COUNT; ++i) p.phases[i] = 0;
}
