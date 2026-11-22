/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include <stddef.h>
#include <string.h>
#include "q_shared.h"
#include "rad_math_inlines.h"
#include "com_files.h"
#include "cmdlib.h"


struct PhysPreset
{
	const char *name;
	int type;
	float mass;
	float bounce;
	float friction;
	float bulletForceScale;
	float explosiveForceScale;
	const char *sndAliasPrefix;
	float piecesSpreadFraction;
	float piecesUpwardVelocity;
	int canFloat;
	float gravityScale;
};

typedef void *(*PhysPresetAllocator)(int size);


struct PhysPresetInfo
{
	float mass;
	float bounce;
	float friction;
	int isFrictionInfinity;
	float bulletForceScale;
	float explosiveForceScale;
	const char *sndAliasPrefix;
	float piecesSpreadFraction;
	float piecesUpwardVelocity;
	int canFloat;
	float gravityScale;
};

PhysPresetAllocator physAlloc;

cspField_t physPresetFields[11] =
	{
		{"mass", offsetof(PhysPresetInfo, mass), CSPFT_FLOAT},
		{"bounce", offsetof(PhysPresetInfo, bounce), CSPFT_FLOAT},
		{"friction", offsetof(PhysPresetInfo, friction), CSPFT_FLOAT},
		{"isFrictionInfinity", offsetof(PhysPresetInfo, isFrictionInfinity), CSPFT_BOOL},
		{"bulletForceScale", offsetof(PhysPresetInfo, bulletForceScale), CSPFT_FLOAT},
		{"explosiveForceScale", offsetof(PhysPresetInfo, explosiveForceScale), CSPFT_FLOAT},
		{"sndAliasPrefix", offsetof(PhysPresetInfo, sndAliasPrefix), CSPFT_STRING},
		{"piecesSpreadFraction", offsetof(PhysPresetInfo, piecesSpreadFraction), CSPFT_FLOAT},
		{"piecesUpwardVelocity", offsetof(PhysPresetInfo, piecesUpwardVelocity), CSPFT_FLOAT},
		{"canFloat", offsetof(PhysPresetInfo, canFloat), CSPFT_INT},
		{"gravityScale", offsetof(PhysPresetInfo, gravityScale), CSPFT_FLOAT}};

/*
=============
PhysPreset_Alloc
=============
*/
inline void *PhysPreset_Alloc(int size)
{
	return physAlloc(size);
}

/*
=============
PhysPreset_Strcpy
=============
*/
static void PhysPreset_Strcpy(unsigned char *member, const char *keyValue)
{
	if (!*keyValue)
	{
		*(const char **)member = "";
		return;
	}

	char *buffer = (char *)(PhysPreset_Alloc((int)(strlen(keyValue) + 1)));
	strcpy(buffer, keyValue);
	*(const char **)member = buffer;
}

/*
=============
PhysPresetLoadFile
=============
*/
PhysPreset *PhysPresetLoadFile(const char *name, PhysPresetAllocator alloc)
{
	char path[64];
	unsigned char buffer[8192];
	PhysPresetInfo parsed;
	int file;
	const char *magic = "PHYSIC";
	const int magicLength = (int)strlen(magic);

	if (!strlen(name))
		return 0;
	if (Com_sprintf(path, sizeof(path), "physic/%s", name) < 0)
	{
		Com_PrintError(CON_CHANNEL_PHYS, "ERROR: filename '%s' too long\n", path);
		return 0;
	}

	const int fileLength = (int)FS_FOpenFileByMode(path, &file, FS_READ);
	if (fileLength < 0)
	{
		Com_PrintError(CON_CHANNEL_PHYS, "ERROR: physics preset '%s' not found\n", name);
		return 0;
	}
	FS_Read(buffer, magicLength, file);
	buffer[magicLength] = 0;
	if (strncmp((const char *)buffer, magic, magicLength))
	{
		Com_PrintError(CON_CHANNEL_PHYS, "ERROR: file [%s] is not a physics preset file\n", name);
		FS_FCloseFile(file);
		return 0;
	}
	const int payloadLength = fileLength - magicLength;
	if (payloadLength >= (int)sizeof(buffer))
	{
		Com_PrintError(CON_CHANNEL_PHYS, "ERROR: physics preset file [%s] is to big\n", name);
		FS_FCloseFile(file);
		return 0;
	}
	FS_Read(buffer, payloadLength, file);
	buffer[payloadLength] = 0;
	FS_FCloseFile(file);
	if (!Info_Validate((const char *)buffer))
	{
		Com_PrintError(CON_CHANNEL_PHYS, "ERROR: physics preset file [%s] is not valid\n", name);
		return 0;
	}

	memset(&parsed, 0, sizeof(parsed));
	parsed.gravityScale = 1.0f;
	parsed.sndAliasPrefix = "";
	physAlloc = alloc;
	if (!ParseConfigStringToStructCustomSize(
	        (unsigned char *)(&parsed), physPresetFields, 11,
	        (const char *)buffer, 0, 0, PhysPreset_Strcpy))
		return 0;

	PhysPreset *preset = (PhysPreset *)alloc(sizeof(PhysPreset));
	parsed.mass = I_fclamp(parsed.mass, 1.0f, 2000.0f);
	parsed.gravityScale = I_fclamp(parsed.gravityScale, 0.01f, 10.0f);
	preset->mass = parsed.mass * 0.001f;
	preset->bounce = parsed.bounce;
	preset->friction = parsed.isFrictionInfinity ? 1.0e10f : parsed.friction;
	preset->bulletForceScale = parsed.bulletForceScale;
	preset->explosiveForceScale = parsed.explosiveForceScale;
	preset->sndAliasPrefix = parsed.sndAliasPrefix;
	preset->piecesSpreadFraction = parsed.piecesSpreadFraction;
	preset->piecesUpwardVelocity = parsed.piecesUpwardVelocity;
	preset->canFloat = parsed.canFloat;
	preset->gravityScale = parsed.gravityScale;
	return preset;
}
