#!/usr/bin/env python3
"""Drive the opt-in in-game SDK QA harness; never automates host windows.

Input packets pass through the game's normal PAD/stylus snapshot. Captures
come from its renderer and state snapshots from its original idle field loop.
The separate QA process must be live and its mutable data must be independent.
"""
import argparse
import json
from pathlib import Path
import shutil
import time
from qa_process import live_pid

ROOT=Path(__file__).resolve().parents[1]


def wait_until(predicate,timeout):
    deadline=time.monotonic()+timeout
    while time.monotonic()<deadline:
        if predicate():return
        time.sleep(.05)
    raise TimeoutError('The live QA game has not completed this request; inspect its current state')


def publish(path,text):
    pending=path.with_name(path.name+'.pending');pending.write_text(text);pending.replace(path)


def packet(data,frames,mask,x=-1,y=-1,display=0):
    sequence=time.time_ns()&0x7fffffff
    if (data/'qa-input.request').exists():raise ValueError('A QA input request is already pending')
    # The accepted packet stays in flight after its request file is removed.
    # An observation timeout must not let a new command replace that input.
    try:previous=(data/'qa-input.accepted').read_text().split()
    except FileNotFoundError:previous=[]
    if len(previous)>=2:
        old_sequence,old_frames=previous[:2]
        def old_completed():
            try:return (data/'qa-input.completed').read_text().strip()==old_sequence
            except FileNotFoundError:return False
        wait_until(old_completed,max(5,int(old_frames)/10+5))
    publish(data/'qa-input.request',f'{sequence} {frames} {mask:x} {x} {y} {display}\n')
    def completed():
        p=data/'qa-input.completed'
        try:return p.read_text().strip()==str(sequence)
        except OSError:return False
    wait_until(completed,max(5,frames/10+5))


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--profile',type=Path,default=ROOT/'local-data/vita3k-qa')
    commands=ap.add_subparsers(dest='command',required=True)
    p=commands.add_parser('input');p.add_argument('--mask',type=lambda s:int(s,0),required=True);p.add_argument('--frames',type=int,default=2)
    p=commands.add_parser('touch');p.add_argument('x',type=int);p.add_argument('y',type=int);p.add_argument('--frames',type=int,default=6)
    p=commands.add_parser('display-touch');p.add_argument('x',type=int);p.add_argument('y',type=int);p.add_argument('--frames',type=int,default=6)
    p=commands.add_parser('wait',help='Hold neutral SDK input; this overrides a movement replay');p.add_argument('frames',type=int)
    p=commands.add_parser('capture');p.add_argument('--out',type=Path,required=True)
    p=commands.add_parser('g3-capture');p.add_argument('--out',type=Path,required=True)
    p=commands.add_parser('state');p.add_argument('--out',type=Path)
    p=commands.add_parser('battle-state');p.add_argument('--out',type=Path)
    p=commands.add_parser('bag-state');p.add_argument('--out',type=Path)
    p=commands.add_parser('menu-state');p.add_argument('--out',type=Path)
    p=commands.add_parser('fixture-battle');p.add_argument('--scenario',choices=('wild','double','learn','catch'),default='wild')
    args=ap.parse_args();profile=args.profile.resolve()
    if not profile.is_relative_to((ROOT/'local-data').resolve()):raise ValueError('QA profile must be project-local')
    manifest=json.loads((profile/'profile.json').read_text())
    if manifest.get('mutable_data_shared') is not False:raise ValueError('Mutable QA data isolation is not verified')
    if not live_pid(profile):raise ValueError('The independent QA process is not running')
    data=profile/'pref/ux0/data/VITAnum'
    if not (data/'qa.enabled').is_file():raise ValueError('The native QA harness is disabled')
    def output(path):
        path=path.resolve()
        if not path.is_relative_to((ROOT/'local-data').resolve()):raise ValueError('Private QA output must stay inside local-data')
        path.parent.mkdir(parents=True,exist_ok=True);return path
    if args.command in ('input','touch','display-touch','wait'):
        frames=args.frames
        if not 1<=frames<=3600:raise ValueError('Use 1..3600 refreshes')
        mask=args.mask if args.command=='input' else 0
        if not 0<=mask<=0xfff:raise ValueError('Invalid original PAD mask')
        x,y=(args.x,args.y) if args.command in ('touch','display-touch') else (-1,-1)
        display=int(args.command=='display-touch')
        if args.command in ('touch','display-touch') and not (0<=x<(960 if display else 256) and 0<=y<(544 if display else 192)):raise ValueError('Invalid touch point')
        packet(data,frames,mask,x,y,display)
        if args.command!='wait':packet(data,6,0)
        print(f'Original SDK {args.command} completed ({frames} refreshes)')
    elif args.command=='capture':
        if not (data/'capture.enabled').is_file():raise ValueError('Native renderer captures are disabled')
        publish(data/'qa-capture.request','capture\n');wait_until(lambda:not (data/'qa-capture.request').exists(),10)
        pixels=(data/'qa-current.rgba').read_bytes()
        if len(pixels)!=960*544*4:raise ValueError('Incomplete native display capture')
        from PIL import Image
        path=output(args.out)
        Image.frombytes('RGBA',(960,544),pixels).transpose(Image.Transpose.FLIP_TOP_BOTTOM).save(path)
        print(path)
    elif args.command=='g3-capture':
        if not (data/'g3-trace.enabled').is_file():raise ValueError('Enable the native G3 trace before launching')
        if (data/'g3-trace.request').exists():raise ValueError('A native G3 capture is already pending')
        dest=output(args.out)
        if dest.exists():raise ValueError('Use a new directory to preserve prior G3 evidence')
        receipt=data/'g3-trace.captured'
        receipt.unlink(missing_ok=True)
        publish(data/'g3-trace.request','capture\n')
        wait_until(receipt.is_file,20)
        # Copy only this completed capture's explicit files. Texture names come
        # from numeric driver handles, never arbitrary paths in captured data.
        draws=[json.loads(s) for s in (data/'g3-trace.jsonl').read_text().splitlines()]
        if not draws:raise ValueError('The native G3 capture contains no draws')
        names=['g3-trace.jsonl','g3-vertices.bin','g3-native.rgba','g3-polygons.jsonl']
        if (data/'g3-state.json').is_file():names.append('g3-state.json')
        if (data/'g3-metadata.enabled').is_file():
            names+=['g3-metadata-vertices.bin','g3-metadata.rgba','g3-metadata.json']
        if (data/'g3-edges.enabled').is_file():names+=['g3-edges.rgba','g3-depth24.rgba','g3-edges.json']
        if (data/'g3-opaque-layers.enabled').is_file():
            names+=['g3-front.rgba','g3-lower.rgba','g3-front-depth24.rgba','g3-lower-depth24.rgba','g3-layers.json']
        names+=sorted({f"g3-texture-{int(d['texture'])}.rgba" for d in draws if d['useTexture']})
        dest.mkdir(parents=True)
        for name in names:shutil.copy2(data/name,dest/name)
        print(dest)
    elif args.command=='fixture-battle':
        if not (data/'qa-battle-fixture.enabled').is_file():raise ValueError('The separate unsaved battle fixture is disabled')
        publish(data/'qa-encounter.request',args.scenario+'\n')
        wait_until(lambda:not (data/'qa-encounter.request').exists(),10)
        print('Original encounter fixture requested; this does not verify story progression')
    else:
        if args.command in ('battle-state','bag-state','menu-state'):
            kind={'battle-state':'battle','bag-state':'bag','menu-state':'menu'}[args.command]
            publish(data/f'qa-{kind}.request','state\n');wait_until(lambda:not (data/f'qa-{kind}.request').exists(),10)
            state=json.loads((data/f'qa-{kind}.json').read_text());print(json.dumps(state))
            if args.out:output(args.out).write_text(json.dumps(state,indent=2)+'\n')
            return
        publish(data/'qa-state.request','state\n');wait_until(lambda:not (data/'qa-state.request').exists(),10)
        state=json.loads((data/'qa-state.json').read_text());print(json.dumps(state))
        if args.out:output(args.out).write_text(json.dumps(state,indent=2)+'\n')


if __name__=='__main__':main()
