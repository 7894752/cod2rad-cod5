/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include "scr_stringlist.h"
#include "universal/assertive.h"
#include <string.h>
#include "cmdlib.h"

static const char *mt_type_names[] = {
	"empty",
	"thread",
	"vector",
	"notetrack",
	"anim tree",
	"small anim tree",
	"external",
	"temp",
	"surface",
	"anim part",
	"model part",
	"model part map",
	"duplicate parts",
	"model list",
	"script parse",
	"script string",
	"class",
	"tag info",
	"animscripted",
	"config string",
	"debugger string",
	"debugger string",
	"generic",
};

scrMemTreePub_t scrMemTreePub;
static scrMemTreeGlob_t scrMemTreeGlob;
static scrMemTreeDebugGlob_t scrMemTreeDebugGlob;

static int MT_GetSubTreeSize(int nodeNum);
void track_static_alloc_internal(void *ptr, int size, const char *name, int type);

static void MT_InitBits();
static int MT_GetScore(int node);
static void MT_AddMemoryNode(int newNode, int size);
static bool MT_RemoveMemoryNode(
	int oldNode,
	int size);
static void MT_RemoveHeadMemoryNode(int size);
static void TRACK_scr_memorytree();
static __declspec(noreturn) void MT_Error(const char *funcName, int numBytes);
void MT_DumpTree();
static int MT_GetSize(int numBytes);
void *MT_Alloc(int numBytes, int type);
void MT_Free(void *p, int numBytes);

/*
=============
MT_InitBits
=============
*/
static void MT_InitBits()
{
	for (int i = 0; i < NUM_BUCKETS; ++i)
	{
		int bits = 0;
		int temp;
		for (temp = i; temp; temp >>= 1)
		{
			if (temp & 1)
				++bits;
		}
		scrMemTreeGlob.numBits[i] = (unsigned char)bits;

		for (bits = 8; i & ((1 << bits) - 1); --bits)
		{
		}
		scrMemTreeGlob.leftBits[i] = (unsigned char)bits;

		bits = 0;
		for (temp = i; temp; temp >>= 1)
		{
			++bits;
		}
		scrMemTreeGlob.logBits[i] = (unsigned char)bits;
	}
}

/*
=============
MT_GetScore
=============
*/
static int MT_GetScore(int node)
{
	int remaining = MEMORY_NODE_COUNT - node;
	unsigned int low = (unsigned char)remaining;
	unsigned int high = (unsigned char)(remaining >> 8);
	int baseScore = remaining - scrMemTreeGlob.numBits[high] - scrMemTreeGlob.numBits[low];
	int shift = scrMemTreeGlob.leftBits[low];
	if (low == 0)
		shift += scrMemTreeGlob.leftBits[high];
	return baseScore + (1 << shift);
}

/*
=============
MT_AddMemoryNode
=============
*/
static void MT_AddMemoryNode(int newNode, int size)
{
	int node;
	int nodeNum;
	int newScore;
	unsigned short *parentNode;
	int level;
	int score;
	parentNode = &scrMemTreeGlob.head[size];
	node = *parentNode;
	if (node)
	{
		newScore = MT_GetScore(newNode);
		nodeNum = 0;
		level = MEMORY_NODE_COUNT;
		do
		{
			iassert(newNode != node);
			score = MT_GetScore(node);
			iassert(score != newScore);
			if (score < newScore)
			{
				for (;;)
				{
					iassert(node == *parentNode);
					iassert(node != newNode);
					*parentNode = (unsigned short)newNode;
					scrMemTreeGlob.nodes[newNode] = scrMemTreeGlob.nodes[node];
					if (!node)
					{
						return;
					}
					level >>= 1;
					iassert(node != nodeNum);
					if (node < nodeNum)
					{
						parentNode = &scrMemTreeGlob.nodes[newNode].prev;
						nodeNum -= level;
					}
					else
					{
						parentNode = &scrMemTreeGlob.nodes[newNode].next;
						nodeNum += level;
					}
					newNode = node;
					node = *parentNode;
				}
			}

			level >>= 1;
			iassert(newNode != nodeNum);
			if (newNode < nodeNum)
			{
				parentNode = &scrMemTreeGlob.nodes[node].prev;
				nodeNum -= level;
			}
			else
			{
				parentNode = &scrMemTreeGlob.nodes[node].next;
				nodeNum += level;
			}
			node = *parentNode;
		} while (node);
	}

	*parentNode = (unsigned short)newNode;
	scrMemTreeGlob.nodes[newNode].prev = 0;
	scrMemTreeGlob.nodes[newNode].next = 0;
}

