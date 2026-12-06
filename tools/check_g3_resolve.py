#!/usr/bin/env python3
"""Execute the canonical edge/AA kernel against the independent integer model."""
import argparse,ctypes as c,ctypes.util,json,os,re,shutil,subprocess,tempfile
from pathlib import Path
from replay_g2_capture import bind
ROOT=Path(__file__).resolve().parents[1]
SIZE=256*384*4
NAMES=('topSource','lowerSource','edgeSource','edgeFogSource','coverageSource')
MODES=((0,0,0),(1,0,1),(1,1,1))

def fragment_glsl():
    text=(ROOT/'runtime/shaders/g3_resolve.cg').read_text()
    text=re.sub(r'(?m)^(sampler2D|float) (\w+);',r'uniform \1 \2;',text)
    text=re.sub(r'\bfloat([234])\b',r'vec\1',text).replace('tex2D(','texture(')
    marker='vec4 main(vec2 inputUV : TEXCOORD0) : COLOR0'
    if text.count(marker)!=1 or text.count('return result;')!=1:raise ValueError('Review resolve shader interface')
    return '#version 330 core\nin vec2 inputUV;\nout vec4 outputColor;\n'+text.replace(marker,'void main()').replace('return result;','outputColor=result;')

def render(inputs,mode):
    os.environ.update(LIBGL_ALWAYS_SOFTWARE='1',EGL_PLATFORM='surfaceless',GALLIUM_DRIVER='llvmpipe',LP_NUM_THREADS='2')
    egl=c.CDLL(ctypes.util.find_library('EGL'));gl=c.CDLL(ctypes.util.find_library('GL'))
    p,i,u,f=c.c_void_p,c.c_int,c.c_uint,c.c_float
    display=bind(egl,'eglGetDisplay',p,p)(None)
    if not bind(egl,'eglInitialize',u,p,c.POINTER(i),c.POINTER(i))(display,None,None):raise ValueError('EGL init failed')
    bind(egl,'eglBindAPI',u,u)(0x30A2);config,count=p(),i()
    attrs=(i*15)(0x3033,1,0x3040,8,0x3024,8,0x3023,8,0x3022,8,0x3021,8,0x3025,24,0x3038)
    bind(egl,'eglChooseConfig',u,p,c.POINTER(i),c.POINTER(p),i,c.POINTER(i))(display,attrs,c.byref(config),1,c.byref(count))
    surface=bind(egl,'eglCreatePbufferSurface',p,p,p,c.POINTER(i))(display,config,(i*5)(0x3057,256,0x3056,384,0x3038))
    context=bind(egl,'eglCreateContext',p,p,p,p,c.POINTER(i))(display,config,None,(i*7)(0x3098,3,0x30FB,3,0x30FD,2,0x3038))
    if not surface or not context or not bind(egl,'eglMakeCurrent',u,p,p,p,p)(display,surface,surface,context):raise ValueError('No GL context')
    renderer=bind(gl,'glGetString',c.c_char_p,u)(0x1F01).decode()
    if not any(s in renderer.lower() for s in ('llvmpipe','softpipe')):raise ValueError('Expected software GPU')
    program=bind(gl,'glCreateProgram',u)()
    vertex='#version 330 core\nlayout(location=0) in vec2 position;layout(location=1) in vec2 texCoord;out vec2 inputUV;void main(){gl_Position=vec4(position,0,1);inputUV=texCoord;}'
    for kind,text in ((0x8B31,vertex),(0x8B30,fragment_glsl())):
        shader=bind(gl,'glCreateShader',u,u)(kind);encoded=c.c_char_p(text.encode())
        bind(gl,'glShaderSource',None,u,i,c.POINTER(c.c_char_p),c.POINTER(i))(shader,1,c.byref(encoded),None)
        bind(gl,'glCompileShader',None,u)(shader);ok=i();bind(gl,'glGetShaderiv',None,u,u,c.POINTER(i))(shader,0x8B81,c.byref(ok))
        if not ok.value:
            log=c.create_string_buffer(16384);bind(gl,'glGetShaderInfoLog',None,u,i,c.POINTER(i),c.c_char_p)(shader,len(log),None,log);raise ValueError(log.value.decode())
        bind(gl,'glAttachShader',None,u,u)(program,shader)
    bind(gl,'glLinkProgram',None,u)(program);ok=i();bind(gl,'glGetProgramiv',None,u,u,c.POINTER(i))(program,0x8B82,c.byref(ok))
    if not ok.value:raise ValueError('Resolve link failed')
    bind(gl,'glUseProgram',None,u)(program)
    vao,vbo=u(),u();bind(gl,'glGenVertexArrays',None,i,c.POINTER(u))(1,c.byref(vao));bind(gl,'glBindVertexArray',None,u)(vao)
    bind(gl,'glGenBuffers',None,i,c.POINTER(u))(1,c.byref(vbo));bind(gl,'glBindBuffer',None,u,u)(0x8892,vbo)
    quad=(f*24)(-1,-1,0,0,1,-1,1,0,1,1,1,1,1,1,1,1,-1,1,0,1,-1,-1,0,0)
    bind(gl,'glBufferData',None,u,c.c_ssize_t,p,u)(0x8892,c.sizeof(quad),quad,0x88E4)
    for index,offset in ((0,0),(1,8)):
        bind(gl,'glEnableVertexAttribArray',None,u)(index);bind(gl,'glVertexAttribPointer',None,u,i,u,c.c_ubyte,i,p)(index,2,0x1406,0,16,p(offset))
    for slot,(name,data) in enumerate(zip(NAMES,inputs)):
        if len(data)!=SIZE:raise ValueError('Resolve input size')
        texture=u();bind(gl,'glGenTextures',None,i,c.POINTER(u))(1,c.byref(texture));bind(gl,'glActiveTexture',None,u)(0x84C0+slot)
        bind(gl,'glBindTexture',None,u,u)(0x0DE1,texture);bind(gl,'glTexImage2D',None,u,i,i,i,i,i,u,u,p)(0x0DE1,0,0x8058,256,384,0,0x1908,0x1401,c.c_char_p(data))
        for param,value in ((0x2800,0x2600),(0x2801,0x2600),(0x2802,0x812F),(0x2803,0x812F)):bind(gl,'glTexParameteri',None,u,u,i)(0x0DE1,param,value)
        loc=bind(gl,'glGetUniformLocation',i,u,c.c_char_p)(program,name.encode());bind(gl,'glUniform1i',None,i,i)(loc,slot)
    for name,value in zip(('antialias','hasCoverage','hasEdgeFog'),mode):
        loc=bind(gl,'glGetUniformLocation',i,u,c.c_char_p)(program,name.encode());bind(gl,'glUniform1f',None,i,f)(loc,value)
    for state in (0x0B71,0x0BE2,0x0B44,0x0BD0):bind(gl,'glDisable',None,u)(state)
    bind(gl,'glViewport',None,i,i,i,i)(0,0,256,384);bind(gl,'glDrawArrays',None,u,i,i)(0x0004,0,6)
    raw=(c.c_ubyte*SIZE)();bind(gl,'glReadPixels',None,i,i,i,i,u,u,p)(0,0,256,384,0x1908,0x1401,raw)
    error=bind(gl,'glGetError',u)()
    if error:raise ValueError(f'GL error {error:x}')
    result=bytes(raw)
    bind(egl,'eglMakeCurrent',u,p,p,p,p)(display,None,None,None)
    bind(egl,'eglDestroyContext',u,p,p)(display,context);bind(egl,'eglDestroySurface',u,p,p)(display,surface);bind(egl,'eglTerminate',u,p)(display)
    return result

