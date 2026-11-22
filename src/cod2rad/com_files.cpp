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
#include "com_files.h"
#include "universal/assertive.h"
#include "q_shared.h"
#include <windows.h>
#include "cmdlib.h"

searchpath_s *fs_searchpaths = 0;
fileHandleData_t fsh[62];
const dvar_s *fs_basepath, *fs_homepath, *fs_cdpath, *fs_basegame, *fs_gameDirVar;
const dvar_s *fs_debug, *fs_ignoreLocalized, *fs_copyfiles, *fs_usedevdir;
char fs_gamedir[256], lastValidBase[256], lastValidGame[256];
int fs_loadStack, com_fileAccessed, fs_iwdFileCount = 0;

enum
{
	FS_PATH_SUFFIX_PREFIX_LENGTH = 10,
	FS_PATH_SUFFIX_CAPACITY = 64
};

int FS_GetFileOsPath(const char *filename, char *ospath);
static bool FS_PathMatchesLocation(const char *gameName, int location);
static bool FS_UseLocalizedAssets();
int FS_FOpenFileWriteToDir(const char *filename, const char *dir);
int FS_Delete(const char *filename);
extern bool Sys_IsMainThread();
void FS_Shutdown();
void Dvar_SetString(dvar_s *dvar, const char *value);
void FS_CheckFileSystemStarted();
static void FS_AddSearchPath(searchpath_s *search);
static int FS_HandleForFile(FsThread thread);
FILE *FS_FileForHandle(int f);
int FS_filelength(int f);
static void FS_ReplaceSeparators(char *path);
static void FS_BuildOSPathForThread(const char *base, const char *game, const char *qpath, char ospath[], FsThread thread);
void FS_BuildOSPath(const char *base, const char *game, const char *qpath, char ospath[]);
static int FS_CreatePath(char *OSPath);
static void FS_CopyFile(char *fromOSPath, FILE *toOSPath);
inline void FS_CopyFile(char *fromOSPath, char *toOSPath);
static int FS_FilenameCompare(const char *s1, const char *s2);
static bool FS_IsBackupSubStr(const char *filenameSubStr);
static bool FS_SanitizeFilename(
	const char *filename,
	char sanitizedName[],
	int sanitizedNameSize);
static bool FS_FilesAreLoadedGlobally(const char *filename);
int FS_FOpenFileRead(const char *filename, int *file);
static iwd_t *FS_LoadZipFile(char *zipfile, const char *basename);
static int FS_PathCmp(const char *s1, const char *s2);
static void FS_DisplayPath(int languageCull);

char *FS_FormatPathSuffix(const char *path);
static int iwdsort(const void *a, const void *b);
static void FS_AddIwdFilesForGameDirectory(const char *path, const char *dir);
static void FS_AddGameDirectory(const char *path, const char *dir, int bLanguageDirectory, int iLanguage);
static void FS_AddLocalizedGameDirectory(const char *path, const char *gameName);
static void FS_RegisterDvars();
void FS_Startup(const char *gameName);
static bool FS_GetDefaultConfig();

static void FS_FreeMem(void *buffer);
int FS_FOpenFileWriteCurrentThread(const char *filename);
int FS_FileCompare(const char *leftPath, const char *rightPath);
void FS_Path_f();
int FS_FOpenTextFileWrite(const char *filename);
int FS_FOpenFileAppend(const char *filename);
int FS_FOpenFileWrite(const char *filename);
int FS_OpenFileOverwrite(const char *filename);
static void FS_Restart(int localClientNum, int checksumFeed);
void Com_GetBspFilename(char *filename, unsigned int size, const char *mapname);
int FS_FOpenFileReadCurrentThread(const char *filename, int *file);

/*
=============
FS_UseLocalizedAssets
=============
*/
static bool FS_UseLocalizedAssets()
{
	return !fs_ignoreLocalized->current.enabled;
}

/*
=============
FS_HashFileName
=============
*/
long FS_HashFileName(const char *fname, int hashSize)
{
	long hash = 0;
	for (int i = 0; fname[i]; ++i)
	{
		int letter = tolower(fname[i]);
		if (letter == '.')
			break;
		if (letter == '\\')
			letter = '/';
		hash += letter * (i + 119);
	}
	hash = hash ^ (hash >> 10) ^ (hash >> 20);
	return hash & (hashSize - 1);
}

/*
=============
FS_FreeMem
=============
*/
static void FS_FreeMem(void *buffer)
{
	Hunk_FreeTempMemory(buffer);
}

/*
=============
FS_CheckFileSystemStarted
=============
*/
void FS_CheckFileSystemStarted()
{
	if (!fs_searchpaths)
		Com_Error(ERR_FATAL, "Filesystem call made without initialization\n");
}

/*
=============
FS_HandleForFile
=============
*/
static int FS_HandleForFile(FsThread thread)
{
	int first, count;
	switch (thread)
	{
	case FS_THREAD_MAIN:
		first = FS_MAIN_THREAD_HANDLE_FIRST;
		count = FS_MAIN_THREAD_HANDLE_COUNT;
		break;
	case FS_THREAD_STREAM:
		first = FS_STREAM_THREAD_HANDLE_FIRST;
		count = FS_STREAM_THREAD_HANDLE_COUNT;
		break;
	case FS_THREAD_BACKEND:
		first = FS_BACKEND_THREAD_HANDLE_FIRST;
		count = FS_SINGLE_THREAD_HANDLE_COUNT;
		break;
	default:
		first = FS_DATABASE_THREAD_HANDLE_FIRST;
		count = FS_SINGLE_THREAD_HANDLE_COUNT;
		break;
	}

	for (int i = 0; i < count; ++i)
		if (!fsh[first + i].handleFiles.file.o)
			return first + i;

	if (thread == FS_THREAD_MAIN)
	{
		for (int i = 1; i < FS_MAX_FILE_HANDLES; ++i)
			Com_Printf(CON_CHANNEL_FILES, "FILE %2i: '%s' 0x%x\n", i, fsh[i].name, fsh[i].handleFiles.file.o);
		Com_Error(ERR_DROP, "FS_HandleForFile: none free");
	}

	Com_PrintWarning(CON_CHANNEL_FILES, "FILE %2i: '%s' 0x%x\n", first, fsh[first].name, fsh[first].handleFiles.file.o);
	Com_PrintWarning(CON_CHANNEL_FILES, "FS_HandleForFile: none free (%d)\n", thread);
	return 0;
}

/*
=============
FS_FileForHandle
=============
*/
FILE *FS_FileForHandle(int f)
{
	iassert(!fsh[f].zipFile);
	iassert(fsh[f].handleFiles.file.o);
	return fsh[f].handleFiles.file.o;
}

/*
================
FS_filelength

If this is called on a non-unique FILE (from a pak file),
it will return the size of the pak file, not the expected
size of the file.
================
*/
int FS_filelength(int f)
{
	FS_CheckFileSystemStarted();
	if (fsh[f].zipFile)
		return fsh[f].handleFiles.file.z->cur_file_info.uncompressed_size;
	int pos;
	int end;
	FILE *h;

	h = FS_FileForHandle(f);
	pos = ftell(h);
	fseek(h, 0, SEEK_END);
	end = ftell(h);
	fseek(h, pos, SEEK_SET);

	return end;
}

/*
====================
FS_ReplaceSeparators

Fix things up differently for win/unix/mac
====================
*/
static void FS_ReplaceSeparators(char *path)
{
	char *src = path;
	char *dst = path;
	bool wasSep = false;
	while (*src)
	{
		if (*src == '/' || *src == '\\')
		{
			if (!wasSep)
			{
				wasSep = true;
				*dst++ = '\\';
			}
		}
		else
		{
			wasSep = false;
			*dst++ = *src;
		}
		++src;
	}
	*dst = 0;
}

/*
=============
FS_BuildOSPathForThread
=============
*/
static void FS_BuildOSPathForThread(const char *base, const char *game, const char *qpath, char ospath[], FsThread thread)
{
	if (!game || !*game)
		game = fs_gamedir;
	int baseLength = strlen(base), gameLength = strlen(game), qpathLength = strlen(qpath);
	if (baseLength + gameLength + qpathLength + 2 >= 256)
		Com_Error(ERR_FATAL, "FS_BuildOSPath: os path length exceeded\n");
	memcpy(ospath, base, baseLength);
	ospath[baseLength] = '/';
	memcpy(ospath + baseLength + 1, game, gameLength);
	ospath[baseLength + gameLength + 1] = '/';
	memcpy(ospath + baseLength + gameLength + 2, qpath, qpathLength + 1);
	FS_ReplaceSeparators(ospath);
}

