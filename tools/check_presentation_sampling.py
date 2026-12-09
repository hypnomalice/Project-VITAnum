#!/usr/bin/env python3
"""Check the actual optional final-color shader against exact integer areas.

Software GPU checks do not validate native Cg execution or approve the visual
tradeoff. The native opt-in mode has its own full-view asset-free startup probe.
"""
import ctypes as c
import ctypes.util
import os
import random
import tempfile

from generate_vita_shaders import presentation_shader
from replay_g2_capture import bind
from presentation_reference import compile_reference as model


def main():
    os.environ.update(LIBGL_ALWAYS_SOFTWARE='1',EGL_PLATFORM='surfaceless',GALLIUM_DRIVER='llvmpipe',LP_NUM_THREADS='2')
    egl=c.CDLL(ctypes.util.find_library('EGL'));gl=c.CDLL(ctypes.util.find_library('GL'))
    p,i,u,f=c.c_void_p,c.c_int,c.c_uint,c.c_float
    display=bind(egl,'eglGetDisplay',p,p)(None)
    if not bind(egl,'eglInitialize',u,p,p,p)(display,None,None):raise ValueError('EGL init failed')
    bind(egl,'eglBindAPI',u,u)(0x30a2);config=p();count=i()
    attributes=(i*13)(0x3033,1,0x3040,8,0x3024,8,0x3023,8,0x3022,8,0x3021,8,0x3038)
    bind(egl,'eglChooseConfig',u,p,p,p,i,p)(display,attributes,c.byref(config),1,c.byref(count))
    surface=bind(egl,'eglCreatePbufferSurface',p,p,p,p)(display,config,(i*5)(0x3057,1024,0x3056,768,0x3038))
    context=bind(egl,'eglCreateContext',p,p,p,p,p)(display,config,None,(i*7)(0x3098,3,0x30fb,3,0x30fd,2,0x3038))
    if not surface or not context or not bind(egl,'eglMakeCurrent',u,p,p,p,p)(display,surface,surface,context):raise ValueError('GL context failed')
    renderer=bind(gl,'glGetString',c.c_char_p,u)(0x1f01).decode()
    if 'llvmpipe' not in renderer.lower():raise ValueError('Expected software GL')
    vertex='''#version 330 core
layout(location=0) in vec2 position;layout(location=1) in vec2 texCoord;
out vec2 fragTexCoord;void main(){gl_Position=vec4(position,0,1);fragTexCoord=texCoord;}
'''
    fragment=presentation_shader().replace('#version 130','#version 330 core').replace('varying vec2','in vec2')
    fragment=fragment.replace('texture2D(','texture(').replace('gl_FragColor','color')
    fragment=fragment.replace('void main()','out vec4 color;\nvoid main()')
    old='''#version 330 core
uniform sampler2D nativeScene;in vec2 fragTexCoord;out vec4 color;
void main(){color=texture(nativeScene,fragTexCoord);}
'''
    programs=[]
    for shaderText in (fragment,old,fragment.replace("vSpan > 0.0", "vSpan > 0.01")):
        program=bind(gl,'glCreateProgram',u)()
        for kind,text in ((0x8b31,vertex),(0x8b30,shaderText)):
            shader=bind(gl,'glCreateShader',u,u)(kind);encoded=c.c_char_p(text.encode())
            bind(gl,'glShaderSource',None,u,i,p,p)(shader,1,c.byref(encoded),None)
            bind(gl,'glCompileShader',None,u)(shader);ok=i()
            bind(gl,'glGetShaderiv',None,u,u,p)(shader,0x8b81,c.byref(ok))
            if not ok.value:
                log=c.create_string_buffer(16384);bind(gl,'glGetShaderInfoLog',None,u,i,p,p)(shader,len(log),None,log)
                raise ValueError(log.value.decode())
            bind(gl,'glAttachShader',None,u,u)(program,shader)
        bind(gl,'glLinkProgram',None,u)(program);ok=i()
        bind(gl,'glGetProgramiv',None,u,u,p)(program,0x8b82,c.byref(ok))
        if not ok.value:raise ValueError('Presentation program link failed')
        programs.append(program)
    vao=u();vbo=u();texture=u()
    bind(gl,'glGenVertexArrays',None,i,p)(1,c.byref(vao));bind(gl,'glBindVertexArray',None,u)(vao)
    bind(gl,'glGenBuffers',None,i,p)(1,c.byref(vbo));bind(gl,'glBindBuffer',None,u,u)(0x8892,vbo)
    vertices=(f*24)(-1,-1,0,0,-1,1,0,1,1,-1,1,0,1,-1,1,0,1,1,1,1,-1,1,0,1)
    bind(gl,'glBufferData',None,u,c.c_ssize_t,p,u)(0x8892,c.sizeof(vertices),vertices,0x88e0)
    for index in range(2):
        bind(gl,'glEnableVertexAttribArray',None,u)(index)
        bind(gl,'glVertexAttribPointer',None,u,i,u,c.c_ubyte,i,p)(index,2,0x1406,0,16,p(index*8))
    bind(gl,'glGenTextures',None,i,p)(1,c.byref(texture));bind(gl,'glBindTexture',None,u,u)(0x0de1,texture)
    for setting,value in ((0x2801,0x2600),(0x2800,0x2600),(0x2802,0x812f),(0x2803,0x812f)):
        bind(gl,'glTexParameteri',None,u,u,i)(0x0de1,setting,value)
    read=bind(gl,'glReadPixels',None,i,i,i,i,u,u,p);loc=bind(gl,'glGetUniformLocation',i,u,c.c_char_p)
    use=bind(gl,'glUseProgram',None,u);uniform=bind(gl,'glUniform2f',None,i,f,f)
    draw=bind(gl,'glDrawArrays',None,u,i,i);samples=0;worst=0;cases=0;rng=random.Random(0x56495441)
    with tempfile.TemporaryDirectory(prefix='vitanum-presentation-') as temp:
        dll=model(temp)
        for sw,sh in ((8,8),(256,192)):
            for pattern in range(3):
                # Explicit opaque final-color cases. Transparent compositing is
                # checked separately with the actual runtime blend state below.
                source=bytes(255 if channel==3 else (rng.randrange(256) if pattern==2 else
                    (255*((x+y)%2) if pattern==1 else (x,y,x^y)[channel]))
                    for y in range(sh) for x in range(sw) for channel in range(4))
                bind(gl,'glTexImage2D',None,u,i,i,i,i,i,u,u,p)(0x0de1,0,0x1908,sw,sh,0,0x1908,0x1401,c.c_char_p(source))
                for dw,dh in ((sw,sh),(sw*3,sh*3),(720,540),(511,383)):
                    bind(gl,'glViewport',None,i,i,i,i)(120,2,dw,dh)
                    def render(program,area):
                        use(program);uniform(loc(program,b'sourceSize'),sw,sh);uniform(loc(program,b'outputSize'),dw,dh)
                        bind(gl,'glUniform1f',None,i,f)(loc(program,b'areaEnabled'),area)
                        draw(0x0004,0,6);output=(c.c_ubyte*(dw*dh*4))();read(120,2,dw,dh,0x1908,0x1401,output)
                        return bytes(output)
                    before=render(programs[1],0);disabled=render(programs[0],0)
                    if before!=disabled:raise AssertionError('Disabled branch changed nearest presentation')
                    expected=(c.c_ubyte*(dw*dh*4))();dll.sample(sw,sh,dw,dh,c.c_char_p(source),expected)
                    actual=render(programs[0],1);delta=max(abs(a-b) for a,b in zip(actual,expected));worst=max(worst,delta)
                    if delta>1:raise AssertionError((sw,sh,pattern,dw,dh,delta))
                    if dw==sw*3 and dh==sh*3 and actual!=before:
                        if max(abs(a-b) for a,b in zip(actual,before))>1:raise AssertionError('Integer scale changed solid pixel colors')
                    samples+=dw*dh;cases+=1
    # Validate the simple 2D fast blit against the general shader with the
    # same alpha blending, including transparent and DS-style partial alpha.
    sw,sh,dw,dh=256,192,720,540
    source=bytes((x,y,x^y,(0,16,128,255)[x%4])[channel] for y in range(sh) for x in range(sw) for channel in range(4))
    bind(gl,'glTexImage2D',None,u,i,i,i,i,i,u,u,p)(0x0de1,0,0x1908,sw,sh,0,0x1908,0x1401,c.c_char_p(source))
    bind(gl,'glViewport',None,i,i,i,i)(120,2,dw,dh)
    bind(gl,'glEnable',None,u)(0x0be2);bind(gl,'glBlendFunc',None,u,u)(0x0302,0x0303)
    def layer(program):
        bind(gl,'glClearColor',None,f,f,f,f)(17/255,35/255,49/255,1)
        bind(gl,'glClear',None,u)(0x4000)
        use(program);uniform(loc(program,b'sourceSize'),sw,sh);uniform(loc(program,b'outputSize'),dw,dh)
        bind(gl,'glUniform1f',None,i,f)(loc(program,b'areaEnabled'),0)
        bind(gl,'glUniform1f',None,i,f)(loc(program,b'keepAlpha'),1)
        draw(0x0004,0,6);output=(c.c_ubyte*(dw*dh*4))();read(120,2,dw,dh,0x1908,0x1401,output)
        return bytes(output)
    general=layer(programs[0]);fast=layer(programs[1]);delta=max(abs(a-b) for a,b in zip(general,fast))
    if delta>1:raise AssertionError(('Alpha-layer fast blit changed pixels',delta))
    bind(gl,'glDisable',None,u)(0x0be2)
    use(programs[0]);bind(gl,'glUniform1f',None,i,f)(loc(programs[0],b'keepAlpha'),0)
    print('Unfaded 2D layer fast blit matches the general shader with opaque, transparent and partial-alpha pixels.')
    # A one-native-row UV span must stay one row. The old 0.01 fallback
    # expanded 1/192 to the full screen and produced the Pokedex side bands.
    sw,sh,dw,dh=256,192,117,544
    source=bytes((x,y,x^y,255)[channel] for y in range(sh) for x in range(sw) for channel in range(4))
    bind(gl,'glTexImage2D',None,u,i,i,i,i,i,u,u,p)(0x0de1,0,0x1908,sw,sh,0,0x1908,0x1401,c.c_char_p(source))
    bind(gl,'glViewport',None,i,i,i,i)(120,2,dw,dh)
    def narrow(program):
        use(program);uniform(loc(program,b'sourceSize'),sw,sh);uniform(loc(program,b'outputSize'),dw,dh)
        for name,value in ((b'areaEnabled',0),(b'vMin',72/192),(b'vSpan',1/192)):
            bind(gl,'glUniform1f',None,i,f)(loc(program,name),value)
        draw(0x0004,0,6);output=(c.c_ubyte*(dw*dh*4))();read(120,2,dw,dh,0x1908,0x1401,output)
        return bytes(output)
    fixed=narrow(programs[0]);bad=narrow(programs[2])
    if any(fixed[j]!=72 for j in range(1,len(fixed),4)):raise AssertionError('Narrow UV span expanded into other native rows')
    if all(bad[j]==72 for j in range(1,len(bad),4)):raise AssertionError('Old span bug negative control unexpectedly passed')
    print('One-native-row sampling regression passed; the original span fallback fails as expected.')
    error=bind(gl,'glGetError',u)()
    if error:raise AssertionError(f'GL error {error}')
    print(f'Presentation shader passed {cases} draws / {samples} pixels: exact-area oracle within {worst} channel unit, disabled output unchanged, integer controls, opaque/checker/gradient inputs plus alpha-layer controls and offset viewport. Native Cg and visual review remain required.')


if __name__=='__main__':main()
