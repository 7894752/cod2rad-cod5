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

#include <windows.h>
#include "cmdlib.h"
#include "bsp_local.h"
#include "universal/assertive.h"
#include <limits.h>

#define MAX_MAP_NODES (32 * 1024)

#define MAX_MAP_BRUSHSIDES (655360)
#define MAX_MAP_LEAFS (32768)
#define MAX_MAP_CELLS (1024)
#define MAX_MAP_VISIBILITY (2097152)
#define MAX_MAP_CULLGROUPS (65536)
#define MAX_MAP_DRAW_VERTS (589824)
#define MAX_MAP_BRUSHES (32768)
#define MAX_MAP_LEAFSURFACES (524288)
enum
{
	BSP_IDENT = ('P' << 24) + ('S' << 16) + ('B' << 8) + 'I',
	MAX_MAP_ENTITIES = 65536,
	MAX_MAP_MATERIALS = 1224,
	MAX_MAP_LIGHTBYTES = 97517568,
	MAX_MAP_LEAFBRUSHES = 262144,
	MAX_MAP_TRIANGLE_SURFS = 32768,
	MAX_MAP_DRAW_INDICES = 1179648,
	MAX_MAP_AABB_TREES = 393216,
	MAX_MAP_LIGHTGRID_COLORS = 65535,
	MAX_MAP_LIGHTGRID_POINTS = 1048576,
	MAX_MAP_LIGHTGRID_ENTRIES = MAX_MAP_LIGHTGRID_POINTS,
	MAX_MAP_PLANES = 65536,
	MAX_MAP_BRUSHEDGES = 2097152,
	MAX_MAP_COLLISIONVERTS = 786432,
	MAX_MAP_COLLISIONTRIS = 786432,
	MAX_MAP_COLLISIONBORDERS = 917504,
	MAX_MAP_COLLISIONPARTITIONS = 2621440,
	MAX_MAP_COLLISIONAABBS = 8388608,
	MAX_MAP_MODELS = 16383,
	MAX_MAP_PATHCONNECTIONS = 2097152,
	MAX_MAP_PRIMARY_LIGHTS = 255,
	MAX_MAP_ENTSTRING = 16777216,
	MAX_MAP_SIMPLELIGHTMAPBYTES = 25165824,
	MAX_MAP_CULLGROUPINDICES = 16384,
	MAX_MAP_PORTALVERTS = 196608,
	MAX_MAP_UINDS = 393216,
	MAX_MAP_BRUSHVERTS = 3145728,
	MAX_MAP_PORTALS = 32768,
	MAX_MAP_REFLECTION_PROBES = 255,
	MAX_MAP_VERTEX_LAYER_DATA = 2097152,
	MAX_MAP_LIGHTGRID_ROWDATA = 262144,
	MAX_MAP_LIGHTREGIONS = 255,
	MAX_MAP_LIGHTREGION_AXES = 16320,
	MAX_MAP_LIGHTGRID2D_LIGHTS = 8160,
	MAX_MAP_LIGHTGRID2D_INDICES = 8388608,
	MAX_MAP_LIGHTGRID2D_POINTS = 25165824,
	MAX_MAP_LIGHTGRID2D_CELLS = 57344,
	MAX_MAP_LIGHT_CORONAS = 32000,
	MAX_HULLS_PER_LIGHT = 8,
};

char bspFileExtension[11];
char prtFileExtension[11];
char polyFileExtension[11];

#define BSP_EXTENSION_SUFFIX		"bsp"
#define PORTAL_EXTENSION_SUFFIX		"prt"
#define POLYFILE_EXTENSION_SUFFIX	"poly"

byte dpaths[MAX_MAP_PATHCONNECTIONS];

extern "C"
{
	GfxLightGridEntry lightGridEntries[MAX_MAP_LIGHTGRID_ENTRIES];
	int lightGridEntryCount;
	int num_entities;
	entity_t entities[MAX_MAP_ENTITIES];
	DiskPrimaryLight primaryLights[MAX_MAP_PRIMARY_LIGHTS];
	int primaryLightCount;

	DiskMaterial dshaders[MAX_MAP_MATERIALS];
	int numShaders;
	byte lightBytes[MAX_MAP_LIGHTBYTES];
	int numLightBytes;
	GfxWorldVertex diskGfxVertices[2][MAX_MAP_DRAW_VERTS];
	int diskVertCount[2];
	int numCullGroups;
	unsigned int dleafbrushes[MAX_MAP_LEAFBRUSHES];
	char dentdata[MAX_MAP_ENTSTRING];
	int entdatasize;
	byte simpleLightmapBytes[MAX_MAP_SIMPLELIGHTMAPBYTES];
	int numSimpleLightmapBytes;
	LightGridHeader lightGridHeader;
	WaterCellBoundsState waterHeader;
	byte *waterCells;
	uint numWaterCells;
	int burnableHeader[4];
	byte *burnableCellData = 0;
	uint burnableCellDataCount;
	int numBurnableCells;
	int collisionTriCount;

	DiskTriangleSoup diskTriSoups[2][MAX_MAP_TRIANGLE_SURFS];
	int diskTriSoupCount[2];
	unsigned short drawIndexes[2][MAX_MAP_DRAW_INDICES];
	int drawIndexCount[2];
	byte cullGroups[2][MAX_MAP_CULLGROUPS];
	byte diskAabbTrees[2][MAX_MAP_AABB_TREES];
	int diskAabbTreeCount[2];

	GfxLightGridColors lightGridColors[MAX_MAP_LIGHTGRID_COLORS];
	DiskPlane dplanes[MAX_MAP_PLANES];
	DiskBrushSide dbrushsides[MAX_MAP_BRUSHSIDES];
	byte dbrushsideEdgeCounts[MAX_MAP_BRUSHSIDES];
	byte dbrushedges[MAX_MAP_BRUSHEDGES];
	DiskBrush dbrushes[MAX_MAP_BRUSHES];
	byte cullGroupIndexes[MAX_MAP_CULLGROUPINDICES];
	byte dportalVerts[MAX_MAP_PORTALVERTS];
	byte duinds[MAX_MAP_UINDS];
	byte dbrushvertsCounts[MAX_MAP_BRUSHSIDES];
	byte dbrushverts[MAX_MAP_BRUSHVERTS];
	DiskGfxCell dcells[MAX_MAP_CELLS];
	byte dportals[MAX_MAP_PORTALS];
	dnode_t dnodes[MAX_MAP_NODES];
	DiskLeaf dleafs[MAX_MAP_LEAFS];
	byte dleafsurfaces[MAX_MAP_LEAFSURFACES];
	byte collisionVerts[MAX_MAP_COLLISIONVERTS];
	byte collisionTris[MAX_MAP_COLLISIONTRIS];
	byte collisionTriEdgeIsWalkable[49152];
	byte collisionBorders[MAX_MAP_COLLISIONBORDERS];
	byte collisionParts[MAX_MAP_COLLISIONPARTITIONS];
	byte collisionAabbs[MAX_MAP_COLLISIONAABBS];
	DiskModel diskBrushModels[MAX_MAP_MODELS];
	byte visBytes[MAX_MAP_VISIBILITY];
	DiskReflectionProbe reflectionProbes[MAX_MAP_REFLECTION_PROBES];
	byte diskVertLayerData[MAX_MAP_VERTEX_LAYER_DATA];
	byte lightGridRowData[MAX_MAP_LIGHTGRID_ROWDATA];
	byte lightRegions[MAX_MAP_LIGHTREGIONS];
	DiskLightRegionHull lightRegionHulls[MAX_MAP_LIGHTREGIONS * MAX_HULLS_PER_LIGHT];
	DiskLightRegionAxis lightRegionAxes[MAX_MAP_LIGHTREGION_AXES];
	byte lightGrid2dLights[MAX_MAP_LIGHTGRID2D_LIGHTS];
	byte lightGrid2dIndices[MAX_MAP_LIGHTGRID2D_INDICES];
	byte lightGrid2dPoints[MAX_MAP_LIGHTGRID2D_POINTS];
	byte lightGrid2dCells[MAX_MAP_LIGHTGRID2D_CELLS];
	int lightGridColorCount;
	int numplanes;
	int numbrushsides;
	int numbrushedges;
	int numbrushes;
	int numCullGroupIndexes;
	int numPortalVerts;
	int numuinds;
	int numbrushverts;
	int numCells;
	int numPortals;
	int numnodes;
	int numleafs;
	int numleafbrushes;
	int numleafsurfaces;
	int collisionVertCount;
	int collisionBorderCount;
	int collisionPartCount;
	int collisionAabbCount;
	int diskBrushModelCount;
	int numVisBytes;
	uint numReflectionProbes;
	int diskVertLayerDataUsed;
	int lightGridRowDataUsed;
	int lightRegionCount;
	int lightRegionHullCount;
	int lightRegionAxisCount;
	int numLightGrid2dLights;
	int numLightGrid2dIndices;
	int numLightGrid2dPoints;
	int numLightGrid2dCells;

	byte lightCoronas[MAX_MAP_LIGHT_CORONAS];
	int numLightCoronas;

	byte *diskLodChains;
	uint numLodChains;
	byte *diskLodInfos;
	uint numLodInfos;
	byte *diskLodSurfaces;
	uint numLodSurfaces;
}
int pathSize = 0;

extern "C"
{
	BurnableCell burnableCells[1024][1024];
}

inline void AddLump(
	BspHeader *header, const void **dataPointers, LumpType type, const void *data,
	uint length, uint capacity);
void StripTrailing(char *e);
extern "C" void InitWaterCells();
static const void *ValidateLumpData(
	const BspHeader *header, LumpType type, uint length, uint offset, uint elemSize,
	uint capacity, uint *count);
