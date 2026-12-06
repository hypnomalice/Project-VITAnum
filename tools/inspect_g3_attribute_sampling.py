#!/usr/bin/env python3
"""Compare ideal and integer-factor UV lookup in captured rectangular polygons.

This measures the isolated interpolation difference, not final native pixels or
retail fidelity. It deliberately excludes clipped/nonrectangular polygons and
nonseparable UVs rather than inventing a general polygon reference.
"""
import argparse
from collections import Counter
from fractions import Fraction
import json
from pathlib import Path
import tempfile

from check_g3_attribute_interpolation import compile_model, evaluate


def rectangle(poly):
    clip=poly['clip'];host=poly['host']
    if len(clip)!=4 or len(host)!=6 or len({v[3] for v in clip})!=1:return None
    host=[host[i] for i in (0,1,2,4)] # Original quad -> submitted two-triangle order.
    projected=[((v[0]+1)*128,(1-v[1])*96) for v in host]
    points=[(round(x),round(y)) for x,y in projected]
    # A fractional baseline is not a DS sample grid. Rounding it here would
    # silently change the tested renderer and manufacture a comparison.
    if any(abs(x-ix)>.001 or abs(y-iy)>.001
           for (x,y),(ix,iy) in zip(projected,points)):return None
    xs=sorted({p[0] for p in points});ys=sorted({p[1] for p in points})
    if len(xs)!=2 or len(ys)!=2 or len(set(points))!=4:return None
    if not (0<=xs[0]<xs[1]<=256 and 0<=ys[0]<ys[1]<=192):return None
    corners={p:v for p,v in zip(points,clip)}
    uv={p:tuple(round(v[k]*poly['size'][k-4]*16) for k in (4,5)) for p,v in corners.items()}
    if any(abs(v[k]*poly['size'][k-4]*16-uv[p][k-4])>.001
           for p,v in corners.items() for k in (4,5)):return None
    left,top=xs[0],ys[0];right,bottom=xs[1],ys[1]
    if uv[left,top][0]!=uv[left,bottom][0] or uv[right,top][0]!=uv[right,bottom][0]:return None
    if uv[left,top][1]!=uv[right,top][1] or uv[left,bottom][1]!=uv[right,bottom][1]:return None
    w=clip[0][3];shift=((w.bit_length()+3)//4)*4-16
    normalized=w>>shift if shift>=0 else w<<-shift
    return xs,ys,uv[left,top],uv[right,bottom],normalized


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('capture',type=Path)
    parser.add_argument('--out',type=Path,required=True)
    args=parser.parse_args();counts=Counter();groups={};examples=[]
    with tempfile.TemporaryDirectory(prefix='vitanum-attribute-capture-') as directory:
        model=compile_model(directory)
        paths=sorted(args.capture.glob('*g3-polygons.jsonl'))
        if not paths:raise ValueError('No exact polygon captures found')
        for path in paths:
            for line in path.read_text().splitlines():
                poly=json.loads(line);counts['polygons']+=1
                rect=rectangle(poly)
                if not rect:continue
                xs,ys,begin,end,w=rect;counts['rectangles']+=1
                if poly.get('format')!=3 or not poly.get('scanlines'):continue
                counts['pltt16Rectangles']+=1
                sizes=[xs[1]-xs[0],ys[1]-ys[0]];axisResults=[]
                for axis in (0,1):
                    different=[];mapping=[]
                    for position in range(sizes[axis]):
                        actual=evaluate(model,axis,sizes[axis],position,w,w,begin[axis],end[axis])
                        if actual is None:raise ValueError((path,poly['polygon'],rect))
                        ideal=(Fraction(begin[axis])+(end[axis]-begin[axis])*Fraction(position,sizes[axis])).__floor__()
                        integer=actual[0]
                        # Signed address wrapping precedes clamp/repeat/mirror.
                        old=((ideal+32768)%65536-32768)//16
                        new=((integer+32768)%65536-32768)//16
                        mapping.append(new)
                        if old!=new:different.append([position,old,new])
                    axisResults.append(different)
                    counts['axisSamples']+=sizes[axis];counts['differentAxisSamples']+=len(different)
                    key=(axis,sizes[axis],begin[axis],end[axis],w)
                    group=groups.setdefault(key,{'axis':'st'[axis],'span':sizes[axis],
                        'begin':begin[axis],'end':end[axis],'normalizedW':w,'instances':0,
                        'changed':different,'texelMapping':mapping})
                    group['instances']+=1
                if any(axisResults):
                    counts['affectedRectangles']+=1
                    if len(examples)<16:examples.append({'file':path.name,'polygon':poly['polygon'],
                        'textureOffset':poly['textureOffset'],'size':poly['size'],'screenSize':sizes,
                        'fixedUV':[begin,end],'normalizedW':w,'changedST':axisResults})
    report={'scope':'Isolated ideal-rational versus public DS integer-factor model; not native image or retail approval',
        'counts':dict(counts),'pltt16AxisGroups':list(groups.values()),'examples':examples}
    args.out.parent.mkdir(parents=True,exist_ok=True);args.out.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({'counts':dict(counts),'uniqueAxisGroups':len(groups),'report':str(args.out)}))


if __name__=='__main__':main()
