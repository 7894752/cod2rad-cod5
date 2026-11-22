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
// Stand-in for unknown original code, see docs/RECONSTRUCTION_NOTES.md (S2).
#include <sys/utime.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/stat.h>
#include "q_shared.h"
#include "universal/assertive.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <stdarg.h>
#include <direct.h>
#include "cmdlib.h"
#define MEM_BLOCKSIZE 4096

#define PATHSEPERATOR '/'
ErrorHandler g_pfnError = 0;
extern "C"
{
	extern int targetPlatform;
	char installDir[1024];
	extern const char *platformNames[];
	int verbose = 0;
}

static void *qblockmalloc(int size);


const char *PreviousFolder(const char *path, const char *pos);



inline unsigned int I_strlen(const char *s)
{
	return strlen(s);
}

/*
=============
Error
=============
*/
extern "C" void Error(const char *format, ...)
{
	if (g_pfnError)
	{
		va_list args;
		va_start(args, format);
		g_pfnError(format, args);
		va_end(args);
	}
}

/*
=============
SetErrorHandler
=============
*/
extern "C" void SetErrorHandler(ErrorHandler handler)
{
	g_pfnError = handler;
}

/*
=============
qblockmalloc
=============
*/
static void *qblockmalloc(int size)
{
	int remainder = size % MEM_BLOCKSIZE;
	if (remainder > 0)
		size += MEM_BLOCKSIZE - remainder;
	void *ptr = malloc(size);
	memset(ptr, 0, size);
	return ptr;
}

/*
=============
Q_filelength
=============
*/
int Q_filelength(FILE *f)
{
	int pos;
	int end;

	pos = ftell(f);
	fseek(f, 0, SEEK_END);
	end = ftell(f);
	fseek(f, pos, SEEK_SET);

	return end;
}

/*
=============
SafeOpenWrite
=============
*/
FILE *SafeOpenWrite(const char *filename)
{
	FILE *f;

	f = fopen(filename, "wb");

	if (!f)
		Error("Error opening %s: %s", filename, strerror(errno));

	return f;
}

/*
=============
SafeOpenRead
=============
*/
FILE *SafeOpenRead(const char *filename)
{
	FILE *f;

	f = fopen(filename, "rb");

	if (!f)
		Error("Error opening %s: %s", filename, strerror(errno));

	return f;
}

/*
=============
SafeRead
=============
*/
void SafeRead(FILE *stream, void *buffer, int count)
{
	iassert(count > 0);
	unsigned int readCount = fread(buffer, 1, count, stream);
	if (readCount != (unsigned int)count)
		Error("File read failure - read %i of %i bytes", readCount, count);
}

/*
=============
SafeWrite
=============
*/
extern "C" void SafeWrite(FILE *f, const void *buffer, unsigned count)
{
	iassert(count >= 0);
	unsigned written = fwrite(buffer, 1, count, f);
	if (written != count)
		Error("File write failure - wrote %i of %i bytes", written, count);
}

/*
=============
LoadFile
=============
*/
extern "C" int LoadFile(const char *filename, void **out)
{
	*out = 0;
	if (!filename || !strlen(filename))
		return -1;
	FILE *stream = fopen(filename, "rb");
	if (!stream)
		return -1;
	int length = Q_filelength(stream);
	char *buffer = (char *)qblockmalloc(length + 1);
	buffer[length] = 0;
	if (length)
		SafeRead(stream, buffer, length);
	fclose(stream);
	*out = buffer;
	return length;
}

/*
=============
LoadFileNoCrash
=============
*/
extern "C" int LoadFileNoCrash(const char *filename, void **bufferptr)
{
	FILE *stream = fopen(filename, "rb");
	if (!stream)
		return -1;
	const int length = Q_filelength(stream);
	char *buffer = (char *)qblockmalloc(length + 1);
	buffer[length] = 0;
	SafeRead(stream, buffer, length);
	fclose(stream);
	*bufferptr = buffer;
	return length;
}

/*
=============
Q_strncpyz
=============
*/
void Q_strncpyz(char *dest, const char *src, int destsize)
{
	strncpy(dest, src, destsize - 1);
	dest[destsize - 1] = 0;
}

