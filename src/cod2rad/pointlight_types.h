/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#ifndef POINTLIGHT_TYPES_H
#define POINTLIGHT_TYPES_H

enum LightInfluenceType
{
	LIGHT_INFLUENCE_NONE,
	LIGHT_INFLUENCE_PRIMARY,
	LIGHT_INFLUENCE_DIRECT,
	LIGHT_INFLUENCE_COINCIDENT
};
enum TraceHitResult
{
	TRACE_NO_SAMPLE,
	TRACE_BACKFACE_UNDERGROUND,
	TRACE_BACKFACE_OTHER,
	TRACE_SKY,
	TRACE_LIGHTING_SAMPLES
};

struct RadLightImage
{
	int width, height;
	float (*pixels)[3];
};
struct RadLightDef
{
	const char *name;
	RadLightImage image;
};
struct RadPointLight
{
	int primaryLightIndex;
	float origin[3], radius, distanceScale, color[3];
	RadLightDef *def;
	bool isSpot;
	float direction[3], cosOuter, coneScale, coneBias;
	int exponent;
};
struct _plGlob
{
	int defCount;
	RadLightDef defs[64];
	int lightCount;
	RadPointLight lights[2048];
};

#endif
