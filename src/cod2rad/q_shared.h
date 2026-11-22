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
#ifndef __Q_SHARED_H
#define __Q_SHARED_H
#include <ctype.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
typedef unsigned char byte;
#include "com_pack.h"

#define nanmask (255 << 23)
#define IS_NAN(x) (((*(int *)&x) & nanmask) == nanmask)

struct orientation_t
{
	float origin[3];
	float axis[3][3];
};
#define MAX_INFO_STRING 1536
#define BIG_INFO_STRING 8192

enum errorParm_t
{
	ERR_FATAL,
	ERR_DROP,
	ERR_SERVERDISCONNECT,
	ERR_DISCONNECT,
	ERR_SCRIPT,
	ERR_SCRIPT_DROP,
	ERR_LOCALIZATION,
	ERR_MAPLOADERRORSUMMARY
};

__declspec(noreturn) void Com_Error(errorParm_t, const char *, ...);
#define CON_CHANNEL_DONT_FILTER 0
#define CON_CHANNEL_ERROR 1
#define CON_CHANNEL_GAMENOTIFY 2
#define CON_CHANNEL_BOLDGAME 3
#define CON_CHANNEL_SUBTITLE 4
#define CON_CHANNEL_OBITUARY 5
#define CON_CHANNEL_LOGFILEONLY 6
#define CON_CHANNEL_CONSOLEONLY 7
#define CON_CHANNEL_GFX 8
#define CON_CHANNEL_SOUND 9
#define CON_CHANNEL_FILES 10
#define CON_CHANNEL_DEVGUI 11
#define CON_CHANNEL_PROFILE 12
#define CON_CHANNEL_UI 13
#define CON_CHANNEL_CLIENT 14
#define CON_CHANNEL_SERVER 15
#define CON_CHANNEL_SYSTEM 16
#define CON_CHANNEL_PLAYERWEAP 17
#define CON_CHANNEL_AI 18
#define CON_CHANNEL_ANIM 19
#define CON_CHANNEL_PHYS 20
#define CON_CHANNEL_FX 21
#define CON_CHANNEL_LEADERBOARDS 22
#define CON_CHANNEL_PARSERSCRIPT 23
#define CON_CHANNEL_SCRIPT 24
#define CON_CHANNEL_NETWORK 25
#define CON_BUILTIN_CHANNEL_COUNT 26

extern "C" char s_vaPrintBuffer[];
extern "C" char s_vaStringBuffer[];
int I_strnicmp(const char *s0, const char *s1, int n);
int I_stricmp(const char *s0, const char *s1);
bool I_islower(int c);
int Com_IsLegacyXModelName(const char *name);
void OrientationPosToWorldPos(const orientation_t *orient, const float pos[3], float out[3]);
void OrientationDirToWorldDir(const orientation_t *orient, const float dir[3], float out[3]);
void I_strncpyz(char *, const char *, int);
int I_strncmp(const char *, const char *, int);
const char *I_stristr(const char *, const char *);
int I_stricmpwild(const char *, const char *);
char *I_strlwr(char *);
extern "C" void Com_Memcpy(void *dest, const void *src, size_t count);
int Com_sprintf(char *, int, const char *, ...);
char *va(const char *, ...);
int LittleLong(int);
void Swap_Init();
void Com_AssembleFilepath(const char *, const char *, const char *, char *, int);
const char *Com_GetExtensionSubString(const char *);
void Com_StripExtension(const char *, char *);

enum csParseFieldType_t
{
	CSPFT_STRING = 0,
	CSPFT_STRING_MAX_STRING_CHARS = 1,
	CSPFT_STRING_MAX_QPATH = 2,
	CSPFT_STRING_MAX_OSPATH = 3,
	CSPFT_INT = 4,
	CSPFT_BOOL = 5,
	CSPFT_FLOAT = 6,
	CSPFT_MILLISECONDS = 7,
	CSPFT_NUM_BASE_FIELD_TYPES = 8
};

struct cspField_t
{
	const char *szName;
	int iOffset;
	int iFieldType;
};

typedef int(*ParseSpecialFieldCallback)(
	unsigned char *structure,
	const char *value,
	int fieldType,
	int fieldOffset);
typedef void(*ParseStringFieldCallback)(
	unsigned char *destination,
	const char *value);

enum fsMode_t
{
	FS_READ,
	FS_WRITE,
	FS_APPEND,
	FS_APPEND_SYNC
};

#define ARRAY_COUNT( array ) (sizeof( array ) / (sizeof( array[0] ) * (sizeof( array ) != 4 || sizeof( array[0] ) <= 4)))

#define MAX_TOKEN_CHARS 1024
#define MAX_PARSE_INFO 16

struct parseInfo_t
{
	char token[MAX_TOKEN_CHARS];
	int lines;
	bool ungetToken;
	bool spaceDelimited;
	bool keepStringQuotes;
	bool csv;
	bool negativeNumbers;
	const char *errorPrefix;
	const char *warningPrefix;
	int backup_lines;
	const char *backup_text;
	const char *parseFile;
};

struct ParseThreadInfo
{
	parseInfo_t parseInfo[MAX_PARSE_INFO];
	int parseInfoNum;
	const char *tokenPos;
	const char *prevTokenPos;
	char line[MAX_TOKEN_CHARS];
};

extern const float colorBlack[4];
extern const float colorRed[4];
extern const float colorGreen[4];
extern const float colorLtGreen[4];
extern const float colorBlue[4];
extern const float colorLtBlue[4];
extern const float colorYellow[4];
extern const float colorLtYellow[4];
extern const float colorMdYellow[4];
extern const float colorMagenta[4];
extern const float colorCyan[4];
extern const float colorLtCyan[4];
extern const float colorMdCyan[4];
extern const float colorDkCyan[4];
extern const float colorWhite[4];
extern const float colorLtGrey[4];
extern const float colorMdGrey[4];
extern const float colorDkGrey[4];
extern const float colorOrange[4];
extern const float colorLtOrange[4];
extern const float colorWhiteFaded[4];
extern const float colorGreenFaded[4];
extern const float colorRedFaded[4];


extern "C" ParseThreadInfo g_parse;


bool Com_FilterPath(const char *filter, const char *name, int casesensitive);
void Com_Memset(void *, int, int);
void Com_BeginParseSession(const char *filename);
void Com_EndParseSession();
int Com_GetCurrentParseLine();
const char *Com_Parse(const char **);
const char *Com_ParseOnLine(const char **);
void Com_UngetToken();
int Com_MatchToken(const char **buf_p, const char *match, int warning);
int Com_SkipBracedSection(const char **program, unsigned int startDepth, int iMaxNesting);
void Com_SkipRestOfLine(const char **data);
float Com_ParseFloat(const char **buf_p);
float Com_ParseFloatOnLine(const char **buf_p);
void Com_Parse1DMatrix(const char **buf_p, int x, float *m);
int Info_Validate(const char *s);
int ParseConfigStringToStructCustomSize(unsigned char *, const cspField_t *, int,
												const char *, int, ParseSpecialFieldCallback, ParseStringFieldCallback);

#endif
