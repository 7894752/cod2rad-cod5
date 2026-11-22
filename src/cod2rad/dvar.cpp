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

#include "dvar_types.h"
#include "universal/assertive.h"
#include "com_memory.h"
#include "q_round.h"
#include "q_shared.h"
#include "universal/com_vector.h"
#include <algorithm>
#include <ctype.h>
#include <float.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cmdlib.h"
enum DvarSetSource
{
	DVAR_SOURCE_INTERNAL,
	DVAR_SOURCE_EXTERNAL,
	DVAR_SOURCE_SCRIPT
};

int dvar_modifiedFlags;
static const dvar_s *dvar_cheats;

enum
{
	DVAR_HASH_CHARACTER_BIAS = 119,
	DVAR_HASH_TABLE_MASK = 0xFF
};

static bool isLoadingAutoExecGlobalFlag;
static bool isDvarSystemActive;

static const int DVAR_POOL_SIZE = 4096;
static const int DVAR_DOMAIN_BUFFER_SIZE = 1024;
static const int DVAR_INVALID_ENUM_INDEX = -1337;

static const dvar_s *sortedDvars[DVAR_POOL_SIZE];
static dvar_s dvarPool[DVAR_POOL_SIZE];
int dvarCount;
static bool areDvarsSorted = false;
static dvar_s *dvarHashTable[DVAR_HASH_TABLE_MASK + 1];

void FreeString(const char *str);
static dvar_s *Dvar_FindMalleableVar(const char *dvarName);
static void Dvar_ClampVectorToDomain(
	float *vector,
	int components,
	float min,
	float max);
static bool Dvar_VectorInDomain(
	const float *vector,
	int components,
	float min,
	float max);
const char *CopyString(const char *in);
static void Dvar_CopyString(const char *string, DvarValue *value);
static void Dvar_WeakCopyString(const char *string, DvarValue *value);
static bool Dvar_ShouldFreeCurrentString(dvar_s *dvar);
static bool Dvar_ShouldFreeLatchedString(dvar_s *dvar);
static bool Dvar_ShouldFreeResetString(dvar_s *dvar);
static void Dvar_FreeString(DvarValue *value);
static void Dvar_AssignCurrentStringValue(
	dvar_s *dvar,
	DvarValue *dest,
	const char *string);
static void Dvar_AssignLatchedStringValue(
	dvar_s *dvar,
	DvarValue *dest,
	const char *string);
static void Dvar_AssignResetStringValue(
	dvar_s *dvar,
	DvarValue *dest,
	const char *string);
static const char *Dvar_ValueToString(const dvar_s *dvar, DvarValue value);
static bool Dvar_StringToBool(const char *string);
static int Dvar_StringToInt(const char *string);
static float Dvar_StringToFloat(const char *string);
static void Dvar_StringToVec2(const char *string, float vector[2]);
static void Dvar_StringToVec3(const char *string, float vector[3]);
static void Dvar_StringToVec4(const char *string, float vector[4]);
static int Dvar_StringToEnum(
	const DvarLimits *domain,
	const char *string);
static void Dvar_StringToColor(const char *string, unsigned char color[4]);
static DvarValue Dvar_StringToValue(
	unsigned char type,
	DvarLimits domain,
	const char *string);
const char *Dvar_DisplayableResetValue(const dvar_s *dvar);
const char *Dvar_DisplayableLatchedValue(const dvar_s *dvar);
static DvarValue Dvar_ClampValueToDomain(
	unsigned char type,
	DvarValue value,
	DvarValue resetValue,
	DvarLimits domain);
static void Dvar_VectorDomainToString(
	int components,
	DvarLimits domain,
	char *outBuffer,
	int outBufferLen);
static const char *Dvar_DomainToString_Internal(
	unsigned char type,
	DvarLimits domain,
	char *outBuffer,
	int outBufferLen,
	int *outLineCount);
const char *Dvar_DomainToString(unsigned char type, DvarLimits domain,
											   char *outBuffer, int outBufferLen);
void Dvar_PrintDomain(unsigned char type, DvarLimits domain);
static int Dvar_ValuesEqual(
	unsigned char type,
	DvarValue val0,
	DvarValue val1);
static void Dvar_SetLatchedValue(dvar_s *dvar, DvarValue value);
static void Dvar_SetVariant(dvar_s *dvar, DvarValue value, DvarSetSource source);
static bool Dvar_CompareNames(const dvar_s *dvar0, const dvar_s *dvar1);
const dvar_s *Dvar_FindVar(const char *dvarName);
static void Dvar_PerformUnregistration(dvar_s *dvar);
static void Dvar_UpdateResetValue(dvar_s *dvar, DvarValue value);
static void Dvar_UpdateValue(dvar_s *dvar, DvarValue value);
static void Dvar_MakeExplicitType(dvar_s *dvar, const char *dvarName, unsigned char type,
										  unsigned short flags, DvarValue resetValue, DvarLimits domain);
static DvarValue Dvar_GetReinterpretedResetValue(
	dvar_s *dvar,
	DvarValue value,
	unsigned char type,
	unsigned short flags,
	DvarLimits domain);
void Dvar_MakeLatchedValueCurrent(const dvar_s *dvar);
static void Dvar_ReinterpretDvar(
	dvar_s *dvar,
	const char *dvarName,
	unsigned char type,
	unsigned short flags,
	DvarValue value,
	DvarLimits domain);
static void Dvar_Reregister(
	dvar_s *dvar,
	const char *dvarName,
	unsigned char type,
	unsigned short flags,
	DvarValue resetValue,
	DvarLimits domain,
	const char *description);
static const dvar_s *Dvar_RegisterNew(
	const char *dvarName,
	unsigned char type,
	unsigned short flags,
	DvarValue value,
	DvarLimits domain,
	const char *description);
static const dvar_s *Dvar_RegisterVariant(
	const char *dvarName,
	unsigned char type,
	unsigned short flags,
	DvarValue value,
	DvarLimits domain,
	const char *description);
static void Dvar_SetStringFromSource(const dvar_s *dvar, const char *string, DvarSetSource source);
void Dvar_SetStringByName(const char *dvarName, const char *value);


// Dvar by-name setters and their typed dispatchers.

void Dvar_SetString(const dvar_s *dvar, const char *value);
void Dvar_SetBoolFromSource(const dvar_s *dvar, bool value, DvarSetSource source);
void Dvar_SetInt(const dvar_s *dvar, int value);
void Dvar_SetFloat(const dvar_s *dvar, float value);
void Dvar_SetVec2(const dvar_s *dvar, float x, float y);
void Dvar_SetVec3(const dvar_s *dvar, float x, float y, float z);
void Dvar_SetBoolByName(const char *dvarName, bool value);
void Dvar_SetIntByName(const char *dvarName, int value);
void Dvar_SetFloatByName(const char *dvarName, float value);
void Dvar_SetVec2ByName(const char *dvarName, float x, float y);
void Dvar_SetVec3ByName(const char *dvarName, float x, float y, float z);

/*
=============
Dvar_CompareNames
=============
*/
static bool Dvar_CompareNames(const dvar_s *dvar0, const dvar_s *dvar1)
{
	return I_stricmp(dvar0->name, dvar1->name) < 0;
}

/*
=============
Dvar_Sort
=============
*/
void Dvar_Sort()
{
	std::sort(sortedDvars, sortedDvars + dvarCount, Dvar_CompareNames);
	areDvarsSorted = true;
}

/*
=============
Dvar_ForEach
=============
*/
void Dvar_ForEach(void (*callback)(const dvar_s *dvar, void *userData), void *userData)
{
	if (!areDvarsSorted)
		Dvar_Sort();
	for (int dvarIter = 0; dvarIter < dvarCount; ++dvarIter)
		callback(sortedDvars[dvarIter], userData);
}

