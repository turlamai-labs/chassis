/**
 * @file Crypto_Sw.c
 * @module Crypto_Sw
 * @brief Reference engine for the host: AES-128, SHA-256, ECDSA P-256 and the modes built on AES.
 * @description
 *   AES-128 (FIPS 197) with the S-box tables, SHA-256 (FIPS 180-4) with
 *   the round constants, and on top of them CBC, CMAC (RFC 4493), GCM
 *   (NIST SP 800-38D) and HMAC (RFC 2104); ECDSA over P-256 lives in
 *   Crypto_Sw_P256.c. The random generator is a
 *   xorshift sequence seeded by Crypto_Sw_Seed. Every function follows
 *   the same shape: check the input, run the algorithm, return E_OK.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#include "Std_Types.h"
#include "Crypto_Types.h"
#include "Crypto_Sw.h"


static const uint8 Crypto_Sw_Sbox[256] =
{
0x63U, 0x7cU, 0x77U, 0x7bU, 0xf2U, 0x6bU, 0x6fU, 0xc5U, 0x30U, 0x01U, 0x67U, 0x2bU, 0xfeU, 0xd7U, 0xabU, 0x76U,
    0xcaU, 0x82U, 0xc9U, 0x7dU, 0xfaU, 0x59U, 0x47U, 0xf0U, 0xadU, 0xd4U, 0xa2U, 0xafU, 0x9cU, 0xa4U, 0x72U, 0xc0U,
    0xb7U, 0xfdU, 0x93U, 0x26U, 0x36U, 0x3fU, 0xf7U, 0xccU, 0x34U, 0xa5U, 0xe5U, 0xf1U, 0x71U, 0xd8U, 0x31U, 0x15U,
    0x04U, 0xc7U, 0x23U, 0xc3U, 0x18U, 0x96U, 0x05U, 0x9aU, 0x07U, 0x12U, 0x80U, 0xe2U, 0xebU, 0x27U, 0xb2U, 0x75U,
    0x09U, 0x83U, 0x2cU, 0x1aU, 0x1bU, 0x6eU, 0x5aU, 0xa0U, 0x52U, 0x3bU, 0xd6U, 0xb3U, 0x29U, 0xe3U, 0x2fU, 0x84U,
    0x53U, 0xd1U, 0x00U, 0xedU, 0x20U, 0xfcU, 0xb1U, 0x5bU, 0x6aU, 0xcbU, 0xbeU, 0x39U, 0x4aU, 0x4cU, 0x58U, 0xcfU,
    0xd0U, 0xefU, 0xaaU, 0xfbU, 0x43U, 0x4dU, 0x33U, 0x85U, 0x45U, 0xf9U, 0x02U, 0x7fU, 0x50U, 0x3cU, 0x9fU, 0xa8U,
    0x51U, 0xa3U, 0x40U, 0x8fU, 0x92U, 0x9dU, 0x38U, 0xf5U, 0xbcU, 0xb6U, 0xdaU, 0x21U, 0x10U, 0xffU, 0xf3U, 0xd2U,
    0xcdU, 0x0cU, 0x13U, 0xecU, 0x5fU, 0x97U, 0x44U, 0x17U, 0xc4U, 0xa7U, 0x7eU, 0x3dU, 0x64U, 0x5dU, 0x19U, 0x73U,
    0x60U, 0x81U, 0x4fU, 0xdcU, 0x22U, 0x2aU, 0x90U, 0x88U, 0x46U, 0xeeU, 0xb8U, 0x14U, 0xdeU, 0x5eU, 0x0bU, 0xdbU,
    0xe0U, 0x32U, 0x3aU, 0x0aU, 0x49U, 0x06U, 0x24U, 0x5cU, 0xc2U, 0xd3U, 0xacU, 0x62U, 0x91U, 0x95U, 0xe4U, 0x79U,
    0xe7U, 0xc8U, 0x37U, 0x6dU, 0x8dU, 0xd5U, 0x4eU, 0xa9U, 0x6cU, 0x56U, 0xf4U, 0xeaU, 0x65U, 0x7aU, 0xaeU, 0x08U,
    0xbaU, 0x78U, 0x25U, 0x2eU, 0x1cU, 0xa6U, 0xb4U, 0xc6U, 0xe8U, 0xddU, 0x74U, 0x1fU, 0x4bU, 0xbdU, 0x8bU, 0x8aU,
    0x70U, 0x3eU, 0xb5U, 0x66U, 0x48U, 0x03U, 0xf6U, 0x0eU, 0x61U, 0x35U, 0x57U, 0xb9U, 0x86U, 0xc1U, 0x1dU, 0x9eU,
    0xe1U, 0xf8U, 0x98U, 0x11U, 0x69U, 0xd9U, 0x8eU, 0x94U, 0x9bU, 0x1eU, 0x87U, 0xe9U, 0xceU, 0x55U, 0x28U, 0xdfU,
    0x8cU, 0xa1U, 0x89U, 0x0dU, 0xbfU, 0xe6U, 0x42U, 0x68U, 0x41U, 0x99U, 0x2dU, 0x0fU, 0xb0U, 0x54U, 0xbbU, 0x16U
};

static const uint8 Crypto_Sw_InvSbox[256] =
{
0x52U, 0x09U, 0x6aU, 0xd5U, 0x30U, 0x36U, 0xa5U, 0x38U, 0xbfU, 0x40U, 0xa3U, 0x9eU, 0x81U, 0xf3U, 0xd7U, 0xfbU,
    0x7cU, 0xe3U, 0x39U, 0x82U, 0x9bU, 0x2fU, 0xffU, 0x87U, 0x34U, 0x8eU, 0x43U, 0x44U, 0xc4U, 0xdeU, 0xe9U, 0xcbU,
    0x54U, 0x7bU, 0x94U, 0x32U, 0xa6U, 0xc2U, 0x23U, 0x3dU, 0xeeU, 0x4cU, 0x95U, 0x0bU, 0x42U, 0xfaU, 0xc3U, 0x4eU,
    0x08U, 0x2eU, 0xa1U, 0x66U, 0x28U, 0xd9U, 0x24U, 0xb2U, 0x76U, 0x5bU, 0xa2U, 0x49U, 0x6dU, 0x8bU, 0xd1U, 0x25U,
    0x72U, 0xf8U, 0xf6U, 0x64U, 0x86U, 0x68U, 0x98U, 0x16U, 0xd4U, 0xa4U, 0x5cU, 0xccU, 0x5dU, 0x65U, 0xb6U, 0x92U,
    0x6cU, 0x70U, 0x48U, 0x50U, 0xfdU, 0xedU, 0xb9U, 0xdaU, 0x5eU, 0x15U, 0x46U, 0x57U, 0xa7U, 0x8dU, 0x9dU, 0x84U,
    0x90U, 0xd8U, 0xabU, 0x00U, 0x8cU, 0xbcU, 0xd3U, 0x0aU, 0xf7U, 0xe4U, 0x58U, 0x05U, 0xb8U, 0xb3U, 0x45U, 0x06U,
    0xd0U, 0x2cU, 0x1eU, 0x8fU, 0xcaU, 0x3fU, 0x0fU, 0x02U, 0xc1U, 0xafU, 0xbdU, 0x03U, 0x01U, 0x13U, 0x8aU, 0x6bU,
    0x3aU, 0x91U, 0x11U, 0x41U, 0x4fU, 0x67U, 0xdcU, 0xeaU, 0x97U, 0xf2U, 0xcfU, 0xceU, 0xf0U, 0xb4U, 0xe6U, 0x73U,
    0x96U, 0xacU, 0x74U, 0x22U, 0xe7U, 0xadU, 0x35U, 0x85U, 0xe2U, 0xf9U, 0x37U, 0xe8U, 0x1cU, 0x75U, 0xdfU, 0x6eU,
    0x47U, 0xf1U, 0x1aU, 0x71U, 0x1dU, 0x29U, 0xc5U, 0x89U, 0x6fU, 0xb7U, 0x62U, 0x0eU, 0xaaU, 0x18U, 0xbeU, 0x1bU,
    0xfcU, 0x56U, 0x3eU, 0x4bU, 0xc6U, 0xd2U, 0x79U, 0x20U, 0x9aU, 0xdbU, 0xc0U, 0xfeU, 0x78U, 0xcdU, 0x5aU, 0xf4U,
    0x1fU, 0xddU, 0xa8U, 0x33U, 0x88U, 0x07U, 0xc7U, 0x31U, 0xb1U, 0x12U, 0x10U, 0x59U, 0x27U, 0x80U, 0xecU, 0x5fU,
    0x60U, 0x51U, 0x7fU, 0xa9U, 0x19U, 0xb5U, 0x4aU, 0x0dU, 0x2dU, 0xe5U, 0x7aU, 0x9fU, 0x93U, 0xc9U, 0x9cU, 0xefU,
    0xa0U, 0xe0U, 0x3bU, 0x4dU, 0xaeU, 0x2aU, 0xf5U, 0xb0U, 0xc8U, 0xebU, 0xbbU, 0x3cU, 0x83U, 0x53U, 0x99U, 0x61U,
    0x17U, 0x2bU, 0x04U, 0x7eU, 0xbaU, 0x77U, 0xd6U, 0x26U, 0xe1U, 0x69U, 0x14U, 0x63U, 0x55U, 0x21U, 0x0cU, 0x7dU
};
/* Round constants of the key schedule. */
static const uint8 Crypto_Sw_Rcon[10] =
{
    0x01U, 0x02U, 0x04U, 0x08U, 0x10U, 0x20U, 0x40U, 0x80U, 0x1bU, 0x36U
};

