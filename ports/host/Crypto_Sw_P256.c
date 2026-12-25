/**
 * @file Crypto_Sw_P256.c
 * @module Crypto_Sw
 * @brief Reference ECDSA over P-256 (secp256r1) for the host.
 * @description
 *   Big numbers are eight 32-bit words, word 0 the least significant.
 *   Multiplication runs in the Montgomery domain, once modulo the prime
 *   p of the field and once modulo the order n of the group; both domains
 *   have their own reduction constant and their own R^2. Points live in
 *   Jacobian coordinates while a scalar multiplication runs and are
 *   converted back to affine coordinates at the end with one inversion by
 *   Fermat's little theorem. Signing takes its nonce from the random
 *   generator of the engine: the reference engine is seeded, so a test
 *   reproduces its signatures, and a product port draws the nonce from
 *   the chip. A public point is checked against the curve equation before
 *   it is used. Nothing is allocated at run time.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#include "Std_Types.h"
#include "Crypto_Types.h"
#include "Crypto_Sw.h"

/* Words of one big number. */
#define P256_WORDS                   (8U)
/* Reduction constant -p^-1 mod 2^32 of the prime. */
#define P256_N0_P                   (0x00000001UL)
/* Reduction constant -n^-1 mod 2^32 of the order. */
#define P256_N0_N                   (0xEE00BC4FUL)
/* Signing attempts with a fresh nonce before the service reports a failure. */
#define P256_SIGN_ATTEMPTS          (8U)

/* The prime of the field, big-endian bytes. */
static const uint8 P256_P_Bytes[32] =
{
    0xFFU, 0xFFU, 0xFFU, 0xFFU, 0x00U, 0x00U, 0x00U, 0x01U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U,
    0x00U, 0x00U, 0x00U, 0x00U, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU
};
/* R^2 modulo the prime, for the step into the Montgomery domain. */
static const uint8 P256_R2_P_Bytes[32] =
{
    0x00U, 0x00U, 0x00U, 0x04U, 0xFFU, 0xFFU, 0xFFU, 0xFDU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFEU,
    0xFFU, 0xFFU, 0xFFU, 0xFBU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x03U
};
/* The order of the group, big-endian bytes. */
static const uint8 P256_N_Bytes[32] =
{
    0xFFU, 0xFFU, 0xFFU, 0xFFU, 0x00U, 0x00U, 0x00U, 0x00U, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU,
    0xBCU, 0xE6U, 0xFAU, 0xADU, 0xA7U, 0x17U, 0x9EU, 0x84U, 0xF3U, 0xB9U, 0xCAU, 0xC2U, 0xFCU, 0x63U, 0x25U, 0x51U
};
/* R^2 modulo the order. */
static const uint8 P256_R2_N_Bytes[32] =
{
    0x66U, 0xE1U, 0x2DU, 0x94U, 0xF3U, 0xD9U, 0x56U, 0x20U, 0x28U, 0x45U, 0xB2U, 0x39U, 0x2BU, 0x6BU, 0xECU, 0x59U,
    0x46U, 0x99U, 0x79U, 0x9CU, 0x49U, 0xBDU, 0x6FU, 0xA6U, 0x83U, 0x24U, 0x4CU, 0x95U, 0xBEU, 0x79U, 0xEEU, 0xA2U
};
/* The coefficient b of the curve, big-endian bytes. */
static const uint8 P256_B_Bytes[32] =
{
    0x5AU, 0xC6U, 0x35U, 0xD8U, 0xAAU, 0x3AU, 0x93U, 0xE7U, 0xB3U, 0xEBU, 0xBDU, 0x55U, 0x76U, 0x98U, 0x86U, 0xBCU,
    0x65U, 0x1DU, 0x06U, 0xB0U, 0xCCU, 0x53U, 0xB0U, 0xF6U, 0x3BU, 0xCEU, 0x3CU, 0x3EU, 0x27U, 0xD2U, 0x60U, 0x4BU
};
/* The base point, big-endian bytes. */
static const uint8 P256_GX_Bytes[32] =
{
    0x6BU, 0x17U, 0xD1U, 0xF2U, 0xE1U, 0x2CU, 0x42U, 0x47U, 0xF8U, 0xBCU, 0xE6U, 0xE5U, 0x63U, 0xA4U, 0x40U, 0xF2U,
    0x77U, 0x03U, 0x7DU, 0x81U, 0x2DU, 0xEBU, 0x33U, 0xA0U, 0xF4U, 0xA1U, 0x39U, 0x45U, 0xD8U, 0x98U, 0xC2U, 0x96U
};
static const uint8 P256_GY_Bytes[32] =
{
    0x4FU, 0xE3U, 0x42U, 0xE2U, 0xFEU, 0x1AU, 0x7FU, 0x9BU, 0x8EU, 0xE7U, 0xEBU, 0x4AU, 0x7CU, 0x0FU, 0x9EU, 0x16U,
    0x2BU, 0xCEU, 0x33U, 0x57U, 0x6BU, 0x31U, 0x5EU, 0xCEU, 0xCBU, 0xB6U, 0x40U, 0x68U, 0x37U, 0xBFU, 0x51U, 0xF5U
};

