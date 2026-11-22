/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef BSP_LOCAL_H
#define BSP_LOCAL_H
#include <windows.h>
#include "cmdlib.h"
#include <stddef.h>
#include "lightgrid_types.h"
#include "qfiles.h"
#include "q_shared.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
typedef unsigned char byte;
typedef unsigned int uint;
enum LumpType
{
	LUMP_MATERIALS = 0,
	LUMP_LIGHTBYTES = 1,
	LUMP_LIGHTGRIDENTRIES = 2,
	LUMP_LIGHTGRIDCOLORS = 3,
	LUMP_PLANES = 4,
	LUMP_BRUSHSIDES = 5,
	LUMP_BRUSHSIDEEDGECOUNTS = 6,
	LUMP_BRUSHEDGES = 7,
	LUMP_BRUSHES = 8,
	LUMP_TRIANGLES = 9,
	LUMP_DRAWVERTS = 10,
	LUMP_DRAWINDICES = 11,
	LUMP_CULLGROUPS = 12,
	LUMP_CULLGROUPINDICES = 13,
	LUMP_OBSOLETE_1 = 14,
	LUMP_OBSOLETE_2 = 15,
	LUMP_OBSOLETE_3 = 16,
	LUMP_OBSOLETE_4 = 17,
	LUMP_OBSOLETE_5 = 18,
	LUMP_PORTALVERTS = 19,
	LUMP_OBSOLETE_6 = 20,
	LUMP_UINDS = 21,
	LUMP_BRUSHVERTSCOUNTS = 22,
	LUMP_BRUSHVERTS = 23,
	LUMP_AABBTREES = 24,
	LUMP_CELLS = 25,
	LUMP_PORTALS = 26,
	LUMP_NODES = 27,
	LUMP_LEAFS = 28,
	LUMP_LEAFBRUSHES = 29,
	LUMP_LEAFSURFACES = 30,
	LUMP_COLLISIONVERTS = 31,
	LUMP_COLLISIONTRIS = 32,
	LUMP_COLLISIONEDGEWALKABLE = 33,
	LUMP_COLLISIONBORDERS = 34,
	LUMP_COLLISIONPARTITIONS = 35,
	LUMP_COLLISIONAABBS = 36,
	LUMP_MODELS = 37,
	LUMP_VISIBILITY = 38,
	LUMP_ENTITIES = 39,
	LUMP_PATHCONNECTIONS = 40,
	LUMP_REFLECTION_PROBES = 41,
	LUMP_VERTEX_LAYER_DATA = 42,
	LUMP_PRIMARY_LIGHTS = 43,
	LUMP_LIGHTGRIDHEADER = 44,
	LUMP_LIGHTGRIDROWS = 45,
	LUMP_OBSOLETE_10 = 46,
	LUMP_UNLAYERED_TRIANGLES = 47,
	LUMP_UNLAYERED_DRAWVERTS = 48,
	LUMP_UNLAYERED_DRAWINDICES = 49,
	LUMP_UNLAYERED_CULLGROUPS = 50,
	LUMP_UNLAYERED_AABBTREES = 51,
	LUMP_WATERHEADER = 52,
	LUMP_WATERCELLS = 53,
	LUMP_WATERCELLDATA = 54,
	LUMP_BURNABLEHEADER = 55,
	LUMP_BURNABLECELLS = 56,
	LUMP_BURNABLECELLDATA = 57,
	LUMP_SIMPLELIGHTMAPBYTES = 58,
	LUMP_LODCHAINS = 59,
	LUMP_LODINFOS = 60,
	LUMP_LODSURFACES = 61,
	LUMP_LIGHTREGIONS = 62,
	LUMP_LIGHTREGION_HULLS = 63,
	LUMP_LIGHTREGION_AXES = 64,
	LUMP_WIILIGHTGRID = 65,
	LUMP_LIGHTGRID2D_LIGHTS = 66,
	LUMP_LIGHTGRID2D_INDICES = 67,
	LUMP_LIGHTGRID2D_POINTS = 68,
	LUMP_LIGHTGRID2D_CELLS = 69,
	LUMP_LIGHT_CORONAS = 70
};
struct BspLump
{
	LumpType type;
	uint length;
};
#define BSP_VERSION 31
#define BSP_CHUNK_LIMIT 100

