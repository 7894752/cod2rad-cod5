/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef CMDLIB_H
#define CMDLIB_H

#include <stdio.h>
#include <stdarg.h>

typedef void (*ErrorHandler)(const char *, va_list);

extern "C"
{
	void Error(const char *format, ...);
	void SetErrorHandler(ErrorHandler handler);
	int Q_filelength(FILE *stream);
	void SafeRead(FILE *stream, void *buffer, int count);
	void SafeWrite(FILE *f, const void *buffer, unsigned count);
	int LoadFile(const char *filename, void **out);
	int LoadFileNoCrash(const char *filename, void **bufferptr);
	void StripExtension(char *path);
	void qprintf(const char *format, ...);
	void SetQdirFromPath(const char *path);
	char *ExpandPath(const char *path);
	void Q_getwd(char *out);
}

FILE *SafeOpenWrite(const char *filename);
FILE *SafeOpenRead(const char *filename);

void Com_Printf(int channel, const char *format, ...);
void Com_PrintError(int channel, const char *format, ...);
void Com_PrintWarning(int channel, const char *format, ...);
extern "C" void InitFileSystem(const char *, const char *, const char *);

extern "C" char installDir[1024];

#endif