/* Curve constants in word form, loaded once. */
static uint32 P256_P[P256_WORDS];
static uint32 P256_PMinusTwo[P256_WORDS];
static uint32 P256_N[P256_WORDS];
static uint32 P256_NMinusTwo[P256_WORDS];
static uint32 P256_B[P256_WORDS];       /* In the Montgomery domain. */
static uint32 P256_GX[P256_WORDS];      /* In the Montgomery domain. */
static uint32 P256_GY[P256_WORDS];      /* In the Montgomery domain. */
static uint8 P256_Ready;

/**
 * @brief A point in Jacobian coordinates; Z = 0 marks the point at infinity.
 * @description The coordinates are in the Montgomery domain modulo p.
 */
typedef struct
{
    uint32 X[P256_WORDS];
    uint32 Y[P256_WORDS];
    uint32 Z[P256_WORDS];
} P256_Point;

/**
 * @brief Read 32 big-endian bytes as eight words.
 */
static void P256_Load(const uint8 bytes[32], uint32 out[P256_WORDS])
{
    uint8 i;

    for (i = 0U; i < P256_WORDS; i++)
    {
        const uint8 * p = &bytes[(uint16)((P256_WORDS - 1U - i) * 4U)];

        out[i] = ((((uint32)p[0]) << 24) | (((uint32)p[1]) << 16) | (((uint32)p[2]) << 8) | ((uint32)p[3]));
    }
}

/**
 * @brief Write eight words as 32 big-endian bytes.
 */
static void P256_Store(const uint32 in[P256_WORDS], uint8 bytes[32])
{
    uint8 i;

    for (i = 0U; i < P256_WORDS; i++)
    {
        uint8 * p = &bytes[(uint16)((P256_WORDS - 1U - i) * 4U)];

        p[0] = (uint8)(in[i] >> 24);
        p[1] = (uint8)(in[i] >> 16);
        p[2] = (uint8)(in[i] >> 8);
        p[3] = (uint8)(in[i]);
    }
}

/**
 * @brief Copy eight words.
 */
static void P256_Copy(const uint32 in[P256_WORDS], uint32 out[P256_WORDS])
{
    uint8 i;

    for (i = 0U; i < P256_WORDS; i++)
    {
        out[i] = in[i];
    }
}

/**
 * @brief Return 1 when a is not smaller than b.
 */
static uint8 P256_Ge(const uint32 a[P256_WORDS], const uint32 b[P256_WORDS])
{
    sint8 i;

    for (i = (sint8)(P256_WORDS - 1U); i >= 0; i--)
    {
        if (a[i] != b[i])
        {
            return (uint8)((a[i] > b[i]) ? 1U : 0U);
        }
    }
    return 1U;
}

