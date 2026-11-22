/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include "oldgrid.h"
#include "pointlight_types.h"
#include <stdio.h>
#include "bsp_local.h"
#include <new>
#include "oldgrid_pod.h"
#include "cmdline.h"

extern void PointOnSphereFromUniformDeviates(float, float, float[3]);
extern void UniformPointsOnSphere(unsigned int, void *, unsigned int);

struct pixel
{
	unsigned char bytes[4];
};
pixel lightgrid[1024][1024];
FILE *sOutput = NULL;
float hit_point[3], hit_normal[3];
// Stand-in for unknown original data, see docs/RECONSTRUCTION_NOTES.md (S7).
float hit_extra[5];

std::vector<RadPointLight *> sLights;
std::vector<GridLightInfo> sGridLightInfo;
std::vector<LightIndex> sLightIndices;
std::vector<GridPoint> sGridPoints;
std::vector<CellData> sCellData;
// Stand-in for unknown original code, see docs/RECONSTRUCTION_NOTES.md (S8).
std::allocator<GridLightInfo> s_gridLightInfoAllocator;

// One random unit direction per grid trace sample, uniformly distributed
// over the sphere.
static float (*AllocGridTraceDirections(int count))[3]
{
	float (*directions)[3] = new (std::nothrow) float[count][3];
	if (!directions)
		ErrorMsg("Couldn't allocate %i bytes for grid trace directions", count * sizeof(*directions));
	for (int i = 0; i < count; ++i)
	{
		float u = rand() / (RAND_MAX + 1.0);
		float v = rand() / (RAND_MAX + 1.0);
		PointOnSphereFromUniformDeviates(u, v, directions[i]);
	}
	UniformPointsOnSphere(count, directions, sizeof(*directions));
	return directions;
}

// Copies the finished grid into the BSP light grid lumps.
static void WriteLightGridData(const OldGridDiskData &grid);

/*
=============
StoreBuiltLightGrid2d
=============
*/
void StoreBuiltLightGrid2d(const OldGridDiskData &grid)
{
	PrintMsg("BuildLightGrid2d\n");
	if (grid.lightCount > sizeof(lightGrid2dLights) / sizeof(*grid.lights))
		ErrorMsg("BuildLightGrid2d: Too many lights (increase buffer size): %d", grid.lightCount);
	if (grid.indexCount > sizeof(lightGrid2dIndices) / sizeof(*grid.indices))
		ErrorMsg("BuildLightGrid2d: Too many indices (increase buffer size): %d", grid.indexCount);
	if (grid.pointCount > sizeof(lightGrid2dPoints) / sizeof(*grid.points))
		ErrorMsg("BuildLightGrid2d: Too many grid points (increase buffer size): %d", grid.pointCount);
	if (grid.cellCount > sizeof(lightGrid2dCells) / sizeof(*grid.cells))
		ErrorMsg("BuildLightGrid2d: Too many grid cells (increase buffer size): %d", grid.cellCount);
	WriteLightGridData(grid);
}

/*
=============
WriteLightGridData
=============
*/
static void WriteLightGridData(const OldGridDiskData &grid)
{
	PrintMsg("WriteLightGridData\n");
	CopyLightGridData(&grid, lightGrid2dLights, lightGrid2dIndices, lightGrid2dPoints, lightGrid2dCells);
	numLightGrid2dLights = grid.lightCount;
	numLightGrid2dIndices = grid.indexCount;
	numLightGrid2dPoints = grid.pointCount;
	numLightGrid2dCells = grid.cellCount;
}