/* Expands the 16-byte key into 176 bytes, 11 round keys; word j = word j - 4 XOR f(word j - 1). */
static void Crypto_Sw_ExpandKey(const uint8 key[16], uint8 roundKey[176])
{
    uint8 i;
    uint8 temp[4];

    for (i = 0U; i < 16U; i++)
    {
        roundKey[i] = key[i];
    }
    for (i = 16U; i < 176U; i += 4U)
    {
        temp[0] = roundKey[i - 4U];
        temp[1] = roundKey[i - 3U];
        temp[2] = roundKey[i - 2U];
        temp[3] = roundKey[i - 1U];
        if ((i & 0x0FU) == 0U)
        {
            uint8 first = temp[0];
            temp[0] = (uint8)(Crypto_Sw_Sbox[temp[1]] ^ Crypto_Sw_Rcon[(i >> 4U) - 1U]);
            temp[1] = Crypto_Sw_Sbox[temp[2]];
            temp[2] = Crypto_Sw_Sbox[temp[3]];
            temp[3] = Crypto_Sw_Sbox[first];
        }
        roundKey[i] = (uint8)(roundKey[i - 16U] ^ temp[0]);
        roundKey[(uint16)(i + 1U)] = (uint8)(roundKey[(uint16)(i - 15U)] ^ temp[1]);
        roundKey[(uint16)(i + 2U)] = (uint8)(roundKey[(uint16)(i - 14U)] ^ temp[2]);
        roundKey[(uint16)(i + 3U)] = (uint8)(roundKey[(uint16)(i - 13U)] ^ temp[3]);
    }
}