static const void *GetLumpData(
	const BspHeader *header, LumpType type, uint elemSize, uint capacity, uint *count);
static uint CopyTrianglesLump_Version12(
	const BspHeader *header, LumpType type, DiskTriangleSoup *out, uint elemSize, uint capacity);
static uint CopyTrianglesLump_Version8(
	const BspHeader *header, LumpType type, DiskTriangleSoup *out, uint elemSize, uint capacity);
static uint CopyLeafsLump_Version14(
	const BspHeader *header, LumpType type, DiskLeaf *dest, uint elemSize, uint capacity);
static void CopyLumpReflectionProbes_Version11(const BspHeader *header);
static void SanitizeLayeredMaterialNames();
static uint ConvertPrimaryLightsFromVersion14(
	DiskPrimaryLight_Version16 lights[], uint count);
static uint CopyPrimaryLightsLump_Version16(
	const BspHeader *header, LumpType type, DiskPrimaryLight *out, uint elemSize, uint capacity);
static void AddLumpSane(
	BspHeader *header, const void *dataPointers[], LumpType type, const void *data,
	uint length, uint capacity);
static void AssertTrisValid(const DiskTriangleSoup *triSoups, uint triSoupCount, uint diskVertCount, unsigned short *diskIndices, int diskIndexCount);
static uint CopyCellsLump_Version21(
	const BspHeader *header, LumpType type, DiskGfxCell *dest, uint elemSize, uint capacity);
static uint CopyCellsLump_Version14(
	const BspHeader *header, LumpType type, DiskGfxCell *dest, uint elemSize, uint capacity);
static uint CopyLump(
	const BspHeader *header, LumpType type, void *dest, uint elemSize, uint capacity);
static void LoadLodChains(const BspHeader *header);
static void LoadLodInfos(const BspHeader *header);
static void LoadLodSurfaces(const BspHeader *header);
static int BspIntervalItemCount();
static int BspAlignedPackedCount();
void InitBurnableCells();
static int BspIntervalEncodedLength();
bool LoadBspFileHeader(const char *filename, BspHeader **buffer);

/*
=============
InitWaterCells
=============
*/
extern "C" void InitWaterCells()
{
	numWaterCells = 0;
	waterCells = (byte *)realloc(waterCells, 0);
	waterHeader.minimum[0] = INT_MAX;
	waterHeader.minimum[1] = INT_MAX;
	waterHeader.maximum[0] = INT_MIN;
	waterHeader.maximum[1] = INT_MIN;
	waterHeader.index = 0xffff;
}

/*
=============
InitBurnableCells
=============
*/
void InitBurnableCells()
{
	numBurnableCells = 0;
	burnableCellDataCount = 0;
	burnableCellData = (byte *)realloc(burnableCellData, 0);
	burnableHeader[0] = INT_MAX;
	burnableHeader[1] = INT_MAX;
	burnableHeader[2] = INT_MIN;
	burnableHeader[3] = INT_MIN;
}

/*
=============
BspAlignedPackedCount
=============
*/
static int BspAlignedPackedCount()
{
	return (((collisionTriCount * 3 + 7) >> 3) + 3) & ~3;
}

/*
=============
ValidateLumpData
=============
*/
static const void *ValidateLumpData(
	const BspHeader *header, LumpType type, uint length, uint offset, uint elemSize,
	uint capacity, uint *count)
{
	uint n = length / elemSize;
	if (length % elemSize)
		Error("LoadBspFile: lump %i has odd size (length=%d elemSize=%d)", type, length, elemSize);
	if (length > capacity)
		Error("LoadBspFile: buffer for lump %i is too small (%i < %i)", type, capacity, length);
	*count = n;
	return (const byte *)header + offset;
}

/*
=============
GetLumpData
=============
*/
static const void *GetLumpData(
	const BspHeader *header, LumpType type, uint elemSize, uint capacity, uint *count)
{
	if (header->version <= 18)
	{
		if (type >= 47)
		{
			*count = 0;
			return 0;
		}
		const BspLegacyLump *lump = &((const BspLegacyHeader *)header)->lumps[type];
		return ValidateLumpData(header, type, lump->length, lump->offset, elemSize, capacity, count);
	}
	uint offset = 12 + sizeof(BspLump) * header->chunkCount;
	for (uint i = 0; i < header->chunkCount; ++i)
	{
		const BspLump *chunk = &header->chunks[i];
		if (chunk->type == type)
			return ValidateLumpData(header, type, chunk->length, offset, elemSize, capacity, count);
		offset += (chunk->length + 3) & ~3u;
	}
	*count = 0;
	return 0;
}

/*
=============
CopyLump
=============
*/
static uint CopyLump(
	const BspHeader *header, LumpType type, void *dest, uint elemSize, uint capacity)
{
	uint count;
	const void *data = GetLumpData(header, type, elemSize, capacity, &count);
	if (count)
		memcpy(dest, data, count * elemSize);
	return count;
}

/*
=============
CopyTrianglesLump_Version12
=============
*/
static uint CopyTrianglesLump_Version12(
	const BspHeader *header, LumpType type, DiskTriangleSoup *out, uint elemSize, uint capacity)
{
	uint count;
	const DiskTriangleSoup12 *in = (const DiskTriangleSoup12 *)GetLumpData(header, type, elemSize, capacity, &count);
	if (!count)
		return 0;
	for (uint i = 0; i < count; ++i)
	{
		out[i].materialIndex = in[i].materialIndex;
		out[i].lightmapIndex = in[i].lightmapIndex;
		out[i].reflectionProbeIndex = in[i].reflectionProbeIndex;
		out[i].primaryLightIndex = 0;
		out[i].unused0 = 0;
		out[i].flags = 1;
		out[i].firstVertexLayerData = in[i].firstVertexLayerData;
		out[i].firstVertex = in[i].firstVertex;
		out[i].vertexCount = in[i].vertexCount;
		out[i].indexCount = in[i].indexCount;
		out[i].firstIndex = in[i].firstIndex;
	}
	return count;
}

/*
=============
CopyTrianglesLump_Version8
=============
*/
static uint CopyTrianglesLump_Version8(
	const BspHeader *header, LumpType type, DiskTriangleSoup *out, uint elemSize, uint capacity)
{
	uint count;
	const DiskTriangleSoup8 *in = (const DiskTriangleSoup8 *)GetLumpData(header, type, elemSize, capacity, &count);
	if (!count)
		return 0;
	for (uint i = 0; i < count; ++i)
	{
		out[i].materialIndex = in[i].materialIndex;
		out[i].lightmapIndex = in[i].lightmapIndex;
		out[i].reflectionProbeIndex = in[i].reflectionProbeIndex;
		out[i].primaryLightIndex = 0;
		out[i].unused0 = 0;
		out[i].flags = 1;
		out[i].firstVertexLayerData = 0;
		out[i].firstVertex = in[i].firstVertex;
		out[i].vertexCount = in[i].vertexCount;
		out[i].indexCount = in[i].indexCount;
		out[i].firstIndex = in[i].firstIndex;
	}
	return count;
}

/*
=============
CopyVec3
=============
*/
inline void CopyVec3(const float *a, float *b)
{
	b[0] = a[0];
	b[1] = a[1];
	b[2] = a[2];
}

/*
=============
CopyCellsLump_Version21
=============
*/
static uint CopyCellsLump_Version21(
	const BspHeader *header, LumpType type, DiskGfxCell *dest, uint elemSize, uint capacity)
{
	uint count;
	const DiskGfxCell21 *in = (const DiskGfxCell21 *)GetLumpData(header, type, elemSize, capacity, &count);
	if (!count)
		return 0;
	for (uint i = 0; i < count; ++i)
	{
		const DiskGfxCell21 &cell = in[i];
		DiskGfxCell &out = dest[i];
		CopyVec3(cell.mins, out.mins);
		CopyVec3(cell.maxs, out.maxs);
		out.firstPortal = cell.firstPortal;
		out.reflectionProbe = cell.reflectionProbe;
		out.portalCount = cell.portalCount;
		out.firstAabbTree = cell.firstAabbTree;
		out.aabbTreeCount = cell.aabbTreeCount;
		out.firstCullGroup = cell.firstCullGroup;
		memset(out.lightBits, 0, sizeof(out.lightBits));
		out.useCellLightBits = 1;
	}
	return count;
}

/*
=============
CopyCellsLump_Version14
=============
*/
static uint CopyCellsLump_Version14(
	const BspHeader *header, LumpType type, DiskGfxCell *dest, uint elemSize, uint capacity)
{
	uint count;
	const DiskGfxCell14 *in = (const DiskGfxCell14 *)GetLumpData(header, type, elemSize, capacity, &count);
	if (!count)
		return 0;
	for (uint i = 0; i < count; ++i)
	{
		const DiskGfxCell14 &cell = in[i];
		DiskGfxCell &out = dest[i];
		CopyVec3(cell.mins, out.mins);
		CopyVec3(cell.maxs, out.maxs);
		out.firstPortal = cell.firstPortal;
		out.reflectionProbe = 65535;
		out.portalCount = cell.portalCount;
		out.firstAabbTree = cell.firstAabbTree;
		out.aabbTreeCount = cell.aabbTreeCount;
		out.firstCullGroup = cell.firstCullGroup;
		memset(out.lightBits, 0, sizeof(out.lightBits));
	}
	return count;
}

