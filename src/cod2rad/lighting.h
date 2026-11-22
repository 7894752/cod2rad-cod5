/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef LIGHTING_H
#define LIGHTING_H
#include "lighting_globals.h"
#include "rad_types.h"
#include "lighting_public.h"
#include "pointlight_types.h"
#include "rad_math_inlines.h"
#include "thread_inlines.h"
#include <stdio.h>
#include <stddef.h>
extern "C"
{
	extern int workIndex, workCount, progressCount;
	extern int numLightBytes, numSimpleLightmapBytes, numLitTriangles;
	extern int diskVertCount[2];
	extern byte simpleLightmapBytes[25165824];
	extern byte lightBytes[97517568];
	extern GfxWorldVertex diskGfxVertices[2][589824];
}
// Typed views of BSP-owned storage.
#define diskLightmapPixels (*(LightmapPixel(*)[24379392])lightBytes)

extern void AddLightingForBasisDirs(const LightingSampleVars *, float[][3]);
extern void AddSimpleLightmapLighting(const LightingSampleVars *, float[3]);
extern void ForEachUsefulLightingSample(void(*)(LightingSample *, int), int);
void LightingSampleAreasFinished();
void InitBasisDirs();
void DegammaColor(float *const);
float GammaCorrect(float);
void ReadLightmapSample_Secondary(int, int, int, const float *const, float *const);
void InitBleeding();
void SaveForRelight();
bool LoadForRelight();
bool WasSuppressedLightingSubSample(int, int);
void RememberSuppressedLightingSubSample(int, int, int);

void RegisterLightmap(int lmapIndex);
void InitLightingSamples();
extern "C" LightingSampleVars *GetLightingSampleVarsForIndex(LightingSampleIndex index);
LightingSample *GetLightingSample(int lmapIndex, int s, int t);
void GetLightingSubSample(int lightmap, float u, float v, LightingSubSample *out);
void LightingSampleColorsFinished();
float Degamma(float color);
void GammaCorrectColor(float color[3]);
void WeightedTraceProduct(float *dst, const LightingSampleVars *src);
void GatherSurfaceIncidentEnergyForLightFromDir(const float energy[3], const float direction[3], float out[][3]);
void AccumulateSimpleDirectionalLight(float color[3], const float energy[3], const float direction[3]);
unsigned char EncodeFloatInByte(float f);
float ReadLightmapSample_Primary(int lightmap, int s, int t);
void AdjustLightingContrast(int sampleCount, int baseIndex, float colors[][3]);
void NormalizeLightTransfers(int threads);
void FindBleeding(int threads);
void ApplySkyLighting(int threads);
void BuildFinalLightmaps(int threads);

extern LightingGlobals lightingGlob;

#endif

#include "model_headers/rad_options.h"