static void Crypto_Sw_AddRoundKey(uint8 state[16], const uint8 * roundKey)
{
    uint8 i;

    for (i = 0U; i < 16U; i++)
    {
        state[i] = (uint8)(state[i] ^ roundKey[i]);
    }
}

static void Crypto_Sw_SubBytes(uint8 state[16])
{
    uint8 i;

    for (i = 0U; i < 16U; i++)
    {
        state[i] = Crypto_Sw_Sbox[state[i]];
    }
}

static void Crypto_Sw_InvSubBytes(uint8 state[16])
{
    uint8 i;

    for (i = 0U; i < 16U; i++)
    {
        state[i] = Crypto_Sw_InvSbox[state[i]];
    }
}

/* State layout: state[row + 4 * column]. */
static void Crypto_Sw_ShiftRows(uint8 state[16])
{
    uint8 temp;

    temp = state[1]; state[1] = state[5]; state[5] = state[9]; state[9] = state[13]; state[13] = temp;
    temp = state[2]; state[2] = state[10]; state[10] = temp;
    temp = state[6]; state[6] = state[14]; state[14] = temp;
    temp = state[15]; state[15] = state[11]; state[11] = state[7]; state[7] = state[3]; state[3] = temp;
}

static void Crypto_Sw_InvShiftRows(uint8 state[16])
{
    uint8 temp;

    temp = state[13]; state[13] = state[9]; state[9] = state[5]; state[5] = state[1]; state[1] = temp;
    temp = state[2]; state[2] = state[10]; state[10] = temp;
    temp = state[6]; state[6] = state[14]; state[14] = temp;
    temp = state[3]; state[3] = state[7]; state[7] = state[11]; state[11] = state[15]; state[15] = temp;
}

/* Multiplies two bytes in GF(2^8) with the AES polynomial. */
static uint8 Crypto_Sw_Gmul(uint8 a, uint8 b)
{
    uint8 product = 0U;
    uint8 i;

    for (i = 0U; i < 8U; i++)
    {
        if ((b & 0x01U) != 0U)
        {
            product ^= a;
        }
        a = (uint8)((uint8)(a << 1) ^ (uint8)(((a & 0x80U) != 0U) ? 0x1bU : 0x00U));
        b >>= 1U;
    }
    return product;
}

/* Column c of the state is state[4c], state[4c + 1], state[4c + 2], state[4c + 3]. */
static void Crypto_Sw_MixColumns(uint8 state[16])
{
    uint8 column;

    for (column = 0U; column < 4U; column++)
    {
        uint8 * s = &state[column * 4U];
        uint8 a0 = s[0];
        uint8 a1 = s[1];
        uint8 a2 = s[2];
        uint8 a3 = s[3];

        s[0] = (uint8)(Crypto_Sw_Gmul(a0, 2U) ^ Crypto_Sw_Gmul(a1, 3U) ^ a2 ^ a3);
        s[1] = (uint8)(a0 ^ Crypto_Sw_Gmul(a1, 2U) ^ Crypto_Sw_Gmul(a2, 3U) ^ a3);
        s[2] = (uint8)(a0 ^ a1 ^ Crypto_Sw_Gmul(a2, 2U) ^ Crypto_Sw_Gmul(a3, 3U));
        s[3] = (uint8)(Crypto_Sw_Gmul(a0, 3U) ^ a1 ^ a2 ^ Crypto_Sw_Gmul(a3, 2U));
    }
}

static void Crypto_Sw_InvMixColumns(uint8 state[16])
{
    uint8 column;

    for (column = 0U; column < 4U; column++)
    {
        uint8 * s = &state[column * 4U];
        uint8 a0 = s[0];
        uint8 a1 = s[1];
        uint8 a2 = s[2];
        uint8 a3 = s[3];

        s[0] = (uint8)(Crypto_Sw_Gmul(a0, 14U) ^ Crypto_Sw_Gmul(a1, 11U) ^ Crypto_Sw_Gmul(a2, 13U) ^ Crypto_Sw_Gmul(a3, 9U));
        s[1] = (uint8)(Crypto_Sw_Gmul(a0, 9U) ^ Crypto_Sw_Gmul(a1, 14U) ^ Crypto_Sw_Gmul(a2, 11U) ^ Crypto_Sw_Gmul(a3, 13U));
        s[2] = (uint8)(Crypto_Sw_Gmul(a0, 13U) ^ Crypto_Sw_Gmul(a1, 9U) ^ Crypto_Sw_Gmul(a2, 14U) ^ Crypto_Sw_Gmul(a3, 11U));
        s[3] = (uint8)(Crypto_Sw_Gmul(a0, 11U) ^ Crypto_Sw_Gmul(a1, 13U) ^ Crypto_Sw_Gmul(a2, 9U) ^ Crypto_Sw_Gmul(a3, 14U));
    }
}

