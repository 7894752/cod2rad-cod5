/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "scr_stringlist.h"
#include "universal/assertive.h"
#include <limits.h>
#include <stdio.h>

static scrStringGlob_t scrStringGlob;

unsigned int GetLowercaseStringOfSize(const char *str, unsigned int user, unsigned int len, int type);
extern bool Sys_IsMainThread();

// Return the packed reference header after adjusting its count.
#define SL_ADJUST_REF_COUNT(refString, delta) (int)((refString)->data += (delta))

enum
{
	MAX_LOWERCASE_STRING = 8192
};

/*
=============
SL_AddUserInternal
=============
*/
static void SL_AddUserInternal(RefString *refStr, unsigned int user)
{
	if ((user & refStr->user) == 0)
	{
		refStr->data |= user << REF_STRING_USER_SHIFT;
		SL_ADJUST_REF_COUNT(refStr, 1);
	}
}

/*
=============
GetRefString
=============
*/
static RefString *GetRefString(scr_string_t stringValue)
{
#ifdef _DEBUG
	iassert(stringValue);
	iassert(stringValue * MT_NODE_SIZE < MT_SIZE);
#endif

	return (RefString *)(
	    scrMemTreePub.mt_buffer + MT_NODE_SIZE * stringValue);
}

/*
=============
SL_ConvertToString
=============
*/
const char *SL_ConvertToString(scr_string_t stringValue)
{
	if (stringValue)
	{
		return GetRefString(stringValue)->str;
	}

	return 0;
}

/*
=============
SL_GetLowercaseString_
=============
*/
unsigned int SL_GetLowercaseString_(
	const char *str,
	unsigned int user,
	int type)
{
	return GetLowercaseStringOfSize(str, user, strlen(str) + 1, type);
}

/*
=============
SL_GetLowercaseString
=============
*/
unsigned int SL_GetLowercaseString(const char *str, unsigned int user)
{
	return SL_GetLowercaseString_(str, user, MT_TYPE_EXTERNAL);
}

/*
=============
SL_ConvertToStringSafe
=============
*/
const char *SL_ConvertToStringSafe(scr_string_t stringValue)
{
	return stringValue ? GetRefString(stringValue)->str : "(NULL)";
}

/*
=============
SL_DebugConvertToString
=============
*/
const char *SL_DebugConvertToString(scr_string_t stringValue)
{
	if (!stringValue)
	{
		return "<NULL>";
	}

	RefString *refString = GetRefString(stringValue);
	const int len = (refString->byteLen - 1) & REF_STRING_LENGTH_MASK;
	const char *const str = refString->str;
	if (!str[len])
	{
		int i;
		for (i = 0; i < len; ++i)
		{
			if (!isprint((unsigned char)str[i]))
				break;
		}
		if (i == len)
			return str;
	}
	return "<BINARY>";
}

/*
=============
GetHashCode
=============
*/
static unsigned int GetHashCode(const char *str, unsigned int len)
{
	unsigned int hash;
	if (len < HASH_DIRECT_LENGTH_LIMIT)
	{
		hash = 0;
		while (len)
		{
			hash = (signed char)(*str++) + HASH_MULTIPLIER * hash;
			--len;
		}
		return hash % HASH_BUCKET_COUNT + 1;
	}
	return (len >> HASH_LONG_LENGTH_SHIFT) % HASH_BUCKET_COUNT + 1;
}

/*
=============
SL_Init
=============
*/
void SL_Init()
{
	unsigned int prev;
	unsigned int hash;

	MT_Init();

	scrStringGlob.hashTable[0].status_next = HASH_STAT_FREE;
	prev = 0;
	for (hash = 1; hash < STRINGLIST_SIZE; ++hash)
	{
		scrStringGlob.hashTable[hash].status_next = HASH_STAT_FREE;
		scrStringGlob.hashTable[prev].status_next |= hash;
		scrStringGlob.hashTable[hash].u.prev = prev;
		prev = hash;
	}
	scrStringGlob.hashTable[0].u.prev = prev;
	scrStringGlob.inited = true;
}