/*
=============
CopyLeafsLump_Version14
=============
*/
static uint CopyLeafsLump_Version14(
	const BspHeader *header, LumpType type, DiskLeaf *dest, uint elemSize, uint capacity)
{
	uint count;
	const DiskLeaf14 *in = (const DiskLeaf14 *)GetLumpData(header, type, elemSize, capacity, &count);
	if (!count)
		return 0;
	for (uint i = 0; i < count; ++i)
	{
		const DiskLeaf14 &leaf = in[i];
		DiskLeaf &out = dest[i];
		out.cluster = leaf.cluster;
		out.firstCollAabbIndex = leaf.firstCollAabbIndex;
		out.collAabbCount = leaf.collAabbCount;
		out.firstLeafBrush = leaf.firstLeafBrush;
		out.leafBrushCount = leaf.leafBrushCount;
		out.cellIndex = leaf.cellIndex;
	}
	return count;
}

/*
=============
LoadBspFileHeader
=============
*/
bool LoadBspFileHeader(const char *filename, BspHeader **buffer)
{
	if (LoadFile(filename, (void **)buffer) < 0)
	{
		Error("Could not load file '%s'\n", filename);
		return false;
	}
	if ((*buffer)->ident != BSP_IDENT)
	{
		free(*buffer);
		Error("%s is not a IBSP file", filename);
		return false;
	}
	return true;
}

/*
=============
CopyLumpReflectionProbes_Version11
=============
*/
static void CopyLumpReflectionProbes_Version11(const BspHeader *header)
{
	const DiskReflectionProbe11 *in = (const DiskReflectionProbe11 *)
	    GetLumpData(header, LUMP_REFLECTION_PROBES, 131076, 4, &numReflectionProbes);
	if ((uint)numReflectionProbes > MAX_MAP_REFLECTION_PROBES)
		Error("Map has too many reflection probes %d > %d", numReflectionProbes, MAX_MAP_REFLECTION_PROBES);
	for (uint i = 0; i < numReflectionProbes; ++i)
	{
		memcpy(reflectionProbes[i].origin, in[i].origin, sizeof(in[i].origin));
		memcpy(reflectionProbes[i].pixels, in[i].pixels, sizeof(in[i].pixels));
		reflectionProbes[i].name[0] = 0;
	}
}

/*
=============
SanitizeLayeredMaterialNames
=============
*/
static void SanitizeLayeredMaterialNames()
{
	for (int materialIndex = 0; materialIndex < numShaders; ++materialIndex)
	{
		char *name = dshaders[materialIndex].name;
		if (name[0] == '*')
		{
			int from = 0;
			int to = 0;
			for (;;)
			{
				name[++to] = name[++from];
				if (isdigit(name[from]))
					continue;
				char nextChar = name[from + 7];
				to += (name[from] == 'n');
				from += 7;
				name[to] = nextChar;
				if (!nextChar)
					break;
			}
		}
	}
}

/*
=============
ConvertPrimaryLightsFromVersion14
=============
*/
static uint ConvertPrimaryLightsFromVersion14(
	DiskPrimaryLight_Version16 lights[], uint count)
{
	for (uint i = count; i > 0; --i)
	{
		lights[i] = lights[i - 1];
		++lights[i].type;
	}
	// Clear the first entry using the current disk format.
	memset(lights, 0, sizeof(DiskPrimaryLight));
	iassert(lights[0].type == GFX_LIGHT_TYPE_NONE);
	for (uint i = 0; i < (uint)diskTriSoupCount[0]; ++i)
	{
		if (diskTriSoups[0][i].primaryLightIndex == 255)
			diskTriSoups[0][i].primaryLightIndex = 0;
		else
			++diskTriSoups[0][i].primaryLightIndex;
	}
	return count + 1;
}

/*
=============
CopyPrimaryLightsLump_Version16
=============
*/
static uint CopyPrimaryLightsLump_Version16(
	const BspHeader *header, LumpType type, DiskPrimaryLight *out, uint elemSize, uint capacity)
{
	DiskPrimaryLight_Version16 oldLights[255];
	int lightCount = CopyLump(header, type, oldLights, sizeof(DiskPrimaryLight_Version16), sizeof(oldLights));
	if (header->version <= 14)
		lightCount = ConvertPrimaryLightsFromVersion14(oldLights, lightCount);
	for (int i = 0; i < lightCount; ++i)
	{
		out[i].type = oldLights[i].type;
		out[i].canUseShadowMap = 0;
		CopyVec3(oldLights[i].color, out[i].color);
		CopyVec3(oldLights[i].dir, out[i].dir);
		CopyVec3(oldLights[i].origin, out[i].origin);
		out[i].radius = oldLights[i].radius;
		out[i].cosHalfFovOuter = oldLights[i].cosHalfFovOuter;
		out[i].cosHalfFovInner = oldLights[i].cosHalfFovInner;
		out[i].exponent = oldLights[i].exponent;
		out[i].rotationLimit = 1.0f;
		out[i].translationLimit = 0.0f;
		strcpy(out[i].defName, oldLights[i].defName);
	}
	return lightCount;
}

/*
=============
BspIntervalItemCount
=============
*/
static int BspIntervalItemCount()
{
	unsigned int i = lightGridHeader.rowAxis;
	int start = lightGridHeader.mins[i];
	int end = lightGridHeader.maxs[i];
	return end - start + 1;
}

