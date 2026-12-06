#!/usr/bin/env python3
"""Asset-free GPU checks of opt-in DS texture-coordinate lookup.

Procedural texels test signed coordinates, clamp/repeat/mirror, fixed-grid
boundaries and small interpolation errors around exact representable values.
This does not test the DS's integer perspective-factor calculation.
"""
from contextlib import redirect_stdout
import io
import json
import math
from pathlib import Path
import struct
import tempfile

import replay_g3_capture as replay_module
replay=replay_module.main


def texel(x,y):return bytes((x&255,((x>>8)*32+y)&255,(x*37+y*19)&255,255))


def main():
    count=0
    with tempfile.TemporaryDirectory(prefix='vitanum-g3-sampling-') as directory:
        root=Path(directory)
        for width,height in ((8,8),(32,32),(256,8),(1024,8)):
            for repeat,mirror in ((False,False),(True,False),(True,True)):
                for fixed in (False,True):
                    dest=root/f'{width}-{height}-{int(repeat)}-{int(mirror)}-{int(fixed)}';dest.mkdir()
                    texture=b''.join(texel(x,y) for y in range(height) for x in range(width))
                    (dest/'g3-texture-1.rgba').write_bytes(texture)
                    vertices=[];expected=[]
                    values=(-32768,-32767,-32,-17,-16,-1,0,1,15,16,17,31,32,511,512,1023,32767,32768,65536)
                    for i,target in enumerate(values):
                        for perturb in (-1,0,1):
                            delta=perturb*max(1,abs(target))*2**-25
                            raw=target+delta
                            row=len(expected)//128;column=len(expected)%128
                            s=raw/(16*width);t=(16*(i%height)+.25)/(16*height)
                            # Reconstruct the actual single-precision attribute supplied to GL.
                            s,t=struct.unpack('<2f',struct.pack('<2f',s,t))
                            for x,y in ((column,row),(column+1,row),(column+1,row+1),
                                        (column+1,row+1),(column,row+1),(column,row)):
                                vertices.extend((x/128-1,1-y/96,.25,1,s,t,1,1,1,1))
                            if fixed:
                                # Ideal fixed-coordinate inputs are integers; deliberately injected
                                # sub-ULP error must not choose a neighboring texel at a boundary.
                                wrapped=(target+32768)%65536-32768
                                sx=wrapped//16
                            else:sx=math.floor(s*width)
                            sy=i%height
                            def wrap(value,size):
                                if not repeat:return min(size-1,max(0,value))
                                value%=size*(2 if mirror else 1)
                                return 2*size-1-value if mirror and value>=size else value
                            expected.append((column,row,texel(wrap(sx,width),wrap(sy,height))))
                    # Non-boundary fractional values must still truncate down,
                    # rather than round a quarter fixed-coordinate unit upward.
                    for raw in (15.25,15.75,-.25,-.75,31.25,31.75):
                        row=len(expected)//128;column=len(expected)%128
                        s=raw/(16*width)
                        for x,y in ((column,row),(column+1,row),(column+1,row+1),
                                    (column+1,row+1),(column,row+1),(column,row)):
                            vertices.extend((x/128-1,1-y/96,.25,1,s,0,1,1,1,1))
                        expected.append((column,row,texel(wrap(math.floor(raw/16),width),0)))
                    (dest/'g3-vertices.bin').write_bytes(struct.pack('<'+'f'*len(vertices),*vertices))
                    draw={'frame':1,'draw':0,'offset':0,'count':len(vertices)//10,'stride':40,
                        'texture':1,'size':[width,height],'format':7,'useTexture':1,'polygonMode':0,
                        'useWBuffer':0,'useFog':0,'viewport':[0,192,256,192],'depthFunc':513,
                        'depthMask':1,'cullEnabled':0,'cullFace':1028,'frontFace':2304,
                        'repeat':[int(repeat)]*2,'flip':[int(mirror)]*2,
                        'dsSampleGrid':int(fixed),'dsTextureSize':[width,height]}
                    (dest/'g3-trace.jsonl').write_text(json.dumps(draw)+'\n')
                    with redirect_stdout(io.StringIO()):replay([str(dest),'--out',str(dest/'render'),'--fixed-z'])
                    pixels=(dest/'render/reference.rgba').read_bytes()
                    if not fixed:
                        # Exact mirrored-repeat boundaries have a different
                        # convention from DS signed-texel addressing. Compare
                        # the disabled branch with the unchanged original GL
                        # shader instead of asserting a DS oracle for it.
                        instrument=replay_module.ds_sampling_fragment
                        replay_module.ds_sampling_fragment=lambda text:text
                        try:
                            with redirect_stdout(io.StringIO()):replay([str(dest),'--out',str(dest/'original'),'--fixed-z'])
                        finally:replay_module.ds_sampling_fragment=instrument
                        if pixels!=(dest/'original/reference.rgba').read_bytes():
                            raise AssertionError('Disabled sampling changed the original shader result')
                        count+=len(expected)
                        continue
                    for x,y,wanted in expected:
                        at=((383-y)*256+x)*4;got=pixels[at:at+4]
                        if got!=wanted:raise AssertionError((width,height,repeat,mirror,fixed,x,y,list(got),list(wanted)))
                        count+=1
    print(f'G3 sampling passed: {count} procedural GPU cases, four texture sizes, signed wrap, '+
        'clamp/repeat/mirror, exact-boundary errors and non-boundary truncation; normal sampling retained.')


if __name__=='__main__':main()
