/*
 * Minimal x86 SIMD intrinsic shim for Android/AArch64 builds of the Source SDK.
 *
 * The public SDK headers unconditionally use a few SSE types/intrinsics on
 * non-Xbox platforms (e.g. mathlib/vector4d.h's Vector4DAligned). On ARM the
 * compiler's own <xmmintrin.h> refuses to compile. Clang extended vectors give
 * us a layout-compatible 16-byte __m128 and the small set of operations the SDK
 * headers need; the actual math is scalar-equivalent and portable.
 */
#ifndef FRESHSTRIKE_ANDROID_XMMINTRIN_SHIM_H
#define FRESHSTRIKE_ANDROID_XMMINTRIN_SHIM_H

/* mathlib/vector.h keeps the __m64 accessors enabled outside _X360. */
typedef long long __m64;

#if defined(__clang__)
typedef float __m128 __attribute__((ext_vector_type(4)));

static inline __m128 _mm_set1_ps(float f)
{
    __m128 r = { f, f, f, f };
    return r;
}

static inline __m128 _mm_add_ps(__m128 a, __m128 b)
{
    return a + b;
}

static inline __m128 _mm_mul_ps(__m128 a, __m128 b)
{
    return a * b;
}

static inline __m128 _mm_loadu_ps(const float *p)
{
    __m128 r = { p[0], p[1], p[2], p[3] };
    return r;
}

static inline void _mm_storeu_ps(float *p, __m128 v)
{
    p[0] = v[0];
    p[1] = v[1];
    p[2] = v[2];
    p[3] = v[3];
}
#else
typedef struct { float f[4]; } __m128;
#endif

#endif
