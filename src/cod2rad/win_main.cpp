/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include <stdlib.h>
#include "q_shared.h"
#include "cmdlib.h"

/*
=============
Sys_OutOfMemErrorInternal
=============
*/
void Sys_OutOfMemErrorInternal(const char *filename, int line)
{
	Com_Printf(CON_CHANNEL_SYSTEM, "Out of memory: filename '%s', line %d\n", filename, line);
	exit(-1);
}
