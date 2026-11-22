/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef COD2RAD_H
#define COD2RAD_H
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <new>
#include "cmdline.h"
void ErrorMsgV(const char *, va_list);
bool Map_Read(const char *);
void Map_Write(const char *);
void Compile(int);
typedef void (*ErrorHandler)(const char *, va_list);

bool Sys_IsMainThread();
void *XModelAlloc(int);

#endif
