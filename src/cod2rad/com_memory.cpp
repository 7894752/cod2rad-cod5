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
#include "com_memory.h"
#include "universal/assertive.h"
#include "com_files.h"
#include "cmdlib.h"
typedef int psize_int;
#define PAGE_SIZE (4 * 1024)
#define HUNK_MAX_ALIGNMENT 4096

#define HUNK_MAGIC 0x89537892
#define HUNK_FREE_MAGIC 0x89537893

static unsigned char *s_hunkData = 0;
static int s_hunkTotal;
unsigned char g_largeLocalBuf[0x80000];
static hunkUsed_t hunk_high, hunk_low;
static fileData_s *com_fileDataHashTable[1024];

static hunkUsed_t *hunk_permanent, *hunk_temp;

void track_static_alloc_internal(void *ptr, int size, const char *name, int type);

void Hunk_AddAsset(XAssetHeader asset, AssetList *assetList);
extern "C" BOOL Z_TryVirtualCommitInternal(void *ptr, int size);
static BOOL Z_CheckVirtualCommitResult(BOOL result, int size);
extern "C" BOOL Z_VirtualCommitInternal(void *ptr, int size);
void Z_VirtualFreeInternal(void *ptr);
static __declspec(noreturn) void Z_MallocFailed(int size);
void *Z_TryMallocInternal(int size);
static void *Hunk_FindDataForFileInternal(int type, const char *name, int hash);
extern int fs_loadStack;
static unsigned char *s_origHunkData;
static fileData_s *com_hunkData;
enum
{
	BYTES_PER_MEGABYTE = 1024 * 1024,
	HUNK_TOTAL_SIZE = 192 * BYTES_PER_MEGABYTE,
	FILE_DATA_HASH_SIZE = sizeof(com_fileDataHashTable) / sizeof(com_fileDataHashTable[0])
};
void Hunk_Clear();
static void *Z_TryMallocGarbage(int size);
unsigned char *Hunk_AllocateTempMemoryHigh(int size);
extern "C" void *Z_TryVirtualAllocInternal(int size, const char *name);
void *Z_VirtualAllocInternal(int size, const char *name);
void *Hunk_AllocDebugMem(int size, const char *name);
void Hunk_FreeDebugMem(void *ptr);
static void Hunk_ClearData();
void Com_InitHunkMemory();
void Com_FreeHunkMemory();

/*
=============
TRACK_com_memory
=============
*/
static void TRACK_com_memory()
{
	track_static_alloc_internal(g_largeLocalBuf, sizeof(g_largeLocalBuf), "g_largeLocalBuf", 0);
}

/*
=============
Z_CheckVirtualCommitResult
=============
*/
static BOOL Z_CheckVirtualCommitResult(BOOL result, int size)
{
	if (result)
		return result;
	Com_Printf(CON_CHANNEL_SYSTEM, "Z_VirtualCommit: failed to allocate %d bytes\n", size);
	Com_Error(ERR_FATAL, "Z_VirtualCommit: EXE_ERR_OUT_OF_MEMORY");
}

/*
=============
Z_VirtualReserve
=============
*/
extern "C" void *Z_VirtualReserve(int size, const char *name)
{
	iassert(size > 0);
	return VirtualAlloc(0, size, (size > TOP_DOWN_THRESHOLD ? 0 : MEM_TOP_DOWN) | MEM_RESERVE, PAGE_READWRITE);
}

/*
=============
Z_TryVirtualCommitInternal
=============
*/
static BOOL Z_TryVirtualCommitInternal(void *ptr, int size)
{
	iassert(size >= 0);
	return VirtualAlloc(ptr, size, (size > TOP_DOWN_THRESHOLD ? 0 : MEM_TOP_DOWN) | MEM_COMMIT, PAGE_READWRITE) != 0;
}

/*
=================
Hunk_Clear

The server calls this before shutting down or loading a new map
=================
*/
void Hunk_Clear()
{
	hunk_low.permanent = 0;
	hunk_low.temp = 0;
	hunk_high.permanent = 0;
	hunk_high.temp = 0;
	hunk_permanent = &hunk_low;
	hunk_temp = &hunk_high;
}

/*
=============
Z_VirtualCommitInternal
=============
*/
extern "C" BOOL Z_VirtualCommitInternal(void *ptr, int size)
{
	iassert(size >= 0);
	return Z_CheckVirtualCommitResult(Z_TryVirtualCommitInternal(ptr, size), size);
}

