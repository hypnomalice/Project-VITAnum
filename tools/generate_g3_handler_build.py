#!/usr/bin/env python3
"""Prepare optional DS projection/scanlines and exact polygon tracing on Vita."""
import argparse
from pathlib import Path
from adapt_g3_matrices import adapt_matrices

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    text = (ROOT/'engine/subprojects/libntr/libraries/sim/src/g3_handler.cpp').read_text()
    # Inline 2-cycle ARMv7 SMULL fixed-point multiplies instead of out-of-line FX_MulFunc calls.
    text = '#define FX_Mul(v1, v2) FX_MulInline(v1, v2)\n#define FX_Mul32x64c(v32, v64c) FX_Mul32x64cInline(v32, v64c)\n' + text
    # Cache 1/textureSSize and 1/textureTSize in G3SIM_TexImageParam to avoid 2 float divides per vertex.
    tex_param_needle = '    s_texImageParam.textureSSize = 8 << ((data & 0b11100000000000000000000) >> 20);\n    s_texImageParam.textureTSize = 8 << ((data & 0b11100000000000000000000000) >> 23);'
    if text.count(tex_param_needle) == 1:
        text = 'static float sVitanumInvTexS = 1.0f, sVitanumInvTexT = 1.0f;\n' + text
        text = text.replace(tex_param_needle, tex_param_needle + '\n    sVitanumInvTexS = 1.0f / (float)s_texImageParam.textureSSize;\n    sVitanumInvTexT = 1.0f / (float)s_texImageParam.textureTSize;')
        text = text.replace('s_g3NextTexCoordS / (float)s_texImageParam.textureSSize', 's_g3NextTexCoordS * sVitanumInvTexS')
        text = text.replace('s_g3NextTexCoordT / (float)s_texImageParam.textureTSize', 's_g3NextTexCoordT * sVitanumInvTexT')
    marker = '#ifndef SDK_BUILD_OSX\n    glDebugMessageInsert('
    if text.count(marker) != 1: raise ValueError('Review the desktop debug marker')
    text = text.replace(marker, '#if !defined(SDK_BUILD_OSX) && !defined(SDK_BUILD_VITA)\n    glDebugMessageInsert(')
    # Fix 10-bit two's-complement decoding in G3SIM_LightVector (was u8, truncating sign bit!)
    # and G3SIM_Normal (was sign-magnitude, inverting negative cliff normals at night!).
    lv_old = '''    u8 lightVecX = (data & 0b1111111111);
    u8 lightVecXSign = (lightVecX & 0b1000000000) >> 9;
    lightVecX = lightVecX & 0b111111111;
    u8 lightVecY = (data & 0b11111111110000000000) >> 10;
    u8 lightVecYSign = (lightVecY & 0b1000000000) >> 9;
    lightVecY = lightVecY & 0b111111111;
    u8 lightVecZ = (data & 0b111111111100000000000000000000) >> 20;
    u8 lightVecZSign = (lightVecZ & 0b1000000000) >> 9;
    lightVecZ = lightVecZ & 0b111111111;
    u8 lightNum = (data & 0b11000000000000000000000000000000) >> 30;

    // Should get us a number from -1 to 1
    s_G3LightVector[lightNum][0] = (float)lightVecX / 511.0f;
    if(lightVecXSign) {
        s_G3LightVector[lightNum][0] = s_G3LightVector[lightNum][0] * -1.0f;
    }
    s_G3LightVector[lightNum][1] = (float)lightVecY / 511.0f;
    if(lightVecYSign) {
        s_G3LightVector[lightNum][1] = s_G3LightVector[lightNum][1] * -1.0f;
    }
    s_G3LightVector[lightNum][2] = (float)lightVecZ / 511.0f;
    if(lightVecZSign) {
        s_G3LightVector[lightNum][2] = s_G3LightVector[lightNum][2] * -1.0f;
    }'''
    lv_new = '''    s32 lx10 = ((s32)(data << 22)) >> 22;
    s32 ly10 = ((s32)((data >> 10) << 22)) >> 22;
    s32 lz10 = ((s32)((data >> 20) << 22)) >> 22;
    u8 lightNum = (u8)((data >> 30) & 3u);
    const float lx = (float)lx10 / 512.0f;
    const float ly = (float)ly10 / 512.0f;
    const float lz = (float)lz10 / 512.0f;
    /* DS hardware transforms LIGHT_VECTOR by currentVectorMatrix when set. */
    const float m00 = FX_FX32_TO_F32(currentVectorMatrix.nums[0][0]);
    const float m01 = FX_FX32_TO_F32(currentVectorMatrix.nums[0][1]);
    const float m02 = FX_FX32_TO_F32(currentVectorMatrix.nums[0][2]);
    const float m10 = FX_FX32_TO_F32(currentVectorMatrix.nums[1][0]);
    const float m11 = FX_FX32_TO_F32(currentVectorMatrix.nums[1][1]);
    const float m12 = FX_FX32_TO_F32(currentVectorMatrix.nums[1][2]);
    const float m20 = FX_FX32_TO_F32(currentVectorMatrix.nums[2][0]);
    const float m21 = FX_FX32_TO_F32(currentVectorMatrix.nums[2][1]);
    const float m22 = FX_FX32_TO_F32(currentVectorMatrix.nums[2][2]);
    s_G3LightVector[lightNum][0] = lx * m00 + ly * m10 + lz * m20;
    s_G3LightVector[lightNum][1] = lx * m01 + ly * m11 + lz * m21;
    s_G3LightVector[lightNum][2] = lx * m02 + ly * m12 + lz * m22;'''
    if text.count(lv_old) == 1:
        text = text.replace(lv_old, lv_new)
    lvn_old = '''                float lightVector[3];
                lightVector[0] = lx * m00 + ly * m10 + lz * m20;
                lightVector[1] = lx * m01 + ly * m11 + lz * m21;
                lightVector[2] = lx * m02 + ly * m12 + lz * m22;'''
    lvn_new = '''                float lightVector[3] = { lx, ly, lz };'''
    if text.count(lvn_old) == 1:
        text = text.replace(lvn_old, lvn_new)
    nrm_old = '''    u32 vecX = data & 0x1FFu;
    u32 vecY = (data >> 10) & 0x1FFu;
    u32 vecZ = (data >> 20) & 0x1FFu;

    float nx = (float)vecX * ((data & 0x200u) ? -inv511 : inv511);
    float ny = (float)vecY * ((data & 0x80000u) ? -inv511 : inv511);
    float nz = (float)vecZ * ((data & 0x20000000u) ? -inv511 : inv511);'''
    nrm_new = '''    s32 nx10 = ((s32)(data << 22)) >> 22;
    s32 ny10 = ((s32)((data >> 10) << 22)) >> 22;
    s32 nz10 = ((s32)((data >> 20) << 22)) >> 22;
    float nx = (float)nx10 * (1.0f / 512.0f);
    float ny = (float)ny10 * (1.0f / 512.0f);
    float nz = (float)nz10 * (1.0f / 512.0f);'''
    if text.count(nrm_old) == 1:
        text = text.replace(nrm_old, nrm_new)
    # DS hardware clamps diffuseLevel to [0, 1] and uses half-vector specular shininess.
    diff_old = '''            diffuseLevel = diffuseLevel * -1.0f;
            if(diffuseLevel < 0.0f) {
                diffuseLevel = 0.0f;
            }'''
    diff_new = '''            diffuseLevel = diffuseLevel * -1.0f;
            if(diffuseLevel < 0.0f) {
                diffuseLevel = 0.0f;
            } else if(diffuseLevel > 1.0f) {
                diffuseLevel = 1.0f;
            }'''
    if text.count(diff_old) == 1:
        text = text.replace(diff_old, diff_new)
    # CRITICAL DS HARDWARE SPEC (GBATEK MTX_SCALE 0x1B):
    # In GX_MTXMODE_POSITION_VECTOR mode, MTX_SCALE modifies ONLY currentPositionMatrix
    # and MUST NOT scale currentVectorMatrix! Scaling currentVectorMatrix by map posScale
    # (16x-32x) inflated normalVector length by 16x-32x and blew out nighttime lighting to white!
    scale_old = '''    for(int i=0; i < 3; i ++)
    {
        for( int j=0; j < 3; j ++)
        {
            currentMatrix->nums[i][j] = FX_Mul(s[i], currentMatrix->nums[i][j]);
            if( s_curMtxMode == GX_MTXMODE_POSITION_VECTOR )
            {
                //Also multiply the position matrix
                currentPositionMatrix.nums[i][j] = FX_Mul(s[i], currentPositionMatrix.nums[i][j]);
            }
        }
    }'''
    scale_new = '''    for(int i=0; i < 3; i ++)
    {
        for( int j=0; j < 3; j ++)
        {
            if( s_curMtxMode == GX_MTXMODE_POSITION_VECTOR )
            {
                /* DS hardware: MTX_SCALE scales ONLY the Position Matrix, never the Vector Matrix. */
                currentPositionMatrix.nums[i][j] = FX_Mul(s[i], currentPositionMatrix.nums[i][j]);
            }
            else
            {
                currentMatrix->nums[i][j] = FX_Mul(s[i], currentMatrix->nums[i][j]);
            }
        }
    }'''
    scale_old_sp = scale_old.replace('\n        }\n    }', '\n        }   \n    }')
    if text.count(scale_old) == 1:
        text = text.replace(scale_old, scale_new)
    elif text.count(scale_old_sp) == 1:
        text = text.replace(scale_old_sp, scale_new)
    else:
        raise ValueError('Review G3SIM_MtxScale patch boundary')
    # DS specular uses half-vector shininess, not unconditional full specular addition.
    spec_old = '''            color[0] += ((float)s_g3SpecularColor[0] + (float)s_g3DiffuseColor[0] * diffuseLevel + (float)s_g3AmbientColor[0]) * lr;
            color[1] += ((float)s_g3SpecularColor[1] + (float)s_g3DiffuseColor[1] * diffuseLevel + (float)s_g3AmbientColor[1]) * lg;
            color[2] += ((float)s_g3SpecularColor[2] + (float)s_g3DiffuseColor[2] * diffuseLevel + (float)s_g3AmbientColor[2]) * lb;'''
    spec_new = '''            float halfX = lightVector[0];
            float halfY = lightVector[1];
            float halfZ = lightVector[2] - 1.0f;
            float specDot = -(halfX * normalVector[0] + halfY * normalVector[1] + halfZ * normalVector[2]) * 0.5f;
            float specLevel = (specDot > 0.0f) ? (specDot * specDot) : 0.0f;
            if (specLevel > 1.0f) specLevel = 1.0f;
            color[0] += ((float)s_g3SpecularColor[0] * specLevel + (float)s_g3DiffuseColor[0] * diffuseLevel + (float)s_g3AmbientColor[0]) * lr;
            color[1] += ((float)s_g3SpecularColor[1] * specLevel + (float)s_g3DiffuseColor[1] * diffuseLevel + (float)s_g3AmbientColor[1]) * lg;
            color[2] += ((float)s_g3SpecularColor[2] * specLevel + (float)s_g3DiffuseColor[2] * diffuseLevel + (float)s_g3AmbientColor[2]) * lb;'''
    if text.count(spec_old) == 1:
        text = text.replace(spec_old, spec_new)

    # Exact DS 5-to-8-bit RGB555 expansion ((v << 3) | (v >> 2), matching G3SIM_DecodeTexComp4x4
    # and Battle Wide 2D OAM). Upstream SIM_u16ToRGB used * 7 (max 217) and G3SIM_DiffAmb used << 3
    # (max 248), making 3D Pokemon sprites ~18% darker (211/255) than 2D OAM (255/255), causing
    # active Pokemon to visibly flash whenever BattleMonOBJData_NewAll overlaid a 2D OAM copy
    # (e.g., right on Pokeball throw/open and right before a wild Pokemon broke free).
    if text.count('SIM_u16ToRGB(') != 10:
        raise ValueError('Review G3SIM_DecodeTex* SIM_u16ToRGB patch boundary')
    text = text.replace('SIM_u16ToRGB(', 'Vitanum_G3Rgb555ToRgb888(')

    color_old = (
        'void G3SIM_Color(u16 color)\n'
        '{\n'
        '    u8 r;\n'
        '    u8 g;\n'
        '    u8 b;\n'
        '\tr = color & 0b0000000000011111;\n'
        '    if(r == 31) {\n'
        '        r = 255;\n'
        '    } else {\n'
        '        r = r * 7;\n'
        '    }\n'
        '\tg = (color >> 5) & 0b0000000000011111;\n'
        '    if(g == 31) {\n'
        '        g = 255;\n'
        '    } else {\n'
        '        g = g * 7;\n'
        '    }\n'
        '\tb = (color >> 10) & 0b0000000000011111;\n'
        '    if(b == 31) {\n'
        '        b = 255;\n'
        '    } else {\n'
        '        b = b * 7;\n'
        '    }\n'
        '\n'
        '    //printf("Color: %d %d %d\\n", r, g, b);\n'
        '    s_g3CurColor[0] = r;\n'
        '    s_g3CurColor[1] = g;\n'
        '    s_g3CurColor[2] = b;\n'
        '\n'
        '    return;\n'
        '}'
    )
    color_new = (
        'static inline u8 Vitanum_G3Rgb5To8(u8 v) { return (u8)((v << 3) | (v >> 2)); }\n'
        'static inline void Vitanum_G3Rgb555ToRgb888(u16 in, u8 *r, u8 *g, u8 *b)\n'
        '{\n'
        '    *r = Vitanum_G3Rgb5To8((u8)(in & 0x1Fu));\n'
        '    *g = Vitanum_G3Rgb5To8((u8)((in >> 5) & 0x1Fu));\n'
        '    *b = Vitanum_G3Rgb5To8((u8)((in >> 10) & 0x1Fu));\n'
        '}\n'
        '\n'
        'void G3SIM_Color(u16 color)\n'
        '{\n'
        '    s_g3CurColor[0] = Vitanum_G3Rgb5To8((u8)(color & 0x1Fu));\n'
        '    s_g3CurColor[1] = Vitanum_G3Rgb5To8((u8)((color >> 5) & 0x1Fu));\n'
        '    s_g3CurColor[2] = Vitanum_G3Rgb5To8((u8)((color >> 10) & 0x1Fu));\n'
        '}'
    )
    if text.count(color_old) != 1:
        raise ValueError('Review G3SIM_Color patch boundary')
    text = text.replace(color_old, color_new)

    diffamb_old = '''    if(setVtxColor) {
        s_g3CurColor[0] = diffuseRed << 3;
        s_g3CurColor[1] = diffuseGreen << 3;
        s_g3CurColor[2] = diffuseBlue << 3;
    }
    s_g3DiffuseColor[0] = diffuseRed << 3;
    s_g3DiffuseColor[1] = diffuseGreen << 3;
    s_g3DiffuseColor[2] = diffuseBlue << 3;

    s_g3AmbientColor[0] = ambientRed << 3;
    s_g3AmbientColor[1] = ambientGreen << 3;
    s_g3AmbientColor[2] = ambientBlue << 3;'''
    diffamb_new = '''    const u8 dr = Vitanum_G3Rgb5To8(diffuseRed);
    const u8 dg = Vitanum_G3Rgb5To8(diffuseGreen);
    const u8 db = Vitanum_G3Rgb5To8(diffuseBlue);
    if(setVtxColor) {
        s_g3CurColor[0] = dr;
        s_g3CurColor[1] = dg;
        s_g3CurColor[2] = db;
    }
    s_g3DiffuseColor[0] = dr;
    s_g3DiffuseColor[1] = dg;
    s_g3DiffuseColor[2] = db;

    s_g3AmbientColor[0] = Vitanum_G3Rgb5To8(ambientRed);
    s_g3AmbientColor[1] = Vitanum_G3Rgb5To8(ambientGreen);
    s_g3AmbientColor[2] = Vitanum_G3Rgb5To8(ambientBlue);'''
    if text.count(diffamb_old) != 1:
        raise ValueError('Review G3SIM_DiffAmb patch boundary')
    text = text.replace(diffamb_old, diffamb_new)

    lightcol_old = '''    s_G3LightColor[lightNum][0] = lightRed << 3;
    s_G3LightColor[lightNum][1] = lightGreen << 3;
    s_G3LightColor[lightNum][2] = lightBlue << 3;'''
    lightcol_new = '''    s_G3LightColor[lightNum][0] = Vitanum_G3Rgb5To8(lightRed);
    s_G3LightColor[lightNum][1] = Vitanum_G3Rgb5To8(lightGreen);
    s_G3LightColor[lightNum][2] = Vitanum_G3Rgb5To8(lightBlue);'''
    if text.count(lightcol_old) != 1:
        raise ValueError('Review G3SIM_LightColor patch boundary')
    text = text.replace(lightcol_old, lightcol_new)

    specemi_old = '''    if(setVtxColor) {
        s_g3CurColor[0] = specularRed << 3;
        s_g3CurColor[1] = specularGreen << 3;
        s_g3CurColor[2] = specularBlue << 3;
    }
    s_g3SpecularColor[0] = specularRed << 3;
    s_g3SpecularColor[1] = specularGreen << 3;
    s_g3SpecularColor[2] = specularBlue << 3;

    s_g3EmissionColor[0] = emissionRed << 3;
    s_g3EmissionColor[1] = emissionGreen << 3;
    s_g3EmissionColor[2] = emissionBlue << 3;'''
    specemi_new = '''    const u8 sr = Vitanum_G3Rgb5To8(specularRed);
    const u8 sg = Vitanum_G3Rgb5To8(specularGreen);
    const u8 sb = Vitanum_G3Rgb5To8(specularBlue);
    if(setVtxColor) {
        s_g3CurColor[0] = sr;
        s_g3CurColor[1] = sg;
        s_g3CurColor[2] = sb;
    }
    s_g3SpecularColor[0] = sr;
    s_g3SpecularColor[1] = sg;
    s_g3SpecularColor[2] = sb;

    s_g3EmissionColor[0] = Vitanum_G3Rgb5To8(emissionRed);
    s_g3EmissionColor[1] = Vitanum_G3Rgb5To8(emissionGreen);
    s_g3EmissionColor[2] = Vitanum_G3Rgb5To8(emissionBlue);'''
    if text.count(specemi_old) != 1:
        raise ValueError('Review G3SIM_SpecEmi patch boundary')
    text = text.replace(specemi_old, specemi_new)

    # Restore ClipSegment interpolation inside G3SIM_BoxTest (fixes vanishing large props like Oreburgh conveyor belts).
    for commented in (
        '//ClipSegment((fx32*)&temp[c], &vtx[0], vprev, comp, 1, attribs);',
        '//ClipSegment((fx32*)&temp[c], &vtx[0], vnext, comp, 1, attribs);',
        '//ClipSegment((fx32*)&verts[c], &vtx[0], vprev, comp, -1, attribs);',
        '//ClipSegment((fx32*)&verts[c], &vtx[0], vnext, comp, -1, attribs);',
    ):
        if text.count(commented) == 1:
            text = text.replace(commented, commented[2:])
    text = text.replace('    snprintf(debugMessage, 50, "GX_Begin %s", typeString);', '#ifndef SDK_BUILD_VITA\n    snprintf(debugMessage, 50, "GX_Begin %s", typeString);\n#endif')
    marker='void G3SIM_PolygonAttr(u32 data)\n{'
    if text.count(marker)!=1:raise ValueError('Review the raw polygon attribute boundary')
    text='static unsigned sVitanumRawPolygonAttr;\n'+text.replace(marker,
        marker+'\n    sVitanumRawPolygonAttr=data;')
    begin = '        float floatX, floatY, floatW;'
    end = '        glVerts[i].x = screenX;'
    if text.count(begin) != 1 or text.count(end) != 1:
        raise ValueError('Review the pinned screen projection boundary')
    start = text.index(begin)
    finish = text.index(end, start)
    old = text[start:finish]
    text = text[:start] + '''        float screenX, screenY;
        if (Vitanum_UseDSPixelProjection()) {
            if (!Vitanum_ProjectDSVertex(curVtx->x, curVtx->y, curVtx->w,
                sVitanumDSViewport, &screenX, &screenY)) return;
        } else {
''' + old.replace('        float screenX, screenY;', '') + '''        }
''' + text[finish:]
    declarations = '''#include "g3_projection.h"
#include <cstdio>
#include "g3_trace_api.h"
#include "g3_scanline_vertices.h"
static unsigned sVitanumDSViewport = 0xbfff0000u;
extern "C" void Vitanum_SetDSViewport(unsigned value) { sVitanumDSViewport = value; }
extern "C" bool Vitanum_DSScanlinesEnabled(void) {
    static const bool enabled=[]() {
        FILE *flag=fopen("g3-ds-scanlines.enabled","rb");
        if(flag)fclose(flag);
        fprintf(stderr,"[g3 scanlines] %s\\n",flag ? "experimental integer spans" : "OFF");
        return flag!=nullptr;
    }();
    return enabled;
}
static bool Vitanum_UseDSPixelProjection() {
    static const bool enabled = []() {
        FILE *pixelGrid = fopen("g3-ds-projection.enabled", "rb");
        if (pixelGrid) fclose(pixelGrid);
        bool enabled=pixelGrid != nullptr || Vitanum_DSScanlinesEnabled();
        fprintf(stderr, "[g3 projection] %s\\n", enabled ? "experimental DS pixel grid" : "fractional baseline");
        return enabled;
    }();
    return enabled;
}
static inline bool VitanumIsIntUV(float v) {
    int r = (int)(v >= 0.0f ? (v + 0.5f) : (v - 0.5f));
    float d = v - (float)r;
    return d > -1e-4f && d < 1e-4f;
}
'''
    needle = 'static void SubmitClippedPolygon('
    if text.count(needle) != 1: raise ValueError('Review the polygon submission boundary')
    text = text.replace(needle, declarations+'\n'+needle)
    # The desktop path fans clipped polygons into triangles before projection.
    # Keep their full boundary for DS row interpolation/edge flags instead.
    # The normal path retains its original split, order and arithmetic.
    marker='    G3SIM_Vertex_t glVerts[6];'
    if text.count(marker)!=1:raise ValueError('Review the projected polygon capacity')
    text=text.replace(marker,'    G3SIM_Vertex_t glVerts[42];')
    marker='    if(numVerts < 3 || numVerts > 4) {'
    if text.count(marker)!=1:raise ValueError('Review the clipped polygon limit')
    text=text.replace(marker,'    if(s_curPolygonAttr.cullMode == GX_CULL_ALL && !Vitanum_G3MetadataEnabled()) return;\n    if(numVerts < 3 || numVerts > 16) {')
    wsize_old = '''    // Get the W size and remove the polygon if W is 0
    u32 wsize = 0;
    for(int i=0; i < numVerts; i++) {
        const G3SIM_FxVtx_t * curVtx = &fxVerts[i];
        u32 w = curVtx->w;
        if(w == 0){
            addPolygon = FALSE;
        }
        while ((wsize < 32) && (w >> wsize)) {
            wsize += 4;
        }
    }'''
    wsize_new = '''    /* Screen-space backface culling (matches glFrontFace(GL_CW) + ApplyPolygonState):
     * GX_CULL_BACK -> glCullFace(GL_FRONT/CW, cross < 0); GX_CULL_FRONT -> glCullFace(GL_BACK/CCW, cross > 0).
     * Rejects ~45% of closed-mesh 3D triangles before W-norm, UV-inset, coverage expansion, and GPU submit. */
    if (!Vitanum_G3MetadataEnabled() && !Vitanum_DSScanlinesEnabled()
        && (s_curPolygonAttr.cullMode == GX_CULL_BACK || s_curPolygonAttr.cullMode == GX_CULL_FRONT)) {
        const float c0 = (glVerts[1].x - glVerts[0].x) * (glVerts[2].y - glVerts[0].y)
                       - (glVerts[1].y - glVerts[0].y) * (glVerts[2].x - glVerts[0].x);
        if (numVerts == 3) {
            if ((s_curPolygonAttr.cullMode == GX_CULL_BACK && c0 < 0.0f)
                || (s_curPolygonAttr.cullMode == GX_CULL_FRONT && c0 > 0.0f)) {
                return;
            }
        } else if (numVerts == 4) {
            const float c1 = (glVerts[3].x - glVerts[2].x) * (glVerts[0].y - glVerts[2].y)
                           - (glVerts[3].y - glVerts[2].y) * (glVerts[0].x - glVerts[2].x);
            if ((s_curPolygonAttr.cullMode == GX_CULL_BACK && c0 < 0.0f && c1 < 0.0f)
                || (s_curPolygonAttr.cullMode == GX_CULL_FRONT && c0 > 0.0f && c1 > 0.0f)) {
                return;
            }
        }
    }

    // Get the W size and remove the polygon if W is 0
    u32 maxW = 0;
    for(int i=0; i < numVerts; i++) {
        u32 w = (u32)fxVerts[i].w;
        if(w == 0){
            addPolygon = FALSE;
        }
        if (w > maxW) maxW = w;
    }
    u32 wsize = maxW ? (((31u - (u32)__builtin_clz(maxW)) & ~3u) + 4u) : 0u;'''
    if text.count(wsize_old) != 1:
        raise ValueError('Review SubmitClippedPolygon wsize boundary')
    text = text.replace(wsize_old, wsize_new)
    marker='    // If we have a quad, convert it into 2 triangles'
    if text.count(marker)!=1:raise ValueError('Review polygon triangulation')
    text=text.replace(marker,'''    /* Prevent GL_REPEAT wrap-around bleed at exact integer UV edges on float GPUs
     * (e.g., Route 210 l_grass_d quads spanning t=[-1,0] where row 0 is dark grass stems
     * and row 15 is mint floor). Inset integer outer polygon UV edges inward by 1/16 texel. */
    if (!Vitanum_DSScanlinesEnabled() && s_texImageParam.textureFormat != 0) {
        if (s_texImageParam.repeatS && !s_texImageParam.flipS && s_texImageParam.textureSSize > 0) {
            float sMin = glVerts[0].s, sMax = glVerts[0].s;
            for (int i = 1; i < numVerts; ++i) {
                if (glVerts[i].s < sMin) sMin = glVerts[i].s;
                if (glVerts[i].s > sMax) sMax = glVerts[i].s;
            }
            if (sMax - sMin > 1e-4f) {
                const float epsS = 0.0625f * sVitanumInvTexS;
                const bool minInt = VitanumIsIntUV(sMin);
                const bool maxInt = VitanumIsIntUV(sMax);
                if (minInt || maxInt) {
                    for (int i = 0; i < numVerts; ++i) {
                        if (minInt && glVerts[i].s < sMin + 1e-5f) glVerts[i].s += epsS;
                        else if (maxInt && glVerts[i].s > sMax - 1e-5f) glVerts[i].s -= epsS;
                    }
                }
            }
        }
        if (s_texImageParam.repeatT && !s_texImageParam.flipT && s_texImageParam.textureTSize > 0) {
            float tMin = glVerts[0].t, tMax = glVerts[0].t;
            for (int i = 1; i < numVerts; ++i) {
                if (glVerts[i].t < tMin) tMin = glVerts[i].t;
                if (glVerts[i].t > tMax) tMax = glVerts[i].t;
            }
            if (tMax - tMin > 1e-4f) {
                const float epsT = 0.0625f * sVitanumInvTexT;
                const bool minInt = VitanumIsIntUV(tMin);
                const bool maxInt = VitanumIsIntUV(tMax);
                if (minInt || maxInt) {
                    for (int i = 0; i < numVerts; ++i) {
                        if (minInt && glVerts[i].t < tMin + 1e-5f) glVerts[i].t += epsT;
                        else if (maxInt && glVerts[i].t > tMax - 1e-5f) glVerts[i].t -= epsT;
                    }
                }
            }
        }
    }
    G3SIM_Vertex_t dsPolygon[16];
    if(numVerts>4 || Vitanum_DSScanlinesEnabled()) {
        memcpy(dsPolygon,glVerts,numVerts*sizeof(*glVerts));
    }
    if(numVerts>4) {
        numFinalVerts=0;
        for(int i=1;i+1<numVerts;++i) {
            glVerts[numFinalVerts++]=dsPolygon[0];
            glVerts[numFinalVerts++]=dsPolygon[i];
            glVerts[numFinalVerts++]=dsPolygon[i+1];
        }
    }
'''+marker)
    marker='''    for (int i = 1; i + 1 < count; i++) {
        G3SIM_FxVtx_t triangle[] = { buffers[source][0], buffers[source][i], buffers[source][i + 1] };'''
    if text.count(marker)!=1:raise ValueError('Review homogeneous clip output')
    text=text.replace(marker,'''    if(Vitanum_DSScanlinesEnabled()) {
        if(count>=3)SubmitClippedPolygon(buffers[source],count);
        return;
    }
'''+marker)
    needle = '''    if(addPolygon) {
        for(int i=0; i < numFinalVerts; i++) {'''
    if text.count(needle) != 1: raise ValueError('Review the final polygon submission boundary')
    text = text.replace(needle, '''    if(addPolygon) {
        // Diagnostic only: retain exact clip integers and polygon boundaries
        // before batching/coverage expansion makes reverse reconstruction lossy.
        static std::vector<G3SIM_Vertex_t> scanlines;
        static std::vector<G3SIM_Vertex_t> metadata;
        const bool collectMetadata=Vitanum_G3MetadataEnabled();
        G3SIM_Vertex_t *submitted=glVerts;
        unsigned submittedCount=numFinalVerts,rasterized=0;
        if(Vitanum_DSScanlinesEnabled()) {
            if(Vitanum_BuildScanlineVertices(dsPolygon,numVerts,(unsigned)s_reg_G3X_DISP3DCNT,
                sVitanumRawPolygonAttr,(unsigned)s_texImageParam.textureFormat,scanlines,
                collectMetadata?&metadata:nullptr)) {
                submitted=scanlines.data();submittedCount=scanlines.size();rasterized=1;
            }
        }
        Vitanum_G3TracePolygon(fxVerts, numVerts, glVerts, numFinalVerts, sVitanumDSViewport,
            sVitanumRawPolygonAttr,submittedCount,rasterized);
        for(unsigned i=0; i < submittedCount; i++) {''')
    marker='            G3SIM_AddVtx(&glVerts[i]);'
    if text.count(marker)!=1:raise ValueError('Review the final vertex submission')
    text=text.replace(marker,'''            if(collectMetadata) {
                auto value=rasterized?metadata[i]:Vitanum_MetadataVertex(submitted[i],
                    sVitanumRawPolygonAttr,false,-1,512);
                Vitanum_G3SetVertexMetadata(&value);
            }
            G3SIM_AddVtx(&submitted[i]);''')
    text = adapt_matrices(text)
    args.output.parent.mkdir(parents=True,exist_ok=True)
    if not args.output.is_file() or args.output.read_text() != text: args.output.write_text(text)


if __name__ == '__main__': main()
