#!/usr/bin/env python3
"""Replay private captured geometry through the actual native edge helper.

No game data is bundled. Supply a pre-correction capture containing the floor;
software GL sweeps subpixel camera positions and checks isolated alpha holes.
"""
import argparse
from array import array
from contextlib import redirect_stdout
import ctypes
import io
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from replay_g3_capture import main as replay

ROOT = Path(__file__).resolve().parents[1]


def isolated_holes(pixels):
    # The original main-engine 3D viewport occupies y192..383 in GL storage.
    pixels = pixels[192 * 256 * 4:]
    result = []
    for y in range(1, 191):
        for x in range(1, 255):
            p = (y * 256 + x) * 4 + 3
            if pixels[p] < 32 and all(pixels[p + n] > 240 for n in (-4, 4, -1024, 1024)):
                result.append([x, 191-y])
    return result


def compile_helper(directory):
    header = (ROOT / 'engine/subprojects/libntr/include/simulator/g3_draw.h').read_text()
    vertex = re.search(r'typedef struct\s*\{[^}]+\}\s*G3SIM_Vertex_t;', header)
    if not vertex:
        raise ValueError('Review the authoritative portable vertex definition')
    source = directory / 'coverage.cpp'
    source.write_text('typedef float GLfloat;\n' + vertex[0] + '''
#include "g3_coverage.h"
#include "g3_projection.h"
static_assert(sizeof(G3SIM_Vertex_t) == 40, "Captured vertex ABI changed");
extern "C" void expand(const G3SIM_Vertex_t *src, G3SIM_Vertex_t *dst, unsigned count) {
    for (unsigned i=0; i<count; i+=3) Vitanum_ExpandRasterTriangle(src+i, dst+i);
}
extern "C" void project(G3SIM_Vertex_t *vertices, unsigned count) {
    for (unsigned i=0; i<count; ++i) {
        auto &v=vertices[i];
        auto w=std::int32_t(std::llround(double(v.w)*4096));
        auto x=std::int32_t(std::llround(double(v.x)*w));
        auto y=std::int32_t(std::llround(double(v.y)*w));
        Vitanum_ProjectDSVertex(x,y,w,0xbfff0000u,&v.x,&v.y);
    }
}
''')
    library = directory / 'coverage.so'
    compiler = os.environ.get('CXX') or next((shutil.which(x) for x in ('c++','g++','clang++','clang++-18') if shutil.which(x)), None)
    if not compiler: raise ValueError('A host C++17 compiler is required (set CXX)')
    subprocess.run([compiler, '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror',
        '-shared', '-fPIC', '-I', str(ROOT / 'runtime/platform'), str(source), '-o', str(library)], check=True)
    dll = ctypes.CDLL(str(library))
    function = dll.expand
    function.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint]
    function.restype = None
    project = dll.project
    project.argtypes = [ctypes.c_void_p,ctypes.c_uint]
    project.restype = None
    return function,project