/*
=============
Z_VirtualFreeInternal
=============
*/
void Z_VirtualFreeInternal(void *ptr)
{
	VirtualFree(ptr, 0, MEM_RELEASE);
}

/*
=============
Z_FreeInternal
=============
*/
extern "C" void Z_FreeInternal(void *ptr)
{
	free(ptr);
}

/*
=============
Z_TryMallocGarbage
=============
*/
static void *Z_TryMallocGarbage(int size)
{
	return malloc(size);
}

/*
=============
Z_TryMallocInternal
=============
*/
void *Z_TryMallocInternal(int size)
{
	void *memory = Z_TryMallocGarbage(size);
	if (memory)
		Com_Memset(memory, 0, size);
	return memory;
}

/*
=============
Z_MallocFailed
=============
*/
static __declspec(noreturn) void Z_MallocFailed(int size)
{
	Com_PrintError(CON_CHANNEL_SYSTEM, "Z_Malloc: failed to allocate %d bytes\n", size);
	Com_Error(ERR_FATAL, "Z_Malloc: EXE_ERR_OUT_OF_MEMORY");
}

/*
=============
Z_MallocInternal
=============
*/
extern "C" void *Z_MallocInternal(int size)
{
	void *memory = Z_TryMallocInternal(size);
	if (!memory)
		Z_MallocFailed(size);
	return memory;
}

/*
=============
CopyStringInternal
=============
*/
extern "C" char *CopyStringInternal(const char *in)
{
	char *out = (char *)Z_MallocInternal(strlen(in) + 1);
	strcpy(out, in);
	return out;
}

/*
=============
FreeStringInternal
=============
*/
extern "C" void FreeStringInternal(const char *inst)
{
	Z_FreeInternal((char *)inst);
}

/*
=============
Hunk_ClearDataFor
=============
*/
static void Hunk_ClearDataFor(
	fileData_s **pFileData,
	unsigned char *low,
	unsigned char *high)
{
	while (*pFileData)
	{
		fileData_s *fileData = *pFileData;
		if ((unsigned char *)fileData >= low &&
		    (unsigned char *)fileData < high)
		{
			*pFileData = fileData->next;
		}
		else
		{
			pFileData = &fileData->next;
		}
	}
}

/*
=============
Com_FreeHunkMemory
=============
*/
void Com_FreeHunkMemory()
{
	memset(com_fileDataHashTable, 0, sizeof(com_fileDataHashTable));
	VirtualFree(s_origHunkData, 0, MEM_RELEASE);
	s_origHunkData = 0;
	s_hunkData = 0;
	s_hunkTotal = 0;
	memset(&hunk_low, 0, sizeof(hunk_low));
	memset(&hunk_high, 0, sizeof(hunk_high));
}

/*
=============
Z_TryVirtualAllocInternal
=============
*/
extern "C" void *Z_TryVirtualAllocInternal(int size, const char *name)
{
	void *ptr;
	int allocationType;

	allocationType = (size > TOP_DOWN_THRESHOLD) ? 0 : MEM_TOP_DOWN;
	ptr = VirtualAlloc(
	    0,
	    size,
	    ((size > TOP_DOWN_THRESHOLD) ? 0 : MEM_TOP_DOWN) |
	        MEM_RESERVE,
	    PAGE_READWRITE);
	if (VirtualAlloc(
	        ptr,
	        size,
	        allocationType | MEM_COMMIT,
	        PAGE_READWRITE))
		return ptr;
	VirtualFree(ptr, 0, MEM_RELEASE);
	return 0;
}

/*
=============
Z_VirtualAllocInternal
=============
*/
void *Z_VirtualAllocInternal(int size, const char *name)
{
	void *buf;

	buf = Z_TryVirtualAllocInternal(size, name);
	if (!buf)
	{
		Com_Printf(CON_CHANNEL_SYSTEM, "Z_VirtualAlloc: failed to allocate %d bytes\n",
		           size);
		Com_Error(ERR_FATAL, "Z_VirtualAlloc: EXE_ERR_OUT_OF_MEMORY");
	}
	return buf;
}