/*
================
return a hash value for the filename
================
*/
static long generateHashValue(const char *fname)
{
	if (!fname)
		Com_Error(ERR_DROP, "null name in generateHashValue");
	int hash = 0;
	for (int i = 0; fname[i]; ++i)
		hash += tolower(fname[i]) * (i + DVAR_HASH_CHARACTER_BIAS);
	return hash & DVAR_HASH_TABLE_MASK;
}

/*
=============
CopyString
=============
*/
const char *CopyString(const char *in)
{
	return CopyStringInternal(in);
}

/*
=============
Dvar_CopyString
=============
*/
static void Dvar_CopyString(const char *string, DvarValue *value)
{
	iassert(string);
	value->string = CopyStringInternal(string);
}

/*
=============
FreeString
=============
*/
void FreeString(const char *str)
{
	FreeStringInternal(str);
}

/*
=============
Dvar_WeakCopyString
=============
*/
static void Dvar_WeakCopyString(const char *string, DvarValue *value)
{
	iassert(string);
	value->string = string;
}

/*
=============
Dvar_ShouldFreeCurrentString
=============
*/
static bool Dvar_ShouldFreeCurrentString(dvar_s *dvar)
{
	const char *str = dvar->current.string;
	return str != 0 &&
	       str != dvar->latched.string &&
	       str != dvar->reset.string;
}

/*
=============
Dvar_ShouldFreeLatchedString
=============
*/
static bool Dvar_ShouldFreeLatchedString(dvar_s *dvar)
{
	const char *str = dvar->latched.string;
	return str != 0 &&
	       str != dvar->current.string &&
	       str != dvar->reset.string;
}

/*
=============
Dvar_ShouldFreeResetString
=============
*/
static bool Dvar_ShouldFreeResetString(dvar_s *dvar)
{
	const char *str = dvar->reset.string;
	return str != 0 &&
	       str != dvar->current.string &&
	       str != dvar->latched.string;
}

/*
=============
Dvar_FreeString
=============
*/
static void Dvar_FreeString(DvarValue *value)
{
	FreeStringInternal(value->string);
	value->string = 0;
}

/*
=============
Dvar_AssignCurrentStringValue
=============
*/
static void Dvar_AssignCurrentStringValue(
	dvar_s *dvar,
	DvarValue *dest,
	const char *string)
{
	iassert(string);
	if (dvar->latched.string && (string == dvar->latched.string || !strcmp(string, dvar->latched.string)))
	{
		Dvar_WeakCopyString(dvar->latched.string, dest);
	}
	else if (dvar->reset.string && (string == dvar->reset.string || !strcmp(string, dvar->reset.string)))
	{
		Dvar_WeakCopyString(dvar->reset.string, dest);
	}
	else
	{
		Dvar_CopyString(string, dest);
	}
}

/*
=============
Dvar_AssignLatchedStringValue
=============
*/
static void Dvar_AssignLatchedStringValue(
	dvar_s *dvar,
	DvarValue *dest,
	const char *string)
{
	iassert(string);
	if (dvar->current.string && (string == dvar->current.string || !strcmp(string, dvar->current.string)))
	{
		Dvar_WeakCopyString(dvar->current.string, dest);
	}
	else if (dvar->reset.string && (string == dvar->reset.string || !strcmp(string, dvar->reset.string)))
	{
		Dvar_WeakCopyString(dvar->reset.string, dest);
	}
	else
	{
		Dvar_CopyString(string, dest);
	}
}

/*
=============
Dvar_AssignResetStringValue
=============
*/
static void Dvar_AssignResetStringValue(
	dvar_s *dvar,
	DvarValue *dest,
	const char *string)
{
	iassert(string);
	if (dvar->current.string && (string == dvar->current.string || !strcmp(string, dvar->current.string)))
	{
		Dvar_WeakCopyString(dvar->current.string, dest);
	}
	else if (dvar->latched.string && (string == dvar->latched.string || !strcmp(string, dvar->latched.string)))
	{
		Dvar_WeakCopyString(dvar->latched.string, dest);
	}
	else
	{
		Dvar_CopyString(string, dest);
	}
}

/*
=============
Dvar_EnumToString
=============
*/
const char *Dvar_EnumToString(const dvar_s *dvar)
{
	iassert(dvar);
	iassert(dvar->type == DVAR_TYPE_ENUM);
	if (!dvar->domain.enumeration.stringCount)
		return "";
	return dvar->domain.enumeration.strings[dvar->current.integer];
}

/*
=============
Dvar_IndexStringToEnumString
=============
*/
const char *Dvar_IndexStringToEnumString(const dvar_s *dvar, const char *indexString)
{
	int enumIndex;
	int indexStringLength;
	int indexStringIndex;

	iassert(dvar);
	iassert(indexString);
	if (!dvar->domain.enumeration.stringCount)
		return "";
	indexStringLength = strlen(indexString);
	for (indexStringIndex = 0; indexStringIndex < indexStringLength; ++indexStringIndex)
	{
		if (!isdigit(indexString[indexStringIndex]))
			return "";
	}
	enumIndex = atoi(indexString);
	if (enumIndex >= 0 && enumIndex < dvar->domain.enumeration.stringCount)
		return dvar->domain.enumeration.strings[enumIndex];
	return "";
}

/*
=============
Dvar_ValueToString
=============
*/
static const char *Dvar_ValueToString(const dvar_s *dvar, DvarValue value)
{
	switch (dvar->type)
	{
	case DVAR_TYPE_BOOL:
		return value.enabled ? "1" : "0";
	case DVAR_TYPE_INT:
		return va("%i", value.integer);
	case DVAR_TYPE_FLOAT:
		return va("%g", value.value);
	case DVAR_TYPE_FLOAT_2:
		return va("%g %g", value.vector[0], value.vector[1]);
	case DVAR_TYPE_FLOAT_3:
		return va("%g %g %g", value.vector[0], value.vector[1], value.vector[2]);
	case DVAR_TYPE_FLOAT_4:
		return va(
		    "%g %g %g %g",
		    value.vector[0],
		    value.vector[1],
		    value.vector[2],
		    value.vector[3]);
	case DVAR_TYPE_COLOR:
		return va(
		    "%g %g %g %g",
		    value.color[0] * (1.0f / 255.0f),
		    value.color[1] * (1.0f / 255.0f),
		    value.color[2] * (1.0f / 255.0f),
		    value.color[3] * (1.0f / 255.0f));
	case DVAR_TYPE_ENUM:
		iassert((value.integer >= 0 && value.integer < dvar->domain.enumeration.stringCount) || value.integer == 0);
		if (!dvar->domain.enumeration.stringCount)
			return "";
		return dvar->domain.enumeration.strings[value.integer];
	case DVAR_TYPE_STRING:
		iassert(value.string);
		return va("%s", value.string);
	default:
		iassert(!"unhandled dvar type");
		return "";
	}
}

/*
=============
Dvar_StringToBool
=============
*/
static bool Dvar_StringToBool(const char *string)
{
	iassert(string);
	return atoi(string) != 0;
}

/*
=============
Dvar_StringToInt
=============
*/
static int Dvar_StringToInt(const char *string)
{
	iassert(string);
	return atoi(string);
}

/*
=============
Dvar_StringToFloat
=============
*/
static float Dvar_StringToFloat(const char *string)
{
	iassert(string);
	return (float)atof(string);
}

/*
=============
Dvar_StringToVec2
=============
*/
static void Dvar_StringToVec2(const char *string, float vector[2])
{
	iassert(string);
	Vec2Set(vector, 0.0f, 0.0f);
	sscanf(string, "%g %g", &vector[0], &vector[1]);
}