/*
=============
MT_RemoveMemoryNode
=============
*/
static bool MT_RemoveMemoryNode(
	int oldNode,
	int size)
{
	MemoryNode tempNodeValue;
	int node;
	MemoryNode oldNodeValue;
	int nodeNum;
	unsigned short *parentNode;
	int prevScore;
	int nextScore;
	int level;

	nodeNum = 0;
	level = MEMORY_NODE_COUNT;
	parentNode = &scrMemTreeGlob.head[size];
	for (node = *parentNode; node; node = *parentNode)
	{
		if (oldNode == node)
		{
			oldNodeValue = scrMemTreeGlob.nodes[oldNode];
			for (;;)
			{
				if (!oldNodeValue.prev)
				{
					oldNode = oldNodeValue.next;
					*parentNode = oldNode;
					if (!oldNode)
					{
						return true;
					}
					parentNode = &scrMemTreeGlob.nodes[oldNode].next;
				}
				else if (!oldNodeValue.next)
				{
					oldNode = oldNodeValue.prev;
					*parentNode = oldNode;
					parentNode = &scrMemTreeGlob.nodes[oldNode].prev;
				}
				else
				{
					prevScore = MT_GetScore(oldNodeValue.prev);
					nextScore = MT_GetScore(oldNodeValue.next);
					iassert(prevScore != nextScore);
					if (prevScore < nextScore)
					{
						oldNode = oldNodeValue.next;
						*parentNode = oldNode;
						parentNode = &scrMemTreeGlob.nodes[oldNode].next;
					}
					else
					{
						oldNode = oldNodeValue.prev;
						*parentNode = oldNode;
						parentNode = &scrMemTreeGlob.nodes[oldNode].prev;
					}
				}
				tempNodeValue = oldNodeValue;
				oldNodeValue = scrMemTreeGlob.nodes[oldNode];
				scrMemTreeGlob.nodes[oldNode] = tempNodeValue;
			}
		}

		if (oldNode == nodeNum)
			return false;
		level >>= 1;
		if (oldNode < nodeNum)
		{
			parentNode = &scrMemTreeGlob.nodes[node].prev;
			nodeNum -= level;
		}
		else
		{
			parentNode = &scrMemTreeGlob.nodes[node].next;
			nodeNum += level;
		}
	}
	return false;
}

/*
=============
MT_RemoveHeadMemoryNode
=============
*/
static void MT_RemoveHeadMemoryNode(int size)
{
	MemoryNode tempNodeValue;
	int oldNode;
	MemoryNode oldNodeValue;
	unsigned short *parentNode;
	int prevScore;
	int nextScore;

	parentNode = &scrMemTreeGlob.head[size];
	oldNodeValue = scrMemTreeGlob.nodes[*parentNode];
	for (;;)
	{
		if (!oldNodeValue.prev)
		{
			oldNode = oldNodeValue.next;
			*parentNode = oldNode;
			if (!oldNode)
			{
				return;
			}
			parentNode = &scrMemTreeGlob.nodes[oldNode].next;
		}
		else if (!oldNodeValue.next)
		{
			oldNode = oldNodeValue.prev;
			*parentNode = oldNode;
			parentNode = &scrMemTreeGlob.nodes[oldNode].prev;
		}
		else
		{
			prevScore = MT_GetScore(oldNodeValue.prev);
			nextScore = MT_GetScore(oldNodeValue.next);
			iassert(prevScore != nextScore);
			if (prevScore < nextScore)
			{
				oldNode = oldNodeValue.next;
				*parentNode = oldNode;
				parentNode = &scrMemTreeGlob.nodes[oldNode].next;
			}
			else
			{
				oldNode = oldNodeValue.prev;
				*parentNode = oldNode;
				parentNode = &scrMemTreeGlob.nodes[oldNode].prev;
			}
		}
		tempNodeValue = oldNodeValue;
		oldNodeValue = scrMemTreeGlob.nodes[oldNode];
		scrMemTreeGlob.nodes[oldNode] = tempNodeValue;
	}
}

