/* Opt-in scanline geometry prototype. Coverage uses DS integer edge spans;
 * attributes still use float perspective interpolation, not the DS's integer
 * interpolation factors. No camera, object position or source texture changes.
 */
#ifndef VITANUM_G3_SCANLINE_VERTICES_H
#define VITANUM_G3_SCANLINE_VERTICES_H
#include <cmath>
#include <vector>
#include "g3_scanlines.h"
#include "g3_metadata_stream.h"

static inline bool Vitanum_ScanlineMix(const G3SIM_Vertex_t &a,const G3SIM_Vertex_t &b,
    double t,G3SIM_Vertex_t *out) {
    double inv=(1-t)/a.w+t/b.w;
    if(!(inv>0) || !std::isfinite(inv))return false;
    *out=a;out->w=float(1/inv);out->z=float((1-t)*a.z+t*b.z);
    const float aa[]={a.s,a.t,a.r,a.g,a.b,a.a},bb[]={b.s,b.t,b.r,b.g,b.b,b.a};
    float values[6];
    // Common color/alpha (and often one UV axis) need no perspective divide.
    // Restrict the identity to stable weights and normal/positive-zero inputs;
    // preserve the original arithmetic for extrapolation, signed zero and
    // nonfinite/subnormal attributes. W/depth and all changing attributes stay
    // on their existing path.
    const bool stableCommon=(t>=0 && t<=1) || (a.w==b.w && t>=-.5 && t<=1.5);
    for(unsigned i=0;i<6;++i) {
        bool normal=std::isnormal(aa[i]);
        bool zero=aa[i]==0 && !std::signbit(aa[i]) && !std::signbit(bb[i]);
        values[i]=stableCommon && aa[i]==bb[i] && (normal || zero)?aa[i]:
            float(((1-t)*aa[i]/a.w+t*bb[i]/b.w)/inv);
    }
    out->s=values[0];out->t=values[1];out->r=values[2];out->g=values[3];out->b=values[4];out->a=values[5];
    return true;
}

static inline bool Vitanum_BuildScanlineVertices(const G3SIM_Vertex_t *vertices,unsigned count,
    unsigned displayControl,unsigned polygonAttr,unsigned textureFormat,
    std::vector<G3SIM_Vertex_t> &output,std::vector<G3SIM_Vertex_t> *metadata=nullptr) {
    output.clear();
    if(metadata)metadata->clear();
    if(count<3 || count>16)return false;
    VitanumDSPoint points[16];
    double area=0;
    for(unsigned i=0;i<count;++i) {
        const auto &v=vertices[i];
        if(!(v.w>0) || !std::isfinite(v.x) || !std::isfinite(v.y))return false;
        double x=(double(v.x)+1)*128,y=(1-double(v.y))*96;
        if(x<-.001 || x>511.001 || y<-.001 || y>255.001)return false;
        points[i]={int(std::lround(x)),int(std::lround(y))};
        // This path requires the caller's DS integer projection, never silently
        // rounds a fractional baseline into a different geometry convention.
        if(std::abs(x-points[i].x)>.001 || std::abs(y-points[i].y)>.001)return false;
    }
    for(unsigned i=0;i<count;++i) {
        const auto &a=points[i],&b=points[(i+1)%count];area+=a.x*b.y-a.y*b.x;
    }
    VitanumDSScanlines raster;if(!raster.setup(points,count))return false;
    unsigned alpha=(polygonAttr>>16)&31;
    if(!alpha)return false; // Wireframe interiors need their own path.
    bool translucent=alpha<31 || textureFormat==1 || textureFormat==6;
    bool allEdges=(displayControl&48) || (translucent && (displayControl&8));
    for(int y=raster.begin();y<raster.end();++y) {
        VitanumDSSpan span;if(!raster.span(y,allEdges,&span))continue;
        auto edgeValue=[&](unsigned edge,G3SIM_Vertex_t *value) {
            unsigned next=(edge+1)%count;
            int dy=points[next].y-points[edge].y;
            return dy && Vitanum_ScanlineMix(vertices[edge],vertices[next],
                double(y-points[edge].y)/dy,value);
        };
        G3SIM_Vertex_t left,right;
        if(!edgeValue(span.leftEdge,&left) || !edgeValue(span.rightEdge,&right)) {
            output.clear();if(metadata)metadata->clear();return false;
        }
        int width=span.interpolationEnd-span.interpolationFirst;
        if(width<=0){output.clear();if(metadata)metadata->clear();return false;}
        G3SIM_Vertex_t corners[4];
        // Pixel centers in GL evaluate the original DS integer X sample. Each
        // one-pixel-high row carries a single edge-interpolation result in Y.
        if(!Vitanum_ScanlineMix(left,right,(span.first-.5-span.interpolationFirst)/width,&corners[0]) ||
           !Vitanum_ScanlineMix(left,right,(span.last+.5-span.interpolationFirst)/width,&corners[1])) {
            output.clear();if(metadata)metadata->clear();return false;
        }
        corners[0].x=float(span.first/128.0-1);corners[1].x=float((span.last+1)/128.0-1);
        corners[0].y=corners[1].y=float(1-y/96.0);
        corners[3]=corners[0];corners[2]=corners[1];
        corners[3].y=corners[2].y=float(1-(y+1)/96.0);
        const unsigned positive[]={0,1,2,2,3,0},negative[]={0,2,1,2,0,3};
        const auto *order=area>0?positive:negative;
        for(unsigned i=0;i<6;++i) {
            const auto &v=corners[order[i]];output.push_back(v);
            if(metadata)metadata->push_back(Vitanum_MetadataVertex(v,polygonAttr,
                span.rowEdge,span.leftEdgeEnd,span.rightEdgeFirst));
        }
    }
    return true; // An offscreen/empty supported polygon legitimately emits zero vertices.
}
#endif
