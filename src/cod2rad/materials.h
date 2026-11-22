/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#ifndef MATERIALS_H
#define MATERIALS_H
#include "r_image_types.h"
#include "cmdlib.h"
#include <new.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
typedef unsigned char byte;
#include "masked_material.h"
struct LoadedTechSet
{
	const char *name;
	unsigned platform;
	bool hasShadowMap, hasLit, hasEmissive;
	unsigned defaultPrepassType;
	const char *pixelShaderName, *vertexShaderName;
};
struct LoadedMaterial
{
	MaterialInfoRaw *material;
	const LoadedTechSet *techSet;
	unsigned platform;
};
extern "C" int FS_ReadFile(const char *, void **);
extern "C" void FS_FreeFile(void *);
__declspec(noreturn) void ErrorMsg(const char *, ...);

const LoadedMaterial *MtlRaw_Register(const char *name, unsigned platform);

#endif
