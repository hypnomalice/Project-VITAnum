#include "press_start.h"

static std::atomic<bool> sPressStartActive{false};
static std::atomic<bool> sPressStartPrompt{false};

extern "C" void Vitanum_ShowPressStart(int active, int showPrompt)
{
    sPressStartPrompt.store(showPrompt != 0);
    sPressStartActive.store(active != 0);
}

struct PressStartBounds { int left, top, right, bottom; };

static PressStartBounds FindTitleInk(const VitanumTitleImage &image, int top, int bottom, bool lightOnly)
{
    PressStartBounds bounds{image.width, bottom, 0, top};
    for (int y = top; y < bottom; ++y) {
        for (int x = 0; x < image.width; ++x) {
            const uint32_t pixel = image.pixels[y * image.width + x];
            if (!pixel || (lightOnly && (pixel & 0x00f8f8f8u) < 0x00181818u)) continue;
            bounds.left = std::min(bounds.left, x);
            bounds.top = std::min(bounds.top, y);
            bounds.right = std::max(bounds.right, x + 1);
            bounds.bottom = std::max(bounds.bottom, y + 1);
        }
    }
    return bounds;
}

static void PaintTitleImage(uint32_t *canvas, const VitanumTitleImage &image, PressStartBounds ink,
    int top, int width, int height, bool lightOnly)
{
    if (ink.left >= ink.right || ink.top >= ink.bottom || width <= 0 || width > 960 || height <= 0 || top < 0) return;
    const int left = (960 - width) / 2;
    for (int y = 0; y < height && top + y < 544; ++y) {
        const int sourceY = ink.top + y * (ink.bottom - ink.top) / height;
        for (int x = 0; x < width; ++x) {
            const int sourceX = ink.left + x * (ink.right - ink.left) / width;
            const uint32_t pixel = image.pixels[sourceY * image.width + sourceX];
            if (pixel && (!lightOnly || (pixel & 0x00f8f8f8u) >= 0x00181818u))
                canvas[(top + y) * 960 + left + x] = pixel;
        }
    }
}

static GLuint sPressStartArtTexture;
static unsigned sPressStartArtRevision;

