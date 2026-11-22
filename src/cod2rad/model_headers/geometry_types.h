/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef GEOMETRY_TYPES_H
#define GEOMETRY_TYPES_H

#include <windows.h>
#include "../lighting_globals.h"
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <float.h>
#include <new>
#include <intrin.h>
#include "rad_math_inlines.h"
#include "../polylib.h"
#include "lightgrid_types.h"
typedef unsigned char byte;
#include "rad_options.h"
#include "../masked_material.h"
#include "../geometry.h"
struct GridBspNode;
#include "lighting_public.h"
#include "../linearmapping.h"
extern "C"
{
	extern unsigned int numLitVerts;
	extern int diskVertCount[2];
	extern vec3_t litVerts[], mapBoundsMins, mapBoundsMaxs;
	extern GfxWorldVertex drawVerts[];
	extern int numLitTriangles, numbrushes, numnodes;
	extern LitTriangle litTriangles[];
	extern DiskBrush dbrushes[];
	extern DiskBrushSide dbrushsides[];
	extern DiskPlane dplanes[];
	extern dnode_t dnodes[];
	extern DiskLeaf dleafs[];
	extern unsigned short drawIndexes[2][1179648];
	extern orientation_t modelOrientations[0x3FFF];
	extern int *firstBrushSide;
	extern SmallHunk geometryHunks[4];
	extern float supersampleAlphaOffset[31][2];
	extern int triRefCount, triRefCapacity, lightingNodeCount, lightingLeafCount;
	extern const LitTriangle **triangleRefs;
	extern LightingBspNode *lightingNodes;
	extern LightingBspLeaf *lightingLeaves;
	extern float *triangleMins, *triangleMaxs, *trianglePlanes;
	extern int workIndex, workCount, progressCount;
	extern int sampleSubdivision;
	extern AreaCallback sampleCallback;
}

void InitProgress();
void ForEachQuantumSingleThreaded(void(*)(int, int));
void ForEachQuantumMultiThreaded(void(*)(int, int));
enum
{
	MAX_VERTS_PER_POLY = 10
};
void ForEach2dArea(float buffers[][MAX_VERTS_PER_POLY + 4][2], int, int, int, float, float, float, float, AreaCallback, void *);
#endif