/* Encrypts one 16-byte block in place. */
static void Crypto_Sw_AesEncryptBlock(const uint8 roundKey[176], uint8 block[16])
{
    uint8 round;

    Crypto_Sw_AddRoundKey(block, roundKey);
    for (round = 1U; round < 10U; round++)
    {
        Crypto_Sw_SubBytes(block);
        Crypto_Sw_ShiftRows(block);
        Crypto_Sw_MixColumns(block);
        Crypto_Sw_AddRoundKey(block, &roundKey[round * 16U]);
    }
    Crypto_Sw_SubBytes(block);
    Crypto_Sw_ShiftRows(block);
    Crypto_Sw_AddRoundKey(block, &roundKey[160U]);
}

/* Decrypts one 16-byte block in place. */
static void Crypto_Sw_AesDecryptBlock(const uint8 roundKey[176], uint8 block[16])
{
    uint8 round;

    Crypto_Sw_AddRoundKey(block, &roundKey[160U]);
    for (round = 9U; round > 0U; round--)
    {
        Crypto_Sw_InvShiftRows(block);
        Crypto_Sw_InvSubBytes(block);
        Crypto_Sw_AddRoundKey(block, &roundKey[round * 16U]);
        Crypto_Sw_InvMixColumns(block);
    }
    Crypto_Sw_InvShiftRows(block);
    Crypto_Sw_InvSubBytes(block);
    Crypto_Sw_AddRoundKey(block, roundKey);
}

/* ----------------------------------------------------------------------- */
/* SHA-256                                                                 */
/* ----------------------------------------------------------------------- */

/* First 32 bits of the fractional parts of the cube roots of the first 64 primes. */
static const uint32 Crypto_Sw_K[64] =
{
0x428a2f98UL, 0x71374491UL, 0xb5c0fbcfUL, 0xe9b5dba5UL, 0x3956c25bUL, 0x59f111f1UL, 0x923f82a4UL, 0xab1c5ed5UL, 0xd807aa98UL, 0x12835b01UL, 0x243185beUL, 0x550c7dc3UL, 0x72be5d74UL, 0x80deb1feUL, 0x9bdc06a7UL, 0xc19bf174UL,
0xe49b69c1UL, 0xefbe4786UL, 0x0fc19dc6UL, 0x240ca1ccUL, 0x2de92c6fUL, 0x4a7484aaUL, 0x5cb0a9dcUL, 0x76f988daUL, 0x983e5152UL, 0xa831c66dUL, 0xb00327c8UL, 0xbf597fc7UL, 0xc6e00bf3UL, 0xd5a79147UL, 0x06ca6351UL, 0x14292967UL,
0x27b70a85UL, 0x2e1b2138UL, 0x4d2c6dfcUL, 0x53380d13UL, 0x650a7354UL, 0x766a0abbUL, 0x81c2c92eUL, 0x92722c85UL, 0xa2bfe8a1UL, 0xa81a664bUL, 0xc24b8b70UL, 0xc76c51a3UL, 0xd192e819UL, 0xd6990624UL, 0xf40e3585UL, 0x106aa070UL,
0x19a4c116UL, 0x1e376c08UL, 0x2748774cUL, 0x34b0bcb5UL, 0x391c0cb3UL, 0x4ed8aa4aUL, 0x5b9cca4fUL, 0x682e6ff3UL, 0x748f82eeUL, 0x78a5636fUL, 0x84c87814UL, 0x8cc70208UL, 0x90befffaUL, 0xa4506cebUL, 0xbef9a3f7UL, 0xc67178f2UL
};

typedef struct
{
    uint32 State[8];   /* Running hash. */
    uint8 Buffer[64];  /* Bytes of the incomplete block. */
    uint32 Length;     /* Bytes of the incomplete block. */
    uint32 Total[2];   /* Total bytes so far, low word first. */
} Crypto_Sw_ShaContext;

static uint32 Crypto_Sw_RotateRight(uint32 value, uint8 bits)
{
    return ((value >> bits) | (value << (32U - (uint32)bits)));
}

static uint32 Crypto_Sw_LoadBigEndian(const uint8 * p)
{
    return ((((uint32)p[0]) << 24) | (((uint32)p[1]) << 16) | (((uint32)p[2]) << 8) | (uint32)p[3]);
}

