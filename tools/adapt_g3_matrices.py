"""Native-only, opt-in DS matrix arithmetic and position/vector ownership."""


def adapt_matrices(text):
    marker='static void calculateClipMatrix()\n{'
    declarations='''#include "g3_matrix.h"
extern "C" int g_vitanumBattleWideStage;
static bool Vitanum_UseHardwareMatrices() {
    static const bool enabled=[]() {
        FILE *flag=fopen("g3-hardware-matrices.enabled","rb");
        if (flag) fclose(flag);
        fprintf(stderr,"[g3 matrices] %s\\n",flag ? "DS arithmetic comparison" : "legacy baseline");
        return flag!=nullptr;
    }();
    return enabled;
}
static bool sVitanumClipMatrixDirty = true;
static void computeClipMatrixNow();
static inline void EnsureClipMatrix() {
    if (sVitanumClipMatrixDirty) {
        sVitanumClipMatrixDirty = false;
        computeClipMatrixNow();
    }
}
extern "C" void G3SIM_EnsureClipMatrix(void) {
    EnsureClipMatrix();
}
static inline void calculateClipMatrix() {
    sVitanumClipMatrixDirty = true;
}
'''
    if text.count(marker)!=1:raise ValueError('Review clip-matrix boundary')
    text=text.replace(marker,declarations+'\nstatic void computeClipMatrixNow()\n{')
    old='''    fx32 curSum = 0;
    //A * B'''
    if text.count(old)!=1:raise ValueError('Review clip-matrix accumulation')
    text=text.replace(old,'''    if (Vitanum_UseHardwareMatrices()) {
        Vitanum_G3Multiply(&currentClipMatrix,&currentPositionMatrix,&currentProjectionMatrix);
    } else {
    fx32 curSum = 0;
    //A * B''')
    marker='    //Update reg_G3X_CLIPMTX_RESULT'
    text=text.replace(marker,'    }\n\n'+marker)
    old='''        newVec[i] = curSum;'''
    # Float calculateVtx remains a separate legacy helper.
    first=text.index('static void calculateVtxFx(');end=text.index('static void calculateVtx(',first)
    section=text[first:end]
    vtx_body_start = section.index('{') + 1
    fast_vtx_fx = '''
    EnsureClipMatrix();
    if (!Vitanum_UseHardwareMatrices()) {
        const fx32 vx = *x, vy = *y, vz = *z;
        const fx32 (*m)[4] = currentClipMatrix.nums;
        *x = (fx32)((((s64)vx * m[0][0] + 0x800LL) >> 12) + (((s64)vy * m[1][0] + 0x800LL) >> 12) + (((s64)vz * m[2][0] + 0x800LL) >> 12) + m[3][0]);
        if (g_vitanumBattleWideStage) *x = (fx32)(((s64)(*x) * 3177LL) >> 12);
        *y = (fx32)((((s64)vx * m[0][1] + 0x800LL) >> 12) + (((s64)vy * m[1][1] + 0x800LL) >> 12) + (((s64)vz * m[2][1] + 0x800LL) >> 12) + m[3][1]);
        *z = (fx32)((((s64)vx * m[0][2] + 0x800LL) >> 12) + (((s64)vy * m[1][2] + 0x800LL) >> 12) + (((s64)vz * m[2][2] + 0x800LL) >> 12) + m[3][2]);
        *w = (fx32)((((s64)vx * m[0][3] + 0x800LL) >> 12) + (((s64)vy * m[1][3] + 0x800LL) >> 12) + (((s64)vz * m[2][3] + 0x800LL) >> 12) + m[3][3]);
        return;
    }
'''
    section = section[:vtx_body_start] + fast_vtx_fx + section[vtx_body_start:]
    if section.count(old)!=1:raise ValueError('Review fixed-point vertex accumulation')
    section=section.replace('''        curSum = 0;
        for(int j=0; j < 4; j++ )
        {
            curSum = curSum + FX_Mul(oldVec[j], currentClipMatrix.nums[j][i]);
        }
        newVec[i] = curSum;''','''        newVec[i]=Vitanum_G3Dot(oldVec,&currentClipMatrix.nums[0][i],4,4);''')
    if 'Vitanum_G3Dot' not in section:raise ValueError('Fixed-point vertex adapter did not match')
    text=text[:first]+section+text[end:]
    vtx_float = 'static void calculateVtx(float * x, float * y, float * z, float * w)\n{'
    if text.count(vtx_float) == 1:
        text = text.replace(vtx_float, vtx_float + '\n    EnsureClipMatrix();')
    # Construct each command's implicit 4x4 matrix, then multiply each owning
    # matrix independently. A scale must not overwrite the directional matrix.
    for size in (33,43,44):
        marker=f'void G3SIM_MtxMult{size}(MtxFx{size} * mtx)\n{{'
        if text.count(marker)!=1:raise ValueError('Review matrix command '+str(size))
        rows=3 if size==33 else 4;cols=4 if size==44 else 3
        body=f'''
    if (Vitanum_UseHardwareMatrices()) {{
        G3SIM_Matrix_t command=G3SIM_IdentityMatrix;
        for (unsigned row=0;row<{rows};++row)
            for (unsigned column=0;column<{cols};++column)
                command.nums[row][column]=mtx->m[row][column];
        G3SIM_Matrix_t *current=getCurrentMatrix();
        Vitanum_G3Multiply(current,&command,current);
        if (s_curMtxMode==GX_MTXMODE_POSITION_VECTOR)
            Vitanum_G3Multiply(&currentPositionMatrix,&command,&currentPositionMatrix);
        if (s_curMtxMode!=GX_MTXMODE_TEXTURE) calculateClipMatrix();
        return;
    }}
'''
        text=text.replace(marker,marker+body)
    for name,arg,operation in (('Scale','scale','Scale'),('Translate','trans','Translate')):
        marker=f'void G3SIM_Mtx{name}(fx32'+(' * ' if name=='Scale' else '* ')+arg+')\n{'
        if text.count(marker)!=1:raise ValueError('Review matrix '+name+' boundary')
        body=f'''
    if (Vitanum_UseHardwareMatrices()) {{
        if (s_curMtxMode==GX_MTXMODE_POSITION_VECTOR) {{
            Vitanum_G3{operation}(&currentPositionMatrix,{arg});
'''
        if name=='Translate':body+=f'            Vitanum_G3Translate(&currentVectorMatrix,{arg});\n'
        body+=f'''        }} else Vitanum_G3{operation}(getCurrentMatrix(),{arg});
        if (s_curMtxMode!=GX_MTXMODE_TEXTURE) calculateClipMatrix();
        return;
    }}
'''
        text=text.replace(marker,marker+body)
    return text