/*
============
FS_CreatePath

Creates any directories needed to store the given filename
============
*/
static int FS_CreatePath(char *OSPath)
{
	if (strstr((const char *)OSPath, "::"))
	{
		Com_PrintWarning(CON_CHANNEL_FILES, "WARNING: refusing to create relative path \"%s\"\n", OSPath);
		return 1;
	}
	for (char *ofs = OSPath + 1; *ofs; ++ofs)
	{
		if (*ofs == '\\')
		{
			*ofs = 0;
			Sys_Mkdir(OSPath);
			*ofs = '\\';
		}
	}
	return 0;
}

/*
=============
FS_OSFileExists
=============
*/
static bool FS_OSFileExists(const char *ospath)
{
	FILE *file = fopen(ospath, "rb");
	if (!file)
		return false;
	fclose(file);
	return true;
}

/*
=============
FS_OSFileLength
=============
*/
static int FS_OSFileLength(const char *ospath)
{
	FILE *file = fopen(ospath, "rb");
	if (!file)
		return -1;
	fseek(file, 0, SEEK_END);
	int length = ftell(file);
	fclose(file);
	return length;
}

// Stand-in for unknown original code, see docs/RECONSTRUCTION_NOTES.md (S5).
static const char fsReadBinaryMode[] = "rb";

/*
=============
FS_CopyFile
=============
*/
inline void FS_CopyFile(char *fromOSPath, char *toOSPath)
{
	FILE *source = fopen(fromOSPath, fsReadBinaryMode);
	if (source)
		FS_CopyFile(toOSPath, source);
}

/*
=============
FS_CopyFile

Stand-in for unknown original code, see docs/RECONSTRUCTION_NOTES.md (S6).
=============
*/
static void FS_CopyFile(char *destination, FILE *source)
{
	long originalPosition = ftell(source);
	fseek(source, 0, SEEK_END);
	size_t length = (size_t)ftell(source);
	fseek(source, originalPosition, SEEK_SET);
	unsigned char *buffer = (unsigned char *)malloc(length);
	if (fread(buffer, 1, length, source) != length)
		Com_Error(ERR_FATAL, "Short read in FS_CopyFile()\n");
	fclose(source);
	if (FS_CreatePath(destination))
	{
		free(buffer);
		return;
	}
	FILE *output = fopen(destination, "wb");
	if (!output)
	{
		free(buffer);
		return;
	}
	if (fwrite(buffer, 1, length, output) != length)
		Com_Error(ERR_FATAL, "Short write in FS_CopyFile()\n");
	fclose(output);
	free(buffer);
}

/*
=============
FS_Rename
=============
*/
int FS_Rename(
	const char *from, const char *fromDir, const char *to, const char *toDir)
{
	char newPath[FS_MAX_FILENAME];
	char oldPath[FS_MAX_FILENAME];
	FS_CheckFileSystemStarted();
	FS_BuildOSPathForThread(
	    fs_homepath->current.string, fromDir, from, oldPath, FS_THREAD_MAIN);
	FS_BuildOSPathForThread(
	    fs_homepath->current.string, toDir, to, newPath, FS_THREAD_MAIN);
	if (fs_debug->current.integer)
		Com_Printf(CON_CHANNEL_FILES, "FS_Rename: %s --> %s\n", oldPath, newPath);
	int renameStatus = rename(oldPath, newPath);
	if (renameStatus)
	{
		remove(newPath);
		renameStatus = rename(oldPath, newPath);
		if (renameStatus)
		{
			FS_CopyFile(oldPath, newPath);
			return remove(oldPath);
		}
	}
	return renameStatus;
}

/*
=============
FS_GetHandleAndOpenFile
=============
*/
static int FS_GetHandleAndOpenFile(
	const char *filename,
	FILE *file,
	FsThread thread)
{
	int handle;

	handle = FS_HandleForFile(thread);
	fsh[handle].zipFile = 0;
	fsh[handle].handleFiles.file.o = file;
	I_strncpyz(fsh[handle].name, filename, sizeof(fsh[handle].name));
	fsh[handle].handleSync = 0;
	return handle;
}

/*
=============
FS_FileOpenWriteBinary
=============
*/
static FILE *FS_FileOpenWriteBinary(const char *filename)
{
	return fopen(filename, "wb");
}

/*
=============
FS_FOpenFileWriteToDirForThread
=============
*/
static int FS_FOpenFileWriteToDirForThread(
	const char *filename, const char *dir, FsThread thread)
{
	char ospath[FS_MAX_FILENAME];
	FS_CheckFileSystemStarted();
	FS_BuildOSPathForThread(fs_homepath->current.string, dir,
	                        filename, ospath, FS_THREAD_MAIN);
	if (fs_debug->current.integer)
		Com_Printf(CON_CHANNEL_FILES, "FS_FOpenFileWriteToDirForThread: %s\n", ospath);
	if (FS_CreatePath(ospath))
		return 0;
	FILE *file = FS_FileOpenWriteBinary(ospath);
	if (!file)
		return 0;
	return FS_GetHandleAndOpenFile(filename, file, thread);
}

/*
=============
FS_FOpenFileWriteCurrentThread
=============
*/
int FS_FOpenFileWriteCurrentThread(const char *filename)
{
	if (Sys_IsMainThread())
		return FS_FOpenFileWriteToDirForThread(filename, fs_gamedir, FS_THREAD_MAIN);
	Com_PrintError(CON_CHANNEL_ERROR, "FS_FOpenFileWriteCurrentThread for an unknown thread\n");
	return 0;
}

/*
=============
FS_FOpenTextFileWrite
=============
*/
int FS_FOpenTextFileWrite(const char *filename)
{
	char ospath[FS_MAX_FILENAME];
	FILE *file;
	int handle;

	FS_CheckFileSystemStarted();
	handle = FS_HandleForFile(FS_THREAD_MAIN);
	fsh[handle].zipFile = 0;
	FS_BuildOSPathForThread(
	    fs_homepath->current.string,
	    fs_gamedir,
	    filename,
	    ospath,
	    FS_THREAD_MAIN);
	if (fs_debug->current.integer)
		Com_Printf(CON_CHANNEL_FILES, "FS_FOpenFileWrite: %s\n", ospath);
	if (FS_CreatePath(ospath))
		return 0;

	file = fopen(ospath, "w+t");
	fsh[handle].handleFiles.file.o = file;
	I_strncpyz(fsh[handle].name, filename, sizeof(fsh[handle].name));
	fsh[handle].handleSync = 0;
	if (!fsh[handle].handleFiles.file.o)
		handle = 0;
	return handle;
}

/*
=============
FS_FOpenFileAppend
=============
*/
int FS_FOpenFileAppend(const char *filename)
{
	char ospath[FS_MAX_FILENAME];
	int f;

	FS_CheckFileSystemStarted();
	f = FS_HandleForFile(FS_THREAD_MAIN);
	fsh[f].zipFile = 0;
	I_strncpyz(fsh[f].name, filename, sizeof(fsh[f].name));
	FS_BuildOSPathForThread(fs_homepath->current.string, fs_gamedir, filename, ospath, FS_THREAD_MAIN);
	if (fs_debug->current.integer)
		Com_Printf(CON_CHANNEL_FILES, "FS_FOpenFileAppend: %s\n", ospath);
	if (FS_CreatePath(ospath))
		return 0;

	fsh[f].handleFiles.file.o = fopen(ospath, "at");
	fsh[f].handleSync = 0;
	if (!fsh[f].handleFiles.file.o)
		f = 0;
	return f;
}

/*
=============
FS_ReturnPath
=============
*/
static int FS_ReturnPath(
	const char *path, char *parentPath, int *pathDepth)
{
	int depth = 0;
	*parentPath = 0;
	int lastSeparator = 0;
	int length;
	for (length = 0; path[length]; ++length)
	{
		if (path[length] == '/' || path[length] == '\\')
		{
			lastSeparator = length;
			++depth;
		}
	}
	strcpy(parentPath, path);
	parentPath[lastSeparator] = 0;
	if (lastSeparator + 1 == length)
		--depth;
	*pathDepth = depth;
	return lastSeparator;
}

