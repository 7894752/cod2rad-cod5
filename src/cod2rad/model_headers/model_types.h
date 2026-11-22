/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef MODEL_TYPES_H
#define MODEL_TYPES_H
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <float.h>
#include "dobj.h"
#include "xmodel.h"
#include "xsurface.h"
typedef unsigned int uint;
#include "../q_shared.h"
struct GfxPackedVertex
{
	float xyz[3];
	union
	{
		float binormalSign;
		XVertexColor legacyColor;
	};
	XVertexColor color;
	PackedTexCoords texCoord;
	PackedUnitVec normal, tangent;
};
struct XModelCollTri_s
{
	float plane[4], svec[4], tvec[4];
};
struct XModelCollSurf_s
{
	XModelCollTri_s *collTris;
	int numCollTris;
	float mins[3], maxs[3];
	int boneIdx, contents, surfFlags;
};
struct XModelSurfs
{
	XSurface *surfs;
	int partBits[4];
};
struct XModelConfigEntry
{
	char filename[1024];
	float dist;
};
struct XModelConfig
{
	XModelConfigEntry entries[MAX_LODS];
	float mins[3], maxs[3];
	int collLod;
	byte flags;
	char physicsPresetFilename[1024], physicsConstraintsFilename[1024];
};
struct HunkFileData
{
	void *data;
	HunkFileData *next;
	byte type;
	char name[1];
};
extern HunkFileData *g_hunkDataHash[1024];
extern int fs_loadStack, hunk_temp;
extern "C" void *Hunk_AllocateTempMemoryInternal(int);
extern "C" void Hunk_FreeTempMemory(void *);
void SL_RemoveRefToString(unsigned int);
#endif