/*
=============
LoadBspFile
=============
*/
void LoadBspFile(const char *filename)
{
	BspHeader *header;
	LoadBspFileHeader(filename, &header);
	if (header->version < 6)
		Error("%s is version %i, but %i is the oldest supported version", filename, header->version, 6);
	if (header->version > BSP_VERSION)
		Error("%s is version %i, but the compiler uses older version %i", filename, header->version, BSP_VERSION);
	if (header->version != BSP_VERSION)
		Error("bsp is version %i, not %i - recompile to fix", header->version, BSP_VERSION);
	numShaders = CopyLump(header, LUMP_MATERIALS, dshaders, sizeof(dshaders[0]), sizeof(dshaders));
	if (header->version < 10)
		SanitizeLayeredMaterialNames();
	if (header->version >= 7)
		numLightBytes = CopyLump(header, LUMP_LIGHTBYTES, lightBytes, 1, sizeof(lightBytes));
	else
		numLightBytes = 0;
	numSimpleLightmapBytes = CopyLump(header, LUMP_SIMPLELIGHTMAPBYTES, simpleLightmapBytes, 1, sizeof(simpleLightmapBytes));
	if (header->version < 16)
	{
		lightGridRowDataUsed = 0;
		lightGridEntryCount = 0;
		lightGridColorCount = 0;
	}
	else
	{
		CopyLump(header, LUMP_LIGHTGRIDHEADER, &lightGridHeader, 1, sizeof(lightGridHeader));
		lightGridRowDataUsed = CopyLump(header, LUMP_LIGHTGRIDROWS, lightGridRowData, 1, sizeof(lightGridRowData));
		lightGridEntryCount = CopyLump(header, LUMP_LIGHTGRIDENTRIES, lightGridEntries, sizeof(lightGridEntries[0]), sizeof(lightGridEntries));
		lightGridColorCount = CopyLump(header, LUMP_LIGHTGRIDCOLORS, lightGridColors, sizeof(lightGridColors[0]), sizeof(lightGridColors));
	}
	numplanes = CopyLump(header, LUMP_PLANES, dplanes, sizeof(dplanes[0]), sizeof(dplanes));
	numbrushsides = CopyLump(header, LUMP_BRUSHSIDES, dbrushsides, sizeof(dbrushsides[0]), sizeof(dbrushsides));
	uint sideCount = CopyLump(header, LUMP_BRUSHSIDEEDGECOUNTS, dbrushsideEdgeCounts, 1, sizeof(dbrushsideEdgeCounts));
	if (numbrushsides != sideCount)
		Error("Number of brush side edge counts does not equal the number of brush sides");
	numbrushedges = CopyLump(header, LUMP_BRUSHEDGES, dbrushedges, 1, sizeof(dbrushedges));
	numbrushverts = CopyLump(header, LUMP_BRUSHVERTS, dbrushverts, 12, sizeof(dbrushverts));
	CopyLump(header, LUMP_BRUSHVERTSCOUNTS, dbrushvertsCounts, 1, sizeof(dbrushvertsCounts));
	numbrushes = CopyLump(header, LUMP_BRUSHES, dbrushes, sizeof(dbrushes[0]), sizeof(dbrushes));
	numuinds = CopyLump(header, LUMP_UINDS, duinds, 2, sizeof(duinds));
	if (header->version <= 8)
		diskTriSoupCount[0] = CopyTrianglesLump_Version8(header, LUMP_TRIANGLES, diskTriSoups[0], 28, 917504);
	else if (header->version <= 12)
		diskTriSoupCount[0] = CopyTrianglesLump_Version12(header, LUMP_TRIANGLES, diskTriSoups[0], 28, 917504);
	else
		diskTriSoupCount[0] = CopyLump(header, LUMP_TRIANGLES, diskTriSoups[0], sizeof(diskTriSoups[0][0]), sizeof(diskTriSoups[0]));
	diskTriSoupCount[1] = CopyLump(header, LUMP_UNLAYERED_TRIANGLES, diskTriSoups[1], sizeof(diskTriSoups[1][0]), sizeof(diskTriSoups[1]));
	diskVertCount[0] = CopyLump(header, LUMP_DRAWVERTS, diskGfxVertices[0], sizeof(diskGfxVertices[0][0]), sizeof(diskGfxVertices[0]));
	diskVertCount[1] = CopyLump(header, LUMP_UNLAYERED_DRAWVERTS, diskGfxVertices[1], sizeof(diskGfxVertices[1][0]), sizeof(diskGfxVertices[1]));
	// Layered draw indices have a 2 MB input limit.
	drawIndexCount[0] = CopyLump(header, LUMP_DRAWINDICES, drawIndexes[0], 2, 0x200000);
	drawIndexCount[1] = CopyLump(header, LUMP_UNLAYERED_DRAWINDICES, drawIndexes[1], sizeof(drawIndexes[1][0]), sizeof(drawIndexes[1]));
	numCullGroups = CopyLump(header, LUMP_CULLGROUPS, cullGroups[0], 32, sizeof(cullGroups[0]));
	uint unlayeredCount = CopyLump(header, LUMP_UNLAYERED_CULLGROUPS, cullGroups[1], 32, sizeof(cullGroups[1]));
	iassert(unlayeredCount == numCullGroups || unlayeredCount == 0);
	numCullGroupIndexes = CopyLump(header, LUMP_CULLGROUPINDICES, cullGroupIndexes, 4, sizeof(cullGroupIndexes));
	numPortalVerts = CopyLump(header, LUMP_PORTALVERTS, dportalVerts, 12, sizeof(dportalVerts));
	diskAabbTreeCount[0] = CopyLump(header, LUMP_AABBTREES, diskAabbTrees[0], 12, sizeof(diskAabbTrees[0]));
	diskAabbTreeCount[1] = CopyLump(header, LUMP_UNLAYERED_AABBTREES, diskAabbTrees[1], 12, sizeof(diskAabbTrees[1]));
	if (header->version <= 14)
		numCells = CopyCellsLump_Version14(header, LUMP_CELLS, dcells, 112, 114688);
	else if (header->version <= 21)
		numCells = CopyCellsLump_Version21(header, LUMP_CELLS, dcells, 112, 114688);
	else
		numCells = CopyLump(header, LUMP_CELLS, dcells, sizeof(dcells[0]), sizeof(dcells));
	numPortals = CopyLump(header, LUMP_PORTALS, dportals, 16, sizeof(dportals));
	numnodes = CopyLump(header, LUMP_NODES, dnodes, sizeof(dnodes[0]), sizeof(dnodes));
	if (header->version <= 14)
		numleafs = CopyLeafsLump_Version14(header, LUMP_LEAFS, dleafs, 24, 786432);
	else
		numleafs = CopyLump(header, LUMP_LEAFS, dleafs, sizeof(dleafs[0]), sizeof(dleafs));
	numleafbrushes = CopyLump(header, LUMP_LEAFBRUSHES, dleafbrushes, sizeof(dleafbrushes[0]), sizeof(dleafbrushes));
	numleafsurfaces = CopyLump(header, LUMP_LEAFSURFACES, dleafsurfaces, 4, sizeof(dleafsurfaces));
	collisionVertCount = CopyLump(header, LUMP_COLLISIONVERTS, collisionVerts, 12, sizeof(collisionVerts));
	collisionTriCount = CopyLump(header, LUMP_COLLISIONTRIS, collisionTris, 6, sizeof(collisionTris));
	CopyLump(header, LUMP_COLLISIONEDGEWALKABLE, collisionTriEdgeIsWalkable, 1, sizeof(collisionTriEdgeIsWalkable));
	collisionBorderCount = CopyLump(header, LUMP_COLLISIONBORDERS, collisionBorders, 28, sizeof(collisionBorders));
	collisionPartCount = CopyLump(header, LUMP_COLLISIONPARTITIONS, collisionParts, 20, sizeof(collisionParts));
	collisionAabbCount = CopyLump(header, LUMP_COLLISIONAABBS, collisionAabbs, 32, sizeof(collisionAabbs));
	diskBrushModelCount = CopyLump(header, LUMP_MODELS, diskBrushModels, sizeof(diskBrushModels[0]), sizeof(diskBrushModels));
	numVisBytes = CopyLump(header, LUMP_VISIBILITY, visBytes, 1, sizeof(visBytes));
	entdatasize = CopyLump(header, LUMP_ENTITIES, dentdata, 1, sizeof(dentdata));
	if (header->version <= 13)
	{
		primaryLights[1].dir[0] = 0;
		primaryLights[1].dir[1] = 0;
		primaryLightCount = 2;
		primaryLights[1].type = 1;
		primaryLights[1].dir[2] = 1.0f;
	}
	else if (header->version <= 16)
		primaryLightCount = CopyPrimaryLightsLump_Version16(header, LUMP_PRIMARY_LIGHTS, primaryLights, sizeof(primaryLights[0]), sizeof(primaryLights));
	else
		primaryLightCount = CopyLump(header, LUMP_PRIMARY_LIGHTS, primaryLights, sizeof(primaryLights[0]), sizeof(primaryLights));
	lightRegionCount = CopyLump(header, LUMP_LIGHTREGIONS, lightRegions, 1, sizeof(lightRegions));
	lightRegionHullCount = CopyLump(header, LUMP_LIGHTREGION_HULLS, lightRegionHulls, sizeof(lightRegionHulls[0]), sizeof(lightRegionHulls));
	lightRegionAxisCount = CopyLump(header, LUMP_LIGHTREGION_AXES, lightRegionAxes, sizeof(lightRegionAxes[0]), sizeof(lightRegionAxes));
	pathSize = CopyLump(header, LUMP_PATHCONNECTIONS, dpaths, 1, sizeof(dpaths));
	if (header->version <= 7)
		numReflectionProbes = 0;
	else if (header->version <= 11)
		CopyLumpReflectionProbes_Version11(header);
	else
		numReflectionProbes = CopyLump(header, LUMP_REFLECTION_PROBES, reflectionProbes, sizeof(reflectionProbes[0]), sizeof(reflectionProbes));
	if (header->version >= 9)
		diskVertLayerDataUsed = CopyLump(header, LUMP_VERTEX_LAYER_DATA, diskVertLayerData, 1, sizeof(diskVertLayerData));
	else
		diskVertLayerDataUsed = 0;
	if (header->version >= 27)
	{
		CopyLump(header, LUMP_WATERHEADER, &waterHeader, 1, sizeof(waterHeader));
		GetLumpData(header, LUMP_WATERCELLS, 8, INT_MAX, &numWaterCells);
		uint bytes = 8 * numWaterCells;
		waterCells = (byte *)realloc(waterCells, bytes);
		CopyLump(header, LUMP_WATERCELLS, waterCells, 8, bytes);
	}
	else
		InitWaterCells();
	if (header->version >= 24)
	{
		CopyLump(header, LUMP_BURNABLEHEADER, burnableHeader, 1, sizeof(burnableHeader));
		numBurnableCells = CopyLump(header, LUMP_BURNABLECELLS, burnableCells, 16, sizeof(burnableCells));
		GetLumpData(header, LUMP_BURNABLECELLDATA, 32, INT_MAX, &burnableCellDataCount);
		uint bytes = 32 * burnableCellDataCount;
		burnableCellData = (byte *)realloc(burnableCellData, bytes);
		burnableCellDataCount = CopyLump(header, LUMP_BURNABLECELLDATA, burnableCellData, 32, bytes);
	}
	else
		InitBurnableCells();
	if (header->version >= 23)
	{
		LoadLodChains(header);
		LoadLodInfos(header);
		LoadLodSurfaces(header);
	}
	else
	{
		numLodChains = 0;
		numLodInfos = 0;
		numLodSurfaces = 0;
	}
	if (header->version >= 25)
	{
		uint count;
		GetLumpData(header, LUMP_WIILIGHTGRID, 1, INT_MAX, &count);
		if (count)
			Error("Not supporting old wii lightgrid lump (%d) - must re-BSP", LUMP_WIILIGHTGRID);
	}
	if (header->version >= 26)
	{
		numLightGrid2dLights = CopyLump(header, LUMP_LIGHTGRID2D_LIGHTS, lightGrid2dLights, 32, sizeof(lightGrid2dLights));
		numLightGrid2dIndices = CopyLump(header, LUMP_LIGHTGRID2D_INDICES, lightGrid2dIndices, 8, sizeof(lightGrid2dIndices));
		numLightGrid2dPoints = CopyLump(header, LUMP_LIGHTGRID2D_POINTS, lightGrid2dPoints, 24, sizeof(lightGrid2dPoints));
		numLightGrid2dCells = CopyLump(header, LUMP_LIGHTGRID2D_CELLS, lightGrid2dCells, 56, sizeof(lightGrid2dCells));
	}
	else
	{
		numLightGrid2dLights = 0;
		numLightGrid2dIndices = 0;
		numLightGrid2dPoints = 0;
		numLightGrid2dCells = 0;
	}
	if (header->version >= 30)
		numLightCoronas = CopyLump(header, LUMP_LIGHT_CORONAS, lightCoronas, 32, sizeof(lightCoronas));
	else
		numLightCoronas = 0;
	free(header);
}