/**
 * @brief Return 1 when a equals b.
 */
static uint8 P256_Equal(const uint32 a[P256_WORDS], const uint32 b[P256_WORDS])
{
    uint32 or = 0U;
    uint8 i;

    for (i = 0U; i < P256_WORDS; i++)
    {
        or |= (a[i] ^ b[i]);
    }
    return (uint8)((or == 0U) ? 1U : 0U);
}

/**
 * @brief Return 1 when every word is 0.
 */
static uint8 P256_IsZero(const uint32 a[P256_WORDS])
{
    uint32 zero[P256_WORDS] = {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};

    return P256_Equal(a, zero);
}

/**
 * @brief Subtract m from r once; r - m does not underflow.
 */
static void P256_ReduceOnce(uint32 r[P256_WORDS], const uint32 m[P256_WORDS])
{
    uint32 borrow = 0U;
    uint8 i;

    for (i = 0U; i < P256_WORDS; i++)
    {
        uint64 diff = ((uint64)r[i]) - m[i] - borrow;

        r[i] = (uint32)diff;
        borrow = (uint32)((diff >> 32) & 1U);
    }
}

/**
 * @brief Compute a + b (mod m); a and b are already reduced.
 */
static void P256_Add(const uint32 a[P256_WORDS], const uint32 b[P256_WORDS], const uint32 m[P256_WORDS],
                     uint32 r[P256_WORDS])
{
    uint64 sum;
    uint32 carry = 0U;
    uint8 i;

    for (i = 0U; i < P256_WORDS; i++)
    {
        sum = ((uint64)a[i]) + b[i] + carry;
        r[i] = (uint32)sum;
        carry = (uint32)(sum >> 32);
    }
    if (carry != 0U)
    {
        /* The sum is 2^256 + r, which is congruent to r + (2^256 - m) modulo m. */
        uint32 addend = 1U;

        for (i = 0U; i < P256_WORDS; i++)
        {
            sum = ((uint64)r[i]) + ((uint32)(~m[i])) + addend;
            r[i] = (uint32)sum;
            addend = (uint32)(sum >> 32);
        }
    }
    if (P256_Ge(r, m) != 0U)
    {
        P256_ReduceOnce(r, m);
    }
}

/**
 * @brief Compute a - b (mod m); a and b are already reduced.
 */
static void P256_Sub(const uint32 a[P256_WORDS], const uint32 b[P256_WORDS], const uint32 m[P256_WORDS],
                     uint32 r[P256_WORDS])
{
    uint32 borrow = 0U;
    uint8 i;

    for (i = 0U; i < P256_WORDS; i++)
    {
        uint64 diff = ((uint64)a[i]) - b[i] - borrow;

        r[i] = (uint32)diff;
        borrow = (uint32)((diff >> 32) & 1U);
    }
    if (borrow != 0U)
    {
        uint32 carry = 0U;

        for (i = 0U; i < P256_WORDS; i++)
        {
            uint64 sum = ((uint64)r[i]) + m[i] + carry;

            r[i] = (uint32)sum;
            carry = (uint32)(sum >> 32);
        }
    }
    else
    {
        /* Already reduced. */
    }
}

/**
 * @brief Montgomery multiplication: r = a * b * R^-1 (mod m).
 * @description n0 is -m^-1 mod 2^32. a and b are below m; r is below m.
 */
