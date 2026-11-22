/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef LIGHTING_PUBLIC_H
#define LIGHTING_PUBLIC_H

#include "qfiles.h"

#define LIGHTMAP_NONE 31

union LightingSampleIndex;
struct LightTransfer;
struct DirectLightTransport;
struct LightingSampleVars
{
	float *skyInfluences;
	float primaryVisibility[2][2], color[3], incidentLight[3];
	float unscatteredIncidentLight[2][3], coincidentLight[3];
	unsigned char validSubsamples;
	unsigned short directTransportCount;
	DirectLightTransport *directTransport;
	unsigned int bouncedTransportCount;
	LightTransfer *bouncedTransport;
	float primaryLightColor[3];
};
struct LightingSample
{
	LightingSampleVars *vars;
	float area, subarea[2][2];
};
struct LightingSubSample
{
	LightingSample *sample;
	int x, y;
};






struct WeightedSample
{
	int lightmapIndex, primaryLightIndex, s, t;
	float weight;
	LightingSample *sample;
};

struct MaskedMaterial;

struct LitTriangle
{
	unsigned int indices[3];
	vec3_t normal;
	const MaskedMaterial *material;
	unsigned short modelIndex;
	byte primaryLightIndex, lightmapIndex, type, castsShadow;
};

#endif
