/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Foobar; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/

#define M_PI 3.14159265358979323846f
#include "rad_math_inlines.h"
#include "model_headers/com_math.h"


/*
=============
AngleVectors
=============
*/
void AngleVectors(
	const float angles[3], float forward[3], float right[3], float up[3])
{
	float sr, sp, sy, cr, cp, cy;
	float angle;

	angle = angles[1] * (M_PI * 2 / 360);
	SinCos(angle, &sy, &cy);
	angle = angles[0] * (M_PI * 2 / 360);
	SinCos(angle, &sp, &cp);
	if (forward)
	{
		forward[0] = cp * cy;
		forward[1] = cp * sy;
		forward[2] = -sp;
	}
	if (right || up)
	{
		angle = angles[2] * (M_PI * 2 / 360);
		SinCos(angle, &sr, &cr);
		if (right)
		{
			right[0] = (-1 * sr * sp * cy + -1 * cr * -sy);
			right[1] = (-1 * sr * sp * sy + -1 * cr * cy);
			right[2] = -1 * sr * cp;
		}
		if (up)
		{
			up[0] = (cr * sp * cy + -sr * -sy);
			up[1] = (cr * sp * sy + -sr * cy);
			up[2] = cr * cp;
		}
	}
}

/*
=================
AnglesToAxis
=================
*/
void AnglesToAxis(const float angles[3], float axis[3][3])
{
	float sr, sp, sy, cr, cp, cy;
	float angle = angles[1] * (M_PI * 2 / 360);
	SinCos(angle, &sy, &cy);
	angle = angles[0] * (M_PI * 2 / 360);
	SinCos(angle, &sp, &cp);
	axis[0][0] = cp * cy;
	axis[0][1] = cp * sy;
	axis[0][2] = -sp;
	angle = angles[2] * (M_PI * 2 / 360);
	SinCos(angle, &sr, &cr);
	axis[1][0] = cy * (sr * sp) - cr * sy;
	axis[1][1] = (sr * sp) * sy + cr * cy;
	axis[1][2] = sr * cp;
	axis[2][0] = cy * (cr * sp) - (-sy) * sr;
	axis[2][1] = sy * (cr * sp) - cy * sr;
	axis[2][2] = cr * cp;
}
