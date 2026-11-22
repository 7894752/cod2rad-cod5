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

#include "q_shared.h"
#include "universal/assertive.h"
#include <stdlib.h>
#include "cmdlib.h"

const float colorBlack[4] = {0.0f, 0.0f, 0.0f, 1.0f};
const float colorRed[4] = {1.0f, 0.0f, 0.0f, 1.0f};
const float colorGreen[4] = {0.0f, 1.0f, 0.0f, 1.0f};
const float colorLtGreen[4] = {0.0f, 0.7f, 0.0f, 1.0f};
const float colorBlue[4] = {0.0f, 0.0f, 1.0f, 1.0f};
const float colorLtBlue[4] = {0.5f, 0.5f, 1.0f, 1.0f};
const float colorYellow[4] = {1.0f, 1.0f, 0.0f, 1.0f};
const float colorLtYellow[4] = {0.75f, 0.75f, 0.0f, 1.0f};
const float colorMdYellow[4] = {0.5f, 0.5f, 0.0f, 1.0f};
const float colorMagenta[4] = {1.0f, 0.0f, 1.0f, 1.0f};
const float colorCyan[4] = {0.0f, 1.0f, 1.0f, 1.0f};
const float colorLtCyan[4] = {0.0f, 0.75f, 0.75f, 1.0f};
const float colorMdCyan[4] = {0.0f, 0.5f, 0.5f, 1.0f};
const float colorDkCyan[4] = {0.0f, 0.25f, 0.25f, 1.0f};
const float colorWhite[4] = {1.0f, 1.0f, 1.0f, 1.0f};
const float colorLtGrey[4] = {0.75f, 0.75f, 0.75f, 1.0f};
const float colorMdGrey[4] = {0.5f, 0.5f, 0.5f, 1.0f};
const float colorDkGrey[4] = {0.25f, 0.25f, 0.25f, 1.0f};
const float colorOrange[4] = {1.0f, 0.7f, 0.0f, 1.0f};
const float colorLtOrange[4] = {0.75f, 0.525f, 0.0f, 1.0f};
const float colorWhiteFaded[4] = {1.0f, 1.0f, 1.0f, 0.75f};
const float colorGreenFaded[4] = {0.0f, 1.0f, 0.0f, 0.75f};
const float colorRedFaded[4] = {0.75f, 0.25f, 0.0f, 0.75f};

static short (*_BigShort)(short);
static short (*_LittleShort)(short);
static int (*_BigLong)(int);
static int (*_LittleLong)(int);
static unsigned __int64 (*_LittleLong64)(unsigned __int64);
static float (*LittleFloatRead)(int);
static int (*LittleFloatWrite)(float);
extern "C"
{
	char s_vaPrintBuffer[32000];
	char s_vaStringBuffer[32000];
}
struct TraceCheckCount
{
	int global;
	int *partitions;
};
struct TraceThreadInfo
{
	TraceCheckCount checkcount;
	struct cbrush_t *box_brush;
	struct cmodel_t *box_model;
	struct PhysGeomList **geoms;
};
TraceThreadInfo g_traceThreadInfo[1];

static char infoString[2][8192];
static int s_infoValueIndex;

bool I_isupper(int c);
short ShortSwap(short l);
short ShortNoSwap(short l);
int LongSwap(int l);
unsigned __int64 Long64Swap(unsigned __int64 l);
unsigned __int64 Long64NoSwap(unsigned __int64 ll);
float FloatReadSwap(int n);
float FloatReadNoSwap(int n);
int FloatWriteSwap(float f);
int FloatWriteNoSwap(float f);
int LongNoSwap(int l);
void Swap_InitBigEndian();
void Swap_InitLittleEndian();


void Com_DefaultExtension(char *path, unsigned int maxSize, const char *extension);
void I_strncat(char *dest, int size, const char *src);
char *Info_ValueForKey(const char *s, const char *key);
void Info_RemoveKey(char *s, const char *key);
void Info_RemoveKey_Big(char *s, const char *key);
void Info_SetValueForKey(char *s, const char *key, const char *value);
void Info_SetValueForKey_Big(char *s, const char *key, const char *value);

