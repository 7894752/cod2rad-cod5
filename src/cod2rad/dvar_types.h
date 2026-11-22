/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#ifndef DVAR_TYPES_H
#define DVAR_TYPES_H

#include <stddef.h>


enum DvarType
{
	DVAR_TYPE_BOOL = 0,
	DVAR_TYPE_FLOAT = 1,
	DVAR_TYPE_FLOAT_2 = 2,
	DVAR_TYPE_FLOAT_3 = 3,
	DVAR_TYPE_FLOAT_4 = 4,
	DVAR_TYPE_INT = 5,
	DVAR_TYPE_ENUM = 6,
	DVAR_TYPE_STRING = 7,
	DVAR_TYPE_COLOR = 8,
	DVAR_TYPE_COUNT = 9
};

// dvar flags
#define DVAR_NOFLAG            0x0000
#define DVAR_ARCHIVE           0x0001
#define DVAR_USERINFO          0x0002
#define DVAR_SERVERINFO        0x0004
#define DVAR_SYSTEMINFO        0x0008
#define DVAR_INIT              0x0010
#define DVAR_LATCH             0x0020
#define DVAR_ROM               0x0040
#define DVAR_CHEAT             0x0080
#define DVAR_TEMP              0x0100
#define DVAR_AUTOEXEC          0x0200
#define DVAR_NORESTART         0x0400
#define DVAR_SAVED             0x1000
#define DVAR_EXTERNAL          0x4000
#define DVAR_CHANGEABLE_RESET  0x8000

union DvarValue
{
	bool enabled;
	int integer;
	unsigned int unsignedInt;
	float value;
	float vector[4];
	const char *string;
	unsigned char color[4];
};

struct DvarLimitsEnumeration
{
	int stringCount;
	const char **strings;
};

struct DvarLimitsInteger
{
	int min;
	int max;
};

struct DvarLimitsValue
{
	float min;
	float max;
};

union DvarLimits
{
	DvarLimitsEnumeration enumeration;
	DvarLimitsInteger integer;
	DvarLimitsValue value;
};

struct dvar_s
{
	const char *name;
	const char *description;
	unsigned short flags;
	unsigned char type;
	bool modified;
	DvarValue current;
	DvarValue latched;
	DvarValue reset;
	DvarLimits domain;
	dvar_s *hashNext;
};


bool Dvar_ValueInDomain(unsigned char type, DvarValue value, DvarLimits domain);
void Dvar_ClearModified(const dvar_s *dvar);

const dvar_s *Dvar_RegisterBool(const char *dvarName, bool value, unsigned short flags, const char *description);
const dvar_s *Dvar_RegisterInt(const char *dvarName, int value, int min, int max, unsigned short flags, const char *description);
const dvar_s *Dvar_RegisterString(const char *dvarName, const char *value, unsigned short flags, const char *description);

#endif
