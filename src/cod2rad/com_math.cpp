/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Foobar; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
#include "com_math.h"
#include "q_shared.h"

#define M_PI 3.14159265358979323846f


inline int FloatAsInt(const float *f);
typedef float vec3_t[3];

#define NUMVERTEXNORMALS 162
vec3_t bytedirs[NUMVERTEXNORMALS] =
	{
		{-0.525731f, 0.000000f, 0.850651f},
		{-0.442863f, 0.238856f, 0.864188f},
		{-0.295242f, 0.000000f, 0.955423f},
		{-0.309017f, 0.500000f, 0.809017f},
		{-0.162460f, 0.262866f, 0.951056f},
		{0.000000f, 0.000000f, 1.000000f},
		{0.000000f, 0.850651f, 0.525731f},
		{-0.147621f, 0.716567f, 0.681718f},
		{0.147621f, 0.716567f, 0.681718f},
		{0.000000f, 0.525731f, 0.850651f},
		{0.309017f, 0.500000f, 0.809017f},
		{0.525731f, 0.000000f, 0.850651f},
		{0.295242f, 0.000000f, 0.955423f},
		{0.442863f, 0.238856f, 0.864188f},
		{0.162460f, 0.262866f, 0.951056f},
		{-0.681718f, 0.147621f, 0.716567f},
		{-0.809017f, 0.309017f, 0.500000f},
		{-0.587785f, 0.425325f, 0.688191f},
		{-0.850651f, 0.525731f, 0.000000f},
		{-0.864188f, 0.442863f, 0.238856f},
		{-0.716567f, 0.681718f, 0.147621f},
		{-0.688191f, 0.587785f, 0.425325f},
		{-0.500000f, 0.809017f, 0.309017f},
		{-0.238856f, 0.864188f, 0.442863f},
		{-0.425325f, 0.688191f, 0.587785f},
		{-0.716567f, 0.681718f, -0.147621f},
		{-0.500000f, 0.809017f, -0.309017f},
		{-0.525731f, 0.850651f, 0.000000f},
		{0.000000f, 0.850651f, -0.525731f},
		{-0.238856f, 0.864188f, -0.442863f},
		{0.000000f, 0.955423f, -0.295242f},
		{-0.262866f, 0.951056f, -0.162460f},
		{0.000000f, 1.000000f, 0.000000f},
		{0.000000f, 0.955423f, 0.295242f},
		{-0.262866f, 0.951056f, 0.162460f},
		{0.238856f, 0.864188f, 0.442863f},
		{0.262866f, 0.951056f, 0.162460f},
		{0.500000f, 0.809017f, 0.309017f},
		{0.238856f, 0.864188f, -0.442863f},
		{0.262866f, 0.951056f, -0.162460f},
		{0.500000f, 0.809017f, -0.309017f},
		{0.850651f, 0.525731f, 0.000000f},
		{0.716567f, 0.681718f, 0.147621f},
		{0.716567f, 0.681718f, -0.147621f},
		{0.525731f, 0.850651f, 0.000000f},
		{0.425325f, 0.688191f, 0.587785f},
		{0.864188f, 0.442863f, 0.238856f},
		{0.688191f, 0.587785f, 0.425325f},
		{0.809017f, 0.309017f, 0.500000f},
		{0.681718f, 0.147621f, 0.716567f},
		{0.587785f, 0.425325f, 0.688191f},
		{0.955423f, 0.295242f, 0.000000f},
		{1.000000f, 0.000000f, 0.000000f},
		{0.951056f, 0.162460f, 0.262866f},
		{0.850651f, -0.525731f, 0.000000f},
		{0.955423f, -0.295242f, 0.000000f},
		{0.864188f, -0.442863f, 0.238856f},
		{0.951056f, -0.162460f, 0.262866f},
		{0.809017f, -0.309017f, 0.500000f},
		{0.681718f, -0.147621f, 0.716567f},
		{0.850651f, 0.000000f, 0.525731f},
		{0.864188f, 0.442863f, -0.238856f},
		{0.809017f, 0.309017f, -0.500000f},
		{0.951056f, 0.162460f, -0.262866f},
		{0.525731f, 0.000000f, -0.850651f},
		{0.681718f, 0.147621f, -0.716567f},
		{0.681718f, -0.147621f, -0.716567f},
		{0.850651f, 0.000000f, -0.525731f},
		{0.809017f, -0.309017f, -0.500000f},
		{0.864188f, -0.442863f, -0.238856f},
		{0.951056f, -0.162460f, -0.262866f},
		{0.147621f, 0.716567f, -0.681718f},
		{0.309017f, 0.500000f, -0.809017f},
		{0.425325f, 0.688191f, -0.587785f},
		{0.442863f, 0.238856f, -0.864188f},
		{0.587785f, 0.425325f, -0.688191f},
		{0.688191f, 0.587785f, -0.425325f},
		{-0.147621f, 0.716567f, -0.681718f},
		{-0.309017f, 0.500000f, -0.809017f},
		{0.000000f, 0.525731f, -0.850651f},
		{-0.525731f, 0.000000f, -0.850651f},
		{-0.442863f, 0.238856f, -0.864188f},
		{-0.295242f, 0.000000f, -0.955423f},
		{-0.162460f, 0.262866f, -0.951056f},
		{0.000000f, 0.000000f, -1.000000f},
		{0.295242f, 0.000000f, -0.955423f},
		{0.162460f, 0.262866f, -0.951056f},
		{-0.442863f, -0.238856f, -0.864188f},
		{-0.309017f, -0.500000f, -0.809017f},
		{-0.162460f, -0.262866f, -0.951056f},
		{0.000000f, -0.850651f, -0.525731f},
		{-0.147621f, -0.716567f, -0.681718f},
		{0.147621f, -0.716567f, -0.681718f},
		{0.000000f, -0.525731f, -0.850651f},
		{0.309017f, -0.500000f, -0.809017f},
		{0.442863f, -0.238856f, -0.864188f},
		{0.162460f, -0.262866f, -0.951056f},
		{0.238856f, -0.864188f, -0.442863f},
		{0.500000f, -0.809017f, -0.309017f},
		{0.425325f, -0.688191f, -0.587785f},
		{0.716567f, -0.681718f, -0.147621f},
		{0.688191f, -0.587785f, -0.425325f},
		{0.587785f, -0.425325f, -0.688191f},
		{0.000000f, -0.955423f, -0.295242f},
		{0.000000f, -1.000000f, 0.000000f},
		{0.262866f, -0.951056f, -0.162460f},
		{0.000000f, -0.850651f, 0.525731f},
		{0.000000f, -0.955423f, 0.295242f},
		{0.238856f, -0.864188f, 0.442863f},
		{0.262866f, -0.951056f, 0.162460f},
		{0.500000f, -0.809017f, 0.309017f},
		{0.716567f, -0.681718f, 0.147621f},
		{0.525731f, -0.850651f, 0.000000f},
		{-0.238856f, -0.864188f, -0.442863f},
		{-0.500000f, -0.809017f, -0.309017f},
		{-0.262866f, -0.951056f, -0.162460f},
		{-0.850651f, -0.525731f, 0.000000f},
		{-0.716567f, -0.681718f, -0.147621f},
		{-0.716567f, -0.681718f, 0.147621f},
		{-0.525731f, -0.850651f, 0.000000f},
		{-0.500000f, -0.809017f, 0.309017f},
		{-0.238856f, -0.864188f, 0.442863f},
		{-0.262866f, -0.951056f, 0.162460f},
		{-0.864188f, -0.442863f, 0.238856f},
		{-0.809017f, -0.309017f, 0.500000f},
		{-0.688191f, -0.587785f, 0.425325f},
		{-0.681718f, -0.147621f, 0.716567f},
		{-0.442863f, -0.238856f, 0.864188f},
		{-0.587785f, -0.425325f, 0.688191f},
		{-0.309017f, -0.500000f, 0.809017f},
		{-0.147621f, -0.716567f, 0.681718f},
		{-0.425325f, -0.688191f, 0.587785f},
		{-0.162460f, -0.262866f, 0.951056f},
		{0.442863f, -0.238856f, 0.864188f},
		{0.162460f, -0.262866f, 0.951056f},
		{0.309017f, -0.500000f, 0.809017f},
		{0.147621f, -0.716567f, 0.681718f},
		{0.000000f, -0.525731f, 0.850651f},
		{0.425325f, -0.688191f, 0.587785f},
		{0.587785f, -0.425325f, 0.688191f},
		{0.688191f, -0.587785f, 0.425325f},
		{-0.955423f, 0.295242f, 0.000000f},
		{-0.951056f, 0.162460f, 0.262866f},
		{-1.000000f, 0.000000f, 0.000000f},
		{-0.850651f, 0.000000f, 0.525731f},
		{-0.955423f, -0.295242f, 0.000000f},
		{-0.951056f, -0.162460f, 0.262866f},
		{-0.864188f, 0.442863f, -0.238856f},
		{-0.951056f, 0.162460f, -0.262866f},
		{-0.809017f, 0.309017f, -0.500000f},
		{-0.864188f, -0.442863f, -0.238856f},
		{-0.951056f, -0.162460f, -0.262866f},
		{-0.809017f, -0.309017f, -0.500000f},
		{-0.681718f, 0.147621f, -0.716567f},
		{-0.681718f, -0.147621f, -0.716567f},
		{-0.850651f, 0.000000f, -0.525731f},
		{-0.688191f, 0.587785f, -0.425325f},
		{-0.587785f, 0.425325f, -0.688191f},
		{-0.425325f, 0.688191f, -0.587785f},
		{-0.425325f, -0.688191f, -0.587785f},
		{-0.587785f, -0.425325f, -0.688191f},
		{-0.688191f, -0.587785f, -0.425325f},
};

