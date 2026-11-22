/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include <new>
#include <string.h>
#include "r_image_types.h"
#include "com_files.h"
#include "q_shared.h"


bool R_GetLightDefImages(const char *name, GfxRawImage *image);
static const byte *R_GetLightDefImage(const byte *data, GfxRawImage *image);

/*
=============
R_GetLightDefImage
=============
*/
static const byte *R_GetLightDefImage(const byte *data, GfxRawImage *image)
{
	const char *name = (const char *)data + 1;
	unsigned length = strlen(name);
	if (length)
		Image_GetRawPixels(name, image);
	else
		memset(image, 0, sizeof(*image));
	return (const byte *)name + length + 1;
}

/*
=============
R_GetLightDefImages
=============
*/
bool R_GetLightDefImages(const char *name, GfxRawImage *image)
{
	void *buffer;
	const char *filename = va("lights/%s", name);
	int size = FS_ReadFile(filename, &buffer);
	if (size < 0)
		return false;
	if (!size)
	{
		FS_FreeFile(buffer);
		return false;
	}
	byte *data = (byte *)buffer;
	R_GetLightDefImage(data, image);
	FS_FreeFile(data);
	return true;
}
