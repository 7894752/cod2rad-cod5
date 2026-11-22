/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef LIGHTGRID_H
#define LIGHTGRID_H
#include <algorithm>
#include <stddef.h>
#include "cmdline.h"
#include "pointlight_types.h"
#include "qfiles.h"
#include "lightgrid_types.h"
#include "lightgrid_globals.h"
#include "rad_math_inlines.h"
#include "lighting_public.h"
#include "trace.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <float.h>
#include <limits.h>

struct GridSamplePoint
{
	unsigned short pos[3];
	bool valid;
	unsigned short colorsIndex;
	unsigned char primaryLight, needsTrace;
};
struct StaticModelGridPoint
{
	float xyz[3];
	StaticModelGridPoint *next;
};
union DiskGridPoint
{
	unsigned short xyz[3];
	struct
	{
		unsigned short x, y, z;
	};
};
struct VisCacheGridRecord
{
	int xyz[3];
	unsigned int other[3];
};
struct GridColorsCluster;
extern LightGridGlobals g_lightGridGlob;

extern "C" int primaryLightCount;



extern "C" LightGridHeader lightGridHeader;

extern unsigned int g_firstRegionHull[255], g_firstRegionAxis[255];
extern "C" unsigned char lightRegions[255];
extern "C" DiskLightRegionHull lightRegionHulls[2040];

extern "C" DiskPrimaryLight primaryLights[255];
extern "C" DiskLightRegionAxis lightRegionAxes[16320];
extern float g_gridBasis[56][3];


extern TraceHitResult FindLightingSamplesAndNormalFromPointInDirWithLength(
	const float[3], const float[3], float, bool, WeightedSample *, int *, float[3], float[3]);

extern "C" int lightGridColorCount, lightGridEntryCount, lightGridRowDataUsed;
extern int g_threadCount;
extern void BeginProgress(const char *);
extern void EndProgress();

struct GridColorsCluster
{
	unsigned int first, count, splitChannel;
	float splitValue, maxDeviation;
};
extern "C" GfxLightGridColors lightGridColors[65535];

extern "C" GfxLightGridEntry lightGridEntries[1048576];

extern "C" unsigned char lightGridRowData[262144];

struct LightGridRowHeader
{
	unsigned short firstColumn, columnCount, minZ, zCount;
	unsigned int firstEntry;
};


inline float LightGridDot3(const float *a, const float *b);

inline void ClearGridTraceExtents(TraceWork *work);


extern void AddStaticModelLightGridSample(const float origin[3]);
extern bool IsWorldSpacePointInLightGrid(const float point[3]);
extern void CalculateLightGrid(int threadCount);

#endif
