/* Procedural diagnostics: no game assets and no player-renderer changes. */
#ifndef VITANUM_G3_SAMPLING_PROBE_H
#define VITANUM_G3_SAMPLING_PROBE_H
#include <algorithm>
#include <vector>
#include "g3_scanline_vertices.h"
struct VitanumSamplingCase {int x,y,width,height;float w;bool reverseS,reverseT;};
static inline VitanumSamplingCase Vitanum_SamplingCase(unsigned index){
    static const float values[]={1,638.637451171875f,663.328857421875f};
    return {int(index%6)*40,int(index/6)*44,32+int(index%3),32+int((index/3)%3),
        values[(index/6)%3],bool(index&4),bool(index&8)};
}
static inline int Vitanum_SamplingTexel(unsigned position,unsigned span,bool reverse){
    unsigned numerator=32*(reverse?span-position:position);
    return std::min(31u,numerator/span);
}
static inline std::vector<G3SIM_Vertex_t> Vitanum_SamplingVertices(unsigned index,bool pixels){
    const auto c=Vitanum_SamplingCase(index);std::vector<G3SIM_Vertex_t> out;
    auto vertex=[&](int x,int y,float s,float t){return G3SIM_Vertex_t{
        x/128.0f-1,1-y/96.0f,.25f,c.w,s,t,1,1,1,1};};
    if(!pixels){
        const float l=c.reverseS?1:0,r=c.reverseS?0:1,t=c.reverseT?1:0,b=c.reverseT?0:1;
        G3SIM_Vertex_t q[]={vertex(c.x,c.y,l,t),vertex(c.x+c.width,c.y,r,t),
            vertex(c.x+c.width,c.y+c.height,r,b),vertex(c.x,c.y+c.height,l,b)};
        if(!Vitanum_BuildScanlineVertices(q,4,0x3039,31u<<16,3,out))out.clear();
    }else{
        for(int y=0;y<c.height;++y)for(int x=0;x<c.width;++x){
            float s=(Vitanum_SamplingTexel(x,c.width,c.reverseS)+.5f)/32;
            float t=(Vitanum_SamplingTexel(y,c.height,c.reverseT)+.5f)/32;
            const unsigned order[]={0,1,2,2,3,0};
            G3SIM_Vertex_t q[]={vertex(c.x+x,c.y+y,s,t),vertex(c.x+x+1,c.y+y,s,t),
                vertex(c.x+x+1,c.y+y+1,s,t),vertex(c.x+x,c.y+y+1,s,t)};
            for(unsigned i:order)out.push_back(q[i]);
        }
    }
    return out;
}
#endif