/*
=============
Com_AssembleFilepath
=============
*/
void Com_AssembleFilepath(const char *folder, const char *name, const char *extension, char *path, int maxCharCount)
{
	iassert(maxCharCount > 0);
	const size_t folderLength = strlen(folder);
	const size_t nameLength = strlen(name);
	const size_t extensionLength = strlen(extension);
	if ((int)(folderLength + nameLength + extensionLength) >= maxCharCount)
		Com_Error(ERR_DROP, "filepath '%s%s%s' is longer than %i characters", folder, name, extension, maxCharCount - 1);
	memcpy(path, folder, folderLength);
	path += folderLength;
	memcpy(path, name, nameLength);
	memcpy(path + nameLength, extension, extensionLength + 1);
}

/*
=============
Com_GetExtensionSubString
=============
*/
const char *Com_GetExtensionSubString(const char *filename)
{
	const char *substr = 0;
	while (*filename)
	{
		if (*filename == '.')
		{
			substr = filename;
		}
		else if (*filename == '/' || *filename == '\\')
		{
			substr = 0;
		}
		++filename;
	}
	if (!substr)
		substr = filename;
	return substr;
}

/*
=============
Com_StripExtension
=============
*/
void Com_StripExtension(const char *in, char *out)
{
	const char *extension = Com_GetExtensionSubString(in);
	while (in != extension)
		*out++ = *in++;
	*out = '\0';
}

/*
=============
LittleLong
=============
*/
int LittleLong(int l)
{
	return _LittleLong(l);
}

/*
=============
ShortSwap
=============
*/
short ShortSwap(short l)
{
	byte b1, b2;

	b1 = l & 255;
	b2 = (l >> 8) & 255;

	return (b1 << 8) + b2;
}

/*
=============
ShortNoSwap
=============
*/
short ShortNoSwap(short l)
{
	return l;
}

/*
=============
LongSwap
=============
*/
int LongSwap(int l)
{
	byte b1, b2, b3, b4;

	b1 = l & 255;
	b2 = (l >> 8) & 255;
	b3 = (l >> 16) & 255;
	b4 = (l >> 24) & 255;

	return ((int)b1 << 24) + ((int)b2 << 16) + ((int)b3 << 8) + b4;
}

/*
=============
LongNoSwap
=============
*/
int LongNoSwap(int l)
{
	return l;
}

/*
=============
Long64Swap
=============
*/
unsigned __int64 Long64Swap(unsigned __int64 l)
{
	byte b1 = l & 255, b2 = (l >> 8) & 255;
	byte b3 = (l >> 16) & 255, b4 = (l >> 24) & 255;
	byte b5 = (l >> 32) & 255, b6 = (l >> 40) & 255;
	byte b7 = (l >> 48) & 255, b8 = (l >> 56) & 255;
	return ((unsigned __int64)b1 << 56) + ((unsigned __int64)b2 << 48) + ((unsigned __int64)b3 << 40) + ((unsigned __int64)b4 << 32) + ((unsigned __int64)b5 << 24) + ((unsigned __int64)b6 << 16) + ((unsigned __int64)b7 << 8) + b8;
}

/*
=============
Long64NoSwap
=============
*/
unsigned __int64 Long64NoSwap(unsigned __int64 ll)
{
	return ll;
}

/*
=============
FloatReadSwap
=============
*/
float FloatReadSwap(int n)
{
	union
	{
		float f;
		int i;
		byte b[4];
	} dat1, dat2;

	dat1.i = n;
	dat2.b[0] = dat1.b[3];
	dat2.b[1] = dat1.b[2];
	dat2.b[2] = dat1.b[1];
	dat2.b[3] = dat1.b[0];
	return dat2.f;
}

/*
=============
IntAsFloat
=============
*/
inline float IntAsFloat(int i)
{
	FloatBits bits;
	bits.i = i;
	return bits.f;
}

/*
=============
FloatReadNoSwap
=============
*/
float FloatReadNoSwap(int n)
{
	return IntAsFloat(n);
}

/*
=============
FloatWriteSwap
=============
*/
int FloatWriteSwap(float f)
{
	union
	{
		float f;
		int i;
		byte b[4];
	} dat1, dat2;

	dat1.f = f;
	dat2.b[0] = dat1.b[3];
	dat2.b[1] = dat1.b[2];
	dat2.b[2] = dat1.b[1];
	dat2.b[3] = dat1.b[0];
	return dat2.i;
}

/*
=============
FloatAsInt
=============
*/
inline int FloatAsInt(const float *f)
{
	return *(const int *)f;
}

/*
=============
FloatWriteNoSwap
=============
*/
int FloatWriteNoSwap(float f)
{
	return FloatAsInt(&f);
}