/*
=============
Hunk_ClearData
=============
*/
static void Hunk_ClearData()
{
	unsigned char *low;
	unsigned char *high;
	unsigned int hash;

	low = s_hunkData + hunk_low.permanent;
	high = s_hunkData + s_hunkTotal - hunk_high.permanent;
	for (hash = 0; hash < FILE_DATA_HASH_SIZE; ++hash)
		Hunk_ClearDataFor(&com_fileDataHashTable[hash], low, high);
	Hunk_ClearDataFor(&com_hunkData, low, high);
}

/*
=============
Com_InitHunkMemory
=============
*/
void Com_InitHunkMemory()
{
	unsigned char *hunkData;

	if (fs_loadStack)
		Com_Error(ERR_FATAL, "Hunk initialization failed. File system load stack not zero");

	s_hunkTotal = HUNK_TOTAL_SIZE;
	hunkData = (unsigned char *)VirtualAlloc(0, s_hunkTotal, MEM_COMMIT, PAGE_READWRITE);
	s_hunkData = hunkData;
	if (!hunkData)
		Com_Error(ERR_FATAL, va("EXE_ERR_HUNK_ALLOC_FAILED%i", s_hunkTotal / BYTES_PER_MEGABYTE));

	hunk_low.permanent = 0;
	hunk_low.temp = 0;
	hunk_high.permanent = 0;
	hunk_high.temp = 0;
	s_origHunkData = hunkData;
	Hunk_ClearData();
}

/*
=============
Hunk_AllocAlign
=============
*/
unsigned char *Hunk_AllocAlign(
	unsigned int size,
	int alignment)
{
	unsigned char *buf;

	iassert(!(alignment & (alignment - 1)));
	iassert(alignment <= HUNK_MAX_ALIGNMENT);
	const int permanent = hunk_high.permanent + size;
	--alignment;
	const int alignedPermanent =
	    (permanent + alignment) & ~alignment;
	const int totalUsed = alignedPermanent + hunk_low.temp;
	hunk_high.permanent = alignedPermanent;
	hunk_high.temp = alignedPermanent;
	if (totalUsed > s_hunkTotal)
		Com_Error(ERR_DROP, "Hunk_AllocAlign failed on %i bytes (total %i MB, low %i MB, high %i MB)",
		          size,
		          s_hunkTotal / (1024 * 1024),
		          hunk_low.temp / (1024 * 1024),
		          hunk_high.temp / (1024 * 1024));

	buf = s_hunkData + s_hunkTotal - hunk_high.permanent;
	iassert(!(((psize_int)buf) & alignment));
	memset(buf, 0, size);
	return buf;
}

/*
=============
Hunk_AllocateTempMemoryHigh
=============
*/
unsigned char *Hunk_AllocateTempMemoryHigh(int size)
{
	unsigned char *buf;

	hunk_high.temp =
	    (hunk_high.temp + size + 16 - 1) &
	    ~(16 - 1);
	if (hunk_high.temp + hunk_low.temp > s_hunkTotal)
		Com_Error(ERR_DROP, "Hunk_AllocateTempMemoryHigh: failed on %i bytes (total %i MB, low %i MB, high %i MB)",
		          size,
		          s_hunkTotal / (1024 * 1024),
		          hunk_low.temp / (1024 * 1024),
		          hunk_high.temp / (1024 * 1024));

	buf = s_hunkData + s_hunkTotal - hunk_high.temp;
	iassert(!(((psize_int)buf) & 15));
	return buf;
}

/*
=============
Hunk_AllocLowAlign
=============
*/
unsigned char *Hunk_AllocLowAlign(
	unsigned int size,
	int alignment,
	const char *name,
	int type)
{
	unsigned char *buf;

	iassert(!(alignment & (alignment - 1)));
	iassert(alignment <= HUNK_MAX_ALIGNMENT);
	--alignment;
	hunk_low.permanent =
	    (hunk_low.permanent + alignment) & ~alignment;
	buf = s_hunkData + hunk_low.permanent;
	iassert(!(((psize_int)buf) & alignment));
	hunk_low.permanent += size;
	hunk_low.temp = hunk_low.permanent;
	if (hunk_high.temp + hunk_low.permanent > s_hunkTotal)
		Com_Error(ERR_DROP, "Hunk_AllocLowAlign failed on %i bytes (total %i MB, low %i MB, high %i MB)",
		          size,
		          s_hunkTotal / (1024 * 1024),
		          hunk_low.permanent / (1024 * 1024),
		          hunk_high.temp / (1024 * 1024));
	memset(buf, 0, size);
	return buf;
}

