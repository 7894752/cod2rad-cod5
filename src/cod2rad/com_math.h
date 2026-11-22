/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef COD2RAD_COM_MATH_H
#define COD2RAD_COM_MATH_H

#define EQUAL_EPSILON 0.001f

#include <math.h>
typedef float mat3x3[3][3];
#include "rad_math_inlines.h"
#include "universal/assertive.h"

/*
=============
MatrixTransformVector
=============
*/
inline void MatrixTransformVector(const float in1[3], const float in2[3][3], float out[3])
{
	iassert(in1 != out);
	out[0] = in1[0] * in2[0][0] + in1[1] * in2[1][0] + in1[2] * in2[2][0];
	out[1] = in1[0] * in2[0][1] + in1[1] * in2[1][1] + in1[2] * in2[2][1];
	out[2] = in1[0] * in2[0][2] + in1[1] * in2[1][2] + in1[2] * in2[2][2];
}
/*
=============
Vec3MadMad
=============
*/
inline void Vec3MadMad(
	const float *start,
	float scale0,
	const float *dir0,
	float scale1,
	const float *dir1,
	float *out)
{
	out[0] = scale0 * dir0[0] + start[0] + scale1 * dir1[0];
	out[1] = scale0 * dir0[1] + start[1] + scale1 * dir1[1];
	out[2] = scale0 * dir0[2] + start[2] + scale1 * dir1[2];
}
void AddPointToBounds(const float v[3], float mins[3], float maxs[3]);
extern "C" void ClearBounds(float mins[3], float maxs[3]);
void ClearBounds2D(float mins[2], float maxs[2]);
void AddPointToBounds2D(const float v[2], float mins[2], float maxs[2]);
int PointInBounds(const float point[3], const float mins[3], const float maxs[3]);
void ExpandBounds(
	const float addedmins[3],
	const float addedmaxs[3],
	float mins[3],
	float maxs[3]);
#define BOUNDS_INITIALIZATION_EXTENT 131072.0f


void PointOnSphereFromUniformDeviates(float, float, float[3]);
void UniformPointsInCircle(unsigned int, void *, unsigned int);
void UniformPointsOnHemisphere(unsigned int, void *, unsigned int);
void UniformPointsOnSphere(unsigned int, void *, unsigned int);
float DistanceFromConeToPoint(const float[3], const float[3], float, const float[3]);

#endif
