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
uniform float edgeCapMode;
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
        if (keepAlpha > 0.01) return vec4(0.0, 0.0, 0.0, 0.0);
        return vec4(0.0, 0.0, 0.0, 1.0);
    }
    return c;
}

void main()
{
    float span = vSpan > 0.0 ? vSpan : 1.0;
    vec2 stepUV = vec2(1.0 / sourceSize.x, span / sourceSize.y);
    float yMin = vMin + 0.5 * stepUV.y;
    float yMax = vMin + span - 0.5 * stepUV.y;
    vec4 result;
    if (edgeCapMode > 0.5) {
        float sampleU = (edgeCapMode < 1.5) ? 0.002 : 0.998;
        float sampleY = clamp(vMin + fragTexCoord.y * span, yMin, yMax);
        vec4 edge = texture2D(nativeScene, vec2(sampleU, sampleY));
        if (edge.a < 0.5) discard;
        /* Sample above/below to miter the exact official Platinum healthbar frame:
         * outer 3px white (222,222,222) -> middle 5px dark charcoal (41,49,41) -> inner 2px light olive (173,173,148). */
        vec4 a1 = texture2D(nativeScene, vec2(sampleU, clamp(sampleY + stepUV.y * 1.1, yMin, yMax)));
        vec4 b1 = texture2D(nativeScene, vec2(sampleU, clamp(sampleY - stepUV.y * 1.1, yMin, yMax)));
        vec4 a2 = texture2D(nativeScene, vec2(sampleU, clamp(sampleY + stepUV.y * 2.8, yMin, yMax)));
        vec4 b2 = texture2D(nativeScene, vec2(sampleU, clamp(sampleY - stepUV.y * 2.8, yMin, yMax)));
        float t = (edgeCapMode < 1.5) ? fragTexCoord.x : (1.0 - fragTexCoord.x);
        bool isBrownTrough = (edge.r > edge.g + 0.04 && edge.r > edge.b + 0.06 && edge.r < 0.55);
        if (a1.a < 0.5 || b1.a < 0.5 || t < 0.28) {
            result = vec4(0.87, 0.87, 0.87, 1.0);
        } else if (a2.a < 0.5 || b2.a < 0.5 || t < 0.78) {
            result = vec4(0.16, 0.19, 0.16, 1.0);
        } else if (isBrownTrough) {
            result = vec4(0.39, 0.29, 0.22, 1.0);
        } else {
            result = vec4(0.68, 0.68, 0.58, 1.0);
        }
    } else if (areaEnabled > 1.5) {
        // 1-tap hardware sharp-bilinear (exact box-area integral on upscaling).
        // Matches 4-tap area scaling at 1-tap SGX543 cost and eliminates
        // non-integer vertical rolling scanline shimmer during movement.
        vec2 outputPixel = floor(fragTexCoord * outputSize);
        vec2 footprint = sourceSize / outputSize;
        vec2 first = outputPixel * footprint;
        vec2 base = floor(first);
        vec2 weight = clamp((base + vec2(1.0) - first) / footprint, 0.0, 1.0);
        float xMin = 0.5 / sourceSize.x;
        float xMax = 1.0 - xMin;
        vec2 sharpUV = vec2(
            clamp((base.x + 1.5 - weight.x) / sourceSize.x, xMin, xMax),
            clamp(vMin + ((base.y + 1.5 - weight.y) / sourceSize.y) * span, yMin, yMax)
        );
        result = texture2D(nativeScene, sharpUV);
        if (healSeams > 0.5 && result.a < 0.99) {
            if (result.a > 0.05) {
                result.rgb = result.rgb / result.a;
                result.a = 1.0;
            } else {
                result = HealIfCrack(result, sharpUV, stepUV, yMin, yMax);
            }
        }
    } else if (areaEnabled > 0.5) {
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
    if (keepAlpha > 0.01) {
        if (result.a < 0.01) discard;
        if (result.a < 0.99) result.rgb = result.rgb / result.a;
    }
    float master = clamp(masterBrightFactor / 16.0, 0.0, 1.0);
    if (masterBrightMode > 0.5 && masterBrightMode < 1.5) {
        result.rgb = result.rgb + (vec3(1.0) - result.rgb) * master;
    } else if (masterBrightMode > 1.5 && masterBrightMode < 2.5) {
        result.rgb = result.rgb * (1.0 - master);
    }
    if (keepAlpha > 0.01) {
        result.a = result.a * keepAlpha;
    } else {
        result.a = 1.0;
    }
    gl_FragColor = result;
}
