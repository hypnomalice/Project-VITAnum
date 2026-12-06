#version 130
// Optional final-color area resampling, direct 3D 1-sampler presentation,
// and zero-overhead 1-texel seam healing for uncovered 3D cracks.
uniform sampler2D nativeScene;
uniform vec2 sourceSize;
uniform vec2 outputSize;
uniform float areaEnabled;
uniform float vMin;
uniform float vSpan;
uniform float healSeams;
uniform float masterBrightMode;
uniform float masterBrightFactor;
uniform float keepAlpha;
varying vec2 fragTexCoord;

vec4 HealIfCrack(vec4 c, vec2 uv, vec2 texelStep, float yMin, float yMax)
{
    if (healSeams > 0.5 && c.a < 0.01) {
        vec4 l = texture2D(nativeScene, vec2(clamp(uv.x - texelStep.x, 0.0, 1.0), uv.y));
        vec4 r = texture2D(nativeScene, vec2(clamp(uv.x + texelStep.x, 0.0, 1.0), uv.y));
        if (l.a > 0.5 && r.a > 0.5) return vec4(0.5 * (l.rgb + r.rgb), 1.0);
        vec4 u = texture2D(nativeScene, vec2(uv.x, clamp(uv.y - texelStep.y, yMin, yMax)));
        vec4 d = texture2D(nativeScene, vec2(uv.x, clamp(uv.y + texelStep.y, yMin, yMax)));
        if (u.a > 0.5 && d.a > 0.5) return vec4(0.5 * (u.rgb + d.rgb), 1.0);
        return vec4(0.0, 0.0, 0.0, 1.0);
    }
    return c;
}

void main()
{
    float span = vSpan > 0.01 ? vSpan : 1.0;
    vec2 stepUV = vec2(1.0 / sourceSize.x, span / sourceSize.y);
    float yMin = vMin + 0.5 * stepUV.y;
    float yMax = vMin + span - 0.5 * stepUV.y;
    vec4 result;
    if (areaEnabled > 0.5) {
        // Upscaling only: one output pixel overlaps at most two source cells
        // on each axis. Integrate their constant colors over that footprint.
        // Keep a single seam-heal path outside the 4 taps so SGX543 register
        // pressure stays tiny (high GPU occupancy).
        vec2 outputPixel = floor(fragTexCoord * outputSize);
        vec2 footprint = sourceSize / outputSize;
        vec2 first = outputPixel * footprint;
        vec2 base = floor(first);
        vec2 weight = clamp((base + vec2(1.0) - first) / footprint, 0.0, 1.0);
        vec2 uv = vec2((base.x + 0.5) / sourceSize.x, clamp(vMin + ((base.y + 0.5) / sourceSize.y) * span, yMin, yMax));
        vec2 uv1 = vec2(clamp(uv.x + stepUV.x, 0.0, 1.0), uv.y);
        vec2 uv2 = vec2(uv.x, clamp(uv.y + stepUV.y, yMin, yMax));
        vec2 uv3 = vec2(uv1.x, uv2.y);
        vec4 a = texture2D(nativeScene, uv);
        vec4 b = texture2D(nativeScene, uv1);
        vec4 c = texture2D(nativeScene, uv2);
        vec4 d = texture2D(nativeScene, uv3);
        result = (a * weight.x + b * (1.0 - weight.x)) * weight.y
            + (c * weight.x + d * (1.0 - weight.x)) * (1.0 - weight.y);
        if (healSeams > 0.5 && result.a < 0.99) {
            if (result.a > 0.05) {
                result.rgb = result.rgb / result.a;
                result.a = 1.0;
            } else {
                result = HealIfCrack(result, uv, stepUV, yMin, yMax);
            }
        }
    } else {
        vec2 directUV = vec2(fragTexCoord.x, clamp(vMin + fragTexCoord.y * span, yMin, yMax));
        result = HealIfCrack(texture2D(nativeScene, directUV), directUV, stepUV, yMin, yMax);
    }
    if (keepAlpha > 0.5 && result.a < 0.01) {
        discard;
    }
    float master = clamp(masterBrightFactor / 16.0, 0.0, 1.0);
    if (masterBrightMode > 0.5 && masterBrightMode < 1.5) {
        result.rgb = result.rgb + (vec3(1.0) - result.rgb) * master;
    } else if (masterBrightMode > 1.5 && masterBrightMode < 2.5) {
        result.rgb = result.rgb * (1.0 - master);
    }
    if (keepAlpha < 0.5) {
        result.a = 1.0;
    }
    gl_FragColor = result;
}
