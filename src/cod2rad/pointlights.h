/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef POINTLIGHTS_H
#define POINTLIGHTS_H
#include "r_image_types.h"
#include "rad_types.h"
#include "pointlight_types.h"
#include "rad_math_inlines.h"
extern "C" int primaryLightCount;
extern __declspec(noreturn) void ErrorMsg(const char *, ...);
extern bool R_GetLightDefImages(const char *, GfxRawImage *);
extern void DegammaColor(float[3]);
void AddPointLight(int, const float[3], float, const float[3], const char *);
void AddSpotLight(int, const float[3], float, const float[3], const char *, const float[3], float, float, int);
int GetPointLightCount();
LightInfluenceType PointLightEvaluatePoint(int, int, const float[3], const float[3], const float[3], const float[3], float[3], float[3], float *);
float GetPrimaryLightAttenuation(int, const float[3], const float[3]);

extern _plGlob pointLightGlob;

#endif

#include "model_headers/rad_options.h"
