#!/usr/bin/env python3
"""Run actual row/pixel probe geometry through both software shader interfaces."""
from contextlib import redirect_stdout
import argparse,io,json,os,re,shutil,subprocess,tempfile
from pathlib import Path
from check_g3_sampling_probe import compare
from replay_g3_capture import main as replay
ROOT=Path(__file__).resolve().parents[1]
def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--out',type=Path);args=ap.parse_args()
    compiler=os.environ.get('CXX') or next((shutil.which(x) for x in ('c++','clang++-18','g++') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CXX to a C++17 compiler')
    header=(ROOT/'engine/subprojects/libntr/include/simulator/g3_draw.h').read_text()
    vertex=re.search(r'typedef struct\s*\{[^}]+\}\s*G3SIM_Vertex_t;',header)[0]
    with tempfile.TemporaryDirectory(prefix='vitanum-sampling-probe-') as directory:
        temp=Path(directory);source=temp/'fixture.cpp';binary=temp/'fixture'
        data=args.out or temp
        if args.out:data.mkdir(parents=True,exist_ok=False)
        source.write_text('#include <cstdio>\nusing GLfloat=float;\n'+vertex+r'''
#include "g3_sampling_probe.h"
int main(int argc,char **argv){
    if(argc!=2)return 1;FILE *out=fopen(argv[1],"wb");if(!out)return 2;
    for(unsigned half=0;half<2;++half)for(unsigned i=0;i<24;++i){
        auto vertices=Vitanum_SamplingVertices(i,half!=0);if(vertices.empty())return 3;
        fwrite(vertices.data(),sizeof(G3SIM_Vertex_t),vertices.size(),out);
        printf("%u %u %u\n",half,i,unsigned(vertices.size()));
    }
    return fclose(out)!=0;
}
''')
        subprocess.run([compiler,'-std=c++17','-O2','-I',str(ROOT/'runtime/platform'),str(source),'-o',str(binary)],check=True)
        emitted=subprocess.check_output([str(binary),str(data/'g3-vertices.bin')],text=True)
        draws=[];offset=0
        for line in emitted.splitlines():
            half,index,count=map(int,line.split());draws.append({'frame':1,'draw':len(draws),'offset':offset,'count':count,'stride':40,
                'texture':1,'size':[32,32],'format':3,'useTexture':1,'polygonMode':0,'useWBuffer':0,'useFog':0,
                'viewport':[0,0 if half else 192,256,192],'depthFunc':513,'depthMask':1,'cullEnabled':0,'cullFace':1028,'frontFace':2304,
                'repeat':[0,0],'flip':[0,0],'dsSampleGrid':1,'dsTextureSize':[32,32]});offset+=count*40
        (data/'g3-trace.jsonl').write_text(''.join(json.dumps(d)+'\n' for d in draws))
        (data/'g3-texture-1.rgba').write_bytes(b''.join(bytes((x,y,(x*37+y*19)&255,255)) for y in range(32) for x in range(32)))
        results=[]
        for adapted in (False,True):
            out=data/str(adapted);replay_args=[str(data),'--fixed-z','--out',str(out)]
            if adapted:replay_args.append('--adapted')
            with redirect_stdout(io.StringIO()):replay(replay_args)
            report=compare((out/'reference.rgba').read_bytes())
            report['adapted']=adapted;results.append(report)
            print(json.dumps({'adapted':adapted,'mismatches':report['mismatches'],'covered':report['covered']}))
        (data/'results.json').write_text(json.dumps(results,indent=2)+'\n')
        if any(r['mismatches'] for r in results):raise ValueError('Sampling probe differs; preserve its report')
    print('Sampling probe passed both software interfaces: 32..34 pixel rectangles, captured W magnitudes, reversed UVs, emitted rows and constant-pixel control.')
if __name__=='__main__':main()
