/* Opt-in development captures; never changes the displayed game viewport. */
#include <string>
#include <vector>

static bool FlagFileExists(const char *name) {
    FILE *flag = fopen(name, "rb");
    if (!flag) return false;
    fclose(flag);
    return true;
}

static bool CaptureBootEnabled() {
    static const bool enabled = FlagFileExists("capture.enabled");
    return enabled;
}

/* raster-trace.enabled selects matched same-frame captures. The optional
 * file raster-trace.frame holds up to 8 decimal frame numbers (default 300). */
struct TraceFrames { unsigned int count; u32 frames[8]; };
static const TraceFrames &RasterTraceFrames() {
    static const TraceFrames list = []() -> TraceFrames {
        TraceFrames result = {};
        if (!FlagFileExists("raster-trace.enabled")) return result;
        FILE *file = fopen("raster-trace.frame", "rb");
        unsigned int value;
        while (file && result.count < 8 && fscanf(file, "%u", &value) == 1)
            if (value) result.frames[result.count++] = value;
        if (file) fclose(file);
        if (!result.count) result.frames[result.count++] = 300;
        return result;
    }();
    return list;
}

static bool RasterTraceNow() {
    if (Vitanum_G3TraceNeedsDisplay()) return true;
    if (!CaptureBootEnabled()) return false;
    const TraceFrames &list = RasterTraceFrames();
    for (unsigned int i = 0; i < list.count; ++i)
        if (sRenderFrame == list.frames[i]) return true;
    return false;
}

/* Identifies one boot so captures from different runs cannot be mixed. */
static unsigned long long TraceRunId() {
    static const unsigned long long id = (unsigned long long)time(nullptr) * 1000000ull
        + (unsigned long long)(SDL_GetPerformanceCounter() % 1000000ull);
    return id;
}

/* Trace files are copied to memory and written after the frame has been
 * presented, so slow storage writes cannot stall the frame being traced. */
struct PendingTraceFile { std::string path; std::vector<u8> data; };
static std::vector<PendingTraceFile> sPendingTraceFiles;

static void WriteTraceFile(const char *suffix, const void *data, size_t bytes) {
    char path[96];
    snprintf(path, sizeof(path), "trace-%06u-%s", (unsigned int)sRenderFrame, suffix);
    const u8 *begin = (const u8 *)data;
    sPendingTraceFiles.push_back({path, std::vector<u8>(begin, begin + bytes)});
}

static void FlushTraceFiles() {
    for (const PendingTraceFile &pending : sPendingTraceFiles) {
        FILE *file = fopen(pending.path.c_str(), "wb");
        if (!file) continue;
        fwrite(pending.data.data(), 1, pending.data.size(), file);
        fclose(file);
    }
    sPendingTraceFiles.clear();
}