char *LumpType_strings[67] = {
	"LUMP_MATERIALS",
	"LUMP_LIGHTBYTES",
	"LUMP_LIGHTGRIDENTRIES",
	"LUMP_LIGHTGRIDCOLORS",
	"LUMP_PLANES",
	"LUMP_BRUSHSIDES",
	"LUMP_BRUSHSIDEEDGECOUNTS",
	"LUMP_BRUSHEDGES",
	"LUMP_BRUSHES",
	"LUMP_TRIANGLES",
	"LUMP_DRAWVERTS",
	"LUMP_DRAWINDICES",
	"LUMP_CULLGROUPS",
	"LUMP_CULLGROUPINDICES",
	"LUMP_OBSOLETE_1",
	"LUMP_OBSOLETE_2",
	"LUMP_OBSOLETE_3",
	"LUMP_OBSOLETE_4",
	"LUMP_OBSOLETE_5",
	"LUMP_PORTALVERTS",
	"LUMP_OBSOLETE_6",
	"LUMP_UINDS",
	"LUMP_BRUSHVERTSCOUNTS",
	"LUMP_BRUSHVERTS",
	"LUMP_AABBTREES",
	"LUMP_CELLS",
	"LUMP_PORTALS",
	"LUMP_NODES",
	"LUMP_LEAFS",
	"LUMP_LEAFBRUSHES",
	"LUMP_LEAFSURFACES",
	"LUMP_COLLISIONVERTS",
	"LUMP_COLLISIONTRIS",
	"LUMP_COLLISIONEDGEWALKABLE",
	"LUMP_COLLISIONBORDERS",
	"LUMP_COLLISIONPARTITIONS",
	"LUMP_COLLISIONAABBS",
	"LUMP_MODELS",
	"LUMP_VISIBILITY",
	"LUMP_ENTITIES",
	"LUMP_PATHCONNECTIONS",
	"LUMP_REFLECTION_PROBES",
	"LUMP_VERTEX_LAYER_DATA",
	"LUMP_PRIMARY_LIGHTS",
	"LUMP_LIGHTGRIDHEADER",
	"LUMP_LIGHTGRIDROWS",
	"LUMP_OBSOLETE_10",
	"LUMP_UNLAYERED_TRIANGLES",
	"LUMP_UNLAYERED_DRAWVERTS",
	"LUMP_UNLAYERED_DRAWINDICES",
	"LUMP_UNLAYERED_CULLGROUPS",
	"LUMP_UNLAYERED_AABBTREES",
	"LUMP_WATERHEADER",
	"LUMP_WATERCELLS",
	"LUMP_WATERCELLDATA",
	"LUMP_BURNABLEHEADER",
	"LUMP_BURNABLECELLS",
	"LUMP_BURNABLECELLDATA",
	"LUMP_SIMPLELIGHTMAPBYTES",
	"LUMP_LODCHAINS",
	"LUMP_LODINFOS",
	"LUMP_LODSURFACES",
	"LUMP_LIGHTREGIONS",
	"LUMP_LIGHTREGION_HULLS",
	"LUMP_LIGHTREGION_AXES",
	"LUMP_WIILIGHTGRID",
	"LUMP_LIGHTGRID2D_LIGHTS"
	"LUMP_LIGHTGRID2D_INDICES"
	"LUMP_LIGHTGRID2D_POINTS"
	"LUMP_LIGHTGRID2D_CELLS"
	"LUMP_LIGHT_CORONAS"};

/*
=============
AddLumpSane
=============
*/
static void AddLumpSane(
	BspHeader *header, const void *dataPointers[], LumpType type, const void *data,
	uint length, uint capacity)
{
	if (capacity != ~0u && capacity < length && capacity != 4)
	{
		printf("Adding Lump %s wont fit %d into %d bytes\n", LumpType_strings[type], length, capacity);
		exit(0);
	}
	iassert(header->chunkCount < BSP_CHUNK_LIMIT);
	header->chunks[header->chunkCount].type = type;
	header->chunks[header->chunkCount].length = length;
	dataPointers[header->chunkCount++] = data;
}

/*
=============
AssertTrisValid
=============
*/
static void AssertTrisValid(const DiskTriangleSoup *triSoups, uint triSoupCount, uint diskVertCount, unsigned short *diskIndices, int diskIndexCount)
{
	for (uint triSoupIter = 0; triSoupIter < triSoupCount; ++triSoupIter)
	{
		iassert(triSoups[triSoupIter].firstVertex + triSoups[triSoupIter].vertexCount <= diskVertCount);
		iassert(triSoups[triSoupIter].firstIndex + triSoups[triSoupIter].indexCount <= diskIndexCount);
		for (uint indexIter = 0; indexIter < triSoups[triSoupIter].indexCount; ++indexIter)
			bcassert(diskIndices[triSoups[triSoupIter].firstIndex + indexIter], triSoups[triSoupIter].vertexCount);
	}
}

/*
=============
BspIntervalEncodedLength
=============
*/
static int BspIntervalEncodedLength()
{
	return 2 * BspIntervalItemCount() + 20;
}

/*
=============
AddLump
=============
*/
inline void AddLump(
	BspHeader *header, const void **dataPointers, LumpType type, const void *data,
	uint length, uint capacity)
{
	if (length)
		AddLumpSane(header, dataPointers, type, data, length, capacity);
}