extern const float identityMatrix44[4][4] = {
	{1, 0, 0, 0},
	{0, 1, 0, 0},
	{0, 0, 1, 0},
	{0, 0, 0, 1}};


float Vec2DistanceSq(const float p1[2], const float p2[2]);
int Vec3MajorAxis(const float dir[3]);
float Vec2Normalize(float v[2]);
float Vec3NormalizeTo(const float v[3], float out[3]);
float Vec3Max(const float value[3]);
void MatrixInverse(const mat3x3 in, mat3x3 out);
extern "C" void GetRotatedBounds(const float (*bounds)[6], const float origin[3], const float axis[3][3], float rotated[2][3]);

/*
=============
PointOnSphereFromUniformDeviates
=============
*/
void PointOnSphereFromUniformDeviates(float azimuthDeviate, float yawDeviate, float unitVec[3])
{
	float z = 2.0f * azimuthDeviate - 1.0f;
	float radius = RadFloatSqrt(1.0f - z * z);
	float angle = yawDeviate * (2 * M_PI);
	float sine, cosine;
	SinCos(angle, &sine, &cosine);
	unitVec[0] = cosine * radius;
	unitVec[1] = sine * radius;
	unitVec[2] = z;
}

/*
=============
UniformPointsInCircle
=============
*/
void UniformPointsInCircle(unsigned pointCount, void *points, unsigned stride)
{
	float step = 1.0f / pointCount;
	float radiusSquared = step * 0.5f;
	float y = 0.32556814f, x = 0.94551855f;
	for (unsigned remaining = pointCount; remaining > 0; --remaining)
	{
		float radius = RadFloatSqrt(radiusSquared);
		float *point = (float *)points;
		point[0] = radius * x;
		point[1] = radius * y;
		points = (char *)points + stride;
		radiusSquared += step;
		float oldY = y;
		y = y * -0.7373689f - x * 0.6754903f;
		x = x * -0.7373689f - oldY * -0.6754903f;
	}
}