/*
=============
Hunk_FindDataForFileInternal
=============
*/
static void *Hunk_FindDataForFileInternal(int type, const char *name, int hash)
{

	for (fileData_s *item = com_fileDataHashTable[hash]; item; item = item->next)
		if (item->type == type && !I_stricmp(item->name, name))
			return item->data;
	return 0;
}

/*
=============
Hunk_FindDataForFile
=============
*/
extern "C" void *Hunk_FindDataForFile(int type, const char *name)
{
	int hash = FS_HashFileName(name, 1024);
	return Hunk_FindDataForFileInternal(type, name, hash);
}

/*
=============
Hunk_SetDataForFile
=============
*/
extern "C" const char *Hunk_SetDataForFile(int type, const char *name, void *data, void *(*alloc)(int))
{
	int hash = FS_HashFileName(name, 1024);
	iassert(!Hunk_FindDataForFileInternal( type, name, hash ));
	fileData_s *item = (fileData_s *)alloc(offsetof(fileData_s, name) + strlen(name) + 1);
	item->data = data;
	item->type = (byte)type;
	strcpy(item->name, name);
	item->next = com_fileDataHashTable[hash];
	com_fileDataHashTable[hash] = item;
	return item->name;
}

/*
=============
Hunk_AllocateTempMemoryInternal
=============
*/
extern "C" void *Hunk_AllocateTempMemoryInternal(int size)
{
	if (!s_hunkData)
		return Z_MallocInternal(size);
	const int previousTemp = hunk_low.temp;
	hunk_low.temp = (hunk_low.temp + 15) & ~15;
	unsigned char *buf = s_hunkData + hunk_low.temp;
	size += sizeof(hunkHeader_t);
	hunk_low.temp += size;
	if (hunk_high.temp + hunk_low.temp > s_hunkTotal)
		Com_Error(ERR_DROP, "Hunk_AllocateTempMemory: failed on %i bytes (total %i MB, low %i MB, high %i MB), needs %i more hunk bytes",
		          size, s_hunkTotal / BYTES_PER_MEGABYTE, hunk_low.temp / BYTES_PER_MEGABYTE, hunk_high.temp / BYTES_PER_MEGABYTE,
		          hunk_low.temp + hunk_high.temp - s_hunkTotal);
	iassert(!(((psize_int)buf) & 15));
	hunkHeader_t *header = (hunkHeader_t *)buf;
	header->magic = HUNK_MAGIC;
	header->size = hunk_low.temp - previousTemp;
	return header + 1;
}

/*
=============
Hunk_AddAsset
=============
*/
void Hunk_AddAsset(XAssetHeader asset, AssetList *assetList)
{
	assetList->assets[assetList->assetCount++] = asset;
}

/*
=============
DB_EnumXAssets_LoadObj
=============
*/
static void DB_EnumXAssets_LoadObj(int type, void(*func)(XAssetHeader, AssetList *), AssetList *assetList)
{
	for (int hash = 0; hash < FILE_DATA_HASH_SIZE; ++hash)
	{
		for (fileData_s *item = com_fileDataHashTable[hash]; item; item = item->next)
		{
			if (item->type == type)
			{
				XAssetHeader header;
				header.data = item->data;
				func(header, assetList);
			}
		}
	}
}

/*
=============
DB_GetAllXAssetOfType_LoadObj
=============
*/
static int DB_GetAllXAssetOfType_LoadObj(int type, XAssetHeader *assets, int maxCount)
{
	AssetList assetList;
	assetList.assetCount = 0;
	assetList.maxCount = maxCount;
	assetList.assets = assets;
	DB_EnumXAssets_LoadObj(type, Hunk_AddAsset, &assetList);
	return assetList.assetCount;
}

/*
==================
Hunk_FreeTempMemory
==================
*/
extern "C" void Hunk_FreeTempMemory(void *buf)
{
	if (!s_hunkData)
	{
		free(buf);
		return;
	}
	hunkHeader_t *hdr = (hunkHeader_t *)buf - 1;
	if (hdr->magic != HUNK_MAGIC)
		Com_Error(ERR_FATAL, "Hunk_FreeTempMemory: bad magic");
	hdr->magic = HUNK_FREE_MAGIC;
	iassert(hdr == (void *)( s_hunkData + ((hunk_low.temp - hdr->size + 15) & ~15) ));
	hunk_low.temp -= hdr->size;
}