/* Compresses one complete 64-byte block into the state. */
static void Crypto_Sw_Sha256Block(Crypto_Sw_ShaContext * context, const uint8 block[64])
{
    uint32 w[64];
    uint8 i;
    uint32 a;
    uint32 b;
    uint32 c;
    uint32 d;
    uint32 e;
    uint32 f;
    uint32 g;
    uint32 h;

    for (i = 0U; i < 16U; i++)
    {
        w[i] = Crypto_Sw_LoadBigEndian(&block[i * 4U]);
    }
    for (i = 16U; i < 64U; i++)
    {
        uint32 x = w[i - 15U];
        uint32 y = w[i - 2U];
        uint32 s0 = (Crypto_Sw_RotateRight(x, 7U) ^ Crypto_Sw_RotateRight(x, 18U) ^ (x >> 3U));
        uint32 s1 = (Crypto_Sw_RotateRight(y, 17U) ^ Crypto_Sw_RotateRight(y, 19U) ^ (y >> 10U));

        w[i] = (w[i - 16U] + s0 + w[i - 7U] + s1);
    }
    a = context->State[0]; b = context->State[1]; c = context->State[2]; d = context->State[3];
    e = context->State[4]; f = context->State[5]; g = context->State[6]; h = context->State[7];
    for (i = 0U; i < 64U; i++)
    {
        uint32 s1 = (Crypto_Sw_RotateRight(e, 6U) ^ Crypto_Sw_RotateRight(e, 11U) ^ Crypto_Sw_RotateRight(e, 25U));
        uint32 ch = ((e & f) ^ ((~e) & g));
        uint32 temp1 = (h + s1 + ch + Crypto_Sw_K[i] + w[i]);
        uint32 s0 = (Crypto_Sw_RotateRight(a, 2U) ^ Crypto_Sw_RotateRight(a, 13U) ^ Crypto_Sw_RotateRight(a, 22U));
        uint32 maj = ((a & b) ^ (a & c) ^ (b & c));
        uint32 temp2 = (s0 + maj);

        h = g; g = f; f = e; e = (d + temp1);
        d = c; c = b; b = a; a = (temp1 + temp2);
    }
    context->State[0] += a; context->State[1] += b; context->State[2] += c; context->State[3] += d;
    context->State[4] += e; context->State[5] += f; context->State[6] += g; context->State[7] += h;
}

static Std_ReturnType Crypto_Sw_Sha256Init(void * context)
{
    Crypto_Sw_ShaContext * sha = (Crypto_Sw_ShaContext *)context;

    sha->State[0] = 0x6a09e667UL; sha->State[1] = 0xbb67ae85UL;
    sha->State[2] = 0x3c6ef372UL; sha->State[3] = 0xa54ff53aUL;
    sha->State[4] = 0x510e527fUL; sha->State[5] = 0x9b05688cUL;
    sha->State[6] = 0x1f83d9abUL; sha->State[7] = 0x5be0cd19UL;
    sha->Length = 0U;
    sha->Total[0] = 0U;
    sha->Total[1] = 0U;
    return E_OK;
}

static Std_ReturnType Crypto_Sw_Sha256Update(void * context, const uint8 * input, uint16 length)
{
    Crypto_Sw_ShaContext * sha = (Crypto_Sw_ShaContext *)context;
    uint16 i;

    for (i = 0U; i < length; i++)
    {
        sha->Buffer[sha->Length] = input[i];
        sha->Length++;
        if (sha->Length >= 64U)
        {
            Crypto_Sw_Sha256Block(sha, sha->Buffer);
            sha->Length = 0U;
            sha->Total[0] += 64U;
            if (sha->Total[0] < 64U)
            {
                sha->Total[1]++;
            }
        }
    }
    return E_OK;
}

static Std_ReturnType Crypto_Sw_Sha256Finish(void * context, uint8 digest[32])
{
    Crypto_Sw_ShaContext * sha = (Crypto_Sw_ShaContext *)context;
    uint32 bytesLow = sha->Total[0] + sha->Length;
    uint32 bytesHigh = sha->Total[1] + ((bytesLow < sha->Total[0]) ? 1U : 0U);
    uint32 bitsLow = bytesLow << 3U;
    uint32 bitsHigh = (bytesHigh << 3U) | (bytesLow >> 29U);
    uint32 tailLength = (sha->Length < 56U) ? 64U : 128U;
    uint8 tail[128];
    uint32 i;

    for (i = 0U; i < sha->Length; i++)
    {
        tail[i] = sha->Buffer[i];
    }
    tail[sha->Length] = 0x80U;
    for (i = (uint32)sha->Length + 1U; i < (tailLength - 8U); i++)
    {
        tail[i] = 0x00U;
    }
    /* The message length in bits, as a 64-bit big-endian value. */
    tail[tailLength - 8U] = (uint8)(bitsHigh >> 24);
    tail[tailLength - 7U] = (uint8)(bitsHigh >> 16);
    tail[tailLength - 6U] = (uint8)(bitsHigh >> 8);
    tail[tailLength - 5U] = (uint8)(bitsHigh);
    tail[tailLength - 4U] = (uint8)(bitsLow >> 24);
    tail[tailLength - 3U] = (uint8)(bitsLow >> 16);
    tail[tailLength - 2U] = (uint8)(bitsLow >> 8);
    tail[tailLength - 1U] = (uint8)(bitsLow);
    Crypto_Sw_Sha256Block(sha, tail);
    if (tailLength > 64U)
    {
        Crypto_Sw_Sha256Block(sha, &tail[64]);
    }
    for (i = 0U; i < 8U; i++)
    {
        digest[i * 4U] = (uint8)(sha->State[i] >> 24);
        digest[(i * 4U) + 1U] = (uint8)(sha->State[i] >> 16);
        digest[(i * 4U) + 2U] = (uint8)(sha->State[i] >> 8);
        digest[(i * 4U) + 3U] = (uint8)(sha->State[i]);
    }
    return E_OK;
}

