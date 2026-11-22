/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef OLDGRID_POD_H
#define OLDGRID_POD_H
#ifndef __cplusplus
typedef unsigned char bool;
typedef struct RadLightImage RadLightImage;
typedef struct RadLightDef RadLightDef;
typedef struct RadPointLight RadPointLight;
typedef struct _plGlob _plGlob;
#endif
#include "pointlight_types.h"

struct OldGridDiskData
{
	const unsigned char (*lights)[32];
	const unsigned char (*indices)[8];
	const unsigned char (*points)[24];
	const unsigned char (*cells)[56];
	unsigned lightCount, indexCount, pointCount, cellCount;
};

#ifdef __cplusplus
extern "C" {
#endif
RadPointLight sun;
void CopyLightGridData(const struct OldGridDiskData *grid,
	unsigned char *lights, unsigned char *indices,
	unsigned char *points, unsigned char *cells);
#ifdef __cplusplus
}
#endif
#endif
