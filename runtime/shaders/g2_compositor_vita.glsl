#version 130

// Vita form of the original libntr G2 compositor (shaders/g2_fragment.glsl).
//
// The original resolves priorities with loops, early-continue, inout helper
// functions, integer bit operations and dynamically selected samplers. On
// the Vita path, that structure compiled to output that differed from the
// identical inputs replayed through the original shader (see
// docs/RENDERING-INVESTIGATION.md): tile-shaped regions of undefined
// values. This version computes exactly the same function in straight-line
// form: every layer is sampled once with a constant sampler, the four
// priority steps are unrolled, layer pushes are selects, and register
// fields are extracted with exact power-of-two float arithmetic.
//
// tools/generate_vita_shaders.py refuses to build if the original changes,
// and tools/check_vita_compositor.py compares this program against the
// original on randomized inputs. Scalar uniforms are floats; VitaGL
// converts the integer values the original frontend uploads.

uniform sampler2D bgTexture0;
uniform sampler2D bgTexture1;
uniform sampler2D bgTexture2;
uniform sampler2D bgTexture3;
uniform sampler2D objTexture0;
uniform sampler2D objTexture1;
uniform sampler2D objTexture2;
uniform sampler2D objTexture3;
uniform sampler2D objWindowTexture;
uniform float bgOrder0;
uniform float bgOrder1;
uniform float bgOrder2;
uniform float bgOrder3;
uniform float bgPriorities0;
uniform float bgPriorities1;
uniform float bgPriorities2;
uniform float bgPriorities3;
uniform float bldcnt;
uniform float bldalpha;
uniform float bldy;
uniform float topScreen;
uniform vec4 backdropColor;
uniform float dispcnt;
uniform float winout;
uniform float rasterWindows;
uniform float bg0as3d;
uniform float inMasterBrightFactor;
uniform float inMasterBrightMode;
uniform float directAreaScaling;
uniform float widescreenMode;
uniform float uiOverlayOnly;

varying vec2 fragTexCoord;

// floor(value / 2^n) for a nonnegative integer value and an exact power of
// two; both are exactly representable, so the quotient and floor are exact.
float Vitanum_field(float value, float power, float range) {
    float shifted = floor(value / power);
    return shifted - range * floor(shifted / range);
}
float Vitanum_bit(float value, float power) { return Vitanum_field(value, power, 2.0); }
// 2^n for a small nonnegative integer n (layer IDs 0..5).
float Vitanum_pow2(float n) {
    return n < 0.5 ? 1.0 : (n < 1.5 ? 2.0 : (n < 2.5 ? 4.0 : (n < 3.5 ? 8.0 : (n < 4.5 ? 16.0 : 32.0))));
}
float Vitanum_select(float index, float a, float b, float c, float d) {
    return index < 0.5 ? a : (index < 1.5 ? b : (index < 2.5 ? c : d));
}
vec4 Vitanum_selectColor(float index, vec4 a, vec4 b, vec4 c, vec4 d) {
    return index < 0.5 ? a : (index < 1.5 ? b : (index < 2.5 ? c : d));
}
float Vitanum_round(float value) { return floor(value + 0.5); }