/*
=============
UniformPointsOnHemisphere
=============
*/
void UniformPointsOnHemisphere(unsigned pointCount, void *points, unsigned stride)
{
	float step = 1.0f / pointCount;
	float z = step * 0.5f;
	float y = 0.0f, x = 1.0f;
	for (unsigned remaining = pointCount; remaining > 0; --remaining)
	{
		float radius = RadFloatSqrt(1.0f - z * z);
		float *point = (float *)points;
		point[0] = radius * x;
		point[1] = radius * y;
		point[2] = z;
		points = (char *)points + stride;
		z += step;
		float oldY = y;
		y = y * -0.7373689f - x * 0.6754903f;
		x = x * -0.7373689f - oldY * -0.6754903f;
	}
}

/*
=============
UniformPointsOnSphere
=============
*/
void UniformPointsOnSphere(unsigned pointCount, void *points, unsigned stride)
{
	float step = 1.0f / pointCount;
	float u = step * 0.5f;
	float y = 0.0f, x = 1.0f;
	for (unsigned remaining = pointCount; remaining > 0; --remaining)
	{
		float z = u + u - 1.0f;
		float radius = RadFloatSqrt(1.0f - z * z);
		float *point = (float *)points;
		point[0] = radius * x;
		point[1] = radius * y;
		point[2] = z;
		points = (char *)points + stride;
		u += step;
		float oldY = y;
		y = y * -0.7373689f - x * 0.6754903f;
		x = x * -0.7373689f - oldY * -0.6754903f;
	}
}