def expand_bytes(function, data):
    output = ctypes.create_string_buffer(len(data))
    function(ctypes.c_char_p(data), output, len(data)//40)
    return output.raw


def check_attribute_planes(function):
    # Unequal W, tilted depth and nonuniform UV/color expose an interpolation
    # change even when flat floor triangles would appear unchanged.
    src = array('f', [-.2,-.3,.1,1.2,0,0,.2,.3,.4,1,
                      .4,-.2,.4,2.8,3,0,.7,.8,.9,1,
                      .1, .5,.7,4.1,1,2,.3,.9,.6,1])
    for reverse in (False, True):
        before = [list(src[i:i+10]) for i in range(0,30,10)]
        if reverse: before.reverse()
        data = array('f', [v for row in before for v in row]).tobytes()
        transformed = array('f'); transformed.frombytes(expand_bytes(function, data))
        after = [list(transformed[i:i+10]) for i in range(0,30,10)]
        def at(rows, point):
            a,b,c = rows
            area = (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
            u = ((point[0]-a[0])*(c[1]-a[1])-(point[1]-a[1])*(c[0]-a[0]))/area
            v = ((b[0]-a[0])*(point[1]-a[1])-(b[1]-a[1])*(point[0]-a[0]))/area
            weights = (1-u-v,u,v)
            inv_w = sum(k/row[3] for k,row in zip(weights,rows))
            return [sum(k*row[2] for k,row in zip(weights,rows)),inv_w] + [
                sum(k*row[n]/row[3] for k,row in zip(weights,rows))/inv_w for n in range(4,10)]
        for point in ((0,0),(.1,.1),(.05,-.1)):
            if max(abs(a-b) for a,b in zip(at(before,point),at(after,point))) > 1e-6:
                raise ValueError('Coverage helper changed the interior attribute planes')
        for a,b in zip(before,after):
            if abs(a[0]-b[0])*128 > .062501 or abs(a[1]-b[1])*96 > .062501:
                raise ValueError('Coverage helper exceeded its edge bound')
    for bad in (array('f',[0]*30), array('f',list(src[:10])*3)):
        if expand_bytes(function,bad.tobytes()) != bad.tobytes():
            raise ValueError('Degenerate geometry must remain unchanged')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('capture', type=Path, nargs='+')
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--phases', type=int, default=32)
    parser.add_argument('--ds-pixel-grid', action='store_true', help='Check projection/coverage interaction; clip positions are reconstructed from this pre-projection capture')
    args = parser.parse_args()
    if not 1 <= args.phases <= 256: raise ValueError('Use 1..256 camera phases')
    args.out.mkdir(parents=True,exist_ok=True)
    report = {'phases':args.phases,'captures':[], 'attribute_planes':'passed', 'ds_pixel_grid':args.ds_pixel_grid}
    with tempfile.TemporaryDirectory(prefix='vitanum-coverage-') as directory:
        function,project = compile_helper(Path(directory))
        check_attribute_planes(function)
        for index, capture in enumerate(args.capture):
            result = {'capture':str(capture), 'cases':[]}
            for phase in range(args.phases):
                for enabled in (False,True):
                    def transform(data, draw):
                        values = array('f'); values.frombytes(data)
                        for i in range(0,len(values),10):
                            values[i] += (phase/args.phases)/128
                            values[i+1] += (phase/args.phases)/96
                        data = values.tobytes()
                        if args.ds_pixel_grid:
                            storage = ctypes.create_string_buffer(data,len(data))
                            project(storage,len(data)//40)
                            data = storage.raw
                        if enabled and draw['format'] not in (1,6) and all(values[i] >= 1 for i in range(9,len(values),10)):
                            data = expand_bytes(function,data)
                        return data
                    dest = args.out / f'{index:02}-{phase:03}-{"coverage" if enabled else "baseline"}'
                    with redirect_stdout(io.StringIO()):
                        replay([str(capture),'--out',str(dest),'--fixed-z'],vertex_transform=transform)
                    holes = isolated_holes((dest/'reference.rgba').read_bytes())
                    result['cases'].append({'phase':phase,'coverage':enabled,'holes':holes})
            report['captures'].append(result)
            before = sum(len(c['holes']) for c in result['cases'] if not c['coverage'])
            after = sum(len(c['holes']) for c in result['cases'] if c['coverage'])
            print(f'{capture}: isolated coverage holes {before} -> {after} across {args.phases} camera phases',flush=True)
    (args.out/'coverage-report.json').write_text(json.dumps(report,indent=2))
    before = sum(len(c['holes']) for r in report['captures'] for c in r['cases'] if not c['coverage'])
    after = sum(len(c['holes']) for r in report['captures'] for c in r['cases'] if c['coverage'])
    if before == 0 and not args.ds_pixel_grid:
        raise ValueError('No baseline reproduction: this capture cannot validate the fix')
    if after: raise ValueError('Isolated coverage holes remain with the correction')
    print('Opaque coverage regression passed; original interior depth/UV/color planes preserved.')


if __name__ == '__main__': main()
