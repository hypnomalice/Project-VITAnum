#!/usr/bin/env python3
"""Compile the generated viewport conversion and dispatch case bodies.

Exercise the actual native adapter against command payloads with unrelated
slot-zero contents. This checks parameter ownership, not raster accuracy.
"""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def case(source, start):
    at = source.index('case DRAW_CMD_G3_VIEWPORT:', start)
    return source[at:source.index('break;', at) + len('break;')]


def main():
    compiler = os.environ.get('CXX') or next((shutil.which(c) for c in
        ('c++', 'g++', 'clang++', 'clang++-18') if shutil.which(c)), None)
    if not compiler:
        raise ValueError('Set CXX to a host C++17 compiler')
    with tempfile.TemporaryDirectory(prefix='vitanum-viewport-') as directory:
        temp = Path(directory)
        generated = temp/'frontend.cpp'
        subprocess.run([sys.executable, str(ROOT/'tools/generate_frontend_build.py'),
            str(generated)], check=True, stdout=subprocess.DEVNULL)
        source = generated.read_text()
        conversion = case(source, source.index('static void ConvertMsgParams(draw_msg_t *msg) {'))
        dispatch = case(source, source.index('void SIM_HandleG3Command(draw_msg_t *msg) {'))
        test = temp/'check.cpp'
        test.write_text(r'''
#include <cassert>
#include <cstdint>
enum { DRAW_CMD_G3_VIEWPORT };
struct draw_msg_t {
    unsigned type;
    union { std::uint32_t numU32; std::uint64_t numsU64[33]; } data;
};
static unsigned received;
static void Vitanum_SetDSViewport(unsigned value) { received=value; }
static void convert(draw_msg_t *msg) {
    auto tmpMsg=*msg;
    switch(msg->type) {
''' + conversion + r'''
    }
}
static void dispatch(draw_msg_t *msg) {
    switch(msg->type) {
''' + dispatch + r'''
    }
}
int main() {
    std::uint32_t value=0xbfff0000u;
    for(unsigned i=0;i<10000;++i) {
        draw_msg_t msg{};msg.type=DRAW_CMD_G3_VIEWPORT;
        // Register/FIFO/list decoding uses slot one for the packed parameter.
        // Slot zero may contain a register address or previous command data.
        msg.data.numsU64[0]=0x001f8080u ^ i;
        msg.data.numsU64[1]=value;
        convert(&msg);dispatch(&msg);assert(received==value);
        // Already packed messages bypass conversion at the original caller.
        msg.data.numU32=value;dispatch(&msg);assert(received==value);
        value=value*1664525u+1013904223u;
    }
}
''')
        binary = temp/'check'
        subprocess.run([compiler, '-std=c++17', '-O2', '-Wall', '-Wextra',
            '-Werror', str(test), '-o', str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
    print('Generated viewport command passed: 10,000 converted and packed payloads.')


if __name__ == '__main__':
    main()
