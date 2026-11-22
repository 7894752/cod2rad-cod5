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
#define _WIN32_WINNT 0x0500
#include <windows.h>
#include <io.h>
#include <direct.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <limits.h>
#include "com_memory.h"
#include "q_shared.h"
#define MAX_FOUND_FILES 8192


void Sys_Mkdir(const char *path);
const char *Sys_Cwd();
const char *Sys_DefaultCDPath();
const char *Sys_DefaultHomePath();
static void Sys_ListFilteredFiles(HunkUser *user, const char *basedir, const char *subdirs, const char *filter, char **list, int *numfiles);
static bool HasFileExtension(const char *name, const char *extension);
char **Sys_ListFiles(const char *directory, const char *extension, const char *filter, int *numfiles, int wantsubs);
void Sys_FreeFileList(char **list);
int Sys_DirectoryHasContents(const char *directory);

/*
==============
Sys_Mkdir
==============
*/
void Sys_Mkdir(const char *path)
{
	_mkdir(path);
}

/*
=============
Sys_RemoveDir
=============
*/
int Sys_RemoveDir(const char *directory)
{
	_finddata_t info;
	char path[256];
	const int length = (int)strlen(directory);
	const char last = directory[length - 1];
	const bool hasSlash = last == '\\' || last == '/';
	if (hasSlash)
		Com_sprintf(path, sizeof(path), "%s*", directory, info.name);
	else
		Com_sprintf(path, sizeof(path), "%s\\*", directory, info.name);
	intptr_t handle = _findfirst(path, &info);
	if (handle != -1)
	{
		bool failed = false;
		do
		{
			if (info.name[0] == '.' && (!info.name[1] ||
			                            (info.name[1] == '.' && !info.name[2])))
				continue;
			Com_sprintf(path, sizeof(path), hasSlash ? "%s%s" : "%s\\%s", directory, info.name);
			if (info.attrib & _A_SUBDIR)
				failed = !Sys_RemoveDir(path);
			else
				failed = remove(path) == -1;
			if (failed)
				break;
		} while (_findnext(handle, &info) != -1);
		_findclose(handle);
		if (failed)
			return 0;
	}
	return _rmdir(directory) != -1;
}

/*
==============
Sys_Cwd
==============
*/
const char *Sys_Cwd()
{
	static char s_currentDirectory[256];
	_getcwd(s_currentDirectory, 255);
	s_currentDirectory[255] = '\0';
	return s_currentDirectory;
}

/*
==============
Sys_DefaultCDPath
==============
*/
const char *Sys_DefaultCDPath()
{
	return "";
}

/*
=============
Sys_DefaultHomePath
=============
*/
const char *Sys_DefaultHomePath()
{
	return 0;
}

/*
=============
Sys_ListFilteredFiles
=============
*/
static void Sys_ListFilteredFiles(HunkUser *user, const char *basedir, const char *subdirs, const char *filter, char **list, int *numfiles)
{
	_finddata_t findinfo;
	char search[256], filename[256];
	if (*numfiles >= MAX_FOUND_FILES - 1)
		return;
	if (strlen(subdirs))
		Com_sprintf(search, sizeof(search), "%s\\%s\\*", basedir, subdirs);
	else
		Com_sprintf(search, sizeof(search), "%s\\*", basedir);
	intptr_t findhandle = _findfirst(search, &findinfo);
	if (findhandle == -1)
		return;
	do
	{
		if ((findinfo.attrib & _A_SUBDIR) &&
		    (!I_stricmp(findinfo.name, ".") || !I_stricmp(findinfo.name, "..") || !I_stricmp(findinfo.name, "CVS")))
			continue;
		if (*numfiles >= MAX_FOUND_FILES - 1)
		{
			_findclose(findhandle);
			return;
		}
		if (subdirs)
			Com_sprintf(filename, sizeof(filename), "%s\\%s", subdirs, findinfo.name);
		else
			Com_sprintf(filename, sizeof(filename), "%s", findinfo.name);
		if (Com_FilterPath(filter, filename, 0))
		{
			list[*numfiles] = Hunk_CopyString(user, filename);
			(*numfiles)++;
		}
	} while (_findnext(findhandle, &findinfo) != -1);
	_findclose(findhandle);
}

/*
=============
HasFileExtension
=============
*/
static bool HasFileExtension(const char *name, const char *extension)
{
	char match[256];
	Com_sprintf(match, sizeof(match), "*.%s", extension);
	return I_stricmpwild(match, name) == 0;
}

