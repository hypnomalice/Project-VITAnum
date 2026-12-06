#!/usr/bin/env python3
"""Asset-free GPU tests for ID/edge flags and alpha/depth ownership.

This runs the generated fragment branch, not an independent DS hardware oracle.
The far polygon exposes whether partial-alpha depth writes preserve the ID
underneath while preventing an incorrectly visible farther polygon.
"""
from contextlib import redirect_stdout
import io
import json
from pathlib import Path
import struct
import tempfile

from replay_g3_capture import main as replay


def main():
    cases=0
    with tempfile.TemporaryDirectory(prefix='vitanum-g3-metadata-') as directory:
        root=Path(directory)
        for adapted in (False,True):
            dest=root/str(int(adapted));dest.mkdir()
            texture=b''.join(bytes((20,40,60,(0,85,170,255)[x%4])) for y in range(8) for x in range(8))
            (dest/'g3-texture-1.rgba').write_bytes(texture)
            vertices=[];draws=[];expected=[]
            def quad(x,y,z,alpha,id_,row=False,fog=False,textured=False,mode=0,depthwrite=False):
                start=len(vertices)*4;code=id_+64*row+128*fog
                for px,py,s,t in ((x,y,0,0),(x+8,y,1,0),(x+8,y+8,1,1),
                                  (x+8,y+8,1,1),(x,y+8,0,1),(x,y,0,0)):
                    vertices.extend((px/128-1,1-py/96,z,1,s,t,code/255,(x+1)/512,(x+7)/512,alpha))
                draws.append({'frame':1,'draw':len(draws),'offset':start,'count':6,'stride':40,
                    'texture':1 if textured else 0,'size':[8,8],'format':1 if textured else 0,
                    'useTexture':int(textured),'polygonMode':mode,'useWBuffer':0,'useFog':0,
                    'viewport':[0,192,256,192],'depthFunc':513,'depthMask':int(depthwrite),
                    'translucentDepth':int(depthwrite),'cullEnabled':0,'cullFace':1028,'frontFace':2304,
                    'repeat':[0,0],'flip':[0,0],'dsSampleGrid':1,'dsTextureSize':[8,8]})
            # Each tile has a lower opaque polygon, the tested layer, then a
            # farther contender. All six-bit IDs and both row/fog flags appear.
            for id_ in range(64):
                for mode in (0,1):
                    for depthwrite in (False,True):
                        index=len(expected);x=(index%16)*16;y=(index//16)*10
                        row=bool(id_&1);fog=bool(id_&2)
                        quad(x,y,.8,1,2)
                        quad(x,y,-.5,1,id_,row,fog,True,mode,depthwrite)
                        quad(x,y,0,1,32)
                        expected.append((x,y,id_,row,fog,mode,depthwrite))
            packed=struct.pack('<'+'f'*len(vertices),*vertices)
            (dest/'g3-metadata-vertices.bin').write_bytes(packed)
            (dest/'g3-vertices.bin').write_bytes(packed)
            (dest/'g3-trace.jsonl').write_text(''.join(json.dumps(d)+'\n' for d in draws))
            (dest/'g3-metadata.json').write_text(json.dumps({'clearColor':51<<24,'clearDepth':32767}))
            arguments=[str(dest),'--metadata','--fixed-z','--out',str(dest/'render')]
            if adapted:arguments.append('--adapted')
            with redirect_stdout(io.StringIO()):replay(arguments)
            pixels=(dest/'render/reference.rgba').read_bytes()
            for x,y,id_,row,fog,mode,depthwrite in expected:
                for py in range(8):
                    for px in range(8):
                        alpha=(0,85,170,255)[px%4]
                        if mode==1 or alpha==255:
                            wanted=bytes((id_,255 if row or px in (0,7) else 0,255 if fog else 0,255))
                        elif alpha and depthwrite:
                            wanted=bytes((2,255 if px in (0,7) else 0,0,255))
                        else:wanted=bytes((32,255 if px in (0,7) else 0,0,255))
                        at=((383-y-py)*256+x+px)*4;got=pixels[at:at+4]
                        if got!=wanted:raise AssertionError((adapted,x,y,px,py,id_,mode,depthwrite,list(got),list(wanted)))
                        cases+=1
            normal=[str(dest),'--fixed-z','--out',str(dest/'normal')]
            if adapted:normal.append('--adapted')
            with redirect_stdout(io.StringIO()):replay(normal)
        if (root/'0/normal/reference.rgba').read_bytes()!=(root/'1/normal/reference.rgba').read_bytes():
            raise AssertionError('Disabled metadata branch changed the normal shader output')
    print(f'G3 metadata passed: {cases} procedural GPU pixel cases; all IDs, side/row edges, fog flags, decal alpha and partial depth ownership.')


if __name__=='__main__':main()
