/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef COMPILE_H
#define COMPILE_H
#include <windows.h>
#include "lighting_globals.h"
#include "rad_types.h"
#include "pointlight_types.h"
#include "lighting_public.h"
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <intrin.h>
#include <float.h>
#include <math.h>
#include "rad_math_inlines.h"
extern "C"
{
	extern int numLitTriangles;

	extern GfxWorldVertex diskGfxVertices[2][589824];
}
float Vec2Normalize(float[2]);
void CalculateGroundLightingForAllStaticModels();
void CalculateLightGrid(int);

void InitProgress();

#include "model_headers/rad_options.h"

__inline void VectorMA(const float *a, float scale, const float *b, float *out)
{
	out[0] = a[0] + scale * b[0];
	out[1] = a[1] + scale * b[1];
	out[2] = a[2] + scale * b[2];
}

__inline void Vec2MA(const float *a, float scale, const float *b, float *out)
{
	out[0] = scale * b[0] + a[0];
	out[1] = scale * b[1] + a[1];
}

inline void GatherSurfaceIncidentEnergyForLightFromDir(const float[3], const float[3], float[][3]);
void AddLightingForBasisDirs(const LightingSampleVars *, float[][3]);
void AddSimpleLightmapLighting(const LightingSampleVars *, float[3]);
void ApplySkyLightingToSampleVars(LightingSampleVars *);
void Compile(int);
TraceHitResult FindLightingSamplesAndNormalFromPointInDirWithLength(const float[3], const float[3], float, bool, WeightedSample *, int *, float[3], float[3]);
bool FindLightingTransfers(int, int, const float[3], const float[3], const float[3], const float[3][3], float, float, LightingSubSample *);

#include "thread_inlines.h"
#include "lighting.h"

#endif
