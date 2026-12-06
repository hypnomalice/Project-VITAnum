/* Native-resolution DS viewport conversion, before host GL rasterization. */
#ifndef VITANUM_G3_PROJECTION_H
#define VITANUM_G3_PROJECTION_H
#include <cstdint>

static inline bool Vitanum_ProjectDSVertex(std::int32_t clipX, std::int32_t clipY,
    std::int32_t clipW, std::uint32_t viewport, float *ndcX, float *ndcY)
{
    std::uint32_t w = std::uint32_t(clipW) & 0x00ffffffu;
    if (clipW <= 0 || !w) return false;
    std::uint32_t x = std::uint32_t(clipX) + w;
    std::uint32_t y = w - std::uint32_t(clipY);
    std::uint32_t denominator = w;
    // The geometry engine reduces large W before its 32-bit division.
    if (w > 0xffffu) { x >>= 1; y >>= 1; denominator >>= 1; }
    denominator <<= 1;
    std::uint32_t x0 = viewport & 255u;
    std::uint32_t top = (191u - (viewport >> 24)) & 255u;
    std::uint32_t width = (((viewport >> 16) & 255u) - x0 + 1u) & 511u;
    std::uint32_t height = (((viewport >> 24) & 255u) - ((viewport >> 8) & 255u) + 1u) & 255u;
    // Unsigned 32-bit multiply/divide and final coordinate masks are intentional.
    std::uint32_t screenX = ((x * width) / denominator + x0) & 511u;
    std::uint32_t screenY = ((y * height) / denominator + top) & 255u;
    *ndcX = float(screenX) / 128.0f - 1.0f;
    *ndcY = 1.0f - float(screenY) / 96.0f;
    return true;
}
#endif
