/* date = December 17th 2026 6:26 am */
#ifndef SIMD_H
#define SIMD_H

#include "defines.h"

#if defined(_M_X64) || defined(__x86_64__) || defined(_M_IX86) || defined(__i386__)
#define ENGINE_SIMD_SSE2 1

#include <emmintrin.h>

typedef __m128  f32x4;
typedef __m128i u8x16;

inline u8x16 
U8x16SetZero()                           
{ 
	return _mm_setzero_si128(); 
}

inline u8x16 
U8x16LoadUnaligned(const uint8* Ptr)     
{ 
	return _mm_loadu_si128((const __m128i*)Ptr); 
}

inline void  
U8x16StoreUnaligned(uint8* Ptr, u8x16 V) 
{ 
	_mm_storeu_si128((__m128i*)Ptr, V); 
}

inline f32x4 
F32x4Set1(real32 V)                            
{ 
	return _mm_set1_ps(V); 
}

inline f32x4 
F32x4Load(const real32* Ptr)                   
{ 
	return _mm_load_ps(Ptr); 
}

inline f32x4 
F32x4LoadUnaligned(const real32* Ptr)          
{ 
	return _mm_loadu_ps(Ptr); 
}

inline void 
F32x4Store(real32* Ptr, f32x4 V)               
{ 
	_mm_store_ps(Ptr, V); 
}

inline void 
F32x4StoreUnaligned(real32* Ptr, f32x4 V)       
{ 
	_mm_storeu_ps(Ptr, V); 
}

inline f32x4 F32x4Add(f32x4 A, f32x4 B)   { return _mm_add_ps(A, B); }
inline f32x4 F32x4Sub(f32x4 A, f32x4 B)   { return _mm_sub_ps(A, B); }
inline f32x4 F32x4Mul(f32x4 A, f32x4 B)   { return _mm_mul_ps(A, B); }
inline f32x4 F32x4Div(f32x4 A, f32x4 B)   { return _mm_div_ps(A, B); }
inline f32x4 F32x4Sqrt(f32x4 V)           { return _mm_sqrt_ps(V); }

inline f32x4 F32x4CmpGt(f32x4 A, f32x4 B) { return _mm_cmpgt_ps(A, B); }
inline f32x4 F32x4CmpEq(f32x4 A, f32x4 B) { return _mm_cmpeq_ps(A, B); }
inline f32x4 F32x4And(f32x4 A, f32x4 B)   { return _mm_and_ps(A, B); }

inline uint32 F32x4MoveMask(f32x4 V)      { return (uint32)_mm_movemask_ps(V); }

inline real32 
F32x4MinHorizontal(f32x4 V)
{
	V = _mm_min_ps(V, _mm_shuffle_ps(V, V, _MM_SHUFFLE(2, 3, 0, 1)));
	V = _mm_min_ps(V, _mm_shuffle_ps(V, V, _MM_SHUFFLE(1, 0, 3, 2)));
	return _mm_cvtss_f32(V);
}

inline real32 
F32x4MaxHorizontal(f32x4 V)
{
	V = _mm_max_ps(V, _mm_shuffle_ps(V, V, _MM_SHUFFLE(2, 3, 0, 1)));
	V = _mm_max_ps(V, _mm_shuffle_ps(V, V, _MM_SHUFFLE(1, 0, 3, 2)));
	return _mm_cvtss_f32(V);
}

inline real32 
F32x4SumHorizontal(f32x4 V)
{
	V = _mm_add_ps(V, _mm_shuffle_ps(V, V, _MM_SHUFFLE(2, 3, 0, 1)));
    V = _mm_add_ps(V, _mm_shuffle_ps(V, V, _MM_SHUFFLE(1, 0, 3, 2)));
    return _mm_cvtss_f32(V);
}

inline f32x4 F32x4Min(f32x4 A, f32x4 B) { return _mm_min_ps(A, B); }
inline f32x4 F32x4Max(f32x4 A, f32x4 B) { return _mm_max_ps(A, B); }