/*
=============
Swap_InitLittleEndian
=============
*/
void Swap_InitLittleEndian()
{
	_BigShort = ShortSwap;
	_LittleShort = ShortNoSwap;
	_BigLong = LongSwap;
	_LittleLong = LongNoSwap;
	_LittleLong64 = Long64NoSwap;
	LittleFloatRead = FloatReadNoSwap;
	LittleFloatWrite = FloatWriteNoSwap;
}

/*
=============
Swap_InitBigEndian
=============
*/
void Swap_InitBigEndian()
{
	_BigShort = ShortNoSwap;
	_LittleShort = ShortSwap;
	_BigLong = LongNoSwap;
	_LittleLong = LongSwap;
	_LittleLong64 = Long64Swap;
	LittleFloatRead = FloatReadSwap;
	LittleFloatWrite = FloatWriteSwap;
}

/*
================
Swap_Init
================
*/
void Swap_Init(void)
{
	byte swaptest[2] = {1, 0};

	// set the byte swapping variables in a portable manner
	if (*(short *)swaptest == 1)
		Swap_InitLittleEndian();
	else
		Swap_InitBigEndian();
}

/*
=============
I_islower
=============
*/
bool I_islower(int c)
{
	return c >= 'a' && c <= 'z';
}

/*
=============
I_isupper
=============
*/
bool I_isupper(int c)
{
	return c >= 'A' && c <= 'Z';
}

/*
=============
I_strncpyz
=============
*/
void I_strncpyz(char *dest, const char *src, int destsize)
{
	iassert(destsize >= 1);
	strncpy(dest, src, destsize - 1);
	dest[destsize - 1] = '\0';
}

/*
=============
I_strnicmp
=============
*/
int I_strnicmp(const char *s0, const char *s1, int n)
{
	int c1;
	int c0;
	do
	{
		c0 = (byte)(*s0++);
		c1 = (byte)(*s1++);
		if (!n--)
			return 0;
		if (c0 != c1)
		{
			if (I_isupper(c0))
				c0 += 'a' - 'A';
			if (I_isupper(c1))
				c1 += 'a' - 'A';
			if (c0 != c1)
				return c0 >= c1 ? 1 : -1;
		}
	} while (c0);
	return 0;
}

/*
=============
I_strncmp
=============
*/
int I_strncmp(const char *s0, const char *s1, int n)
{
	int c0, c1;
	do
	{
		c0 = *s0++;
		c1 = *s1++;
		if (!n--)
			return 0;
		if (c0 != c1)
			return c0 >= c1 ? 1 : -1;
	} while (c0);
	return 0;
}

/*
=============
I_stristr
=============
*/
const char *I_stristr(const char *s0, const char *substr)
{
	int s0Char;
	int substrChar;
	for (s0Char = 0; s0[s0Char]; ++s0Char)
	{
		substrChar = -1;
		do
		{
			if (!substr[++substrChar])
				return &s0[s0Char];
		} while (tolower(s0[substrChar + s0Char]) == tolower(substr[substrChar]));
	}
	return 0;
}

/*
=============
I_stricmp
=============
*/
int I_stricmp(const char *s0, const char *s1)
{
	return I_strnicmp(s0, s1, INT_MAX);
}

/*
=============
I_stricmpwild
=============
*/
int I_stricmpwild(const char *wild, const char *s)
{
	char charWild;
	int delta;
	char charRef;
	do
	{
		charWild = *wild++;
		if (charWild == '*')
		{
			if (!*wild)
				return 0;
			if (*s && !I_stricmpwild(wild - 1, s + 1))
				return 0;
		}
		else
		{
			charRef = *s++;
			if (charWild != charRef && charWild != '?')
			{
				delta = tolower(charWild) - tolower(charRef);
				if (delta)
					return delta >= 0 ? 1 : -1;
			}
		}
	} while (charWild);
	return 0;
}

/*
=============
I_strlwr
=============
*/
char *I_strlwr(char *s)
{
	char *iter;
	for (iter = s; *iter; ++iter)
	{
		if (I_isupper(*iter))
			*iter += 'a' - 'A';
	}
	return s;
}

/*
=============
Com_sprintf
=============
*/
int Com_sprintf(char *dest, int size, const char *fmt, ...)
{
	va_list argptr;
	va_start(argptr, fmt);
	const int len = _vsnprintf(dest, size, fmt, argptr);
	va_end(argptr);
	dest[size - 1] = 0;
	return len;
}

