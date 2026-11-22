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

#ifndef COM_FILES_H
#define COM_FILES_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <direct.h>
#include <io.h>
#include <limits.h>
#include <stdarg.h>

typedef unsigned char byte;
#define FS_LOCATION_MAIN 1
#define FS_LOCATION_DEV 2
#define FS_LOCATION_TEMP 4
#define FS_LOCATION_RAW 8
#define FS_LOCATION_RAW_SHARED 16
#define FS_LOCATION_DEVRAW 32
#define FS_LOCATION_ALL 63

enum FsThread
{
	FS_THREAD_MAIN,
	FS_THREAD_STREAM,
	FS_THREAD_DATABASE,
	FS_THREAD_BACKEND
};
enum
{
	FS_MAX_FILENAME = 256,
	IWD_FILENAME_SIZE = 256,
	IWD_EXTENSION_LENGTH = 4,
	IWD_MAX_HASH_SIZE = 1024
};
#include "dvar_types.h"
#include "com_memory.h"
#include "zlib_prefix.h"
#include "unzip_layout.h"
typedef unz_s *unzFile;
struct fileInIwd_s
{
	unsigned long pos;
	char *name;
	fileInIwd_s *next;
};
struct iwd_t
{
	char iwdFilename[256];
	char iwdBasename[256];
	char iwdGamename[256];
	unzFile handle;
	volatile unsigned int hasOpenFile;
	int numfiles;
	byte referenced;
	unsigned int hashSize;
	fileInIwd_s **hashTable;
	fileInIwd_s *buildBuffer;
};
struct directory_t
{
	char path[256], gamedir[256];
};
struct searchpath_s
{
	searchpath_s *next;
	iwd_t *iwd;
	directory_t *dir;
	int bLocalized, ignore, ignorePureCheck, language;
};
union qfile_gus
{
	FILE *o;
	unzFile z;
};
struct qfile_us
{
	qfile_gus file;
	int iwdIsClone;
};
struct fileHandleData_t
{
	qfile_us handleFiles;
	int handleSync, fileSize, zipFilePos;
	iwd_t *zipFile;
	int streamed;
	char name[256];
};
extern searchpath_s *fs_searchpaths;
extern fileHandleData_t fsh[62];
extern const dvar_s *fs_basepath, *fs_homepath, *fs_cdpath, *fs_basegame, *fs_gameDirVar, *fs_debug, *fs_ignoreLocalized, *fs_copyfiles, *fs_usedevdir;
extern char fs_gamedir[256], lastValidBase[256], lastValidGame[256];
extern int fs_loadStack, com_fileAccessed, fs_iwdFileCount;
extern int hunk_highPermanent, hunk_memSize;
int Sys_DirectoryHasContents(const char *);
char **Sys_ListFiles(const char *, const char *, const char *, int *, int);
void Sys_FreeFileList(char **);
extern "C"
{
	unzFile unzOpen(const char *);
	unzFile unzReOpen(const char *, const unz_s *);
	int unzGetGlobalInfo(unzFile, unz_global_info_s *);
	int unzGoToFirstFile(unzFile);
	int unzGoToNextFile(unzFile);
	int unzGetCurrentFileInfo(unzFile, unz_file_info_s *, char *, unsigned long, void *, unsigned long, char *, unsigned long);
	int unzGetCurrentFileInfoPosition(unzFile, unsigned long *);
	int unzSetCurrentFileInfoPosition(unzFile, unsigned long);
	int unzOpenCurrentFile(unzFile);
	int unzClose(unzFile);
	int unzCloseCurrentFile(unzFile);
	int unzReadCurrentFile(unzFile, void *, unsigned);
}

enum
{
	FS_MAX_FILE_HANDLES = 62,
	FS_MAIN_THREAD_HANDLE_FIRST = 1,
	FS_MAIN_THREAD_HANDLE_COUNT = 49,
	FS_STREAM_THREAD_HANDLE_FIRST = 50,
	FS_DATABASE_THREAD_HANDLE_FIRST = 60,
	FS_STREAM_THREAD_HANDLE_COUNT = 10,
	FS_BACKEND_THREAD_HANDLE_FIRST = 61,
	FS_SINGLE_THREAD_HANDLE_COUNT = 1
};
extern void Z_Free(void *);
extern const char *Sys_Cwd();
extern const char *Sys_DefaultCDPath();
extern const char *Sys_DefaultHomePath();
void Sys_Mkdir(const char *path);
extern const dvar_s *Dvar_RegisterInt(const char *, int, int, int, unsigned short, const char *);
extern const dvar_s *Dvar_RegisterBool(const char *, bool, unsigned short, const char *);
extern const dvar_s *Dvar_RegisterString(const char *, const char *, unsigned short, const char *);
extern void Dvar_SetStringByName(const char *, const char *);
extern void Dvar_SetBool(dvar_s *, bool);

extern bool com_fullyInitialized;


long FS_HashFileName(const char *, int);
void *Hunk_AllocateTempMemory(int size);
void FS_FCloseFile(int h);
int FS_Read(
	void *buffer,
	int len,
	int h);
extern "C" int FS_ReadFile(const char *, void **);
extern "C" void FS_FreeFile(void *);
void FS_InitFilesystem();
unsigned int FS_FOpenFileByMode(char *qpath, int *f, fsMode_t mode);

#endif
