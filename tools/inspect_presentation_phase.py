#!/usr/bin/env python3
"""Measure final nearest-scaling phase using isolated captured sprite replays.

This distinguishes a source-pattern change from the expected unequal output
pixel widths at the fixed 720/256 scale. It does not diagnose a live recording
by itself or change the viewport, camera, filtering or sprite placement.
"""
import argparse
from collections import defaultdict
import hashlib
import json
from pathlib import Path

from PIL import Image,ImageDraw


def nearest(image,width,height):
    # Exact rational pixel-center convention, independent of sampler tie error.
    xs=[((2*x+1)*image.width)//(2*width) for x in range(width)]
    ys=[((2*y+1)*image.height)//(2*height) for y in range(height)]
    src=image.load();out=Image.new('RGBA',(width,height));dest=out.load()
    for y,sy in enumerate(ys):
        for x,sx in enumerate(xs):dest[x,y]=src[sx,sy]
    return out


def fingerprint(image):
    bounds=image.getchannel('A').getbbox()
    if not bounds:raise ValueError('No visible sprite in isolated replay')
    patch=image.crop(bounds)
    return patch,hashlib.sha256(str(patch.size).encode()+patch.tobytes()).hexdigest()


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source',type=Path,help='Existing isolated replay results.json')
    parser.add_argument('--out',type=Path,required=True)
    args=parser.parse_args();source=json.loads(args.source.read_text());groups=defaultdict(list)
    for row in source['records']:
        if row['mode']!='native-prototype':continue
        path=args.source.parent/row['mode']/row['capture'].rstrip('-')/'replay/reference.rgba'
        raw=path.read_bytes()
        if len(raw)!=256*384*4:raise ValueError('Unexpected G3 framebuffer dimensions')
        image=Image.frombytes('RGBA',(256,384),raw).transpose(Image.Transpose.FLIP_TOP_BOTTOM).crop((0,0,256,192))
        base,baseHash=fingerprint(image)
        display,displayHash=fingerprint(nearest(image,720,540))
        integer,integerHash=fingerprint(nearest(image,768,576))
        groups[tuple(row['dimensions'])].append({'capture':row['capture'],'bounds':row['bounds'],
            'sourceHash':baseHash,'displayHash':displayHash,'integer3xHash':integerHash,
            'sourceSize':base.size,'displaySize':display.size,'display':display,'source':base})
    if not groups:raise ValueError('No prototype sprite records found')
    result={'scope':'Isolated software replay of captured geometry; scaling phase is not a complete explanation of reported motion',
        'scale':[45,16],'viewport':[120,2,720,540],'groups':[]}
    args.out.mkdir(parents=True,exist_ok=True)
    sheets=[]
    for dimensions,rows in sorted(groups.items()):
        summary={'dimensions':dimensions,'frames':len(rows),
            'sourcePatterns':len({r['sourceHash'] for r in rows}),
            'fixedViewportPatterns':len({r['displayHash'] for r in rows}),
            'integer3xPatterns':len({r['integer3xHash'] for r in rows}),
            'displaySizes':sorted({r['displaySize'] for r in rows}),
            'records':[{k:v for k,v in r.items() if k not in ('source','display')} for r in rows]}
        result['groups'].append(summary)
        # A 3x integer diagnostic is a control only, never a proposed viewport.
        if summary['sourcePatterns']==1 and summary['integer3xPatterns']!=1:
            raise AssertionError('Integer-scaling control changed a stable source pattern')
        distinct={}
        for row in rows:distinct.setdefault(row['displayHash'],row)
        selected=list(distinct.values())[:8]
        sheet=Image.new('RGB',(len(selected)*160,195),'#242424');draw=ImageDraw.Draw(sheet)
        for i,row in enumerate(selected):
            x=i*160;draw.text((x+6,6),row['capture'].rstrip('-'),fill='white')
            draw.text((x+6,23),f"DS {row['sourceSize'][0]}x{row['sourceSize'][1]}",fill='white')
            patch=row['display'];sheet.paste(patch,(x+(160-patch.width)//2,51),patch)
            draw.text((x+6,158),f"Vita {patch.width}x{patch.height}",fill='white')
        name=f'phase-{int(dimensions[0])}x{int(dimensions[1])}.png';sheet.save(args.out/name);sheets.append(name)
    result['contactSheets']=sheets
    (args.out/'results.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps([{k:v for k,v in group.items() if k!='records'} for group in result['groups']]))


if __name__=='__main__':main()
