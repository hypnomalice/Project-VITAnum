#!/usr/bin/env python3
"""Reuse exact verified installed ROM assets before creating an import staging tree."""
import argparse
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]

CACHE_HELPER='''static bool Vitanum_ExistingAssetsMatch(SDL_RWops *rom,const fs::path &root,
    const std::vector<Asset> &assets)
{
    std::array<unsigned char,16384> expected{},actual{};
    for (const auto &asset : assets) {
        if (cancel) fail("ROM import canceled.");
        const auto path=root/asset.path;
        File file(SDL_RWFromFile(path.u8string().c_str(),"rb"),SDL_RWclose);
        if (!file || SDL_RWsize(file.get())!=asset.size) return false;
        for (uint32_t offset=0;offset<asset.size;) {
            size_t count=std::min<size_t>(expected.size(),asset.size-offset);
            read(rom,uint64_t(asset.start)+offset,expected.data(),count);
            if (SDL_RWread(file.get(),actual.data(),1,count)!=count
                || std::memcmp(expected.data(),actual.data(),count)!=0) return false;
            offset+=static_cast<uint32_t>(count);
        }
    }
    return true;
}
'''


def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('output',type=Path);args=ap.parse_args()
    text=(ROOT/'engine/src/port/rom_import.cpp').read_text()
    marker='void extract(const char *filename, const fs::path &destination) {'
    if text.count(marker)!=1:raise ValueError('Review original import entry point')
    text=text.replace(marker,CACHE_HELPER+'\n'+marker)
    marker='    for (const auto &asset : assets) safeDestination(root, asset.path);'
    if text.count(marker)!=1:raise ValueError('Review destination validation boundary')
    text=text.replace(marker,marker+'''
    if (Vitanum_ExistingAssetsMatch(rom.get(),root,assets)) {
        std::fprintf(stderr,"[rom assets] existing files verified byte-for-byte; extraction skipped\\n");
        return;
    }
''')
    args.output.parent.mkdir(parents=True,exist_ok=True)
    if not args.output.is_file() or args.output.read_text()!=text:args.output.write_text(text)


if __name__=='__main__':main()
