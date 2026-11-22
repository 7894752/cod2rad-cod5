/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "model_headers/geometry_types.h"
#include <stdarg.h>
#include "pointlight_types.h"
#include "lighting_public.h"
#include <stdio.h>
#include "model_headers/rad_options.h"
#include "universal/com_vector.h"
#include "model_headers/trace_extents_inlines.h"
#include "cmdline.h"
#include "bsp_local.h"
#include "pointlights.h"
#include "compile.h"
#include "lighting.h"


struct entity_t;
enum
{
	MAX_GROUND_MODEL_POINTS = 8,
	MAX_TRACE_HITS = 31,
	SAMPLES_PER_TEXEL = 4,
	MAX_GROUND_SAMPLES = MAX_GROUND_MODEL_POINTS * MAX_TRACE_HITS * SAMPLES_PER_TEXEL
};
struct GroundLitModel
{
	entity_t *entity;
	vec3_t origin;
	float traceLength;
	vec3_t normal;
	vec3_t points[MAX_GROUND_MODEL_POINTS];
	unsigned int pointCount;
	GroundLitModel *next;
};
extern "C"
{
	GroundLitModel *groundLitModels;
}


inline float GroundClamp(float value);
static void CalculateGroundLightingForStaticModel(const GroundLitModel *model);
static int GetGroundLitPrimaryLightIndex(const WeightedSample samples[], int sampleCount);
static void PackGroundLighting(char *buffer, int bufferSize, int primaryLight, float visibility, const float color[3]);
void AddStaticModelToGroundLitList(entity_t *entity, const float points[][3], unsigned int pointCount, const float origin[3], float traceLength, const float normal[3]);
static bool CalculateLightingFromBelow(const GroundLitModel *model, int *primaryLight, float *visibility, float color[3]);
void CalculateGroundLightingForAllStaticModels();

float GetGroundLitPrimaryLightAttenuation(int primary, const float point[3], const float normal[3]);

/*
=============
GetGroundLitPrimaryLightIndex
=============
*/
static int GetGroundLitPrimaryLightIndex(const WeightedSample samples[], int sampleCount)
{
	int primaryIndices[MAX_GROUND_SAMPLES];
	float weights[MAX_GROUND_SAMPLES];
	int strongest = 0;
	int primaryCount = 0;
	float maximumWeight = 0.0f;
	for (int i = 0; i < sampleCount; ++i)
	{
		int j;
		for (j = 0; j < primaryCount; ++j)
			if (primaryIndices[j] == samples[i].primaryLightIndex)
			{
				weights[j] += samples[i].weight;
				break;
			}
		if (j == primaryCount)
		{
			primaryIndices[j] = samples[i].primaryLightIndex;
			weights[j] = samples[i].weight;
			++primaryCount;
		}
		if (weights[j] > maximumWeight)
		{
			strongest = primaryIndices[j];
			maximumWeight = weights[j];
		}
	}
	return strongest;
}

/*
=============
GroundClamp
=============
*/
inline float GroundClamp(float value)
{
	if (value < 0.0f)
		return 0.0f;
	if (value > 1.0f)
		return 1.0f;
	return value;
}

