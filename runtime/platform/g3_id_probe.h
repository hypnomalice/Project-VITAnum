/* Asset-free directed sequences for last-translucent-ID behavior. */
#ifndef VITANUM_G3_ID_PROBE_H
#define VITANUM_G3_ID_PROBE_H
#include <vector>
struct VitanumIDCommand {
    unsigned id=0,alpha=31,r=0,g=0,b=0,texture=0;
    float z=.5f;
    bool depthWrite=false,oppositeW=false,duplicate=false,decal=false;
};
static inline unsigned Vitanum_IDProbeTexAlpha(unsigned type,unsigned x){
    const unsigned mixed[]={0,128,255,64};return type==1?mixed[x%4]:type==2?(x%2?0:255):0;
}
static inline std::vector<VitanumIDCommand> Vitanum_IDProbeRecipe(unsigned kind,unsigned row){
    const unsigned ids[]={0,63,1,62,31,32,7,56};unsigned id=ids[row%8],other=ids[(row+1)%8];
    std::vector<VitanumIDCommand> out;
    auto command=[&](unsigned who,unsigned alpha,unsigned r,unsigned g,unsigned b,float z=0,unsigned texture=0,bool depth=false,bool opposite=false,bool duplicate=false,bool decal=false){
        VitanumIDCommand c;c.id=who;c.alpha=alpha;c.r=r;c.g=g;c.b=b;c.z=z;c.texture=texture;c.depthWrite=depth;c.oppositeW=opposite;c.duplicate=duplicate;c.decal=decal;out.push_back(c);
    };
    command(0,31,0,0,1,.5);
    switch(kind){
    case 0:command(id,9,1,0,0);command(id,9,1,0,0);break;
    case 1:command(id,9,1,0,0);command(other,9,1,0,0);break;
    case 2:command(id,9,1,0,0);command(id,9,0,0,1);break;
    case 3:command(id,9,1,0,0);command(other,9,0,1,0);command(id,9,1,0,0);break;
    case 4:command(id,9,1,0,0);command(0,31,0,1,0,-.25);command(id,9,1,0,0,-.5);break;
    case 5:command(id,31,1,0,0,-.5,3);command(id,9,1,0,0);break;
    case 6:command(id,31,0,1,0,0,1);command(id,9,1,0,0,-.5);break;
    case 7:command(id,9,1,0,0,-.5,0,true);command(other,9,0,1,0);command(other,9,0,0,1,-.75);break;
    case 8:command(id,9,1,0,0,0,0,false,false,true);break;
    case 9:command(id,9,1,0,0,-.5,0,true);command(0,31,0,1,0);command(id,9,0,0,1,-.75);break;
    case 10:command(id,9,1,0,0);command(id,9,0,1,0,0,0,false,true);break;
    case 11:command(id,9,0,1,0,0,1,false,false,false,true);command(id,9,1,0,0);break;
    case 12:command(id,9,1,0,0);command(id,31,0,1,0,-.5,1);command(id,9,1,0,0,-.75);break;
    case 13:command(id,9,1,0,0,0,0,true);command(other,9,0,1,0,.25);command(id,9,0,0,1,-.5);break;
    case 14:command(id,9,1,0,0);command(0,31,0,1,0,-.5,2);command(id,9,1,0,0,-.75);break;
    case 15:command(0,9,1,0,0);command(63,9,0,1,0);command(0,9,1,0,0);break;
    }
    return out;
}
#endif