/*
=============
FS_FileCompare
=============
*/
int FS_FileCompare(const char *leftPath, const char *rightPath)
{
	FILE *leftFile;
	FILE *rightFile;
	long originalPosition;
	size_t leftLength;
	size_t rightLength;
	unsigned char *leftBuffer;
	unsigned char *rightBuffer;
	unsigned char *leftCursor;
	unsigned char *rightCursor;
	size_t index;

	leftFile = fopen(leftPath, "rb");
	if (!leftFile)
	{
		Com_Error(ERR_FATAL, "FS_FileCompare: %s does not exist\n", leftPath);
	}
	rightFile = fopen(rightPath, "rb");
	if (!rightFile)
	{
		fclose(leftFile);
		return 0;
	}

	originalPosition = ftell(leftFile);
	fseek(leftFile, 0, SEEK_END);
	leftLength = (size_t)ftell(leftFile);
	fseek(leftFile, originalPosition, SEEK_SET);
	originalPosition = ftell(rightFile);
	fseek(rightFile, 0, SEEK_END);
	rightLength = (size_t)ftell(rightFile);
	fseek(rightFile, originalPosition, SEEK_SET);
	if (leftLength != rightLength)
	{
		fclose(leftFile);
		fclose(rightFile);
		return 0;
	}

	leftBuffer = (unsigned char *)Z_MallocInternal((int)leftLength);
	if (fread(leftBuffer, 1, leftLength, leftFile) != leftLength)
	{
		Com_Error(ERR_FATAL, "Short read in FS_FileCompare()\n");
	}
	fclose(leftFile);
	rightBuffer = (unsigned char *)Z_MallocInternal((int)rightLength);
	if (fread(rightBuffer, 1, rightLength, rightFile) != rightLength)
	{
		Com_Error(ERR_FATAL, "Short read in FS_FileCompare()\n");
	}
	fclose(rightFile);

	leftCursor = leftBuffer;
	rightCursor = rightBuffer;
	for (index = 0; index < leftLength; ++index, ++leftCursor, ++rightCursor)
	{
		if (*leftCursor != *rightCursor)
		{
			free(leftBuffer);
			free(rightBuffer);
			return 0;
		}
	}
	free(leftBuffer);
	free(rightBuffer);
	return 1;
}

/*
============
FS_ReadFile

Filename are relative to the quake search path
a null buffer will just return the file length without loading
============
*/
void *Hunk_AllocateTempMemory(int size)
{
	return Hunk_AllocateTempMemoryInternal(size);
}

/*
===================
FS_BuildOSPath

Qpath may have either forward or backwards slashes
===================
*/
void FS_BuildOSPath(const char *base, const char *game, const char *qpath, char ospath[])
{
	FS_BuildOSPathForThread(base, game, qpath, ospath, FS_THREAD_MAIN);
}

/*
==============
FS_FCloseFile

If the FILE pointer is an open pak file, leave it open.

For some reason, other dll's can't just cal fclose()
on files returned by FS_FOpenFile...
==============
*/
void FS_FCloseFile(int h)
{
	FS_CheckFileSystemStarted();
	iassert(!fsh[h].streamed);
	if (fsh[h].zipFile)
	{
		fileHandleData_t *fileHandle;

		fileHandle = &fsh[h];
		unzCloseCurrentFile(fileHandle->handleFiles.file.z);
		if (fsh[h].handleFiles.iwdIsClone)
		{
			unzClose(fileHandle->handleFiles.file.z);
		}
		else
		{
			iassert(fsh[h].zipFile->hasOpenFile);
			fsh[h].zipFile->hasOpenFile = 0;
		}
		Com_Memset(&fsh[h], 0, sizeof(fsh[h]));
		return;
	}
	if (h)
		fclose(FS_FileForHandle(h));
	Com_Memset(&fsh[h], 0, sizeof(fsh[h]));
}

/*
===========
FS_FilenameCompare

Ignore case and seprator char distinctions
===========
*/
static int FS_FilenameCompare(const char *s1, const char *s2)
{
	int c1, c2;
	do
	{
		c1 = *s1++;
		c2 = *s2++;
		if (I_islower(c1))
			c1 -= 'a' - 'A';
		if (I_islower(c2))
			c2 -= 'a' - 'A';
		if (c1 == '\\' || c1 == ':')
			c1 = '/';
		if (c2 == '\\' || c2 == ':')
			c2 = '/';
		if (c1 != c2)
			return -1;
	} while (c1);
	return 0;
}

/*
=============
FS_IsBackupSubStr
=============
*/
static bool FS_IsBackupSubStr(const char *filenameSubStr)
{
	if (filenameSubStr[0] == '.' && filenameSubStr[1] == filenameSubStr[0])
		return true;
	if (filenameSubStr[0] == ':' && filenameSubStr[1] == filenameSubStr[0])
		return true;
	return false;
}

/*
=============
FS_SanitizeFilename
=============
*/
static bool FS_SanitizeFilename(
	const char *filename,
	char sanitizedName[],
	int sanitizedNameSize)
{
	char comparisonCharacter;
	char currentCharacter;
	char nextCharacter;
	int srcIndex;
	int dstIndex;

	iassert(sanitizedNameSize > 0);
	for (srcIndex = 0;; ++srcIndex)
	{
		comparisonCharacter = filename[srcIndex];
		if (comparisonCharacter != '/' && comparisonCharacter != '\\')
			break;
	}

	currentCharacter = filename[srcIndex];
	dstIndex = 0;
	while (currentCharacter)
	{
		if (FS_IsBackupSubStr(&filename[srcIndex]))
		{
			return false;
		}

		if (currentCharacter != '.' ||
		    ((nextCharacter = filename[srcIndex + 1]) != '\0' &&
		     nextCharacter != '/' && nextCharacter != '\\'))
		{
			if (dstIndex + 1 >= sanitizedNameSize)
				return false;

			iassert(dstIndex <= srcIndex);
			if (currentCharacter == '/' || currentCharacter == '\\')
			{
				sanitizedName[dstIndex] = '/';
				while (1)
				{
					nextCharacter = filename[srcIndex + 1];
					if (nextCharacter != '/' && nextCharacter != '\\')
						break;
					++srcIndex;
				}
			}
			else
			{
				sanitizedName[dstIndex] = currentCharacter;
			}
			++dstIndex;
		}
		++srcIndex;
		currentCharacter = filename[srcIndex];
	}

	sanitizedName[dstIndex] = '\0';
	return true;
}

/*
=============
FS_FilesAreLoadedGlobally
=============
*/
static bool FS_FilesAreLoadedGlobally(const char *filename)
{
	const char *extensions[] = {
	    ".hlsl", ".txt", ".cfg", ".levelshots", ".menu", ".arena", ".str", ""};
	int length = (int)strlen(filename);
	for (int index = 0; *extensions[index]; ++index)
	{
		int extensionLength = (int)strlen(extensions[index]);
		if (!I_stricmp(filename + length - extensionLength, extensions[index]))
			return true;
	}
	return false;
}

#define MAX_FOUND_FILES 8192
#define FILE_LIST_HUNK_SIZE 0x20000

/*
=============
FS_AddFileToList
=============
*/
static int FS_AddFileToList(
	HunkUser *user, const char *name, const char * list[], int count)
{
	if (count == MAX_FOUND_FILES - 1)
		return count;

	for (int index = 0; index < count; ++index)
	{
		if (!I_strnicmp(name, list[index], INT_MAX))
			return count;
	}

	char *copy = (char *)Hunk_UserAlloc(user, strlen(name) + 1, 1);
	strcpy(copy, name);
	list[count] = copy;
	return count + 1;
}

