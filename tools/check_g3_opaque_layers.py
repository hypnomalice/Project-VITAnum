#!/usr/bin/env python3
"""Asset-free software GPU checks of the actual auxiliary opaque-layer shader.

These check the two-layer selection contract, not full DS AA or hardware parity.
"""
from contextlib import redirect_stdout
import io
import json
from pathlib import Path
import struct
import tempfile

from replay_g3_capture import main as replay


def main():
    checked=0
    with tempfile.TemporaryDirectory(prefix='vitanum-opaque-layers-') as directory:
        root=Path(directory)
        for adapted in (False,True):
            for wbuffer in (False,True):
                data=root/f'{int(adapted)}-{int(wbuffer)}';data.mkdir()
                texture=b''.join(bytes((255,0,0,(x%4)*85)) for y in range(8) for x in range(8))
                (data/'g3-texture-1.rgba').write_bytes(texture)
                vertices=[];draws=[];expected=[bytearray(256*384*4),bytearray(256*384*4)]
                def quad(x,y,z,color,alpha=1,textured=False,decal=False,equal=False,fog=False):
                    at=len(vertices)*4;w=(z+1)*2048 if wbuffer else 1
                    for px,py,s,t in ((x,y,0,0),(x+8,y,1,0),(x+8,y+8,1,1),
                                     (x+8,y+8,1,1),(x,y+8,0,1),(x,y,0,0)):
                        vertices.extend((px/128-1,1-py/96,z,w,s,t,*color,alpha))
                    draw={'frame':1,'draw':len(draws),'offset':at,'count':6,'stride':40,
                        'texture':1 if textured else 0,'size':[8,8],'format':1 if textured else 0,
                        'useTexture':int(textured),'polygonMode':int(decal),'useWBuffer':int(wbuffer),
                        'useFog':int(fog),'viewport':[0,192,256,192],'depthFunc':515 if equal else 513,
                        'depthMask':0 if alpha<1 or textured else 1,'cullEnabled':0,'cullFace':1028,
                        'frontFace':2304,'repeat':[0,0],'flip':[0,0],'dsSampleGrid':1,'dsTextureSize':[8,8]}
                    if fog:draw.update(fogColor=[0,0,1,0],fogDepthBoundary=[-1+i/16 for i in range(32)],fogDensity=[.5]*32)
                    draws.append(draw)
                for tile in range(160):
                    x=(tile%16)*16;y=(tile//16)*16;kind=tile%10
                    # Vary draw order for three opaque planes.
                    layers=[(.5,(0,0,1)),(0,(0,1,0)),(-.5,(1,0,0))]
                    if kind==0:
                        shift=(tile//10)%3;layers=layers[shift:]+layers[:shift]
                        for z,color in layers:quad(x,y,z,color)
                    else:
                        quad(x,y,.5,(0,0,1))
                        if kind!=7:
                            quad(x,y,0,(0,1,0))
                            color=(1,1,1) if kind==3 else (0,0,1) if kind==4 else (1,0,0)
                            quad(x,y,-.5,color,alpha=.5 if kind==5 else 1,
                                textured=kind in (3,4),decal=kind==4,fog=kind in (8,9))
                            if kind in (1,2):quad(x,y,-.5,(1,1,0),equal=kind==2)
                            if kind==6:quad(x,y,.75,(1,0,1))
                    for py in range(8):
                        for px in range(8):
                            front=(255,0,0,255);lower=(0,255,0,255)
                            if kind==2:front=(255,255,0,255)
                            if kind==3 and px%4!=3:front,lower=(0,255,0,255),(0,0,255,255)
                            if kind==4:front=((px%4)*85,0,255-(px%4)*85,255)
                            if kind==5:front,lower=(0,255,0,255),(0,0,255,255)
                            if kind==7:front,lower=(0,0,255,255),(0,0,0,0)
                            if kind in (8,9):front=(128,0,128,128)
                            at=((383-y-py)*256+x+px)*4
                            for target,color in zip(expected,(front,lower)):target[at:at+4]=bytes(color)
                (data/'g3-vertices.bin').write_bytes(struct.pack('<'+'f'*len(vertices),*vertices))
                (data/'g3-trace.jsonl').write_text(''.join(json.dumps(d)+'\n' for d in draws))
                for layer,name in enumerate(('front','lower')):
                    args=[str(data),'--opaque-layer',name,'--out',str(data/name)]
                    if adapted:args.append('--adapted')
                    if not wbuffer:args.append('--fixed-z')
                    if layer:args+=['--front-depth',str(data/'front/opaque-depth.f32')]
                    with redirect_stdout(io.StringIO()):replay(args)
                    raw=(data/name/'reference.rgba').read_bytes()
                    bad=[i//4 for i in range(0,len(raw),4) if max(abs(raw[i+c]-expected[layer][i+c]) for c in range(4))>1]
                    if bad:raise AssertionError((adapted,wbuffer,name,len(bad),[(p%256,p//256,list(raw[p*4:p*4+4]),list(expected[layer][p*4:p*4+4])) for p in bad[:4]]))
                    checked+=len(raw)//4
    print(f'Opaque layer shader passed: {checked} software GPU pixels; front/lower depth, ties, ordering, modulation/decal alpha, pre-fog opacity and Z/W variants.')


if __name__=='__main__':main()
