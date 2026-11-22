/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "com_convexhull.h"
#include "assertive.h"
#include "com_vector.h"
#include <math.h>
#include <string.h>
#include "model_headers/com_math.h"

#define EQUAL_EPSILON 0.001f

/*
=============
Vec2Negate
=============
*/
void Vec2Negate(const float *from, float *to)
{
	to[0] = -from[0];
	to[1] = -from[1];
}

namespace
{
enum ConvexHullConstants
{
	CONVEX_HULL_INITIAL_POINT_COUNT = 2
};

/*
=============
Com_SwapHullPoints
=============
*/
static void Com_SwapHullPoints(
	unsigned int *pointOrder,
	unsigned int pointIndex0,
	unsigned int pointIndex1)
{
	const unsigned int swapCache = pointOrder[pointIndex0];
	pointOrder[pointIndex0] = pointOrder[pointIndex1];
	pointOrder[pointIndex1] = swapCache;
}

/*
=============
Com_AddPointToHull
=============
*/
static unsigned int Com_AddPointToHull(
	unsigned int pointIndex,
	unsigned int newIndex,
	unsigned int *hullOrder,
	unsigned int hullPointCount)
{
	memmove(
	    &hullOrder[newIndex + 1],
	    &hullOrder[newIndex],
	    sizeof(hullOrder[0]) * (hullPointCount - newIndex));
	hullOrder[newIndex] = pointIndex;
	return hullPointCount + 1;
}
} // namespace

/*
=============
Com_InitialHull
=============
*/
static void Com_InitialHull(
	const float (*points)[MAX_CONVEX_HULL_POINTS][2],
	unsigned int *pointOrder,
	unsigned int pointCount,
	unsigned int *hullOrder)
{
	unsigned int maxIndex;
	unsigned int pointIndex;
	unsigned int minIndex;

	minIndex = 0;
	maxIndex = 0;
	pointOrder[0] = 0;

	for (pointIndex = 1; pointIndex < pointCount; ++pointIndex)
	{
		pointOrder[pointIndex] = pointIndex;
		if ((*points)[maxIndex][1] <= (*points)[pointIndex][1])
		{
			maxIndex = pointIndex;
		}
		else if ((*points)[minIndex][1] > (*points)[pointIndex][1])
		{
			minIndex = pointIndex;
		}
	}

	hullOrder[0] = minIndex;
	hullOrder[1] = maxIndex;
	if (minIndex > maxIndex)
	{
		Com_SwapHullPoints(pointOrder, minIndex, pointCount - 1);
		Com_SwapHullPoints(pointOrder, maxIndex, pointCount - 2);
	}
	else
	{
		Com_SwapHullPoints(pointOrder, maxIndex, pointCount - 1);
		Com_SwapHullPoints(pointOrder, minIndex, pointCount - 2);
	}
}