/*
=============
Com_DefaultExtension
=============
*/
void Com_DefaultExtension(char *path, unsigned int maxSize, const char *extension)
{
	for (const char *src = path + strlen(path) - 1; src != path && *src != '/'; --src)
	{
		if (*src == '.')
			return;
	}
	char oldPath[64];
	I_strncpyz(oldPath, path, sizeof(oldPath));
	Com_sprintf(path, maxSize, "%s%s", oldPath, extension);
}

/*
=============
I_strncat
=============
*/
void I_strncat(char *dest, int size, const char *src)
{
	int destLen = strlen(dest);
	if (destLen >= size)
		Com_Error(ERR_FATAL, "I_strncat: already overflowed");
	I_strncpyz(dest + destLen, src, size - destLen);
}

/*
============
va

does a varargs printf into a temp buffer, so I don't need to have
varargs versions of all text functions.
FIXME: make this buffer size safe someday
============
*/
char *va(const char *format, ...)
{
	static int s_vaStringBufferPos = 0;
	va_list argptr;
	va_start(argptr, format);
	unsigned int len = _vsnprintf(s_vaPrintBuffer, sizeof(s_vaPrintBuffer), format, argptr);
	va_end(argptr);
	s_vaPrintBuffer[sizeof(s_vaPrintBuffer) - 1] = 0;
	if (len <= sizeof(s_vaPrintBuffer) - 1)
	{
		int bufferPos = s_vaStringBufferPos;
		if (bufferPos + (int)len >= (int)sizeof(s_vaStringBuffer) - 1)
			bufferPos = 0;
		char *buf = &s_vaStringBuffer[bufferPos];
		memcpy(buf, s_vaPrintBuffer, len + 1);
		s_vaStringBufferPos = bufferPos + len + 1;
		return buf;
	}
	Com_Error(ERR_DROP, "Attempted to overrun string in call to va()\n");
}

/*
=============
OrientationPosToWorldPos
=============
*/
void OrientationPosToWorldPos(const orientation_t *orient, const float pos[3], float out[3])
{
	iassert(pos != out);
	out[0] = pos[0] * orient->axis[0][0] + orient->origin[0] + pos[1] * orient->axis[1][0] + pos[2] * orient->axis[2][0];
	out[1] = pos[0] * orient->axis[0][1] + orient->origin[1] + pos[1] * orient->axis[1][1] + pos[2] * orient->axis[2][1];
	out[2] = pos[0] * orient->axis[0][2] + orient->origin[2] + pos[1] * orient->axis[1][2] + pos[2] * orient->axis[2][2];
}

/*
=============
OrientationDirToWorldDir
=============
*/
void OrientationDirToWorldDir(const orientation_t *orient, const float dir[3], float out[3])
{
	iassert(dir != out);
	out[0] = dir[0] * orient->axis[0][0] + dir[1] * orient->axis[1][0] + dir[2] * orient->axis[2][0];
	out[1] = dir[0] * orient->axis[0][1] + dir[1] * orient->axis[1][1] + dir[2] * orient->axis[2][1];
	out[2] = dir[0] * orient->axis[0][2] + dir[1] * orient->axis[1][2] + dir[2] * orient->axis[2][2];
}

/*
=============
Info_ValueForKey
=============
*/
char *Info_ValueForKey(const char *s, const char *key)
{
	char pkey[sizeof(infoString[0])];
	char *o;

	if (!s || !key)
		return "";

	s_infoValueIndex ^= 1;
	if (*s == '\\')
		++s;

	for (;;)
	{
		o = pkey;
		while (*s != '\\')
		{
			if (!*s)
				return "";
			*o++ = *s++;
			if (o - pkey >= sizeof(infoString[0]))
				Com_Error(ERR_DROP, "Info_ValueForKey: oversize key %d",
				          o - pkey);
		}
		*o = '\0';
		++s;

		o = infoString[s_infoValueIndex];
		while (*s != '\\' && *s)
		{
			*o++ = *s++;
			if (o - infoString[s_infoValueIndex] >= sizeof(infoString[0]))
				Com_Error(ERR_DROP, "Info_ValueForKey: oversize key %d",
				          o - infoString[s_infoValueIndex]);
		}
		*o = '\0';

		if (!I_stricmp(key, pkey))
			return infoString[s_infoValueIndex];
		if (!*s)
			return "";
		++s;
	}
}