/* FULL G3 requests also capture the actual display before and after IRQ work. */
static void CaptureDisplayPhase(const char *phase) {
    if (!Vitanum_G3TraceNeedsDisplay()) return;
    GLint framebuffer, program, viewport[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebuffer);
    glGetIntegerv(GL_CURRENT_PROGRAM, &program);
    glGetIntegerv(GL_VIEWPORT, viewport);
    if (framebuffer) glBindFramebuffer(GL_FRAMEBUFFER, 0);
    const size_t bytes = 960 * 544 * 4;
    std::vector<unsigned char> pixels(bytes);
    glFinish();
    glReadPixels(0, 0, 960, 544, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    SDL_Delay(2);
    glReadPixels(0, 0, 960, 544, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    char suffix[64];
    snprintf(suffix, sizeof(suffix), "%s.rgba", phase);
    WriteTraceFile(suffix, pixels.data(), bytes);
    if (!strcmp(phase, "after-irq")) WriteTraceFile("display.rgba", pixels.data(), bytes);
    char state[512];
    int length = snprintf(state, sizeof(state), "{\"framebuffer\":%d,\"program\":%d,\"g2program\":%u,\"g3program\":%u,\"viewport\":[%d,%d,%d,%d]}\n",
        framebuffer, program, g2shaderProgramID, g3shaderProgramID, viewport[0], viewport[1], viewport[2], viewport[3]);
    snprintf(suffix, sizeof(suffix), "%s-state.json", phase);
    WriteTraceFile(suffix, state, length);
    if (framebuffer) glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
}

/* raster-trace.light omits the 3D readback, which waits for the GPU before
 * the traced frame is composed. Everything else in a trace runs after the
 * composition draw has been submitted or only copies CPU memory. */
static bool RasterTraceLight() {
    static const bool light = FlagFileExists("raster-trace.light");
    return light;
}

static void DumpTextureStorage(GLuint texture, const char *suffix, size_t bytes) {
    GLint saved;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &saved);
    glBindTexture(GL_TEXTURE_2D, texture);
    const void *pixels = vglGetTexDataPointer(GL_TEXTURE_2D);
    if (pixels) WriteTraceFile(suffix, pixels, bytes);
    glBindTexture(GL_TEXTURE_2D, saved);
}

/* Called after the original deferred G3 draws, before presentation switches
 * away from the 3D framebuffer. That scene ends at the switch anyway; the
 * finish only waits for it so the render texture can be read. */
static void CaptureG3Output() {
    if (!RasterTraceNow() || RasterTraceLight()) return;
    glFinish();
    // The render texture has no CPU data pointer; read the bound 3D
    // framebuffer instead. Under Vita3K the first read after a draw can
    // return the previous contents, so read again after a short pause.
    const size_t bytes = 256 * 384 * 4;
    void *pixels = malloc(bytes);
    if (pixels) {
        glReadPixels(0, 0, 256, 384, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        SDL_Delay(2);
        glReadPixels(0, 0, 256, 384, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        WriteTraceFile("gpu-g3.rgba", pixels, bytes);
        free(pixels);
    }
    fprintf(stderr, "[trace] run %llu frame %u g3 captured, swap=%d draws=%u\n",
        TraceRunId(), (unsigned int)sRenderFrame, (int)G3SIM_SwapBuffersCalledThisFrame(),
        (unsigned int)s_numG3DrawsThisFrame);
}

static void RunOffscreenProbes(BOOL isSub) {
    // Offscreen captures isolate interpolation/texture sampling from the
    // original compositor. These draws never enter the display framebuffer.
    char path[64];
    GLint savedUnit, savedProbeTexture;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &savedUnit);
    glActiveTexture(GL_TEXTURE0 + 15);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &savedProbeTexture);
    GLuint probeTexture, probeFramebuffer;
    glGenTextures(1, &probeTexture);
    glBindTexture(GL_TEXTURE_2D, probeTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 960, 544, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glGenFramebuffers(1, &probeFramebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, probeFramebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, probeTexture, 0);
    void *probePixels = malloc(960 * 544 * 4);
    if (probePixels && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
        const char *probeSources[] = {
            "#version 130\nvarying vec2 fragTexCoord; uniform sampler2D probeTexture; void main() { gl_FragColor = texture2D(probeTexture, fragTexCoord); }",
            "#version 130\nvarying vec2 fragTexCoord; uniform sampler2D probeTexture; void main() { gl_FragColor = texture2D(probeTexture, fragTexCoord); }",
            "#version 130\nvarying vec2 fragTexCoord; void main() { gl_FragColor = vec4(fragTexCoord, 0.0, 1.0); }",
            "#version 130\nvarying vec2 fragTexCoord; uniform sampler2D probeTexture; void main() { int mask = int(round(texture2D(probeTexture, fragTexCoord).r * 255.0)); gl_FragColor = vec4(float((mask & 2) != 0), float((mask & 8) != 0), float((mask & 16) != 0), 1.0); }",
            "#version 130\nvarying vec2 fragTexCoord; uniform sampler2D probeTexture; uniform int probeIndex; void main() { int mask = int(round(texture2D(probeTexture, fragTexCoord).r * 255.0)); gl_FragColor = vec4(float((mask & (1 << probeIndex)) != 0), 0.0, 0.0, 1.0); }",
            "#version 130\nvarying vec2 fragTexCoord; uniform sampler2D probeTexture; void push(vec4 p, int layer, inout vec4 f, inout int fl, inout vec4 b, inout int bl) { if(p.a <= 0.0) return; b=f; bl=fl; f=p; fl=layer; } void main() { vec4 f=vec4(0), b=vec4(0); int fl=5, bl=5; for(int i=0;i<2;++i) push(texture2D(probeTexture, fragTexCoord),i,f,fl,b,bl); gl_FragColor=f; }",
            "#version 130\nvarying vec2 fragTexCoord; uniform sampler2D probeTexture; void main() { int mask=int(round(texture2D(probeTexture,fragTexCoord).r*255.0)); gl_FragColor=vec4(float(mask)/255.0,0.0,0.0,1.0); }",
            "#version 130\nvarying vec2 fragTexCoord; uniform sampler2D probeTexture; void main() { int mask=int(floor(texture2D(probeTexture,fragTexCoord).r*255.0+0.5)); gl_FragColor=vec4(float((mask&2)!=0),float((mask&8)!=0),float((mask&16)!=0),1.0); }",
        };
        for (int probe = 1; probe <= 8; ++probe) {
            GLuint vertex = glCreateShader(GL_CG_VERTEX_SHADER_EXT), fragment = glCreateShader(GL_FRAGMENT_SHADER);
            GLuint program = glCreateProgram();
            if (!CompileNativeShader(vertex, SIM::G2VertexShader)
                || !CompileNativeShader(fragment, probeSources[probe - 1])
                || !LinkNativeProgram(program, vertex, fragment)) Vitanum_Fatal("Offscreen probe shader failed");
            glUseProgram(program);
            glUniform1i(glGetUniformLocation(program, "probeTexture"), (probe == 2 || probe == 4 || probe == 5 || probe >= 7) ? s_objWindowTexUnit : 1);
            glUniform1i(glGetUniformLocation(program, "probeIndex"), 3);
            glViewport(0, 0, 960, 544);
            glClearColor(0, 0, 0, 0);
            glClear(GL_COLOR_BUFFER_BIT);
            glViewport(120, 2, 720, 540);
            DrawScreenQuad();
            glFinish();
            glReadPixels(0, 0, 960, 544, GL_RGBA, GL_UNSIGNED_BYTE, probePixels);
            SDL_Delay(2);
            glReadPixels(0, 0, 960, 544, GL_RGBA, GL_UNSIGNED_BYTE, probePixels);
            snprintf(path, sizeof(path), "probe-%s-%d.rgba", isSub ? "sub" : "main", probe);
            FILE *file = fopen(path, "wb");
            if (file) { fwrite(probePixels, 1, 960 * 544 * 4, file); fclose(file); }
            glUseProgram(g2shaderProgramID);
            glDeleteProgram(program);
            glDeleteShader(vertex);
            glDeleteShader(fragment);
        }
    }
    free(probePixels);
    glUseProgram(g2shaderProgramID);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &probeFramebuffer);
    glDeleteTextures(1, &probeTexture);
    glBindTexture(GL_TEXTURE_2D, savedProbeTexture);
    glActiveTexture(savedUnit);
    glViewport(120, 2, 720, 540);
}

/* Records exactly what the original compositor receives for one frame: CPU
 * layers, GPU texture storage, unit bindings and every shader input. */
struct TraceUniforms {
    GLint order[4], priorities[4];
    int bldcnt, bldalpha, bldy, topScreen, dispcnt, winout, bg0as3d, masterBrightMode;
    float masterBrightFactor, backdrop[4];
};

static void SetCompositorUniforms(GLuint program, const TraceUniforms &u) {
    char name[32];
    for (int i = 0; i < 4; ++i) {
        snprintf(name, sizeof(name), "bgTexture%d", i);
        glUniform1i(glGetUniformLocation(program, name), s_bgTexUnits[i]);
        snprintf(name, sizeof(name), "objTexture%d", i);
        glUniform1i(glGetUniformLocation(program, name), s_objTexUnits[i]);
        snprintf(name, sizeof(name), "bgOrder%d", i);
        glUniform1i(glGetUniformLocation(program, name), u.order[i]);
        snprintf(name, sizeof(name), "bgPriorities%d", i);
        glUniform1i(glGetUniformLocation(program, name), u.priorities[i]);
    }
    glUniform1i(glGetUniformLocation(program, "objWindowTexture"), s_objWindowTexUnit);
    glUniform1i(glGetUniformLocation(program, "bldcnt"), u.bldcnt);
    glUniform1i(glGetUniformLocation(program, "bldalpha"), u.bldalpha);
    glUniform1i(glGetUniformLocation(program, "bldy"), u.bldy);
    glUniform1i(glGetUniformLocation(program, "topScreen"), u.topScreen);
    glUniform1i(glGetUniformLocation(program, "dispcnt"), u.dispcnt);
    glUniform1i(glGetUniformLocation(program, "winout"), u.winout);
    glUniform1i(glGetUniformLocation(program, "rasterWindows"), 1);
    glUniform1i(glGetUniformLocation(program, "bg0as3d"), u.bg0as3d);
    glUniform1i(glGetUniformLocation(program, "inMasterBrightMode"), u.masterBrightMode);
    glUniform1f(glGetUniformLocation(program, "inMasterBrightFactor"), u.masterBrightFactor);
    glUniform4f(glGetUniformLocation(program, "backdropColor"), u.backdrop[0], u.backdrop[1], u.backdrop[2], u.backdrop[3]);
}

/* Offscreen copies of the native compositor whose only change is the value
 * returned, exposing its intermediate decisions for the captured frame.
 * Variant 0 is unmodified and checks that this harness reproduces the
 * displayed result. Nothing here reaches the display framebuffer. */
static void RunCompositorDebug(const TraceUniforms &u) {
    static const char *finalLine = "return float4(rgb, outAlpha);";
    const char *outputs[] = {
        "return float4(rgb, outAlpha);",
        "return float4(float(windowMask) / 255.0, float(objPriority + 1) / 255.0, float(frontLayer) / 255.0, float(backLayer) / 255.0);",
        "return float4(effects ? 1.0 : 0.0, firstTarget ? 1.0 : 0.0, secondTarget ? 1.0 : 0.0, float(mode) / 255.0);",
        "return obj;",
        "return raster;",
        "return front;",
    };
    std::string base(SIM::G2FragmentShader);
    const size_t at = base.find(finalLine);
    if (at == std::string::npos || base.find(finalLine, at + 1) != std::string::npos) {
        fprintf(stderr, "[trace] compositor debug: final statement not found\n");
        return;
    }
    GLuint target, framebuffer;
    GLint savedUnit;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &savedUnit);
    glActiveTexture(GL_TEXTURE0 + 15);
    glGenTextures(1, &target);
    glBindTexture(GL_TEXTURE_2D, target);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 960, 544, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glActiveTexture(savedUnit);
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
    void *pixels = malloc(960 * 544 * 4);
    if (pixels && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
        for (unsigned int v = 0; v < sizeof(outputs) / sizeof(outputs[0]); ++v) {
            std::string text = base;
            text.replace(at, strlen(finalLine), outputs[v]);
            GLuint vertex = glCreateShader(GL_CG_VERTEX_SHADER_EXT);
            GLuint fragment = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
            GLuint program = glCreateProgram();
            if (!CompileNativeShader(vertex, SIM::G2VertexShader) || !CompileNativeShader(fragment, text.c_str())
                || !LinkNativeProgram(program, vertex, fragment)) {
                fprintf(stderr, "[trace] compositor debug variant %u failed to build\n", v);
            } else {
                glUseProgram(program);
                SetCompositorUniforms(program, u);
                glViewport(0, 0, 960, 544);
                glClearColor(0, 0, 0, 0);
                glClear(GL_COLOR_BUFFER_BIT);
                glViewport(VITANUM_CENTER_VIEW.x, VITANUM_CENTER_VIEW.y, VITANUM_CENTER_VIEW.width, VITANUM_CENTER_VIEW.height);
                DrawScreenQuad();
                glFinish();
                // The first read after an offscreen draw returned the
                // previous contents under Vita3K; read again after a pause.
                glReadPixels(0, 0, 960, 544, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
                SDL_Delay(2);
                glReadPixels(0, 0, 960, 544, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
                char suffix[32];
                snprintf(suffix, sizeof(suffix), "debug%u.rgba", v);
                WriteTraceFile(suffix, pixels, 960 * 544 * 4);
            }
            glUseProgram(g2shaderProgramID);
            glDeleteProgram(program);
            glDeleteShader(vertex);
            glDeleteShader(fragment);
        }
    }
    free(pixels);
    glUseProgram(g2shaderProgramID);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteTextures(1, &target);
    glViewport(VITANUM_CENTER_VIEW.x, VITANUM_CENTER_VIEW.y, VITANUM_CENTER_VIEW.width, VITANUM_CENTER_VIEW.height);
    fprintf(stderr, "[trace] compositor debug variants written\n");
}

static void CaptureRasterInputs(BOOL isSub, const GLint *order, const GLint *priorities, const float *backdrop) {
    (void)priorities; // mutated by the original sort; reconstructed from registers below
    if (!RasterTraceNow()) return;
    const size_t layerBytes = 256 * 384 * 4;
    const u8 *layers[] = {
        isSub ? bg0stex : bg0tex, isSub ? bg1stex : bg1tex,
        isSub ? bg2stex : bg2tex, isSub ? bg3stex : bg3tex,
        isSub ? oam0sTex : oam0Tex, isSub ? oam1sTex : oam1Tex,
        isSub ? oam2sTex : oam2Tex, isSub ? oam3sTex : oam3Tex,
        isSub ? objWindowsTex : objWindowTex,
    };
    const char *names[] = {"bg0", "bg1", "bg2", "bg3", "obj0", "obj1", "obj2", "obj3", "window"};
    const char *engine = isSub ? "sub" : "main";
    char suffix[64];
    for (unsigned int i = 0; i < 9; ++i) {
        snprintf(suffix, sizeof(suffix), "%s-cpu-%s.rgba", engine, names[i]);
        WriteTraceFile(suffix, layers[i], layerBytes);
    }

    // Storage of every texture the compositor can sample, by GL object.
    GLint savedUnit;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &savedUnit);
    glActiveTexture(GL_TEXTURE0 + 15);
    for (unsigned int i = 0; i < 4; ++i) {
        snprintf(suffix, sizeof(suffix), "%s-gpu-bg%u.rgba", engine, i);
        DumpTextureStorage(s_bgTextureId[i], suffix, layerBytes);
        snprintf(suffix, sizeof(suffix), "%s-gpu-obj%u.rgba", engine, i);
        DumpTextureStorage(s_objTextureId[i], suffix, layerBytes);
    }
    snprintf(suffix, sizeof(suffix), "%s-gpu-window.rgba", engine);
    DumpTextureStorage(objWindowTextureId, suffix, layerBytes);
    snprintf(suffix, sizeof(suffix), "%s-gpu-dummy.rgba", engine);
    DumpTextureStorage(dummyScreenTextureId, suffix, layerBytes);

    // Which GL object each sampler unit actually holds for this draw.
    GLint bound[10];
    for (int unit = 0; unit < 10; ++unit) {
        glActiveTexture(GL_TEXTURE0 + unit);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound[unit]);
    }
    glActiveTexture(savedUnit);
    auto textureName = [](GLint id) -> const char * {
        static const char *bgNames[] = {"bg0", "bg1", "bg2", "bg3"};
        static const char *objNames[] = {"obj0", "obj1", "obj2", "obj3", "obj4"};
        for (int i = 0; i < 4; ++i) if ((GLuint)id == s_bgTextureId[i]) return bgNames[i];
        for (int i = 0; i < 5; ++i) if ((GLuint)id == s_objTextureId[i]) return objNames[i];
        if ((GLuint)id == objWindowTextureId) return "window";
        if ((GLuint)id == dummyScreenTextureId) return "dummy";
        if ((GLuint)id == g3RenderTextureId) return "g3";
        return "other";
    };

    const u32 dispcnt = isSub ? s_reg_GXS_DB_DISPCNT : s_reg_GX_DISPCNT;
    const u16 bright = isSub ? s_reg_GXS_DB_MASTER_BRIGHT : s_reg_GX_MASTER_BRIGHT;
    const BOOL topScreen = (s_reg_GX_POWCNT >> 15) ? !isSub : isSub;
    snprintf(suffix, sizeof(suffix), "%s.json", engine);
    char path[96];
    snprintf(path, sizeof(path), "trace-%06u-%s", (unsigned int)sRenderFrame, suffix);
    FILE *file = fopen(path, "w");
    if (file) {
        fprintf(file, "{\"run\":%llu,\"frame\":%u,\"engine\":\"%s\",\"swapped\":%d,\"topScreen\":%d,",
            TraceRunId(), (unsigned int)sRenderFrame, engine, (int)SIM_GetScreensSwapped(), (int)topScreen);
        fprintf(file, "\"units\":[");
        for (int unit = 0; unit < 10; ++unit)
            fprintf(file, "%s\"%s\"", unit ? "," : "", textureName(bound[unit]));
        fprintf(file, "],\"order\":[%d,%d,%d,%d],\"priorities\":[%d,%d,%d,%d],"
            "\"backdrop\":[%.6f,%.6f,%.6f,%.6f],\"dispcnt\":%u,\"power\":%u,\"bldcnt\":%u,"
            "\"bldalpha\":%u,\"bldy\":%u,\"winout\":%u,\"bg0as3d\":%u,\"bgMode\":%u,"
            "\"masterBrightFactor\":%u,\"masterBrightMode\":%u,\"rasterWindows\":1,"
            "\"bgcnt\":[%u,%u,%u,%u],\"g3draws\":%u,\"glError\":%u}\n",
            order[0], order[1], order[2], order[3],
            (isSub ? s_reg_G2S_DB_BG0CNT : s_reg_G2_BG0CNT) & 3,
            (isSub ? s_reg_G2S_DB_BG1CNT : s_reg_G2_BG1CNT) & 3,
            (isSub ? s_reg_G2S_DB_BG2CNT : s_reg_G2_BG2CNT) & 3,
            (isSub ? s_reg_G2S_DB_BG3CNT : s_reg_G2_BG3CNT) & 3,
            backdrop[0], backdrop[1], backdrop[2], backdrop[3],
            (unsigned int)dispcnt, (unsigned int)s_reg_GX_POWCNT,
            (unsigned int)(isSub ? s_reg_G2S_DB_BLDCNT : s_reg_G2_BLDCNT),
            (unsigned int)(isSub ? s_reg_G2S_DB_BLDALPHA : s_reg_G2_BLDALPHA),
            (unsigned int)(isSub ? s_reg_G2S_DB_BLDY : s_reg_G2_BLDY),
            (unsigned int)(isSub ? s_reg_G2S_DB_WINOUT : s_reg_G2_WINOUT),
            (unsigned int)((dispcnt >> 3) & 1), (unsigned int)(dispcnt & 7),
            (unsigned int)((bright & 31) > 16 ? 16 : (bright & 31)), (unsigned int)((bright >> 14) & 3),
            (unsigned int)(isSub ? s_reg_G2S_DB_BG0CNT : s_reg_G2_BG0CNT),
            (unsigned int)(isSub ? s_reg_G2S_DB_BG1CNT : s_reg_G2_BG1CNT),
            (unsigned int)(isSub ? s_reg_G2S_DB_BG2CNT : s_reg_G2_BG2CNT),
            (unsigned int)(isSub ? s_reg_G2S_DB_BG3CNT : s_reg_G2_BG3CNT),
            (unsigned int)s_numG3DrawsThisFrame, (unsigned int)glGetError());
        fclose(file);
    }
    fprintf(stderr, "[trace] run %llu frame %u %s inputs captured\n", TraceRunId(), (unsigned int)sRenderFrame, engine);
    if (FlagFileExists("raster-probes.enabled")) RunOffscreenProbes(isSub);
    if (FlagFileExists("raster-debug.enabled")) {
        TraceUniforms u = {};
        for (int i = 0; i < 4; ++i) u.order[i] = order[i];
        u.priorities[0] = (isSub ? s_reg_G2S_DB_BG0CNT : s_reg_G2_BG0CNT) & 3;
        u.priorities[1] = (isSub ? s_reg_G2S_DB_BG1CNT : s_reg_G2_BG1CNT) & 3;
        u.priorities[2] = (isSub ? s_reg_G2S_DB_BG2CNT : s_reg_G2_BG2CNT) & 3;
        u.priorities[3] = (isSub ? s_reg_G2S_DB_BG3CNT : s_reg_G2_BG3CNT) & 3;
        u.bldcnt = isSub ? s_reg_G2S_DB_BLDCNT : s_reg_G2_BLDCNT;
        u.bldalpha = isSub ? s_reg_G2S_DB_BLDALPHA : s_reg_G2_BLDALPHA;
        u.bldy = isSub ? s_reg_G2S_DB_BLDY : s_reg_G2_BLDY;
        u.topScreen = topScreen;
        u.dispcnt = dispcnt & 0xffff;
        u.winout = isSub ? s_reg_G2S_DB_WINOUT : s_reg_G2_WINOUT;
        u.bg0as3d = (dispcnt >> 3) & 1;
        u.masterBrightMode = (bright >> 14) & 3;
        u.masterBrightFactor = (float)((bright & 31) > 16 ? 16 : (bright & 31));
        for (int i = 0; i < 4; ++i) u.backdrop[i] = backdrop[i];
        RunCompositorDebug(u);
    }
}

