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
#include <ctype.h>
#include <string.h>
#include <time.h>
#include "q_shared.h"

bool Com_Filter(const char *filter, const char *name, int casesensitive);
void _copyDWord(unsigned int *dest, const unsigned int constant, const unsigned int count);

/*
============
Com_Filter
============
*/
bool Com_Filter(const char *filter, const char *name, int casesensitive)
{
	char buf[1024];
	const char *ptr;
	int i, found;

	while (*filter)
	{
		if (*filter == '*')
		{
			filter++;
			for (i = 0; *filter; i++)
			{
				if (*filter == '*' || *filter == '?')
					break;
				buf[i] = *filter;
				filter++;
			}
			buf[i] = '\0';
			if (strlen(buf))
			{
				ptr = casesensitive ? I_stristr(name, buf) : strstr(name, buf);
				if (!ptr)
					return false;
				name = ptr + strlen(buf);
			}
		}
		else if (*filter == '?')
		{
			filter++;
			name++;
		}
		else if (*filter == '[' && *(filter + 1) == '[')
		{
			filter++;
		}
		else if (*filter == '[')
		{
			filter++;
			found = false;
			while (*filter && !found)
			{
				if (*filter == ']' && *(filter + 1) != ']')
					break;
				if (*(filter + 1) == '-' && *(filter + 2) && (*(filter + 2) != ']' || *(filter + 3) == ']'))
				{
					if (casesensitive)
					{
						if (*name >= *filter && *name <= *(filter + 2))
							found = true;
					}
					else
					{
						if (toupper(*name) >= toupper(*filter) && toupper(*name) <= toupper(*(filter + 2)))
							found = true;
					}
					filter += 3;
				}
				else
				{
					if (casesensitive)
					{
						if (*filter == *name)
							found = true;
					}
					else
					{
						if (toupper(*filter) == toupper(*name))
							found = true;
					}
					filter++;
				}
			}
			if (!found)
				return false;
			while (*filter)
			{
				if (*filter == ']' && *(filter + 1) != ']')
					break;
				filter++;
			}
			filter++;
			name++;
		}
		else
		{
			if (casesensitive)
			{
				if (*filter != *name)
					return false;
			}
			else
			{
				if (toupper(*filter) != toupper(*name))
					return false;
			}
			filter++;
			name++;
		}
	}
	return true;
}

/*
============
Com_FilterPath
============
*/
bool Com_FilterPath(const char *filter, const char *name, int casesensitive)
{
	char new_filter[64];
	char new_name[64];
	int i;
	for (i = 0; i < 63 && filter[i]; ++i)
	{
		if (filter[i] == '\\' || filter[i] == ':')
			new_filter[i] = '/';
		else
			new_filter[i] = filter[i];
	}
	new_filter[i] = 0;
	for (i = 0; i < 63 && name[i]; ++i)
	{
		if (name[i] == '\\' || name[i] == ':')
			new_name[i] = '/';
		else
			new_name[i] = name[i];
	}
	new_name[i] = 0;
	return Com_Filter(new_filter, new_name, casesensitive);
}

/*
=============
_copyDWord
=============
*/
void _copyDWord(unsigned int *dest, const unsigned int constant, const unsigned int count)
{
	__asm
	{
			mov		edx,dest
			mov		eax,constant
			mov		ecx,count
			and		ecx,~7
			jz		padding
			sub		ecx,8
			jmp		loopu
			align	16
loopu:		
			test	[edx+ecx*4 + 28],ebx // fetch next block destination to L1 cache
			mov		[edx+ecx*4 + 0],eax
			mov		[edx+ecx*4 + 4],eax
			mov		[edx+ecx*4 + 8],eax
			mov		[edx+ecx*4 + 12],eax
			mov		[edx+ecx*4 + 16],eax
			mov		[edx+ecx*4 + 20],eax
			mov		[edx+ecx*4 + 24],eax
			mov		[edx+ecx*4 + 28],eax
			sub		ecx,8
			jge		loopu
padding:	mov		ecx,count
			mov		ebx,ecx
			and		ecx,7
			jz		outta
			and		ebx,~7
			lea		edx,[edx+ebx*4] // advance dest pointer
			test	[edx+0],eax // fetch destination to L1 cache
			cmp		ecx,4
			jl		skip4
			mov		[edx+0],eax
			mov		[edx+4],eax
			mov		[edx+8],eax
			mov		[edx+12],eax
			add		edx,16
			sub		ecx,4
skip4:		cmp		ecx,2
			jl		skip2
			mov		[edx+0],eax
			mov		[edx+4],eax
			add		edx,8
			sub		ecx,2
skip2:		cmp		ecx,1
			jl		outta
			mov		[edx+0],eax
outta:
	}
}

/*
=============
Com_Memset
=============
*/
void Com_Memset(void *dest, int val, const int count)
{
	unsigned int fillval;

	if (count < 8)
	{
		__asm
		{
			mov		edx,dest
			mov		eax, val
			mov		ah,al
			mov		ebx,eax
			and		ebx, 0xffff
			shl		eax,16
			add		eax,ebx // eax now contains pattern
			mov		ecx,count
			cmp		ecx,4
			jl		skip4
			mov		[edx],eax // copy first dword
			add		edx,4
			sub		ecx,4
	skip4:	cmp		ecx,2
			jl		skip2
			mov		word ptr [edx],ax // copy 2 bytes
			add		edx,2
			sub		ecx,2
	skip2:	cmp		ecx,0
			je		skip1
			mov		byte ptr [edx],al // copy single byte
	skip1:
		}
		return;
	}

	fillval = val;

	fillval = fillval | (fillval << 8);
	fillval = fillval | (fillval << 16); // fill dword with 8-bit pattern

	_copyDWord((unsigned int *)(dest), fillval, count / 4);

	__asm // padding of 0-3 bytes
	{
		mov		ecx,count
		mov		eax,ecx
		and		ecx,3
		jz		skipA
		and		eax,~3
		mov		ebx,dest
		add		ebx,eax
		mov		eax,fillval
		cmp		ecx,2
		jl		skipB
		mov		word ptr [ebx],ax
		cmp		ecx,2
		je		skipA					
		mov		byte ptr [ebx+2],al		
		jmp		skipA
skipB:		
		cmp		ecx,0
		je		skipA
		mov		byte ptr [ebx],al
skipA:
	}
}

/*
=============
Com_Memcpy
=============
*/
extern "C" void Com_Memcpy(void *dest, const void *src, size_t count)
{
	memcpy(dest, src, count);
}

struct qtime_s
{
	int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year;
	int tm_wday, tm_yday, tm_isdst;
};

/*
=============
Com_RealTime
=============
*/
int Com_RealTime(qtime_s *qtime)
{
	__time64_t t = _time64(0);
	if (qtime)
	{
		const tm *tms = _localtime64(&t);
		if (tms)
		{
			qtime->tm_sec = tms->tm_sec;
			qtime->tm_min = tms->tm_min;
			qtime->tm_hour = tms->tm_hour;
			qtime->tm_mday = tms->tm_mday;
			qtime->tm_mon = tms->tm_mon;
			qtime->tm_year = tms->tm_year;
			qtime->tm_wday = tms->tm_wday;
			qtime->tm_yday = tms->tm_yday;
			qtime->tm_isdst = tms->tm_isdst;
		}
	}
	return (int)t;
}