static void P256_MontMul(const uint32 a[P256_WORDS], const uint32 b[P256_WORDS], const uint32 m[P256_WORDS],
                         uint32 n0, uint32 r[P256_WORDS])
{
    /* Two extra words hold the carry of the additions. */
    uint32 t[P256_WORDS + 2U];
    uint8 i;
    uint8 j;

    for (i = 0U; i < (P256_WORDS + 2U); i++)
    {
        t[i] = 0U;
    }
    for (i = 0U; i < P256_WORDS; i++)
    {
        uint64 sum;
        uint32 carry = 0U;
        uint32 multiple;

        /* t = t + a[i] * b. */
        for (j = 0U; j < P256_WORDS; j++)
        {
            sum = ((uint64)t[j]) + (((uint64)a[i]) * b[j]) + carry;
            t[j] = (uint32)sum;
            carry = (uint32)(sum >> 32);
        }
        sum = ((uint64)t[P256_WORDS]) + carry;
        t[P256_WORDS] = (uint32)sum;
        t[P256_WORDS + 1U] += (uint32)(sum >> 32);
        /* t = (t + multiple * m) / 2^32; multiple clears the low word before the shift. */
        multiple = t[0] * n0;
        carry = 0U;
        for (j = 0U; j < P256_WORDS; j++)
        {
            sum = ((uint64)t[j]) + (((uint64)multiple) * m[j]) + carry;
            t[j] = (uint32)sum;
            carry = (uint32)(sum >> 32);
        }
        sum = ((uint64)t[P256_WORDS]) + carry;
        t[P256_WORDS] = (uint32)sum;
        t[P256_WORDS + 1U] += (uint32)(sum >> 32);
        for (j = 0U; j <= P256_WORDS; j++)
        {
            t[j] = t[j + 1U];
        }
        t[P256_WORDS + 1U] = 0U;
    }
    P256_Copy(t, r);
    if ((t[P256_WORDS] != 0U) || (P256_Ge(t, m) != 0U))
    {
        P256_ReduceOnce(r, m);
    }
    else
    {
        /* Already reduced. */
    }
}

/**
 * @brief Convert a number into the Montgomery domain.
 */
static void P256_ToMont(const uint32 a[P256_WORDS], const uint32 m[P256_WORDS], uint32 n0,
                        const uint8 r2[32], uint32 r[P256_WORDS])
{
    uint32 r2Words[P256_WORDS];

    P256_Load(r2, r2Words);
    P256_MontMul(a, r2Words, m, n0, r);
}

/**
 * @brief Convert a number out of the Montgomery domain.
 */
static void P256_FromMont(const uint32 a[P256_WORDS], const uint32 m[P256_WORDS], uint32 n0,
                          uint32 r[P256_WORDS])
{
    uint32 one[P256_WORDS] = {1U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};

    P256_MontMul(a, one, m, n0, r);
}

/**
 * @brief Compute a * b (mod m) on reduced numbers.
 */
static void P256_MulMod(const uint32 a[P256_WORDS], const uint32 b[P256_WORDS], const uint32 m[P256_WORDS],
                        uint32 n0, const uint8 r2[32], uint32 r[P256_WORDS])
{
    uint32 am[P256_WORDS];
    uint32 bm[P256_WORDS];

    P256_ToMont(a, m, n0, r2, am);
    P256_ToMont(b, m, n0, r2, bm);
    P256_MontMul(am, bm, m, n0, am);
    P256_FromMont(am, m, n0, r);
}

/**
 * @brief Compute base^exponent (mod m) on reduced numbers.
 */
static void P256_ExpMod(const uint32 base[P256_WORDS], const uint32 exponent[P256_WORDS],
                        const uint32 m[P256_WORDS], uint32 n0, const uint8 r2[32], uint32 r[P256_WORDS])
{
    uint32 result[P256_WORDS];
    uint32 montBase[P256_WORDS];
    uint8 started = 0U;
    sint16 bit;

    P256_ToMont(base, m, n0, r2, montBase);
    for (bit = (sint16)((P256_WORDS * 32U) - 1); bit >= 0; bit--)
    {
        if (started != 0U)
        {
            P256_MontMul(result, result, m, n0, result);
        }
        if (((exponent[(uint8)(bit >> 5)] >> ((uint32)bit & 0x1FU)) & 1U) != 0U)
        {
            if (started != 0U)
            {
                P256_MontMul(result, montBase, m, n0, result);
            }
            else
            {
                P256_Copy(montBase, result);
                started = 1U;
            }
        }
    }
    P256_FromMont(result, m, n0, r);
}

