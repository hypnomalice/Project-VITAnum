#include <crypto/rc4.h>
#include <stdio.h>
#include <string.h>

/* RFC 6229 section 2: https://www.rfc-editor.org/rfc/rfc6229#section-2 */
static const u8 key5[] = { 1, 2, 3, 4, 5 };
static const u8 key16[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
static const u8 expected5[] = {
    0xb2,0x39,0x63,0x05,0xf0,0x3d,0xc0,0x27,0xcc,0xc3,0x52,0x4a,0x0a,0x11,0x18,0xa8,
    0x69,0x82,0x94,0x4f,0x18,0xfc,0x82,0xd5,0x89,0xc4,0x03,0xa4,0x7a,0x0d,0x09,0x19,
};
static const u8 expected16[] = {
    0x9a,0xc7,0xcc,0x9a,0x60,0x9d,0x1e,0xf7,0xb2,0x93,0x28,0x99,0xcd,0xe4,0x1b,0x97,
    0x52,0x48,0xc4,0x95,0x90,0x14,0x12,0x6a,0x6e,0x8a,0x84,0xf1,0x1d,0x1a,0x9e,0x1c,
};
static const u8 offset256[] = { 0x1c,0xfc,0xf6,0x2b,0x03,0xed,0xdb,0x64,0x1d,0x77,0xdf,0xcf,0x7f,0x8d,0x8c,0x93 };

static int check_vectors(const u8 *key, u32 length, const u8 *expected)
{
    CRYPTORC4Context regular = {0};
    CRYPTORC4FastContext fast = {0};
    u8 input[272] = {0}, output[272], outputFast[272];
    CRYPTO_RC4Init(&regular, key, length);
    CRYPTO_RC4FastInit(&fast, key, length);
    CRYPTO_RC4Encrypt(&regular, input, sizeof(input), output);
    CRYPTO_RC4FastEncrypt(&fast, input, sizeof(input), outputFast);
    if (memcmp(output, expected, 32) || memcmp(outputFast, output, sizeof(output))) return 1;
    if (length == 5 && memcmp(output + 256, offset256, sizeof(offset256))) return 1;
    if ((fast.i >> 24) != regular.i || (fast.j >> 24) != regular.j) return 1;
    for (unsigned index = 0; index < 256; ++index) {
        if (fast.s[index] != (u32)regular.s[index] << 24) return 1;
    }
    return 0;
}

static int check_streaming(void)
{
    u8 plain[257], expected[257], inPlace[257], fastInPlace[257];
    for (unsigned index = 0; index < sizeof(plain); ++index) plain[index] = (u8)(index * 7);
    memcpy(inPlace, plain, sizeof(plain));
    memcpy(fastInPlace, plain, sizeof(plain));
    CRYPTORC4Context regular = {0}, split = {0};
    CRYPTORC4FastContext fast = {0};
    CRYPTO_RC4Init(&regular, key5, sizeof(key5));
    CRYPTO_RC4Init(&split, key5, sizeof(key5));
    CRYPTO_RC4FastInit(&fast, key5, sizeof(key5));
    CRYPTO_RC4Encrypt(&regular, plain, sizeof(plain), expected);
    const unsigned chunks[] = { 1, 0, 7, 248, 1 };
    unsigned offset = 0;
    for (unsigned index = 0; index < sizeof(chunks) / sizeof(chunks[0]); ++index) {
        CRYPTO_RC4Encrypt(&split, inPlace + offset, chunks[index], inPlace + offset);
        CRYPTO_RC4FastEncrypt(&fast, fastInPlace + offset, chunks[index], fastInPlace + offset);
        offset += chunks[index];
    }
    if (memcmp(inPlace, expected, sizeof(expected)) || memcmp(fastInPlace, expected, sizeof(expected))) return 1;
    CRYPTO_RC4Init(&split, key5, sizeof(key5));
    CRYPTO_RC4Encrypt(&split, inPlace, sizeof(inPlace), inPlace);
    if (memcmp(inPlace, plain, sizeof(plain))) return 1;
    const CRYPTORC4Context saved = split;
    CRYPTO_RC4Encrypt(&split, NULL, 0, NULL);
    return memcmp(&split, &saved, sizeof(saved)) != 0;
}

int main(void)
{
    if (check_vectors(key5, sizeof(key5), expected5)
        || check_vectors(key16, sizeof(key16), expected16) || check_streaming()) {
        fputs("RC4 compatibility checks failed.\n", stderr);
        return 1;
    }
    puts("RC4 compatibility passed RFC 6229 vectors, fast-state layout, chunked/in-place operation, and round-trip checks.");
    return 0;
}
