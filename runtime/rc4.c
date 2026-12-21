#include <crypto/rc4.h>
#include <stddef.h>

_Static_assert(sizeof(u32) == 4, "The original RC4 state requires 32-bit words");
_Static_assert(sizeof(CRYPTORC4Context) == 260, "Unexpected byte-state layout");
_Static_assert(offsetof(CRYPTORC4FastContext, s) == 8, "Unexpected fast-state offset");
_Static_assert(sizeof(CRYPTORC4FastContext) == 1032, "Unexpected fast-state layout");

void CRYPTO_RC4Encrypt(CRYPTORC4Context *ctx, const void *source, u32 length, void *destination)
{
    const u8 *input = source;
    u8 *output = destination;
    u8 i = ctx->i;
    u8 j = ctx->j;
    for (u32 position = 0; position < length; ++position) {
        i = (u8)(i + 1);
        j = (u8)(j + ctx->s[i]);
        const u8 value = ctx->s[i];
        ctx->s[i] = ctx->s[j];
        ctx->s[j] = value;
        output[position] = input[position] ^ ctx->s[(u8)(ctx->s[i] + ctx->s[j])];
    }
    ctx->i = i;
    ctx->j = j;
}

void CRYPTO_RC4FastEncrypt(CRYPTORC4FastContext *ctx, const void *source, u32 length, void *destination)
{
    const u8 *input = source;
    u8 *output = destination;
    /* The original fast ARM routine keeps indices and permutation bytes in
     * the high byte of each word. Preserve that state representation. */
    u8 i = (u8)(ctx->i >> 24);
    u8 j = (u8)(ctx->j >> 24);
    for (u32 position = 0; position < length; ++position) {
        i = (u8)(i + 1);
        j = (u8)(j + (ctx->s[i] >> 24));
        const u32 value = ctx->s[i];
        ctx->s[i] = ctx->s[j];
        ctx->s[j] = value;
        const u8 index = (u8)((ctx->s[i] >> 24) + (ctx->s[j] >> 24));
        output[position] = input[position] ^ (u8)(ctx->s[index] >> 24);
    }
    ctx->i = (u32)i << 24;
    ctx->j = (u32)j << 24;
}