/*
=============
Com_RecursivelyGrowHull
=============
*/
static unsigned int Com_RecursivelyGrowHull(
	const float points[][2],
	unsigned int pointOrder[],
	unsigned int pointCount,
	unsigned int firstIndex,
	unsigned int secondIndex,
	unsigned int hullOrder[],
	unsigned int hullPointCount)
{
	const float *point;
	const float *firstPoint;
	float edgeEquation[3];
	float distance;
	int topIndex;
	int bottomIndex;
	int frontIndex;
	float frontDistance;

	edgeEquation[0] =
	    points[hullOrder[firstIndex]][1] -
	    points[hullOrder[secondIndex]][1];
	edgeEquation[1] =
	    points[hullOrder[secondIndex]][0] -
	    points[hullOrder[firstIndex]][0];
	Vec2Normalize(edgeEquation);
	firstPoint = points[hullOrder[firstIndex]];
	edgeEquation[2] = Vec2Dot(edgeEquation, firstPoint);

	bottomIndex = 0;
	topIndex = (int)pointCount - 1;
	frontIndex = -1;
	frontDistance = EQUAL_EPSILON;

	while (bottomIndex <= topIndex)
	{
		while (true)
		{
			point = points[pointOrder[bottomIndex]];
			distance = Vec2Dot(edgeEquation, point) - edgeEquation[2];
			if (distance <= 0.0f)
			{
				while (true)
				{
					point = points[pointOrder[topIndex]];
					distance = Vec2Dot(edgeEquation, point) - edgeEquation[2];
					if (distance > 0.0f)
					{
						if (distance > frontDistance)
						{
							frontDistance = distance;
							frontIndex = bottomIndex;
						}
						Com_SwapHullPoints(pointOrder, bottomIndex++, topIndex--);
						break;
					}
					if (bottomIndex > --topIndex)
						break;
				}
				break;
			}
			if (distance > frontDistance)
			{
				frontDistance = distance;
				frontIndex = bottomIndex;
			}
			if (++bottomIndex > topIndex)
				break;
		}
	}

	if (frontIndex < 0)
		return hullPointCount;

	Com_SwapHullPoints(pointOrder, frontIndex, topIndex);
	hullPointCount = Com_AddPointToHull(
	    pointOrder[topIndex], firstIndex + 1, hullOrder, hullPointCount);
	if (!topIndex)
		return hullPointCount;
	if (secondIndex)
		secondIndex = firstIndex + 2;

	hullPointCount = Com_RecursivelyGrowHull(
	    points, pointOrder, topIndex, firstIndex + 1, secondIndex,
	    hullOrder, hullPointCount);
	hullPointCount = Com_RecursivelyGrowHull(
	    points, pointOrder, topIndex, firstIndex, firstIndex + 1,
	    hullOrder, hullPointCount);
	return hullPointCount;
}

/*
=============
Com_GrowInitialHull
=============
*/
static unsigned int Com_GrowInitialHull(
	const float (*points)[MAX_CONVEX_HULL_POINTS][2],
	unsigned int *pointOrder,
	unsigned int pointCount,
	unsigned int *hullOrder)
{
	float edgeEquation[3];
	edgeEquation[0] =
	    (*points)[hullOrder[1]][1] - (*points)[hullOrder[0]][1];
	edgeEquation[1] =
	    (*points)[hullOrder[0]][0] - (*points)[hullOrder[1]][0];
	Vec2Normalize(edgeEquation);
	edgeEquation[2] = Vec2Dot(edgeEquation, (*points)[hullOrder[0]]);

	int bottomIndex = 0;
	int topIndex = (int)pointCount - 1;
	float frontDistance = EQUAL_EPSILON;
	int frontIndex = -1;
	float backDistance = -EQUAL_EPSILON;
	int backIndex = -1;

	while (bottomIndex <= topIndex)
	{
		float distance;
		while (true)
		{
			const float *point = (*points)[pointOrder[bottomIndex]];
			distance = Vec2Dot(edgeEquation, point) - edgeEquation[2];
			if (distance < 0.0f)
			{
				if (distance < backDistance)
				{
					backDistance = distance;
					backIndex = bottomIndex;
				}
				while (true)
				{
					const float *point = (*points)[pointOrder[topIndex]];
					distance = Vec2Dot(edgeEquation, point) - edgeEquation[2];
					if (distance > 0.0f)
					{
						if (distance > frontDistance)
						{
							frontDistance = distance;
							frontIndex = bottomIndex;
						}
						Com_SwapHullPoints(pointOrder, bottomIndex, topIndex);
						if (backIndex == bottomIndex)
							backIndex = topIndex;
						++bottomIndex;
						--topIndex;
						break;
					}
					if (distance < backDistance)
					{
						backDistance = distance;
						backIndex = topIndex;
					}
					if (bottomIndex > --topIndex)
						break;
				}
				break;
			}
			if (distance > frontDistance)
			{
				frontDistance = distance;
				frontIndex = bottomIndex;
			}
			if (++bottomIndex > topIndex)
				break;
		}
	}

	if (frontIndex < 0 && backIndex < 0)
		return 0;

	unsigned int hullPointCount = CONVEX_HULL_INITIAL_POINT_COUNT;
	if (frontIndex >= 0)
	{
		Com_SwapHullPoints(pointOrder, frontIndex, topIndex);
		hullPointCount = Com_AddPointToHull(
		    pointOrder[topIndex],
		    CONVEX_HULL_INITIAL_POINT_COUNT,
		    hullOrder,
		    hullPointCount);
		if (topIndex > 0)
		{
			hullPointCount = Com_RecursivelyGrowHull(
			    *points, pointOrder, topIndex, 2, 0, hullOrder, hullPointCount);
			hullPointCount = Com_RecursivelyGrowHull(
			    *points, pointOrder, topIndex, 1, 2, hullOrder, hullPointCount);
		}
	}

	if (backIndex >= 0)
	{
		Com_SwapHullPoints(pointOrder, backIndex, bottomIndex);
		hullPointCount = Com_AddPointToHull(
		    pointOrder[bottomIndex], 1, hullOrder, hullPointCount);
		if (pointCount - (bottomIndex + 1))
		{
			hullPointCount = Com_RecursivelyGrowHull(
			    *points,
			    &pointOrder[bottomIndex + 1],
			    pointCount - (bottomIndex + 1),
			    1,
			    2,
			    hullOrder,
			    hullPointCount);
			hullPointCount = Com_RecursivelyGrowHull(
			    *points,
			    &pointOrder[bottomIndex + 1],
			    pointCount - (bottomIndex + 1),
			    0,
			    1,
			    hullOrder,
			    hullPointCount);
		}
	}
	return hullPointCount;
}