/*
=============
StripExtension
=============
*/
extern "C" void StripExtension(char *path)
{
	int length = I_strlen(path) - 1;
	while (length > 0 && path[length] != '.')
	{
		--length;
		if (path[length] == '/' || path[length] == '\\')
			return; // no extension
	}
	if (length)
		path[length] = 0;
}

/*
=============
qprintf
=============
*/
extern "C" void qprintf(const char *format, ...)
{
	va_list args;
	if (!verbose)
		return;
	va_start(args, format);
	vprintf(format, args);
	va_end(args);
}

/*
=============
PreviousFolder
=============
*/
const char *PreviousFolder(const char *path, const char *pos)
{
	if (!pos)
		return pos;
	iassert(pos >= path);
	iassert(*pos == '\0' || pos == path || pos[-1] == '/');
	if (pos == path)
		return 0;
	do
	{
		--pos;
	} while (pos != path && pos[-1] != '/');
	return pos;
}

/*
=============
SetQdirFromPath
=============
*/
extern "C" void SetQdirFromPath(const char *path)
{
	char buffer[1024];
	int length = GetFullPathNameA(path, sizeof(buffer), buffer, 0);
	if (length <= 0 || (unsigned)length >= sizeof(buffer))
		Error("couldn't get full path for '%s'\n", path);
	for (int i = 0; i < length; ++i)
		if (buffer[i] == '\\')
			buffer[i] = '/';
	const char *maps = "maps";
	unsigned mapsLength = strlen(maps);
	const char *folder = buffer + strlen(buffer);
	for (;;)
	{
		folder = PreviousFolder(buffer, folder);
		if (!folder)
			Error("No '%s' in '%s'\n", maps, buffer);
		if (!strnicmp(folder, maps, mapsLength) && (!folder[mapsLength] || folder[mapsLength] == '/'))
			break;
	}
	folder = PreviousFolder(buffer, folder);
	if (!folder || folder == buffer)
		Error("There should be two folders below '%s' in a proper install\n", maps);
	int rootLength = folder - buffer;
	memcpy(installDir, buffer, rootLength);
	installDir[rootLength] = 0;
	const char *previous = PreviousFolder(installDir, installDir + rootLength);
	if (previous && !stricmp(previous, "share/"))
	{
		strcpy(installDir + rootLength - (sizeof("share/") - 1), platformNames[targetPlatform]);
		strcat(installDir, "/");
	}
	qprintf("install directory: %s\n", installDir);
}

/*
=============
ExpandPath
=============
*/
extern "C" char *ExpandPath(const char *path)
{
	static char full[1024];
	if (!installDir[0])
		Error("ExpandPath called without install dir set");
	if (path[0] == '/' || path[0] == '\\' || path[1] == ':')
		strcpy(full, path);
	else
		sprintf(full, "%s%s", installDir, path);
	return full;
}

/*
=============
Q_getwd
=============
*/
extern "C" void Q_getwd(char *out)
{
	_getcwd(out, 256);
	strcat(out, "\\");
	for (char *cursor = out; *cursor; ++cursor)
	{
		if (*cursor == '\\')
			*cursor = '/';
	}
}

/*
=============
Com_Printf
=============
*/
void Com_Printf(int channel, const char *fmt, ...)
{
	va_list argptr;
	va_start(argptr, fmt);
	vprintf(fmt, argptr);
	fflush(stdout);
	va_end(argptr);
}

/*
=============
Com_PrintError
=============
*/
void Com_PrintError(int channel, const char *fmt, ...)
{
	va_list argptr;
	va_start(argptr, fmt);
	vprintf(fmt, argptr);
	fflush(stdout);
	va_end(argptr);
}

/*
=============
Com_PrintWarning
=============
*/
void Com_PrintWarning(int channel, const char *fmt, ...)
{
	va_list argptr;
	va_start(argptr, fmt);
	vprintf(fmt, argptr);
	fflush(stdout);
	va_end(argptr);
}



char *ExpandArg(const char *path)
{
	static char full[1024];

	if (path[0] != '/' && path[0] != '\\' && path[1] != ':')
	{
		Q_getwd(full);
		strcat(full, path);
	}
	else
		strcpy(full, path);
	return full;
}

char *copystring(const char *s)
{
	char *b;
	b = (char *)malloc(strlen(s) + 1);
	strcpy(b, s);
	return b;
}


