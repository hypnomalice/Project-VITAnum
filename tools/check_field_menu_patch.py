#!/usr/bin/env python3
"""Verify field menu hooks reproduce exactly from untouched engine sources."""
from pathlib import Path
import importlib.util, subprocess
ROOT=Path(__file__).resolve().parents[1]
FILES=('src/applications/party_menu/main.c','src/applications/pokemon_summary_screen/main.c','src/applications/pokemon_summary_screen/subscreen.c')
def main():
    spec=importlib.util.spec_from_file_location('sync',ROOT/'engine/tools/scripts/sync_libntr_patch.py')
    helper=importlib.util.module_from_spec(spec);spec.loader.exec_module(helper)
    sections=helper.sections((ROOT/'patches/engine-vita-field-menus.patch').read_bytes())
    assert set(sections)==set(FILES)
    for name,(original,updated,section) in sections.items():
        base=subprocess.check_output(['git','-C',str(ROOT/'engine'),'show',f'HEAD:{name}'])
        result=helper.apply_section(base,section)
        assert helper.blob_hash(base)==original,(name,'base hash')
        assert helper.blob_hash(result)==updated,(name,'result hash')
        assert result==(ROOT/'engine'/name).read_bytes().replace(b'\r\n',b'\n'),(name,'working source drift')
    print('All three native field-menu hooks reproduce exactly from pristine engine blobs.')
if __name__=='__main__':main()