/*
=============
MT_Init
=============
*/
void MT_Init()
{
	scrMemTreePub.mt_buffer = (char *)scrMemTreeGlob.nodes;
	MT_InitBits();

	for (int i = 0; i <= MEMORY_NODE_BITS; ++i)
	{
		scrMemTreeGlob.head[i] = 0;
	}
	scrMemTreeGlob.nodes[0].prev = 0;
	scrMemTreeGlob.nodes[0].next = 0;
	for (int i = 0; i < MEMORY_NODE_BITS; ++i)
	{
		MT_AddMemoryNode(1 << i, i);
	}
	scrMemTreeGlob.totalAlloc = 0;
	scrMemTreeGlob.totalAllocBuckets = 0;
	memset(scrMemTreeDebugGlob.mt_usage, 0, sizeof(scrMemTreeDebugGlob.mt_usage));
	memset(scrMemTreeDebugGlob.mt_usage_size, 0,
	       sizeof(scrMemTreeDebugGlob.mt_usage_size));
}

/*
=============
TRACK_scr_memorytree
=============
*/
static void TRACK_scr_memorytree()
{
	track_static_alloc_internal(&scrMemTreeGlob, sizeof(scrMemTreeGlob), "scrMemTreeGlob", 7);
	track_static_alloc_internal(&scrMemTreeDebugGlob, sizeof(scrMemTreeDebugGlob), "scrMemTreeDebugGlob", 0);
}

/*
=============
MT_NodeInfoString
=============
*/
static const char *MT_NodeInfoString(unsigned int nodeNum)
{
	int type = scrMemTreeDebugGlob.mt_usage[nodeNum];
	if (!type)
	{
		return "<FREE>";
	}
	return va("%s: '%s' (%d)", mt_type_names[type],
	          SL_DebugConvertToString(nodeNum),
	          scrMemTreeDebugGlob.mt_usage_size[nodeNum]);
}

/*
=============
MT_GetSubTreeSize
=============
*/
static int MT_GetSubTreeSize(int nodeNum)
{
	if (!nodeNum)
	{
		return 0;
	}
	MemoryNode *node = &scrMemTreeGlob.nodes[nodeNum];
	return MT_GetSubTreeSize(node->prev) + MT_GetSubTreeSize(node->next) + 1;
}

/*
=============
MT_DumpTree
=============
*/
void MT_DumpTree()
{
	int mt_type_usage[23];
	memset(mt_type_usage, 0, sizeof(mt_type_usage));

	Com_Printf(CON_CHANNEL_PARSERSCRIPT, "********************************\n");
	for (unsigned int nodeNum = 0; nodeNum < MEMORY_NODE_COUNT; ++nodeNum)
	{
		int type = scrMemTreeDebugGlob.mt_usage[nodeNum];
		if (type)
		{
			Com_Printf(CON_CHANNEL_PARSERSCRIPT, "%s\n", MT_NodeInfoString(nodeNum));
			mt_type_usage[type] += 1 << scrMemTreeDebugGlob.mt_usage_size[nodeNum];
		}
	}

	Com_Printf(CON_CHANNEL_PARSERSCRIPT, "********************************\n");
	for (int size = 0; size <= MEMORY_NODE_BITS; ++size)
	{
		int freeNodes = MT_GetSubTreeSize(scrMemTreeGlob.head[size]);
		Com_Printf(CON_CHANNEL_PARSERSCRIPT, "%d subtree has %d * %d = %d free buckets\n",
		           size, freeNodes, 1 << size, freeNodes * (1 << size));
	}

	Com_Printf(CON_CHANNEL_PARSERSCRIPT, "********************************\n");
	for (int type = 1; type < 23; ++type)
	{
		Com_Printf(CON_CHANNEL_PARSERSCRIPT, "'%s' allocated: %d\n", mt_type_names[type], mt_type_usage[type]);
	}

	Com_Printf(CON_CHANNEL_PARSERSCRIPT, "********************************\n");
	Com_Printf(CON_CHANNEL_PARSERSCRIPT, "total memory alloc buckets: %d (%d instances)\n",
	           scrMemTreeGlob.totalAllocBuckets, scrMemTreeGlob.totalAlloc);
	Com_Printf(CON_CHANNEL_PARSERSCRIPT, "total memory free buckets: %d\n",
	           MEMORY_NODE_COUNT - 1 - scrMemTreeGlob.totalAllocBuckets);
	Com_Printf(CON_CHANNEL_PARSERSCRIPT, "********************************\n");
}

