/* Opaque resolve contract. Top/lower RGBA8 are already fogged. Edge RGB6 is
 * fogged here before AA, using the caller's resolved RGB fog factor 0..128.
 * This does not supply DS visibility, geometric coverage or fog interpolation.
 */
#ifndef VITANUM_G3_OPAQUE_RESOLVE_H
#define VITANUM_G3_OPAQUE_RESOLVE_H
#include <algorithm>
#include "g3_edge_rules.h"
struct VitanumRGBA8 {std::uint8_t r,g,b,a;};
static_assert(sizeof(VitanumRGBA8)==4,"RGBA byte layout");
static inline VitanumDSColor Vitanum_ResolveDecode(VitanumRGBA8 p){
    return {std::uint8_t((p.r*63+127)/255),std::uint8_t((p.g*63+127)/255),
        std::uint8_t((p.b*63+127)/255),std::uint8_t((p.a*31+127)/255)};
}
static inline VitanumRGBA8 Vitanum_ResolveEncode(VitanumDSColor p){
    return {std::uint8_t((p.r*255+31)/63),std::uint8_t((p.g*255+31)/63),
        std::uint8_t((p.b*255+31)/63),std::uint8_t((p.a*255+15)/31)};
}
static inline VitanumRGBA8 Vitanum_ResolveOpaque(VitanumRGBA8 top,VitanumRGBA8 lower,
    VitanumRGBA8 edge,VitanumRGBA8 fog,VitanumRGBA8 coverage,bool aa,bool hasCoverage,bool edgeFog){
    unsigned cov=hasCoverage?std::min<unsigned>(31,coverage.r):31;
    if(!edge.a && (!aa || cov==31))return top;
    auto color=Vitanum_ResolveDecode(top);
    if(edge.a){
        color.r=std::min<unsigned>(63,edge.r);color.g=std::min<unsigned>(63,edge.g);color.b=std::min<unsigned>(63,edge.b);
        if(edgeFog){
            unsigned f=std::min<unsigned>(128,fog.a);
            color.r=(color.r*(128-f)+std::min<unsigned>(63,fog.r)*f)/128;
            color.g=(color.g*(128-f)+std::min<unsigned>(63,fog.g)*f)/128;
            color.b=(color.b*(128-f)+std::min<unsigned>(63,fog.b)*f)/128;
        }
        if(aa)cov=std::min<unsigned>(31,edge.a);
    }
    if(aa)color=Vitanum_DSResolveAA(color,Vitanum_ResolveDecode(lower),cov);
    return Vitanum_ResolveEncode(color);
}
// Deterministic procedural input spec, independent of the game's RNG/assets.
static inline std::uint32_t Vitanum_ResolveFixtureRandom(std::uint32_t &state){
    state=state*1664525u+1013904223u;return state>>24;
}
static inline void Vitanum_ResolveFixturePixel(unsigned at,VitanumRGBA8 (&p)[5]){
    std::uint32_t state=0x5649aa01u^(at*0x9e3779b9u);
    for(auto &pixel:p){
        pixel={std::uint8_t(Vitanum_ResolveFixtureRandom(state)),std::uint8_t(Vitanum_ResolveFixtureRandom(state)),
            std::uint8_t(Vitanum_ResolveFixtureRandom(state)),std::uint8_t(Vitanum_ResolveFixtureRandom(state))};
    }
    if(at%3==0)p[1].a=0;
    p[2].r&=63;p[2].g&=63;p[2].b&=63;p[2].a=at%3==0?0:at%3==1?16:31;
    p[3].r&=63;p[3].g&=63;p[3].b&=63;p[3].a=(at/32)%129;
    p[4].r=at&31;
}
#endif
