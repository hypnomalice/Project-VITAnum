/* Exact rational reference for final-color upscaling, not DS GPU emulation. */
#ifndef VITANUM_PRESENTATION_SAMPLING_H
#define VITANUM_PRESENTATION_SAMPLING_H
#include <cstdint>

struct VitanumPresentationAxis {
    unsigned first,second,firstWeight,secondWeight,divisor;
};
static inline bool Vitanum_PresentationAxis(unsigned source,unsigned destination,
    unsigned pixel,VitanumPresentationAxis *out) {
    if(!out || !source || source>destination || destination>4096 || pixel>=destination)return false;
    unsigned begin=pixel*source,cell=begin/destination;
    unsigned remaining=(cell+1)*destination-begin;
    unsigned first=remaining<source?remaining:source;
    *out={cell,cell+1<source?cell+1:cell,first,source-first,source};
    return true;
}
static inline unsigned char Vitanum_PresentationChannel(const VitanumPresentationAxis &x,
    const VitanumPresentationAxis &y,unsigned a,unsigned b,unsigned c,unsigned d) {
    std::uint64_t top=std::uint64_t(a)*x.firstWeight+std::uint64_t(b)*x.secondWeight;
    std::uint64_t bottom=std::uint64_t(c)*x.firstWeight+std::uint64_t(d)*x.secondWeight;
    std::uint64_t divisor=std::uint64_t(x.divisor)*y.divisor;
    return (top*y.firstWeight+bottom*y.secondWeight+divisor/2)/divisor;
}
#endif