/*
=============
MT_Error
=============
*/
static __declspec(noreturn) void MT_Error(const char *funcName, int numBytes)
{
	Com_Error(ERR_DROP, "%s: failed allocation of %d bytes for script usage", funcName, numBytes);
}

/*
=============
MT_GetSize
=============
*/
static int MT_GetSize(int numBytes)
{
	iassert(numBytes > 0);
	int numBuckets;

	if (numBytes < MEMORY_NODE_COUNT)
	{
		numBuckets = (numBytes + MT_NODE_SIZE - 1) / MT_NODE_SIZE - 1;
		if (numBuckets <= NUM_BUCKETS - 1)
		{
			return scrMemTreeGlob.logBits[numBuckets];
		}
		return scrMemTreeGlob.logBits[numBuckets >> 8] + 8;
	}
	MT_Error("MT_GetSize: max allocation exceeded", numBytes);
}

/*
=============
MT_AllocIndex
=============
*/
unsigned short MT_AllocIndex(int numBytes, int type)
{
	int nodeNum;
	int size;
	int newSize;

	size = MT_GetSize(numBytes);
	iassert(size >= 0 && size <= MEMORY_NODE_BITS);

	for (newSize = size;; ++newSize)
	{
		if (newSize > MEMORY_NODE_BITS)
		{
			MT_Error("MT_AllocIndex", numBytes);
		}
		nodeNum = scrMemTreeGlob.head[newSize];
		if (nodeNum)
		{
			break;
		}
	}
	MT_RemoveHeadMemoryNode(newSize);
	while (newSize != size)
	{
		--newSize;
		MT_AddMemoryNode(nodeNum + (1 << newSize), newSize);
	}
	iassert((nodeNum >= 0 && nodeNum < MEMORY_NODE_COUNT));
	++scrMemTreeGlob.totalAlloc;
	scrMemTreeGlob.totalAllocBuckets += 1 << size;
	iassert(type);
	iassert((!scrMemTreeDebugGlob.mt_usage[nodeNum]));
	iassert((!scrMemTreeDebugGlob.mt_usage_size[nodeNum]));
	scrMemTreeDebugGlob.mt_usage[nodeNum] = (unsigned char)type;
	scrMemTreeDebugGlob.mt_usage_size[nodeNum] = (unsigned char)size;
	return nodeNum;
}

/*
=============
MT_FreeIndex
=============
*/
void MT_FreeIndex(
	unsigned int nodeNum,
	int numBytes)
{
	int size = MT_GetSize(numBytes);

	--scrMemTreeGlob.totalAlloc;
	scrMemTreeGlob.totalAllocBuckets -= 1 << size;
	scrMemTreeDebugGlob.mt_usage[nodeNum] = 0;
	scrMemTreeDebugGlob.mt_usage_size[nodeNum] = 0;

	int lowBit = 1 << size;
	while (size != MEMORY_NODE_BITS && MT_RemoveMemoryNode(lowBit ^ nodeNum, size))
	{
		nodeNum &= ~lowBit;
		++size;
		lowBit = 1 << size;
	}
	MT_AddMemoryNode(nodeNum, size);
}

/*
=============
MT_Alloc
=============
*/
void *MT_Alloc(int numBytes, int type)
{
	return &scrMemTreeGlob.nodes[MT_AllocIndex(numBytes, type)];
}

/*
=============
MT_Free
=============
*/
void MT_Free(void *p, int numBytes)
{
	iassert(((MemoryNode *) p - scrMemTreeGlob.nodes >= 0 && (MemoryNode *) p - scrMemTreeGlob.nodes < MEMORY_NODE_COUNT));
	MT_FreeIndex((MemoryNode *) p - scrMemTreeGlob.nodes, numBytes);
}