/**
 * @brief Load the curve constants and their Montgomery forms once.
 */
static void P256_Setup(void)
{
    if (P256_Ready == 0U)
    {
        uint32 two[P256_WORDS] = {2U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};

        P256_Load(P256_P_Bytes, P256_P);
        P256_Load(P256_N_Bytes, P256_N);
        P256_Sub(P256_P, two, P256_P, P256_PMinusTwo);
        P256_Sub(P256_N, two, P256_N, P256_NMinusTwo);
        P256_Load(P256_B_Bytes, P256_B);
        P256_ToMont(P256_B, P256_P, P256_N0_P, P256_R2_P_Bytes, P256_B);
        P256_Load(P256_GX_Bytes, P256_GX);
        P256_ToMont(P256_GX, P256_P, P256_N0_P, P256_R2_P_Bytes, P256_GX);
        P256_Load(P256_GY_Bytes, P256_GY);
        P256_ToMont(P256_GY, P256_P, P256_N0_P, P256_R2_P_Bytes, P256_GY);
        P256_Ready = 1U;
    }
}

/**
 * @brief Doubles a Jacobian point in place.
 * @description Uses a = -3: 3x^2 + a z^4 = 3 (x - z^2) (x + z^2).
 */
static void P256_Double(P256_Point * point)
{
    uint32 yy[P256_WORDS];
    uint32 zz[P256_WORDS];
    uint32 s[P256_WORDS];
    uint32 m[P256_WORDS];
    uint32 t[P256_WORDS];
    uint32 x3[P256_WORDS];

    if ((P256_IsZero(point->Y) != 0U) || (P256_IsZero(point->Z) != 0U))
    {
        uint32 zero[P256_WORDS] = {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};

        P256_Copy(zero, point->X);
        P256_Copy(zero, point->Y);
        P256_Copy(zero, point->Z);
        return;
    }
    P256_MontMul(point->Y, point->Y, P256_P, P256_N0_P, yy);
    P256_MontMul(point->Z, point->Z, P256_P, P256_N0_P, zz);
    P256_MontMul(point->X, yy, P256_P, P256_N0_P, s);
    P256_Add(s, s, P256_P, s);
    P256_Add(s, s, P256_P, s);
    P256_Sub(point->X, zz, P256_P, m);
    P256_Add(point->X, zz, P256_P, t);
    P256_MontMul(m, t, P256_P, P256_N0_P, m);
    P256_Copy(m, t);
    P256_Add(m, m, P256_P, m);
    P256_Add(m, t, P256_P, m);
    P256_MontMul(m, m, P256_P, P256_N0_P, x3);
    P256_Add(s, s, P256_P, t);
    P256_Sub(x3, t, P256_P, x3);
    /* Y3 = M (S - X3) - 8 YY^2; Z3 = 2 Y1 Z1 is written before Y1 goes away. */
    P256_Sub(s, x3, P256_P, t);
    P256_MontMul(m, t, P256_P, P256_N0_P, t);
    P256_MontMul(yy, yy, P256_P, P256_N0_P, yy);
    P256_Add(yy, yy, P256_P, yy);
    P256_Add(yy, yy, P256_P, yy);
    P256_Add(yy, yy, P256_P, yy);
    P256_Sub(t, yy, P256_P, yy);
    P256_MontMul(point->Y, point->Z, P256_P, P256_N0_P, zz);
    P256_Add(zz, zz, P256_P, point->Z);
    P256_Copy(yy, point->Y);
    P256_Copy(x3, point->X);
}

/**
 * @brief Add an affine point to a Jacobian point: point = point + affine.
 * @description affine is infinity when Infinity is not 0.
 */