/*
=============
FS_FOpenFileReadForThread
=============
*/
static int FS_FOpenFileReadForThread(
	const char *filename, int *file, FsThread thread)
{
	char sanitizedName[FS_MAX_FILENAME];
	char ospath[FS_MAX_FILENAME];
	char copyPath[FS_MAX_FILENAME];
	long hash = 0;
	iwd_t *iwd;
	FS_CheckFileSystemStarted();
	if (!FS_SanitizeFilename(filename, sanitizedName, sizeof(sanitizedName)))
	{
		if (file)
			*file = 0;
		return -1;
	}
	if (!file)
	{
		for (searchpath_s *search = fs_searchpaths; search; search = search->next)
		{
			if (search->bLocalized && !FS_UseLocalizedAssets())
				continue;
			if (search->iwd)
				hash = FS_HashFileName(sanitizedName, search->iwd->hashSize);
			if (search->iwd && search->iwd->hashTable[hash])
			{
				iwd = search->iwd;
				fileInIwd_s *entry = iwd->hashTable[hash];
				do
				{
					if (!FS_FilenameCompare(entry->name, sanitizedName))
						return 1;
					entry = entry->next;
				} while (entry);
			}
			else
			{
				directory_t *dir = search->dir;
				if (dir)
				{
					FS_BuildOSPathForThread(dir->path, dir->gamedir,
					                        sanitizedName, ospath, thread);
					if (!_access(ospath, 0))
						return 1;
				}
			}
		}
		return -1;
	}
	*file = FS_HandleForFile(thread);
	if (!*file)
		return -1;
	for (searchpath_s *search = fs_searchpaths; search; search = search->next)
	{
		if (search->bLocalized && !FS_UseLocalizedAssets())
			continue;
		iwd = search->iwd;
		if (iwd)
		{
			hash = FS_HashFileName(sanitizedName, iwd->hashSize);
			if (iwd->hashTable[hash])
			{
				fileInIwd_s *entry = iwd->hashTable[hash];
				do
				{
					if (!FS_FilenameCompare(entry->name, sanitizedName))
					{
						if (!iwd->referenced && !FS_FilesAreLoadedGlobally(sanitizedName))
							iwd->referenced = 1;
						unsigned int wasOpen = iwd->hasOpenFile;
						if (!wasOpen)
							iwd->hasOpenFile = 1;
						if (wasOpen == 1)
						{
							fsh[*file].handleFiles.iwdIsClone = 1;
							fsh[*file].handleFiles.file.z = unzReOpen(iwd->iwdFilename, iwd->handle);
							if (!fsh[*file].handleFiles.file.z)
							{
								if (thread == FS_THREAD_MAIN)
									Com_Error(ERR_FATAL, "Couldn't reopen %s", iwd->iwdFilename);
								FS_FCloseFile(*file);
								*file = 0;
								return -1;
							}
						}
						else
						{
							fsh[*file].handleFiles.iwdIsClone = 0;
							fsh[*file].handleFiles.file.z = iwd->handle;
						}
						I_strncpyz(fsh[*file].name, sanitizedName, sizeof(fsh[*file].name));
						fsh[*file].zipFile = iwd;
						unz_s *zip = fsh[*file].handleFiles.file.z;
						FILE *savedFile = zip->file;
						file_in_zip_read_info_s *savedRead = zip->pfile_in_zip_read;
						unzSetCurrentFileInfoPosition(iwd->handle, entry->pos);
						Com_Memcpy(zip, iwd->handle, sizeof(*zip));
						zip->file = savedFile;
						zip->pfile_in_zip_read = savedRead;
						unzOpenCurrentFile(fsh[*file].handleFiles.file.z);
						fsh[*file].zipFilePos = entry->pos;
						if (fs_debug->current.integer && thread == FS_THREAD_MAIN)
							Com_Printf(CON_CHANNEL_FILES, "FS_FOpenFileRead: %s (found in '%s')\n",
							           sanitizedName, iwd->iwdFilename);
						return zip->cur_file_info.uncompressed_size;
					}
					entry = entry->next;
				} while (entry);
				continue;
			}
		}
		directory_t *dir = search->dir;
		if (!dir)
			continue;
		FS_BuildOSPathForThread(dir->path, dir->gamedir, sanitizedName, ospath, thread);
		FILE *stream = fopen(ospath, "rb");
		fsh[*file].handleFiles.file.o = stream;
		if (!stream)
			continue;
		I_strncpyz(fsh[*file].name, sanitizedName, sizeof(fsh[*file].name));
		fsh[*file].zipFile = 0;
		if (fs_debug->current.integer && thread == FS_THREAD_MAIN)
			Com_Printf(CON_CHANNEL_FILES, "FS_FOpenFileRead: %s (found in '%s/%s')\n",
			           sanitizedName, dir->path, dir->gamedir);
		if (fs_copyfiles->current.enabled &&
		    !I_strnicmp(dir->path, fs_cdpath->current.string, INT_MAX))
		{
			FS_BuildOSPathForThread(fs_basepath->current.string, dir->gamedir,
			                        sanitizedName, copyPath, thread);
			FS_CopyFile(ospath, copyPath);
		}
		return FS_filelength(*file);
	}
	if (fs_debug->current.integer && thread == FS_THREAD_MAIN)
		Com_Printf(CON_CHANNEL_FILES, "Can't find %s\n", filename);
	*file = 0;
	return -1;
}

/*
===========
FS_FOpenFileRead

Finds the file in the search path.
Returns filesize and an open FILE pointer.
Used for streaming data out of either a
separate file or a ZIP file.
===========
*/
int FS_FOpenFileRead(const char *filename, int *file)
{
	com_fileAccessed = 1;
	return FS_FOpenFileReadForThread(filename, file, FS_THREAD_MAIN);
}

/*
=============
FS_FOpenFileReadCurrentThread
=============
*/
int FS_FOpenFileReadCurrentThread(const char *filename, int *file)
{
	if (Sys_IsMainThread())
		return FS_FOpenFileReadForThread(filename, file, FS_THREAD_MAIN);
	Com_PrintError(CON_CHANNEL_ERROR, "FS_FOpenFileReadCurrentThread for an unknown thread\n");
	if (file)
		*file = 0;
	return -1;
}

/*
=============
FS_FileExistsInDirectory
=============
*/
static bool FS_FileExistsInDirectory(const char *dir, const char *filename)
{
	FILE *file = fopen(va("%s/%s", dir, filename), "rb");
	if (!file)
		return false;
	fclose(file);
	return true;
}

/*
=================
FS_Read

Properly handles partial reads
=================
*/
int FS_Read(
	void *buffer,
	int len,
	int h)
{
	int remaining;
	int bytesRead;
	int tries;
	unsigned char *current;
	FILE *file;

	FS_CheckFileSystemStarted();
	if (!h)
		return 0;
	if (fsh[h].zipFile)
		return unzReadCurrentFile(fsh[h].handleFiles.file.z, buffer, len);

	file = FS_FileForHandle(h);
	current = (unsigned char *)buffer;
	remaining = len;
	tries = 0;
	while (remaining)
	{
		bytesRead = (int)fread(current, 1, remaining, file);
		if (!bytesRead)
		{
			if (tries)
				return len - remaining;
			tries = 1;
		}
		else if (bytesRead == -1)
		{
			if (h >= FS_STREAM_THREAD_HANDLE_FIRST &&
			    h < FS_DATABASE_THREAD_HANDLE_FIRST)
			{
				return -1;
			}
			Com_Error(ERR_FATAL, "FS_Read: -1 bytes read");
		}
		remaining -= bytesRead;
		current += bytesRead;
	}
	return len;
}

/*
=============
FS_ReadFile
=============
*/
extern "C" int FS_ReadFile(const char *qpath, void **buffer)
{
	unsigned char *buf;
	int h;
	int len;

	FS_CheckFileSystemStarted();
	if (!qpath || !*qpath)
	{
		Com_Error(ERR_FATAL, "FS_ReadFile with empty name\n");
	}

	buf = 0;
	len = FS_FOpenFileRead(qpath, &h);
	if (!h)
	{
		if (buffer)
			*buffer = buf;
		return -1;
	}

	if (!buffer)
	{
		FS_FCloseFile(h);
		return len;
	}

	++fs_loadStack;
	buf = (unsigned char *)Hunk_AllocateTempMemory(len + 1);
	*buffer = buf;
	FS_Read(buf, len, h);
	buf[len] = '\0';
	FS_FCloseFile(h);
	return len;
}

/*
=============
FS_Delete
=============
*/
int FS_Delete(const char *filename)
{
	char ospath[FS_MAX_FILENAME];

	FS_CheckFileSystemStarted();
	if (!*filename)
		return 0;

	FS_BuildOSPathForThread(
	    fs_homepath->current.string,
	    fs_gamedir,
	    filename,
	    ospath,
	    FS_THREAD_MAIN);
	return DeleteFileA(ospath) != 0;
}

