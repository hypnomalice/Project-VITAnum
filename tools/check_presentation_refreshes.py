#!/usr/bin/env python3
"""Check a seeded Outside walk with no pre-composition GPU readbacks.

Use explicit render/input clocks, not a fitted image offset. This fixed fixture
also expects its interleaved 60-Hz presentations to retain the prior 30-Hz scene.
"""
import argparse
import json
from pathlib import Path


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('traced',type=Path);parser.add_argument('display_only',type=Path)
    parser.add_argument('--out',type=Path,required=True);args=parser.parse_args()
    def load(folder,name):return json.loads((folder/name).read_text())
    a=load(args.traced,'end-state.json');b=load(args.display_only,'end-state.json')
    if a!=b or a['map']!=411:raise ValueError('Expected matching completed Outside fixtures')
    if load(args.traced,'profile.json')['eboot_sha256']!=load(args.display_only,'profile.json')['eboot_sha256']:
        raise ValueError('Different test executable versions')
    seed=load(args.traced,'movement-replay-seed.json')
    if seed!=load(args.display_only,'movement-replay-seed.json') or seed['seed']!=0x56495441 or seed['boundary']!='new-save-exit':
        raise ValueError('Replay seed/lifecycle differs')
    run=load(args.display_only,'run.json');flags=set(run['flags'])
    if not run['displayOnly'] or 'g3-display-sequence.enabled' not in flags or flags & {
        'g3-trace.enabled','raster-trace.enabled','capture.enabled','g3-metadata.enabled','g3-edges.enabled'}:
        raise ValueError('Display control includes pre-composition tracing or auxiliary passes')
    paths=sorted(args.display_only.glob('*g3-display.rgba'))
    expected={f'movement-{tick:04d}-g3-display.rgba' for tick in range(348,457)}
    if {p.name for p in paths}!=expected:raise ValueError('Expected all 109 consecutive presentation refreshes')
    colors={};clocks={}
    for path in paths:
        tick=int(path.name.split('-')[1]);colors[tick]=path.read_bytes()
        clock=load(args.display_only,path.name.replace('.rgba','.json'));clocks[tick]=clock
        if len(colors[tick])!=960*544*4 or clock['sourceTick']!=tick or clock['inputTick']!=tick+1 or not clock['displayOnly']:
            raise ValueError(f'Invalid display size/clock: {path.name}')
    full=sorted(args.traced.glob('*g3-display.rgba'))
    if len(full)!=55:raise ValueError('Expected all 55 geometry screens in the traced fixture')
    for path in full:
        tick=int(path.name.split('-')[1]);clock=load(args.traced,path.name.replace('.rgba','.json'))
        if clock['sourceTick']!=tick or clock['inputTick']!=tick+1 or clock['displayOnly'] or clock['renderFrame']!=clocks[tick]['renderFrame']:
            raise ValueError(f'Trace/display clock alignment differs: {path.name}')
        if path.read_bytes()!=colors[tick]:raise ValueError(f'Display changed without pre-composition readbacks: {path.name}')
    inactive=[]
    for tick in range(349,457,2):
        if colors[tick]!=colors[tick-1]:raise ValueError(f'Inactive presentation did not retain the preceding scene: {tick}')
        inactive.append(tick)
    result={'scope':'Seeded Twinleaf fixture; not retail rendering, arbitrary G2 animation or live performance approval',
        'geometry_screens':len(full),'display_refreshes':len(paths),'retained_intermediate_refreshes':len(inactive),
        'seed':seed,'explicit_clock_alignment':True,'pre_composition_readbacks':False,'color_differences':0}
    args.out.parent.mkdir(parents=True,exist_ok=True);args.out.write_text(json.dumps(result,indent=2)+'\n')
    print(f'Display control passed: {len(full)} traced screens identical without pre-composition readbacks; {len(paths)} explicit clocks and {len(inactive)} retained intermediate scenes.')


if __name__=='__main__':main()
