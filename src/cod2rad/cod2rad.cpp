/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include "cod2rad.h"
#include "q_shared.h"
#include "scr_stringlist.h"
#include "cmdlib.h"

/*
=============
Com_Error
=============
*/
__declspec(noreturn) void Com_Error(errorParm_t code, const char *fmt, ...)
{
	char buffer[65536];
	va_list argptr;
	va_start(argptr, fmt);
	_vsnprintf(buffer, sizeof(buffer), fmt, argptr);
	ErrorMsg("%s", buffer);
}

/*
=============
Sys_InitMainThread
=============
*/
void Sys_InitMainThread()
{
}

/*
=============
Sys_IsMainThread
=============
*/
bool Sys_IsMainThread()
{
	return true;
}

/*
=============
Cod2rad_Init
=============
*/
static bool Cod2rad_Init(int argc, char **argv)
{
	SetErrorHandler(ErrorMsgV);
	if (!ParseCommandLine(argc, argv))
		return false;
	SL_Init();
	return true;
}

/*
=============
main
=============
*/
int main(int argc, char **argv)
{
	Sys_InitMainThread();
	try
	{
		unsigned long started = timeGetTime();
		if (!Cod2rad_Init(argc, argv))
			return 1;
		if (!Map_Read(options.mapFilename))
			return 1;
		Compile(options.threads);
		Map_Write(options.mapFilename);
		int elapsedSeconds = (timeGetTime() - started + 500) / 1000;
		int hours = elapsedSeconds / 3600;
		int minutes = (elapsedSeconds - hours * 3600) / 60;
		int seconds = elapsedSeconds % 60;
		printf("\nEntire light compile finished in ");
		if (hours)
			printf("%i hours ", hours);
		if (minutes)
			printf("%i minutes ", minutes);
		printf("%i seconds\n", seconds);
		return 0;
	}
	catch (std::bad_alloc)
	{
		ErrorMsg("Unhandled out of memory error");
	}
}