/*
=============
SL_GetStringOfSize
=============
*/
extern "C" unsigned int SL_GetStringOfSize(
	const char *str,
	unsigned int user,
	unsigned int len,
	int type)
{
	iassert(str);

	const unsigned int hash = GetHashCode(str, len);
	const unsigned int byteLen = (unsigned char)len;
	RefString *refStr = 0;
	unsigned int stringValue = 0;
	unsigned int prev;
	unsigned int next;
	unsigned int newIndex;
	HashEntry *entry = &scrStringGlob.hashTable[hash];
	HashEntry *newEntry;

	iassert(Sys_IsMainThread());

	if ((entry->status_next & HASH_STAT_MASK) == HASH_STAT_HEAD)
	{
		refStr = GetRefString(entry->u.str);
		if (refStr->byteLen == byteLen && !memcmp(refStr->str, str, len))
		{
			SL_AddUserInternal(refStr, user);
			iassert((entry->status_next & HASH_STAT_MASK) != HASH_STAT_FREE);
			stringValue = entry->u.str;
			iassert(refStr->str == SL_ConvertToString(stringValue));
			return stringValue;
		}

		prev = hash;
		newIndex = entry->status_next & HASH_NEXT_MASK;
		for (newEntry = &scrStringGlob.hashTable[newIndex];
		     newEntry != entry;
		     newEntry = &scrStringGlob.hashTable[newIndex])
		{
			iassert((newEntry->status_next & HASH_STAT_MASK) == HASH_STAT_MOVABLE);
			refStr = GetRefString(newEntry->u.str);
			if (refStr->byteLen == byteLen && !memcmp(refStr->str, str, len))
			{
				scrStringGlob.hashTable[prev].status_next =
				    (newEntry->status_next & HASH_NEXT_MASK) |
				    (scrStringGlob.hashTable[prev].status_next & HASH_STAT_MASK);
				HashEntry &head = scrStringGlob.hashTable[hash];
				newEntry->status_next =
				    (head.status_next & HASH_NEXT_MASK) |
				    (newEntry->status_next & HASH_STAT_MASK);
				head.status_next =
				    newIndex | (head.status_next & HASH_STAT_MASK);
				stringValue = newEntry->u.str;
				newEntry->u.str = head.u.str;
				head.u.str = stringValue;
				SL_AddUserInternal(refStr, user);
				iassert((newEntry->status_next & HASH_STAT_MASK) != HASH_STAT_FREE);
				iassert((entry->status_next & HASH_STAT_MASK) != HASH_STAT_FREE);
				iassert(refStr->str == SL_ConvertToString(stringValue));
				return stringValue;
			}
			prev = newIndex;
			newIndex = newEntry->status_next & HASH_NEXT_MASK;
		}

		newIndex = scrStringGlob.hashTable[0].status_next;
		if (!newIndex)
		{
			Com_Error(
			    ERR_DROP,
			    "exceeded maximum number of script strings (increase STRINGLIST_SIZE)\n");
		}

		stringValue = MT_AllocIndex(len + REF_STRING_HEADER_SIZE, type);
		newEntry = &scrStringGlob.hashTable[newIndex];
		iassert((newEntry->status_next & HASH_STAT_MASK) == HASH_STAT_FREE);
		const unsigned int newNext = newEntry->status_next & HASH_NEXT_MASK;
		scrStringGlob.hashTable[0].status_next = newNext;
		scrStringGlob.hashTable[newNext].u.prev = 0;
		newEntry->status_next =
		    (entry->status_next & HASH_NEXT_MASK) | HASH_STAT_MOVABLE;
		entry->status_next =
		    (newIndex & HASH_NEXT_MASK) | (entry->status_next & HASH_STAT_MASK);
		newEntry->u.str = entry->u.str;
	}
	else
	{
		if ((entry->status_next & HASH_STAT_MASK) == HASH_STAT_FREE)
		{
			stringValue = MT_AllocIndex(len + REF_STRING_HEADER_SIZE, type);
			prev = entry->u.prev;
			next = entry->status_next & HASH_NEXT_MASK;
			scrStringGlob.hashTable[prev].status_next =
			    next | (scrStringGlob.hashTable[prev].status_next & HASH_STAT_MASK);
			scrStringGlob.hashTable[next].u.prev = prev;
		}
		else
		{
			iassert((entry->status_next & HASH_STAT_MASK) == HASH_STAT_MOVABLE);
			next = entry->status_next & HASH_NEXT_MASK;
			for (prev = next;
			     (scrStringGlob.hashTable[prev].status_next & HASH_NEXT_MASK) != hash;
			     prev = scrStringGlob.hashTable[prev].status_next & HASH_NEXT_MASK)
			{
			}
			iassert(prev);
			newIndex = scrStringGlob.hashTable[0].status_next;
			if (!newIndex)
			{
				Com_Error(ERR_DROP, "exceeded maximum number of script strings\n");
			}

			stringValue = MT_AllocIndex(len + REF_STRING_HEADER_SIZE, type);
			newEntry = &scrStringGlob.hashTable[newIndex];
			iassert((newEntry->status_next & HASH_STAT_MASK) == HASH_STAT_FREE);
			const unsigned int newNext = newEntry->status_next & HASH_NEXT_MASK;
			scrStringGlob.hashTable[0].status_next = newNext;
			scrStringGlob.hashTable[newNext].u.prev = 0;
			scrStringGlob.hashTable[prev].status_next =
			    newIndex | (scrStringGlob.hashTable[prev].status_next & HASH_STAT_MASK);
			newEntry->status_next = next | HASH_STAT_MOVABLE;
			newEntry->u.str = entry->u.str;
		}
		iassert(!(hash & HASH_STAT_MASK));
		entry->status_next = hash | HASH_STAT_HEAD;
	}

	iassert(stringValue);
	entry->u.str = stringValue;
	refStr = GetRefString(stringValue);
	memcpy(refStr->str, str, len);
	refStr->user = user;
	iassert(refStr->user == user);
	refStr->refCount = 1;
	refStr->byteLen = byteLen;
	iassert((entry->status_next & HASH_STAT_MASK) != HASH_STAT_FREE);
	iassert(refStr->str == SL_ConvertToString(stringValue));
	return stringValue;
}

