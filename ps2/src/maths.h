// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// 4x4 matrices, vectors on the left: v' = v x M, translation in the last row.
#pragma once
#include <math.h>
#include <tamtypes.h>

typedef float Vec4[4] __attribute__((aligned(16)));
typedef float Mat4[4][4] __attribute__((aligned(16)));

// r = a x b, computed by VU0 (r may be a or b). Taken from matrix_multiply in the PS2SDK's libmath3d, modified:
// (c) 2005 Naomi Peori <naomi@peori.ca>, Licenced under Academic Free License version 2.0 (licenses/AFL-2.0.txt)
static inline void mat_mul(Mat4 r, const Mat4 a, const Mat4 b)
{
    __asm__ volatile(
        "lqc2 $vf5, 0x00(%2)\n"
        "lqc2 $vf6, 0x10(%2)\n"
        "lqc2 $vf7, 0x20(%2)\n"
        "lqc2 $vf8, 0x30(%2)\n"
        "lqc2 $vf1, 0x00(%1)\n"
        "lqc2 $vf2, 0x10(%1)\n"
        "lqc2 $vf3, 0x20(%1)\n"
        "lqc2 $vf4, 0x30(%1)\n"
        "vmulax.xyzw  $ACC, $vf5, $vf1x\n"
        "vmadday.xyzw $ACC, $vf6, $vf1y\n"
        "vmaddaz.xyzw $ACC, $vf7, $vf1z\n"
        "vmaddw.xyzw  $vf1, $vf8, $vf1w\n"
        "vmulax.xyzw  $ACC, $vf5, $vf2x\n"
        "vmadday.xyzw $ACC, $vf6, $vf2y\n"
        "vmaddaz.xyzw $ACC, $vf7, $vf2z\n"
        "vmaddw.xyzw  $vf2, $vf8, $vf2w\n"
        "vmulax.xyzw  $ACC, $vf5, $vf3x\n"
        "vmadday.xyzw $ACC, $vf6, $vf3y\n"
        "vmaddaz.xyzw $ACC, $vf7, $vf3z\n"
        "vmaddw.xyzw  $vf3, $vf8, $vf3w\n"
        "vmulax.xyzw  $ACC, $vf5, $vf4x\n"
        "vmadday.xyzw $ACC, $vf6, $vf4y\n"
        "vmaddaz.xyzw $ACC, $vf7, $vf4z\n"
        "vmaddw.xyzw  $vf4, $vf8, $vf4w\n"
        "sqc2 $vf1, 0x00(%0)\n"
        "sqc2 $vf2, 0x10(%0)\n"
        "sqc2 $vf3, 0x20(%0)\n"
        "sqc2 $vf4, 0x30(%0)\n"
        : : "r"(r), "r"(a), "r"(b) : "memory");
}

static inline void mat_identite(Mat4 m)
{
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            m[i][j] = i == j;
}

// Alchemy quaternion (x, y, z, w): opposite sign to the usual convention
static inline void mat_quat(Mat4 m, float x, float y, float z, float w)
{
    m[0][0] = 1 - 2 * (y * y + z * z); m[0][1] = 2 * (x * y - z * w);     m[0][2] = 2 * (x * z + y * w);     m[0][3] = 0;
    m[1][0] = 2 * (x * y + z * w);     m[1][1] = 1 - 2 * (x * x + z * z); m[1][2] = 2 * (y * z - x * w);     m[1][3] = 0;
    m[2][0] = 2 * (x * z - y * w);     m[2][1] = 2 * (y * z + x * w);     m[2][2] = 1 - 2 * (x * x + y * y); m[2][3] = 0;
}

static inline float scal(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static inline void croix(float *r, const float *a, const float *b)
{
    float x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0];
    r[0] = x; r[1] = y; r[2] = z;
}

static inline void normer(float *v)
{
    float n = sqrtf(scal(v, v));
    if (n > 1e-9f)
        v[0] /= n, v[1] /= n, v[2] /= n;
}