static std::atomic<int> sSweepCaptureIndex{-1};
extern "C" void Vitanum_RequestSweepCapture(int index) {
    sSweepCaptureIndex.store(index);
}

extern "C" int Vitanum_CaptureDemoShouldCaptureFrame(void);
extern "C" void Vitanum_CaptureDemoRecordFrame(const u8 *rgba960x544);

static void CaptureBootFrame() {
    if (Vitanum_CaptureDemoShouldCaptureFrame()) {
        static std::vector<u8> sDemoPixels;
        if (sDemoPixels.size() != 960 * 544 * 4) sDemoPixels.resize(960 * 544 * 4);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glReadPixels(0, 0, 960, 544, GL_RGBA, GL_UNSIGNED_BYTE, sDemoPixels.data());
        glFinish();
        SDL_Delay(2);
        glReadPixels(0, 0, 960, 544, GL_RGBA, GL_UNSIGNED_BYTE, sDemoPixels.data());
        Vitanum_CaptureDemoRecordFrame(sDemoPixels.data());
        return;
    }
    const u32 frame = sRenderFrame;
    const bool traced = RasterTraceNow();
    const int sweepIndex = sSweepCaptureIndex.exchange(-1);
    if (sweepIndex < 0 && !CaptureBootEnabled()) return;
    FILE *qaRequest = (sweepIndex < 0) ? fopen("qa-capture.request","rb") : nullptr;
    const bool qaCapture = qaRequest != nullptr;
    if (qaRequest) fclose(qaRequest);
    if (sweepIndex < 0 && !qaCapture && !traced && frame != 1 && frame != 30 && frame != 60 && frame != 300 && frame != 900
        && frame != 1800 && frame != 3600 && frame != 6000) return;
    const size_t bytes = 960 * 544 * 4;
    void *pixels = malloc(bytes);
    if (!pixels) return;
    glReadPixels(0, 0, 960, 544, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    // A single read can return the framebuffer while the emulator is still
    // drawing it (the composition quad's second triangle appears partially,
    // as a stepped diagonal region at the lower right). Wait for the GPU and
    // read again so every capture shows the finished frame.
    glFinish();
    SDL_Delay(2);
    glReadPixels(0, 0, 960, 544, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    fprintf(stderr, "[frame %u] GL error=0x%x display=0x%x/0x%x brightness=0x%x/0x%x power=0x%x\n",
        (unsigned int)frame, (unsigned int)glGetError(),
        (unsigned int)s_reg_GX_DISPCNT, (unsigned int)s_reg_GXS_DB_DISPCNT,
        (unsigned int)s_reg_GX_MASTER_BRIGHT, (unsigned int)s_reg_GXS_DB_MASTER_BRIGHT,
        (unsigned int)s_reg_GX_POWCNT);
    if (traced) WriteTraceFile("display.rgba", pixels, bytes);
    char pending[64], finalName[64];
    if (sweepIndex >= 0) snprintf(finalName, sizeof(finalName), "sweep-%05d.rgba", sweepIndex);
    else if (qaCapture) snprintf(finalName,sizeof(finalName),"qa-current.rgba");
    else snprintf(finalName, sizeof(finalName), "frame-%06u.rgba", (unsigned int)frame);
    snprintf(pending, sizeof(pending), "%s.pending", finalName);
    FILE *file = fopen(pending, "wb");
    if (file) {
        bool ok = fwrite(pixels, 1, bytes, file) == bytes;
        ok = fclose(file) == 0 && ok;
        // Vita's rename need not replace an existing file. These fixed-name
        // captures are diagnostic outputs owned by this test.
        if (ok) {
            remove(finalName);
            if (rename(pending, finalName) == 0) {
                Vitanum_Log(finalName);
                if (qaCapture) remove("qa-capture.request");
            }
            else Vitanum_Log("unable to publish diagnostic framebuffer capture");
        }
    }
    free(pixels);
    FlushTraceFiles();
}
