/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#ifndef LIGHTING_GLOBALS_H
#define LIGHTING_GLOBALS_H

#define LMAP_WIDTH_MIN 512
#define LMAP_HEIGHT_MIN 512
#define LMAP_WIDTH_MAX 1024
#define LMAP_HEIGHT_MAX 1024

struct LightingSample;
struct LightingSampleVars;
struct SuppressedSampleRange;

struct LightingGlobals
{
	void(*usefulSampleCallback)(LightingSample *, int);
	void(*sampleCoordCallback)(int, int, int, int);
	void(*wholeLightmapCallback)(LightingSample *, int, int);
	int numPointLightsPlusTwo;
	int lmapCount;
	LightingSample *lmapDefs;
	int totalSampleCount;
	int usefulSampleCount;
	LightingSampleVars *sampleVars;
	float *skyInfluenceArray;
	unsigned int basisDirCount;
	float (*basisDirs)[3];
	int threadLastSuppressed[4];
	int suppressedRangeCount;
	SuppressedSampleRange *suppressedRanges;
};

#endif
