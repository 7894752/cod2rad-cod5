/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef COM_MATH_H
#define COM_MATH_H
#include "universal/assertive.h"
#include "rad_math_inlines.h"

#define EQUAL_EPSILON 0.001f

typedef float mat3x3[3][3];
typedef float mat4x3[4][3];
typedef float mat4x4[4][4];

struct cplane_s
{
	float normal[3];
	float dist;
	unsigned char type;
	unsigned char signbits;
};

struct DObjAnimMat;

float Q_fabs(float value);
#define I_fabs Q_fabs

inline float I_fdiv(float numerator, float val)
{
	iassert(val);
	return numerator / val;
}

inline float Q_rsqrt(float number)
{
	long i;
	float x2, y;
	const float threehalfs = 1.5F;

	x2 = number * 0.5F;
	y = number;
	i = *(long *)&y;						// evil floating point bit level hacking
	i = 0x5f3759df - (i >> 1);
	y = *(float *)&i;
	y = y * (threehalfs - (x2 * y * y));	// 1st iteration
	return y;
}

inline void QuatMultiply(
	const float *in1,
	const float *in2,
	float *out)
{
	out[0] = in1[0] * in2[3] + in1[3] * in2[0] + in1[2] * in2[1] - in1[1] * in2[2];
	out[1] = in1[1] * in2[3] - in1[2] * in2[0] + in1[3] * in2[1] + in1[0] * in2[2];
	out[2] = in1[2] * in2[3] + in1[1] * in2[0] - in1[0] * in2[1] + in1[3] * in2[2];
	out[3] = in1[3] * in2[3] - in1[0] * in2[0] - in1[1] * in2[1] - in1[2] * in2[2];
}

extern const mat4x4 identityMatrix44;

double AngleNormalize180(float angle);
double AngleNormalize360(float angle);
double AngleDelta(float angle1, float angle2);
float random();
float crandom();
unsigned int Vec3PackUnitVecWithAlpha(const float *value);
void GaussianRandom(float *f0, float *f1);
float LinearTrack(
	float target,
	float current,
	float rate,
	float deltaTime);
float DiffTrack(
	float target,
	float current,
	float rate,
	float deltaTime);
int VecNCompareCustomEpsilon(
	const float v0[],
	const float v1[],
	float epsilon,
	int coordCount);
int Vec3MajorAxis(const float dir[3]);
void Vec3ProjectionCoords(
	const float *direction,
	int *xCoord,
	int *yCoord);
float Vec2Normalize(float v[2]);
float Vec3NormalizeTo(const float v[3], float out[3]);
float Vec2NormalizeTo(const float value[2], float output[2]);
void Vec3RotateTranspose(
	const float in[3],
	const mat3x3 &matrix,
	float out[3]);
float vectoyaw(const float vec[3]);
void PerpendicularVector(const float src[3], float dst[3]);
float PointToBoxDistSq(
	const float point[3],
	const float mins[3],
	const float maxs[3]);
int Vec3IsNormalized(const float value[3]);
int Vec4IsNormalized(const float value[4]);
float Vec4Normalize(float value[4]);
float DistanceFromLineSquared(
	const float point[3],
	const float dir[3],
	const float lineOrigin[3]);
void ClosestApproachOfTwoLines(
	const float p1[3],
	const float dir1[3],
	const float p2[3],
	const float dir2[3],
	float *s,
	float *t);
void MatrixIdentity33(mat3x3 out);
void MatrixIdentity44(mat4x4 out);
void MatrixSet44(
	mat4x4 out,
	const float *origin,
	const mat3x3 axis,
	float scale);
void MatrixMultiply43(
	const mat4x3 in1,
	const mat4x3 in2,
	mat4x3 out);
void MatrixMultiply44(
	const mat4x4 in1,
	const mat4x4 in2,
	mat4x4 out);
void MatrixTranspose(const mat3x3 in, mat3x3 out);
void AnglesToAxis(const float angles[3], mat3x3 axis);
void MatrixTranspose44(const mat4x4 in, mat4x4 out);
void MatrixInverse(const mat3x3 in, mat3x3 out);
void MatrixInverse44(const mat4x4 &mat, mat4x4 &dst);
void MatrixTransformVector44(
	const float *vec,
	const float (*mat)[4],
	float *out);