/*
=============
FS_FOpenFileWriteToDir
=============
*/
int FS_FOpenFileWriteToDir(const char *filename, const char *dir)
{
	return FS_FOpenFileWriteToDirForThread(filename, dir, FS_THREAD_MAIN);
}

/*
=============
FS_Write
=============
*/
unsigned int FS_Write(
	const char *buffer,
	unsigned int len,
	int h)
{
	const char *current;
	unsigned int remaining;
	FILE *file;
	int bytesWritten;
	int tries;

	FS_CheckFileSystemStarted();
	if (!h)
		return 0;

	file = fsh[h].handleFiles.file.o;
	current = buffer;
	remaining = len;
	tries = 0;
	while (remaining)
	{
		bytesWritten = (int)fwrite(current, 1, remaining, file);
		if (!bytesWritten)
		{
			if (tries)
				return 0;
			tries = 1;
		}
		if (bytesWritten == -1)
			return 0;
		remaining -= bytesWritten;
		current += bytesWritten;
	}
	if (fsh[h].handleSync)
		fflush(file);
	return len;
}

/*
=============
FS_WriteFileToDir
=============
*/
int FS_WriteFileToDir(
	const char *filename, const char *path, const char *buffer,
	unsigned int size)
{
	FS_CheckFileSystemStarted();
	const int file =
	    FS_FOpenFileWriteToDir(filename, path);
	if (!file)
	{
		Com_Printf(CON_CHANNEL_FILES, "Failed to open %s\n", filename);
		return 0;
	}

	const unsigned int written = FS_Write(buffer, size, file);
	FS_FCloseFile(file);
	if (written == size)
		return 1;

	FS_Delete(filename);
	return 0;
}

/*
=============
FS_FOpenFileWrite
=============
*/
int FS_FOpenFileWrite(const char *filename)
{
	return FS_FOpenFileWriteToDirForThread(filename, fs_gamedir, FS_THREAD_MAIN);
}

/*
=============
FS_WriteFile
=============
*/
int FS_WriteFile(
	const char *filename, const char *buffer, unsigned int size)
{
	FS_CheckFileSystemStarted();
	const int file =
	    FS_FOpenFileWrite(filename);
	if (!file)
	{
		Com_Printf(CON_CHANNEL_FILES, "Failed to open %s\n", filename);
		return 0;
	}

	const unsigned int actualSize = FS_Write(buffer, size, file);
	FS_FCloseFile(file);
	if (actualSize == size)
		return 1;

	FS_Delete(filename);
	return 0;
}

/*
=============
FS_FreeFile
=============
*/
extern "C" void FS_FreeFile(void *buffer)
{
	FS_CheckFileSystemStarted();
	--fs_loadStack;
	FS_FreeMem(buffer);
}

/*
=============
FS_GetFileOsPath
=============
*/
int FS_GetFileOsPath(const char *filename, char *ospath)
{
	char sanitizedName[FS_MAX_FILENAME];
	if (!FS_SanitizeFilename(filename, sanitizedName, sizeof(sanitizedName)))
		return -1;
	for (searchpath_s *search = fs_searchpaths; search; search = search->next)
	{
		if (search->bLocalized && !FS_UseLocalizedAssets())
			continue;
		if (search->iwd)
			continue;
		directory_t *dir = search->dir;
		FS_BuildOSPathForThread(dir->path, dir->gamedir,
		                        sanitizedName, ospath, FS_THREAD_MAIN);
		FILE *file = fopen(ospath, "rb");
		if (file)
		{
			fclose(file);
			return 0;
		}
	}
	return -1;
}

/*
=============
FS_OpenFileOverwrite
=============
*/
int FS_OpenFileOverwrite(const char *filename)
{
	char ospath[FS_MAX_FILENAME];
	FS_CheckFileSystemStarted();
	if (FS_GetFileOsPath(filename, ospath) < 0)
	{
		Com_Error(ERR_DROP, "FS_FOpenFileOverWrite: Failed to open %s for writing.  It either does not exist or is in a iwd file.",
		          filename);
	}
	if (fs_debug->current.integer)
		Com_Printf(CON_CHANNEL_FILES, "FS_FOpenFileOverWrite: %s\n", ospath);
	DWORD oldAttributes = GetFileAttributesA(ospath);
	DWORD newAttributes = oldAttributes & ~FILE_ATTRIBUTE_READONLY;
	if (newAttributes != oldAttributes)
		SetFileAttributesA(ospath, newAttributes);
	FILE *file = FS_FileOpenWriteBinary(ospath);
	if (!file)
		return 0;
	return FS_GetHandleAndOpenFile(filename, file, FS_THREAD_MAIN);
}

/*
=================
FS_LoadZipFile

Creates a new pak_t in the search chain for the contents
of a zip file.
=================
*/
static iwd_t *FS_LoadZipFile(char *zipfile, const char *basename)
{
	unzFile zip;
	unz_global_info_s globalInfo;
	unz_file_info_s fileInfo;
	fileInIwd_s *buildBuffer;
	fileInIwd_s *file;
	fileInIwd_s **hashTable;
	iwd_t *iwd;
	unsigned int *headerLongs;
	unsigned int filenameBytes;
	unsigned int hashSize;
	unsigned int index;
	unsigned int hash;
	char *name;
	char filenameInZip[IWD_FILENAME_SIZE];

	zip = unzOpen(zipfile);
	if (unzGetGlobalInfo(zip, &globalInfo))
		return 0;

	fs_iwdFileCount += globalInfo.number_entry;
	filenameBytes = 0;
	unzGoToFirstFile(zip);
	for (index = 0;
	     index < globalInfo.number_entry &&
	     !unzGetCurrentFileInfo(
	         zip,
	         &fileInfo,
	         filenameInZip,
	         sizeof(filenameInZip),
	         0,
	         0,
	         0,
	         0);
	     ++index)
	{
		filenameBytes += strlen(filenameInZip) + 1;
		unzGoToNextFile(zip);
	}

	buildBuffer = (fileInIwd_s *)(Z_MallocInternal(
	    globalInfo.number_entry * sizeof(fileInIwd_s) + filenameBytes));
	name = (char *)(&buildBuffer[globalInfo.number_entry]);
	headerLongs = (unsigned int *)Z_MallocInternal(globalInfo.number_entry * sizeof(*headerLongs));

	for (hashSize = 1; hashSize <= IWD_MAX_HASH_SIZE; hashSize *= 2)
	{
		if (hashSize > globalInfo.number_entry)
			break;
	}

	iwd = (iwd_t *)Z_MallocInternal(sizeof(*iwd) + hashSize * sizeof(*hashTable));
	iwd->hashSize = hashSize;
	hashTable = (fileInIwd_s **)(iwd + 1);
	iwd->hashTable = hashTable;
	for (index = 0; index < iwd->hashSize; ++index)
		iwd->hashTable[index] = 0;

	I_strncpyz(iwd->iwdFilename, zipfile, sizeof(iwd->iwdFilename));
	I_strncpyz(iwd->iwdBasename, basename, sizeof(iwd->iwdBasename));
	if (strlen(iwd->iwdBasename) > IWD_EXTENSION_LENGTH &&
	    !I_stricmp(
	        &iwd->iwdBasename[strlen(iwd->iwdBasename) - IWD_EXTENSION_LENGTH],
	        ".iwd"))
	{
		iwd->iwdBasename[strlen(iwd->iwdBasename) - IWD_EXTENSION_LENGTH] = '\0';
	}

	iwd->handle = zip;
	iwd->numfiles = globalInfo.number_entry;
	iwd->hasOpenFile = 0;
	unzGoToFirstFile(zip);
	index = 0;
	if (index < globalInfo.number_entry)
	{
		file = buildBuffer;
		unsigned int *headerLong = headerLongs;
		do
		{
			if (unzGetCurrentFileInfo(
			        zip, &fileInfo, filenameInZip, sizeof(filenameInZip), 0, 0, 0, 0))
				break;

			if (fileInfo.uncompressed_size > 0)
				*headerLong++ = LittleLong(fileInfo.crc);

			I_strlwr(filenameInZip);
			hash = FS_HashFileName(filenameInZip, iwd->hashSize);
			file->name = name;
			strcpy(file->name, filenameInZip);
			name += strlen(filenameInZip) + 1;
			unzGetCurrentFileInfoPosition(zip, &file->pos);
			file->next = iwd->hashTable[hash];
			iwd->hashTable[hash] = file;
			unzGoToNextFile(zip);
			++file;
		} while (++index < globalInfo.number_entry);
	}

	Z_Free(headerLongs);
	iwd->buildBuffer = buildBuffer;
	return iwd;
}

