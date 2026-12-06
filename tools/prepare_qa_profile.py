#!/usr/bin/env python3
"""Prepare a separate local Vita3K QA profile without sharing mutable saves.

Firmware, compiler and ROM are immutable hard links to the existing private
profile. Executables, configs, extracted assets, saves, logs and caches are
independent. No physical device, download or normal emulator profile is used.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import zipfile
from qa_process import live_pid

ROOT=Path(__file__).resolve().parents[1]


def private_path(path):
    path=path.resolve()
    if not path.is_relative_to((ROOT/'local-data').resolve()):
        raise ValueError('QA profiles must remain inside this project local-data directory')
    return path


def immutable_copy(source,target):
    if target.exists():return
    target.parent.mkdir(parents=True,exist_ok=True)
    try:os.link(source,target)
    except OSError:shutil.copy2(source,target)


def immutable_tree(source,target):
    for p in source.rglob('*'):
        if p.is_symlink():raise ValueError('Do not follow redirected profile inputs: '+str(p))
        if p.is_file():immutable_copy(p,target/p.relative_to(source))


def install(package,profile):
    with zipfile.ZipFile(package) as archive:
        if sorted(archive.namelist())!=['eboot.bin','sce_sys/param.sfo']:
            raise ValueError('Only the code-only boot VPK may be installed')
        code=archive.read('eboot.bin');metadata=archive.read('sce_sys/param.sfo')
        if code[:4]!=b'SCE\x00' or metadata[:4]!=b'\x00PSF' or b'VITANUM01' not in metadata:
            raise ValueError('The native executable/metadata did not verify')
        for name,data in (('eboot.bin',code),('sce_sys/param.sfo',metadata)):
            target=profile/'pref/ux0/app/VITANUM01'/name
            target.parent.mkdir(parents=True,exist_ok=True)
            pending=target.with_name(target.name+'.pending');pending.write_bytes(data);pending.replace(target)
        return hashlib.sha256(code).hexdigest()


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--source',type=Path,default=ROOT/'local-data/vita3k')
    ap.add_argument('--out',type=Path,default=ROOT/'local-data/vita3k-qa')
    ap.add_argument('--vpk',type=Path,required=True)
    args=ap.parse_args();source=private_path(args.source);out=private_path(args.out)
    if source==out or source.is_relative_to(out) or out.is_relative_to(source):
        raise ValueError('QA and manual profiles must be separate sibling directories')
    # Refuse live installation. A stale PID is harmless; inspect process ownership.
    if live_pid(out):raise ValueError('Stop the live QA process before installing')
    for name in ('os0','sa0','vs0'):
        immutable_tree(source/'pref'/name,out/'pref'/name)
    for name in ('libshacccg.suprx',):
        immutable_copy(source/'pref/ur0/data'/name,out/'pref/ur0/data'/name)
    rom=source/'pref/ux0/data/VITAnum/platinum.nds'
    with rom.open('rb') as stream:sha=hashlib.file_digest(stream,'sha256').hexdigest()
    supported=json.loads((ROOT/'runtime/supported_roms.json').read_text())
    if not any(r['sha256'].lower()==sha for r in supported['roms']):raise ValueError('Unsupported source ROM')
    immutable_copy(rom,out/'pref/ux0/data/VITAnum/platinum.nds')
    for p in (source/'runner').iterdir():
        if p.is_file() and p.suffix.lower() in ('.exe','.dll'):immutable_copy(p,out/'runner'/p.name)
    for name in ('shaders-builtin','data','icons','translations','plugins'):
        if (source/'runner'/name).is_dir():immutable_tree(source/'runner'/name,out/'runner'/name)
    config=(source/'runner/config.yml').read_text(encoding='utf-8-sig')
    config=re.sub(r'^pref-path:.*$',lambda _: 'pref-path: '+(out/'pref').as_posix()+'/',config,flags=re.M)
    (out/'runner/config.yml').write_text(config,encoding='utf-8')
    digest=install(args.vpk,out)
    manifest={'source_profile':str(source),'qa_profile':str(out),'eboot_sha256':digest,
              'rom_sha256':sha,'mutable_data_shared':False}
    (out/'profile.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print('Prepared independent QA profile; code SHA-256 '+digest)


if __name__=='__main__':main()