static void P256_AddAffine(P256_Point * point, const uint32 ax[P256_WORDS], const uint32 ay[P256_WORDS],
                           uint8 infinity)
{
    uint32 z1z1[P256_WORDS];
    uint32 u2[P256_WORDS];
    uint32 s2[P256_WORDS];
    uint32 h[P256_WORDS];
    uint32 hh[P256_WORDS];
    uint32 i[P256_WORDS];
    uint32 j[P256_WORDS];
    uint32 r[P256_WORDS];
    uint32 v[P256_WORDS];
    uint32 t[P256_WORDS];
    uint32 x3[P256_WORDS];

    if (infinity != 0U)
    {
        return;
    }
    if (P256_IsZero(point->Z) != 0U)
    {
        uint32 one[P256_WORDS] = {1U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};

        /* The one of the Montgomery domain is R modulo p, not 1. */
        P256_Copy(ax, point->X);
        P256_Copy(ay, point->Y);
        P256_ToMont(one, P256_P, P256_N0_P, P256_R2_P_Bytes, point->Z);
        return;
    }
    P256_MontMul(point->Z, point->Z, P256_P, P256_N0_P, z1z1);
    P256_MontMul(ax, z1z1, P256_P, P256_N0_P, u2);
    P256_MontMul(z1z1, point->Z, P256_P, P256_N0_P, t);
    P256_MontMul(ay, t, P256_P, P256_N0_P, s2);
    P256_Sub(u2, point->X, P256_P, h);
    P256_MontMul(h, h, P256_P, P256_N0_P, hh);
    if (P256_IsZero(h) != 0U)
    {
        uint32 zero[P256_WORDS] = {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};

        if (P256_Equal(s2, point->Y) != 0U)
        {
            P256_Double(point);
        }
        else
        {
            /* The inverse of the point: the sum is the point at infinity. */
            P256_Copy(zero, point->X);
            P256_Copy(zero, point->Y);
            P256_Copy(zero, point->Z);
        }
        return;
    }
    P256_Sub(s2, point->Y, P256_P, r);
    P256_Add(r, r, P256_P, r);
    P256_Add(hh, hh, P256_P, i);
    P256_Add(i, i, P256_P, i);
    P256_MontMul(h, i, P256_P, P256_N0_P, j);
    P256_MontMul(point->X, i, P256_P, P256_N0_P, v);
    P256_MontMul(r, r, P256_P, P256_N0_P, x3);
    P256_Sub(x3, j, P256_P, x3);
    P256_Add(v, v, P256_P, t);
    P256_Sub(x3, t, P256_P, x3);
    /* Y3 = r (V - X3) - 2 Y1 J */
    P256_Sub(v, x3, P256_P, t);
    P256_MontMul(r, t, P256_P, P256_N0_P, t);
    P256_MontMul(point->Y, j, P256_P, P256_N0_P, v);
    P256_Add(v, v, P256_P, v);
    P256_Sub(t, v, P256_P, t);
    /* Z3 = (Z1 + H)^2 - Z1Z1 - HH */
    P256_Add(point->Z, h, P256_P, point->Z);
    P256_MontMul(point->Z, point->Z, P256_P, P256_N0_P, point->Z);
    P256_Sub(point->Z, z1z1, P256_P, point->Z);
    P256_Sub(point->Z, hh, P256_P, point->Z);
    P256_Copy(x3, point->X);
    P256_Copy(t, point->Y);
}

/**
 * @brief Compute scalar * affine and return the result in Jacobian coordinates.
 */
static void P256_Multiply(const uint32 scalar[P256_WORDS], const uint32 ax[P256_WORDS], const uint32 ay[P256_WORDS],
                          P256_Point * result)
{
    uint8 k;
    sint16 bit;

    for (k = 0U; k < P256_WORDS; k++)
    {
        result->X[k] = 0U;
        result->Y[k] = 0U;
        result->Z[k] = 0U;
    }
    for (bit = (sint16)((P256_WORDS * 32U) - 1); bit >= 0; bit--)
    {
        P256_Double(result);
        if (((scalar[(uint8)(bit >> 5)] >> ((uint32)bit & 0x1FU)) & 1U) != 0U)
        {
            P256_AddAffine(result, ax, ay, 0U);
        }
    }
}

