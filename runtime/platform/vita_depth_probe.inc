/* Opt-in synthetic test: no ROM graphics and no changes to the game camera. */
static void DepthProbeDraw(GLuint vao, GLuint buffer, float z, float red, float green, float blue)
{
    const G3SIM_Vertex_t vertices[6] = {
        {-1,-1,z,1,0,0,red,green,blue,1}, {1,-1,z,1,0,0,red,green,blue,1},
        {1,1,z,1,0,0,red,green,blue,1}, {1,1,z,1,0,0,red,green,blue,1},
        {-1,1,z,1,0,0,red,green,blue,1}, {-1,-1,z,1,0,0,red,green,blue,1}
    };
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STREAM_DRAW);
    for (unsigned i = 0; i < 3; ++i) glEnableVertexAttribArray(i);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(*vertices), (void *)offsetof(G3SIM_Vertex_t, x));
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(*vertices), (void *)offsetof(G3SIM_Vertex_t, s));
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(*vertices), (void *)offsetof(G3SIM_Vertex_t, r));
    glDrawArrays(GL_TRIANGLES, 0, 6);
}

static void RunDepthContractProbe()
{
    FILE *enabled = fopen("depth-contract.enabled", "rb");
    if (!enabled) return;
    fclose(enabled);
    FILE *report = fopen("depth-contract.json", "w");
    if (!report) return;

    GLint savedProgram, savedFramebuffer, savedViewport[4];
    glGetIntegerv(GL_CURRENT_PROGRAM, &savedProgram);
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &savedFramebuffer);
    glGetIntegerv(GL_VIEWPORT, savedViewport);
    const GLboolean savedBlend = glIsEnabled(GL_BLEND);
    const GLboolean savedDepth = glIsEnabled(GL_DEPTH_TEST);
    const GLboolean savedCull = glIsEnabled(GL_CULL_FACE);
    GLuint vao, buffer;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &buffer);
    glUseProgram(sG3ZProgram);
    glUniform1i(glGetUniformLocation(sG3ZProgram, "useTexture"), 0);
    glUniform1i(glGetUniformLocation(sG3ZProgram, "useFog"), 0);
    glUniform1i(glGetUniformLocation(sG3ZProgram, "polygonMode"), 0);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glClearColor(0, 0, 0, 0);
    fputs("{\"scope\":\"synthetic G3 depth across framebuffer switches\",\"cases\":[", report);
    for (unsigned test = 0; test < 3; ++test) {
        const bool preserve = test != 0;
        const bool clearAgain = test == 2;
        vglSetFramebufferStoreLoadMode(g3FrameBuffer, preserve, preserve);
        glBindFramebuffer(GL_FRAMEBUFFER, g3FrameBuffer);
        glViewport(0, 192, 32, 32);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        DepthProbeDraw(vao, buffer, -0.5f, 0.8f, 0, 0); // Near red geometry.

        // A real draw on another target ends the first 3D render pass.
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, 32, 32);
        DepthProbeDraw(vao, buffer, 0, 0, 0, 0.8f);

        glBindFramebuffer(GL_FRAMEBUFFER, g3FrameBuffer);
        glViewport(0, 192, 32, 32);
        if (clearAgain) glClear(GL_DEPTH_BUFFER_BIT);
        DepthProbeDraw(vao, buffer, 0.5f, 0, 0.8f, 0); // Far green must fail unless cleared.
        unsigned char pixel[4] = {};
        glFinish();
        glReadPixels(16, 208, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        SDL_Delay(2);
        glReadPixels(16, 208, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        GLenum error = glGetError();
        fprintf(report, "%s{\"storeLoad\":%s,\"clearAgain\":%s,\"rgba\":[%u,%u,%u,%u],\"glError\":%u}",
            test ? "," : "", preserve ? "true" : "false", clearAgain ? "true" : "false",
            pixel[0], pixel[1], pixel[2], pixel[3], (unsigned)error);
        fprintf(stderr, "[depth probe] preserve=%u clear=%u rgba=%u,%u,%u,%u error=%u\n",
            (unsigned)preserve, (unsigned)clearAgain, pixel[0], pixel[1], pixel[2], pixel[3], (unsigned)error);
    }
    fputs("]}\n", report);
    fclose(report);

    vglSetFramebufferStoreLoadMode(g3FrameBuffer, GL_TRUE, GL_TRUE);
    glBindFramebuffer(GL_FRAMEBUFFER, g3FrameBuffer);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glBindFramebuffer(GL_FRAMEBUFFER, savedFramebuffer);
    glViewport(savedViewport[0], savedViewport[1], savedViewport[2], savedViewport[3]);
    glUseProgram(savedProgram);
    (savedBlend ? glEnable : glDisable)(GL_BLEND);
    (savedDepth ? glEnable : glDisable)(GL_DEPTH_TEST);
    (savedCull ? glEnable : glDisable)(GL_CULL_FACE);
    glBindVertexArray(0);
    glDeleteBuffers(1, &buffer);
    glDeleteVertexArrays(1, &vao);
}