static bool UploadPressStartArt()
{
    const VitanumTitleArt *art = Vitanum_GetPressStartArt();
    if (!art->revision) return false;
    if (sPressStartArtRevision == art->revision) return true;
    uint32_t *pixels = (uint32_t *)calloc(960u * 544u, sizeof(uint32_t));
    if (!pixels) return false;

    constexpr int logoTop = 152, logoWidth = 416;
    const PressStartBounds logoInk = FindTitleInk(art->logo, 0, art->logo.height, false);
    const int logoHeight = (logoInk.bottom - logoInk.top) * logoWidth / std::max(1, logoInk.right - logoInk.left);
    constexpr int radius = 4, logoLeft = (960 - logoWidth) / 2;
    // The outline scans one radius outside its band, including the lower edge.
    if (logoHeight <= 0 || logoTop + logoHeight + 2 * radius > 544) {
        free(pixels);
        return false;
    }
    PaintTitleImage(pixels, art->logo, logoInk, logoTop, logoWidth, logoHeight, false);

    // Smooth white coverage outside the tile art. Test only original opaque
    // pixels so computed outline pixels never feed back into the contour.
    for (int y = logoTop - radius; y < logoTop + logoHeight + radius; ++y) {
        for (int x = logoLeft - radius; x < logoLeft + logoWidth + radius; ++x) {
            uint32_t &pixel = pixels[y * 960 + x];
            if (pixel) continue;
            int distanceSquared = (radius + 1) * (radius + 1);
            for (int dy = -radius; dy <= radius; ++dy) {
                for (int dx = -radius; dx <= radius; ++dx) {
                    const int distance = dx * dx + dy * dy;
                    if (distance < distanceSquared && (pixels[(y + dy) * 960 + x + dx] >> 24) == 255)
                        distanceSquared = distance;
                }
            }
            if (distanceSquared <= radius * radius) {
                const unsigned opacity = (unsigned)(254.0f * std::min(1.0f, 4.5f - sqrtf((float)distanceSquared)));
                pixel = (opacity << 24) | 0x00ffffffu;
            }
        }
    }

    const PressStartBounds promptInk = FindTitleInk(art->prompt, 0, art->prompt.height, false);
    PaintTitleImage(pixels, art->prompt, promptInk, 446, 118, 18, false);

    const auto &credit = art->copyright;
    const PressStartBounds all = FindTitleInk(credit, 0, credit.height, true);
    // Keep every stroke of the original 8px lettering. Only compress
    // the empty rows between lines, centering each line on its own ink.
    const int lines = (all.bottom - all.top + 15) / 16;
    for (int i = 0; i < lines; ++i) {
        const int row = all.top + i * 16;
        const PressStartBounds line = FindTitleInk(credit, row, std::min(row + 8, all.bottom), true);
        PaintTitleImage(pixels, credit, line, 531 - (lines - i - 1) * 13,
            line.right - line.left, line.bottom - line.top, true);
    }

    glActiveTexture(GL_TEXTURE0);
    if (!sPressStartArtTexture) glGenTextures(1, &sPressStartArtTexture);
    glBindTexture(GL_TEXTURE_2D, sPressStartArtTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 960, 544, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    free(pixels);
    sPressStartArtRevision = art->revision;
    return true;
}

static void DrawPressStartGiratina()
{
    static GLuint program;
    if (!program) {
        const char *vertex = "void main(float3 position : POSITION, float2 texCoord : TEXCOORD0,"
            "out float4 p : POSITION, out float2 uv : TEXCOORD0, out float y : TEXCOORD1) {"
            "p=float4(position.xy,0,1); uv=texCoord; y=position.y; }";
        const char *fragment = "sampler2D sceneTex;"
            "float4 main(float2 uv : TEXCOORD0, float y : TEXCOORD1) : COLOR0 {"
            "float fade=smoothstep(-.83,.29,y)*.89;"
            "return float4(float3(.014,.003,.006)+tex2D(sceneTex,uv).rgb*fade,1); }";
        const GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT), fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
        program = glCreateProgram();
        if (!CompileNativeShader(vs, vertex) || !CompileNativeShader(fs, fragment) || !LinkNativeProgram(program, vs, fs))
            Vitanum_Fatal("Press Start geometry shader failed");
        glDeleteShader(vs);
        glDeleteShader(fs);
    }

    const float lo = (s_reg_GX_POWCNT & 0x8000u) ? .5f : 0.f;
    const float hi = lo + .5f;
    const float quad[] = {-1,-1,0,0,lo, -1,1,0,0,hi, 1,-1,0,1,lo,
                           1,-1,0,1,lo, -1,1,0,0,hi, 1,1,0,1,hi};
    glViewport(56, 19, 848, 589);
    glUseProgram(program);
    const GLint texture = glGetUniformLocation(program, "sceneTex");
    if (texture >= 0) glUniform1i(texture, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g3RenderTextureId);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), quad);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), quad + 3);
    glDrawArrays(GL_TRIANGLES, 0, 6);
}

static void PresentPressStart()
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glViewport(0, 0, 960, 544);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glClearColor(.014f, .003f, .006f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    DrawPressStartGiratina();
    if (UploadPressStartArt()) {
        if (sPressStartPrompt.load()) {
            FastBlitBattleQuad(sPressStartArtTexture, 0, 0, 960, 544, 0, 1, 1, 0, true);
        } else {
            FastBlitBattleQuad(sPressStartArtTexture, 0, 544 - 446, 960, 446, 0, 1, 446.f / 544.f, 0, true);
            FastBlitBattleQuad(sPressStartArtTexture, 0, 0, 960, 544 - 464, 0, 1, 1, 464.f / 544.f, true);
        }
    }
    DrawNativeMenuFade();
}

static void ReleasePressStartTexture()
{
    if (!sPressStartArtTexture) return;
    glDeleteTextures(1, &sPressStartArtTexture);
    sPressStartArtTexture = 0;
    sPressStartArtRevision = 0;
}
