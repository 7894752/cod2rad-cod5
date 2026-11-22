/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Foobar; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/

#ifndef COM_MEMORY_H
#define COM_MEMORY_H
#include <windows.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include "q_shared.h"
struct hunkUsed_t
{
	int permanent, temp;
};
struct HunkUser
{
	HunkUser *current, *next;
	int maxSize, end, pos, committed;
	const char *name;
	unsigned char fixed;
	bool tempMem, debugMem;
	int type;
	unsigned char buf[1];
};
struct fileData_s
{
	void *data;
	fileData_s *next;
	unsigned char type;
	char name[1];
};
struct hunkHeader_t
{
	unsigned int magic;
	int size;
	const char *name;
	int dummy;
};
enum
{
	TOP_DOWN_THRESHOLD = 0x20000
};

typedef unsigned char byte;
union XAssetHeader
{
	void *data;
	unsigned int raw;
};
struct AssetList
{
	int assetCount, maxCount;
	XAssetHeader *assets;
};
extern "C"
{
	void *Z_VirtualReserve(int, const char *);
	void Z_FreeInternal(void *);
	void *Z_MallocInternal(int);
	char *CopyStringInternal(const char *);
	void *Hunk_FindDataForFile(int, const char *);
	const char *Hunk_SetDataForFile(int, const char *, void *, void *(*)(int));
	void *Hunk_AllocateTempMemoryInternal(int);
	void Hunk_FreeTempMemory(void *);
}
/*
========================
Z_Malloc
========================
*/
inline void *Z_Malloc(int size)
{
	return Z_MallocInternal(size);
}
/*
========================
Z_Free
========================
*/
inline void Z_Free(void *ptr)
{
	Z_FreeInternal(ptr);
}
#define TRACK_MISC_SWAP 3

HunkUser *Hunk_UserCreate(int, const char *, bool, bool, bool, int);
void *Hunk_UserAlloc(HunkUser *, int, int);
void Hunk_UserDestroy(HunkUser *);
char *Hunk_CopyString(HunkUser *, const char *);

extern "C" void FreeStringInternal(const char *inst);

#endif
