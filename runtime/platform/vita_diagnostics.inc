/* Opt-in development captures; never changes the displayed game viewport. */
static bool CaptureBootEnabled() {
    static const bool enabled = [] {
        FILE *flag = fopen("capture.enabled", "rb");
        if (!flag) return false;
        fclose(flag);
        return true;
    }();
    return enabled;
}

static void CaptureRasterInputs(BOOL isSub, const GLint *order, const GLint *priorities, const float *backdrop) {
    if (sRenderFrame != 60 || !CaptureBootEnabled()) return;
    FILE *traceFlag = fopen("raster-trace.enabled", "rb");
    if (!traceFlag) return;
    fclose(traceFlag);
    const u8 *layers[] = {
        isSub ? bg0stex : bg0tex, isSub ? bg1stex : bg1tex,
        isSub ? bg2stex : bg2tex, isSub ? bg3stex : bg3tex,
        isSub ? oam0sTex : oam0Tex, isSub ? oam1sTex : oam1Tex,
        isSub ? oam2sTex : oam2Tex, isSub ? oam3sTex : oam3Tex,
        isSub ? objWindowsTex : objWindowTex,
    };
    const char *names[] = {"bg0", "bg1", "bg2", "bg3", "obj0", "obj1", "obj2", "obj3", "window"};
    char path[64];
    for (unsigned int i = 0; i < 9; ++i) {
        snprintf(path, sizeof(path), "raster-%s-%s.rgba", isSub ? "sub" : "main", names[i]);
        FILE *file = fopen(path, "wb");
        if (file) { fwrite(layers[i], 1, 256 * 384 * 4, file); fclose(file); }
    }
    GLint savedTexture;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &savedTexture);
    const GLuint gpuTextures[] = {s_bgTextureId[1], s_bgTextureId[3], dummyScreenTextureId, objWindowTextureId};
    const char *gpuNames[] = {"bg1", "bg3", "dummy", "window"};
    for (unsigned int i = 0; i < 4; ++i) {
        glBindTexture(GL_TEXTURE_2D, gpuTextures[i]);
        const void *pixels = vglGetTexDataPointer(GL_TEXTURE_2D);
        snprintf(path, sizeof(path), "gpu-%s-%s.rgba", isSub ? "sub" : "main", gpuNames[i]);
        FILE *file = pixels ? fopen(path, "wb") : nullptr;
        if (file) { fwrite(pixels, 1, 256 * 384 * 4, file); fclose(file); }
    }
    glBindTexture(GL_TEXTURE_2D, savedTexture);
    fprintf(stderr, "[raster] attributes %d/%d samplers %d/%d window %d\n",
        glGetAttribLocation(g2shaderProgramID, "position"), glGetAttribLocation(g2shaderProgramID, "texCoord"),
        glGetUniformLocation(g2shaderProgramID, "bgTexture1"), glGetUniformLocation(g2shaderProgramID, "bgTexture3"),
        glGetUniformLocation(g2shaderProgramID, "objWindowTexture"));
    // Offscreen captures isolate interpolation/texture sampling from the
    // original compositor. These draws never enter the display framebuffer.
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
    snprintf(path, sizeof(path), "raster-%s.json", isSub ? "sub" : "main");
    FILE *file = fopen(path, "w");
    if (file) {
        fprintf(file, "{\"order\":[%d,%d,%d,%d],\"priorities\":[%d,%d,%d,%d],\"backdrop\":[%.6f,%.6f,%.6f,%.6f],\"dispcnt\":%u,\"power\":%u,\"bldcnt\":%u,\"bldalpha\":%u,\"bldy\":%u,\"brightness\":%u,\"winout\":%u}\n",
            order[0], order[1], order[2], order[3],
            (isSub ? s_reg_G2S_DB_BG0CNT : s_reg_G2_BG0CNT) & 3,
            (isSub ? s_reg_G2S_DB_BG1CNT : s_reg_G2_BG1CNT) & 3,
            (isSub ? s_reg_G2S_DB_BG2CNT : s_reg_G2_BG2CNT) & 3,
            (isSub ? s_reg_G2S_DB_BG3CNT : s_reg_G2_BG3CNT) & 3,
            backdrop[0], backdrop[1], backdrop[2], backdrop[3],
            (unsigned int)(isSub ? s_reg_GXS_DB_DISPCNT : s_reg_GX_DISPCNT), (unsigned int)s_reg_GX_POWCNT,
            (unsigned int)(isSub ? s_reg_G2S_DB_BLDCNT : s_reg_G2_BLDCNT),
            (unsigned int)(isSub ? s_reg_G2S_DB_BLDALPHA : s_reg_G2_BLDALPHA),
            (unsigned int)(isSub ? s_reg_G2S_DB_BLDY : s_reg_G2_BLDY),
            (unsigned int)(isSub ? s_reg_GXS_DB_MASTER_BRIGHT : s_reg_GX_MASTER_BRIGHT),
            (unsigned int)(isSub ? s_reg_G2S_DB_WINOUT : s_reg_G2_WINOUT));
        fclose(file);
    }
}

static void CaptureBootFrame() {
    const u32 frame = sRenderFrame;
    if (!CaptureBootEnabled() || (frame != 1 && frame != 30 && frame != 60 && frame != 300 && frame != 900
        && frame != 1800 && frame != 3600 && frame != 6000)) return;
    const size_t bytes = 960 * 544 * 4;
    void *pixels = malloc(bytes);
    if (!pixels) return;
    glReadPixels(0, 0, 960, 544, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    fprintf(stderr, "[frame %u] GL error=0x%x display=0x%x/0x%x brightness=0x%x/0x%x power=0x%x\n",
        (unsigned int)frame, (unsigned int)glGetError(),
        (unsigned int)s_reg_GX_DISPCNT, (unsigned int)s_reg_GXS_DB_DISPCNT,
        (unsigned int)s_reg_GX_MASTER_BRIGHT, (unsigned int)s_reg_GXS_DB_MASTER_BRIGHT,
        (unsigned int)s_reg_GX_POWCNT);
    char pending[64], finalName[64];
    snprintf(finalName, sizeof(finalName), "frame-%06u.rgba", (unsigned int)frame);
    snprintf(pending, sizeof(pending), "%s.pending", finalName);
    FILE *file = fopen(pending, "wb");
    if (file) {
        bool ok = fwrite(pixels, 1, bytes, file) == bytes;
        ok = fclose(file) == 0 && ok;
        // Vita's rename need not replace an existing file. These fixed-name
        // captures are diagnostic outputs owned by this test.
        if (ok) {
            remove(finalName);
            if (rename(pending, finalName) == 0) Vitanum_Log(finalName);
            else Vitanum_Log("unable to publish diagnostic framebuffer capture");
        }
    }
    free(pixels);
}
