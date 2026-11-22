/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef PHYS_GEOMETRY_TYPES_H
#define PHYS_GEOMETRY_TYPES_H

struct adjacencyWinding_t
{
	int numsides;
	int sides[12];
};

struct SimplePlaneIntersection
{
	float xyz[3];
	int planeIndex[3];
};

#endif
