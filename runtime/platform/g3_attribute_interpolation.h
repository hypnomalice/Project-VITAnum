/* Offline/reference attribute model, not connected to the live renderer.
 * Public DS GPU research describes reduced X/Y perspective factors and a
 * conditional linear shortcut. Direct hardware attribute captures are still
 * needed; the vendored hardware span data only validate edge coverage.
 * This independently written weighted-integer formulation contains no
 * upstream emulator implementation.
 */
#ifndef VITANUM_G3_ATTRIBUTE_INTERPOLATION_H
#define VITANUM_G3_ATTRIBUTE_INTERPOLATION_H
#include <cstdint>

enum class VitanumDSAttributeAxis { X, Y };
struct VitanumDSAttributeWeight {
    std::uint32_t towardEnd,total;
    bool reducedPrecision;
};

// A common power-of-sixteen scale reduces the polygon's positive clip W
// values to 16 bits, following the native handler's existing grouping.
static inline bool Vitanum_NormalizeAttributeW(const std::uint32_t *input,unsigned count,
    std::uint16_t *output,int *shift) {
    if(!input || !output || !shift || !count || count>16)return false;
    std::uint32_t largest=0;
    for(unsigned i=0;i<count;++i) {
        if(!input[i] || input[i]>0x7fffffffu)return false;
        if(input[i]>largest)largest=input[i];
    }
    unsigned bits=0;
    for(auto value=largest;value;value>>=4)bits+=4;
    *shift=int(bits)-16;
    for(unsigned i=0;i<count;++i)
        output[i]=std::uint16_t(*shift<0?input[i]<<(-*shift):input[i]>>*shift);
    return true;
}

// position is the integer distance from the first endpoint. The 255 bound
// reflects the viewport's rendered sample displacement; span may be wider.
static inline bool Vitanum_AttributeWeight(VitanumDSAttributeAxis axis,unsigned span,unsigned position,
    unsigned beginW,unsigned endW,VitanumDSAttributeWeight *output) {
    if(!output || beginW>65535 || endW>65535 || position>span || position>255 ||
        span>(axis==VitanumDSAttributeAxis::X?512u:256u))return false;
    if(!span){*output={0,1,false};return true;}
    const unsigned mask=axis==VitanumDSAttributeAxis::X?127:126;
    if(beginW==endW && !(beginW&mask)) {
        *output={position,span,false};return true;
    }
    unsigned precision=axis==VitanumDSAttributeAxis::X?256:512;
    unsigned numeratorW=beginW,denominatorBegin=beginW,denominatorEnd=endW;
    if(axis==VitanumDSAttributeAxis::Y) {
        numeratorW=beginW/2;
        // An odd first W paired with an even second W biases the denominator.
        denominatorBegin=beginW/2+((beginW&1) && !(endW&1)?1:0);
        denominatorEnd=endW/2;
    }
    std::uint64_t divisor=std::uint64_t(position)*denominatorBegin+
        std::uint64_t(span-position)*denominatorEnd;
    std::uint64_t numerator=std::uint64_t(position)*numeratorW*precision;
    unsigned factor=divisor?unsigned(numerator/divisor):0;
    if(factor>precision)return false;
    *output={factor,precision,true};return true;
}

static inline std::int64_t Vitanum_FloorAttributeRatio(std::int64_t numerator,unsigned denominator) {
    std::int64_t result=numerator/denominator;
    if(numerator<0 && numerator%denominator)--result;
    return result;
}
static inline std::int32_t Vitanum_InterpolateAttribute(std::int32_t begin,std::int32_t end,
    const VitanumDSAttributeWeight &weight) {
    std::int64_t sum=std::int64_t(begin)*(weight.total-weight.towardEnd)+
        std::int64_t(end)*weight.towardEnd;
    return std::int32_t(Vitanum_FloorAttributeRatio(sum,weight.total));
}
// Signed 16-bit, four-fractional-bit addressing, before repeat/mirror/clamp.
static inline int Vitanum_AttributeTexel(std::int32_t coordinate) {
    unsigned packed=std::uint16_t(coordinate);
    int signedValue=packed>=32768?int(packed)-65536:int(packed);
    return int(Vitanum_FloorAttributeRatio(signedValue,16));
}
#endif
