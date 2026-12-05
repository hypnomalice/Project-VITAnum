/* Opt-in CPU frame timings, without GPU readbacks or synchronization. */
enum RenderPhase { PROFILE_G3, PROFILE_COMPOSE, PROFILE_IRQ, PROFILE_CAPTURE,
    PROFILE_PACE, PROFILE_SWAP, PROFILE_RESTORE, PROFILE_PHASE_COUNT };

static bool RenderProfileEnabled() {
    static const bool enabled = FlagFileExists("profile.enabled");
    return enabled;
}

struct RenderProfile {
    u64 windowStart, previousEnd, mark, frameStart;
    u64 outside, phases[PROFILE_PHASE_COUNT], longest;
    u32 count;
    FILE *file;
};
static RenderProfile sRenderProfile = {};

static void RenderProfileBegin() {
    if (!RenderProfileEnabled()) return;
    auto &p = sRenderProfile;
    const u64 now = SDL_GetPerformanceCounter();
    if (!p.windowStart) {
        p.windowStart = now;
        p.file = fopen("render-profile.csv", "w");
        if (p.file) {
            fputs("frame,seconds,fps,outside_ms,g3_ms,compose_ms,irq_ms,capture_ms,pace_ms,swap_ms,restore_ms,max_frame_ms\n", p.file);
            fflush(p.file);
        }
    }
    p.frameStart = p.previousEnd ? p.previousEnd : now;
    if (p.previousEnd) p.outside += now - p.previousEnd;
    p.mark = now;
}

static void RenderProfileMark(RenderPhase phase) {
    if (!RenderProfileEnabled()) return;
    const u64 now = SDL_GetPerformanceCounter();
    sRenderProfile.phases[phase] += now - sRenderProfile.mark;
    sRenderProfile.mark = now;
}

static void RenderProfileEnd() {
    if (!RenderProfileEnabled()) return;
    auto &p = sRenderProfile;
    const u64 now = SDL_GetPerformanceCounter();
    p.previousEnd = now;
    const u64 duration = now - p.frameStart;
    if (duration > p.longest) p.longest = duration;
    ++p.count;
    const double frequency = (double)SDL_GetPerformanceFrequency();
    const double seconds = (double)(now - p.windowStart) / frequency;
    if (seconds < 1.0) return;
    const double msPerTick = 1000.0 / frequency / (double)p.count;
    if (p.file) {
        fprintf(p.file, "%u,%.6f,%.3f,%.3f", (unsigned int)sRenderFrame,
            seconds, (double)p.count / seconds, p.outside * msPerTick);
        for (u32 i = 0; i < PROFILE_PHASE_COUNT; ++i)
            fprintf(p.file, ",%.3f", p.phases[i] * msPerTick);
        fprintf(p.file, ",%.3f\n", (double)p.longest * 1000.0 / frequency);
        fflush(p.file);
    }
    p.windowStart = now;
    p.outside = p.longest = p.count = 0;
    for (u32 i = 0; i < PROFILE_PHASE_COUNT; ++i) p.phases[i] = 0;
}
