/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef SCRIPT_TYPES_H
#define SCRIPT_TYPES_H
#include <stddef.h>
#include "../q_shared.h"
enum
{
	MT_NODE_SIZE = 12,
	MT_SIZE = 0xC0000,
	STRINGLIST_SIZE = 20000,
	MEMORY_NODE_BITS = 16,
	MEMORY_NODE_COUNT = 65536,
	NUM_BUCKETS = 256
};
struct scrMemTreePub_t
{
	char *mt_buffer;
};
extern scrMemTreePub_t scrMemTreePub;
struct MemoryNode
{
	unsigned short prev, next;
	unsigned int padding[2];
};
struct __declspec(align(128)) scrMemTreeGlob_t
{
	MemoryNode nodes[MEMORY_NODE_COUNT];
	unsigned char leftBits[256], numBits[256], logBits[256];
	unsigned short head[17];
	int totalAlloc, totalAllocBuckets;
};
struct scrMemTreeDebugGlob_t
{
	unsigned char mt_usage[65536], mt_usage_size[65536];
};
typedef unsigned int scr_string_t;
struct RefString
{
	union
	{
		struct
		{
			unsigned int refCount : 16;
			unsigned int user : 8;
			unsigned int byteLen : 8;
		};
		volatile unsigned int data;
	};
	char str[1];
};
union HashEntryValue
{
	unsigned int prev, str;
};
struct HashEntry
{
	unsigned int status_next;
	HashEntryValue u;
};
struct __declspec(align(128)) scrStringGlob_t
{
	HashEntry hashTable[STRINGLIST_SIZE];
	bool inited;
	HashEntry *nextFreeEntry;
};
#endif