/*
=============
Hunk_UserCreate
=============
*/
HunkUser *Hunk_UserCreate(int maxSize, const char *name, bool fixed, bool tempMem, bool debugMem, int type)
{
	HunkUser *user;

	iassert(!(maxSize % PAGE_SIZE));
	if (debugMem)
	{
		user = (HunkUser *)(VirtualAlloc(0, maxSize,
		    (maxSize > TOP_DOWN_THRESHOLD ? 0 : MEM_TOP_DOWN) | MEM_RESERVE, PAGE_READWRITE));
		Z_CheckVirtualCommitResult(VirtualAlloc(user,
		    offsetof(HunkUser, buf), MEM_TOP_DOWN | MEM_COMMIT, PAGE_READWRITE) != 0, offsetof(HunkUser, buf));
	}
	else
	{
		user = (HunkUser *)Z_VirtualReserve(maxSize, name);
		Z_CheckVirtualCommitResult(Z_TryVirtualCommitInternal(user, offsetof(HunkUser, buf)), offsetof(HunkUser, buf));
	}
	user->end = (int)user + maxSize;
	user->pos = ((int)user + offsetof(HunkUser, buf) + 31) & ~31;
	iassert(!(user->pos & 31));
	user->committed = (user->pos + 4095) & ~4095;
	user->maxSize = maxSize;
	user->current = user;
	user->fixed = fixed;
	user->name = name;
	user->tempMem = tempMem;
	user->debugMem = debugMem;
	user->type = type;
	iassert(!user->next);
	return user;
}

/*
=============
Hunk_AllocDebugMem
=============
*/
void *Hunk_AllocDebugMem(int size, const char *name)
{
	Com_Error(ERR_FATAL, "script debug info is not enabled");
}

/*
=============
Hunk_FreeDebugMem
=============
*/
void Hunk_FreeDebugMem(void *ptr)
{
	Com_Error(ERR_FATAL, "script debug info is not enabled");
}

/*
=============
Hunk_UserAlloc
=============
*/
void *Hunk_UserAlloc(HunkUser *user, int size, int alignment)
{
	iassert(!(alignment & (alignment - 1)));
	iassert(alignment <= HUNK_MAX_ALIGNMENT);
	--alignment;
	int alignedPosition, newPosition;
	HunkUser *current, *newCurrent;

	for (current = user->current;; current = newCurrent)
	{
		alignedPosition = (current->pos + alignment) & ~alignment;
		newPosition = alignedPosition + size;
		if (newPosition <= current->end)
			break;
		if (user->fixed)
			Com_Error(ERR_FATAL, "Hunk_UserAlloc: out of memory");
		newCurrent = Hunk_UserCreate(user->maxSize, user->name, false, user->tempMem, user->debugMem, user->type);
		user->current = newCurrent;
		current->next = newCurrent;
	}

	current->pos = newPosition;
	if (newPosition > current->committed)
	{
		int bytes = ((newPosition + 4096) & ~4095) - current->committed;
		if (user->debugMem)
		{
			Z_CheckVirtualCommitResult(VirtualAlloc((void *)current->committed,
			    bytes, (bytes > TOP_DOWN_THRESHOLD ? 0 : MEM_TOP_DOWN) | MEM_COMMIT, PAGE_READWRITE) != 0, bytes);
		}
		else
		{
			Z_CheckVirtualCommitResult(Z_TryVirtualCommitInternal((void *)current->committed, bytes), bytes);
		}
		current->committed += bytes;
	}
	return (void *)alignedPosition;
}

/*
=============
Hunk_UserDestroy
=============
*/
void Hunk_UserDestroy(HunkUser *user)
{
	HunkUser *current = user->next;
	while (current)
	{
		HunkUser *next = current->next;
		Z_VirtualFreeInternal(current);
		current = next;
	}
	Z_VirtualFreeInternal(user);
}

/*
=============
Hunk_CopyString
=============
*/
char *Hunk_CopyString(HunkUser *user, const char *in)
{
	int length = (int)strlen(in) + 1;
	char *copy = (char *)Hunk_UserAlloc(user, length, 1);
	strcpy(copy, in);
	return copy;
}