/*
=============
Dvar_StringToVec3
=============
*/
static void Dvar_StringToVec3(const char *string, float vector[3])
{
	iassert(string);
	Vec3Set(vector, 0.0f, 0.0f, 0.0f);
	if (*string != '(')
		sscanf(string, "%g %g %g", &vector[0], &vector[1], &vector[2]);
	else
		sscanf(string, "( %g, %g, %g )", &vector[0], &vector[1], &vector[2]);
}

/*
=============
Dvar_StringToVec4
=============
*/
static void Dvar_StringToVec4(const char *string, float vector[4])
{
	iassert(string);
	Vec4Clear(vector);
	sscanf(
	    string,
	    "%g %g %g %g",
	    &vector[0],
	    &vector[1],
	    &vector[2],
	    &vector[3]);
}

/*
=============
Dvar_StringToEnum
=============
*/
static int Dvar_StringToEnum(const DvarLimits *domain, const char *string)
{
	int stringIndex;
	const char *digit;
	int len;

	iassert(domain);
	iassert(string);

	for (stringIndex = 0; stringIndex < domain->enumeration.stringCount; ++stringIndex)
	{
		if (!I_stricmp(string, domain->enumeration.strings[stringIndex]))
			return stringIndex;
	}

	stringIndex = 0;
	for (digit = string; *digit; ++digit)
	{
		if (*digit < '0' || *digit > '9')
			return DVAR_INVALID_ENUM_INDEX;
		stringIndex = 10 * stringIndex + *digit - '0';
	}
	if (stringIndex >= 0 && stringIndex < domain->enumeration.stringCount)
		return stringIndex;

	len = strlen(string);
	for (stringIndex = 0; stringIndex < domain->enumeration.stringCount; ++stringIndex)
	{
		if (!I_strnicmp(string, domain->enumeration.strings[stringIndex], len))
			return stringIndex;
	}

	return DVAR_INVALID_ENUM_INDEX;
}

