/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef RAD_MATH_INLINES_H
#define RAD_MATH_INLINES_H

#include <fvec.h>
#include <math.h>
extern const float vec3_origin[3];
/*
=============
Vec3Lerp
=============
*/
inline void Vec3Lerp(const float from[3], const float to[3], float fraction, float out[3])
{
	out[0] = from[0] + (to[0] - from[0]) * fraction;
	out[1] = from[1] + (to[1] - from[1]) * fraction;
	out[2] = from[2] + (to[2] - from[2]) * fraction;
}

inline float RadFloatFloor(float value)
{
	return floorf(value);
}

inline float I_fsel(float comparand, float valGE, float valLT)
{
	return comparand >= 0.0f ? valGE : valLT;
}

inline float I_fmin(float a, float b)
{
	float delta = b - a;
	return I_fsel(delta, a, b);
}

inline float I_fmax(float left, float right)
{
	const float delta = left - right;
	if (delta >= 0.0f)
		return left;
	return right;
}

inline float I_fclamp(float value, float minimum, float maximum)
{
	float upperDifference = value - maximum;
	float upperClamped = upperDifference >= 0.0f ? maximum : value;
	float lowerDifference = minimum - value;
	return lowerDifference >= 0.0f ? minimum : upperClamped;
}

inline int Vec2Compare(const float a[2], const float b[2])
{
	if (a[0] != b[0] || a[1] != b[1])
		return 0;
	return 1;
}

/*
=============
Vec3Copy
=============
*/
inline void Vec3Copy(const float source[3], float dest[3])
{
	dest[0] = source[0];
	dest[1] = source[1];
	dest[2] = source[2];
}

inline void VectorCopy(const float *a, float *b)
{
	b[0] = a[0];
	b[1] = a[1];
	b[2] = a[2];
}

inline void Vec4Copy(const float a[4], float b[4])
{
	b[0] = a[0];
	b[1] = a[1];
	b[2] = a[2];
	b[3] = a[3];
}

inline void Vec3Sub(const float left[3], const float right[3], float difference[3])
{
	difference[0] = left[0] - right[0];
	difference[1] = left[1] - right[1];
	difference[2] = left[2] - right[2];
}

inline void Vec3Mad(const float start[3], float scale, const float dir[3], float out[3])
{
	out[0] = start[0] + scale * dir[0];
	out[1] = start[1] + scale * dir[1];
	out[2] = start[2] + scale * dir[2];
}

inline float RadFloatSqrt(float value)
{
	return ::sqrt(value);
}

#include "universal/com_vector.h"

inline float Vec3Length(const float value[3]);

inline float Vec3Normalize(float v[3])
{
	float length = Vec3Length(v);
	float reciprocal = 1.0f / I_fsel(-length, 1.0f, length);
	v[0] *= reciprocal;
	v[1] *= reciprocal;
	v[2] *= reciprocal;
	return length;
}

inline float Vec3Length(const float value[3])
{
	float sum = value[0] * value[0] + value[1] * value[1] + value[2] * value[2];
	return RadFloatSqrt(sum);
}

inline unsigned int CountLeadingZeros(int value)
{
	static const int notFound = 63;
	__asm
	{
		bsr eax, value
		cmovz eax, notFound
		xor eax, 31
	}
}

inline void SinCos(float radians, float *sine, float *cosine)
{
	__asm
	{
		push eax
		push ecx
		fld radians
		fsincos
		mov ecx, cosine
		mov eax, sine
		fstp dword ptr [ecx]
		fstp dword ptr [eax]
		pop ecx
		pop eax
	}
}

__inline void VectorScale(const float *a, float scale, float *b)
{
	b[0] = a[0] * scale;
	b[1] = a[1] * scale;
	b[2] = a[2] * scale;
}

inline int Vec4Compare(const float a[4], const float b[4])
{
	if (a[0] != b[0] || a[1] != b[1] || a[2] != b[2] || a[3] != b[3])
		return 0;
	return 1;
}

inline float Vec3LengthSq(const float value[3])
{
	return value[0] * value[0] + value[1] * value[1] + value[2] * value[2];
}

/*
=============
Vec3ScaleMad
=============
*/
inline void Vec3ScaleMad(float scale0, const float dir0[3], float scale1, const float dir1[3], float out[3])
{
	out[0] = scale0 * dir0[0] + scale1 * dir1[0];
	out[1] = scale0 * dir0[1] + scale1 * dir1[1];
	out[2] = scale0 * dir0[2] + scale1 * dir1[2];
}

inline void Vec3Add(const float a[3], const float b[3], float sum[3])
{
	sum[0] = a[0] + b[0];
	sum[1] = a[1] + b[1];
	sum[2] = a[2] + b[2];
}

inline void VectorAdd(const float *a, const float *b, float *out)
{
	out[0] = a[0] + b[0];
	out[1] = a[1] + b[1];
	out[2] = a[2] + b[2];
}

inline void Vec3Mul(const float a[3], const float b[3], float product[3])
{
	product[0] = a[0] * b[0];
	product[1] = a[1] * b[1];
	product[2] = a[2] * b[2];
}

inline float Vec3DistanceSq(const float a[3], const float b[3])
{
	float delta[3];
	Vec3Sub(b, a, delta);
	return Vec3LengthSq(delta);
}

inline void Vec3Set(float *v, float x, float y, float z)
{
	v[0] = x;
	v[1] = y;
	v[2] = z;
}

inline void Vec2Sub(const float a[2], const float b[2], float out[2])
{
	out[0] = a[0] - b[0];
	out[1] = a[1] - b[1];
}

inline void Vec2Scale(const float *a, float scale, float *out)
{
	out[0] = scale * a[0];
	out[1] = scale * a[1];
}

inline float Vec4LengthSq(const float value[4])
{
	return value[0] * value[0] + value[1] * value[1] + value[2] * value[2] + value[3] * value[3];
}

inline void Vec4Clear(float value[4])
{
	value[0] = 0.0f;
	value[1] = 0.0f;
	value[2] = 0.0f;
	value[3] = 0.0f;
}

inline void Vec2Set(float *v, float x, float y)
{
	v[0] = x;
	v[1] = y;
}

inline float Vec3Dot(const float a[3], const float b[3])
{
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

inline float DotProduct(const float *a, const float *b)
{
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

#endif
