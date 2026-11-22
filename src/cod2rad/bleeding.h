/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef BLEEDING_H
#define BLEEDING_H
#include "lighting_globals.h"
// Shared lightmap bleeding helpers.
#include <string.h>
typedef unsigned char byte;
extern __declspec(noreturn) void ErrorMsg(const char *, ...);
void Lmap_FindBilinearBleeding(int threads);
void Lmap_InitBilinearBleeding(int count);
float Lmap_GetBleedWeight_Primary(int lightmap, int s, int t, int neighborS, int neighborT);
float Lmap_GetBleedWeight_Secondary(int lightmap, int s, int t, int neighborS, int neighborT);
float Lmap_GetBleedWeight_SimpleLightmap(int lightmap, int s, int t, int neighborS, int neighborT);
#endif
