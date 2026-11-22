/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

extern void Swap_Init();
extern void Dvar_Init();
extern void Dvar_SetStringByName(const char *, const char *);
extern void FS_InitFilesystem();

/*
=============
InitFileSystem
=============
*/
extern "C" void InitFileSystem(const char *basePath, const char *game, const char *baseGame)
{
	Swap_Init();
	Dvar_Init();
	if (basePath)
		Dvar_SetStringByName("fs_basepath", basePath);
	if (baseGame)
		Dvar_SetStringByName("fs_basegame", baseGame);
	if (game)
		Dvar_SetStringByName("fs_game", game);
	FS_InitFilesystem();
}