/*
=============
CalculateLightingFromBelow
=============
*/
static bool CalculateLightingFromBelow(const GroundLitModel *model, int *primaryLight, float *visibility, float color[3])
{
	TraceWork trace;
	ClearTraceExtents(&trace);

	WeightedSample samples[MAX_GROUND_SAMPLES];
	vec3_t hitPoint, hitNormal, direction;
	float traceLength = model->traceLength + 4.0f;
	for (int axis = 0; axis < 3; ++axis)
		direction[axis] = -model->normal[axis];
	int sampleCount = 0;
	for (unsigned int i = 0; i < model->pointCount; ++i)
	{
		TraceSetup(model->origin, model->points[i], 0, 0, &trace);
		TraceWorld(&trace);
		if (GetTraceVisibility(&trace.out) < 0.1f)
			continue;

		int count;
		TraceHitResult traceResult = FindLightingSamplesAndNormalFromPointInDirWithLength(
		    model->points[i], direction, traceLength, false, &samples[sampleCount],
		    &count, hitPoint, hitNormal);
		if (traceResult >= TRACE_LIGHTING_SAMPLES)
			sampleCount += count;
	}

	if (sampleCount == 0)
		return false;

	int primary = GetGroundLitPrimaryLightIndex(samples, sampleCount);
	float totalWeight = 0.0f;
	*visibility = 0.0f;
	for (int axis = 0; axis < 3; ++axis)
		color[axis] = 0.0f;
	for (int i = 0; i < sampleCount; ++i)
	{
		if (samples[i].primaryLightIndex != primary)
			continue;
		totalWeight += samples[i].weight;
		*visibility += ReadLightmapSample_Primary(samples[i].lightmapIndex, samples[i].s, samples[i].t) * samples[i].weight;
		vec3_t secondary;
		ReadLightmapSample_Secondary(samples[i].lightmapIndex, samples[i].s, samples[i].t, hitNormal, secondary);
		Vec3Mad(color, samples[i].weight, secondary, color);
	}

	iassert(totalWeight > 0.0f);
	*visibility /= totalWeight;
	const double inverseWeight = 1.0 / totalWeight;
	Vec3Scale(color, inverseWeight, color);
	float attenuation = GetGroundLitPrimaryLightAttenuation(primary, hitPoint, hitNormal);
	*visibility = GroundClamp(GammaCorrect(*visibility) * attenuation);
	for (int axis = 0; axis < 3; ++axis)
		color[axis] = GroundClamp(color[axis]);
	*primaryLight = primary;
	return true;
}

/*
=============
PackGroundLighting
=============
*/
static void PackGroundLighting(char *buffer, int bufferSize, int primaryLight, float visibility, const float color[3])
{
	int red = EncodeFloatInByte(color[0] * 0.5f);
	int green = EncodeFloatInByte(color[1] * 0.5f);
	int blue = EncodeFloatInByte(color[2] * 0.5f);
	int encodedVisibility = EncodeFloatInByte(visibility);
	Com_sprintf(buffer, bufferSize, "%02x%02x%02x%02x%02x", red, green, blue, encodedVisibility, primaryLight);
}

/*
=============
CalculateGroundLightingForStaticModel
=============
*/
static void CalculateGroundLightingForStaticModel(const GroundLitModel *model)
{
	int primaryLight;
	float visibility;
	vec3_t color;
	char buffer[16];
	if (CalculateLightingFromBelow(model, &primaryLight, &visibility, color))
	{
		PackGroundLighting(buffer, sizeof(buffer), primaryLight, visibility, color);
		SetKeyValue(model->entity, "gndLt", buffer);
	}
}

/*
=============
AddStaticModelToGroundLitList
=============
*/
void AddStaticModelToGroundLitList(entity_t *entity, const float points[][3], unsigned int pointCount, const float origin[3], float traceLength, const float normal[3])
{
	GroundLitModel *model = new (std::nothrow) GroundLitModel;
	if (!model)
		ErrorMsg("Out of memory on ground lit model");
	model->entity = entity;
	for (int axis = 0; axis < 3; ++axis)
		model->origin[axis] = origin[axis];
	for (int axis = 0; axis < 3; ++axis)
		model->normal[axis] = normal[axis];
	model->traceLength = traceLength;
	memcpy(model->points, points, pointCount * sizeof(vec3_t));
	model->next = groundLitModels;
	model->pointCount = pointCount;
	groundLitModels = model;
}

/*
=============
GetGroundLitPrimaryLightAttenuation
=============
*/
float GetGroundLitPrimaryLightAttenuation(int primary, const float point[3], const float normal[3])
{
	if (primary == options.sunPrimaryLightIndex)
		return GroundClamp(Vec3Dot(normal, options.sunDirection));
	if (!primary)
		return 0.0f;
	return GetPrimaryLightAttenuation(primary, point, normal);
}

/*
=============
CalculateGroundLightingForAllStaticModels
=============
*/
void CalculateGroundLightingForAllStaticModels()
{
	while (groundLitModels)
	{
		GroundLitModel *model = groundLitModels;
		CalculateGroundLightingForStaticModel(model);
		groundLitModels = model->next;
		delete model;
	}
}
