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

#include "polylib.h"
#include "universal/assertive.h"

extern "C"
{
	int windingCount;
}

#line 33
struct HullWindingNode
{
	const winding_t *winding;
	const HullWindingNode *next;
};

winding_t *BuildPlanarPointHull(const float normal[3], const vec3_t *points, unsigned count);


static winding_t *BuildWindingListHull(const float normal[3], const HullWindingNode *node);

/*
=============
FreeWinding
=============
*/
void FreeWinding(winding_t *w)
{
	--windingCount;
	free(w);
}

/*
=============
AllocWinding
=============
*/
winding_t *AllocWinding(uint count)
{
	uint size = sizeof(vec3_t) * count + sizeof(uint);
	++windingCount;
	winding_t *w = (winding_t *)malloc(size);
	if (!w)
		Error("out of memory: winding_t\n");
	w->ptCount = 0;
	return w;
}

/*
=============
AllocWindingListNode
=============
*/
HullWindingNode *AllocWindingListNode()
{
	HullWindingNode *node = (HullWindingNode *)malloc(sizeof(*node));
	if (!node)
		Error("Out of memory");
	node->winding = 0;
	node->next = 0;
	return node;
}

/*
=================
BaseWindingForPlane
=================
*/
winding_t *BaseWindingForPlane(const float normal[3], float dist)
{
	int i, x;
	vec_t max, v;
	vec3_t org, vright, vup;
	winding_t *w;

	// find the major axis

	max = -BOGUS_RANGE;
	x = -1;
	for (i = 0; i < 3; i++)
	{
		v = fabs(normal[i]);
		if (v > max)
		{
			x = i;
			max = v;
		}
	}
	if (x == -1)
		Error("BaseWindingForPlane: no axis found");

	vup[0] = 0;
	vup[1] = 0;
	vup[2] = 0;
	switch (x)
	{
	case 0:
	case 1:
		vup[2] = 1;
		break;
	case 2:
		vup[0] = 1;
		break;
	}

	Vec3Mad(vup, -DotProduct(vup, normal), normal, vup);
	Vec3Normalize(vup);

	VectorScale(normal, dist, org);

	CrossProduct(vup, normal, vright);

	VectorScale(vup, MAX_WORLD_COORD, vup);
	VectorScale(vright, MAX_WORLD_COORD, vright);

	// project a really big	axis aligned box onto the plane
	w = AllocWinding(4);

	VectorSubtract(org, vright, w->p[0]);
	VectorAdd(w->p[0], vup, w->p[0]);

	VectorAdd(org, vright, w->p[1]);
	VectorAdd(w->p[1], vup, w->p[1]);

	VectorAdd(org, vright, w->p[2]);
	VectorSubtract(w->p[2], vup, w->p[2]);

	VectorSubtract(org, vright, w->p[3]);
	VectorSubtract(w->p[3], vup, w->p[3]);

	w->ptCount = 4;

	return w;
}

/*
==================
CopyWinding
==================
*/
winding_t *CopyWinding(const winding_t *w)
{
	uint size;
	winding_t *copy;
	copy = AllocWinding(w->ptCount);
	size = (uint)((winding_t *)0)->p[w->ptCount];
	memcpy(copy, w, size);
	return copy;
}

/*
=============
ClipWindingEpsilonInPlace
=============
*/
SideClassification ClipWindingEpsilonInPlace(const winding_t *in, const float normal[3], float dist, float epsilon, winding_t **front, winding_t **back)
{
	double dists[MAX_POINTS_ON_WINDING + 4];
	SideClassification sides[MAX_POINTS_ON_WINDING + 4];
	int counts[4];
	uint i;
	float mid[3];
	iassert(normal);
	iassert(Vec3LengthSq( normal ) > 0);
	iassert(front);
	iassert(back);
	counts[0] = 0;
	counts[1] = 0;
	counts[2] = 0;
	for (i = 0; i < in->ptCount; ++i)
	{
		float dot = DotProduct(in->p[i], normal);
		double delta = dot - dist;
		dists[i] = delta;
		if (delta > epsilon)
			sides[i] = SIDE_FRONT;
		else if (delta < -epsilon)
			sides[i] = SIDE_BACK;
		else
			sides[i] = SIDE_ON;
		++counts[sides[i]];
	}
	sides[i] = sides[0];
	dists[i] = dists[0];
	if (!counts[SIDE_FRONT])
		return counts[SIDE_BACK] ? SIDE_BACK : SIDE_ON;
	if (!counts[SIDE_BACK])
		return SIDE_FRONT;
	int exactAxialPlane = 1, axialPlaneAxis = -1;
	float axialDistance = 0;
	for (uint axis = 0; axis < 3; ++axis)
	{
		if (normal[axis] == 1.0f)
		{
			axialPlaneAxis = axis;
			axialDistance = dist;
		}
		else if (normal[axis] == -1.0f)
		{
			axialPlaneAxis = axis;
			axialDistance = -dist;
		}
		else if (normal[axis] != 0.0f)
		{
			exactAxialPlane = 0;
			break;
		}
	}
	uint maxPts = in->ptCount + 4;
	winding_t *f = AllocWinding(maxPts), *b = AllocWinding(maxPts);
	for (i = 0; i < in->ptCount; ++i)
	{
		const float *p1 = in->p[i];
		if (sides[i] == SIDE_ON)
		{
			VectorCopy(p1, f->p[f->ptCount]);
			++f->ptCount;
			VectorCopy(p1, b->p[b->ptCount]);
			++b->ptCount;
			continue;
		}
		if (sides[i] == SIDE_FRONT)
		{
			VectorCopy(p1, f->p[f->ptCount]);
			++f->ptCount;
		}
		if (sides[i] == SIDE_BACK)
		{
			VectorCopy(p1, b->p[b->ptCount]);
			++b->ptCount;
		}
		if (sides[i + 1] == SIDE_ON || sides[i + 1] == sides[i])
			continue;
		double denominator = dists[i] - dists[i + 1];
		const float *p2 = in->p[(i + 1) % in->ptCount];
		mid[0] = (p2[0] * dists[i] - p1[0] * dists[i + 1]) / denominator;
		mid[1] = (p2[1] * dists[i] - p1[1] * dists[i + 1]) / denominator;
		mid[2] = (p2[2] * dists[i] - p1[2] * dists[i + 1]) / denominator;
		if (exactAxialPlane)
			mid[axialPlaneAxis] = axialDistance;
		VectorCopy(mid, f->p[f->ptCount]);
		++f->ptCount;
		VectorCopy(mid, b->p[b->ptCount]);
		++b->ptCount;
	}
	*front = f;
	*back = b;
	return SIDE_CROSS;
}