/*
=============
WriteBspFile
=============
*/
extern "C" void WriteBspFile(const char *filename)
{
	BspHeader headerStorage;
	const void *lumps[100];
	uint pad; // Contents of the alignment padding are unspecified.
	char text[1024];
	if (numnodes != (short)numnodes)
		Error("numnodes is %d, exceeds limit of %d.\n"
		      "Blocksize is a possible cause, try increasing it (0 will set it as large as possible).\n"
		      "Also, you might try making geometry detail.\n",
		      numnodes, 32767);
	BspHeader *header = &headerStorage;
	memset(header, 0, sizeof(headerStorage));
	FILE *f = fopen(filename, "wb");
	if (!f)
	{
		unsigned long attributes = GetFileAttributesA(filename);
		if (attributes == ~0ul || !(attributes & 1))
			Error("could not open '%s' for writing\n", filename);
		sprintf(text, "could not open '%s' for writing; replace read-only file?", filename);
		if (MessageBoxA(GetActiveWindow(), text, "OUTPUT FILE IS READ ONLY", MB_OKCANCEL | MB_ICONQUESTION) != IDOK)
			return;
		SetFileAttributesA(filename, attributes & ~1u);
		f = fopen(filename, "wb");
		if (!f)
			Error("could not open '%s' for writing\n", filename);
	}
	const bool useTempFile = false;
	char tempName[1024];
	FILE *tempFile = NULL;
	if (useTempFile)
	{
		sprintf(tempName, "%s.tmp", filename);
		tempFile = fopen(tempName, "wb");
		if (!tempFile)
		{
			unsigned long attributes = GetFileAttributesA(tempName);
			if (attributes & 1)
				SetFileAttributesA(tempName, attributes & ~1u);
			tempFile = fopen(tempName, "wb");
		}
		if (tempFile)
			fclose(f);
	}
	header->ident = LittleLong(BSP_IDENT);
	header->version = LittleLong(BSP_VERSION);
	header->chunkCount = 0;
	AssertTrisValid(diskTriSoups[0], diskTriSoupCount[0], diskVertCount[0], drawIndexes[0], drawIndexCount[0]);
	AssertTrisValid(diskTriSoups[1], diskTriSoupCount[1], diskVertCount[1], drawIndexes[1], drawIndexCount[1]);
	AddLump(header, lumps, LUMP_MATERIALS, dshaders, numShaders * sizeof(dshaders[0]), sizeof(dshaders));
	AddLump(header, lumps, LUMP_LIGHTBYTES, lightBytes, numLightBytes, sizeof(lightBytes));
	AddLump(header, lumps, LUMP_LIGHTGRIDHEADER, &lightGridHeader, BspIntervalEncodedLength(), sizeof(&lightGridHeader));
	AddLump(header, lumps, LUMP_LIGHTGRIDROWS, lightGridRowData, lightGridRowDataUsed, sizeof(lightGridRowData));
	AddLump(header, lumps, LUMP_LIGHTGRIDENTRIES, lightGridEntries, lightGridEntryCount * sizeof(lightGridEntries[0]), sizeof(lightGridEntries));
	AddLump(header, lumps, LUMP_LIGHTGRIDCOLORS, lightGridColors, lightGridColorCount * sizeof(lightGridColors[0]), sizeof(lightGridColors));
	AddLump(header, lumps, LUMP_PLANES, dplanes, numplanes * sizeof(dplanes[0]), sizeof(dplanes));
	AddLump(header, lumps, LUMP_BRUSHSIDES, dbrushsides, numbrushsides * sizeof(dbrushsides[0]), sizeof(dbrushsides));
	AddLump(header, lumps, LUMP_BRUSHSIDEEDGECOUNTS, dbrushsideEdgeCounts, numbrushsides, sizeof(dbrushsideEdgeCounts));
	AddLump(header, lumps, LUMP_BRUSHEDGES, dbrushedges, numbrushedges, sizeof(dbrushedges));
	AddLump(header, lumps, LUMP_BRUSHVERTS, dbrushverts, 12 * numbrushverts, sizeof(dbrushverts));
	AddLump(header, lumps, LUMP_BRUSHVERTSCOUNTS, dbrushvertsCounts, numbrushes, sizeof(dbrushvertsCounts));
	AddLump(header, lumps, LUMP_BRUSHES, dbrushes, numbrushes * sizeof(dbrushes[0]), sizeof(dbrushes));
	AddLump(header, lumps, LUMP_UINDS, duinds, 2 * numuinds, sizeof(duinds));
	AddLump(header, lumps, LUMP_TRIANGLES, diskTriSoups[0], diskTriSoupCount[0] * sizeof(diskTriSoups[0][0]), sizeof(diskTriSoups[0]));
	AddLump(header, lumps, LUMP_DRAWVERTS, diskGfxVertices[0], diskVertCount[0] * sizeof(diskGfxVertices[0][0]), sizeof(diskGfxVertices[0]));
	AddLump(header, lumps, LUMP_VERTEX_LAYER_DATA, diskVertLayerData, diskVertLayerDataUsed, sizeof(diskVertLayerData));
	AddLump(header, lumps, LUMP_DRAWINDICES, drawIndexes[0], drawIndexCount[0] * sizeof(drawIndexes[0][0]), sizeof(drawIndexes[0]));
	AddLump(header, lumps, LUMP_CULLGROUPS, cullGroups[0], 32 * numCullGroups, sizeof(cullGroups[0]));
	AddLump(header, lumps, LUMP_CULLGROUPINDICES, cullGroupIndexes, 4 * numCullGroupIndexes, sizeof(cullGroupIndexes));
	AddLump(header, lumps, LUMP_PORTALVERTS, dportalVerts, 12 * numPortalVerts, sizeof(dportalVerts));
	AddLump(header, lumps, LUMP_AABBTREES, diskAabbTrees[0], 12 * diskAabbTreeCount[0], sizeof(diskAabbTrees[0]));
	AddLump(header, lumps, LUMP_CELLS, dcells, numCells * sizeof(dcells[0]), sizeof(dcells));
	AddLump(header, lumps, LUMP_PORTALS, dportals, 16 * numPortals, sizeof(dportals));
	AddLump(header, lumps, LUMP_NODES, dnodes, numnodes * sizeof(dnodes[0]), sizeof(dnodes));
	AddLump(header, lumps, LUMP_LEAFS, dleafs, numleafs * sizeof(dleafs[0]), sizeof(dleafs));
	AddLump(header, lumps, LUMP_LEAFBRUSHES, dleafbrushes, numleafbrushes * sizeof(dleafbrushes[0]), sizeof(dleafbrushes));
	AddLump(header, lumps, LUMP_LEAFSURFACES, dleafsurfaces, 4 * numleafsurfaces, sizeof(dleafsurfaces));
	AddLump(header, lumps, LUMP_COLLISIONVERTS, collisionVerts, 12 * collisionVertCount, sizeof(collisionVerts));
	AddLump(header, lumps, LUMP_COLLISIONTRIS, collisionTris, 6 * collisionTriCount, sizeof(collisionTris));
	AddLump(header, lumps, LUMP_COLLISIONEDGEWALKABLE, collisionTriEdgeIsWalkable, BspAlignedPackedCount(), sizeof(collisionTriEdgeIsWalkable));
	AddLump(header, lumps, LUMP_COLLISIONBORDERS, collisionBorders, 28 * collisionBorderCount, sizeof(collisionBorders));
	AddLump(header, lumps, LUMP_COLLISIONPARTITIONS, collisionParts, 20 * collisionPartCount, sizeof(collisionParts));
	AddLump(header, lumps, LUMP_COLLISIONAABBS, collisionAabbs, 32 * collisionAabbCount, sizeof(collisionAabbs));
	AddLump(header, lumps, LUMP_MODELS, diskBrushModels, diskBrushModelCount * sizeof(diskBrushModels[0]), sizeof(diskBrushModels));
	AddLump(header, lumps, LUMP_VISIBILITY, visBytes, numVisBytes, sizeof(visBytes));
	AddLump(header, lumps, LUMP_ENTITIES, dentdata, entdatasize, sizeof(dentdata));
	AddLump(header, lumps, LUMP_PRIMARY_LIGHTS, primaryLights, primaryLightCount * sizeof(primaryLights[0]), sizeof(primaryLights));
	AddLump(header, lumps, LUMP_LIGHTREGIONS, lightRegions, lightRegionCount, sizeof(lightRegions));
	AddLump(header, lumps, LUMP_LIGHTREGION_HULLS, lightRegionHulls, lightRegionHullCount * sizeof(lightRegionHulls[0]), sizeof(lightRegionHulls));
	AddLump(header, lumps, LUMP_LIGHTREGION_AXES, lightRegionAxes, 20 * lightRegionAxisCount, sizeof(lightRegionAxes));
	AddLump(header, lumps, LUMP_UNLAYERED_TRIANGLES, diskTriSoups[1], 28 * diskTriSoupCount[1], sizeof(diskTriSoups[1]));
	AddLump(header, lumps, LUMP_UNLAYERED_DRAWVERTS, diskGfxVertices[1], 68 * diskVertCount[1], sizeof(diskGfxVertices[1]));
	AddLump(header, lumps, LUMP_UNLAYERED_DRAWINDICES, drawIndexes[1], 2 * drawIndexCount[1], sizeof(drawIndexes[1]));
	AddLump(header, lumps, LUMP_UNLAYERED_CULLGROUPS, cullGroups[1], 32 * numCullGroups, sizeof(cullGroups[1]));
	AddLump(header, lumps, LUMP_UNLAYERED_AABBTREES, diskAabbTrees[1], 12 * diskAabbTreeCount[1], sizeof(diskAabbTrees[1]));
	if (pathSize > 0)
		AddLumpSane(header, lumps, LUMP_PATHCONNECTIONS, dpaths, pathSize, sizeof(dpaths));
	AddLump(header, lumps, LUMP_REFLECTION_PROBES, reflectionProbes, numReflectionProbes * sizeof(reflectionProbes[0]), sizeof(reflectionProbes));
	AddLump(header, lumps, LUMP_WATERHEADER, &waterHeader, 20, sizeof(waterHeader));
	AddLump(header, lumps, LUMP_WATERCELLS, waterCells, 8 * numWaterCells, sizeof(waterCells));
	AddLump(header, lumps, LUMP_BURNABLEHEADER, burnableHeader, 16, sizeof(burnableHeader));
	AddLump(header, lumps, LUMP_BURNABLECELLS, burnableCells, 16 * numBurnableCells, sizeof(burnableCells));
	AddLump(header, lumps, LUMP_BURNABLECELLDATA, burnableCellData, 32 * burnableCellDataCount, sizeof(burnableCellData));
	AddLump(header, lumps, LUMP_SIMPLELIGHTMAPBYTES, simpleLightmapBytes, numSimpleLightmapBytes, sizeof(simpleLightmapBytes));
	AddLump(header, lumps, LUMP_LODCHAINS, diskLodChains, 24 * numLodChains, sizeof(diskLodChains));
	AddLump(header, lumps, LUMP_LODINFOS, diskLodInfos, 12 * numLodInfos, sizeof(diskLodInfos));
	AddLump(header, lumps, LUMP_LODSURFACES, diskLodSurfaces, 4 * numLodSurfaces, sizeof(diskLodSurfaces));
	AddLump(header, lumps, LUMP_LIGHTGRID2D_LIGHTS, lightGrid2dLights, 32 * numLightGrid2dLights, sizeof(lightGrid2dLights));
	AddLump(header, lumps, LUMP_LIGHTGRID2D_INDICES, lightGrid2dIndices, 8 * numLightGrid2dIndices, sizeof(lightGrid2dIndices));
	AddLump(header, lumps, LUMP_LIGHTGRID2D_POINTS, lightGrid2dPoints, 24 * numLightGrid2dPoints, sizeof(lightGrid2dPoints));
	AddLump(header, lumps, LUMP_LIGHTGRID2D_CELLS, lightGrid2dCells, 56 * numLightGrid2dCells, sizeof(lightGrid2dCells));
	AddLump(header, lumps, LUMP_LIGHT_CORONAS, lightCoronas, 32 * numLightCoronas, sizeof(lightCoronas));

	SafeWrite(tempFile ? tempFile : f, header, 12 + 8 * header->chunkCount);
	if (tempFile)
	{
		for (uint i = 0; i < header->chunkCount; ++i)
		{
			SafeWrite(tempFile, lumps[i], header->chunks[i].length);
			uint padding = (-header->chunks[i].length) & 3;
			if (padding)
				SafeWrite(tempFile, &pad, padding);
		}
	}
	else
	{
		for (uint i = 0; i < header->chunkCount; ++i)
		{
			SafeWrite(f, lumps[i], header->chunks[i].length);
			uint padding = (-header->chunks[i].length) & 3;
			if (padding)
				SafeWrite(f, &pad, padding);
		}
	}
	fclose(tempFile ? tempFile : f);
	if (tempFile)
	{
		CopyFileA(tempName, filename, 0);
	}
}

/*
=============
PrintLumpUsage
=============
*/
static void PrintLumpUsage(const char *name, int count, int bytes, int capacity, float percentPerByte)
{
	char countText[16] = "";
	if (count >= 0)
		_ltoa_s(count, countText, sizeof(countText), 10);
	float used = capacity ? 100.0f * bytes / capacity : 0.0f;
	if (used > 75.0f)
		printf("^1");
	printf("%6.2f%% ", used);
	printf("%6s %-18s %8i B %6.0f KB %5.1f%%\n", countText, name, bytes,
	       bytes / 1024.0, bytes * percentPerByte);
}

