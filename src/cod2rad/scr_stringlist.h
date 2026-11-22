/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#ifndef SCR_STRINGLIST_H
#define SCR_STRINGLIST_H

#include "model_headers/script_types.h"
#include <ctype.h>
#include <string.h>
extern void MT_Init();
#define MT_TYPE_EXTERNAL 6
#define MT_TYPE_MODEL_PART 10
#define MT_TYPE_MODEL_DUPLICATE_PARTS 12
#define MT_TYPE_MODEL_LIST 13
#define MT_TYPE_SCRIPT_STRING 15

extern unsigned short MT_AllocIndex(int, int);
extern void MT_FreeIndex(unsigned int, int);
#include <assert.h>
const unsigned int HASH_DIRECT_LENGTH_LIMIT = 256, HASH_LONG_LENGTH_SHIFT = 2, HASH_MULTIPLIER = 31, HASH_BUCKET_COUNT = STRINGLIST_SIZE - 1;
const unsigned int REF_STRING_LENGTH_GRANULARITY = 256, REF_STRING_LENGTH_MASK = 255, REF_STRING_USER_SHIFT = 16, REF_STRING_REF_COUNT_MASK = 0xffff;
const unsigned int HASH_STAT_FREE = 0, HASH_STAT_MOVABLE = 0x10000, HASH_STAT_HEAD = 0x20000, HASH_STAT_MASK = 0x30000, HASH_NEXT_MASK = 0xffff;
const unsigned int REF_STRING_HEADER_SIZE = offsetof(RefString, str);

void SL_Init();
extern "C" unsigned int SL_GetStringOfSize(const char *, unsigned int, unsigned int, int);
const char *SL_ConvertToString(unsigned int);
const char *SL_DebugConvertToString(scr_string_t stringValue);
void SL_RemoveRefToStringOfSize(
	scr_string_t stringValue,
	unsigned int len);

#endif