/*
=============
GetLowercaseStringOfSize
=============
*/
unsigned int GetLowercaseStringOfSize(
	const char *str, unsigned int user, unsigned int len, int type)
{
	char newStr[MAX_LOWERCASE_STRING];
	if (len > sizeof(newStr))
		Com_Error(ERR_DROP, "max string length exceeded: \"%s\"", str);
	for (unsigned int i = 0; i < len; ++i)
		newStr[i] = (char)tolower(str[i]);
	return SL_GetStringOfSize(newStr, user, len, type);
}

/*
=============
SL_GetStringForFloat
=============
*/
unsigned int SL_GetStringForFloat(float f)
{
	char tempString[128];
	sprintf(tempString, "%g", f);
	return SL_GetStringOfSize(tempString, 0, strlen(tempString) + 1, MT_TYPE_SCRIPT_STRING);
}

/*
=============
SL_GetStringForInt
=============
*/
unsigned int SL_GetStringForInt(int i)
{
	char tempString[128];
	sprintf(tempString, "%i", i);
	return SL_GetStringOfSize(tempString, 0, strlen(tempString) + 1, MT_TYPE_SCRIPT_STRING);
}

/*
=============
SL_GetStringForVector
=============
*/
unsigned int SL_GetStringForVector(const float *v)
{
	char tempString[128];
	sprintf(tempString, "(%g, %g, %g)", v[0], v[1], v[2]);
	return SL_GetStringOfSize(tempString, 0, strlen(tempString) + 1, MT_TYPE_SCRIPT_STRING);
}

