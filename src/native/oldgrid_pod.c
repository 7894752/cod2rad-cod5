/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "oldgrid_pod.h"
#include <string.h>

void CopyLightGridData(const struct OldGridDiskData *grid,
	unsigned char *lights, unsigned char *indices,
	unsigned char *points, unsigned char *cells)
{
	memcpy(lights, grid->lights, grid->lightCount * sizeof(*grid->lights));
	memcpy(indices, grid->indices, grid->indexCount * sizeof(*grid->indices));
	memcpy(points, grid->points, grid->pointCount * sizeof(*grid->points));
	memcpy(cells, grid->cells, grid->cellCount * sizeof(*grid->cells));
}