/*
=============
ClipWindingEpsilon
=============
*/
SideClassification ClipWindingEpsilon(const winding_t *in, const float normal[3], float dist, float epsilon, winding_t **front, winding_t **back, int keepOn)
{
	SideClassification side = ClipWindingEpsilonInPlace(in, normal, dist, epsilon, front, back);
	if (side == SIDE_BACK)
	{
		*front = 0;
		*back = CopyWinding(in);
	}
	else if (side != SIDE_CROSS)
	{
		*front = CopyWinding(in);
		*back = 0;
	}
	return side;
}

/*
=============
BuildWindingListHull
=============
*/
static winding_t *BuildWindingListHull(const float normal[3], const HullWindingNode *node)
{
	if (!node->next)
		return CopyWinding(node->winding);

	vec3_t points[64];
	unsigned count = 0;
	for (; node; node = node->next)
	{
		const winding_t *wind = node->winding;
		if (count + wind->ptCount > 64)
		{
			winding_t *hull = BuildPlanarPointHull(normal, points, count);
			if (hull->ptCount + wind->ptCount > 64)
				Error("convex hull has too many vertices");
			count = hull->ptCount;
			memcpy(points, hull->p, count * sizeof(vec3_t));
			FreeWinding(hull);
		}
		memcpy(points + count, wind->p, wind->ptCount * sizeof(vec3_t));
		count += wind->ptCount;
	}
	return BuildPlanarPointHull(normal, points, count);
}

/*
=============
ChopWindingInPlace
=============
*/
void ChopWindingInPlace(winding_t **inout, const float normal[3], float dist, float epsilon)
{
	winding_t *in = *inout;
	float dists[MAX_POINTS_ON_WINDING + 4];
	SideClassification sides[MAX_POINTS_ON_WINDING + 4];
	int counts[3];
	uint i;
	counts[0] = counts[1] = counts[2] = 0;
	for (i = 0; i < in->ptCount; ++i)
	{
		float dot = DotProduct(in->p[i], normal);
		dot -= dist;
		dists[i] = dot;
		if (dot > epsilon)
			sides[i] = SIDE_FRONT;
		else if (dot < -epsilon)
			sides[i] = SIDE_BACK;
		else
			sides[i] = SIDE_ON;
		++counts[sides[i]];
	}
	sides[i] = sides[0];
	dists[i] = dists[0];
	if (!counts[SIDE_FRONT])
	{
		FreeWinding(in);
		*inout = 0;
		return;
	}
	if (!counts[SIDE_BACK])
		return;
	winding_t *f = AllocWinding(in->ptCount + 4);
	for (i = 0; i < in->ptCount; ++i)
	{
		const float *p1 = in->p[i];
		if (sides[i] == SIDE_ON)
		{
			VectorCopy(p1, f->p[f->ptCount]);
			++f->ptCount;
			continue;
		}
		if (sides[i] == SIDE_FRONT)
		{
			VectorCopy(p1, f->p[f->ptCount]);
			++f->ptCount;
		}
		if (sides[i + 1] == SIDE_ON || sides[i + 1] == sides[i])
			continue;
		const float *p2 = in->p[(i + 1) % in->ptCount];
		float mid[3];
		for (int axis = 0; axis < 3; ++axis)
		{
			if (normal[axis] == 1.0f)
				mid[axis] = dist;
			else if (normal[axis] == -1.0f)
				mid[axis] = -dist;
			else
				mid[axis] = (p2[axis] * dists[i] - p1[axis] * dists[i + 1]) / (dists[i] - dists[i + 1]);
		}
		VectorCopy(mid, f->p[f->ptCount]);
		++f->ptCount;
	}
	if (f->ptCount > MAX_POINTS_ON_WINDING)
		Error("ClipWinding: MAX_POINTS_ON_WINDING");
	FreeWinding(in);
	*inout = f;
}
