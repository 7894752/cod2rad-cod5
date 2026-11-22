/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef COM_CONVEXHULL_H
#define COM_CONVEXHULL_H

const unsigned int MAX_CONVEX_HULL_POINTS = 64;

unsigned int Com_ConvexHull(
	float points[][2],
	unsigned int pointCount,
	float hull[][2]);

#endif
