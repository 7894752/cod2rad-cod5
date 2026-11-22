/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include <windows.h>
#include <stdarg.h>
#include "cmdline.h"
#include "q_round.h"
extern "C"
{
	int progressCurrent, progressTotal, progressNextPrintAt, progressLastPercent;
	unsigned long progressStart;
}

/*
=============
PrintMsg
=============
*/
void PrintMsg(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	vprintf(format, args);
	fflush(stdout);
	va_end(args);
}

/*
=============
WarningMsg
=============
*/
void WarningMsg(int level, const char *format, ...)
{
	if (level > options.warningLevel)
		return;
	va_list args;
	va_start(args, format);
	vprintf(format, args);
	fflush(stdout);
}

/*
=============
ErrorMsgV
=============
*/
__declspec(noreturn) void ErrorMsgV(const char *format, va_list args)
{
	printf("\n");
	vprintf(format, args);
	if (format[strlen(format) - 1] != '\n')
		printf("\n");
	fflush(stdout);
	exit(-1);
}

/*
=============
ErrorMsg
=============
*/
void ErrorMsg(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	ErrorMsgV(format, args);
}

/*
=============
PrintMsecDuration
=============
*/
void PrintMsecDuration(int milliseconds)
{
	int hour, seconds, minute;
	seconds = (milliseconds + 500) / 1000;
	hour = seconds / 3600;
	seconds -= hour * 3600;
	minute = seconds / 60;
	seconds -= minute * 60;
	if (hour)
		PrintMsg("%i:%02i:%02i", hour, minute, seconds);
	else if (minute)
		PrintMsg("%i:%02i", minute, seconds);
	else
		PrintMsg("%i seconds", seconds);
}

/*
=============
UpdateProgressPrint
=============
*/
void UpdateProgressPrint()
{
	if (!options.quiet && progressTotal)
	{
		float percent = progressCurrent * 100.0 / progressTotal;
		float tenths = percent * 10.0;
		int rounded = RoundToInt(tenths);
		if (progressLastPercent != rounded)
		{
			progressLastPercent = rounded;
			int elapsed = timeGetTime() - progressStart;
			if (elapsed >= progressNextPrintAt)
			{
				progressNextPrintAt = elapsed + 500;
				PrintMsg("%i.%i%% complete", rounded / 10, rounded % 10);
				PrintMsg(", ");
				PrintMsecDuration(elapsed);
				PrintMsg(" done, ");
				PrintMsecDuration((int)(elapsed / percent * (100.0 - percent)));
				PrintMsg(" remaining               ");
				PrintMsg("\r");
			}
		}
	}
}

/*
=============
BeginProgress
=============
*/
void BeginProgress(const char *label)
{
	progressCurrent = 0;
	progressTotal = 1;
	progressStart = timeGetTime();
	progressNextPrintAt = 2000;
	progressLastPercent = 0;
	PrintMsg("----------------------------------------\n%s\n", label);
	UpdateProgressPrint();
}

/*
=============
SetProgress
=============
*/
void SetProgress(int current, int total)
{
	progressCurrent = current;
	progressTotal = total;
	UpdateProgressPrint();
}

/*
=============
UpdateProgress
=============
*/
void UpdateProgress(int increment)
{
	if (progressTotal)
	{
		progressCurrent += increment;
		UpdateProgressPrint();
	}
}

/*
=============
EndProgress
=============
*/
void EndProgress()
{
	int elapsed = timeGetTime() - progressStart;
	PrintMsg("Finished in ");
	PrintMsecDuration(elapsed);
	PrintMsg(".                                                 \n");
	progressCurrent = 0;
	progressTotal = 0;
}
