/* date = December 17th 2026 6:26 am */
#ifndef SIMD_H
#define SIMD_H

#include "defines.h"

#if defined(_M_X64) || defined(__x86_64__) || defined(_M_IX86) || defined(__i386__)
#define ENGINE_SIMD_SSE2 1

#include <emmintrin.h>

typedef __m128 f32x4;

inline f32x4 F32x4Set1(real32 V)          { return _mm_set1_ps(V); }
inline f32x4 F32x4Load(const real32* Ptr) { return _mm_load_ps(Ptr); }   // NOTE: 16-byte aligned
inline void  F32x4Store(real32* Ptr, f32x4 V) { _mm_store_ps(Ptr, V); }  // NOTE: 16-byte aligned

inline f32x4 F32x4Add(f32x4 A, f32x4 B)   { return _mm_add_ps(A, B); }
inline f32x4 F32x4Sub(f32x4 A, f32x4 B)   { return _mm_sub_ps(A, B); }
inline f32x4 F32x4Mul(f32x4 A, f32x4 B)   { return _mm_mul_ps(A, B); }

inline real32 F32x4MinHorizontal(f32x4 V)
{
	V = _mm_min_ps(V, _mm_shuffle_ps(V, V, _MM_SHUFFLE(2, 3, 0, 1)));
	V = _mm_min_ps(V, _mm_shuffle_ps(V, V, _MM_SHUFFLE(1, 0, 3, 2)));
	return _mm_cvtss_f32(V);
}

inline real32 F32x4MaxHorizontal(f32x4 V)
{
	V = _mm_max_ps(V, _mm_shuffle_ps(V, V, _MM_SHUFFLE(2, 3, 0, 1)));
	V = _mm_max_ps(V, _mm_shuffle_ps(V, V, _MM_SHUFFLE(1, 0, 3, 2)));
	return _mm_cvtss_f32(V);
}

#elif defined(__aarch64__) || defined(_M_ARM64)
#define ENGINE_SIMD_NEON 1

#include <arm_neon.h>

typedef float32x4_t f32x4;

inline f32x4 F32x4Set1(real32 V)          { return vdupq_n_f32(V); }
inline f32x4 F32x4Load(const real32* Ptr) { return vld1q_f32(Ptr); }
inline void  F32x4Store(real32* Ptr, f32x4 V) { vst1q_f32(Ptr, V); }

inline f32x4 F32x4Add(f32x4 A, f32x4 B)   { return vaddq_f32(A, B); }
inline f32x4 F32x4Sub(f32x4 A, f32x4 B)   { return vsubq_f32(A, B); }
inline f32x4 F32x4Mul(f32x4 A, f32x4 B)   { return vmulq_f32(A, B); }

inline real32 F32x4MinHorizontal(f32x4 V) { return vminvq_f32(V); }
inline real32 F32x4MaxHorizontal(f32x4 V) { return vmaxvq_f32(V); }

#else

struct f32x4 { real32 E[4]; };

inline f32x4 F32x4Set1(real32 V)          { return { V, V, V, V }; }
inline f32x4 F32x4Load(const real32* Ptr) { return { Ptr[0], Ptr[1], Ptr[2], Ptr[3] }; }
inline void  F32x4Store(real32* Ptr, f32x4 V)
{
	for(int i = 0; i < 4; i++) Ptr[i] = V.E[i];
}

inline f32x4 
F32x4Add(f32x4 A, f32x4 B) 
{ 
	return { A.E[0]+B.E[0], A.E[1]+B.E[1], A.E[2]+B.E[2], A.E[3]+B.E[3] }; 
}

inline f32x4 
F32x4Sub(f32x4 A, f32x4 B) 
{ 
	return { A.E[0]-B.E[0], A.E[1]-B.E[1], A.E[2]-B.E[2], A.E[3]-B.E[3] }; 
}

inline f32x4 
F32x4Mul(f32x4 A, f32x4 B) 
{ 
	return { A.E[0]*B.E[0], A.E[1]*B.E[1], A.E[2]*B.E[2], A.E[3]*B.E[3] }; 
}

inline real32 F32x4MinHorizontal(f32x4 V)
{
	real32 R = MIN(V.E[0], V.E[1]);
	R = MIN(R, V.E[2]);
	return MIN(R, V.E[3]);
}

inline real32 F32x4MaxHorizontal(f32x4 V)
{
	real32 R = MAX(V.E[0], V.E[1]);
	R = MAX(R, V.E[2]);
	return MAX(R, V.E[3]);
}

#endif

#endif // SIMD_H