/*
===========
FS_PathCmp

Ignore case and seprator char distinctions
===========
*/
static int FS_PathCmp(const char *s1, const char *s2)
{
	int c1, c2;
	do
	{
		c1 = *s1++;
		c2 = *s2++;
		if (I_islower(c1))
			c1 -= 'a' - 'A';
		if (I_islower(c2))
			c2 -= 'a' - 'A';
		if (c1 == '\\' || c1 == ':')
			c1 = '/';
		if (c2 == '\\' || c2 == ':')
			c2 = '/';
		if (c1 < c2)
			return -1;
		if (c1 > c2)
			return 1;
	} while (c1);
	return 0;
}

/*
=============
FS_FormatPathSuffix
=============
*/
char *FS_FormatPathSuffix(const char *path)
{
	static int fs_pathSuffixIndex = 0;
	static char fs_pathSuffix[2][FS_PATH_SUFFIX_CAPACITY];
	int pathIndex;
	fs_pathSuffixIndex ^= 1;
	if (strlen(path) < FS_PATH_SUFFIX_PREFIX_LENGTH)
	{
		fs_pathSuffix[fs_pathSuffixIndex][0] = 0;
	}
	else
	{
		pathIndex = FS_PATH_SUFFIX_PREFIX_LENGTH;
		memset(fs_pathSuffix[fs_pathSuffixIndex], 0,
		       sizeof(fs_pathSuffix[fs_pathSuffixIndex]));
		for (; pathIndex < FS_PATH_SUFFIX_CAPACITY; ++pathIndex)
		{
			if (!path[pathIndex] || !isalpha(path[pathIndex]))
				break;
			fs_pathSuffix[fs_pathSuffixIndex][pathIndex - FS_PATH_SUFFIX_PREFIX_LENGTH] =
			    path[pathIndex];
		}
	}
	return fs_pathSuffix[fs_pathSuffixIndex];
}

/*
=============
FS_AddSearchPath
=============
*/
static void FS_AddSearchPath(searchpath_s *search)
{
	searchpath_s **insert = &fs_searchpaths;
	if (search->bLocalized)
		while (*insert && !(*insert)->bLocalized)
			insert = &(*insert)->next;
	search->next = *insert;
	*insert = search;
}

/*
=============
FS_ComparePrefix
=============
*/
static int FS_ComparePrefix(
	const char *left, const char *right, int count)
{
	int rightCharacter;
	int leftCharacter;
	do
	{
		leftCharacter = *left++;
		rightCharacter = *right++;
		if (!count--)
			return 0;
		if (leftCharacter != rightCharacter)
			return leftCharacter >= rightCharacter ? 1 : -1;
	} while (leftCharacter);
	return 0;
}

/*
=============
FS_ListFilteredFiles
=============
*/
const char **FS_ListFilteredFiles(
	const char *path, const char *extension, searchpath_s *searchPath,
	int *numfiles)
{
	char sanitizedPath[FS_MAX_FILENAME];
	char archivePath[FS_MAX_FILENAME];
	char netpath[FS_MAX_FILENAME];
	char trimmedName[64];
	int pathDepth;

	FS_CheckFileSystemStarted();
	if (!path)
	{
		*numfiles = 0;
		return 0;
	}
	if (!extension)
		extension = "";
	if (!FS_SanitizeFilename(path, sanitizedPath, sizeof(sanitizedPath)))
	{
		*numfiles = 0;
		return 0;
	}

	bool directorySearch = I_strnicmp(extension, "/", INT_MAX) == 0;
	int pathLength = strlen(sanitizedPath);
	if (pathLength && (sanitizedPath[pathLength - 1] == '\\' ||
	                   sanitizedPath[pathLength - 1] == '/'))
		--pathLength;
	int extensionLength = strlen(extension);
	int count = 0;
	FS_ReturnPath(sanitizedPath, archivePath, &pathDepth);
	if (*sanitizedPath)
		++pathDepth;

	HunkUser *user = Hunk_UserCreate(
	    FILE_LIST_HUNK_SIZE, "FS_ListFilteredFiles", false, false, false, TRACK_MISC_SWAP);
	const char **list = (const char **)(Hunk_UserAlloc(
	    user, (MAX_FOUND_FILES + 1) * sizeof(*list), sizeof(*list)));
	*list++ = (const char *)user;

	for (searchpath_s *search = searchPath; search; search = search->next)
	{
		if (search->bLocalized && !FS_UseLocalizedAssets())
			continue;
		if (search->iwd)
		{
			iwd_t *iwd = search->iwd;
			for (int index = 0; index < iwd->numfiles; ++index)
			{
				const char *name = iwd->buildBuffer[index].name;
				int depth;
				int archivePathLength = FS_ReturnPath(name, archivePath, &depth);
				if (depth != pathDepth || pathLength > archivePathLength ||
				    (pathLength > 0 && name[pathLength] != '/') ||
				    I_strnicmp(name, sanitizedPath, pathLength))
					continue;

				if (directorySearch)
				{
					int length = strlen(name);
					if (name[length - 1] != '/')
						continue;
				}
				else if (extensionLength)
				{
					int length = strlen(name);
					if (length <= extensionLength ||
					    name[length - extensionLength - 1] != '.' ||
					    I_strnicmp(name + length - extensionLength, extension, INT_MAX))
						continue;
				}

				const char *relativeName = name + pathLength + (pathLength != 0);
				if (directorySearch)
				{
					strcpy(trimmedName, relativeName);
					trimmedName[strlen(trimmedName) - 1] = 0;
					count = FS_AddFileToList(user, trimmedName, list, count);
				}
				else
					count = FS_AddFileToList(user, relativeName, list, count);
			}
		}
		else if (search->dir)
		{
			FS_BuildOSPathForThread(search->dir->path, search->dir->gamedir,
			                        sanitizedPath, netpath, FS_THREAD_MAIN);
			int systemCount;
			char **systemFiles = Sys_ListFiles(
			    netpath, extension, 0, &systemCount, directorySearch);
			for (int index = 0; index < systemCount; ++index)
				count = FS_AddFileToList(user, systemFiles[index], list, count);
			if (systemFiles)
				Hunk_UserDestroy((HunkUser *)systemFiles[-1]);
		}
	}

	*numfiles = count;
	if (!count)
	{
		Hunk_UserDestroy(user);
		return 0;
	}
	list[count] = 0;
	return list;
}

/*
=============
FS_PathMatchesLocation
=============
*/
static bool FS_PathMatchesLocation(const char *gameName, int location)
{
	if (location == FS_LOCATION_ALL)
		return true;
	if ((location & FS_LOCATION_MAIN) && !FS_ComparePrefix(gameName, "main", 4))
		return true;
	if ((location & FS_LOCATION_DEV) && !FS_ComparePrefix(gameName, "dev", 3))
		return true;
	if ((location & FS_LOCATION_TEMP) && !FS_ComparePrefix(gameName, "temp", 4))
		return true;
	if ((location & FS_LOCATION_RAW) && !FS_ComparePrefix(gameName, "raw", 3))
		return true;
	if ((location & FS_LOCATION_RAW_SHARED) && !FS_ComparePrefix(gameName, "raw_shared", 10))
		return true;
	if ((location & FS_LOCATION_DEVRAW) && !FS_ComparePrefix(gameName, "devraw", 6))
		return true;
	return false;
}