void MatrixTransposeTransformVector(
	const float *in1,
	const mat3x3 in2,
	float *out);
void MatrixTransformVector43(
	const float *in1,
	const mat4x3 in2,
	float *out);
void ProjectPointOntoLine(
	const float lineOrigin[3],
	const float direction[3],
	const float point[3],
	float out[3]);
void ProjectPointOnPlane(
	const float *point,
	const float *normal,
	float *out);
int IsPosInsideArc(
	const float *pos,
	float posRadius,
	const float *arcOrigin,
	float arcRadius,
	float arcAngle0,
	float arcAngle1,
	float arcHalfHeight);
float PitchForYawOnNormal(float yaw, const float *normal);
void NearestPitchAndYawOnPlane(
	const float *angles,
	const float *normal,
	float *out);
void QuatToAxis(const float quat[4], mat3x3 axis);
void UnitQuatToAxis(const float quat[4], mat3x3 axis);
float QuatSinHalfAngleSq(const float quat[4]);
void AxisToQuat(const mat3x3 axis, float quat[4]);
void QuatMultiplyReverseInverse(
	const float *in1,
	const float *in2,
	float *out);
void QuatMultiplyReverseEquals(const float *in, float *inout);
void ConvertQuatToMat(const DObjAnimMat *mat, mat3x3 axis);
void QuatMultiplyEquals(const float *in, float *inout);
void MatrixTransformVectorQuatTransEquals(
	const DObjAnimMat *in,
	float *inout);
float AdjustFloatPrecision(float value);
double SnapFloatToGranularity(
	float value,
	float granularity,
	float epsilon);
bool CullBoxFromCone(
	const float *coneOrigin,
	const float *coneDirection,
	float cosHalfFov,
	const float *boxCenter,
	const float *boxHalfSize);
bool CullBoxFromSphere(
	const float *sphereOrigin,
	float radius,
	const float *boxCenter,
	const float *boxHalfSize);
bool CullBoxFromConicSectionOfSphere(
	const float *coneOrigin,
	const float *coneDirection,
	float cosHalfFov,
	float radius,
	const float *boxCenter,
	const float *boxHalfSize);
bool CullSphereFromCone(
	const float *coneOrigin,
	const float *coneDirection,
	float cosHalfFov,
	const float *sphereCenter,
	float radius);
float Vec2LengthSq(const float *value);
float Vec2Length(const float *value);
void FinitePerspectiveMatrix(
	mat4x4 mtx,
	float tanHalfFovX,
	float tanHalfFovY,
	float zNear,
	float zFar);
void InfinitePerspectiveMatrix(
	mat4x4 mtx,
	float tanHalfFovX,
	float tanHalfFovY,
	float zNear);
void OrthographicMatrix(
	mat4x4 mtx,
	float width,
	float height,
	float depth);
void MatrixForViewer(
	mat4x4 mtx,
	const float *origin,
	const mat3x3 axis);
unsigned int RandWithSeed(int *seed);
void Com_NoiseInit();
float Vec2DistanceSq(const float *p1, const float *p2);
void AnglesSubtract(
	const float *angles0,
	const float *angles1,
	float *out);
void ShrinkBoundsToHeight(float *mins, float *maxs);
unsigned char DirToByte(const float *direction);
extern "C" void GetRotatedBounds(
	const float bounds[2][3],
	const float origin[3],
	const float axis[3][3],
	float rotatedBounds[2][3]);
void AxisCopy(const float in[3][3], float out[3][3]);
int ProjectedWindingContainsCoplanarPoint(
	const float (*verts)[3],
	int vertCount,
	int x,
	int y,
	const float *point);
void Vec3Min(const float *a, const float *b, float *out);
void Vec3Max(const float *a, const float *b, float *out);
float ColorNormalize(const float *in, float *out);
void FastSinCos(float degrees, float *sine, float *cosine);
void AxisToAngles(const mat3x3 axis, float *angles);
/*
=============
Vec3Avg
=============
*/
inline void Vec3Avg(const float a[], const float b[], float out[])
{
	out[0] = (a[0] + b[0]) * 0.5f;
	out[1] = (a[1] + b[1]) * 0.5f;
	out[2] = (a[2] + b[2]) * 0.5f;
}

void AngleVectors(
	const float angles[3], float forward[3], float right[3], float up[3]);

#endif