def compare(actual,expected):
    if len(actual)!=SIZE or len(expected)!=SIZE:raise ValueError('Resolve output size')
    bad=[i//4 for i in range(0,SIZE,4) if max(abs(actual[i+k]-expected[i+k]) for k in range(4))>1]
    return {'pixels':SIZE//4,'mismatches':len(bad),'samples':[{'xy':[p%256,p//256],'actual':list(actual[p*4:p*4+4]),'expected':list(expected[p*4:p*4+4])} for p in bad[:12]]}

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--out',type=Path,required=True);args=ap.parse_args()
    args.out.mkdir(parents=True,exist_ok=False)
    compiler=os.environ.get('CXX') or next((shutil.which(x) for x in ('c++','clang++-18','g++') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CXX to a C++17 compiler')
    with tempfile.TemporaryDirectory(prefix='vitanum-resolve-') as directory:
        temp=Path(directory);source=temp/'fixture.cpp';binary=temp/'fixture'
        source.write_text(r'''
#include <cstdio>
#include <vector>
#include "g3_opaque_resolve.h"
int main(){
    std::vector<VitanumRGBA8> inputs[5];for(auto &v:inputs)v.resize(256*384);
    for(unsigned at=0;at<256*384;++at){VitanumRGBA8 pixel[5];Vitanum_ResolveFixturePixel(at,pixel);for(unsigned j=0;j<5;++j)inputs[j][at]=pixel[j];}
    for(auto &v:inputs)fwrite(v.data(),4,v.size(),stdout);
    const bool modes[3][3]={{false,false,false},{true,false,true},{true,true,true}};
    for(auto &m:modes)for(unsigned at=0;at<256*384;++at){auto p=Vitanum_ResolveOpaque(inputs[0][at],inputs[1][at],inputs[2][at],inputs[3][at],inputs[4][at],m[0],m[1],m[2]);fwrite(&p,4,1,stdout);}
}
''')
        subprocess.run([compiler,'-std=c++17','-O2','-I',str(ROOT/'runtime/platform'),str(source),'-o',str(binary)],check=True)
        fixture=subprocess.check_output([str(binary)])
    if len(fixture)!=SIZE*8:raise ValueError('Incomplete integer fixture')
    chunks=[fixture[i*SIZE:(i+1)*SIZE] for i in range(8)]
    for i,data in enumerate(chunks):(args.out/(f'input-{i}.rgba' if i<5 else f'expected-{i-5}.rgba')).write_bytes(data)
    reports=[]
    for index,mode in enumerate(MODES):
        actual=render(chunks[:5],mode);(args.out/f'software-{index}.rgba').write_bytes(actual)
        report=compare(actual,chunks[index+5]);report['mode']=list(mode);reports.append(report)
    result={'scope':'Integer edge/fog/AA resolve contract, not DS visibility or displayed game fidelity','cases':reports,'mismatches':sum(r['mismatches'] for r in reports)}
    (args.out/'results.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result))
    if result['mismatches']:raise ValueError('Resolve shader differs from integer model')
if __name__=='__main__':main()
