#!/usr/bin/env python3
"""Check actual offscreen resolve pixels from native inputs, not rerasterized GL."""
import argparse,json,os,shutil,subprocess,tempfile
from pathlib import Path
from check_g3_resolve import ROOT,SIZE,compare
def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('data',type=Path);ap.add_argument('--out',type=Path,required=True);ap.add_argument('--verify-edges',action='store_true')
    args=ap.parse_args();args.out.mkdir(parents=True,exist_ok=False)
    compiler=os.environ.get('CXX') or next((shutil.which(x) for x in ('c++','clang++-18','g++') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CXX')
    records=[]
    with tempfile.TemporaryDirectory(prefix='vitanum-resolve-capture-') as directory:
        temp=Path(directory);source=temp/'model.cpp';binary=temp/'model'
        source.write_text(r'''
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "g3_opaque_resolve.h"
int main(int argc,char **argv){
    bool aa=argc>1 && argv[1][0]=='1';std::vector<VitanumRGBA8> data[3];for(auto &v:data){v.resize(256*384);if(fread(v.data(),4,v.size(),stdin)!=v.size())return 1;}
    if(argc>2 && argv[2][0]=='1'){
        if(argc!=14)return 2;std::vector<VitanumRGBA8> meta(256*384),z(256*384),edges(256*384);
        if(fread(meta.data(),4,meta.size(),stdin)!=meta.size() || fread(z.data(),4,z.size(),stdin)!=z.size())return 3;
        bool enabled=argv[3][0]=='1';unsigned rearId=std::strtoul(argv[4],nullptr,10),rearDepth=std::strtoul(argv[5],nullptr,10);std::uint16_t palette[8];
        for(unsigned i=0;i<8;++i)palette[i]=std::strtoul(argv[6+i],nullptr,10);
        auto pixel=[&](unsigned at){return VitanumDSEdgePixel{(unsigned(z[at].r)<<16)|(unsigned(z[at].g)<<8)|z[at].b,meta[at].r,bool(meta[at].g && meta[at].a)};};
        for(int y=0;y<384;++y)for(int x=0;x<256;++x){
            const int dx[]={-1,1,0,0},dy[]={0,0,-1,1};int low=(y/192)*192;VitanumDSEdgePixel neighbors[4];
            for(unsigned n=0;n<4;++n){int nx=x+dx[n],ny=y+dy[n];neighbors[n]=nx<0 || nx>=256 || ny<low || ny>=low+192?VitanumDSEdgePixel{rearDepth,std::uint8_t(rearId),false}:pixel(ny*256+nx);}
            auto edge=Vitanum_DSEdgeMark(pixel(y*256+x),neighbors,palette,{0,0,0,31},31,enabled,aa);
            edges[y*256+x]=edge.marked?VitanumRGBA8{edge.color.r,edge.color.g,edge.color.b,edge.coverage}:VitanumRGBA8{};
        }
        if(fwrite(edges.data(),4,edges.size(),stdout)!=edges.size())return 4;
    }
    std::vector<VitanumRGBA8> out(256*384);for(unsigned i=0;i<out.size();++i)out[i]=Vitanum_ResolveOpaque(data[0][i],data[1][i],data[2][i],{}, {},aa,false,false);
    return fwrite(out.data(),4,out.size(),stdout)!=out.size();
}
''')
        subprocess.run([compiler,'-std=c++17','-O2','-I',str(ROOT/'runtime/platform'),str(source),'-o',str(binary)],check=True)
        paths=sorted(args.data.glob('*g3-resolve.json'))
        if not paths:raise ValueError('No native resolve records')
        for path in paths:
            state=json.loads(path.read_text());prefix=path.name.removesuffix('g3-resolve.json')
            if not state['valid'] or state['fogUnavailable'] or state['geometryCoverage'] or state['glError']:raise ValueError((prefix,'unsupported/incomplete native resolve',state))
            draws=[json.loads(s) for s in (args.data/(prefix+'g3-trace.jsonl')).read_text().splitlines()]
            if not draws or any(d['useFog'] for d in draws):raise ValueError('Current capture verifier requires complete unfogged source draws')
            raw=[(args.data/(prefix+name)).read_bytes() for name in ('g3-front.rgba','g3-lower.rgba','g3-edges.rgba','g3-resolved.rgba')]
            if any(len(r)!=SIZE for r in raw):raise ValueError('Incomplete native input/output')
            model_args=[str(binary),'1' if state['aa'] else '0'];model_input=b''.join(raw[:3]);edge_bad=0
            if args.verify_edges:
                edge_state=json.loads((args.data/(prefix+'g3-edges.json')).read_text())
                if edge_state['glError'] or edge_state['aa']!=state['aa']:raise ValueError('Edge/resolve input states differ')
                extra=[(args.data/(prefix+name)).read_bytes() for name in ('g3-metadata.rgba','g3-depth24.rgba')]
                if any(len(r)!=SIZE for r in extra):raise ValueError('Incomplete edge inputs')
                model_args+=['1','1' if edge_state['enabled'] else '0',str(edge_state['rearId']),str(edge_state['rearDepth']),*map(str,edge_state['palette'])]
                model_input+=b''.join(extra)
            expected=subprocess.check_output(model_args,input=model_input)
            if args.verify_edges:
                expected_edge,expected=expected[:SIZE],expected[SIZE:]
                edge_bad=sum(raw[2][at:at+4]!=expected_edge[at:at+4] for at in range(0,SIZE,4))
            (args.out/(prefix+'expected.rgba')).write_bytes(expected)
            report=compare(raw[3],expected);report.update(prefix=prefix,generation=state['generation'],passes=state['passes'],edge_mismatches=edge_bad)
            marked=sum(bool(v) for v in raw[2][3::4]);unchanged=outside=changed=0
            for at in range(0,SIZE,4):
                if raw[3][at:at+4]!=raw[0][at:at+4]:
                    changed+=1
                    if not raw[2][at+3]:outside+=1
                elif not raw[2][at+3]:unchanged+=1
            report.update(marked=marked,changed=changed,changed_outside_edges=outside,unmarked_exact=unchanged);records.append(report)
    result={'scope':'Native opaque edge-AA resolve from native colors/edge inputs; not geometry AA, fogged scenes, translucent composition or retail motion',
        'frames':len(records),'pixels':sum(r['pixels'] for r in records),'mismatches':sum(r['mismatches'] for r in records),
        'changed_outside_edges':sum(r['changed_outside_edges'] for r in records),'edge_rules_checked':args.verify_edges,'edge_mismatches':sum(r['edge_mismatches'] for r in records),'cases':records}
    (args.out/'results.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({k:v for k,v in result.items() if k!='cases'}))
    if result['mismatches'] or result['changed_outside_edges'] or result['edge_mismatches']:raise ValueError('Native opaque resolve failed; preserve results')
if __name__=='__main__':main()
