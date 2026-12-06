/* Reference edge/AA stages for the DS scanline prototype, not yet connected
 * to native draws. Visibility, possible-edge flags, lower-layer color and fog
 * must be supplied by the rasterizer; this does not infer them from RGB. */
#ifndef VITANUM_G3_EDGE_RULES_H
#define VITANUM_G3_EDGE_RULES_H
#include <cstdint>

struct VitanumDSEdgePixel {
    std::uint32_t depth;
    std::uint8_t opaqueId;
    bool possibleEdge;
};
struct VitanumDSColor {
    std::uint8_t r,g,b,a; // DS RGB6 and alpha5, respectively.
};
struct VitanumDSEdgeResult {
    bool marked;
    VitanumDSColor color;
    std::uint8_t coverage; // Original geometric coverage, or 16 for AA edges.
};
static inline std::uint8_t Vitanum_DSColor5To6(unsigned component) {
    component&=31;
    return component ? component*2+1 : 0;
}
static inline VitanumDSEdgePixel Vitanum_DSRearPlane(std::uint32_t clearColor,
    std::uint16_t clearDepth) {
    return {((std::uint32_t(clearDepth)&0x7fff)<<9)|0x1ff,
        std::uint8_t((clearColor>>24)&63),false};
}
// Neighbors are cardinal pixels from immutable final visibility metadata.
// At screen borders the caller supplies the rear plane in the missing slot.
static inline VitanumDSEdgeResult Vitanum_DSEdgeMark(const VitanumDSEdgePixel &pixel,
    const VitanumDSEdgePixel (&neighbors)[4],const std::uint16_t (&palette)[8],
    VitanumDSColor color,std::uint8_t coverage,bool enabled,bool antialias) {
    VitanumDSEdgeResult result={false,color,coverage};
    if(!enabled || !pixel.possibleEdge)return result;
    for(const auto &neighbor:neighbors) {
        if((neighbor.opaqueId&63)==(pixel.opaqueId&63) || neighbor.depth<=pixel.depth)continue;
        unsigned rgb=palette[(pixel.opaqueId&63)>>3];
        result.marked=true;
        result.color={Vitanum_DSColor5To6(rgb),Vitanum_DSColor5To6(rgb>>5),
            Vitanum_DSColor5To6(rgb>>10),color.a};
        if(antialias)result.coverage=16;
        break;
    }
    return result;
}
// Apply after edge marking and fog. 'lower' is the actual underlying pixel,
// not the current top color. Geometry must retain that second layer for AA.
static inline VitanumDSColor Vitanum_DSResolveAA(VitanumDSColor top,
    VitanumDSColor lower,std::uint8_t coverage) {
    if(coverage>=31)return top;
    if(!coverage)return lower;
    unsigned weight=coverage+1,other=32-weight;
    VitanumDSColor result=top;
    if(lower.a) {
        result.r=(top.r*weight+lower.r*other)>>5;
        result.g=(top.g*weight+lower.g*other)>>5;
        result.b=(top.b*weight+lower.b*other)>>5;
    }
    result.a=(top.a*weight+lower.a*other)>>5;
    return result;
}
#endif