/*
=============
Info_RemoveKey
=============
*/
void Info_RemoveKey(char *s, const char *key)
{
	char pkey[MAX_INFO_STRING];
	char value[MAX_INFO_STRING];
	char *start;
	char *o;

	if (strlen(s) >= MAX_INFO_STRING)
		Com_Error(ERR_DROP, "Info_RemoveKey: oversize infostring");

	if (strchr(key, '\\'))
		return;

	for (;;)
	{
		start = s;
		if (*s == '\\')
			++s;

		o = pkey;
		while (*s != '\\')
		{
			if (!*s)
				return;
			*o++ = *s++;
		}
		*o = '\0';
		++s;

		o = value;
		while (*s != '\\' && *s)
			*o++ = *s++;
		*o = '\0';

		if (!strcmp(key, pkey))
		{
			strcpy(start, s);
			return;
		}
		if (!*s)
			return;
	}
}

/*
=============
Info_RemoveKey_Big
=============
*/
void Info_RemoveKey_Big(char *s, const char *key)
{
	char pkey[BIG_INFO_STRING];
	char value[BIG_INFO_STRING];
	char *start;
	char *o;

	if (strlen(s) >= BIG_INFO_STRING)
		Com_Error(ERR_DROP, "Info_RemoveKey_Big: oversize infostring");

	if (strchr(key, '\\'))
		return;

	for (;;)
	{
		start = s;
		if (*s == '\\')
			++s;

		o = pkey;
		while (*s != '\\')
		{
			if (!*s)
				return;
			*o++ = *s++;
		}
		*o = '\0';
		++s;

		o = value;
		while (*s != '\\' && *s)
			*o++ = *s++;
		*o = '\0';

		if (!strcmp(key, pkey))
		{
			strcpy(start, s);
			return;
		}
		if (!*s)
			return;
	}
}

/*
=============
Info_SetValueForKey
=============
*/
void Info_SetValueForKey(char *s, const char *key, const char *value)
{
	char newi[MAX_INFO_STRING];
	char cleanValue[MAX_INFO_STRING];
	int i;
	int j;
	char c;

	if (strlen(s) >= MAX_INFO_STRING)
	{
		Com_Printf(CON_CHANNEL_SYSTEM, "Info_SetValueForKey: oversize infostring");
		return;
	}

	j = 0;
	for (i = 0; i < MAX_INFO_STRING - 1; ++i)
	{
		c = value[i];
		if (!c)
			break;
		if (c != '\\' && c != ';' && c != '"')
		{
			iassert(j < MAX_INFO_STRING);
			cleanValue[j++] = c;
		}
	}
	iassert(j < MAX_INFO_STRING);
	cleanValue[j] = 0;

	if (strchr(key, '\\'))
	{
		Com_Printf(CON_CHANNEL_SYSTEM, "Can't use keys with a \\\nkey: '%s'\nvalue: '%s'", key, value);
		return;
	}
	if (strchr(key, ';'))
	{
		Com_Printf(CON_CHANNEL_SYSTEM, "Can't use keys with a semicolon\nkey: '%s'\nvalue: '%s'", key, value);
		return;
	}
	if (strchr(key, '"'))
	{
		Com_Printf(CON_CHANNEL_SYSTEM, "Can't use keys with a \"\nkey: '%s'\nvalue: '%s'", key, value);
		return;
	}

	Info_RemoveKey(s, key);
	if (!cleanValue[0])
		return;

	if (Com_sprintf(newi, MAX_INFO_STRING, "\\%s\\%s", key, cleanValue) <= 0)
	{
		Com_Printf(CON_CHANNEL_SYSTEM, "Info buffer length exceeded, not including key/value pair in response\n");
		return;
	}

	if (strlen(newi) + strlen(s) > MAX_INFO_STRING)
	{
		Com_Printf(CON_CHANNEL_SYSTEM, "Info string length exceeded\nkey: '%s'\nvalue: '%s'\nInfo string:\n%s\n", key, value, s);
		return;
	}

	strcat(s, newi);
}