/*
=============
PrintBSPFileSizes
=============
*/
void PrintBSPFileSizes(int fileSize)
{
	if (!num_entities)
		ParseEntities();
	const float percentPerByte = 100.0f / fileSize;
	const int gridRows = BspIntervalItemCount();
	printf("\n");
	printf(" Limit%%  Count Lump                   Bytes Kilobytes   BSP%%\n");
	printf("------------------------------------------------------------\n");
	PrintLumpUsage("models", diskBrushModelCount, diskBrushModelCount * sizeof(diskBrushModels[0]), sizeof(diskBrushModels), percentPerByte);
	PrintLumpUsage("materials", numShaders, numShaders * sizeof(dshaders[0]), sizeof(dshaders), percentPerByte);
	PrintLumpUsage("brushes", numbrushes, numbrushes * sizeof(dbrushes[0]), sizeof(dbrushes), percentPerByte);
	PrintLumpUsage("brushsides", numbrushsides, numbrushsides * sizeof(dbrushsides[0]), sizeof(dbrushsides), percentPerByte);
	PrintLumpUsage("brushverts", numbrushverts, 12 * numbrushverts, sizeof(dbrushverts), percentPerByte);
	PrintLumpUsage("part_inds", numuinds, 2 * numuinds, sizeof(duinds), percentPerByte);
	PrintLumpUsage("planes", numplanes, numplanes * sizeof(dplanes[0]), sizeof(dplanes), percentPerByte);
	PrintLumpUsage("entdata", num_entities, entdatasize, sizeof(dentdata), percentPerByte);
	printf("\n");
	PrintLumpUsage("nodes", numnodes, numnodes * sizeof(dnodes[0]), sizeof(dnodes), percentPerByte);
	PrintLumpUsage("leafs", numleafs, numleafs * sizeof(dleafs[0]), sizeof(dleafs), percentPerByte);
	PrintLumpUsage("leafbrushes", numleafbrushes, numleafbrushes * sizeof(dleafbrushes[0]), sizeof(dleafbrushes), percentPerByte);
	PrintLumpUsage("leafsurfaces", numleafsurfaces, 4 * numleafsurfaces, sizeof(dleafsurfaces), percentPerByte);
	PrintLumpUsage("collisionverts", collisionVertCount, 12 * collisionVertCount, sizeof(collisionVerts), percentPerByte);
	PrintLumpUsage("collisiontris", collisionTriCount, 6 * collisionTriCount, sizeof(collisionTris), percentPerByte);
	PrintLumpUsage("collisionedgewalk", 3 * collisionTriCount, (((3 * collisionTriCount + 7) / 8) + 3) & ~3, sizeof(collisionTriEdgeIsWalkable), percentPerByte);
	PrintLumpUsage("collisionborders", collisionBorderCount, 28 * collisionBorderCount, sizeof(collisionBorders), percentPerByte);
	PrintLumpUsage("collisionparts", collisionPartCount, 20 * collisionPartCount, sizeof(collisionParts), percentPerByte);
	PrintLumpUsage("collisionaabbs", collisionAabbCount, 32 * collisionAabbCount, sizeof(collisionAabbs), percentPerByte);
	PrintLumpUsage("layered verts", diskVertCount[0], diskVertCount[0] * sizeof(diskGfxVertices[0][0]), sizeof(diskGfxVertices[0]), percentPerByte);
	PrintLumpUsage("layered data", diskVertCount[0], diskVertLayerDataUsed, sizeof(diskVertLayerData), percentPerByte);
	PrintLumpUsage("simple verts", diskVertCount[1], 68 * diskVertCount[1], sizeof(diskGfxVertices[1]), percentPerByte);
	PrintLumpUsage("layered indexes", drawIndexCount[0], drawIndexCount[0] * sizeof(drawIndexes[0][0]), sizeof(drawIndexes[0]), percentPerByte);
	PrintLumpUsage("simple indexes", drawIndexCount[1], 2 * drawIndexCount[1], sizeof(drawIndexes[1]), percentPerByte);
	PrintLumpUsage("layered tri soups", diskTriSoupCount[0], diskTriSoupCount[0] * sizeof(diskTriSoups[0][0]), sizeof(diskTriSoups[0]), percentPerByte);
	PrintLumpUsage("simple tri soups", diskTriSoupCount[1], 28 * diskTriSoupCount[1], sizeof(diskTriSoups[1]), percentPerByte);
	PrintLumpUsage("lightmaps", numLightBytes / (512 * 1536 * 4), numLightBytes, sizeof(lightBytes), percentPerByte);
	PrintLumpUsage("light grid header", 1, 2 * gridRows + 20, 0, percentPerByte);
	PrintLumpUsage("light grid rows", gridRows, lightGridRowDataUsed, sizeof(lightGridRowData), percentPerByte);
	PrintLumpUsage("light grid points", lightGridEntryCount, lightGridEntryCount * sizeof(lightGridEntries[0]), sizeof(lightGridEntries), percentPerByte);
	PrintLumpUsage("light grid colors", lightGridColorCount, lightGridColorCount * sizeof(lightGridColors[0]), sizeof(lightGridColors), percentPerByte);
	PrintLumpUsage("visibility", -1, numVisBytes, sizeof(visBytes), percentPerByte);
	PrintLumpUsage("portalverts", numPortalVerts, 12 * numPortalVerts, sizeof(dportalVerts), percentPerByte);
	PrintLumpUsage("layered aabbtrees", diskAabbTreeCount[0], 12 * diskAabbTreeCount[0], sizeof(diskAabbTrees[0]), percentPerByte);
	PrintLumpUsage("simple aabbtrees", diskAabbTreeCount[1], 12 * diskAabbTreeCount[1], sizeof(diskAabbTrees[1]), percentPerByte);
	PrintLumpUsage("cells", numCells, numCells * sizeof(dcells[0]), sizeof(dcells), percentPerByte);
	PrintLumpUsage("portals", numPortals, 16 * numPortals, sizeof(dportals), percentPerByte);
	PrintLumpUsage("cullgroups", numCullGroups, 32 * numCullGroups, sizeof(cullGroups[0]), percentPerByte);
	PrintLumpUsage("cullgroupindexes", numCullGroupIndexes, 4 * numCullGroupIndexes, sizeof(cullGroupIndexes), percentPerByte);
	PrintLumpUsage("reflection_probes", numReflectionProbes, numReflectionProbes * sizeof(reflectionProbes[0]), sizeof(reflectionProbes), percentPerByte);
	PrintLumpUsage("primary lights", primaryLightCount, primaryLightCount * sizeof(primaryLights[0]), sizeof(primaryLights), percentPerByte);
	PrintLumpUsage("water cells", numWaterCells, 8 * numWaterCells, 0, percentPerByte);
	PrintLumpUsage("burnable cells", numBurnableCells, 16 * numBurnableCells, sizeof(burnableCells), percentPerByte);
	PrintLumpUsage("burnable cell data", burnableCellDataCount, 32 * burnableCellDataCount, 0, percentPerByte);
	PrintLumpUsage("simple lightmaps", numSimpleLightmapBytes / (512 * 512 * 3), numSimpleLightmapBytes, sizeof(simpleLightmapBytes), percentPerByte);
	PrintLumpUsage("lod chains", numLodChains, 24 * numLodChains, 0, percentPerByte);
	PrintLumpUsage("lod infos", numLodInfos, 12 * numLodInfos, 0, percentPerByte);
	PrintLumpUsage("lod surfaces", numLodSurfaces, 4 * numLodSurfaces, 0, percentPerByte);
	PrintLumpUsage("light regions", lightRegionCount, lightRegionCount, sizeof(lightRegions), percentPerByte);
	PrintLumpUsage("light region hulls", lightRegionHullCount, lightRegionHullCount * sizeof(lightRegionHulls[0]), sizeof(lightRegionHulls), percentPerByte);
	PrintLumpUsage("light region axes", lightRegionAxisCount, 20 * lightRegionAxisCount, sizeof(lightRegionAxes), percentPerByte);
	PrintLumpUsage("2d light grid lights", numLightGrid2dLights, 32 * numLightGrid2dLights, sizeof(lightGrid2dLights), percentPerByte);
	PrintLumpUsage("2d light grid indices", numLightGrid2dIndices, 8 * numLightGrid2dIndices, sizeof(lightGrid2dIndices), percentPerByte);
	PrintLumpUsage("2d light grid points", numLightGrid2dPoints, 24 * numLightGrid2dPoints, sizeof(lightGrid2dPoints), percentPerByte);
	PrintLumpUsage("2d light grid cells", numLightGrid2dCells, 56 * numLightGrid2dCells, sizeof(lightGrid2dCells), percentPerByte);
	PrintLumpUsage("light coronas", numLightCoronas, 32 * numLightCoronas, sizeof(lightCoronas), percentPerByte);
	printf("\n");
	PrintLumpUsage("paths", pathSize != 0, pathSize, sizeof(dpaths), percentPerByte);
}

/*
=============
StripTrailing
=============
*/
void StripTrailing(char *e)
{
	char *s = e + strlen(e) - 1;
	while (s >= e && *s <= 32)
	{
		*s = 0;
		--s;
	}
}

/*
=================
ParseEpair
=================
*/
extern "C" epair_t *ParseEpair(const char *key, const char **data_p)
{
	epair_t *ep = (epair_t *)malloc(sizeof(*ep));
	memset(ep, 0, sizeof(*ep));
	if (strlen(key) >= 31)
		Error("ParseEpair: token '%s' too long", key);
	if (key[strlen(key) - 2] == '\\')
		Error("ParseEpair: key '%s' ends with a '\\'\n", key);
	if (strchr(key, '\n') || strchr(key, '\r'))
		Error("ParseEpair: key '%s' contains a newline character\n", key);
	if (strchr(key, '"'))
		Error("ParseEpair: key '%s' contains a \" character, will cause parsing errors\n", key);
	ep->key = _strdup(key);
	const char *value = Com_ParseOnLine(data_p);
	if (strlen(value) >= 1023)
		Error("ParseEpair: token '%s' too long", value);
	if (value[strlen(value) - 2] == '\\')
		Error("ParseEpair: value '%s' ends with a '\\'\n", value);
	if (strchr(value, '\n') || strchr(value, '\r'))
		Error("ParseEpair: value '%s' contains a newline character (use of '\\' at end of value?)\n", value);
	if (strchr(value, '"'))
		Error("ParseEpair: value '%s' contains a \" character, will cause parsing errors\n", value);
	ep->value = _strdup(value);
	StripTrailing(ep->key);
	StripTrailing(ep->value);
	return ep;
}

/*
================
ParseEntity
================
*/
int ParseEntity(const char **data_p, entity_t *entityList, int *entityCountPtr)
{
	const char *token = Com_Parse(data_p);
	if (!token[0])
		return 0;
	if (strcmp(token, "{"))
		Error("ParseEntity: { not found");
	int entityCount = *entityCountPtr;
	if (entityCount == 65536)
		Error("MAX_MAP_ENTITIES exceeded");
	entity_t *mapent = &entityList[entityCount];
	*entityCountPtr = entityCount + 1;
	for (;;)
	{
		token = Com_Parse(data_p);
		if (!token[0])
			Error("ParseEntity: EOF without closing brace");
		if (!strcmp(token, "}"))
			break;
		epair_t *ep = ParseEpair(token, data_p);
		ep->next = mapent->epairs;
		mapent->epairs = ep;
	}
	return 1;
}