void main()
{
    if((topScreen > 0.5 && fragTexCoord.t < 0.5)
        || (topScreen < 0.5 && fragTexCoord.t >= 0.5)) discard;

    vec2 uv2d = widescreenMode > 0.5
        ? vec2((fragTexCoord.x - 0.125) / 0.75, fragTexCoord.y)
        : fragTexCoord;
    bool in2D = widescreenMode < 0.5 || (uv2d.x >= 0.0 && uv2d.x <= 1.0);
    vec2 uv2dSafe = vec2(clamp(uv2d.x, 0.0, 1.0), uv2d.y);

    // DS hardware WIN0/WIN1 use half-open [x1, x2) where x2=255 covers pixels 0..254
    // (pixel 255 is outside!). Clamp the widescreen window sample to [0.002, 0.994]
    // (pixels 0..254) so full-width DS windows (like HM cut-ins) extend symmetrically
    // to both left and right 16:9 edges instead of clipping at x=840.
    vec2 uvWinSafe = widescreenMode > 0.5
        ? vec2(clamp(uv2d.x, 0.002, 0.994), uv2d.y)
        : uv2dSafe;
    vec4 raster = texture2D(objWindowTexture, uvWinSafe);
    bool objWindowEnabled = Vitanum_bit(dispcnt, 32768.0) > 0.5;
    bool inside = in2D && raster.a > 0.0;
    float windowMask = objWindowEnabled ? Vitanum_field(winout, inside ? 256.0 : 1.0, 64.0) : 63.0;
    windowMask = rasterWindows != 0.0 ? Vitanum_round(raster.r * 255.0) : windowMask;
    bool effects = Vitanum_bit(windowMask, 32.0) > 0.5;

    // Only the winning OBJ is visible: the lowest priority index with
    // coverage, exactly as the original reverse loop's last assignment.
    vec4 o0 = texture2D(objTexture0, uv2dSafe);
    vec4 o1 = texture2D(objTexture1, uv2dSafe);
    vec4 o2 = texture2D(objTexture2, uv2dSafe);
    vec4 o3 = texture2D(objTexture3, uv2dSafe);
    o0 = in2D ? o0 : vec4(0.0);
    o1 = in2D ? o1 : vec4(0.0);
    o2 = in2D ? o2 : vec4(0.0);
    o3 = in2D ? o3 : vec4(0.0);
    vec4 obj = o3.a > 0.0 ? o3 : vec4(0.0);
    float objPriority = o3.a > 0.0 ? 3.0 : -1.0;
    obj = o2.a > 0.0 ? o2 : obj;
    objPriority = o2.a > 0.0 ? 2.0 : objPriority;
    obj = o1.a > 0.0 ? o1 : obj;
    objPriority = o1.a > 0.0 ? 1.0 : objPriority;
    obj = o0.a > 0.0 ? o0 : obj;
    objPriority = o0.a > 0.0 ? 0.0 : objPriority;
    bool objEnabled = Vitanum_bit(windowMask, 16.0) > 0.5;
    obj = objEnabled ? obj : vec4(0.0);
    objPriority = objEnabled ? objPriority : -1.0;

    // BG0 as 3D keeps the original per-line horizontal scroll and leaves
    // the wrapped half transparent.
    vec2 uv0 = bg0as3d != 0.0 ? fragTexCoord : uv2dSafe;
    // Prevent GL_LINEAR vertical bleed across the top/bottom screen boundary in g3RenderTextureId.
    float g3MinY = topScreen > 0.5 ? 0.5015 : 0.0015;
    float g3MaxY = topScreen > 0.5 ? 0.9985 : 0.4985;
    uv0.y = bg0as3d != 0.0 ? clamp(uv0.y, g3MinY, g3MaxY) : uv0.y;
    float offset = Vitanum_round(raster.g * 255.0) + Vitanum_round(raster.b * 255.0) * 256.0;
    float scrolledX = uv0.x * 256.0 + offset;
    float wrappedX = (scrolledX - 512.0 * floor(scrolledX / 512.0)) / 256.0;
    bool scroll3D = bg0as3d != 0.0 && rasterWindows != 0.0 && widescreenMode < 0.5;
    uv0.x = scroll3D ? wrappedX : uv0.x;
    bool bg0Visible = bg0as3d != 0.0 ? (!scroll3D || wrappedX < 1.0) : in2D;
    bool wideFullBg = widescreenMode > 0.5 && bg0as3d != 0.0;
    bool wideHmBg3 = widescreenMode > 1.5 && bg0as3d != 0.0;
    vec4 s0 = texture2D(bgTexture0, uv0);
    vec4 s1 = texture2D(bgTexture1, uv2dSafe);
    vec4 s2 = texture2D(bgTexture2, wideFullBg ? fragTexCoord : uv2dSafe);
    vec4 s3 = texture2D(bgTexture3, wideHmBg3 ? vec2(uv2d.x - floor(uv2d.x), uv2d.y) : uv2dSafe);
    s1 = in2D ? s1 : vec4(0.0);
    s2 = (wideFullBg || in2D) ? s2 : vec4(0.0);
    s3 = (wideHmBg3 || in2D) ? s3 : vec4(0.0);
    s0 = bg0Visible ? s0 : vec4(0.0);

    vec4 front = backdropColor;
    vec4 back = backdropColor;
    float frontLayer = 5.0;
    float backLayer = 5.0;
    bool objDrawn = false;
    bool take;
    float bg;
    bool insertObj;
    vec4 pixel;
@UNROLLED_PRIORITY_STEPS@
    take = !objDrawn && obj.a > 0.0;
    back = take ? front : back;
    backLayer = take ? frontLayer : backLayer;
    front = take ? obj : front;
    frontLayer = take ? 4.0 : frontLayer;

    bool front3D = frontLayer < 0.5 && bg0as3d != 0.0;
    bool back3D = backLayer < 0.5 && bg0as3d != 0.0;
    vec3 frontRGB = front3D ? front.rgb / front.a : front.rgb;
    vec3 backRGB = back3D ? back.rgb / back.a : back.rgb;
    float mode = Vitanum_field(bldcnt, 64.0, 4.0);
    bool firstTarget = Vitanum_bit(bldcnt, Vitanum_pow2(frontLayer)) > 0.5;
    bool secondTarget = Vitanum_bit(bldcnt, 256.0 * Vitanum_pow2(backLayer)) > 0.5;
    float objAlpha = Vitanum_round(front.a * 255.0);
    bool specialOBJ = frontLayer > 3.5 && frontLayer < 4.5 && objAlpha != 255.0;
    bool is3D = front3D;
    // 3D alpha blending bypasses the window color-effect flag. Evolution
    // disables that flag while keeping BG1/BG2/BG3 as blend targets.
    bool blended = (effects || is3D) && secondTarget && (specialOBJ || is3D || (mode == 1.0 && firstTarget));
    float eva = min(16.0, Vitanum_field(bldalpha, 1.0, 32.0)) / 16.0;
    float evb = min(16.0, Vitanum_field(bldalpha, 256.0, 32.0)) / 16.0;
    bool bitmapAlpha = !is3D && specialOBJ && objAlpha <= 16.0;
    eva = is3D ? front.a : (bitmapAlpha ? objAlpha / 16.0 : eva);
    evb = (is3D || bitmapAlpha) ? 1.0 - eva : evb;
    vec3 rgb = blended ? min(vec3(1.0), frontRGB * eva + backRGB * evb) : frontRGB;
    float factor = min(16.0, Vitanum_field(bldy, 1.0, 32.0)) / 16.0;
    bool brightness = effects && !blended && firstTarget;
    rgb = (brightness && mode == 2.0) ? rgb + (vec3(1.0) - rgb) * factor : rgb;
    rgb = (brightness && mode == 3.0) ? rgb * (1.0 - factor) : rgb;
    float master = clamp(inMasterBrightFactor / 16.0, 0.0, 1.0);
    rgb = inMasterBrightMode == 1.0 ? rgb + (vec3(1.0) - rgb) * master : rgb;
    rgb = inMasterBrightMode == 2.0 ? rgb * (1.0 - master) : rgb;
    float outAlpha = (uiOverlayOnly > 0.5 && frontLayer > 4.5) ? 0.0 : 1.0;
    gl_FragColor = vec4(rgb, outAlpha);
}