/*
=============
FS_ListFilteredFilesInLocation
=============
*/
const char **FS_ListFilteredFilesInLocation(
	const char *path, const char *extension, int *numfiles, int location)
{
	searchpath_s *search;
	searchpath_s *head;
	searchpath_s *tail;
	HunkUser *user;
	user = Hunk_UserCreate(
	    FILE_LIST_HUNK_SIZE, "FS_ListFilteredFilesInLocation", false, false, false, TRACK_MISC_SWAP);
	head = 0;
	tail = 0;
	for (search = fs_searchpaths; search; search = search->next)
	{
		const char *gameName;
		if (search->dir)
			gameName = search->dir->gamedir;
		else if (search->iwd)
			gameName = search->iwd->iwdGamename;
		else
			gameName = 0;
		if (!FS_PathMatchesLocation(gameName, location))
			continue;
		if (head)
		{
			tail->next = (searchpath_s *)Hunk_UserAlloc(user, sizeof(searchpath_s), 4);
			tail = tail->next;
		}
		else
		{
			head = (searchpath_s *)Hunk_UserAlloc(user, sizeof(searchpath_s), 4);
			tail = head;
		}
		tail->next = 0;
		tail->dir = search->dir;
		tail->language = search->language;
		tail->bLocalized = search->bLocalized;
		tail->iwd = search->iwd;
	}
	const char **fileList = FS_ListFilteredFiles(path, extension, head, numfiles);
	Hunk_UserDestroy(user);
	return fileList;
}

/*
=============
FS_DisplayPath
=============
*/
static void FS_DisplayPath(int languageCull)
{
	if (!FS_UseLocalizedAssets())
		Com_Printf(CON_CHANNEL_FILES, "    localized assets are being ignored\n");
	Com_Printf(CON_CHANNEL_FILES, "Current search path:\n");
	for (searchpath_s *search = fs_searchpaths; search; search = search->next)
	{
		if (search->iwd)
			Com_Printf(CON_CHANNEL_FILES, "%s (%i files)\n", search->iwd->iwdFilename, search->iwd->numfiles);
		else
			Com_Printf(CON_CHANNEL_FILES, "%s/%s\n", search->dir->path, search->dir->gamedir);
	}
	Com_Printf(CON_CHANNEL_FILES, "\nFile Handles:\n");
	for (int i = 1; i < FS_MAX_FILE_HANDLES; ++i)
		if (fsh[i].handleFiles.file.o)
			Com_Printf(CON_CHANNEL_FILES, "handle %i: %s\n", i, fsh[i].name);
}

/*
=============
FS_Path_f
=============
*/
void FS_Path_f()
{
	FS_DisplayPath(1);
}

/*
=============
iwdsort
=============
*/
static int iwdsort(const void *a, const void *b)
{
	const char *aa = *(const char *const *)a;
	const char *bb = *(const char *const *)b;
	if (!I_strncmp(aa, "          ", 10) && !I_strncmp(bb, "          ", 10))
	{
		const char *languageA = FS_FormatPathSuffix(aa);
		const char *languageB = FS_FormatPathSuffix(bb);
		if (!I_stricmp(languageA, "english"))
		{
			if (I_stricmp(languageB, "english"))
				return -1;
		}
		else if (!I_stricmp(languageB, "english"))
			return 1;
	}
	return FS_PathCmp(aa, bb);
}

/*
=============
FS_AddIwdFilesForGameDirectory
=============
*/
static void FS_AddIwdFilesForGameDirectory(const char *path, const char *dir)
{
	char filename[256];
	char **files;
	char *sorted[1024];
	int count;
	FS_BuildOSPath(path, dir, "", filename);
	filename[strlen(filename) - 1] = 0;
	files = Sys_ListFiles(filename, "iwd", 0, &count, 0);
	if (count > 1024)
	{
		Com_PrintWarning(CON_CHANNEL_FILES, "WARNING: Exceeded max number of iwd files in %s/%s (%1/%1)\n", path, dir, count, 1024);
		count = 1024;
	}
	int restrictNames = !I_stricmp(dir, "main") && !I_stricmp(path, fs_basepath->current.string);
	for (int i = 0; i < count; ++i)
	{
		sorted[i] = files[i];
		if (!I_strncmp(sorted[i], "localized_", 10))
			memcpy(sorted[i], "          ", 10);
	}
	qsort(sorted, count, sizeof(*sorted), iwdsort);
	for (int i = 0; i < count; ++i)
	{
		int localized;
		if (!I_strncmp(sorted[i], "          ", 10))
		{
			memcpy(sorted[i], "localized_", 10);
			localized = true;
			const char *language = FS_FormatPathSuffix(sorted[i]);
			if (!*language)
			{
				Com_PrintWarning(CON_CHANNEL_FILES, "WARNING: Localized assets iwd file %s/%s/%s has invalid name (no language specified). Proper naming convention is: localized_[language]_iwd#.iwd\n", path, dir, sorted[i]);
				continue;
			}
			if (I_stricmp(language, "english"))
				continue;
		}
		else
		{
			if (restrictNames && I_strnicmp(sorted[i], "iw_", 3))
			{
				Com_PrintWarning(CON_CHANNEL_FILES, "WARNING: Invalid IWD %s in \\main.\n", sorted[i]);
				continue;
			}
			localized = false;
		}
		FS_BuildOSPath(path, dir, sorted[i], filename);
		iwd_t *iwd = FS_LoadZipFile(filename, sorted[i]);
		if (!iwd)
			continue;
		strcpy(iwd->iwdGamename, dir);
		searchpath_s *search = (searchpath_s *)Z_MallocInternal(sizeof(*search));
		search->iwd = iwd;
		search->bLocalized = localized;
		search->language = 0;
		FS_AddSearchPath(search);
	}
	Sys_FreeFileList(files);
}

/*
================
FS_AddGameDirectory

Sets fs_gamedir, adds the directory to the head of the path,
then loads the zip headers
================
*/
static void FS_AddGameDirectory(const char *path, const char *dir, int bLanguageDirectory, int iLanguage)
{
	char ospath[256];
	char gameFolder[64];
	iassert(bLanguageDirectory || (!bLanguageDirectory && !iLanguage));
	if (bLanguageDirectory)
		Com_sprintf(gameFolder, sizeof(gameFolder), "%s/%s", dir, "english");
	else
		I_strncpyz(gameFolder, dir, sizeof(gameFolder));
	for (searchpath_s *item = fs_searchpaths; item; item = item->next)
	{
		directory_t *directory = item->dir;
		if (directory && !I_stricmp(directory->path, path) &&
		    !I_stricmp(directory->gamedir, gameFolder))
		{
			if (item->bLocalized != bLanguageDirectory)
				Com_PrintWarning(CON_CHANNEL_FILES, "WARNING: game folder %s/%s added as both localized & non-localized. Using folder as %s\n",
				                 path, gameFolder, item->bLocalized ? "localized" : "non-localized");
			if (item->bLocalized && item->language != iLanguage)
				Com_PrintWarning(CON_CHANNEL_FILES, "WARNING: game folder %s/%s re-added as localized folder with different language\n",
				                 path, gameFolder);
			return;
		}
	}
	if (bLanguageDirectory)
	{
		FS_BuildOSPathForThread(path, gameFolder, "", ospath, FS_THREAD_MAIN);
		ospath[strlen(ospath) - 1] = 0;
		if (!Sys_DirectoryHasContents(ospath))
			return;
	}
	else
		I_strncpyz(fs_gamedir, gameFolder, sizeof(fs_gamedir));
	searchpath_s *search = (searchpath_s *)Z_MallocInternal(sizeof(searchpath_s));
	search->dir = (directory_t *)Z_MallocInternal(sizeof(directory_t));
	I_strncpyz(search->dir->path, path, sizeof(search->dir->path));
	I_strncpyz(search->dir->gamedir, gameFolder, sizeof(search->dir->gamedir));
	search->bLocalized = bLanguageDirectory;
	search->language = iLanguage;
	if (fs_usedevdir->current.enabled)
	{
		search->ignore = 0;
		search->ignorePureCheck = 1;
	}
	else
	{
		search->ignore = !I_stricmp(dir, "main");
		search->ignorePureCheck = !I_stricmp(dir, "players");
	}
	searchpath_s **insert = &fs_searchpaths;
	if (bLanguageDirectory)
	{
		while (*insert && !(*insert)->bLocalized)
			insert = &(*insert)->next;
	}
	search->next = *insert;
	*insert = search;
	FS_AddIwdFilesForGameDirectory(path, gameFolder);
}

/*
=============
FS_AddLocalizedGameDirectory
=============
*/
static void FS_AddLocalizedGameDirectory(const char *path, const char *gameName)
{
	FS_AddGameDirectory(path, gameName, 1, 0);
	FS_AddGameDirectory(path, gameName, 0, 0);
}

