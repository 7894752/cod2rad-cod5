/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef COM_VECTOR_H
#define COM_VECTOR_H

#include "assertive.h"
#include "../rad_math_inlines.h"
#include <math.h>

inline void Vec2Copy(const float *from, float *to)
{
	to[0] = from[0];
	to[1] = from[1];
}

inline float Vec2Dot(const float *left, const float *right)
{
	return left[0] * right[0] + left[1] * right[1];
}

inline void Vec4Set(float *v, float x, float y, float z, float w)
{
	v[0] = x;
	v[1] = y;
	v[2] = z;
	v[3] = w;
}

inline void Vec3Scale(const float v[3], float scale, float out[3])
{
	out[0] = scale * v[0];
	out[1] = scale * v[1];
	out[2] = scale * v[2];
}

inline int Vec3Compare(const float a[3], const float b[3])
{
	if (a[0] != b[0] || a[1] != b[1] || a[2] != b[2])
		return 0;
	return 1;
}

inline void Vec3Cross(
	const float v0[3],
	const float v1[3],
	float cross[3])
{
	iassert(v0 != cross);
	iassert(v1 != cross);

	cross[0] = v0[1] * v1[2] - v0[2] * v1[1];
	cross[1] = v0[2] * v1[0] - v0[0] * v1[2];
	cross[2] = v0[0] * v1[1] - v0[1] * v1[0];
}

inline void Vec4Scale(const float *v, float scale, float *out)
{
	out[0] = scale * v[0];
	out[1] = scale * v[1];
	out[2] = scale * v[2];
	out[3] = scale * v[3];
}

#endif
