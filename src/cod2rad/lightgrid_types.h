/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef LIGHTGRID_TYPES_H
#define LIGHTGRID_TYPES_H

struct LightGridHeader
{
	unsigned short mins[3], maxs[3];
	int rowAxis, colAxis;
	unsigned short rowDataStart[8192];
};

bool IsWorldSpacePointInLightGrid(const float point[3]);
void AddStaticModelLightGridSample(const float origin[3]);

enum GfxLightType
{
	GFX_LIGHT_TYPE_NONE = 0,
	GFX_LIGHT_TYPE_DIR = 1,
	GFX_LIGHT_TYPE_SPOT = 2,
	GFX_LIGHT_TYPE_OMNI = 3,
	GFX_LIGHT_TYPE_COUNT = 4,
	GFX_LIGHT_TYPE_DIR_SHADOWMAP = 4,
	GFX_LIGHT_TYPE_SPOT_SHADOWMAP = 5,
	GFX_LIGHT_TYPE_OMNI_SHADOWMAP = 6,
};

struct DiskPrimaryLight
{
	unsigned char type, canUseShadowMap, unused0[2];
	signed char priority;
	unsigned char unused1[3];
	float color[3], dir[3], origin[3], radius, cosHalfFovOuter, cosHalfFovInner;
	unsigned int exponent;
	float rotationLimit, translationLimit;
	char defName[64];
};

#endif
