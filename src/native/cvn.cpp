/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
/* Native (non-/GL) library object; Bmp_GetFileIndex is a reconstruction, see docs/RECONSTRUCTION_NOTES.md (R3). */

extern const float vec3_origin[3] = {0.0f, 0.0f, 0.0f};

extern int bmpFileIndex;

int Bmp_GetFileIndex()
{
	return bmpFileIndex;
}