struct BspHeader
{
	uint ident, version, chunkCount;
	BspLump chunks[BSP_CHUNK_LIMIT];
};
struct BspLegacyLump
{
	uint length, offset;
};
struct BspLegacyHeader
{
	uint ident, version;
	BspLegacyLump lumps[47];
};
struct DiskLeaf14
{
	uint cluster, unused0, firstCollAabbIndex, collAabbCount, firstLeafBrush, leafBrushCount, cellIndex, unused1, unused2;
};
struct DiskGfxCell
{
	float mins[3], maxs[3];
	unsigned short firstPortal, reflectionProbe;
	uint portalCount, firstAabbTree, aabbTreeCount, firstCullGroup;
	byte useCellLightBits, lightBits[64], padding[3];
};
struct DiskGfxCell14
{
	float mins[3], maxs[3];
	unsigned short firstPortal, padding;
	uint portalCount, firstAabbTree, aabbTreeCount, firstCullGroup, unused[2];
};
struct DiskGfxCell21
{
	float mins[3], maxs[3];
	unsigned short firstPortal, reflectionProbe;
	uint portalCount, firstAabbTree, aabbTreeCount, firstCullGroup;
};
struct DiskTriangleSoup8
{
	unsigned short materialIndex;
	byte lightmapIndex, reflectionProbeIndex;
	uint firstVertex;
	unsigned short vertexCount, indexCount;
	uint firstIndex;
};
struct DiskTriangleSoup12
{
	unsigned short materialIndex;
	byte lightmapIndex, reflectionProbeIndex;
	uint firstVertexLayerData, firstVertex;
	unsigned short vertexCount, indexCount;
	uint firstIndex;
};
struct DiskPrimaryLight_Version16
{
	byte unused[3], type;
	float color[3], dir[3], origin[3], radius, cosHalfFovOuter, cosHalfFovInner;
	uint exponent;
	char defName[40];
};
struct DiskReflectionProbe
{
	float origin[3];
	char name[64];
	byte pixels[131064];
};
struct DiskReflectionProbe11
{
	float origin[3];
	byte pixels[131064];
};
extern char *LumpType_strings[67];

extern "C" DiskMaterial dshaders[1224];
extern "C" int numShaders;
extern "C" byte lightBytes[97517568];
extern "C" int numLightBytes;
extern "C" GfxLightGridEntry lightGridEntries[1048576];
extern "C" int lightGridEntryCount;
extern "C" GfxLightGridColors lightGridColors[65535];
extern "C" int lightGridColorCount;
extern "C" DiskPlane dplanes[65536];
extern "C" int numplanes;
extern "C" DiskBrushSide dbrushsides[655360];
extern "C" int numbrushsides;
extern "C" byte dbrushsideEdgeCounts[655360];
extern "C" byte dbrushedges[2097152];
extern "C" int numbrushedges;
extern "C" DiskBrush dbrushes[32768];
extern "C" int numbrushes;
extern "C" DiskTriangleSoup diskTriSoups[2][32768];
extern "C" int diskTriSoupCount[2];
extern "C" GfxWorldVertex diskGfxVertices[2][589824];
extern "C" unsigned short drawIndexes[2][1179648];
extern "C" int drawIndexCount[2];
extern "C" byte cullGroups[2][65536];
extern "C" int numCullGroups;
extern "C" byte cullGroupIndexes[16384];
extern "C" int numCullGroupIndexes;
extern "C" byte dportalVerts[196608];
extern "C" int numPortalVerts;
extern "C" byte duinds[393216];
extern "C" int numuinds;
extern "C" byte dbrushvertsCounts[655360];
extern "C" byte dbrushverts[3145728];
extern "C" int numbrushverts;
extern "C" byte diskAabbTrees[2][393216];
extern "C" int diskAabbTreeCount[2];
extern "C" DiskGfxCell dcells[1024];
extern "C" int numCells;
extern "C" byte dportals[32768];
extern "C" int numPortals;
extern "C" dnode_t dnodes[32768];
extern "C" int numnodes;
extern "C" DiskLeaf dleafs[32768];
extern "C" int diskVertCount[2];
extern "C" int numleafs;
extern "C" unsigned int dleafbrushes[262144];
extern "C" int numleafbrushes;
extern "C" byte dleafsurfaces[524288];
extern "C" int numleafsurfaces;
extern "C" byte collisionVerts[786432];
extern "C" int collisionVertCount;
extern "C" byte collisionTris[786432];
extern "C" int collisionTriCount;
extern "C" byte collisionTriEdgeIsWalkable[49152];
extern "C" byte collisionBorders[917504];
extern "C" int collisionBorderCount;
extern "C" byte collisionParts[2621440];
extern "C" int collisionPartCount;
extern "C" byte collisionAabbs[8388608];
extern "C" int collisionAabbCount;
extern "C" DiskModel diskBrushModels[16383];
extern "C" int diskBrushModelCount;
extern "C" byte visBytes[2097152];
extern "C" int numVisBytes;
extern "C" char dentdata[16777216];
extern "C" int entdatasize;
extern byte dpaths[2097152];
extern int pathSize;
extern "C" DiskReflectionProbe reflectionProbes[255];
extern "C" uint numReflectionProbes;
extern "C" byte diskVertLayerData[2097152];
extern "C" int diskVertLayerDataUsed;
extern "C" DiskPrimaryLight primaryLights[255];
extern "C" int primaryLightCount;
extern "C" LightGridHeader lightGridHeader;
extern "C" byte lightGridRowData[262144];
extern "C" int lightGridRowDataUsed;
struct WaterCellBoundsState
{
	int minimum[2], maximum[2];
	unsigned short index;
};
extern "C" WaterCellBoundsState waterHeader;
extern "C" int burnableHeader[4];
struct BurnableCell
{
	unsigned char scalarPrefix[8];
	unsigned char initialized;
	unsigned char scalarSuffix[7];
	/*
 =============
 BurnableCell
 =============
 */
	BurnableCell() : initialized(0)
	{
	}
};