/**
 * @brief Convert a Jacobian point to affine coordinates.
 * @return 1 when the point is at infinity, 0 otherwise; x and y are written in normal form.
 */
static uint8 P256_ToAffine(const P256_Point * point, uint32 x[P256_WORDS], uint32 y[P256_WORDS])
{
    uint32 zInv[P256_WORDS];
    uint32 zInv2[P256_WORDS];
    uint32 zInv3[P256_WORDS];
    uint32 zm[P256_WORDS];

    if (P256_IsZero(point->Z) != 0U)
    {
        return 1U;
    }
    P256_FromMont(point->Z, P256_P, P256_N0_P, zInv);
    P256_ExpMod(zInv, P256_PMinusTwo, P256_P, P256_N0_P, P256_R2_P_Bytes, zInv);
    P256_ToMont(zInv, P256_P, P256_N0_P, P256_R2_P_Bytes, zm);
    P256_MontMul(zm, zm, P256_P, P256_N0_P, zInv2);
    P256_MontMul(point->X, zInv2, P256_P, P256_N0_P, zInv3);
    P256_FromMont(zInv3, P256_P, P256_N0_P, x);
    P256_MontMul(zInv2, zm, P256_P, P256_N0_P, zInv2);
    P256_MontMul(point->Y, zInv2, P256_P, P256_N0_P, zInv2);
    P256_FromMont(zInv2, P256_P, P256_N0_P, y);
    return 0U;
}

/**
 * @brief Return 1 when the affine Montgomery point lies on the curve.
 */
static uint8 P256_OnCurve(const uint32 xm[P256_WORDS], const uint32 ym[P256_WORDS])
{
    uint32 left[P256_WORDS];
    uint32 right[P256_WORDS];
    uint32 t[P256_WORDS];

    P256_MontMul(ym, ym, P256_P, P256_N0_P, left);
    P256_MontMul(xm, xm, P256_P, P256_N0_P, right);
    P256_MontMul(right, xm, P256_P, P256_N0_P, right);
    P256_Add(xm, xm, P256_P, t);
    P256_Add(t, xm, P256_P, t);
    P256_Sub(right, t, P256_P, right);
    P256_Add(right, P256_B, P256_P, right);
    return P256_Equal(left, right);
}

/**
 * @brief Reduce a digest to a scalar below the order.
 */
static void P256_DigestToScalar(const uint8 digest[32], uint32 e[P256_WORDS])
{
    P256_Load(digest, e);
    if (P256_Ge(e, P256_N) != 0U)
    {
        P256_ReduceOnce(e, P256_N);
    }
}

/**
 * @brief Reference signing with ECDSA over P-256.
 */
Std_ReturnType Crypto_Sw_EcdsaSign(const uint8 key[32], const uint8 digest[32], uint8 signature[64])
{
    uint32 d[P256_WORDS];
    uint32 e[P256_WORDS];
    uint32 k[P256_WORDS];
    uint32 r[P256_WORDS];
    uint32 s[P256_WORDS];
    uint32 t[P256_WORDS];
    uint8 nonce[32];
    uint8 attempt;
    uint8 done = 0U;

    P256_Setup();
    P256_Load(key, d);
    if ((P256_IsZero(d) != 0U) || (P256_Ge(d, P256_N) != 0U))
    {
        return E_NOT_OK;
    }
    P256_DigestToScalar(digest, e);
    for (attempt = 0U; (attempt < P256_SIGN_ATTEMPTS) && (done == 0U); attempt++)
    {
        P256_Point point;

        if (Crypto_Sw_Random(nonce, 32U) != E_OK)
        {
            return E_NOT_OK;
        }
        P256_Load(nonce, k);
        if ((P256_IsZero(k) != 0U) || (P256_Ge(k, P256_N) != 0U))
        {
            continue;
        }
        P256_Multiply(k, P256_GX, P256_GY, &point);
        if (P256_ToAffine(&point, r, t) != 0U)
        {
            continue;
        }
        if (P256_Ge(r, P256_N) != 0U)
        {
            P256_ReduceOnce(r, P256_N);
        }
        if (P256_IsZero(r) != 0U)
        {
            continue;
        }
        /* s = k^-1 (e + r d) mod n */
        P256_MulMod(r, d, P256_N, P256_N0_N, P256_R2_N_Bytes, t);
        P256_Add(t, e, P256_N, t);
        P256_ExpMod(k, P256_NMinusTwo, P256_N, P256_N0_N, P256_R2_N_Bytes, k);
        P256_MulMod(k, t, P256_N, P256_N0_N, P256_R2_N_Bytes, s);
        if (P256_IsZero(s) != 0U)
        {
            continue;
        }
        P256_Store(r, &signature[0]);
        P256_Store(s, &signature[32]);
        done = 1U;
    }
    return (done != 0U) ? E_OK : E_NOT_OK;
}