/*
=============
Sys_ListFiles
=============
*/
char **Sys_ListFiles(const char *directory, const char *extension,
							 const char *filter, int *numfiles, int wantsubs)
{
	char search[256];
	char *list[MAX_FOUND_FILES];
	_finddata_t findinfo;
	int count;
	int directoryFlag;

	if (filter)
	{
		HunkUser *user = Hunk_UserCreate(0x20000, "Sys_ListFiles", false, false, false, TRACK_MISC_SWAP);
		count = 0;
		Sys_ListFilteredFiles(user, directory, "", filter, list, &count);
		list[count] = 0;
		*numfiles = count;
		if (!count)
		{
			Hunk_UserDestroy(user);
			return 0;
		}
		HunkUser **allocation = (HunkUser **)Hunk_UserAlloc(user, (count + 2) * sizeof(char *), 4);
		*allocation = user;
		char **fileNames = (char **)(allocation + 1);
		for (int i = 0; i < count; ++i)
			fileNames[i] = list[i];
		fileNames[count] = 0;
		return fileNames;
	}

	if (!extension)
		extension = "";
	if (extension[0] != '/' || extension[1])
		directoryFlag = _A_SUBDIR;
	else
	{
		extension = "";
		directoryFlag = 0;
	}
	if (*extension)
		Com_sprintf(search, sizeof(search), "%s\\*.%s", directory, extension);
	else
		Com_sprintf(search, sizeof(search), "%s\\*", directory);
	count = 0;
	intptr_t findhandle = _findfirst(search, &findinfo);
	if (findhandle == -1)
	{
		*numfiles = 0;
		return 0;
	}

	HunkUser *user = Hunk_UserCreate(0x20000, "Sys_ListFiles", false, false, false, TRACK_MISC_SWAP);
	do
	{
		if ((!wantsubs && (directoryFlag ^ (findinfo.attrib & _A_SUBDIR))) || (wantsubs && (findinfo.attrib & _A_SUBDIR)))
		{
			if (findinfo.attrib & _A_SUBDIR)
			{
				if (!I_strnicmp(findinfo.name, ".", INT_MAX) || !I_strnicmp(findinfo.name, "..", INT_MAX) || !I_strnicmp(findinfo.name, "CVS", INT_MAX))
					continue;
			}
			if (*extension && !HasFileExtension(findinfo.name, extension))
				continue;
			list[count++] = Hunk_CopyString(user, findinfo.name);
			if (count == MAX_FOUND_FILES - 1)
				break;
		}
	} while (_findnext(findhandle, &findinfo) != -1);
	list[count] = 0;
	_findclose(findhandle);
	*numfiles = count;
	if (!count)
	{
		Hunk_UserDestroy(user);
		return 0;
	}
	HunkUser **allocation = (HunkUser **)Hunk_UserAlloc(user, (count + 2) * sizeof(char *), 4);
	*allocation = user;
	char **fileNames = (char **)(allocation + 1);
	int i;
	for (i = 0; i < count; ++i)
		fileNames[i] = list[i];
	fileNames[i] = 0;
	return fileNames;
}

/*
=============
Sys_FreeFileList
=============
*/
void Sys_FreeFileList(char **list)
{
	if (list)
		Hunk_UserDestroy((HunkUser *)list[-1]);
}

/*
=============
Sys_DirectoryHasContents
=============
*/
int Sys_DirectoryHasContents(const char *directory)
{
	_finddata_t findinfo;
	char search[256];
	Com_sprintf(search, sizeof(search), "%s\\*", directory);
	intptr_t findhandle = _findfirst(search, &findinfo);
	if (findhandle == -1)
		return 0;
	do
	{
		if (!(findinfo.attrib & _A_SUBDIR) ||
		    (I_stricmp(findinfo.name, ".") && I_stricmp(findinfo.name, "..") && I_stricmp(findinfo.name, "CVS")))
		{
			_findclose(findhandle);
			return 1;
		}
	} while (_findnext(findhandle, &findinfo) != -1);
	_findclose(findhandle);
	return 0;
}

/*
=============
Sys_BinaryPath
=============
*/
const char *Sys_BinaryPath()
{
	static char exePath[MAX_PATH];
	GetModuleFileNameA(GetModuleHandleA(NULL), exePath, sizeof(exePath));
	return exePath;
}

/*
=============
Sys_IsDebuggerPresent
=============
*/
int Sys_IsDebuggerPresent()
{
	return IsDebuggerPresent();
}