/*
=============
FS_RegisterDvars
=============
*/
static void FS_RegisterDvars()
{
	fs_debug = Dvar_RegisterInt("fs_debug", 0, 0, 2, 0, "Enable file system debugging information");
	fs_copyfiles = Dvar_RegisterBool("fs_copyfiles", false, DVAR_INIT, "Copy all used files to another location");
	fs_cdpath = Dvar_RegisterString("fs_cdpath", Sys_DefaultCDPath(), DVAR_INIT, "CD path");
	fs_basepath = Dvar_RegisterString("fs_basepath", Sys_Cwd(), DVAR_INIT | DVAR_AUTOEXEC, "Base game path");
	fs_basegame = Dvar_RegisterString("fs_basegame", "", DVAR_INIT, "Base game name");
	fs_gameDirVar = Dvar_RegisterString("fs_game", "", DVAR_SERVERINFO | DVAR_SYSTEMINFO | DVAR_INIT, "Game data directory. Must be \"\" or a sub directory of 'mods/'.");
	fs_ignoreLocalized = Dvar_RegisterBool("fs_ignoreLocalized", false, DVAR_LATCH | DVAR_CHEAT, "Ignore localized files");
	const char *homePath = Sys_DefaultHomePath();
	if (!homePath || !*homePath)
		homePath = fs_basepath->reset.string;
	fs_homepath = Dvar_RegisterString("fs_homepath", homePath, DVAR_INIT, "Game home path");
	fs_usedevdir = Dvar_RegisterBool("fs_usedevdir", true, DVAR_INIT, "Use development directories.");
}

/*
================
FS_Startup
================
*/
void FS_Startup(const char *gameName)
{
	Com_Printf(CON_CHANNEL_FILES, "----- FS_Startup -----\n");
	FS_RegisterDvars();
	if (*fs_basepath->current.string && fs_usedevdir->current.enabled)
	{
		FS_AddLocalizedGameDirectory(fs_basepath->current.string, "devraw_shared");
		FS_AddLocalizedGameDirectory(fs_basepath->current.string, "devraw");
		FS_AddLocalizedGameDirectory(fs_basepath->current.string, "raw_shared");
		FS_AddLocalizedGameDirectory(fs_basepath->current.string, "raw");
	}
	if (*fs_homepath->current.string && I_stricmp(fs_basepath->current.string, fs_homepath->current.string) && fs_usedevdir->current.enabled)
	{
		FS_AddLocalizedGameDirectory(fs_homepath->current.string, "devraw_shared");
		FS_AddLocalizedGameDirectory(fs_homepath->current.string, "devraw");
		FS_AddLocalizedGameDirectory(fs_homepath->current.string, "raw_shared");
		FS_AddLocalizedGameDirectory(fs_homepath->current.string, "raw");
	}
	if (*fs_cdpath->current.string && I_stricmp(fs_basepath->current.string, fs_cdpath->current.string))
	{
		if (fs_usedevdir->current.enabled)
		{
			FS_AddLocalizedGameDirectory(fs_cdpath->current.string, "devraw_shared");
			FS_AddLocalizedGameDirectory(fs_cdpath->current.string, "devraw");
			FS_AddLocalizedGameDirectory(fs_cdpath->current.string, "raw_shared");
			FS_AddLocalizedGameDirectory(fs_cdpath->current.string, "raw");
		}
		FS_AddLocalizedGameDirectory(fs_cdpath->current.string, gameName);
	}
	if (*fs_basepath->current.string)
	{
		FS_AddLocalizedGameDirectory(fs_basepath->current.string, va("%s_shared", gameName));
		FS_AddLocalizedGameDirectory(fs_basepath->current.string, gameName);
	}
	if (*fs_basepath->current.string && I_stricmp(fs_homepath->current.string, fs_basepath->current.string))
	{
		FS_AddLocalizedGameDirectory(fs_basepath->current.string, va("%s_shared", gameName));
		FS_AddLocalizedGameDirectory(fs_homepath->current.string, gameName);
	}
	if (*fs_basegame->current.string && !I_stricmp(gameName, "main") && I_stricmp(fs_basegame->current.string, gameName))
	{
		if (*fs_cdpath->current.string)
			FS_AddLocalizedGameDirectory(fs_cdpath->current.string, fs_basegame->current.string);
		if (*fs_basepath->current.string)
			FS_AddLocalizedGameDirectory(fs_basepath->current.string, fs_basegame->current.string);
		if (*fs_homepath->current.string && I_stricmp(fs_homepath->current.string, fs_basepath->current.string))
			FS_AddLocalizedGameDirectory(fs_homepath->current.string, fs_basegame->current.string);
	}
	if (*fs_gameDirVar->current.string && !I_stricmp(gameName, "main") && I_stricmp(fs_gameDirVar->current.string, gameName))
	{
		if (*fs_cdpath->current.string)
			FS_AddLocalizedGameDirectory(fs_cdpath->current.string, fs_gameDirVar->current.string);
		if (*fs_basepath->current.string)
			FS_AddLocalizedGameDirectory(fs_basepath->current.string, fs_gameDirVar->current.string);
		if (*fs_homepath->current.string && I_stricmp(fs_homepath->current.string, fs_basepath->current.string))
			FS_AddLocalizedGameDirectory(fs_homepath->current.string, fs_gameDirVar->current.string);
	}
	FS_Path_f();
	Dvar_ClearModified(fs_gameDirVar);
	Com_Printf(CON_CHANNEL_FILES, "----------------------\n");
	Com_Printf(CON_CHANNEL_FILES, "%d files in iwd files\n", fs_iwdFileCount);
}

/*
=============
FS_GetDefaultConfig
=============
*/
static bool FS_GetDefaultConfig()
{
	return FS_ReadFile("fileSysCheck.cfg", 0) > 0;
}

/*
================
FS_InitFilesystem

Called only at inital startup, not when the filesystem
is resetting due to a game change
================
*/
void FS_InitFilesystem()
{
	FS_Startup("main");
	if (!FS_GetDefaultConfig())
		Com_Error(ERR_FATAL, "Couldn't load %s.  Make sure Call of Duty is run from the correct folder.", "fileSysCheck.cfg");
	I_strncpyz(lastValidBase, fs_basepath->current.string, 256);
	I_strncpyz(lastValidGame, fs_gameDirVar->current.string, 256);
}

/*
=============
FS_Restart
=============
*/
static void FS_Restart(int localClientNum, int checksumFeed)
{
	FS_Shutdown();
	FS_Startup("main");
	if (FS_ReadFile("default.cfg", 0) <= 0)
	{
		if (lastValidBase[0])
		{
			Dvar_SetString((dvar_s *)fs_basepath, lastValidBase);
			Dvar_SetString((dvar_s *)fs_gameDirVar, lastValidGame);
			lastValidBase[0] = '\0';
			lastValidGame[0] = '\0';
			FS_Restart(localClientNum, checksumFeed);
			Com_Error(ERR_DROP, "Invalid game folder\n");
		}
		Com_Error(ERR_FATAL,
		    "Couldn't load %s.  Make sure Call of Duty is run from the correct folder.",
		    "default.cfg");
	}

	I_strncpyz(lastValidBase, fs_basepath->current.string, sizeof(lastValidBase));
	I_strncpyz(lastValidGame, fs_gameDirVar->current.string, sizeof(lastValidGame));
}

/*
=============
FS_FOpenFileByMode
=============
*/
unsigned int FS_FOpenFileByMode(char *qpath, int *f, fsMode_t mode)
{
	unsigned int r;
	int sync = 0;
	switch (mode)
	{
	case FS_READ:
		r = FS_FOpenFileRead(qpath, f);
		break;
	case FS_WRITE:
		*f = FS_FOpenFileWrite(qpath);
		r = *f ? 0 : -1;
		break;
	case FS_APPEND_SYNC:
		sync = 1;
	case FS_APPEND:
		*f = FS_FOpenFileAppend(qpath);
		r = *f ? 0 : -1;
		break;
	default:
		Com_Error(ERR_FATAL, "FSH_FOpenFile: bad mode");
	}
	if (f)
	{
		if (*f)
		{
			fsh[*f].fileSize = r;
			fsh[*f].streamed = 0;
		}
		fsh[*f].handleSync = sync;
	}
	return r;
}

/*
=============
Com_GetBspFilename
=============
*/
void Com_GetBspFilename(char *filename, unsigned int size, const char *mapname)
{
	Com_sprintf(filename, size, "maps/%s.d3dbsp", mapname);
}
