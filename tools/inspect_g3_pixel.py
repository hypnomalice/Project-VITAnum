#!/usr/bin/env python3
"""Locate captured triangle/material candidates at DS pixels; read-only diagnosis.

This ideal CPU hit/sampling calculation does not reproduce every GPU edge/depth
tie. Shared triangle diagonals may list both primitives; it is not a retail oracle.
"""
import argparse,json,math,struct
from pathlib import Path

def area(a,b,c):return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('data',type=Path);ap.add_argument('--prefix',default='movement-0348-')
    ap.add_argument('--pixel',action='append',required=True,help='x,y in upper DS screen');ap.add_argument('--out',type=Path,required=True)
    args=ap.parse_args();base=args.data;prefix=args.prefix
    draws=[json.loads(s) for s in (base/(prefix+'g3-trace.jsonl')).read_text().splitlines()]
    polygons=[json.loads(s) for s in (base/(prefix+'g3-polygons.jsonl')).read_text().splitlines()]
    vertices=(base/(prefix+'g3-vertices.bin')).read_bytes();textures={};results=[]
    images={name:(base/(prefix+name)).read_bytes() for name in ('g3-native.rgba','g3-front.rgba','g3-lower.rgba','g3-front-depth24.rgba')}
    for spec in args.pixel:
        x,y=map(int,spec.split(','))
        if not 0<=x<256 or not 0<=y<192:raise ValueError('Upper-screen DS pixel required')
        at=((383-y)*256+x)*4;point=(x+.5,383-y+.5);hits=[]
        depth=images['g3-front-depth24.rgba'][at:at+4];native_depth=(depth[0]<<16)|(depth[1]<<8)|depth[2]
        for draw in draws:
            vx,vy,vw,vh=draw['viewport']
            if not (vx<=point[0]<vx+vw and vy<=point[1]<vy+vh):continue
            if draw['useFog'] or draw['useWBuffer']:raise ValueError('Current inspector only supports unfogged Z captures')
            for index in range(0,draw['count'],3):
                tri=[struct.unpack_from('<10f',vertices,draw['offset']+(index+i)*40) for i in range(3)]
                screen=[(vx+(v[0]+1)*vw/2,vy+(v[1]+1)*vh/2) for v in tri];a=area(*screen)
                if abs(a)<1e-12:continue
                front=a<0 if draw['frontFace']==2304 else a>0
                if draw['cullEnabled'] and (draw['cullFace']==1032 or draw['cullFace']==1028 and front or draw['cullFace']==1029 and not front):continue
                bary=[area(screen[1],screen[2],point)/a,area(screen[2],screen[0],point)/a,area(screen[0],screen[1],point)/a]
                if min(bary)<-1e-6:continue
                inverse=sum(b/v[3] for b,v in zip(bary,tri))
                if inverse<=0:continue
                attrs=[sum(b*v[k]/v[3] for b,v in zip(bary,tri))/inverse for k in range(4,10)]
                z=sum(b*v[2] for b,v in zip(bary,tri))*.5+.5;texel=(255,255,255,255);address=None
                if draw['useTexture']:
                    key=draw['texture']
                    if key not in textures:textures[key]=(base/(prefix+f'g3-texture-{key}.rgba')).read_bytes()
                    coords=[]
                    for axis in range(2):
                        size=draw['size'][axis];uv=attrs[axis]
                        if draw.get('dsSampleGrid'):
                            fixed=uv*size*16;fixed=math.floor(fixed+max(abs(fixed),1)*2**-20);fixed=(fixed+32768)%65536-32768;coord=fixed//16
                        else:coord=math.floor(uv*size)
                        if not draw['repeat'][axis]:coord=max(0,min(size-1,coord))
                        elif draw['flip'][axis]:
                            coord%=size*2
                            if coord>=size:coord=size*2-1-coord
                        else:coord%=size
                        coords.append(coord)
                    offset=(coords[1]*draw['size'][0]+coords[0])*4;texel=tuple(textures[key][offset:offset+4]);address=coords
                alpha=attrs[5]*(1 if draw['polygonMode']==1 else texel[3]/255)
                if alpha<=0:continue
                rgb=[attrs[2+i]*(1-texel[3]/255)+texel[i]/255*(texel[3]/255) if draw['polygonMode']==1 else attrs[2+i]*texel[i]/255 for i in range(3)]
                candidates=[]
                for poly in polygons:
                    if poly['textureOffset']!=draw['textureOffset']:continue
                    xx=[(v[0]+1)*128 for v in poly['host']];yy=[(1-v[1])*96 for v in poly['host']]
                    if min(xx)-1<=x<=max(xx)+1 and min(yy)-1<=y<=max(yy)+1:
                        candidates.append({'polygon':poly['polygon'],'id':(poly['polygonAttr']>>24)&63,'alpha5':(poly['polygonAttr']>>16)&31,
                            'bounds':[min(xx),min(yy),max(xx),max(yy)],'vertices':len(poly['clip'])})
                hits.append({'draw':draw['draw'],'triangle':index//3,'row_pair':index//6,'textureOffset':draw['textureOffset'],
                    'textureAddress':address,'texel':list(texel),'sourceAlpha':alpha,'sourceRGB':[round(c*255,3) for c in rgb],
                    'depth24':round(z*16777216),'nativeDepthDifference':round(z*16777216)-native_depth,'depthMask':draw['depthMask'],
                    'boundarySample':min(abs(b) for b in bary)<1e-6,'sourceCandidates':candidates})
        hits.sort(key=lambda h:abs(h['nativeDepthDifference']))
        results.append({'xy':[x,y],'native':list(images['g3-native.rgba'][at:at+4]),'front':list(images['g3-front.rgba'][at:at+4]),
            'lower':list(images['g3-lower.rgba'][at:at+4]),'depth24':native_depth,'hits':hits})
    report={'scope':__doc__,'capture':prefix,'pixels':results};args.out.parent.mkdir(parents=True,exist_ok=True);args.out.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps([{'xy':r['xy'],'native':r['native'],'front':r['front'],'hits':len(r['hits']),
        'nearest':[{'draw':h['draw'],'alpha':round(h['sourceAlpha'],3),'depthDifference':h['nativeDepthDifference'],'textureOffset':h['textureOffset'],
                    'polygons':[p['polygon'] for p in h['sourceCandidates']]} for h in r['hits'][:4]]} for r in results]))
if __name__=='__main__':main()
