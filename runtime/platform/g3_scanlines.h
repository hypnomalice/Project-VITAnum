/* Polygon coverage prototype using hardware-validated DS edge spans.
 * This does not implement texture/color/depth interpolation or AA blending.
 * Coordinates are DS screen integers; output intervals are inclusive pixels.
 */
#ifndef VITANUM_G3_SCANLINES_H
#define VITANUM_G3_SCANLINES_H
#include <algorithm>
#include <cstdint>
#include "third_party/nds_interp/slope.h"

struct VitanumDSPoint { int x,y; };
struct VitanumDSSpan {
    int first,last;                  // Clipped visible coverage, inclusive.
    int interpolationFirst,interpolationEnd; // Unclipped [first,end).
    unsigned leftEdge,rightEdge;     // Original edge indices for attributes.
    int leftEdgeEnd,rightEdgeFirst;  // Unclipped possible-edge intervals.
    bool rowEdge;                   // Original first/last row, not screen clip.
    bool possibleEdge(int x) const {
        return x>=first && x<=last && (rowEdge || x<leftEdgeEnd || x>=rightEdgeFirst);
    }
};

class VitanumDSScanlines {
    struct Edge {
        Slope slope;
        int x,y,dx,dy,top,bottom;
        unsigned index;
    };
    Edge edges[16];
    unsigned edgeCount=0;
    int firstY=0,endY=0;
    int flatBottomRow=-1;
    int polygonTop=0,polygonBottom=0;
public:
    bool setup(const VitanumDSPoint *points,unsigned count) {
        edgeCount=0;firstY=endY=0;flatBottomRow=-1;
        if(!points || count<3 || count>16)return false;
        int top=255,bottom=0,turnSign=0;
        unsigned bottomCount=0;
        for(unsigned i=0;i<count;++i) {
            const auto &a=points[i],&b=points[(i+1)%count],&c=points[(i+2)%count];
            if(a.x<0 || a.x>511 || a.y<0 || a.y>255)return false;
            top=std::min(top,a.y);bottom=std::max(bottom,a.y);
            int turn=(b.x-a.x)*(c.y-b.y)-(b.y-a.y)*(c.x-b.x);
            if(turn) {
                int sign=turn>0?1:-1;
                if(turnSign && sign!=turnSign)return false;
                turnSign=sign;
            }
        }
        if(!turnSign || top==bottom)return false;
        for(unsigned i=0;i<count;++i) {
            auto a=points[i],b=points[(i+1)%count];
            if(a.y==bottom)++bottomCount;
            if(a.y==b.y)continue;
            if(a.y>b.y)std::swap(a,b);
            auto &edge=edges[edgeCount++];
            edge={};edge.x=a.x;edge.y=a.y;edge.dx=b.x-a.x;edge.dy=b.y-a.y;
            edge.top=a.y;edge.bottom=b.y;edge.index=i;
            edge.slope.Setup(a.x,a.y,b.x,b.y);
        }
        firstY=std::max(0,top);endY=std::min(192,bottom);
        polygonTop=top;polygonBottom=bottom;
        flatBottomRow=bottomCount>1?bottom-1:-1;
        return firstY<endY;
    }
    int begin() const { return firstY; }
    int end() const { return endY; }

    bool span(int y,bool allEdges,VitanumDSSpan *out) const {
        if(!out || y<firstY || y>=endY)return false;
        const Edge *left=nullptr,*right=nullptr;
        double leftOrder=0,rightOrder=0;
        unsigned active=0;
        for(unsigned i=0;i<edgeCount;++i) {
            const auto &edge=edges[i];
            if(y<edge.top || y>=edge.bottom)continue;
            // Sorting selects polygon sides; it does not supply coverage.
            // Mid-row ordering distinguishes the two edges at a shared apex.
            double order=edge.x+(double(y-edge.y)+0.5)*edge.dx/edge.dy;
            if(!left || order<leftOrder){left=&edge;leftOrder=order;}
            if(!right || order>rightOrder){right=&edge;rightOrder=order;}
            ++active;
        }
        if(active!=2 || !left || !right || left==right)return false;
        int l0=left->slope.XStart(y),l1=left->slope.XEnd(y);
        int r0=right->slope.XStart(y),r1=right->slope.XEnd(y);
        if(l0>l1)std::swap(l0,l1);
        if(r0>r1)std::swap(r0,r1);
        // A right vertical boundary lies immediately outside a nonzero span.
        if(!right->dx && (left->dx || l0!=r1) && r1) { --r0;--r1; }
        if(l0>r1)return false; // Swapped/zero-width hardware quirks need a separate path.
        bool leftFilled=allEdges || left->slope.IsNegative() || !left->slope.IsXMajor();
        bool rightFilled=allEdges || !right->dx ||
            (!right->slope.IsNegative() && right->slope.IsXMajor());
        // At a flat bottom the final row retains its X-major edge pixels.
        if(y==flatBottomRow) {
            leftFilled|=left->slope.IsXMajor();
            rightFilled|=right->slope.IsXMajor();
        }
        int first=leftFilled?l0:l1+1;
        int last=rightFilled?r1:r0-1;
        out->interpolationFirst=l0;out->interpolationEnd=r1+1;
        out->leftEdge=left->index;out->rightEdge=right->index;
        out->leftEdgeEnd=l1+1;out->rightEdgeFirst=r0;
        out->rowEdge=y==polygonTop || y==polygonBottom-1;
        out->first=std::max(0,first);out->last=std::min(255,last);
        return out->first<=out->last;
    }
};
#endif
