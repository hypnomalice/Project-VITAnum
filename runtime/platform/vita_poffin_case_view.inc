static void DrawPoffinCasePaper(bool mainTop)
{
    // Repeat the original seamless BG3 cell before sprite and menu compositing.
    static constexpr int tile = 80, y0 = 50, height = 544 - y0;
    constexpr int rows = (height + tile - 1) / tile;
    static const auto makeMesh = [](float halfTop) {
        std::array<float, 12 * rows * 30> vertices{};
        size_t offset = 0;
        constexpr float u0 = 208.0f / 256.0f, u1 = 240.0f / 256.0f;
        const float v0 = halfTop - 128.0f / 384.0f;
        for (int y = 0; y < height; y += tile) {
            const int end = std::min(y + tile, height);
            const float top = 1.0f - 2.0f * y / height;
            const float bottom = 1.0f - 2.0f * end / height;
            const float v1 = v0 - 32.0f * (end - y) / (tile * 384.0f);
            for (int x = 0; x < 960; x += tile) {
                const float left = -1.0f + 2.0f * x / 960;
                const float right = left + 2.0f * tile / 960;
                const float quad[] = {left,bottom,0,u0,v1, left,top,0,u0,v0, right,bottom,0,u1,v1,
                    right,bottom,0,u1,v1, left,top,0,u0,v0, right,top,0,u1,v0};
                std::copy_n(quad, 30, vertices.data() + offset);
                offset += 30;
            }
        }
        return vertices;
    };
    static const auto upper = makeMesh(1.0f), lower = makeMesh(0.5f);
    const auto &mesh = mainTop ? upper : lower;
    FastBlitTexturedTriangles(s_bgTextureId[3], 0, 0, 960, height, mesh.data(), mesh.size() / 5, false);
}

static void BlitPoffinCaseArt(GLuint texture, VitanumViewport from, VitanumViewport to,
    bool spokes = false, bool topHalf = false)
{
    // Expose the paper behind the wicker edges and the five original links between filters.
    static GLuint program;
    static GLint textureLocation, casingLocation;
    if (!program) {
        const char *vertex =
            "void main(float3 position : POSITION, float2 texCoord : TEXCOORD0, out float4 p : POSITION, out float2 uv : TEXCOORD0) {"
            " p=float4(position.xy,0,1); uv=texCoord; }";
        const char *fragment = R"cg(
            sampler2D sourceTexture;
            float spokesOnly;
            float4 main(float2 uv : TEXCOORD0) : COLOR0 {
                float4 color=tex2D(sourceTexture,uv);
                float3 rgb=color.rgb*255.0;
                bool pink=abs(rgb.r-217.0)<0.6 && abs(rgb.b-217.0)<0.6;
                if (spokesOnly>0.5) {
                    if (!pink || rgb.g<153.5 || rgb.g>161.5) return float4(0,0,0,0);
                } else {
                    if (pink && (abs(rgb.g-161.0)<0.6 || abs(rgb.g-175.0)<0.6 || abs(rgb.g-182.0)<0.6 || abs(rgb.g-196.0)<0.6)) return float4(0,0,0,0);
                    if (uv.y>1.0-22.0/192.0 && rgb.g>216.4 && rgb.b>216.4 && rgb.r>167.4) return float4(0,0,0,0);
                }
                return color;
            }
        )cg";
        const GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT), fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
        program = glCreateProgram();
        if (!CompileNativeShader(vs, vertex) || !CompileNativeShader(fs, fragment) || !LinkNativeProgram(program, vs, fs))
            Vitanum_Fatal("Poffin Case shader failed");
        glDeleteShader(vs);
        glDeleteShader(fs);
        textureLocation = glGetUniformLocation(program, "sourceTexture");
        casingLocation = glGetUniformLocation(program, "spokesOnly");
    }
    const float l = from.x / 256.0f, r = (from.x + from.width) / 256.0f;
    const float sourceTop = spokes && !topHalf ? 0.5f : 1.0f;
    const float sourceHeight = spokes ? 384.0f : 192.0f;
    const float t = sourceTop - from.y / sourceHeight, b = sourceTop - (from.y + from.height) / sourceHeight;
    const float quad[] = {-1,-1,0,l,b, -1,1,0,l,t, 1,-1,0,r,b,
                           1,-1,0,r,b, -1,1,0,l,t, 1,1,0,r,t};
    glViewport(to.x, 544-to.y-to.height, to.width, to.height);
    glUseProgram(program);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glUniform1i(textureLocation, 0);
    glUniform1f(casingLocation, spokes ? 1.0f : 0.0f);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5*sizeof(float), quad);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5*sizeof(float), quad+3);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glDisable(GL_BLEND);
}