/*
=============
ParseEntities
=============
*/
static void ParseEntities(const char *data, entity_t *entityList, int *entityCountPtr)
{
	*entityCountPtr = 0;
	Com_BeginParseSession("LUMP_ENTITIES");
	while (ParseEntity(&data, entityList, entityCountPtr))
		;
	Com_EndParseSession();
}

/*
=============
ParseEntities
=============
*/
extern "C" void ParseEntities()
{
	ParseEntities(dentdata, entities, &num_entities);
}

/*
================
UnparseEntities

Generates the dentdata string from all the entities
This allows the utilities to add or remove key/value pairs
to the data created by the map editor.
================
*/
void UnparseEntities(void)
{
	char *buf, *end;
	epair_t *ep;
	char line[2048];
	int i;
	char key[1024], value[1024];
	buf = dentdata;
	end = buf;
	*end = 0;
	for (i = 0; i < num_entities; ++i)
	{
		ep = entities[i].epairs;
		if (!ep)
			continue;
		strcat(end, "{\n");
		end += 2;
		for (ep = entities[i].epairs; ep; ep = ep->next)
		{
			strcpy(key, ep->key);
			StripTrailing(key);
			strcpy(value, ep->value);
			StripTrailing(value);
			sprintf(line, "\"%s\" \"%s\"\n", key, value);
			strcat(end, line);
			end += strlen(line);
		}
		strcat(end, "}\n");
		end += 2;
		if (end > buf + 16777216)
			Error("Entity string buffer overflow.  This is caused by too many entities and/or too many key pairs.  Max may need to be increased.");
	}
	iassert(end == buf + strlen( buf ));
	entdatasize = end - buf + 1;
}

/*
=============
SetKeyValue
=============
*/
extern "C" void SetKeyValue(entity_t *entity, const char *key, const char *value)
{
	entity->epairs = EPairList_SetKeyValue(entity->epairs, key, value);
}

/*
=============
EPairList_SetKeyValue
=============
*/
extern "C" epair_t *EPairList_SetKeyValue(epair_t *list, const char *key, const char *value)
{
	for (epair_t *pair = list; pair; pair = pair->next)
	{
		if (!_stricmp(pair->key, key))
		{
			free(pair->value);
			pair->value = _strdup(value);
			return list;
		}
	}
	epair_t *pair = (epair_t *)malloc(sizeof(epair_t));
	pair->next = list;
	pair->key = _strdup(key);
	pair->value = _strdup(value);
	return pair;
}

/*
=============
ValueForKey
=============
*/
static const char *ValueForKey(const epair_t *pair, const char *key)
{
	for (; pair; pair = pair->next)
	{
		if (!_stricmp(pair->key, key))
			return pair->value;
	}
	return "";
}

/*
=============
ResizeLodStorage
=============
*/
inline void ResizeLodStorage(byte **owner, uint bytes)
{
	*owner = (byte *)realloc(*owner, bytes);
}

/*
=============
LoadLodChains
=============
*/
static void LoadLodChains(const BspHeader *header)
{
	GetLumpData(header, LUMP_LODCHAINS, 24, INT_MAX, &numLodChains);
	uint bytes = 24 * numLodChains;
	ResizeLodStorage(&diskLodChains, bytes);
	numLodChains = CopyLump(header, LUMP_LODCHAINS, diskLodChains, 24, bytes);
}

/*
=============
LoadLodInfos
=============
*/
static void LoadLodInfos(const BspHeader *header)
{
	GetLumpData(header, LUMP_LODINFOS, 12, INT_MAX, &numLodInfos);
	uint bytes = 12 * numLodInfos;
	ResizeLodStorage(&diskLodInfos, bytes);
	numLodInfos = CopyLump(header, LUMP_LODINFOS, diskLodInfos, 12, bytes);
}

/*
=============
LoadLodSurfaces
=============
*/
static void LoadLodSurfaces(const BspHeader *header)
{
	GetLumpData(header, LUMP_LODSURFACES, 4, INT_MAX, &numLodSurfaces);
	uint bytes = 4 * numLodSurfaces;
	ResizeLodStorage(&diskLodSurfaces, bytes);
	numLodSurfaces = CopyLump(header, LUMP_LODSURFACES, diskLodSurfaces, 4, bytes);
}

/*
=============
MergeStaticModelLight
=============
*/
static void MergeStaticModelLight(const entity_t *oldEnts, int oldCount, entity_t *newEnt)
{
	iassert(oldEnts);
	iassert(newEnt);
	const char *origin = ValueForKey(newEnt->epairs, "origin");
	const char *model = ValueForKey(newEnt->epairs, "model");
	if (!*origin || !*model)
		return;
	for (int i = 0; i < oldCount; ++i)
	{
		const epair_t *pairs = oldEnts[i].epairs;
		const char *classname = ValueForKey(pairs, "classname");
		if (!strcmp(classname, "misc_model") &&
		    !strcmp(ValueForKey(pairs, "origin"), origin) &&
		    !strcmp(ValueForKey(pairs, "model"), model))
		{
			const char *light = ValueForKey(oldEnts[i].epairs, "gndLt");
			if (*light)
				newEnt->epairs = EPairList_SetKeyValue(newEnt->epairs, "gndLt", light);
			return;
		}
	}
}

/*
=============
MergeBrushModelOrigin
=============
*/
static void MergeBrushModelOrigin(const entity_t *oldEnts, int oldCount, entity_t *newEnt)
{
	iassert(oldEnts);
	iassert(newEnt);
	const char *model = ValueForKey(newEnt->epairs, "model");
	for (int i = 0; i < oldCount; ++i)
	{
		if (!strcmp(ValueForKey(oldEnts[i].epairs, "model"), model))
		{
			const char *origin = ValueForKey(oldEnts[i].epairs, "origin");
			if (*origin)
				newEnt->epairs = EPairList_SetKeyValue(newEnt->epairs, "origin", origin);
			return;
		}
	}
}

/*
=============
MergeOldBspEntityKeys
=============
*/
static void MergeOldBspEntityKeys(const entity_t *oldEnts, int oldCount)
{
	for (int i = 0; i < num_entities; ++i)
	{
		entity_t *entity = &entities[i];
		for (const epair_t *pair = entity->epairs; pair; pair = pair->next)
		{
			if (!strcmp(pair->key, "classname") && !strcmp(pair->value, "misc_model"))
				MergeStaticModelLight(oldEnts, oldCount, entity);
			if (!strcmp(pair->key, "model") && pair->value[0] == '*')
				MergeBrushModelOrigin(oldEnts, oldCount, entity);
		}
	}
}

/*
=============
PrintEntity
=============
*/
extern "C" void PrintEntity(const entity_t *entity)
{
	printf("------- entity %p -------\n", entity);
	for (epair_t *pair = entity->epairs; pair; pair = pair->next)
		printf("%s = %s\n", pair->key, pair->value);
}

/*
=============
FloatForKey
=============
*/
float FloatForKey(const epair_t *pairs, const char *key)
{
	return (float)atof(ValueForKey(pairs, key));
}

/*
=============
IntForKey
=============
*/
int IntForKey(const epair_t *pairs, const char *key)
{
	return atoi(ValueForKey(pairs, key));
}

/*
=============
GetVectorForKey
=============
*/
void GetVectorForKey(const epair_t *pairs, const char *key, float out[3])
{
	const char *value = ValueForKey(pairs, key);
	out[0] = out[1] = out[2] = 0.0f;
	const int count = sscanf(value, "%f %f %f", &out[0], &out[1], &out[2]);
	if (count == 1 || count == 2)
		printf("WARNING: key '%s' with value '%s', when it should be a vector; treating as '%g %g %g'\n",
		       key, value, out[0], out[1], out[2]);
}

/*
=============
GetVectorForKey
=============
*/
void GetVectorForKey(const entity_t *entity, const char *key, float out[3])
{
	const char *value = ValueForKey(entity->epairs, key);
	out[0] = out[1] = out[2] = 0.0f;
	const int count = sscanf(value, "%f %f %f", &out[0], &out[1], &out[2]);
	if (count == 1 || count == 2)
		printf("WARNING: entity %i: key '%s' with value '%s', when it should be a vector; treating as '%g %g %g'\n",
		       (int)(entity - entities), key, value, out[0], out[1], out[2]);
}

/*
=============
SetFileExtensionRoot
=============
*/
extern "C" void SetFileExtensionRoot(const char *root)
{
	iassert(strlen( root ) + strlen( BSP_EXTENSION_SUFFIX ) < ARRAY_COUNT( bspFileExtension ));
	sprintf(bspFileExtension, ".%s" BSP_EXTENSION_SUFFIX, root);
	iassert(strlen( root ) + strlen( PORTAL_EXTENSION_SUFFIX ) < ARRAY_COUNT( prtFileExtension ));
	sprintf(prtFileExtension, ".%s" PORTAL_EXTENSION_SUFFIX, root);
	iassert(strlen( root ) + strlen( POLYFILE_EXTENSION_SUFFIX ) < ARRAY_COUNT( polyFileExtension ));
	sprintf(polyFileExtension, ".%s" POLYFILE_EXTENSION_SUFFIX, root);
}

/*
=============
GetBspFileExtension
=============
*/
extern "C" const char *GetBspFileExtension()
{
	iassert(bspFileExtension[0]);
	return bspFileExtension;
}

/*
=============
GetPrtFileExtension
=============
*/
extern "C" const char *GetPrtFileExtension()
{
	iassert(prtFileExtension[0]);
	return prtFileExtension;
}

/*
=============
GetPolyFileExtension
=============
*/
extern "C" const char *GetPolyFileExtension()
{
	iassert(polyFileExtension[0]);
	return polyFileExtension;
}