/*
=============
Dvar_StringToColor
=============
*/
static void Dvar_StringToColor(const char *string, unsigned char color[4])
{
	float colorVec[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	sscanf(string, "%g %g %g %g", &colorVec[0], &colorVec[1],
	       &colorVec[2], &colorVec[3]);

	color[0] = (unsigned char)RoundToInt(I_fmax(0.0f, I_fmin(1.0f, colorVec[0])) * 255.0f);
	color[1] = (unsigned char)RoundToInt(I_fmax(0.0f, I_fmin(1.0f, colorVec[1])) * 255.0f);
	color[2] = (unsigned char)RoundToInt(I_fmax(0.0f, I_fmin(1.0f, colorVec[2])) * 255.0f);
	color[3] = (unsigned char)RoundToInt(I_fmax(0.0f, I_fmin(1.0f, colorVec[3])) * 255.0f);
}

/*
=============
Dvar_ClampVectorToDomain
=============
*/
static void Dvar_ClampVectorToDomain(
	float *vector,
	int components,
	float min,
	float max)
{
	for (int channel = 0; channel < components; ++channel)
	{
		if (vector[channel] < min)
			vector[channel] = min;
		else if (vector[channel] > max)
			vector[channel] = max;
	}
}

/*
=============
Dvar_VectorInDomain
=============
*/
static bool Dvar_VectorInDomain(
	const float *vector,
	int components,
	float min,
	float max)
{
	for (int channel = 0; channel < components; ++channel)
	{
		if (vector[channel] < min || vector[channel] > max)
			return false;
	}
	return true;
}

/*
=============
Dvar_StringToValue
=============
*/
static DvarValue Dvar_StringToValue(
	unsigned char type,
	DvarLimits domain,
	const char *string)
{
	iassert(string);

	DvarValue value;
	switch (type)
	{
	case DVAR_TYPE_BOOL:
		value.enabled = Dvar_StringToBool(string);
		break;
	case DVAR_TYPE_INT:
		value.integer = Dvar_StringToInt(string);
		break;
	case DVAR_TYPE_FLOAT:
		value.value = Dvar_StringToFloat(string);
		break;
	case DVAR_TYPE_FLOAT_2:
		Dvar_StringToVec2(string, value.vector);
		break;
	case DVAR_TYPE_FLOAT_3:
		Dvar_StringToVec3(string, value.vector);
		break;
	case DVAR_TYPE_FLOAT_4:
		Dvar_StringToVec4(string, value.vector);
		break;
	case DVAR_TYPE_ENUM:
		value.integer = Dvar_StringToEnum(&domain, string);
		break;
	case DVAR_TYPE_STRING:
		value.string = string;
		break;
	case DVAR_TYPE_COLOR:
		Dvar_StringToColor(string, value.color);
		break;
	default:
		iassert(!"unhandled dvar type");
		value.integer = 0;
		break;
	}
	return value;
}

/*
=============
Dvar_DisplayableResetValue
=============
*/
const char *Dvar_DisplayableResetValue(const dvar_s *dvar)
{
	iassert(dvar);
	return Dvar_ValueToString(dvar, dvar->reset);
}

/*
=============
Dvar_DisplayableLatchedValue
=============
*/
const char *Dvar_DisplayableLatchedValue(const dvar_s *dvar)
{
	iassert(dvar);
	return Dvar_ValueToString(dvar, dvar->latched);
}

/*
=============
Dvar_ClampValueToDomain
=============
*/
static DvarValue Dvar_ClampValueToDomain(
	unsigned char type,
	DvarValue value,
	DvarValue resetValue,
	DvarLimits domain)
{
	switch (type)
	{
	case DVAR_TYPE_BOOL:
		value.enabled = value.enabled != false;
		break;
	case DVAR_TYPE_INT:
		iassert(domain.integer.min <= domain.integer.max);
		if (value.integer < domain.integer.min)
			value.integer = domain.integer.min;
		else if (value.integer > domain.integer.max)
			value.integer = domain.integer.max;
		break;
	case DVAR_TYPE_FLOAT:
		if (value.value < domain.value.min)
			value.value = domain.value.min;
		else if (value.value > domain.value.max)
			value.value = domain.value.max;
		break;
	case DVAR_TYPE_FLOAT_2:
		Dvar_ClampVectorToDomain(
		    value.vector,
		    2,
		    domain.value.min,
		    domain.value.max);
		break;
	case DVAR_TYPE_FLOAT_3:
		Dvar_ClampVectorToDomain(
		    value.vector,
		    3,
		    domain.value.min,
		    domain.value.max);
		break;
	case DVAR_TYPE_FLOAT_4:
		Dvar_ClampVectorToDomain(
		    value.vector,
		    4,
		    domain.value.min,
		    domain.value.max);
		break;
	case DVAR_TYPE_ENUM:
		if (value.integer < 0 || value.integer >= domain.enumeration.stringCount)
		{
			value.integer = resetValue.integer;
			iassert((value.integer >= 0 && value.integer < domain.enumeration.stringCount) || value.integer == 0);
		}
		break;
	case DVAR_TYPE_STRING:
	case DVAR_TYPE_COLOR:
		break;
	default:
		iassert(!"unhandled dvar type");
		break;
	}
	return value;
}

/*
=============
Dvar_ValueInDomain
=============
*/
bool Dvar_ValueInDomain(
	unsigned char type,
	DvarValue value,
	DvarLimits domain)
{
	bool inDomain;

	switch (type)
	{
	case DVAR_TYPE_BOOL:
		iassert(value.enabled == true || value.enabled == false);
		return true;
	case DVAR_TYPE_INT:
		iassert(domain.integer.min <= domain.integer.max);
		if (value.integer < domain.integer.min)
			break;
		inDomain = value.integer <= domain.integer.max;
		return inDomain;
	case DVAR_TYPE_FLOAT:
		if (value.value < domain.value.min)
			break;
		if (value.value > domain.value.max)
			break;
		return true;
	case DVAR_TYPE_ENUM:
		return value.integer < 0
		           ? false
		           : value.integer < domain.enumeration.stringCount || value.integer == 0;
	case DVAR_TYPE_FLOAT_2:
		return Dvar_VectorInDomain(
		    value.vector,
		    2,
		    domain.value.min,
		    domain.value.max);
	case DVAR_TYPE_FLOAT_3:
		return Dvar_VectorInDomain(
		    value.vector,
		    3,
		    domain.value.min,
		    domain.value.max);
	case DVAR_TYPE_FLOAT_4:
		return Dvar_VectorInDomain(
		    value.vector,
		    4,
		    domain.value.min,
		    domain.value.max);
	case DVAR_TYPE_STRING:
	case DVAR_TYPE_COLOR:
		return true;
	default:
		iassert(!"unhandled dvar type");
		break;
	}
	return false;
}

/*
=============
Dvar_VectorDomainToString
=============
*/
static void Dvar_VectorDomainToString(
	int components,
	DvarLimits domain,
	char *outBuffer,
	int outBufferLen)
{
	if (domain.value.min != -FLT_MAX)
	{
		if (domain.value.max != FLT_MAX)
			_snprintf(
			    outBuffer,
			    outBufferLen,
			    "Domain is any %iD vector with components from %g to %g",
			    components,
			    domain.value.min,
			    domain.value.max);
		else
			_snprintf(
			    outBuffer,
			    outBufferLen,
			    "Domain is any %iD vector with components %g or bigger",
			    components,
			    domain.value.min);
	}
	else if (domain.value.max != FLT_MAX)
	{
		_snprintf(
		    outBuffer,
		    outBufferLen,
		    "Domain is any %iD vector with components %g or smaller",
		    components,
		    domain.value.max);
	}
	else
	{
		_snprintf(outBuffer, outBufferLen, "Domain is any %iD vector", components);
	}
}

/*
=============
Dvar_DomainToString_Internal
=============
*/
static const char *Dvar_DomainToString_Internal(
	unsigned char type,
	DvarLimits domain,
	char *outBuffer,
	int outBufferLen,
	int *outLineCount)
{
	iassert(outBufferLen > 0);

	char *outBufferEnd = outBuffer + outBufferLen;

	switch (type)
	{
	case DVAR_TYPE_BOOL:
		_snprintf(outBuffer, outBufferLen, "Domain is 0 or 1");
		break;
	case DVAR_TYPE_INT:
		if (domain.integer.min != INT_MIN)
		{
			if (domain.integer.max != INT_MAX)
				_snprintf(outBuffer, outBufferLen, "Domain is any integer from %i to %i", domain.integer.min, domain.integer.max);
			else
				_snprintf(outBuffer, outBufferLen, "Domain is any integer %i or bigger", domain.integer.min);
		}
		else if (domain.integer.max != INT_MAX)
			_snprintf(outBuffer, outBufferLen, "Domain is any integer %i or smaller", domain.integer.max);
		else
			_snprintf(outBuffer, outBufferLen, "Domain is any integer");
		break;
	case DVAR_TYPE_FLOAT:
		if (domain.value.min != -FLT_MAX)
		{
			if (domain.value.max != FLT_MAX)
				_snprintf(outBuffer, outBufferLen, "Domain is any number from %g to %g", domain.value.min, domain.value.max);
			else
				_snprintf(outBuffer, outBufferLen, "Domain is any number %g or bigger", domain.value.min);
		}
		else if (domain.value.max != FLT_MAX)
			_snprintf(outBuffer, outBufferLen, "Domain is any number %g or smaller", domain.value.max);
		else
			_snprintf(outBuffer, outBufferLen, "Domain is any number");
		break;
	case DVAR_TYPE_FLOAT_2:
		Dvar_VectorDomainToString(
		    2,
		    domain,
		    outBuffer,
		    outBufferLen);
		break;
	case DVAR_TYPE_FLOAT_3:
		Dvar_VectorDomainToString(
		    3,
		    domain,
		    outBuffer,
		    outBufferLen);
		break;
	case DVAR_TYPE_FLOAT_4:
		Dvar_VectorDomainToString(
		    4,
		    domain,
		    outBuffer,
		    outBufferLen);
		break;
	case DVAR_TYPE_STRING:
		_snprintf(outBuffer, outBufferLen, "Domain is any text");
		break;
	case DVAR_TYPE_ENUM:
	{
		int charsWritten = _snprintf(
		    outBuffer,
		    (int)(outBufferEnd - outBuffer),
		    "Domain is one of the following:");
		if (charsWritten >= 0)
		{
			char *outBufferWalk = outBuffer + charsWritten;
			for (int stringIndex = 0;
			     stringIndex < domain.enumeration.stringCount;
			     ++stringIndex)
			{
				charsWritten = _snprintf(
				    outBufferWalk,
				    (int)(outBufferEnd - outBufferWalk),
				    "\n  %2i: %s",
				    stringIndex,
				    domain.enumeration.strings[stringIndex]);
				if (charsWritten < 0)
					break;
				outBufferWalk += charsWritten;
			}
		}
		break;
	}
	case DVAR_TYPE_COLOR:
		_snprintf(
		    outBuffer,
		    outBufferLen,
		    "Domain is any 4-component color, in RGBA format");
		break;
	default:
		iassert(!"unhandled dvar type");
		*outBuffer = '\0';
		break;
	}

	outBuffer[outBufferLen - 1] = '\0';
	return outBuffer;
}

/*
=============
Dvar_DomainToString
=============
*/
const char *Dvar_DomainToString(unsigned char type, DvarLimits domain,
											   char *outBuffer, int outBufferLen)
{
	return Dvar_DomainToString_Internal(type, domain, outBuffer, outBufferLen, 0);
}

/*
=============
Dvar_PrintDomain
=============
*/
void Dvar_PrintDomain(unsigned char type, DvarLimits domain)
{
	char domainBuffer[DVAR_DOMAIN_BUFFER_SIZE];
	const char *domainText = Dvar_DomainToString(type, domain, domainBuffer, sizeof(domainBuffer));
	Com_Printf(CON_CHANNEL_SYSTEM, "  %s\n", domainText);
}

/*
=============
Dvar_ValuesEqual
=============
*/
static int Dvar_ValuesEqual(
	unsigned char type,
	DvarValue val0,
	DvarValue val1)
{
	switch (type)
	{
	case DVAR_TYPE_BOOL:
		return val0.enabled == val1.enabled;
	case DVAR_TYPE_INT:
		return val0.integer == val1.integer;
	case DVAR_TYPE_FLOAT:
		return val0.value == val1.value;
	case DVAR_TYPE_FLOAT_2:
		return Vec2Compare(val0.vector, val1.vector);
	case DVAR_TYPE_FLOAT_3:
		return Vec3Compare(val0.vector, val1.vector);
	case DVAR_TYPE_FLOAT_4:
		return Vec4Compare(val0.vector, val1.vector);
	case DVAR_TYPE_COLOR:
		return val0.unsignedInt == val1.unsignedInt;
	case DVAR_TYPE_ENUM:
		return val0.integer == val1.integer;
	case DVAR_TYPE_STRING:
		return strcmp(val0.string, val1.string) == 0;
	default:
		return false;
	}
}

/*
=============
Dvar_SetLatchedValue
=============
*/
static void Dvar_SetLatchedValue(dvar_s *dvar, DvarValue value)
{
	switch (dvar->type)
	{
	case DVAR_TYPE_STRING:
		if (dvar->latched.string != value.string)
		{
			const bool shouldFree = Dvar_ShouldFreeLatchedString(dvar);
			DvarValue oldString;
			if (shouldFree)
				oldString.string = dvar->latched.string;
			DvarValue latchedString;
			Dvar_AssignLatchedStringValue(
			    dvar,
			    &latchedString,
			    value.string);
			dvar->latched.string = latchedString.string;
			if (shouldFree)
				Dvar_FreeString(&oldString);
		}
		break;
	case DVAR_TYPE_FLOAT_2:
		Vec2Copy(value.vector, dvar->latched.vector);
		break;
	case DVAR_TYPE_FLOAT_3:
		Vec3Copy(value.vector, dvar->latched.vector);
		break;
	case DVAR_TYPE_FLOAT_4:
		Vec4Copy(value.vector, dvar->latched.vector);
		break;
	default:
		dvar->latched = value;
		break;
	}
}

/*
=============
Dvar_RegisterString
=============
*/
const dvar_s *Dvar_RegisterString(const char *dvarName, const char *value, unsigned short flags, const char *description)
{
	DvarValue dvarValue;
	dvarValue.string = value;
	DvarLimits dvarDomain = {};
	return Dvar_RegisterVariant(dvarName, DVAR_TYPE_STRING, flags, dvarValue, dvarDomain, description);
}

/*
=============
Dvar_SetStringFromSource
=============
*/
static void Dvar_SetStringFromSource(const dvar_s *dvar, const char *string, DvarSetSource source)
{
	iassert(dvar);
	iassert(dvar->name);
	iassert(dvar->type == DVAR_TYPE_STRING || dvar->type == DVAR_TYPE_ENUM);
	iassert(string);
	DvarValue newValue;
	char stringCopy[1024];
	if (dvar->type == DVAR_TYPE_STRING)
	{
		I_strncpyz(stringCopy, string, sizeof(stringCopy));
		newValue.string = stringCopy;
	}
	else
	{
		newValue.integer = Dvar_StringToEnum(&dvar->domain, string);
		iassert(newValue.integer != DVAR_INVALID_ENUM_INDEX);
	}
	Dvar_SetVariant((dvar_s *)dvar, newValue, source);
}

/*
=============
Dvar_SetString
=============
*/
void Dvar_SetString(const dvar_s *dvar, const char *value)
{
	Dvar_SetStringFromSource(dvar, value, DVAR_SOURCE_INTERNAL);
}

/*
=============
Dvar_GetString
=============
*/
const char *Dvar_GetString(const dvar_s *dvar)
{
	if (!dvar)
		return "";
	iassert(dvar->type == DVAR_TYPE_STRING || dvar->type == DVAR_TYPE_ENUM);
	if (dvar->type == DVAR_TYPE_ENUM)
		return Dvar_EnumToString(dvar);
	return dvar->current.string;
}

/*
=============
Dvar_GetVariantString
=============
*/
const char *Dvar_GetVariantString(const dvar_s *dvar)
{
	if (!dvar)
		return "";
	return Dvar_ValueToString(dvar, dvar->current);
}

/*
=============
Dvar_GetVariantString
=============
*/
const char *Dvar_GetVariantString(const char *dvarName)
{
	const dvar_s *dvar = Dvar_FindVar(dvarName);
	if (!dvar)
		return "";
	return Dvar_ValueToString(dvar, dvar->current);
}

/*
=============
Dvar_SetVariant
=============
*/
static void Dvar_SetVariant(dvar_s *dvar, DvarValue value, DvarSetSource source)
{
	iassert(dvar);
	iassert(dvar->name);
	if (!Dvar_ValueInDomain(dvar->type, value, dvar->domain))
	{
		Com_Printf(CON_CHANNEL_ERROR, "'%s' is not a valid value for dvar '%s'\n",
		           Dvar_ValueToString(dvar, value), dvar->name);
		Dvar_PrintDomain(dvar->type, dvar->domain);
		if (dvar->type == DVAR_TYPE_ENUM)
		{
			iassert(Dvar_ValueInDomain(dvar->type, dvar->reset, dvar->domain));
			Dvar_SetVariant(dvar, dvar->reset, source);
		}
		return;
	}
	if (source == DVAR_SOURCE_EXTERNAL || source == DVAR_SOURCE_SCRIPT)
	{
		if (dvar->flags & DVAR_ROM)
		{
			Com_Printf(CON_CHANNEL_ERROR, "%s is read only.\n", dvar->name);
			return;
		}
		if (dvar->flags & DVAR_INIT)
		{
			Com_Printf(CON_CHANNEL_ERROR, "%s is write protected.\n", dvar->name);
			return;
		}
		if (source == DVAR_SOURCE_EXTERNAL && (dvar->flags & DVAR_CHEAT) && !dvar_cheats->current.enabled)
		{
			Com_Printf(CON_CHANNEL_ERROR, "%s is cheat protected.\n", dvar->name);
			return;
		}
		if (dvar->flags & DVAR_LATCH)
		{
			Dvar_SetLatchedValue(dvar, value);
			if (!Dvar_ValuesEqual(dvar->type, dvar->latched, dvar->current))
				Com_Printf(CON_CHANNEL_SYSTEM, "%s will be changed upon restarting.\n", dvar->name);
			return;
		}
	}
	if (Dvar_ValuesEqual(dvar->type, dvar->current, value))
	{
		Dvar_SetLatchedValue(dvar, dvar->current);
		return;
	}
	dvar_modifiedFlags |= dvar->flags;
	switch (dvar->type)
	{
	case DVAR_TYPE_STRING:
	{
		const bool shouldFreeString = Dvar_ShouldFreeCurrentString(dvar);
		DvarValue oldString;
		if (shouldFreeString)
			oldString.string = dvar->current.string;
		DvarValue currentString;
		Dvar_AssignCurrentStringValue(dvar, &currentString, value.string);
		dvar->current.string = currentString.string;
		if (Dvar_ShouldFreeLatchedString(dvar))
			Dvar_FreeString(&dvar->latched);
		dvar->latched.string = dvar->current.string;
		if (shouldFreeString)
			Dvar_FreeString(&oldString);
	}
	break;
	case DVAR_TYPE_FLOAT_2:
		Vec2Copy(value.vector, dvar->current.vector);
		Vec2Copy(value.vector, dvar->latched.vector);
		break;
	case DVAR_TYPE_FLOAT_3:
		Vec3Copy(value.vector, dvar->current.vector);
		Vec3Copy(value.vector, dvar->latched.vector);
		break;
	case DVAR_TYPE_FLOAT_4:
		Vec4Copy(value.vector, dvar->current.vector);
		Vec4Copy(value.vector, dvar->latched.vector);
		break;
	default:
		dvar->current = value;
		dvar->latched = value;
		break;
	}
	dvar->modified = true;
}

/*
=============
Dvar_RegisterNew
=============
*/
static const dvar_s *Dvar_RegisterNew(
	const char *dvarName,
	unsigned char type,
	unsigned short flags,
	DvarValue value,
	DvarLimits domain,
	const char *description)
{
	dvar_s *dvar;
	if (dvarCount >= DVAR_POOL_SIZE)
		Com_Error(ERR_FATAL, "Can't create dvar '%s': %i dvars already exist", dvarName, DVAR_POOL_SIZE);

	dvar = &dvarPool[dvarCount];
	sortedDvars[dvarCount] = dvar;
	areDvarsSorted = false;
	++dvarCount;
	dvar->type = type;
	if (flags & DVAR_EXTERNAL)
		dvar->name = CopyString(dvarName);
	else
		dvar->name = dvarName;
	switch (type)
	{
	case DVAR_TYPE_STRING:
		Dvar_CopyString(value.string, &dvar->current);
		Dvar_WeakCopyString(dvar->current.string, &dvar->latched);
		Dvar_WeakCopyString(dvar->current.string, &dvar->reset);
		break;
	case DVAR_TYPE_FLOAT_2:
		Vec2Copy(value.vector, dvar->current.vector);
		Vec2Copy(value.vector, dvar->latched.vector);
		Vec2Copy(value.vector, dvar->reset.vector);
		break;
	case DVAR_TYPE_FLOAT_3:
		Vec3Copy(value.vector, dvar->current.vector);
		Vec3Copy(value.vector, dvar->latched.vector);
		Vec3Copy(value.vector, dvar->reset.vector);
		break;
	case DVAR_TYPE_FLOAT_4:
		Vec4Copy(value.vector, dvar->current.vector);
		Vec4Copy(value.vector, dvar->latched.vector);
		Vec4Copy(value.vector, dvar->reset.vector);
		break;
	default:
		dvar->current = value;
		dvar->latched = value;
		dvar->reset = value;
		break;
	}
	dvar->domain = domain;
	dvar->flags = flags;
	dvar->modified = false;
	dvar->description = description;
	const int hash = generateHashValue(dvarName);
	dvar->hashNext = dvarHashTable[hash];
	dvarHashTable[hash] = dvar;
	return dvar;
}

/*
=============
Dvar_SetInAutoExec
=============
*/
void Dvar_SetInAutoExec(bool inAutoExec)
{
	isLoadingAutoExecGlobalFlag = inAutoExec;
}

/*
=============
Dvar_FindVar
=============
*/
const dvar_s *Dvar_FindVar(const char *dvarName)
{
	int hash = generateHashValue(dvarName);
	dvar_s *dvar = dvarHashTable[hash];
	while (dvar)
	{
		if (!I_stricmp(dvarName, dvar->name))
			return dvar;
		dvar = dvar->hashNext;
	}
	return 0;
}

/*
=============
Dvar_FindMalleableVar
=============
*/
static dvar_s *Dvar_FindMalleableVar(const char *dvarName)
{
	return (dvar_s *)Dvar_FindVar(dvarName);
}

/*
=============
Dvar_SetBoolFromSource
=============
*/
void Dvar_SetBoolFromSource(const dvar_s *dvar, bool value, DvarSetSource source)
{
	DvarValue newValue;
	if (dvar->type == DVAR_TYPE_BOOL)
		newValue.enabled = value;
	else
		newValue.string = value ? "1" : "0";
	Dvar_SetVariant((dvar_s *)dvar, newValue, source);
}

/*
=============
Dvar_SetInt
=============
*/
void Dvar_SetInt(const dvar_s *dvar, int value)
{
	char string[32];
	DvarValue newValue;
	if (dvar->type == DVAR_TYPE_INT || dvar->type == DVAR_TYPE_ENUM)
		newValue.integer = value;
	else
	{
		Com_sprintf(string, sizeof(string), "%i", value);
		newValue.string = string;
	}
	Dvar_SetVariant((dvar_s *)dvar, newValue, DVAR_SOURCE_INTERNAL);
}

/*
=============
Dvar_SetFloat
=============
*/
void Dvar_SetFloat(const dvar_s *dvar, float value)
{
	DvarValue newValue;
	char string[32];
	if (dvar->type == DVAR_TYPE_FLOAT)
		newValue.value = value;
	else
	{
		Com_sprintf(string, sizeof(string), "%g", value);
		newValue.string = string;
	}
	Dvar_SetVariant((dvar_s *)dvar, newValue, DVAR_SOURCE_INTERNAL);
}

/*
=============
Dvar_SetVec2
=============
*/
void Dvar_SetVec2(const dvar_s *dvar, float x, float y)
{
	DvarValue newValue;
	char string[64];

	if (dvar->type == DVAR_TYPE_FLOAT_2)
	{
		Vec2Set(newValue.vector, x, y);
	}
	else
	{
		Com_sprintf(string, sizeof(string), "%g %g", x, y);
		newValue.string = string;
	}
	Dvar_SetVariant((dvar_s *)dvar, newValue, DVAR_SOURCE_INTERNAL);
}

/*
=============
Dvar_SetVec3
=============
*/
void Dvar_SetVec3(const dvar_s *dvar, float x, float y, float z)
{
	DvarValue newValue;
	char string[96];

	if (dvar->type == DVAR_TYPE_FLOAT_3)
	{
		Vec3Set(newValue.vector, x, y, z);
	}
	else
	{
		Com_sprintf(string, sizeof(string), "%g %g %g", x, y, z);
		newValue.string = string;
	}
	Dvar_SetVariant((dvar_s *)dvar, newValue, DVAR_SOURCE_INTERNAL);
}

/*
=============
Dvar_SetVec4
=============
*/
void Dvar_SetVec4(
	const dvar_s *dvar, float x, float y, float z, float w)
{
	DvarValue newValue;
	char string[128];
	if (dvar->type == DVAR_TYPE_FLOAT_4)
	{
		Vec3Set(newValue.vector, x, y, z);
		newValue.vector[3] = w;
	}
	else
	{
		Com_sprintf(string, sizeof(string), "%g %g %g %g", x, y, z, w);
		newValue.string = string;
	}
	Dvar_SetVariant((dvar_s *)dvar, newValue, DVAR_SOURCE_INTERNAL);
}

/*
=============
Dvar_SetColor
=============
*/
void Dvar_SetColor(
	const dvar_s *dvar, float r, float g, float b, float a)
{
	DvarValue newValue;
	char string[128];
	if (dvar->type == DVAR_TYPE_COLOR)
	{
		newValue.color[0] = (unsigned char)RoundToInt(I_fmax(0.0f, I_fmin(1.0f, r)) * 255.0f);
		newValue.color[1] = (unsigned char)RoundToInt(I_fmax(0.0f, I_fmin(1.0f, g)) * 255.0f);
		newValue.color[2] = (unsigned char)RoundToInt(I_fmax(0.0f, I_fmin(1.0f, b)) * 255.0f);
		newValue.color[3] = (unsigned char)RoundToInt(I_fmax(0.0f, I_fmin(1.0f, a)) * 255.0f);
	}
	else
	{
		Com_sprintf(string, sizeof(string), "%g %g %g %g", r, g, b, a);
		newValue.string = string;
	}
	Dvar_SetVariant((dvar_s *)dvar, newValue, DVAR_SOURCE_INTERNAL);
}

/*
=============
Dvar_SetFromStringFromSource
=============
*/
static void Dvar_SetFromStringFromSource(
	const dvar_s *dvar, const char *string, DvarSetSource source)
{
	char buf[1024];

	I_strncpyz(buf, string, sizeof(buf));
	DvarValue newValue = Dvar_StringToValue(dvar->type, dvar->domain, buf);
	if (dvar->type == DVAR_TYPE_ENUM && newValue.integer == DVAR_INVALID_ENUM_INDEX)
	{
		Com_Printf(
		    CON_CHANNEL_SYSTEM, "'%s' is not a valid value for dvar '%s'\n", buf, dvar->name);
		Dvar_PrintDomain(dvar->type, dvar->domain);
		newValue = dvar->reset;
	}
	Dvar_SetVariant((dvar_s *)dvar, newValue, source);
}

/*
=============
Dvar_SetBoolByName
=============
*/
void Dvar_SetBoolByName(const char *dvarName, bool value)
{
	dvar_s *dvar = Dvar_FindMalleableVar(dvarName);
	if (dvar)
	{
		Dvar_SetBoolFromSource(dvar, value, DVAR_SOURCE_INTERNAL);
		return;
	}
	Dvar_RegisterString(dvarName, value ? "1" : "0", DVAR_EXTERNAL, "External Dvar");
}

/*
=============
Dvar_SetIntByName
=============
*/
void Dvar_SetIntByName(const char *dvarName, int value)
{
	dvar_s *dvar = Dvar_FindMalleableVar(dvarName);
	if (dvar)
	{
		Dvar_SetInt(dvar, value);
		return;
	}
	char string[32];
	Com_sprintf(string, sizeof(string), "%i", value);
	Dvar_RegisterString(dvarName, string, DVAR_EXTERNAL, "External Dvar");
}

/*
=============
Dvar_SetFloatByName
=============
*/
void Dvar_SetFloatByName(const char *dvarName, float value)
{
	dvar_s *dvar = Dvar_FindMalleableVar(dvarName);
	if (dvar)
	{
		Dvar_SetFloat(dvar, value);
		return;
	}
	char string[32];
	Com_sprintf(string, sizeof(string), "%g", value);
	Dvar_RegisterString(dvarName, string, DVAR_EXTERNAL, "External Dvar");
}

/*
=============
Dvar_SetVec2ByName
=============
*/
void Dvar_SetVec2ByName(const char *dvarName, float x, float y)
{
	dvar_s *dvar = Dvar_FindMalleableVar(dvarName);
	if (dvar)
	{
		Dvar_SetVec2(dvar, x, y);
		return;
	}

	char value[64];
	Com_sprintf(value, sizeof(value), "%g %g", x, y);
	Dvar_RegisterString(dvarName, value, DVAR_EXTERNAL, "External Dvar");
}

/*
=============
Dvar_SetVec3ByName
=============
*/
void Dvar_SetVec3ByName(const char *dvarName, float x, float y, float z)
{
	dvar_s *dvar = Dvar_FindMalleableVar(dvarName);
	if (dvar)
	{
		Dvar_SetVec3(dvar, x, y, z);
		return;
	}

	char value[128];
	Com_sprintf(value, sizeof(value), "%g %g %g", x, y, z);
	Dvar_RegisterString(dvarName, value, DVAR_EXTERNAL, "External Dvar");
}

/*
=============
Dvar_SetVec4ByName
=============
*/
void Dvar_SetVec4ByName(
	const char *dvarName, float x, float y, float z, float w)
{
	dvar_s *dvar = Dvar_FindMalleableVar(dvarName);
	if (dvar)
	{
		Dvar_SetVec4(dvar, x, y, z, w);
		return;
	}
	char string[128];
	Com_sprintf(string, sizeof(string), "%g %g %g %g", x, y, z, w);
	Dvar_RegisterString(dvarName, string, DVAR_EXTERNAL, "External Dvar");
}

/*
=============
Dvar_SetStringByName
=============
*/
void Dvar_SetStringByName(const char *dvarName, const char *value)
{
	dvar_s *dvar = Dvar_FindMalleableVar(dvarName);
	if (dvar)
		Dvar_SetString(dvar, value);
	else
		Dvar_RegisterString(dvarName, value, DVAR_EXTERNAL, "External Dvar");
}

/*
=============
Dvar_SetColorByName
=============
*/
void Dvar_SetColorByName(
	const char *dvarName, float r, float g, float b, float a)
{
	dvar_s *dvar = Dvar_FindMalleableVar(dvarName);
	if (dvar)
	{
		Dvar_SetColor(dvar, r, g, b, a);
		return;
	}
	char string[128];
	Com_sprintf(string, sizeof(string), "%g %g %g %g", r, g, b, a);
	Dvar_RegisterString(dvarName, string, DVAR_EXTERNAL, "External Dvar");
}

/*
=============
Dvar_SetFromStringByNameFromSource
=============
*/
const dvar_s *Dvar_SetFromStringByNameFromSource(
	const char *dvarName, const char *string, DvarSetSource source)
{
	dvar_s *dvar = Dvar_FindMalleableVar(dvarName);
	if (!dvar)
		dvar = (dvar_s *)(Dvar_RegisterString(
		    dvarName, string, DVAR_EXTERNAL, "External Dvar"));
	else
		Dvar_SetFromStringFromSource(dvar, string, source);
	return dvar;
}

/*
=============
Dvar_ClearModified
=============
*/
void Dvar_ClearModified(const dvar_s *dvar)
{

	iassert(dvar);
	((dvar_s *)dvar)->modified = false;
}

/*
=============
Dvar_PerformUnregistration
=============
*/
static void Dvar_PerformUnregistration(dvar_s *dvar)
{
	iassert(dvar);
	if (!(dvar->flags & DVAR_EXTERNAL))
	{
		dvar->flags |= DVAR_EXTERNAL;
		dvar->name = CopyString(dvar->name);
	}
	if (dvar->type != DVAR_TYPE_STRING)
	{
		Dvar_CopyString(Dvar_DisplayableLatchedValue(dvar), &dvar->current);
		if (Dvar_ShouldFreeLatchedString(dvar))
			Dvar_FreeString(&dvar->latched);
		dvar->latched.string = 0;
		Dvar_WeakCopyString(dvar->current.string, &dvar->latched);
		if (Dvar_ShouldFreeResetString(dvar))
			Dvar_FreeString(&dvar->reset);
		dvar->reset.string = 0;
		DvarValue resetString;
		Dvar_AssignResetStringValue(dvar, &resetString, Dvar_DisplayableResetValue(dvar));
		dvar->reset.string = resetString.string;
		dvar->type = DVAR_TYPE_STRING;
	}
}

/*
=============
Dvar_UpdateResetValue
=============
*/
static void Dvar_UpdateResetValue(dvar_s *dvar, DvarValue value)
{
	iassert(dvar);

	switch (dvar->type)
	{
	case DVAR_TYPE_STRING:
		if (dvar->reset.string != value.string)
		{
			const bool shouldFree = Dvar_ShouldFreeResetString(dvar);
			DvarValue oldString;
			if (shouldFree)
				oldString.string = dvar->reset.string;
			DvarValue resetString;
			Dvar_AssignResetStringValue(dvar, &resetString, value.string);
			dvar->reset.string = resetString.string;
			if (shouldFree)
				Dvar_FreeString(&oldString);
		}
		break;
	case DVAR_TYPE_FLOAT_2:
		Vec2Copy(value.vector, dvar->reset.vector);
		break;
	case DVAR_TYPE_FLOAT_3:
		Vec3Copy(value.vector, dvar->reset.vector);
		break;
	case DVAR_TYPE_FLOAT_4:
		Vec4Copy(value.vector, dvar->reset.vector);
		break;
	default:
		dvar->reset = value;
		break;
	}
}

/*
=============
Dvar_SetCommand
=============
*/
void Dvar_SetCommand(const char *dvarName, const char *string)
{
	dvar_s *dvar = (dvar_s *)(Dvar_SetFromStringByNameFromSource(
	    dvarName, string, DVAR_SOURCE_EXTERNAL));
	if (dvar && isLoadingAutoExecGlobalFlag)
	{
		dvar->flags |= DVAR_CHANGEABLE_RESET;
		Dvar_UpdateResetValue(dvar, dvar->current);
	}
}

/*
=============
Dvar_UpdateValue
=============
*/
static void Dvar_UpdateValue(dvar_s *dvar, DvarValue value)
{
	iassert(dvar);
	switch (dvar->type)
	{
	case DVAR_TYPE_STRING:
		if (value.string != dvar->current.string)
		{
			const bool shouldFree = Dvar_ShouldFreeCurrentString(dvar);
			DvarValue oldString;
			if (shouldFree)
				oldString.string = dvar->current.string;
			DvarValue currentString;
			Dvar_AssignCurrentStringValue(dvar, &currentString, value.string);
			dvar->current.string = currentString.string;
			if (Dvar_ShouldFreeLatchedString(dvar))
				Dvar_FreeString(&dvar->latched);
			Dvar_WeakCopyString(dvar->current.string, &dvar->latched);
			if (shouldFree)
				Dvar_FreeString(&oldString);
		}
		break;
	case DVAR_TYPE_FLOAT_2:
		Vec2Copy(value.vector, dvar->current.vector);
		Vec2Copy(value.vector, dvar->latched.vector);
		break;
	case DVAR_TYPE_FLOAT_3:
		Vec3Copy(value.vector, dvar->current.vector);
		Vec3Copy(value.vector, dvar->latched.vector);
		break;
	case DVAR_TYPE_FLOAT_4:
		Vec4Copy(value.vector, dvar->current.vector);
		Vec4Copy(value.vector, dvar->latched.vector);
		break;
	default:
		dvar->current = value;
		dvar->latched = value;
		break;
	}
}

/*
=============
Dvar_MakeExplicitType
=============
*/
static void Dvar_MakeExplicitType(dvar_s *dvar, const char *dvarName, unsigned char type,
										  unsigned short flags, DvarValue resetValue, DvarLimits domain)
{
	iassert(dvar->type == DVAR_TYPE_STRING);
	dvar->type = type;
	dvar->domain = domain;
	DvarValue castValue;
	if ((flags & DVAR_ROM) || ((flags & DVAR_CHEAT) && dvar_cheats && !dvar_cheats->current.enabled))
		castValue = resetValue;
	else
	{
		castValue = Dvar_StringToValue(dvar->type, dvar->domain, dvar->current.string);
		castValue = Dvar_ClampValueToDomain(type, castValue, resetValue, domain);
	}
	const bool wasString = dvar->type == DVAR_TYPE_STRING && castValue.string;
	if (wasString)
		castValue.string = CopyString(castValue.string);
	if (dvar->type != DVAR_TYPE_STRING && Dvar_ShouldFreeCurrentString(dvar))
		Dvar_FreeString(&dvar->current);
	dvar->current.string = 0;
	if (Dvar_ShouldFreeLatchedString(dvar))
		Dvar_FreeString(&dvar->latched);
	dvar->latched.string = 0;
	if (Dvar_ShouldFreeResetString(dvar))
		Dvar_FreeString(&dvar->reset);
	dvar->reset.string = 0;
	Dvar_UpdateResetValue(dvar, resetValue);
	Dvar_UpdateValue(dvar, castValue);
	dvar_modifiedFlags |= flags;
	if (wasString)
		FreeString(castValue.string);
}

/*
=============
Dvar_GetReinterpretedResetValue
=============
*/
static DvarValue Dvar_GetReinterpretedResetValue(
	dvar_s *dvar,
	DvarValue value,
	unsigned char type,
	unsigned short flags,
	DvarLimits domain)
{
	if ((dvar->flags & DVAR_CHANGEABLE_RESET) && (flags & DVAR_SAVED) && !(dvar->flags & (DVAR_ROM | DVAR_CHEAT | DVAR_INIT)))
		return Dvar_StringToValue(type, domain, dvar->reset.string);
	return value;
}

/*
=============
Dvar_ReinterpretDvar
=============
*/
static void Dvar_ReinterpretDvar(
	dvar_s *dvar,
	const char *dvarName,
	unsigned char type,
	unsigned short flags,
	DvarValue value,
	DvarLimits domain)
{
	if ((dvar->flags & DVAR_EXTERNAL) && !(flags & DVAR_EXTERNAL))
	{
		DvarValue resetValue = Dvar_GetReinterpretedResetValue(
		    dvar, value, type, flags, domain);
		Dvar_PerformUnregistration(dvar);
		FreeString(dvar->name);
		dvar->flags &= ~DVAR_EXTERNAL;
		dvar->name = dvarName;
		Dvar_MakeExplicitType(dvar, dvarName, type, flags, resetValue, domain);
	}
}

/*
=============
Dvar_MakeLatchedValueCurrent
=============
*/
void Dvar_MakeLatchedValueCurrent(const dvar_s *dvar)
{
	Dvar_SetVariant((dvar_s *)dvar, dvar->latched, DVAR_SOURCE_INTERNAL);
}

/*
=============
Dvar_Reregister
=============
*/
static void Dvar_Reregister(
	dvar_s *dvar,
	const char *dvarName,
	unsigned char type,
	unsigned short flags,
	DvarValue resetValue,
	DvarLimits domain,
	const char *description)
{
	if ((dvar->flags ^ flags) & DVAR_EXTERNAL)
		Dvar_ReinterpretDvar(dvar, dvarName, type, flags, resetValue, domain);
	if ((dvar->flags & DVAR_EXTERNAL) && dvar->type != type)
		Dvar_MakeExplicitType(dvar, dvarName, type, flags, resetValue, domain);

	dvar->flags |= flags;
	if (description)
		dvar->description = description;
	if ((dvar->flags & DVAR_CHEAT) && dvar_cheats && !dvar_cheats->current.enabled)
	{
		Dvar_SetVariant(dvar, dvar->reset, DVAR_SOURCE_INTERNAL);
		Dvar_SetLatchedValue(dvar, dvar->reset);
	}
	if (dvar->flags & DVAR_LATCH)
		Dvar_MakeLatchedValueCurrent(dvar);
}

/*
=============
Dvar_Init
=============
*/
void Dvar_Init()
{
	isDvarSystemActive = true;
	dvar_cheats = Dvar_RegisterBool("sv_cheats", true,
	                                DVAR_INIT | DVAR_SYSTEMINFO, "External Dvar");
}

/*
=============
Dvar_RegisterVariant
=============
*/
static const dvar_s *Dvar_RegisterVariant(
	const char *dvarName,
	unsigned char type,
	unsigned short flags,
	DvarValue value,
	DvarLimits domain,
	const char *description)
{
	dvar_s *dvar = Dvar_FindMalleableVar(dvarName);
	if (dvar)
	{
		Dvar_Reregister(dvar, dvarName, type, flags, value, domain, description);
		return dvar;
	}
	return Dvar_RegisterNew(dvarName, type, flags, value, domain, description);
}

/*
=============
Dvar_RegisterBool
=============
*/
const dvar_s *Dvar_RegisterBool(const char *dvarName, bool value, unsigned short flags, const char *description)
{
	DvarValue dvarValue;
	dvarValue.integer = 0;
	dvarValue.enabled = value;
	DvarLimits dvarDomain = {};
	return Dvar_RegisterVariant(dvarName, DVAR_TYPE_BOOL, flags, dvarValue, dvarDomain, description);
}

/*
=============
Dvar_RegisterInt
=============
*/
const dvar_s *Dvar_RegisterInt(const char *dvarName, int value, int min, int max, unsigned short flags, const char *description)
{
	DvarValue dvarValue;
	dvarValue.integer = value;
	DvarLimits dvarDomain;
	dvarDomain.integer.min = min;
	dvarDomain.integer.max = max;
	return Dvar_RegisterVariant(dvarName, DVAR_TYPE_INT, flags, dvarValue, dvarDomain, description);
}

/*
=============
Com_SaveDvarsToBuffer
=============
*/
int Com_SaveDvarsToBuffer(const char * dvarnames[], unsigned int numDvars,
								  char *buffer, unsigned int bufsize)
{
	Com_Error(ERR_FATAL, "Com_SaveDvarsToBuffer not handled");
}

/*
=============
Com_LoadDvarsFromBuffer
=============
*/
int Com_LoadDvarsFromBuffer(const char *dvarnames[], unsigned int numDvars,
									const char *buffer, const char *filename)
{
	Com_Error(ERR_FATAL, "Com_LoadDvarsFromBuffer not handled");
}