/*
==============
LoadFileBlock
==============
*/
int LoadFileBlock(const char *filename, void **bufferptr)
{
	FILE *f;
	int length, nBlock, nAllocSize;
	void *buffer;

	f = SafeOpenRead(filename);
	length = Q_filelength(f);
	nAllocSize = length;
	nBlock = nAllocSize % MEM_BLOCKSIZE;
	if (nBlock > 0)
	{
		nAllocSize += MEM_BLOCKSIZE - nBlock;
	}
	buffer = malloc(nAllocSize + 1);
	memset(buffer, 0, nAllocSize + 1);
	SafeRead(f, buffer, length);
	fclose(f);

	*bufferptr = buffer;
	return length;
}

/*
==============
TryLoadFile

Allows failure
==============
*/

/*
==============
SaveFile
==============
*/
void SaveFile(const char *filename, const void *buffer, int count)
{
	FILE *f;

	f = SafeOpenWrite(filename);
	SafeWrite(f, buffer, count);
	fclose(f);
}

void DefaultExtension(char *path, const char *extension)
{
	char *src;
//
// if path doesnt have a .EXT, append extension
// (extension should include the .)
//
	src = path + strlen(path) - 1;

	while (*src != '/' && *src != '\\' && src != path)
	{
		if (*src == '.')
			return; // it has an extension
		src--;
	}

	strcat(path, extension);
}

void DefaultPath(char *path, const char *basepath)
{
	char temp[128];

	if (path[0] == PATHSEPERATOR)
		return; // absolute path location
	strcpy(temp, path);
	strcpy(path, basepath);
	strcat(path, temp);
}

void StripFilename(char *path)
{
	int length;

	length = strlen(path) - 1;
	while (length > 0 && path[length] != PATHSEPERATOR)
		length--;
	path[length] = 0;
}

void ExtractFilePath(const char *path, char *dest)
{
	const char *src;

	src = path + strlen(path) - 1;

//
// back up until a \ or the start
//
	while (src != path && *(src - 1) != '\\' && *(src - 1) != '/')
		src--;

	memcpy(dest, path, src - path);
	dest[src - path] = 0;
}

void ExtractFileBase(const char *path, char *dest)
{
	const char *src;

	src = path + strlen(path) - 1;

//
// back up until a \ or the start
//
	while (src != path && *(src - 1) != PATHSEPERATOR)
		src--;

	while (*src && *src != '.')
	{
		*dest++ = *src++;
	}
	*dest = 0;
}

void ExtractFileExtension(const char *path, char *dest)
{
	const char *src;

	src = path + strlen(path) - 1;

//
// back up until a . or the start
//
	while (src != path && *(src - 1) != '.')
		src--;
	if (src == path)
	{
		*dest = 0; // no extension
		return;
	}

	strcpy(dest, src);
}




short BigShort(short l)
{
	byte b1, b2;

	b1 = l & 255;
	b2 = (l >> 8) & 255;

	return (b1 << 8) + b2;
}

short LittleShort(short l)
{
	return l;
}

int BigLong(int l)
{
	byte b1, b2, b3, b4;

	b1 = l & 255;
	b2 = (l >> 8) & 255;
	b3 = (l >> 16) & 255;
	b4 = (l >> 24) & 255;

	return ((int)b1 << 24) + ((int)b2 << 16) + ((int)b3 << 8) + b4;
}

float BigFloat(float l)
{
	union { byte b[4]; float f; } in, out;

	in.f = l;
	out.b[0] = in.b[3];
	out.b[1] = in.b[2];
	out.b[2] = in.b[1];
	out.b[3] = in.b[0];

	return out.f;
}

float LittleFloat(float l)
{
	return l;
}

void ExpandWildcards(int *argc, char ***argv)
{
}


void *Mem_ClearedAlloc(int size)
{
	const int remainder = size % MEM_BLOCKSIZE;
	if (remainder > 0)
	{
		size += MEM_BLOCKSIZE - remainder;
	}

	void *memory = malloc(size);
	memset(memory, 0, size);
	return memory;
}

void ExtractFileName(const char *path, char *dest)
{
	const char *src = path + strlen(path) - 1;

	while (src != path && *(src - 1) != '/' && *(src - 1) != '\\')
		src--;

	while (*src)
        *dest++ = *src++;
    *dest = 0;
}