extern "C" BurnableCell burnableCells[1024][1024];
extern "C" int numBurnableCells;
extern "C" byte simpleLightmapBytes[25165824];
extern "C" int numSimpleLightmapBytes;
extern "C" byte lightRegions[255];
extern "C" int lightRegionCount;
extern "C" DiskLightRegionHull lightRegionHulls[2040];
extern "C" int lightRegionHullCount;
extern "C" DiskLightRegionAxis lightRegionAxes[16320];
extern "C" int lightRegionAxisCount;
extern "C" byte lightGrid2dLights[8160];
extern "C" int numLightGrid2dLights;
extern "C" byte lightGrid2dIndices[8388608];
extern "C" int numLightGrid2dIndices;
extern "C" byte lightGrid2dPoints[25165824];
extern "C" int numLightGrid2dPoints;
extern "C" byte lightGrid2dCells[57344];
extern "C" int numLightGrid2dCells;
extern "C" byte lightCoronas[32000];
extern "C" int numLightCoronas;
extern "C" byte *waterCells;
extern "C" uint numWaterCells;
extern "C" byte *burnableCellData;
extern "C" uint burnableCellDataCount;
extern "C" byte *diskLodChains;
extern "C" uint numLodChains;
extern "C" byte *diskLodInfos;
extern "C" uint numLodInfos;
extern "C" byte *diskLodSurfaces;
extern "C" uint numLodSurfaces;

struct epair_t
{
	epair_t *next;
	char *key, *value;
};
struct entity_t
{
	float origin[3];
	byte geometry[28];
	epair_t *epairs;
	byte tail[8];
};
extern "C" epair_t *EPairList_SetKeyValue(epair_t *list, const char *key, const char *value);
extern "C" void SetKeyValue(entity_t *entity, const char *key, const char *value);
extern "C" int num_entities;
extern "C" entity_t entities[65536];
extern char bspFileExtension[11], prtFileExtension[11], polyFileExtension[11];
extern "C" void SetFileExtensionRoot(const char *root);
extern "C" const char *GetBspFileExtension();
extern "C" const char *GetPolyFileExtension();

extern "C" void LoadBspFile(const char *filename);
extern "C" void WriteBspFile(const char *filename);
extern "C" void ParseEntities();
extern "C" void UnparseEntities(void);

#endif
