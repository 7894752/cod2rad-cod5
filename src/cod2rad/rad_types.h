/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef RAD_TYPES_H
#define RAD_TYPES_H
#include "pointlight_types.h"
typedef unsigned char byte;
typedef unsigned int uint;
typedef unsigned __int64 uint64;
typedef float vec3_t[3];
union LightingSampleIndex
{
	uint packed;
	struct
	{
		uint s : 9;
		uint t : 9;
		uint lightmapIndex : 5;
		uint directionIndex : 9;
	} fields;
};
struct LightTransfer
{
	LightingSampleIndex sampleIndex;
	float weight;
};
struct DirectLightTransport
{
	float energy[3], direction[3];
};
#include "lighting_public.h"
struct RadiositySample
{
	float direction[3], radius;
};
struct BlockAllocatorFreeList
{
	uint blocks;
	BlockAllocatorFreeList *next;
};
struct BlockAllocator
{
	uint itemBytes, blockMask, blockShift, smallListCount;
	BlockAllocatorFreeList *largeFree;
	BlockAllocatorFreeList **smallFree;
	uint poolTotal, used;
	byte *buffer;
};
#include "masked_material.h"
#include "trace.h"

struct SuppressedSampleRange
{
	uint64 key;
	int count;
};
struct LightmapPixel
{
	byte b, g, r, a;
};
#endif