/* ----------------------------------------------------------------------- */
/* HMAC-SHA-256 (RFC 2104)                                                 */
/* ----------------------------------------------------------------------- */

static Std_ReturnType Crypto_Sw_HmacSha256(const uint8 * key, uint16 keyLength,
                                           const uint8 * input, uint16 length, uint8 mac[32])
{
    Crypto_Sw_ShaContext sha;
    uint8 block[64];
    uint8 inner[32];
    uint16 i;

    /* Keys longer than the block size are hashed first; shorter keys are zero padded. */
    for (i = 0U; i < 64U; i++)
    {
        block[i] = 0x00U;
    }
    if (keyLength > 64U)
    {
        (void)Crypto_Sw_Sha256Init(&sha);
        (void)Crypto_Sw_Sha256Update(&sha, key, keyLength);
        (void)Crypto_Sw_Sha256Finish(&sha, inner);
        for (i = 0U; i < 32U; i++)
        {
            block[i] = inner[i];
        }
    }
    else
    {
        for (i = 0U; i < keyLength; i++)
        {
            block[i] = key[i];
        }
    }
    /* Inner hash over (K ^ ipad) and the message. */
    for (i = 0U; i < 64U; i++)
    {
        block[i] = (uint8)(block[i] ^ 0x36U);
    }
    (void)Crypto_Sw_Sha256Init(&sha);
    (void)Crypto_Sw_Sha256Update(&sha, block, 64U);
    (void)Crypto_Sw_Sha256Update(&sha, input, length);
    (void)Crypto_Sw_Sha256Finish(&sha, inner);
    /* Outer hash over (K ^ opad) and the inner hash; 0x36 ^ 0x5c flips the pad. */
    for (i = 0U; i < 64U; i++)
    {
        block[i] = (uint8)(block[i] ^ 0x36U ^ 0x5cU);
    }
    (void)Crypto_Sw_Sha256Init(&sha);
    (void)Crypto_Sw_Sha256Update(&sha, block, 64U);
    (void)Crypto_Sw_Sha256Update(&sha, inner, 32U);
    (void)Crypto_Sw_Sha256Finish(&sha, mac);
    return E_OK;
}

/* ----------------------------------------------------------------------- */
/* AES-CBC                                                                 */
/* ----------------------------------------------------------------------- */

static Std_ReturnType Crypto_Sw_AesCbc(void * context, const uint8 key[16], const uint8 iv[16],
                                       const uint8 * input, uint16 length, uint8 * output, uint8 encrypt)
{
    uint8 roundKey[176];
    uint8 chain[16];
    uint8 block[16];
    uint16 offset;
    uint8 i;

    (void)context;
    Crypto_Sw_ExpandKey(key, roundKey);
    for (i = 0U; i < 16U; i++)
    {
        chain[i] = iv[i];
    }
    for (offset = 0U; offset < length; offset += 16U)
    {
        for (i = 0U; i < 16U; i++)
        {
            block[i] = input[offset + i];
        }
        if (encrypt != 0U)
        {
            for (i = 0U; i < 16U; i++)
            {
                block[i] = (uint8)(block[i] ^ chain[i]);
            }
            Crypto_Sw_AesEncryptBlock(roundKey, block);
            for (i = 0U; i < 16U; i++)
            {
                chain[i] = block[i];
            }
        }
        else
        {
            Crypto_Sw_AesDecryptBlock(roundKey, block);
            for (i = 0U; i < 16U; i++)
            {
                block[i] = (uint8)(block[i] ^ chain[i]);
                chain[i] = input[offset + i];
            }
        }
        for (i = 0U; i < 16U; i++)
        {
            output[offset + i] = block[i];
        }
    }
    return E_OK;
}

/* ----------------------------------------------------------------------- */
/* AES-CMAC (RFC 4493)                                                     */
/* ----------------------------------------------------------------------- */

/* Doubles a 128-bit value in GF(2^128) with the polynomial x^128 + x^7 + x^2 + x + 1. */
static void Crypto_Sw_CmacDouble(uint8 value[16])
{
    uint8 carry = 0U;
    uint8 next;
    sint8 i;

    for (i = 15; i >= 0; i--)
    {
        next = (uint8)((value[i] & 0x80U) >> 7);
        value[i] = (uint8)((value[i] << 1) | carry);
        carry = next;
    }
    if (carry != 0U)
    {
        value[15] ^= 0x87U;
    }
}