/*
=============
CreateCanonicalFilename
=============
*/
static void CreateCanonicalFilename(
	const char *filename,
	char *newFilename,
	int count)
{
	iassert(count);

	for (;;)
	{
		unsigned int character;
		do
		{
			character = *filename++;
		} while (character == '\\' || character == '/');

		while (character >= ' ')
		{
			*newFilename++ = (char)tolower(character);
			if (!--count)
			{
				Com_Error(ERR_DROP,
				    "Filename '%s' exceeds maximum length of %d",
				    filename,
				    count);
			}
			if (character == '/')
			{
				break;
			}
			character = *filename++;
			if (character == '\\')
			{
				character = '/';
			}
		}
		if (!character)
		{
			break;
		}
	}
	*newFilename = 0;
}

/*
=============
SL_FreeString
=============
*/
static void SL_FreeString(
	scr_string_t stringValue,
	RefString *refStr,
	unsigned int len)
{
	const unsigned int allocationSize = len + REF_STRING_HEADER_SIZE;
	const unsigned int index = GetHashCode(refStr->str, len);
	HashEntry *entry = &scrStringGlob.hashTable[index];

#ifdef _DEBUG
	iassert(!refStr->refCount);
	iassert(!refStr->user);
#endif

	MT_FreeIndex(stringValue, allocationSize);
#ifdef _DEBUG
	iassert((entry->status_next & HASH_STAT_MASK) == HASH_STAT_HEAD);
#endif

	unsigned int newIndex = entry->status_next & HASH_NEXT_MASK;
	HashEntry *newEntry = &scrStringGlob.hashTable[newIndex];
	if (entry->u.str == stringValue)
	{
		if (newEntry != entry)
		{
			entry->status_next =
			    (newEntry->status_next & HASH_NEXT_MASK) | HASH_STAT_HEAD;
			entry->u.str = newEntry->u.str;
			scrStringGlob.nextFreeEntry = entry;
		}
		else
		{
			newEntry = entry;
			newIndex = index;
		}
	}
	else
	{
		unsigned int prev = index;
		for (;;)
		{
#ifdef _DEBUG
			iassert(newEntry != entry);
			iassert((newEntry->status_next & HASH_STAT_MASK) == HASH_STAT_MOVABLE);
#endif
			if (newEntry->u.str == stringValue)
			{
				break;
			}
			prev = newIndex;
			newIndex = newEntry->status_next & HASH_NEXT_MASK;
			newEntry = &scrStringGlob.hashTable[newIndex];
		}
		HashEntry *previousEntry = &scrStringGlob.hashTable[prev];
		unsigned int status = previousEntry->status_next & HASH_STAT_MASK;
		unsigned int next = newEntry->status_next & HASH_NEXT_MASK;
		previousEntry->status_next = status | next;
	}

#ifdef _DEBUG
	iassert((newEntry->status_next & HASH_STAT_MASK) != HASH_STAT_FREE);
#endif
	const unsigned int newNext = scrStringGlob.hashTable[0].status_next;
#ifdef _DEBUG
	iassert((newNext & HASH_STAT_MASK) == HASH_STAT_FREE);
#endif
	newEntry->status_next = newNext;
	newEntry->u.prev = 0;
	scrStringGlob.hashTable[newNext].u.prev = newIndex;
	scrStringGlob.hashTable[0].status_next = newIndex;
}

/*
=============
SL_RemoveRefToStringOfSize
=============
*/
void SL_RemoveRefToStringOfSize(
	scr_string_t stringValue,
	unsigned int len)
{
	RefString *refString = GetRefString(stringValue);
	if (!(SL_ADJUST_REF_COUNT(refString, -1) & USHRT_MAX))
	{
		SL_FreeString(stringValue, refString, len);
	}
}