void ConvertDOSToUnixName(char *dst, const char *src)
{
	while (*src)
	{
		if (*src == '\\')
            *dst = '/';
		else
            *dst = *src;
		dst++;
		src++;
	}
    *dst = 0;
}




int Q_strncasecmp(const char *s1, const char *s2, int n)
{
	int c1, c2;

	do
	{
		c1 = *s1++;
		c2 = *s2++;

		if (!n--)
			return 0; // strings are equal until end point

		if (c1 != c2)
		{
			if (c1 >= 'a' && c1 <= 'z')
				c1 -= ('a' - 'A');
			if (c2 >= 'a' && c2 <= 'z')
				c2 -= ('a' - 'A');
			if (c1 != c2)
				return -1; // strings not equal
		}
	} while (c1);

	return 0; // strings are equal
}

int Q_stricmp(const char *s1, const char *s2)
{
	return Q_strncasecmp(s1, s2, 99999);
}

static int myargc;
static char **myargv;

int CheckParm(const char *check)
{
	int i;

	for (i = 1; i < myargc; i++)
	{
		if (!Q_stricmp(check, myargv[i]))
			return i;
	}

	return 0;
}

#define CRC_INIT_VALUE 0xffff
#define CRC_XOR_VALUE 0x0000

void CRC_Init(unsigned short *crcvalue)
{
	*crcvalue = CRC_INIT_VALUE;
}

unsigned short CRC_Value(unsigned short crcvalue)
{
	return crcvalue ^ CRC_XOR_VALUE;
}


void *qmalloc(size_t size)
{
	void *memory = malloc(size + 1);
	memset(memory, 0, size);
	return memory;
}

void ConvertUnixToDOSName(char *dst, const char *src)
{
	while (*src)
	{
		if (*src == '/')
            *dst = '\\';
		else
            *dst = *src;
		dst++;
		src++;
	}
    *dst = 0;
}

typedef void (*ChannelPrintHandler)(unsigned int, const char *format, va_list args);
static ErrorHandler printHandler;
static ChannelPrintHandler channelPrintHandler;
static ChannelPrintHandler channelWarningHandler;

extern "C" void Cmdlib_Print(const char *format, ...)
{
	if (printHandler)
	{
		va_list args;
		va_start(args, format);
		printHandler(format, args);
		va_end(args);
	}
}

extern "C" void Cmdlib_PrintChannel(unsigned int channel, const char *format, ...)
{
	if (channelPrintHandler)
	{
		va_list args;
		va_start(args, format);
		channelPrintHandler(channel, format, args);
		va_end(args);
	}
}

extern "C" void Cmdlib_WarningChannel(unsigned int channel, const char *format, ...)
{
	if (channelWarningHandler)
	{
		va_list args;
		va_start(args, format);
		channelWarningHandler(channel, format, args);
		va_end(args);
	}
}

extern "C" void SetPrintHandler(ErrorHandler handler)
{
	printHandler = handler;
}

extern "C" void SetChannelPrintHandler(ChannelPrintHandler handler)
{
	channelPrintHandler = handler;
}

extern "C" void SetChannelWarningHandler(ChannelPrintHandler handler)
{
	channelWarningHandler = handler;
}

char *StrDup(char *pStr)
{
	if (pStr)
		return strcpy(new char[strlen(pStr) + 1], pStr);
	return NULL;
}

char *StrDup(const char *pStr)
{
	if (pStr)
		return strcpy(new char[strlen(pStr) + 1], pStr);
	return NULL;
}

int FileExists(const char *filename)
{
	return GetFileAttributesA(filename) != INVALID_FILE_ATTRIBUTES;
}

/*
=============
Cmdlib_ProbeItoa

Reconstruction of unknown original code, see docs/RECONSTRUCTION_NOTES.md (R1).
=============
*/
char *Cmdlib_ProbeItoa(int v, char *b) { return _itoa(v, b, 10); }


double I_FloatTime(void)
{
	static unsigned long sys_timeBase;

	if (!sys_timeBase)
		sys_timeBase = timeGetTime();
	return (timeGetTime() - sys_timeBase) * 0.001;
}
