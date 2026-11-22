/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef QFILES_H
#define QFILES_H

struct DiskMaterial
{
	char name[64];
	unsigned int surfaceFlags, contentFlags;
};

typedef float vec3_t[3];

struct GfxWorldVertex
{
	vec3_t xyz, normal;
	unsigned int color;
	float texCoord[2], lmapCoord[2];
	vec3_t tangent, binormal;
};

struct GfxLightGridEntry
{
	unsigned short colorsIndex;
	unsigned char primaryLightIndex, needsTrace;
};

struct GfxLightGridColors
{
	unsigned char rgb[56][3];
};

struct DiskLightRegionHull
{
	float midpoint[9], halfSize[9];
	unsigned int axisCount;
};

struct DiskLightRegionAxis
{
	float dir[3], midpoint, halfSize;
};

struct DiskPlane
{
	vec3_t normal;
	float dist;
};

struct dnode_t
{
	int planeIndex, children[2], mins[3], maxs[3];
};

struct DiskBrush
{
	short numSides;
	unsigned short materialIndex;
};

struct DiskBrushSide
{
	union
	{
		unsigned int planeIndex;
		float axialDistance;
	};
	unsigned int material;
};

struct DiskModel
{
	float mins[3], maxs[3];
	unsigned short firstTriSoup[2], triSoupCount[2];
	unsigned int firstSurface, numSurfaces, firstBrush, numBrushes;
};

struct DiskTriangleSoup
{
	unsigned short materialIndex;
	unsigned char lightmapIndex, reflectionProbeIndex, primaryLightIndex, unused0, flags, unused1;
	unsigned char castsShadow, unused2[3];
	unsigned int firstVertexLayerData, firstVertex;
	unsigned short vertexCount, indexCount;
	unsigned int firstIndex;
};

struct DiskLeaf
{
	unsigned int cluster, firstCollAabbIndex, collAabbCount, firstLeafBrush, leafBrushCount, cellIndex;
};

#endif
