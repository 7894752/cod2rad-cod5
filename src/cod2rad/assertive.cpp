/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include <stdlib.h>
#include <windows.h>
#include "q_shared.h"

/*
=============
FixWindowsDesktop
=============
*/
void FixWindowsDesktop()
{
	HWND hwndDesktop;
	HDC hdc;
	WORD ramp[3][256];
	WORD i;

	ChangeDisplaySettingsA(NULL, 0);
	hwndDesktop = GetDesktopWindow();
	hdc = GetDC(hwndDesktop);
	for (i = 0; i < 256; ++i)
	{
		ramp[0][i] = 257 * i;
		ramp[1][i] = 257 * i;
		ramp[2][i] = 257 * i;
	}
	SetDeviceGammaRamp(hdc, ramp);
	ReleaseDC(hwndDesktop, hdc);
}
