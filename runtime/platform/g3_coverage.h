/* Preserve opaque coverage where independently transformed DS polygon edges
 * meet on the host GPU's subpixel raster grid. This is an edge tolerance, not
 * a camera/viewport scale. Extrapolate the original attribute planes so the
 * existing polygon interior retains its depth, texture and lighting. */
#ifndef VITANUM_G3_COVERAGE_H
#define VITANUM_G3_COVERAGE_H

#include <cmath>
#include <cstring>

static inline void Vitanum_ExpandRasterTriangle(const G3SIM_Vertex_t *src,
    G3SIM_Vertex_t *dst)
{
    // Expand by >1 SGX543 subpixel (1/16 px at 512 width = 1/32 DS px) to seal
    // floating-point T-junction cracks where jet-black clear color pokes through.
    constexpr float radius = 1.0f / 24.0f;
    constexpr float maxOffset = 1.0f / 8.0f;
    float x[3], y[3], nx[3], ny[3];
    memcpy(dst, src, 3 * sizeof(*src));
    for (unsigned k = 0; k < 3; ++k) {
        if (!(src[k].w > 0.0f)) return;
        x[k] = (src[k].x + 1.0f) * 128.0f;
        y[k] = (src[k].y + 1.0f) * 96.0f;
    }
    const float area = (x[1]-x[0])*(y[2]-y[0]) - (y[1]-y[0])*(x[2]-x[0]);
    if (!std::isfinite(area) || std::fabs(area) < 1e-6f) return;
    const float invArea = 1.0f / area;
    const float sign = area > 0.0f ? 1.0f : -1.0f;
    for (unsigned k = 0; k < 3; ++k) {
        unsigned next = (k + 1) % 3;
        float dx = x[next]-x[k], dy = y[next]-y[k];
        float lenSq = dx*dx + dy*dy;
        if (!(lenSq > 0.0f)) return;
        float invLen = sign / sqrtf(lenSq);
        nx[k] = dy * invLen;
        ny[k] = -dx * invLen;
    }
    const float invW0 = 1.0f / src[0].w, invW1 = 1.0f / src[1].w, invW2 = 1.0f / src[2].w;
    G3SIM_Vertex_t expanded[3];
    memcpy(expanded, src, sizeof(expanded));
    for (unsigned k = 0; k < 3; ++k) {
        unsigned previous = (k + 2) % 3;
        float div = 1.0f + nx[k]*nx[previous] + ny[k]*ny[previous];
        if (div < 1e-6f) return;
        float scale = radius / div;
        float dx = scale * (nx[k] + nx[previous]);
        float dy = scale * (ny[k] + ny[previous]);
        // Avoid long miters on nearly degenerate geometry.
        if (std::fabs(dx) > maxOffset || std::fabs(dy) > maxOffset) return;
        float px = x[k]+dx, py = y[k]+dy;
        float b1 = ((px-x[0])*(y[2]-y[0]) - (py-y[0])*(x[2]-x[0])) * invArea;
        float b2 = ((x[1]-x[0])*(py-y[0]) - (y[1]-y[0])*(px-x[0])) * invArea;
        float b0 = 1.0f - b1 - b2;
        float w0 = b0 * invW0, w1 = b1 * invW1, w2 = b2 * invW2;
        float invW = w0 + w1 + w2;
        if (!(invW > 0.0f) || !std::isfinite(invW)) return;
        float newW = 1.0f / invW;
        expanded[k].x = px * (1.0f / 128.0f) - 1.0f;
        expanded[k].y = py * (1.0f / 96.0f) - 1.0f;
        expanded[k].z = b0*src[0].z + b1*src[1].z + b2*src[2].z;
        expanded[k].w = newW;
        expanded[k].s = (w0*src[0].s + w1*src[1].s + w2*src[2].s) * newW;
        expanded[k].t = (w0*src[0].t + w1*src[1].t + w2*src[2].t) * newW;
        expanded[k].r = (w0*src[0].r + w1*src[1].r + w2*src[2].r) * newW;
        expanded[k].g = (w0*src[0].g + w1*src[1].g + w2*src[2].g) * newW;
        expanded[k].b = (w0*src[0].b + w1*src[1].b + w2*src[2].b) * newW;
        expanded[k].a = (w0*src[0].a + w1*src[1].a + w2*src[2].a) * newW;
    }
    memcpy(dst, expanded, sizeof(expanded));
}
#endif