/*
=============
Vec2DistanceSq
=============
*/
float Vec2DistanceSq(const float p1[2], const float p2[2])
{
	float v[2];
	Vec2Sub(p2, p1, v);
	return v[0] * v[0] + v[1] * v[1];
}

/*
=============
Vec3MajorAxis
=============
*/
int Vec3MajorAxis(const float dir[3])
{
	float dirSq[3];
	int majorAxis;

	Vec3Mul(dir, dir, dirSq);
	majorAxis = dirSq[1] > dirSq[0];
	return dirSq[2] > dirSq[majorAxis] ? 2 : majorAxis;
}

/*
=============
Vec2Normalize
=============
*/
float Vec2Normalize(float v[2])
{
	float length = RadFloatSqrt(v[0] * v[0] + v[1] * v[1]);
	float ilength = 1.0f / I_fsel(-length, 1.0f, length);
	v[0] *= ilength;
	v[1] *= ilength;
	return length;
}

/*
=============
Vec3NormalizeTo
=============
*/
float Vec3NormalizeTo(const float v[3], float out[3])
{

	float length = RadFloatSqrt(Vec3LengthSq(v));
	float ilength = 1.0f / I_fsel(-length, 1.0f, length);
	out[0] = v[0] * ilength;
	out[1] = v[1] * ilength;
	out[2] = v[2] * ilength;
	return length;
}

/*
=============
Vec3Max
=============
*/
float Vec3Max(const float value[3])
{
	const float first = I_fsel(value[0] - value[1], value[0], value[1]);
	return I_fsel(first - value[2], first, value[2]);
}

/*
=============
MatrixInverse
=============
*/
void MatrixInverse(const mat3x3 in, mat3x3 out)
{
	float det;
	float invDet;

	det = ((in[2][2] * in[1][1] - in[2][1] * in[1][2]) * in[0][0] - (in[2][2] * in[0][1] - in[2][1] * in[0][2]) * in[1][0]) + (in[1][2] * in[0][1] - in[1][1] * in[0][2]) * in[2][0];
	invDet = 1.0f / det;
	out[0][0] = (in[2][2] * in[1][1] - in[2][1] * in[1][2]) * invDet;
	out[0][1] = -(in[2][2] * in[0][1] - in[2][1] * in[0][2]) * invDet;
	out[0][2] = (in[1][2] * in[0][1] - in[1][1] * in[0][2]) * invDet;
	out[1][0] = -(in[2][2] * in[1][0] - in[2][0] * in[1][2]) * invDet;
	out[1][1] = (in[2][2] * in[0][0] - in[2][0] * in[0][2]) * invDet;
	out[1][2] = -(in[1][2] * in[0][0] - in[1][0] * in[0][2]) * invDet;
	out[2][0] = (in[2][1] * in[1][0] - in[2][0] * in[1][1]) * invDet;
	out[2][1] = -(in[2][1] * in[0][0] - in[2][0] * in[0][1]) * invDet;
	out[2][2] = (in[1][1] * in[0][0] - in[1][0] * in[0][1]) * invDet;
}

/*
=============
ClearBounds
=============
*/
extern "C" void ClearBounds(float mins[3], float maxs[3])
{
	Vec3Set(mins, BOUNDS_INITIALIZATION_EXTENT, BOUNDS_INITIALIZATION_EXTENT, BOUNDS_INITIALIZATION_EXTENT);

	Vec3Set(maxs, -BOUNDS_INITIALIZATION_EXTENT, -BOUNDS_INITIALIZATION_EXTENT, -BOUNDS_INITIALIZATION_EXTENT);
}

/*
=============
ClearBounds2D
=============
*/
void ClearBounds2D(float mins[2], float maxs[2])
{
	Vec2Set(mins, BOUNDS_INITIALIZATION_EXTENT, BOUNDS_INITIALIZATION_EXTENT);
	Vec2Set(maxs, -BOUNDS_INITIALIZATION_EXTENT, -BOUNDS_INITIALIZATION_EXTENT);
}

/*
=============
AddPointToBounds
=============
*/
void AddPointToBounds(const float v[3], float mins[3], float maxs[3])
{
	if (v[0] < mins[0])
		mins[0] = v[0];
	if (v[0] > maxs[0])
		maxs[0] = v[0];
	if (v[1] < mins[1])
		mins[1] = v[1];
	if (v[1] > maxs[1])
		maxs[1] = v[1];
	if (v[2] < mins[2])
		mins[2] = v[2];
	if (v[2] > maxs[2])
		maxs[2] = v[2];
}

