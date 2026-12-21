#!/usr/bin/env python3
"""Compare native resolve inputs/output with the checked integer fixture."""
import argparse,json
from pathlib import Path
from check_g3_resolve import MODES,compare
def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('data',type=Path);ap.add_argument('--fixture',type=Path,required=True);ap.add_argument('--out',type=Path)
    args=ap.parse_args();state=json.loads((args.data/'resolve-probe.json').read_text())
    if state['glError'] or (state['width'],state['height'],state['modes'])!=(256,384,3):raise ValueError('Native resolve contract/GL error')
    for i in range(5):
        if (args.data/f'resolve-probe-input-{i}.rgba').read_bytes()!=(args.fixture/f'input-{i}.rgba').read_bytes():raise ValueError(f'Native input {i} differs from checked fixture')
    reports=[]
    top=(args.fixture/'input-0.rgba').read_bytes();edges=(args.fixture/'input-2.rgba').read_bytes();coverage=(args.fixture/'input-4.rgba').read_bytes()
    for i,mode in enumerate(MODES):
        actual=(args.data/f'resolve-probe-{i}-rgba').read_bytes()
        report=compare(actual,(args.fixture/f'expected-{i}.rgba').read_bytes());report['mode']=list(mode)
        unchanged=changed=0
        for at in range(0,len(top),4):
            if not edges[at+3] and (not mode[0] or not mode[1] or coverage[at]>=31):
                unchanged+=1;changed+=actual[at:at+4]!=top[at:at+4]
        report.update(untouched_pixels=unchanged,untouched_changed=changed);reports.append(report)
    result={'scope':'Native integer edge/fog/AA resolve contract; not DS visibility, game composition or motion fidelity',
        'inputs_exact':True,'pixels':sum(r['pixels'] for r in reports),'mismatches':sum(r['mismatches'] for r in reports),'cases':reports}
    if args.out:args.out.parent.mkdir(parents=True,exist_ok=True);args.out.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result))
    if result['mismatches'] or any(r['untouched_changed'] for r in reports):raise ValueError('Native resolve differs; preserve failed evidence')
if __name__=='__main__':main()