/*
=============
Com_TranslatePoints
=============
*/
static void Com_TranslatePoints(
	float (*points)[MAX_CONVEX_HULL_POINTS][2],
	unsigned int pointCount,
	const float offset[2])
{
	for (unsigned int pointIndex = 0; pointIndex < pointCount; ++pointIndex)
	{
		(*points)[pointIndex][0] += offset[0];
		(*points)[pointIndex][1] += offset[1];
	}
}

/*
=============
Com_ConvexHull
=============
*/
unsigned int Com_ConvexHull(
	float points[][2],
	unsigned int pointCount,
	float hull[][2])
{
	float *hullPoint;
	float *sourcePoint;
	unsigned int hullOrder[MAX_CONVEX_HULL_POINTS];
	float offset[2];
	unsigned int pointOrder[MAX_CONVEX_HULL_POINTS];
	unsigned int hullPointIndex;
	unsigned int hullPointCount;

	float (*allPoints)[MAX_CONVEX_HULL_POINTS][2] =
	    (float (*)[MAX_CONVEX_HULL_POINTS][2])points;
	float (*allHullPoints)[MAX_CONVEX_HULL_POINTS][2] =
	    (float (*)[MAX_CONVEX_HULL_POINTS][2])hull;

	offset[0] = -(*allPoints)[0][0];
	offset[1] = -(*allPoints)[0][1];
	Com_TranslatePoints(allPoints, pointCount, offset);
	Com_InitialHull(allPoints, pointOrder, pointCount, hullOrder);
	hullPointCount = Com_GrowInitialHull(
	    allPoints,
	    pointOrder,
	    pointCount - CONVEX_HULL_INITIAL_POINT_COUNT,
	    hullOrder);

	for (unsigned int hullPointIndex = 0;
	     hullPointIndex < hullPointCount;
	     ++hullPointIndex)
	{
		hullPoint = (*allHullPoints)[hullPointIndex];
		sourcePoint = (*allPoints)[hullOrder[hullPointIndex]];
		hullPoint[0] = sourcePoint[0] - offset[0];
		hullPoint[1] = sourcePoint[1] - offset[1];
	}

	return hullPointCount;
}