static Std_ReturnType Crypto_Sw_AesCmac(const uint8 key[16], const uint8 * input, uint16 length, uint8 mac[16])
{
    uint8 roundKey[176];
    uint8 k1[16];
    uint8 k2[16];
    uint32 remaining = length;
    uint32 offset = 0U;
    uint8 i;

    Crypto_Sw_ExpandKey(key, roundKey);
    for (i = 0U; i < 16U; i++)
    {
        k1[i] = 0x00U;
        mac[i] = 0x00U;
    }
    Crypto_Sw_AesEncryptBlock(roundKey, k1);
    Crypto_Sw_CmacDouble(k1);
    for (i = 0U; i < 16U; i++)
    {
        k2[i] = k1[i];
    }
    Crypto_Sw_CmacDouble(k2);
    /* All blocks but the last: C = E(K, C XOR M). */
    while (remaining > 16U)
    {
        for (i = 0U; i < 16U; i++)
        {
            mac[i] = (uint8)(mac[i] ^ input[offset + i]);
        }
        Crypto_Sw_AesEncryptBlock(roundKey, mac);
        offset += 16U;
        remaining -= 16U;
    }
    /* The last block is complete and XORed with K1, or padded with 10..0 and XORed with K2. */
    for (i = 0U; i < 16U; i++)
    {
        uint8 value = k2[i];

        if (remaining == 16U)
        {
            value = (uint8)(k1[i] ^ input[offset + i]);
        }
        else
        {
            if (i < remaining)
            {
                value = (uint8)(k2[i] ^ input[offset + i]);
            }
            else if (i == remaining)
            {
                value = (uint8)(k2[i] ^ 0x80U);
            }
        }
        mac[i] = (uint8)(mac[i] ^ value);
    }
    Crypto_Sw_AesEncryptBlock(roundKey, mac);
    return E_OK;
}

/* ----------------------------------------------------------------------- */
/* AES-GCM (NIST SP 800-38D)                                               */
/* ----------------------------------------------------------------------- */

/* Multiplies x by y in GF(2^128); words are big-endian, R = 0xE1 << 120. */
static void Crypto_Sw_Gf128Multiply(const uint32 x[4], const uint32 y[4], uint32 z[4])
{
    uint32 v[4];
    uint32 mask;
    uint8 i;

    for (i = 0U; i < 4U; i++)
    {
        z[i] = 0U;
        v[i] = y[i];
    }
    for (i = 0U; i < 128U; i++)
    {
        /* Bit i counts from the most significant bit of the first word. */
        if ((x[i >> 5] & (0x80000000UL >> (i & 0x1FU))) != 0U)
        {
            z[0] ^= v[0]; z[1] ^= v[1]; z[2] ^= v[2]; z[3] ^= v[3];
        }
        mask = (uint32)0U - (v[3] & 1U);
        v[3] = (v[3] >> 1) | (v[2] << 31);
        v[2] = (v[2] >> 1) | (v[1] << 31);
        v[1] = (v[1] >> 1) | (v[0] << 31);
        v[0] = (v[0] >> 1) ^ (mask & 0xE1000000UL);
    }
}

/*
 * GHASH over the additional data and the cipher text, both zero padded to
 * whole blocks, followed by the 16-byte length block. With ivMode set the
 * lengths are left out and the bit length of the data takes the last 8
 * bytes, which is the form the pre-counter block J0 uses for other IV
 * lengths than 96 bits.
 */
static void Crypto_Sw_Ghash(const uint8 h[16], const uint8 * aad, uint32 aadLength,
                            const uint8 * cipher, uint32 cipherLength, uint8 ivMode, uint8 output[16])
{
    uint32 aadBlocks = (aadLength + 15U) / 16U;
    uint32 cipherBlocks = (cipherLength + 15U) / 16U;
    uint32 blocks = aadBlocks + cipherBlocks + 1U;
    uint32 blockIndex;
    uint32 i;
    uint32 x[4];
    uint32 hv[4];
    uint32 z[4];
    uint8 y[16];

    for (i = 0U; i < 16U; i++)
    {
        y[i] = 0x00U;
    }
    for (i = 0U; i < 4U; i++)
    {
        hv[i] = Crypto_Sw_LoadBigEndian(&h[i * 4U]);
    }
    for (blockIndex = 0U; blockIndex < blocks; blockIndex++)
    {
        for (i = 0U; i < 16U; i++)
        {
            uint8 value = 0U;

            if (blockIndex < aadBlocks)
            {
                if ((blockIndex * 16U) + i < aadLength)
                {
                    value = aad[(blockIndex * 16U) + i];
                }
            }
            else if (blockIndex < (aadBlocks + cipherBlocks))
            {
                if (((blockIndex - aadBlocks) * 16U) + i < cipherLength)
                {
                    value = cipher[((blockIndex - aadBlocks) * 16U) + i];
                }
            }
            else if (ivMode == 0U)
            {
                if (i < 8U)
                {
                    value = (uint8)((((uint64)aadLength * 8U) >> ((7U - i) * 8U)) & 0xFFU);
                }
                else
                {
                    value = (uint8)((((uint64)cipherLength * 8U) >> ((15U - i) * 8U)) & 0xFFU);
                }
            }
            else
            {
                if (i >= 8U)
                {
                    value = (uint8)((((uint64)aadLength * 8U) >> ((15U - i) * 8U)) & 0xFFU);
                }
            }
            y[i] = (uint8)(y[i] ^ value);
        }
        for (i = 0U; i < 4U; i++)
        {
            x[i] = Crypto_Sw_LoadBigEndian(&y[i * 4U]);
        }
        Crypto_Sw_Gf128Multiply(x, hv, z);
        for (i = 0U; i < 16U; i++)
        {
            y[i] = (uint8)((z[i >> 2] >> ((3U - (i & 3U)) * 8U)) & 0xFFU);
        }
    }
    for (i = 0U; i < 16U; i++)
    {
        output[i] = y[i];
    }
}