/*
=============
Info_SetValueForKey_Big
=============
*/
void Info_SetValueForKey_Big(char *s, const char *key, const char *value)
{
	char newi[BIG_INFO_STRING];
	char cleanValue[BIG_INFO_STRING];
	int i;
	int j;
	char c;

	if (strlen(s) >= BIG_INFO_STRING)
	{
		Com_Printf(CON_CHANNEL_SYSTEM, "Info_SetValueForKey: oversize infostring");
		return;
	}

	j = 0;
	for (i = 0; i < BIG_INFO_STRING - 1; ++i)
	{
		c = value[i];
		if (!c)
			break;
		if (c != '\\' && c != ';' && c != '"')
		{
			iassert(j < BIG_INFO_STRING);
			cleanValue[j++] = c;
		}
	}
	iassert(j < BIG_INFO_STRING);
	cleanValue[j] = 0;

	if (strchr(key, '\\'))
	{
		Com_Printf(CON_CHANNEL_SYSTEM, "Can't use keys with a \\\nkey: '%s'\nvalue: '%s'", key, value);
		return;
	}
	if (strchr(key, ';'))
	{
		Com_Printf(CON_CHANNEL_SYSTEM, "Can't use keys with a semicolon\nkey: '%s'\nvalue: '%s'", key, value);
		return;
	}
	if (strchr(key, '"'))
	{
		Com_Printf(CON_CHANNEL_SYSTEM, "Can't use keys with a \"\nkey: '%s'\nvalue: '%s'", key, value);
		return;
	}

	Info_RemoveKey_Big(s, key);
	if (!cleanValue[0])
		return;

	if (Com_sprintf(newi, BIG_INFO_STRING, "\\%s\\%s", key, cleanValue) <= 0)
	{
		Com_Printf(CON_CHANNEL_SYSTEM, "Info buffer length exceeded, not including key/value pair in response\n");
		return;
	}

	if (strlen(newi) + strlen(s) > BIG_INFO_STRING)
	{
		Com_Printf(CON_CHANNEL_SYSTEM, "Big info string length exceeded\nkey: '%s'\nvalue: '%s'\nInfo string:\n%s\n", key, value, s);
		return;
	}

	strcat(s, newi);
}

/*
=============
Info_Validate
=============
*/
int Info_Validate(const char *s)
{
	if (strchr(s, '\"'))
		return 0;
	if (strchr(s, ';'))
		return 0;
	return 1;
}

/*
=============
ParseConfigStringToStructCustomSize
=============
*/
int ParseConfigStringToStructCustomSize(
	unsigned char *pStruct,
	const cspField_t *pFieldList,
	int iNumFields,
	const char *pszBuffer,
	int iMaxFieldTypes,
	ParseSpecialFieldCallback parseSpecialFieldType,
	ParseStringFieldCallback parseStrcpy)
{
	int iField;
	const char *pszKeyValue;
	const cspField_t *pField;

	for (iField = 0, pField = pFieldList; iField < iNumFields; ++iField, ++pField)
	{
		pszKeyValue = Info_ValueForKey(pszBuffer, pField->szName);
		if (*pszKeyValue)
		{
			if (pField->iFieldType < CSPFT_NUM_BASE_FIELD_TYPES)
			{
				switch (pField->iFieldType)
				{
				case CSPFT_STRING:
					parseStrcpy(&pStruct[pField->iOffset], pszKeyValue);
					break;
				case CSPFT_STRING_MAX_STRING_CHARS:
					I_strncpyz(
					    (char *)(&pStruct[pField->iOffset]),
					    pszKeyValue,
					    1024);
					break;
				case CSPFT_STRING_MAX_QPATH:
					I_strncpyz(
					    (char *)(&pStruct[pField->iOffset]),
					    pszKeyValue,
					    64);
					break;
				case CSPFT_STRING_MAX_OSPATH:
					I_strncpyz(
					    (char *)(&pStruct[pField->iOffset]),
					    pszKeyValue,
					    256);
					break;
				case CSPFT_INT:
					*(int *)(&pStruct[pField->iOffset]) = atol(pszKeyValue);
					break;
				case CSPFT_BOOL:
					*(int *)(&pStruct[pField->iOffset]) = atol(pszKeyValue) != 0;
					break;
				case CSPFT_FLOAT:
					*(float *)(&pStruct[pField->iOffset]) =
					    (float)atof(pszKeyValue);
					break;
				case CSPFT_MILLISECONDS:
					*(int *)(&pStruct[pField->iOffset]) =
					    (int)(atof(pszKeyValue) * 1000.0);
					break;
				default:
					break;
				}
			}
			else
			{
				if (iMaxFieldTypes <= 0 || pField->iFieldType >= iMaxFieldTypes)
				{
					Com_Error(ERR_DROP, "Bad field type %i\n",
					          pField->iFieldType);
				}

				if (!parseSpecialFieldType(
				        pStruct,
				        pszKeyValue,
				        pField->iFieldType,
				        pField->iOffset))
					return 0;
			}
		}

	}

	return 1;
}

/*
=============
Com_IsLegacyXModelName
=============
*/
int Com_IsLegacyXModelName(const char *name)
{
	return !I_strnicmp(name, "xmodel", 6) && (name[6] == '/' || name[6] == '\\');
}