static void PresentPoffinCaseView(int mode)
{
    const bool feeding = mode == VITANUM_POFFIN_VIEW_FEED;
    const bool mainTop = (s_reg_GX_POWCNT & 0x8000u) != 0;
    EnsureWideMenuTargets();
    sWideMenuSlot = (sWideMenuSlot + 1) % 3;
    sWideMenuRaster = 0;
    DrawEngine(FALSE);
    sWideMenuRaster = -1;

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    const GLuint main = sWideMenuTextures[0][sWideMenuSlot];
    if (feeding) {
        // Keep native movement and zoom on the sprite layer. The rings and reaction have separate viewports.
        BlitPCRegion(s_bgTextureId[2], mainTop, 0, 22, 256, 145, 0, 0, 960, 544);
        ScratchBlit(main, {0,0,256,192}, {-40,-136,1024,768}, true);
        BlitPCRegion(s_bgTextureId[1], mainTop, 0, 144, 256, 48, 164, 378, 632, 112);
    } else {
        DrawPoffinCasePaper(mainTop);
        ScratchBlit(main, {244,0,8,19}, {0,0,960,52});
        ScratchBlit(main, {0,0,95,18}, {26,2,254,48});
        BlitPoffinCaseArt(main, {3,17,202,129}, {24,78,518,328});
        BlitPoffinCaseArt(main, {0,145,200,47}, {26,404,512,120});
        if (sPoffinCasePreviewVisible)
            BlitPCRegion(s_objTextureId[1], mainTop, 206, 56, 50, 49, 692, 89, 130, 119);

        glUseProgram(g2shaderProgramID);
        sWideMenuRaster = 1;
        DrawEngine(TRUE);
        sWideMenuRaster = -1;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        const GLuint sub = sWideMenuTextures[1][sWideMenuSlot];
        const VitanumViewport from{VITANUM_POFFIN_FILTER_DS_X, VITANUM_POFFIN_FILTER_DS_Y,
            VITANUM_POFFIN_FILTER_DS_W, VITANUM_POFFIN_FILTER_DS_H};
        const VitanumViewport to{VITANUM_POFFIN_FILTER_X, VITANUM_POFFIN_FILTER_Y,
            VITANUM_POFFIN_FILTER_W, VITANUM_POFFIN_FILTER_H};
        BlitPoffinCaseArt(s_bgTextureId[1], from, to, true, !mainTop);
        ScratchBlit(sub, from, to, true);
        ScratchBlit(sub, {48,0,160,22}, {569,501,360,40}, true);

        // These original windows sit over the case. Their input stays in the game's menu handlers.
        if (mode == VITANUM_POFFIN_VIEW_ACTION) {
            BlitPoffinCaseArt(main, {204,132,52,60}, {824,52,132,153});
        } else if (mode == VITANUM_POFFIN_VIEW_DISCARD) {
            BlitPoffinCaseArt(main, {204,100,52,43}, {736,302,132,109});
            BlitPoffinCaseArt(main, {0,144,256,48}, {162,415,636,119});
        }
    }
    DrawNativeMenuFade();
    sFast3DHandled = true;
}