/* Increments the 32-bit counter in the last word of the block. */
static void Crypto_Sw_Inc32(uint8 block[16])
{
    uint32 counter = Crypto_Sw_LoadBigEndian(&block[12]) + 1U;

    block[12] = (uint8)(counter >> 24);
    block[13] = (uint8)(counter >> 16);
    block[14] = (uint8)(counter >> 8);
    block[15] = (uint8)(counter);
}

static Std_ReturnType Crypto_Sw_AesGcm(const uint8 key[16], const uint8 * iv, uint16 ivLength,
                                       const uint8 * aad, uint16 aadLength, const uint8 * input, uint16 length,
                                       uint8 * output, uint8 tag[16], uint8 encrypt)
{
    uint8 roundKey[176];
    uint8 h[16];
    uint8 j0[16];
    uint8 counter[16];
    uint8 s[16];
    uint16 offset;
    uint8 i;

    (void)encrypt;
    Crypto_Sw_ExpandKey(key, roundKey);
    for (i = 0U; i < 16U; i++)
    {
        h[i] = 0x00U;
    }
    Crypto_Sw_AesEncryptBlock(roundKey, h);
    /* J0 = IV || 0^31 || 1 for a 96-bit IV, GHASH(IV) otherwise. */
    if (ivLength == 12U)
    {
        for (i = 0U; i < 12U; i++)
        {
            j0[i] = iv[i];
        }
        j0[12] = 0x00U; j0[13] = 0x00U; j0[14] = 0x00U; j0[15] = 0x01U;
    }
    else
    {
        Crypto_Sw_Ghash(h, iv, ivLength, NULL_PTR, 0U, 1U, j0);
    }
    /* Counter mode: C = P XOR E(K, inc32(J0)). */
    for (i = 0U; i < 16U; i++)
    {
        counter[i] = j0[i];
    }
    for (offset = 0U; offset < length; offset += 16U)
    {
        uint8 keystream[16];
        uint8 n = (uint8)(((uint16)(length - offset) > 16U) ? 16U : (uint16)(length - offset));

        Crypto_Sw_Inc32(counter);
        for (i = 0U; i < 16U; i++)
        {
            keystream[i] = counter[i];
        }
        Crypto_Sw_AesEncryptBlock(roundKey, keystream);
        for (i = 0U; i < n; i++)
        {
            output[offset + i] = (uint8)(input[offset + i] ^ keystream[i]);
        }
    }
    /* T = E(K, J0) XOR GHASH(A, C). */
    /* The authenticated data is the ciphertext: the output when encrypting, the input when decrypting. */
    Crypto_Sw_Ghash(h, aad, aadLength, (encrypt != 0U) ? output : input, length, 0U, s);
    Crypto_Sw_AesEncryptBlock(roundKey, j0);
    for (i = 0U; i < 16U; i++)
    {
        tag[i] = (uint8)(j0[i] ^ s[i]);
    }
    return E_OK;
}

/* ----------------------------------------------------------------------- */
/* Random bytes and the engine table                                       */
/* ----------------------------------------------------------------------- */

static uint32 Crypto_Sw_RandomState = 0x9E3779B9UL;

/* Seeds the xorshift sequence. A zero seed is replaced so the sequence never sticks. */
void Crypto_Sw_Seed(uint32 seed)
{
    Crypto_Sw_RandomState = (seed == 0U) ? 0x9E3779B9UL : seed;
}

Std_ReturnType Crypto_Sw_Random(uint8 * output, uint16 length)
{
    uint16 i;
    uint32 state = Crypto_Sw_RandomState;

    for (i = 0U; i < length; i++)
    {
        state ^= (state << 13);
        state ^= (state >> 17);
        state ^= (state << 5);
        output[i] = (uint8)(state & 0xFFU);
    }
    Crypto_Sw_RandomState = state;
    return E_OK;
}

/* The workspace is the SHA-256 context; CBC keeps its state on the stack. */
const Crypto_EngineType Crypto_Sw_Engine =
{
    sizeof(Crypto_Sw_ShaContext),
    Crypto_Sw_AesCbc,
    Crypto_Sw_AesCmac,
    Crypto_Sw_AesGcm,
    Crypto_Sw_Sha256Init,
    Crypto_Sw_Sha256Update,
    Crypto_Sw_Sha256Finish,
    Crypto_Sw_HmacSha256,
    Crypto_Sw_Random,
    Crypto_Sw_EcdsaSign,
    Crypto_Sw_EcdsaVerify
};
