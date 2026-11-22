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
#ifndef POLYLIB_H
#define POLYLIB_H
#include <stdlib.h>
#include "cmdlib.h"
#include <math.h>
#include <string.h>
#include "rad_math_inlines.h"
typedef float vec_t;
typedef float vec3_t[3];
struct winding_t
{
	unsigned ptCount;
	vec3_t p[1];
};
enum SideClassification
{
	SIDE_FRONT,
	SIDE_BACK,
	SIDE_ON,
	SIDE_CROSS
};

void FreeWinding(winding_t *);
winding_t *CopyWinding(const winding_t *);
winding_t *BaseWindingForPlane(const float normal[3], float dist);
SideClassification ClipWindingEpsilonInPlace(const winding_t *, const float normal[3], float dist, float epsilon, winding_t **front, winding_t **back);
SideClassification ClipWindingEpsilon(const winding_t *, const float normal[3], float dist, float epsilon, winding_t **front, winding_t **back, int keepOn);
void ChopWindingInPlace(winding_t **, const float normal[3], float dist, float epsilon);
extern "C" int windingCount;

#define VectorScale(a, b, c)   \
	{                          \
		(c)[0] = (b) * (a)[0]; \
		(c)[1] = (b) * (a)[1]; \
		(c)[2] = (b) * (a)[2]; \
	}

/*
=============
VectorSubtract
=============
*/
inline void VectorSubtract(const float *a, const float *b, float *c)
{
	c[0] = a[0] - b[0];
	c[1] = a[1] - b[1];
	c[2] = a[2] - b[2];
}
#define CrossProduct(a, b, c) ((c)[0] = (a)[1] * (b)[2] - (a)[2] * (b)[1], (c)[1] = (a)[2] * (b)[0] - (a)[0] * (b)[2], (c)[2] = (a)[0] * (b)[1] - (a)[1] * (b)[0])
#define MAX_POINTS_ON_WINDING 1024
#define MAX_WORLD_COORD 131072.0
#define BOGUS_RANGE 262144.0

typedef unsigned int uint;

winding_t *AllocWinding(uint count);

#endif
