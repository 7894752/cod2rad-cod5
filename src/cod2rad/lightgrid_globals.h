/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef LIGHTGRID_GLOBALS_H
#define LIGHTGRID_GLOBALS_H

struct GridSamplePoint;
struct GfxLightGridColors;
struct GridColorsCluster;
struct StaticModelGridPoint;

struct LightGridGlobals
{
	unsigned int pointCount, maxPoints;
	GridSamplePoint *points;
	GfxLightGridColors *colors;
	unsigned int clusterCount;
	GridColorsCluster *clusters;
	unsigned int *colorMapping;
	int staticModelPointCount;
	StaticModelGridPoint *staticModelPoints;
	float colorScale[3], sampleScale;
	float (*sampleDirections)[3];
};

#endif
