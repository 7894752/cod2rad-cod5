/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include "r_image_types.h"
#include "q_shared.h"
#include "cmdlib.h"

/*
=============
Image_ValidateHeader
=============
*/
bool Image_ValidateHeader(GfxImageFileHeader *file, const char *path)
{
	if (file->tag[0] != 'I' || file->tag[1] != 'W' || file->tag[2] != 'i')
	{
		Com_PrintError(CON_CHANNEL_GFX, "ERROR: image '%s' is not a PC IW image\n", path);
		return false;
	}
	if (file->version != 6)
	{
		Com_PrintError(CON_CHANNEL_GFX, "ERROR: image '%s' is version %i but should be version %i\n", path, file->version, 6);
		return false;
	}
	return true;
}