inline f32x4 
F32x4RotateLeft1(f32x4 V)  
{ 
	return _mm_shuffle_ps(V, V, _MM_SHUFFLE(0, 3, 2, 1)); 
}

#elif defined(__aarch64__) || defined(_M_ARM64)
#define ENGINE_SIMD_NEON 1

#include <arm_neon.h>

typedef float32x4_t f32x4;
typedef uint8x16_t  u8x16;

inline u8x16 U8x16SetZero()                           { return vdupq_n_u8(0); }
inline u8x16 U8x16LoadUnaligned(const uint8* Ptr)     { return vld1q_u8(Ptr); }
inline void  U8x16StoreUnaligned(uint8* Ptr, u8x16 V) { vst1q_u8(Ptr, V); }

inline f32x4 F32x4Set1(real32 V)                          { return vdupq_n_f32(V); }

inline f32x4 F32x4Load(const real32* Ptr)                 { return vld1q_f32(Ptr); }
inline f32x4 F32x4LoadUnaligned(const real32* Ptr)        { return vld1q_f32(Ptr); }

inline void  F32x4Store(real32* Ptr, f32x4 V)             { vst1q_f32(Ptr, V); }
inline void  F32x4StoreUnaligned(real32* Ptr, f32x4 V)    { vst1q_f32(Ptr, V); }

inline f32x4 F32x4Add(f32x4 A, f32x4 B)   { return vaddq_f32(A, B); }
inline f32x4 F32x4Sub(f32x4 A, f32x4 B)   { return vsubq_f32(A, B); }
inline f32x4 F32x4Mul(f32x4 A, f32x4 B)   { return vmulq_f32(A, B); }
inline f32x4 F32x4Div(f32x4 A, f32x4 B)   { return vdivq_f32(A, B); }
inline f32x4 F32x4Sqrt(f32x4 V)           { return vsqrtq_f32(V); }

inline f32x4 
F32x4CmpGt(f32x4 A, f32x4 B) 
{ 
	return vreinterpretq_f32_u32(vcgtq_f32(A, B)); 
}

inline f32x4 
F32x4CmpEq(f32x4 A, f32x4 B) 
{ 
	return vreinterpretq_f32_u32(vceqq_f32(A, B)); 
}

inline f32x4 
F32x4And(f32x4 A, f32x4 B)
{
	return vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(A), vreinterpretq_u32_f32(B)));
}

inline uint32 F32x4MoveMask(f32x4 V)
{
	int32x4_t Signed = vreinterpretq_s32_f32(V);
	uint32x4_t SignBits = vreinterpretq_u32_s32(vshrq_n_s32(Signed, 31));
	const uint32x4_t BitMask = { 1u, 2u, 4u, 8u };
	return vaddvq_u32(vandq_u32(SignBits, BitMask));
}

inline real32 F32x4MinHorizontal(f32x4 V) { return vminvq_f32(V); }
inline real32 F32x4MaxHorizontal(f32x4 V) { return vmaxvq_f32(V); }
inline real32 F32x4SumHorizontal(f32x4 V) { return vaddvq_f32(V); }

inline f32x4 F32x4Min(f32x4 A, f32x4 B) { return vminq_f32(A, B); }
inline f32x4 F32x4Max(f32x4 A, f32x4 B) { return vmaxq_f32(A, B); }
inline f32x4 F32x4RotateLeft1(f32x4 V)  { return vextq_f32(V, V, 1); }

#else

union f32x4 { real32 E[4]; uint32 U[4]; };
struct u8x16 { uint8 E[16]; };

inline u8x16 U8x16SetZero() { return {}; }

inline u8x16
U8x16LoadUnaligned(const uint8* Ptr)
{
    u8x16 R;
    for(int i = 0; i < 16; i++) R.E[i] = Ptr[i];
    return R;
}

