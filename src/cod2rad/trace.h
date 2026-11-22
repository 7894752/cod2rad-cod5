/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef TRACE_H
#define TRACE_H

#include "com_pack.h"

typedef float vec3_t[3];
struct LitTriangle;

enum TraceHitGeoType
{
	TRACE_HIT_WORLD_GEO,
	TRACE_HIT_MODEL_GEO
};

union TraceHitGeo
{
	const LitTriangle *world;
	bool modelFlipped;
};

struct TraceHit
{
	TraceHitGeoType geoType;
	TraceHitGeo geometry;
	float barycentric[2], fraction;
	unsigned int sampleMask;
};

struct TraceOutput
{
	float fraction;
	unsigned int uniqueHitCount;
	TraceHit hits[31];
};

union float4
{
	float v[4];
	unsigned int u[4];
	PackedUnitVec unitVec[4];
};

class hybrid_vector
{
	float4 vec;

public:
	inline operator const vec3_t &() const
	{
		return *(const vec3_t *)vec.v;
	}

	inline operator vec3_t &()
	{
		return *(vec3_t *)vec.v;
	}

	inline float operator[](int index) const
	{
		return vec.v[index];
	}

	inline float &operator[](int index)
	{
		return vec.v[index];
	}
};

struct TraceExtents
{
	hybrid_vector start, end, invDelta;
};

void CM_CalcTraceExtents(TraceExtents *extents);
int CM_TraceBox(const TraceExtents *extents, const float mins[3], const float maxs[3], float fraction);
bool CM_TraceSphere(const TraceExtents *extents, const float origin[3], float radius, float fraction);

struct TraceInput : TraceExtents
{
	vec3_t delta;
	bool supersampleAlpha;
	vec3_t sampleCross0, sampleCross1;
};

struct TraceWork
{
	TraceInput input;
	TraceOutput out;
};

void TraceSetup(const float start[3], const float end[3], const float tangent[3], const float binormal[3], TraceWork *work);
void TraceWorld(TraceWork *trace);
float GetTraceVisibility(const TraceOutput *output);

#endif
