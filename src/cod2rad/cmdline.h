/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef CMDLINE_H
#define CMDLINE_H
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
typedef unsigned char byte;
#include "model_headers/rad_options.h"
extern "C" int targetPlatform;
extern char bspFileExtension[11], prtFileExtension[11], polyFileExtension[11];
extern void PrintMsg(const char *, ...);
extern void WarningMsg(int, const char *, ...);
extern __declspec(noreturn) void ErrorMsg(const char *, ...);
extern "C" int PlatformSelect(const char *);
void ListPlatformCmdLineOptions();
extern "C" int IsPlatformValid();
struct CmdlineOption
{
	const char *option, *description;
	int (*handler)(int, char **const);
};
extern const CmdlineOption cmdlineOptions[23];
bool ParseCommandLine(int argc, char *argv[]);
void PCL_Usage();

extern options_t options;
extern "C" unsigned long progressStart;

#endif
