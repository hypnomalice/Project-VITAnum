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
    const float wSrc0 = src[0].w, wSrc1 = src[1].w, wSrc2 = src[2].w;
    if (!(wSrc0 > 0.0f && wSrc1 > 0.0f && wSrc2 > 0.0f)) {
        dst[0] = src[0]; dst[1] = src[1]; dst[2] = src[2];
        return;
    }
    const float x0 = (src[0].x + 1.0f) * 128.0f, y0 = (src[0].y + 1.0f) * 96.0f;
    const float x1 = (src[1].x + 1.0f) * 128.0f, y1 = (src[1].y + 1.0f) * 96.0f;
    const float x2 = (src[2].x + 1.0f) * 128.0f, y2 = (src[2].y + 1.0f) * 96.0f;
    const float e0x = x1 - x0, e0y = y1 - y0;
    const float e1x = x2 - x1, e1y = y2 - y1;
    const float e2x = x0 - x2, e2y = y0 - y2;
    const float area = e0x * (y2 - y0) - e0y * (x2 - x0);
    if (!std::isfinite(area) || std::fabs(area) < 1e-6f) {
        dst[0] = src[0]; dst[1] = src[1]; dst[2] = src[2];
        return;
    }
    const float l0 = e0x * e0x + e0y * e0y;
    const float l1 = e1x * e1x + e1y * e1y;
    const float l2 = e2x * e2x + e2y * e2y;
    if (!(l0 > 0.0f && l1 > 0.0f && l2 > 0.0f)) {
        dst[0] = src[0]; dst[1] = src[1]; dst[2] = src[2];
        return;
    }
    const float sign = area > 0.0f ? 1.0f : -1.0f;
    const float il0 = sign / sqrtf(l0), il1 = sign / sqrtf(l1), il2 = sign / sqrtf(l2);
    const float nx[3] = { e0y * il0, e1y * il1, e2y * il2 };
    const float ny[3] = { -e0x * il0, -e1x * il1, -e2x * il2 };
    const float x[3] = { x0, x1, x2 };
    const float y[3] = { y0, y1, y2 };

    float px[3], py[3];
    for (unsigned k = 0; k < 3; ++k) {
        const unsigned prev = (k + 2u) % 3u;
        const float div = 1.0f + nx[k] * nx[prev] + ny[k] * ny[prev];
        if (div < 1e-6f) {
            dst[0] = src[0]; dst[1] = src[1]; dst[2] = src[2];
            return;
        }
        const float scale = radius / div;
        const float dx = scale * (nx[k] + nx[prev]);
        const float dy = scale * (ny[k] + ny[prev]);
        if (std::fabs(dx) > maxOffset || std::fabs(dy) > maxOffset) {
            dst[0] = src[0]; dst[1] = src[1]; dst[2] = src[2];
            return;
        }
        px[k] = x[k] + dx;
        py[k] = y[k] + dy;
    }

    const float invArea = 1.0f / area;
    const float invW0 = 1.0f / wSrc0, invW1 = 1.0f / wSrc1, invW2 = 1.0f / wSrc2;
    const bool sameColor = (src[0].r == src[1].r && src[0].r == src[2].r
        && src[0].g == src[1].g && src[0].g == src[2].g
        && src[0].b == src[1].b && src[0].b == src[2].b
        && src[0].a == src[1].a && src[0].a == src[2].a);
    const float s0 = src[0].s, s1 = src[1].s, s2 = src[2].s;
    const float t0 = src[0].t, t1 = src[1].t, t2 = src[2].t;
    const float z0 = src[0].z, z1 = src[1].z, z2 = src[2].z;
    const float y20 = y2 - y0, x20 = x2 - x0;

    G3SIM_Vertex_t out[3];
    for (unsigned k = 0; k < 3; ++k) {
        const float b1 = ((px[k] - x0) * y20 - (py[k] - y0) * x20) * invArea;
        const float b2 = (e0x * (py[k] - y0) - e0y * (px[k] - x0)) * invArea;
        const float b0 = 1.0f - b1 - b2;
        const float w0 = b0 * invW0, w1 = b1 * invW1, w2 = b2 * invW2;
        const float invW = w0 + w1 + w2;
        if (!(invW > 0.0f) || !std::isfinite(invW)) {
            dst[0] = src[0]; dst[1] = src[1]; dst[2] = src[2];
            return;
        }
        const float newW = 1.0f / invW;
        out[k].x = px[k] * (1.0f / 128.0f) - 1.0f;
        out[k].y = py[k] * (1.0f / 96.0f) - 1.0f;
        out[k].z = b0 * z0 + b1 * z1 + b2 * z2;
        out[k].w = newW;
        out[k].s = (w0 * s0 + w1 * s1 + w2 * s2) * newW;
        out[k].t = (w0 * t0 + w1 * t1 + w2 * t2) * newW;
        if (sameColor) {
            out[k].r = src[0].r;
            out[k].g = src[0].g;
            out[k].b = src[0].b;
            out[k].a = src[0].a;
        } else {
            out[k].r = (w0 * src[0].r + w1 * src[1].r + w2 * src[2].r) * newW;
            out[k].g = (w0 * src[0].g + w1 * src[1].g + w2 * src[2].g) * newW;
            out[k].b = (w0 * src[0].b + w1 * src[1].b + w2 * src[2].b) * newW;
            out[k].a = (w0 * src[0].a + w1 * src[1].a + w2 * src[2].a) * newW;
        }
    }
    dst[0] = out[0]; dst[1] = out[1]; dst[2] = out[2];
}
#endif