/**
 * @brief Reference verification with ECDSA over P-256.
 */
Std_ReturnType Crypto_Sw_EcdsaVerify(const uint8 key[64], const uint8 digest[32], const uint8 signature[64])
{
    uint32 qx[P256_WORDS];
    uint32 qy[P256_WORDS];
    uint32 qxm[P256_WORDS];
    uint32 qym[P256_WORDS];
    uint32 r[P256_WORDS];
    uint32 s[P256_WORDS];
    uint32 e[P256_WORDS];
    uint32 w[P256_WORDS];
    uint32 u1[P256_WORDS];
    uint32 u2[P256_WORDS];
    uint32 x[P256_WORDS];
    uint32 y[P256_WORDS];
    P256_Point point;
    P256_Point other;

    P256_Setup();
    P256_Load(&signature[0], r);
    P256_Load(&signature[32], s);
    if ((P256_IsZero(r) != 0U) || (P256_Ge(r, P256_N) != 0U) || (P256_IsZero(s) != 0U) || (P256_Ge(s, P256_N) != 0U))
    {
        return E_NOT_OK;
    }
    P256_Load(&key[0], qx);
    P256_Load(&key[32], qy);
    if ((P256_Ge(qx, P256_P) != 0U) || (P256_Ge(qy, P256_P) != 0U))
    {
        return E_NOT_OK;
    }
    P256_ToMont(qx, P256_P, P256_N0_P, P256_R2_P_Bytes, qxm);
    P256_ToMont(qy, P256_P, P256_N0_P, P256_R2_P_Bytes, qym);
    if (P256_OnCurve(qxm, qym) == 0U)
    {
        return E_NOT_OK;
    }
    P256_DigestToScalar(digest, e);
    P256_ExpMod(s, P256_NMinusTwo, P256_N, P256_N0_N, P256_R2_N_Bytes, w);
    P256_MulMod(e, w, P256_N, P256_N0_N, P256_R2_N_Bytes, u1);
    P256_MulMod(r, w, P256_N, P256_N0_N, P256_R2_N_Bytes, u2);
    /* The second factor is a multiple of the public point; bring it to affine form for the mixed addition. */
    P256_Multiply(u2, qxm, qym, &other);
    if (P256_ToAffine(&other, x, y) == 0U)
    {
        P256_ToMont(x, P256_P, P256_N0_P, P256_R2_P_Bytes, x);
        P256_ToMont(y, P256_P, P256_N0_P, P256_R2_P_Bytes, y);
        P256_Multiply(u1, P256_GX, P256_GY, &point);
        P256_AddAffine(&point, x, y, 0U);
    }
    else
    {
        P256_Multiply(u1, P256_GX, P256_GY, &point);
    }
    if (P256_ToAffine(&point, x, y) != 0U)
    {
        return E_NOT_OK;
    }
    if (P256_Ge(x, P256_N) != 0U)
    {
        P256_ReduceOnce(x, P256_N);
    }
    return (P256_Equal(x, r) != 0U) ? E_OK : E_NOT_OK;
}