/*
=============
AddPointToBounds2D
=============
*/
void AddPointToBounds2D(const float v[2], float mins[2], float maxs[2])
{
	if (v[0] < mins[0])
		mins[0] = v[0];
	if (v[0] > maxs[0])
		maxs[0] = v[0];
	if (v[1] < mins[1])
		mins[1] = v[1];
	if (v[1] > maxs[1])
		maxs[1] = v[1];
}

/*
=============
PointInBounds
=============
*/
int PointInBounds(const float point[3], const float mins[3], const float maxs[3])
{
	if (point[0] < mins[0] || point[0] > maxs[0])
		return 0;
	if (point[1] < mins[1] || point[1] > maxs[1])
		return 0;
	if (point[2] < mins[2] || point[2] > maxs[2])
		return 0;
	return 1;
}

/*
=============
ExpandBounds
=============
*/
void ExpandBounds(
	const float addedmins[3],
	const float addedmaxs[3],
	float mins[3],
	float maxs[3])
{
	if (mins[0] > addedmins[0])
		mins[0] = addedmins[0];
	if (maxs[0] < addedmaxs[0])
		maxs[0] = addedmaxs[0];
	if (mins[1] > addedmins[1])
		mins[1] = addedmins[1];
	if (maxs[1] < addedmaxs[1])
		maxs[1] = addedmaxs[1];
	if (mins[2] > addedmins[2])
		mins[2] = addedmins[2];
	if (maxs[2] < addedmaxs[2])
		maxs[2] = addedmaxs[2];
}

/*
=============
FloatAsInt
=============
*/
inline int FloatAsInt(const float *f)
{
	return *(const int *)f;
}

/*
=============
GetRotatedBounds
=============
*/
extern "C" void GetRotatedBounds(const float (*bounds)[6], const float origin[3], const float axis[3][3], float rotated[2][3])
{
	const unsigned char *boundsBytes = (const unsigned char *)bounds;
	for (int i = 0; i < 3; ++i)
	{
		rotated[0][i] = origin[i];
		rotated[1][i] = origin[i];
		int offset = FloatAsInt(&axis[0][i]) < 0 ? sizeof(vec3_t) : 0;
		const float *minCorner = (const float *)(boundsBytes + offset);
		const float *maxCorner = (const float *)(boundsBytes + sizeof(vec3_t) - offset);
		rotated[0][i] += minCorner[0] * axis[0][i];
		rotated[1][i] += maxCorner[0] * axis[0][i];
		offset = FloatAsInt(&axis[1][i]) < 0 ? sizeof(vec3_t) : 0;
		minCorner = (const float *)(boundsBytes + offset);
		maxCorner = (const float *)(boundsBytes + sizeof(vec3_t) - offset);
		rotated[0][i] += minCorner[1] * axis[1][i];
		rotated[1][i] += maxCorner[1] * axis[1][i];
		offset = FloatAsInt(&axis[2][i]) < 0 ? sizeof(vec3_t) : 0;
		minCorner = (const float *)(boundsBytes + offset);
		maxCorner = (const float *)(boundsBytes + sizeof(vec3_t) - offset);
		rotated[0][i] += minCorner[2] * axis[2][i];
		rotated[1][i] += maxCorner[2] * axis[2][i];
	}
}

/*
=============
DistanceFromConeToPoint
=============
*/
float DistanceFromConeToPoint(const float coneOrg[3], const float coneDir[3], float cosHalfFov, const float point[3])
{
	iassert(cosHalfFov >= 0.0f);
	vec3_t delta;
	Vec3Sub(point, coneOrg, delta);
	float axial = Vec3Dot(delta, coneDir);
	vec3_t perpendicular;
	Vec3Mad(delta, -axial, coneDir, perpendicular);
	float perpendicularDistance = Vec3Length(perpendicular);
	float sinHalfFovSq = 1.0f - cosHalfFov * cosHalfFov;
	float sinHalfFov = RadFloatSqrt(sinHalfFovSq);
	if (axial > 0.0f && perpendicularDistance * sinHalfFov < axial * cosHalfFov)
		return Vec3Length(delta);
	float sideDistance = axial * sinHalfFov + perpendicularDistance * cosHalfFov;
	return I_fmax(0.0f, sideDistance);
}
