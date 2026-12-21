/* DS geometry arithmetic: keep all product fractions until the final >>12.
 * See GBATEK, DS 3D Matrix Examples / Fixed-Point Numbers. This affects the
 * shared position/projection path; it does not snap individual objects.
 */
#ifndef VITANUM_G3_MATRIX_H
#define VITANUM_G3_MATRIX_H
#include <cstdint>
#include <cstring>

static inline fx32 Vitanum_G3Dot(const fx32 *a, const fx32 *b,
    unsigned count, unsigned stride=1)
{
    std::uint64_t sum=0;
    for (unsigned i=0;i<count;++i)
        sum+=std::uint64_t(std::int64_t(a[i])*std::int64_t(b[i*stride]));
    // Unsigned accumulation defines wraparound; retain the result's low 32 bits
    // after the arithmetic shift. No signed-overflow or negative-shift UB.
    std::uint32_t bits=std::uint32_t(sum>>12);
    fx32 result;
    static_assert(sizeof(result)==sizeof(bits),"DS fixed-point width changed");
    memcpy(&result,&bits,sizeof(bits));
    return result;
}

static inline void Vitanum_G3Multiply(G3SIM_Matrix_t *out,
    const G3SIM_Matrix_t *left, const G3SIM_Matrix_t *right)
{
    G3SIM_Matrix_t result;
    for (unsigned row=0;row<4;++row)
        for (unsigned column=0;column<4;++column)
            result.nums[row][column]=Vitanum_G3Dot(left->nums[row],
                &right->nums[0][column],4,4);
    *out=result; // Both input matrices may alias the output.
}

static inline void Vitanum_G3Scale(G3SIM_Matrix_t *matrix,const fx32 *scale)
{
    for (unsigned row=0;row<3;++row)
        for (unsigned column=0;column<4;++column)
            matrix->nums[row][column]=Vitanum_G3Dot(scale+row,
                &matrix->nums[row][column],1);
}

static inline void Vitanum_G3Translate(G3SIM_Matrix_t *matrix,const fx32 *translation)
{
    fx32 row[4]={translation[0],translation[1],translation[2],4096};
    fx32 result[4];
    for (unsigned column=0;column<4;++column)
        result[column]=Vitanum_G3Dot(row,&matrix->nums[0][column],4,4);
    memcpy(matrix->nums[3],result,sizeof(result));
}
#endif