inline void
U8x16StoreUnaligned(uint8* Ptr, u8x16 V)
{
    for(int i = 0; i < 16; i++) Ptr[i] = V.E[i];
}

inline f32x4 
F32x4Set1(real32 V)                       
{ 
	return { V, V, V, V }; 
}

inline f32x4 
F32x4Load(const real32* Ptr)              
{ 
	return { Ptr[0], Ptr[1], Ptr[2], Ptr[3] }; 
}

inline f32x4 
F32x4LoadUnaligned(const real32* Ptr)     
{ 
	return { Ptr[0], Ptr[1], Ptr[2], Ptr[3] }; 
}

inline void  
F32x4StoreUnaligned(real32* Ptr, f32x4 V)
{
	for(int i = 0; i < 4; i++) Ptr[i] = V.E[i];
}

inline void  
F32x4Store(real32* Ptr, f32x4 V)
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

inline f32x4 
F32x4Div(f32x4 A, f32x4 B)
{
	return { A.E[0]/B.E[0], A.E[1]/B.E[1], A.E[2]/B.E[2], A.E[3]/B.E[3] };
}

inline f32x4 
F32x4Sqrt(f32x4 V)
{
	return { sqrtf(V.E[0]), sqrtf(V.E[1]), sqrtf(V.E[2]), sqrtf(V.E[3]) };
}

inline f32x4
F32x4CmpGt(f32x4 A, f32x4 B)
{
	f32x4 R = {};
	
	for(int i = 0; i < 4; i++) 
		R.U[i] = (A.E[i] > B.E[i]) ? 0xFFFFFFFFu : 0u;
	
	return R;
}

inline f32x4
F32x4CmpEq(f32x4 A, f32x4 B)
{
	f32x4 R = {};
	
	for(int i = 0; i < 4; i++)
		R.U[i] = (A.E[i] == B.E[i]) ? 0xFFFFFFFFu : 0u;
	
	return R;
}

inline f32x4
F32x4And(f32x4 A, f32x4 B)
{
	f32x4 R = {};
	for(int i = 0; i < 4; i++) 
		R.U[i] = A.U[i] & B.U[i];
	return R;
}

inline uint32
F32x4MoveMask(f32x4 V)
{
	uint32 Mask = 0u;
	uint32 TopSetBitMask = (1u << 31);
	
	for(uint32 i = 0; i < 4; i++)
	{
		if(V.U[i] & TopSetBitMask) 
			Mask |= (1u << i);
	}
	
	return Mask;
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

inline real32 F32x4SumHorizontal(f32x4 V)
{
	return V.E[0] + V.E[1] + V.E[2] + V.E[3];
}

inline f32x4 
F32x4Min(f32x4 A, f32x4 B)
{
    return { MIN(A.E[0], B.E[0]), MIN(A.E[1], B.E[1]), MIN(A.E[2], B.E[2]), MIN(A.E[3], B.E[3]) };
}

inline f32x4 
F32x4Max(f32x4 A, f32x4 B)
{
    return { MAX(A.E[0], B.E[0]), MAX(A.E[1], B.E[1]), MAX(A.E[2], B.E[2]), MAX(A.E[3], B.E[3]) };
}

inline f32x4 
F32x4RotateLeft1(f32x4 V)
{
    return { V.E[1], V.E[2], V.E[3], V.E[0] };
}

#endif

inline uint32
FirstSetBitIndex(uint32 Mask)
{
	Assert(Mask != 0);
	
#ifdef _MSC_VER
	
	unsigned long Index = 0;
	
	_BitScanForward(&Index, Mask);
	
	return (uint32)Index;
	
#elif defined(__GNUC__) || defined(__clang__)
	
	return (uint32)__builtin_ctz(Mask);
	
#else
	
	uint32 Index = 0;
	
	while((Mask & 1u) == 0) 
	{ 
		Mask >>= 1; 
		Index++; 
	}
	
	return Index;
	
#endif
}

#endif // SIMD_H