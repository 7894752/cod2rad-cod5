/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#ifndef OLDGRID_H
#define OLDGRID_H
#include <list>
#include <vector>
struct LightIndex
{
	unsigned int index;
};
struct GridLightInfo
{
	unsigned int light;
};
struct GridPoint
{
	float scalarState[8];
	std::list<LightIndex> lightIndices;
};
struct CellData
{
	float scalarState[23];
	std::vector<LightIndex> lightIndices;
};

#endif
