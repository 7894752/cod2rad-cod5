/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "lightgrid.h"
#include "universal/assertive.h"
#include "universal/com_vector.h"
#include "surfaceflags.h"
#include "masked_material.h"
#include "threads.h"
#include "pointlights.h"
#include "cmdlib.h"
#include "q_shared.h"
#include "model_headers/com_math.h"
#include "com_math.h"
#include "geometry.h"
#include "lighting.h"

unsigned int g_firstRegionHull[255];
unsigned int g_firstRegionAxis[255];
enum
{
	GFX_LIGHTGRID_SAMPLE_COUNT = 56
};

float g_gridBasis[GFX_LIGHTGRID_SAMPLE_COUNT][3];

#define DotProduct(x, y) ((x)[0] * (y)[0] + (x)[1] * (y)[1] + (x)[2] * (y)[2])

#define MIN_WORLD_COORD (-131072.0)

enum
{
	MAX_MAP_LIGHTGRID_POINTS = 1048576
};
inline float CosOfSumOfArcCos(float cos0, float cos1);
void EmitDefaultLightGridEntry();
void EmitLightGridEntry(const GridSamplePoint *point);
static unsigned char SameGridPosition(const GridSamplePoint &a, const GridSamplePoint &b);
static void GridSamplePointToWorld(const GridSamplePoint *point, float *out);
static void SetupLightRegions();
static bool PrepareCopyGridPointsFromFile(const char *action, const char *extension, char filename[1024], FILE **stream, unsigned int *count);
static void CopyGridPointsFromFile(
	const char *filename, FILE *stream, unsigned int count);
static long GetGridFileLength(FILE *stream);
static void AllocLightGridPoints(unsigned int count);
static void LoadGridFile();
static void LoadVisCacheLog();
static void AddStaticModelGridPoints();
static bool GridSamplePointSortsBefore(const GridSamplePoint &a, const GridSamplePoint &b);
static GridSamplePoint *FindGridSamplePointInLightGrid(const GridSamplePoint *point);
static bool IsGridPointInOpaqueBrushes(const GridSamplePoint *point, const float origin[3]);
static void RemoveDuplicateGridPoints(unsigned int first);
static void RemoveExcludedGridPoints();
static void InsertIntermediateGridPoints();
static void LoadGridPoints();
static void CheckGridTraces(int threadIndex, const float point[3], unsigned char *needsTrace);
void GatherIncidentEnergyInSpaceForLightFromDir(const float energy[3], const float lightFromDir[3], float incidentEnergy[GFX_LIGHTGRID_SAMPLE_COUNT][3]);
void GatherIncidentEnergyInSpaceForCoincidentLight(const float color[3], float lighting[GFX_LIGHTGRID_SAMPLE_COUNT][3]);
static bool DoesLightRegionHullContainPoint(const DiskLightRegionHull *hull, const DiskLightRegionAxis *axes, const float point[3]);
static bool DoesPrimaryLightRegionContainGridPoint(int index, const float point[3]);
static float DistanceToLightSq(const DiskPrimaryLight *light, const float point[3]);
static void SetPrimaryLightId(GridSamplePoint &point, int lightIndex, const float position[3]);
static void StoreLightingForDir(float lighting[GFX_LIGHTGRID_SAMPLE_COUNT][3], GfxLightGridColors *colors);
static void AddSkyGridSamplePoint();
static void GenerateGridSamples();
static void CalculateClusterMean(
	const GridColorsCluster *cluster, float mean[sizeof(GfxLightGridColors)]);
static void CalculateClusterMeanAndVariance(GridColorsCluster *cluster);
static GridColorsCluster *ChooseClusterToSplit();
static void SplitCluster(GridColorsCluster *cluster);
static void SetLightGridColorsForCluster(
	const GridColorsCluster *cluster, GfxLightGridColors *colors);
static bool CompareLightGridColors(
	const GfxLightGridColors *a, const GfxLightGridColors *b, int *bestError);
static unsigned short AssignLightGridColors(
	const GfxLightGridColors *color, unsigned short guess);
static void GuessLightGridColors(int pointIndex, int);
static void SwapClusters(int a, int b);
static void ImproveLightGridValues(int threadCount);
static unsigned int GetClusterDefaultScore(const GridColorsCluster *cluster);
static void ClusterLightGridValues(int threadCount);
static void EmitEmptyLightGridBlock(unsigned int columns);
static void EmitLightGridBlock(unsigned int columns, const unsigned short bounds[2], const unsigned short rowBounds[2], unsigned int first, unsigned int end);
static void CompressLightGridRow(unsigned int first, unsigned int end, unsigned short rowBounds[2]);
static void EncodeLightGrid();
static bool LightGridPointCanSeeSun(const float point[3]);
static unsigned char ChooseOccludedSunPrimaryLight(const float point[3]);
static void ChoosePrimaryLightForLightGridPoint(GridSamplePoint &point, const float origin[3]);
static void ProcessLightGridPoint(int pointIndex, int threadIndex);
static bool IsPointInSolid(const float point[3]);
static bool IsBadGridPoint(const GridSamplePoint *point);
static void RemoveBadOrDuplicateGridPoints();
static void PrepareLightGridHeaderAndSortPoints();

/*
=============
CosOfSumOfArcCos
=============
*/
inline float CosOfSumOfArcCos(float cos0, float cos1)
{
	float sa = 1.0f - cos0 * cos0;
	float sb = 1.0f - cos1 * cos1;
	return cos0 * cos1 - RadFloatSqrt(sa * sb);
}

/*
=============
GetGridFileLength
=============
*/
static long GetGridFileLength(FILE *stream)
{
	fseek(stream, 0, SEEK_END);
	long size = ftell(stream);
	fseek(stream, 0, SEEK_SET);
	return size;
}

/*
=============
SetupLightRegions
=============
*/
static void SetupLightRegions()
{
	g_firstRegionHull[0] = 0;
	// The first two hull ranges both start at zero.
	g_firstRegionHull[1] = 0;
	for (int i = 1; i < primaryLightCount; ++i)
	{
		g_firstRegionHull[i] = g_firstRegionHull[i - 1] + lightRegions[i - 1];
		g_firstRegionAxis[i] = g_firstRegionAxis[i - 1];
		for (unsigned int hull = g_firstRegionHull[i - 1]; hull != g_firstRegionHull[i]; ++hull)
			g_firstRegionAxis[i] += lightRegionHulls[hull].axisCount;
	}
}

/*
=============
GridSamplePointToWorld
=============
*/
static void GridSamplePointToWorld(const GridSamplePoint *point, float *out)
{
	out[0] = (point->pos[0] - 4096) * 32;
	out[1] = (point->pos[1] - 4096) * 32;
	out[2] = (point->pos[2] - 2048) * 64;
}

/*
=============
OutsideLightRegionSlab
=============
*/
inline bool OutsideLightRegionSlab(float projection, float center, float radius)
{
	return fabs(projection - center) >= radius;
}

/*
=============
PrepareCopyGridPointsFromFile
=============
*/
static bool PrepareCopyGridPointsFromFile(const char *action, const char *extension, char filename[1024], FILE **stream, unsigned int *count)
{
	Com_StripExtension(options.mapFilename, filename);
	strcat(filename, extension);
	*stream = fopen(filename, "rb");
	if (!*stream)
	{
		PrintMsg("Light grid sample point file '%s' not found.\n", filename);
		return false;
	}
	unsigned int size = GetGridFileLength(*stream);
	if (!size || size % sizeof(DiskGridPoint))
	{
		PrintMsg("Ignoring grid logfile '%s': size %i is not a multiple of %i.\n", filename, size, sizeof(GridSamplePoint));
		fclose(*stream);
		return false;
	}
	*count = size / sizeof(DiskGridPoint);
	PrintMsg("%s %i grid points from grid logfile '%s'.\n", action, *count, filename);
	return true;
}

/*
=============
CopyGridPointsFromFile
=============
*/
static void CopyGridPointsFromFile(
	const char *filename, FILE *stream, unsigned int count)
{
	DiskGridPoint *points = new (std::nothrow) DiskGridPoint[count];
	if (!points)
	{
		fclose(stream);
		ErrorMsg("couldn't allocate %.2f MB for the light grid", (float)count * (sizeof(DiskGridPoint) / 1048576.0));
	}
	if (fread(points, sizeof(DiskGridPoint), count, stream) != count)
	{
		fclose(stream);
		ErrorMsg("Error while reading %s", filename);
	}
	fclose(stream);
	for (unsigned int i = 0; i < count; ++i)
	{
		GridSamplePoint &sample = g_lightGridGlob.points[g_lightGridGlob.pointCount++];
		sample.pos[0] = points[i].xyz[0];
		sample.pos[1] = points[i].xyz[1];
		sample.pos[2] = points[i].xyz[2];
		sample.valid = 1;
		sample.colorsIndex = 0;
		sample.primaryLight = 0;
		sample.needsTrace = 0;
	}
	delete[] points;
}

/*
=============
AllocLightGridPoints
=============
*/
static void AllocLightGridPoints(unsigned int count)
{
	char filename[1024];
	FILE *stream;
	unsigned int autoCount;
	bool haveAuto = PrepareCopyGridPointsFromFile("Using", ".grid_auto", filename, &stream, &autoCount);
	if (!haveAuto)
		autoCount = 0;
	g_lightGridGlob.maxPoints = (count + autoCount + 8 * (g_lightGridGlob.staticModelPointCount + 128 * primaryLightCount)) * 5 / 4;
	g_lightGridGlob.points = new (std::nothrow) GridSamplePoint[g_lightGridGlob.maxPoints];
	if (!g_lightGridGlob.points)
		ErrorMsg("couldn't allocate %.2f MB for the light grid", (float)g_lightGridGlob.maxPoints * (sizeof(GridSamplePoint) / 1048576.0));
	if (haveAuto)
		CopyGridPointsFromFile(filename, stream, autoCount);
}

/*
=============
AddStaticModelLightGridSample
=============
*/
void AddStaticModelLightGridSample(const float origin[3])
{
	StaticModelGridPoint *point = new (std::nothrow) StaticModelGridPoint;
	if (!point)
		ErrorMsg("Out of memory on %i bytes for a static model origin\n", sizeof(*point));
	Vec3Copy(origin, point->xyz);
	point->next = g_lightGridGlob.staticModelPoints;
	++g_lightGridGlob.staticModelPointCount;
	g_lightGridGlob.staticModelPoints = point;
}

/*
=============
LoadGridFile
=============
*/
static void LoadGridFile()
{
	char filename[1024];
	FILE *stream;
	unsigned int count;
	if (PrepareCopyGridPointsFromFile("Using", ".grid", filename, &stream, &count))
	{
		AllocLightGridPoints(count);
		CopyGridPointsFromFile(filename, stream, count);
	}
}

/*
=============
LoadVisCacheLog
=============
*/
static void LoadVisCacheLog()
{
	char filename[1024];
	Com_StripExtension(options.mapFilename, filename);
	strcat(filename, ".vclog");
	FILE *stream = fopen(filename, "rb");
	if (!stream)
	{
		PrintMsg("Vis cache logfile '%s' not found; using static model origins only.\n", filename);
		return;
	}
	unsigned int size = GetGridFileLength(stream);
	if (!size || size % sizeof(VisCacheGridRecord))
	{
		PrintMsg("Ignoring vis cache logfile '%s': size %i is not a multiple of %i.\n", filename, size, sizeof(VisCacheGridRecord));
		fclose(stream);
		return;
	}
	int count = size / sizeof(VisCacheGridRecord);
	AllocLightGridPoints(count);
	PrintMsg("Using %i grid points from vis cache logfile '%s'.\n", count, filename);
	for (int i = 0; i < count; ++i)
	{
		VisCacheGridRecord diskPoint;
		if (fread(&diskPoint, sizeof(diskPoint), 1, stream) != 1)
		{
			fclose(stream);
			ErrorMsg("Error while reading %s", filename);
		}
		GridSamplePoint &point = g_lightGridGlob.points[g_lightGridGlob.pointCount++];
		point.pos[0] = diskPoint.xyz[0];
		point.pos[1] = diskPoint.xyz[1];
		point.pos[2] = diskPoint.xyz[2];
		point.valid = true;
		point.colorsIndex = 0;
		point.primaryLight = 0;
		point.needsTrace = 0;
	}
	fclose(stream);
}

/*
=============
AddStaticModelGridPoints
=============
*/
static void AddStaticModelGridPoints()
{
	while (g_lightGridGlob.staticModelPoints)
	{
		const float *origin = g_lightGridGlob.staticModelPoints->xyz;
		StaticModelGridPoint *point = g_lightGridGlob.staticModelPoints;
		g_lightGridGlob.staticModelPoints = g_lightGridGlob.staticModelPoints->next;
		int x = (int)RadFloatFloor((origin[0] - MIN_WORLD_COORD) * (1.0 / 32.0));
		int y = (int)RadFloatFloor((origin[1] - MIN_WORLD_COORD) * (1.0 / 32.0));
		int z = (int)RadFloatFloor((origin[2] - MIN_WORLD_COORD) * (1.0 / 64.0));
		for (int corner = 0; corner < 8; ++corner)
		{
			GridSamplePoint *sample = &g_lightGridGlob.points[g_lightGridGlob.pointCount++];
			sample->pos[0] = x + (corner & 1);
			sample->pos[1] = y + ((corner >> 1) & 1);
			sample->pos[2] = z + ((corner >> 2) & 1);
			sample->valid = true;
			sample->colorsIndex = 0;
			sample->primaryLight = 0;
			sample->needsTrace = 0;
		}
		delete point;
	}
}

/*
=============
GridSamplePointSortsBefore
=============
*/
static bool GridSamplePointSortsBefore(const GridSamplePoint &a, const GridSamplePoint &b)
{
	const int rowAxis = lightGridHeader.rowAxis;
	if (a.pos[rowAxis] < b.pos[rowAxis])
		return true;
	if (a.pos[rowAxis] > b.pos[rowAxis])
		return false;

	const int colAxis = lightGridHeader.colAxis;
	if (a.pos[colAxis] < b.pos[colAxis])
		return true;
	if (a.pos[colAxis] > b.pos[colAxis])
		return false;

	if (a.pos[2] < b.pos[2])
		return true;
	if (a.pos[2] > b.pos[2])
		return false;
	return false;
}

/*
=============
SameGridPosition
=============
*/
static unsigned char SameGridPosition(const GridSamplePoint &a, const GridSamplePoint &b)
{
	if (a.pos[0] != b.pos[0])
		return 0;
	if (a.pos[1] != b.pos[1])
		return 0;
	if (a.pos[2] != b.pos[2])
		return 0;
	return 1;
}

/*
=============
FindGridSamplePointInLightGrid
=============
*/
static GridSamplePoint *FindGridSamplePointInLightGrid(const GridSamplePoint *point)
{
	unsigned int first = 0, last = g_lightGridGlob.pointCount - 1;
	if (GridSamplePointSortsBefore(g_lightGridGlob.points[last], *point))
		return 0;
	while (first != last)
	{
		unsigned int middle = (first + last) / 2;
		if (GridSamplePointSortsBefore(g_lightGridGlob.points[middle], *point))
			first = middle + 1;
		else
			last = middle;
	}
	if (GridSamplePointSortsBefore(*point, g_lightGridGlob.points[first]))
		return 0;
	return &g_lightGridGlob.points[first];
}

/*
=============
IsWorldSpacePointInLightGrid
=============
*/
bool IsWorldSpacePointInLightGrid(const float point[3])
{
	GridSamplePoint grid;
	grid.pos[0] = RadFloatFloor((point[0] - MIN_WORLD_COORD) * (1.0 / 32.0) + 0.5);
	grid.pos[1] = RadFloatFloor((point[1] - MIN_WORLD_COORD) * (1.0 / 32.0) + 0.5);
	grid.pos[2] = RadFloatFloor((point[2] - MIN_WORLD_COORD) * (1.0 / 64.0) + 0.5);
	return FindGridSamplePointInLightGrid(&grid) != 0;
}

/*
=============
FindAdjacentGridPoint
=============
*/
inline GridSamplePoint *FindAdjacentGridPoint(const GridSamplePoint *point, int x, int y, int z)
{
	GridSamplePoint neighbor;
	neighbor.pos[0] = point->pos[0] + x;
	neighbor.pos[1] = point->pos[1] + y;
	neighbor.pos[2] = point->pos[2] + z;
	return FindGridSamplePointInLightGrid(&neighbor);
}

/*
=============
IsGridPointInOpaqueBrushes
=============
*/
static bool IsGridPointInOpaqueBrushes(const GridSamplePoint *point, const float origin[3])
{
	if (IsPointInAnyOpaqueBrush(origin))
		return true;
	bool occupied[2][3];
	memset(occupied, 0, sizeof(occupied));
	for (int z = -1; z <= 1; ++z)
		for (int y = -1; y <= 1; ++y)
			for (int x = -1; x <= 1; ++x)
			{
				if (!x && !y && !z)
					continue;
				if (!FindAdjacentGridPoint(point, x, y, z))
					continue;
				if (x < 0)
					occupied[0][0] = true;
				else if (x > 0)
					occupied[1][0] = true;
				if (y < 0)
					occupied[0][1] = true;
				else if (y > 0)
					occupied[1][1] = true;
				if (z < 0)
					occupied[0][2] = true;
				else if (z > 0)
					occupied[1][2] = true;
			}
	bool tested = false;
	for (int z = 0; z < 2; ++z)
	{
		if (!occupied[z][2])
			continue;
		for (int y = 0; y < 2; ++y)
		{
			if (!occupied[y][1])
				continue;
			for (int x = 0; x < 2; ++x)
			{
				if (!occupied[x][0])
					continue;
				tested = true;
				float sample[3];
				sample[0] = origin[0] + (x ? 0.125f : -0.125f);
				sample[1] = origin[1] + (y ? 0.125f : -0.125f);
				sample[2] = origin[2] + (z ? 0.125f : -0.125f);
				if (!IsPointInAnyOpaqueBrush(sample))
					return false;
			}
		}
	}
	return tested;
}

/*
=============
RemoveDuplicateGridPoints
=============
*/
static void RemoveDuplicateGridPoints(unsigned int first)
{
	unsigned int write = 0;
	do
	{
		g_lightGridGlob.points[write++] = g_lightGridGlob.points[first];
		do
		{
			++first;
		} while (first != g_lightGridGlob.pointCount &&
		         SameGridPosition(g_lightGridGlob.points[first], g_lightGridGlob.points[first - 1]));
	} while (first != g_lightGridGlob.pointCount);
	g_lightGridGlob.pointCount = write;
}

/*
=============
RemoveExcludedGridPoints
=============
*/
static void RemoveExcludedGridPoints()
{
	char filename[1024];
	FILE *stream;
	unsigned int count;
	if (!PrepareCopyGridPointsFromFile("Excluding", ".grid_not", filename, &stream, &count))
		return;
	bool removed = false;
	while (count)
	{
		DiskGridPoint diskPoint;
		if (fread(&diskPoint, sizeof(diskPoint), 1, stream) != 1)
		{
			PrintMsg("unexpected end-of-file in '%s'\n", filename);
			break;
		}
		--count;
		GridSamplePoint key;
		key.pos[0] = diskPoint.xyz[0];
		key.pos[1] = diskPoint.xyz[1];
		key.pos[2] = diskPoint.xyz[2];
		GridSamplePoint *point = FindGridSamplePointInLightGrid(&key);
		if (!point)
			continue;
		GridSamplePoint *replacement;
		if (point == g_lightGridGlob.points)
		{
			replacement = point;
			while (replacement + 1 != g_lightGridGlob.points + g_lightGridGlob.pointCount)
			{
				++replacement;
				if (replacement->pos[0] != key.pos[0] || replacement->pos[1] != key.pos[1] || replacement->pos[2] != key.pos[2])
					break;
			}
		}
		else
		{
			replacement = point - 1;
		}
		*point = *replacement;
		removed = true;
		++point;
		while (point != g_lightGridGlob.points + g_lightGridGlob.pointCount && SameGridPosition(*point, key))
		{
			*point = *replacement;
			++point;
		}
	}
	fclose(stream);
	if (removed)
		RemoveDuplicateGridPoints(0);
}

/*
=============
InsertIntermediateGridPoints
=============
*/
static void InsertIntermediateGridPoints()
{
	unsigned int count = g_lightGridGlob.pointCount;
	unsigned int additional = 0;
	for (unsigned int first = 0; first != count;)
	{
		unsigned int end = first + 1;
		while (end != count && g_lightGridGlob.points[end].pos[0] == g_lightGridGlob.points[first].pos[0]
		       && g_lightGridGlob.points[end].pos[1] == g_lightGridGlob.points[first].pos[1])
			++end;
		additional += g_lightGridGlob.points[end - 1].pos[2] - g_lightGridGlob.points[first].pos[2] + 1 - (end - first);
		first = end;
	}
	if (!additional)
		return;
	if (count + additional > g_lightGridGlob.maxPoints)
		ErrorMsg("Needed to insert too many points. (Attempted: %i, Max: %i) Using 'lightgrid_sky' brushes in the sky where vehicles fly may fix this.", count + additional, g_lightGridGlob.maxPoints);
	unsigned int destination = count + additional;
	while (count)
	{
		unsigned int first = count - 1;
		while (first && g_lightGridGlob.points[first - 1].pos[0] == g_lightGridGlob.points[count - 1].pos[0]
		       && g_lightGridGlob.points[first - 1].pos[1] == g_lightGridGlob.points[count - 1].pos[1])
			--first;
		unsigned short end = g_lightGridGlob.points[first].pos[2] - 1;
		for (unsigned short z = g_lightGridGlob.points[count - 1].pos[2]; z != end; --z)
		{
			GridSamplePoint &point = g_lightGridGlob.points[--destination];
			point.pos[0] = g_lightGridGlob.points[first].pos[0];
			point.pos[1] = g_lightGridGlob.points[first].pos[1];
			point.pos[2] = z;
			point.colorsIndex = 0;
			point.primaryLight = 0;
			point.needsTrace = 0;
			point.valid = g_lightGridGlob.points[count - 1].pos[2] == z;
			if (point.valid)
				--count;
		}
	}
	g_lightGridGlob.pointCount += additional;
}

/*
=============
LoadGridPoints
=============
*/
static void LoadGridPoints()
{
	LoadGridFile();
	if (!g_lightGridGlob.pointCount)
	{
		LoadVisCacheLog();
		if (!g_lightGridGlob.pointCount)
			AllocLightGridPoints(0);
	}
	AddStaticModelGridPoints();
}

/*
=============
IsPointInSolid
=============
*/
static bool IsPointInSolid(const float point[3])
{
	static const float solidTestDirections[6][3] = {
	    {0, 0, -262144.0f}, {0, 0, 262144.0f}, {-262144.0f, 0, 0}, {262144.0f, 0, 0}, {0, -262144.0f, 0}, {0, 262144.0f, 0}};
	TraceWork work;
	for (int i = 0; i < 4; ++i)
		work.input.start[i] = 0.0f;
	for (int i = 0; i < 4; ++i)
		work.input.end[i] = 0.0f;
	for (int i = 0; i < 4; ++i)
		work.input.invDelta[i] = 0.0f;
	for (unsigned int i = 0; i < 6; ++i)
	{
		float start[3];
		Vec3Add(point, solidTestDirections[i], start);
		TraceSetup(point, start, 0, 0, &work);
		TraceWorld(&work);
		const unsigned int hitCount = work.out.uniqueHitCount;
		if (hitCount)
		{
			const TraceHit *lastHit = &work.out.hits[hitCount - 1];
			assertMsg(lastHit->geoType == TRACE_HIT_WORLD_GEO, "%i, %i", lastHit->geoType, TRACE_HIT_WORLD_GEO);
			const LitTriangle *triangle = lastHit->geometry.world;
			unsigned int flags = triangle->material->material->surfaceFlags;
			if (!(flags & SURF_NODRAW) && Vec3Dot(triangle->normal, solidTestDirections[i]) < 0)
				return false;
			if (flags & SURF_SKY)
				return false;
		}
	}
	return true;
}

/*
=============
CheckGridTraces
=============
*/
static void CheckGridTraces(int threadIndex, const float point[3], unsigned char *needsTrace)
{
	*needsTrace = 0;
	for (int corner = 0; corner < 8; ++corner)
	{
		if (NeedToTraceGridPoint(threadIndex, point, corner))
		{
			int mask = 0;
			if (corner & 1)
				mask |= lightGridHeader.rowAxis ? 2 : 4;
			if (corner & 2)
				mask |= lightGridHeader.rowAxis ? 4 : 2;
			if (corner & 4)
				mask |= 1;
			*needsTrace |= 1 << mask;
		}
	}
}

/*
=============
GatherIncidentEnergyInSpaceForLightFromDir
=============
*/
void GatherIncidentEnergyInSpaceForLightFromDir(const float energy[3], const float lightFromDir[3], float incidentEnergy[GFX_LIGHTGRID_SAMPLE_COUNT][3])
{
	for (int i = 0; i < GFX_LIGHTGRID_SAMPLE_COUNT; ++i)
	{
		float scale = Vec3Dot(g_gridBasis[i], lightFromDir);
		if (scale > 0)
			Vec3Mad(incidentEnergy[i], scale, energy, incidentEnergy[i]);
	}
}

/*
=============
GatherIncidentEnergyInSpaceForCoincidentLight
=============
*/
void GatherIncidentEnergyInSpaceForCoincidentLight(const float color[3], float lighting[GFX_LIGHTGRID_SAMPLE_COUNT][3])
{
	for (int i = 0; i < GFX_LIGHTGRID_SAMPLE_COUNT; ++i)
		Vec3Add(lighting[i], color, lighting[i]);
}

/*
=============
DoesLightRegionHullContainPoint
=============
*/
static bool DoesLightRegionHullContainPoint(const DiskLightRegionHull *hull, const DiskLightRegionAxis *axes, const float point[3])
{
	if (OutsideLightRegionSlab(point[0], hull->midpoint[0], hull->halfSize[0]))
		return false;
	if (fabsf(point[1] - hull->midpoint[1]) >= hull->halfSize[1])
		return false;
	if (fabsf(point[2] - hull->midpoint[2]) >= hull->halfSize[2])
		return false;
	if (fabsf(point[0] + point[1] - hull->midpoint[3]) >= hull->halfSize[3])
		return false;
	if (fabsf(point[0] - point[1] - hull->midpoint[4]) >= hull->halfSize[4])
		return false;
	if (fabsf(point[0] + point[2] - hull->midpoint[5]) >= hull->halfSize[5])
		return false;
	if (fabsf(point[0] - point[2] - hull->midpoint[6]) >= hull->halfSize[6])
		return false;
	if (fabsf(point[1] + point[2] - hull->midpoint[7]) >= hull->halfSize[7])
		return false;
	if (fabsf(point[1] - point[2] - hull->midpoint[8]) >= hull->halfSize[8])
		return false;
	unsigned int axisCount = hull->axisCount;
	for (unsigned int i = 0; i < axisCount; ++i)
		if (fabsf(Vec3Dot(axes[i].dir, point) - axes[i].midpoint) >= axes[i].halfSize)
			return false;
	return true;
}

/*
=============
DoesPrimaryLightRegionContainGridPoint
=============
*/
static bool DoesPrimaryLightRegionContainGridPoint(int index, const float point[3])
{
	const DiskPrimaryLight *light = &primaryLights[index];
	float delta[3];
	Vec3Sub(point, light->origin, delta);
	float distanceSq = DotProduct(delta, delta);
	float radiusSq = light->radius * light->radius;
	if (distanceSq >= radiusSq)
		return false;
	if (light->type == 2 && light->rotationLimit > -light->cosHalfFovOuter)
	{
		float cosHalfFov = CosOfSumOfArcCos(light->cosHalfFovOuter, light->rotationLimit);
		if (cosHalfFov >= 0)
		{
			if (DistanceFromConeToPoint(light->origin, light->dir, cosHalfFov, point) > 0)
				return false;
		}
		else
		{
			float projection = DotProduct(delta, light->dir);
			if (projection < cosHalfFov * light->radius)
				return false;
		}
	}
	unsigned char hullCount = lightRegions[index];
	if (!hullCount)
		return true;
	unsigned int hullIndex = g_firstRegionHull[index];
	unsigned int firstAxis = g_firstRegionAxis[index];
	for (unsigned int i = 0; i < hullCount; ++i, ++hullIndex)
	{
		if (DoesLightRegionHullContainPoint(&lightRegionHulls[hullIndex], &lightRegionAxes[firstAxis], delta))
			return true;
		firstAxis += lightRegionHulls[hullIndex].axisCount;
	}
	return false;
}

/*
=============
DistanceToLightSq
=============
*/
static float DistanceToLightSq(const DiskPrimaryLight *light, const float point[3])
{
	if (light->type == 1 || light->type == 0)
		return FLT_MAX;
	return Vec3DistanceSq(light->origin, point);
}

/*
=============
SetPrimaryLightId
=============
*/
static void SetPrimaryLightId(GridSamplePoint &point, int lightIndex, const float position[3])
{
	int currentIndex = point.primaryLight;
	if (!lightIndex)
		return;
	if (!currentIndex)
	{
		point.primaryLight = lightIndex;
		return;
	}
	const DiskPrimaryLight *current = &primaryLights[currentIndex];
	const DiskPrimaryLight *light = &primaryLights[lightIndex];
	if (currentIndex == 255)
		current = &primaryLights[options.sunPrimaryLightIndex];
	if (lightIndex == 255)
		light = &primaryLights[options.sunPrimaryLightIndex];
	int selected;
	if (current->priority > light->priority)
		selected = currentIndex;
	else if (current->priority < light->priority || current->type == 1)
		selected = lightIndex;
	else if (light->type == 1)
		selected = currentIndex;
	else
		selected = DistanceToLightSq(current, position) < DistanceToLightSq(light, position)
		               ? currentIndex
		               : lightIndex;
	point.primaryLight = selected;
}

/*
=============
StoreLightingForDir
=============
*/
static void StoreLightingForDir(float lighting[GFX_LIGHTGRID_SAMPLE_COUNT][3], GfxLightGridColors *colors)
{
	for (int i = 0; i < GFX_LIGHTGRID_SAMPLE_COUNT; ++i)
		GammaCorrectColor(lighting[i]);
	AdjustLightingContrast(GFX_LIGHTGRID_SAMPLE_COUNT, -1, lighting);
	for (int direction = 0; direction < GFX_LIGHTGRID_SAMPLE_COUNT; ++direction)
		for (int color = 0; color < 3; ++color)
			colors->rgb[direction][color] = EncodeFloatInByte(lighting[direction][color] * 0.5);
}

/*
=============
AddSkyGridSamplePoint
=============
*/
static void AddSkyGridSamplePoint()
{
	if (g_lightGridGlob.pointCount == g_lightGridGlob.maxPoints)
		ErrorMsg("Couldn't allocate sky lighting light grid sample");
	GridSamplePoint &point = g_lightGridGlob.points[g_lightGridGlob.pointCount];
	point.pos[0] = 65535;
	point.pos[1] = 65535;
	point.pos[2] = 65535;
	point.valid = false;
	point.colorsIndex = 0;
	point.needsTrace = 0;
	float lighting[GFX_LIGHTGRID_SAMPLE_COUNT][3];
	for (int i = 0; i < GFX_LIGHTGRID_SAMPLE_COUNT; ++i)
		Vec3Copy(options.ambientColor, lighting[i]);
	for (int sample = 0; sample < options.doubleTraces; ++sample)
		if (g_lightGridGlob.sampleDirections[sample][2] > 0)
			GatherIncidentEnergyInSpaceForLightFromDir(g_lightGridGlob.colorScale, g_lightGridGlob.sampleDirections[sample], lighting);
	if (options.sunPrimaryLightIndex)
		point.primaryLight = options.sunPrimaryLightIndex;
	else
	{
		point.primaryLight = 0;
		GatherIncidentEnergyInSpaceForLightFromDir(options.sunColor, options.sunDirection, lighting);
	}
	StoreLightingForDir(lighting, &g_lightGridGlob.colors[g_lightGridGlob.pointCount]);
	++g_lightGridGlob.pointCount;
}

/*
=============
GenerateGridSamples
=============
*/
static void GenerateGridSamples()
{
	g_lightGridGlob.sampleDirections = new (std::nothrow) float[options.doubleTraces][3];
	if (!g_lightGridGlob.sampleDirections)
		ErrorMsg("Couldn't allocate %i bytes for grid trace directions", sizeof(*g_lightGridGlob.sampleDirections) * options.doubleTraces);
	for (int i = 0; i < options.doubleTraces; ++i)
	{
		float u = rand() / (RAND_MAX + 1.0);
		float v = rand() / (RAND_MAX + 1.0);
		PointOnSphereFromUniformDeviates(u, v, g_lightGridGlob.sampleDirections[i]);
	}
	int basisIndex = 0;
	for (int z = 0; z < 4; ++z)
	{
		float direction[3];
		direction[2] = z * (2.0f / 3.0f) - 1.0;
		for (int y = 0; y < 4; ++y)
		{
			direction[1] = y * (2.0f / 3.0f) - 1.0;
			for (int x = 0; x < 4; ++x)
				if (x < 1 || x > 2 || y < 1 || y > 2 || z <= 0 || z >= 3)
				{
					direction[0] = x * (2.0f / 3.0f) - 1.0;
					Vec3NormalizeTo(direction, g_gridBasis[basisIndex++]);
				}
		}
	}
	UniformPointsOnSphere(options.doubleTraces, g_lightGridGlob.sampleDirections, sizeof(g_lightGridGlob.sampleDirections[0]));
}

/*
=============
CalculateClusterMean
=============
*/
static void CalculateClusterMean(
	const GridColorsCluster *cluster, float mean[sizeof(GfxLightGridColors)])
{
	unsigned int sums[sizeof(GfxLightGridColors)];
	memset(sums, 0, sizeof(sums));
	for (unsigned int i = 0; i < cluster->count; ++i)
	{
		const unsigned char *color = &g_lightGridGlob.colors[g_lightGridGlob.colorMapping[cluster->first + i]].rgb[0][0];
		for (unsigned int channel = 0; channel < sizeof(GfxLightGridColors); ++channel)
			sums[channel] += color[channel];
	}
	unsigned int channel = 0;
	float count = float(cluster->count);
	for (; channel < sizeof(GfxLightGridColors); ++channel)
		mean[channel] = sums[channel] / count;
}

/*
=============
CalculateClusterMeanAndVariance
=============
*/
static void CalculateClusterMeanAndVariance(GridColorsCluster *cluster)
{
	float mean[sizeof(GfxLightGridColors)], variance[sizeof(GfxLightGridColors)];
	CalculateClusterMean(cluster, mean);
	memset(variance, 0, sizeof(variance));
	for (unsigned int i = 0; i < cluster->count; ++i)
	{
		const unsigned char *color = &g_lightGridGlob.colors[g_lightGridGlob.colorMapping[cluster->first + i]].rgb[0][0];
		for (unsigned int channel = 0; channel < sizeof(GfxLightGridColors); ++channel)
		{
			float delta = float(color[channel]) - mean[channel];
			variance[channel] += delta * delta;
		}
	}
	cluster->maxDeviation = -FLT_MAX;
	unsigned int channel = 0;
	float count = float(cluster->count);
	for (; channel < sizeof(GfxLightGridColors); ++channel)
	{
		float deviation = ::sqrt(variance[channel] / count);
		if (deviation > cluster->maxDeviation)
		{
			cluster->splitValue = mean[channel];
			cluster->splitChannel = channel;
			cluster->maxDeviation = deviation;
		}
	}
}

/*
=============
ChooseClusterToSplit
=============
*/
static GridColorsCluster *ChooseClusterToSplit()
{
	unsigned int best = 0;
	for (unsigned int i = 1; i < g_lightGridGlob.clusterCount; ++i)
		if (g_lightGridGlob.clusters[best].maxDeviation < g_lightGridGlob.clusters[i].maxDeviation)
			best = i;
	return &g_lightGridGlob.clusters[best];
}

/*
=============
SplitCluster
=============
*/
static void SplitCluster(GridColorsCluster *cluster)
{
	unsigned int first;
	if (cluster->maxDeviation > 0.0f)
	{
		first = cluster->first;
		unsigned int last = first + cluster->count - 1;
		do
		{
			for (;;)
			{
				const unsigned char *color = &g_lightGridGlob.colors[g_lightGridGlob.colorMapping[first]].rgb[0][0];
				int intensity = color[cluster->splitChannel];
				if (cluster->splitValue < intensity)
				{
					for (;;)
					{
						const unsigned char *color = &g_lightGridGlob.colors[g_lightGridGlob.colorMapping[last]].rgb[0][0];
						int intensity = color[cluster->splitChannel];
						if (cluster->splitValue > intensity)
						{
							unsigned int savedColorIndex = g_lightGridGlob.colorMapping[first];
							g_lightGridGlob.colorMapping[first] = g_lightGridGlob.colorMapping[last];
							g_lightGridGlob.colorMapping[last] = savedColorIndex;
							++first;
							--last;
							break;
						}
						--last;
						if (first > last)
							break;
					}
					break;
				}
				++first;
				if (first > last)
					break;
			}
		} while (first <= last);
	}
	else
	{
		first = cluster->first + (cluster->count + 1) / 2;
	}
	GridColorsCluster *other = &g_lightGridGlob.clusters[g_lightGridGlob.clusterCount++];
	other->first = first;
	other->count = cluster->first + cluster->count - first;
	cluster->count = first - cluster->first;
	CalculateClusterMeanAndVariance(other);
	CalculateClusterMeanAndVariance(cluster);
}

/*
=============
SetLightGridColorsForCluster
=============
*/
static void SetLightGridColorsForCluster(
	const GridColorsCluster *cluster, GfxLightGridColors *colors)
{
	float mean[sizeof(GfxLightGridColors)];
	CalculateClusterMean(cluster, mean);
	unsigned char *rgb = colors->rgb[0];
	for (unsigned int i = 0; i < sizeof(GfxLightGridColors); ++i)
		rgb[i] = (unsigned char)(mean[i] + 0.5);
}

/*
=============
CompareLightGridColors
=============
*/
static bool CompareLightGridColors(
	const GfxLightGridColors *a, const GfxLightGridColors *b, int *bestError)
{
	int error = 0;
	for (int i = 0; i < GFX_LIGHTGRID_SAMPLE_COUNT; ++i)
		for (int channel = 0; channel < 3; ++channel)
		{
			int delta = a->rgb[i][channel] - b->rgb[i][channel];
			error += delta * delta;
			if (error >= *bestError)
				return false;
		}
	*bestError = error;
	return true;
}

/*
=============
AssignLightGridColors
=============
*/
static unsigned short AssignLightGridColors(
	const GfxLightGridColors *color, unsigned short guess)
{
	int error = INT_MAX;
	CompareLightGridColors(color, &g_lightGridGlob.colors[guess], &error);
	if (!error)
		return guess;
	unsigned short best = guess;
	unsigned int count = g_lightGridGlob.clusterCount;
	for (unsigned short i = 0; i < count; ++i)
		if (CompareLightGridColors(color, &g_lightGridGlob.colors[i], &error))
		{
			best = i;
			if (!error)
				break;
		}
	return best;
}

/*
=============
GuessLightGridColors
=============
*/
static void GuessLightGridColors(int pointIndex, int)
{
	unsigned short &colorsIndex = g_lightGridGlob.points[pointIndex].colorsIndex;
	colorsIndex = AssignLightGridColors(&g_lightGridGlob.colors[pointIndex], colorsIndex);
}

/*
=============
SwapClusters
=============
*/
static void SwapClusters(int a, int b)
{
	GfxLightGridColors colors = lightGridColors[a];
	lightGridColors[a] = lightGridColors[b];
	lightGridColors[b] = colors;
	GridColorsCluster cluster = g_lightGridGlob.clusters[a];
	g_lightGridGlob.clusters[a] = g_lightGridGlob.clusters[b];
	g_lightGridGlob.clusters[b] = cluster;
	for (unsigned int i = 0; i < g_lightGridGlob.pointCount; ++i)
	{
		if (g_lightGridGlob.points[i].colorsIndex == a)
			g_lightGridGlob.points[i].colorsIndex = (unsigned short)b;
		else if (g_lightGridGlob.points[i].colorsIndex == b)
			g_lightGridGlob.points[i].colorsIndex = (unsigned short)a;
	}
}

/*
=============
ImproveLightGridValues
=============
*/
static void ImproveLightGridValues(int threadCount)
{
	unsigned int (*sums)[sizeof(GfxLightGridColors)] = new (std::nothrow) unsigned int[g_lightGridGlob.clusterCount][sizeof(GfxLightGridColors)];
	unsigned int sumsSize = g_lightGridGlob.clusterCount * sizeof(*sums);
	if (!sums)
		ErrorMsg("Couldn't allocate %i bytes for light grid color sums", sumsSize);
	memset(sums, 0, sumsSize);
	unsigned int *counts = new (std::nothrow) unsigned int[g_lightGridGlob.clusterCount];
	if (!counts)
		ErrorMsg("Couldn't allocate %i bytes for light grid color counts", options.mask * sizeof(*counts));
	memset(counts, 0, g_lightGridGlob.clusterCount * sizeof(*counts));
	BeginProgress("Improving quantization...");
	ForEachQuantum(g_lightGridGlob.pointCount, GuessLightGridColors, threadCount);
	EndProgress();
	for (unsigned int point = 0; point < g_lightGridGlob.pointCount; ++point)
	{
		++counts[g_lightGridGlob.points[point].colorsIndex];
		unsigned int *sum = sums[g_lightGridGlob.points[point].colorsIndex];
		const unsigned char *colorValues = &g_lightGridGlob.colors[point].rgb[0][0];
		for (unsigned int color = 0; color < sizeof(GfxLightGridColors); ++color)
			sum[color] += colorValues[color];
	}
	unsigned int cluster = 0;
	while (cluster < (unsigned int)lightGridColorCount)
	{
		if (!counts[cluster])
		{
			--lightGridColorCount;
			counts[cluster] = counts[lightGridColorCount];
			memcpy(sums[cluster], sums[lightGridColorCount], sizeof(*sums));
			for (unsigned int point = 0; point < g_lightGridGlob.pointCount; ++point)
				if (g_lightGridGlob.points[point].colorsIndex == lightGridColorCount)
					g_lightGridGlob.points[point].colorsIndex = cluster;
		}
		else
		{
			unsigned int *sum = sums[cluster];
			unsigned char *colorValues = lightGridColors[cluster].rgb[0];
			for (unsigned int color = 0; color < sizeof(GfxLightGridColors); ++color)
				colorValues[color] = (counts[cluster] / 2 + sum[color]) / counts[cluster];
			++cluster;
		}
	}
	delete[] counts;
	delete[] sums;
}

/*
=============
GetClusterDefaultScore
=============
*/
static unsigned int GetClusterDefaultScore(const GridColorsCluster *cluster)
{
	unsigned int score = 0;
	for (unsigned int i = 0; i < cluster->count; ++i)
	{
		unsigned int point = g_lightGridGlob.colorMapping[cluster->first + i];
		if (point == g_lightGridGlob.pointCount - 1)
			return 0;
		if (g_lightGridGlob.points[point].primaryLight == options.sunPrimaryLightIndex)
			++score;
	}
	return score;
}

/*
=============
ClusterLightGridValues
=============
*/
static void ClusterLightGridValues(int threadCount)
{
	g_lightGridGlob.colorMapping = new (std::nothrow) unsigned int[g_lightGridGlob.pointCount];
	if (!g_lightGridGlob.colorMapping)
		ErrorMsg("Couldn't allocate %i bytes for light grid color mapping", g_lightGridGlob.pointCount * sizeof(*g_lightGridGlob.colorMapping));
	g_lightGridGlob.clusters = new (std::nothrow) GridColorsCluster[options.mask];
	if (!g_lightGridGlob.clusters)
		ErrorMsg("Couldn't allocate %i bytes for light grid colors", options.mask * sizeof(*g_lightGridGlob.clusters));
	for (unsigned int i = 0; i < g_lightGridGlob.pointCount; ++i)
		g_lightGridGlob.colorMapping[i] = i;
	g_lightGridGlob.clusterCount = 1;
	g_lightGridGlob.clusters[0].first = 0;
	g_lightGridGlob.clusters[0].count = g_lightGridGlob.pointCount;
	CalculateClusterMeanAndVariance(&g_lightGridGlob.clusters[0]);
	unsigned int clusterCount = g_lightGridGlob.clusterCount;
	while (clusterCount < (unsigned int)options.mask)
	{
		GridColorsCluster *cluster = ChooseClusterToSplit();
		if (cluster->maxDeviation <= options.gridMaxColorError && clusterCount >= 2)
			break;
		SplitCluster(cluster);
		clusterCount = g_lightGridGlob.clusterCount;
	}
	unsigned int bestCluster = 0, bestScore = 0;
	for (unsigned int i = 0; i < clusterCount; ++i)
	{
		GridColorsCluster *cluster = &g_lightGridGlob.clusters[i];
		for (unsigned int j = cluster->first; j < cluster->first + cluster->count; ++j)
			g_lightGridGlob.points[g_lightGridGlob.colorMapping[j]].colorsIndex = i;
		SetLightGridColorsForCluster(cluster, &lightGridColors[i]);
		unsigned int score = GetClusterDefaultScore(cluster);
		if (bestScore < score)
		{
			bestScore = score;
			bestCluster = i;
		}
		clusterCount = g_lightGridGlob.clusterCount;
	}
	SwapClusters(0, bestCluster);
	SwapClusters(1, g_lightGridGlob.points[g_lightGridGlob.pointCount - 1].colorsIndex);
	lightGridColorCount = g_lightGridGlob.clusterCount;
	if (options.improveGridQuantization)
		ImproveLightGridValues(threadCount);
	delete[] g_lightGridGlob.clusters;
	g_lightGridGlob.clusters = 0;
	delete[] g_lightGridGlob.colorMapping;
	g_lightGridGlob.colorMapping = 0;
	--g_lightGridGlob.pointCount;
}

/*
=============
EmitEmptyLightGridBlock
=============
*/
static void EmitEmptyLightGridBlock(unsigned int columns)
{
	while (columns > 255)
	{
		lightGridRowData[lightGridRowDataUsed] = 255;
		lightGridRowData[lightGridRowDataUsed + 1] = 0;
		lightGridRowDataUsed += 2;
		columns -= 255;
	}
	lightGridRowData[lightGridRowDataUsed] = (unsigned char)columns;
	lightGridRowData[lightGridRowDataUsed + 1] = 0;
	lightGridRowDataUsed += 2;
}

/*
=============
EmitDefaultLightGridEntry
=============
*/
void EmitDefaultLightGridEntry()
{
	GfxLightGridEntry &entry = lightGridEntries[lightGridEntryCount];
	entry.colorsIndex = 0;
	entry.primaryLightIndex = (unsigned char)options.sunPrimaryLightIndex;
	entry.needsTrace = 0;
	++lightGridEntryCount;
}

/*
=============
EmitLightGridEntry
=============
*/
void EmitLightGridEntry(const GridSamplePoint *point)
{
	GfxLightGridEntry *entry = lightGridEntries + lightGridEntryCount;
	entry->colorsIndex = point->colorsIndex;
	entry->primaryLightIndex = point->primaryLight;
	entry->needsTrace = point->needsTrace;
	++lightGridEntryCount;
}

/*
=============
EmitLightGridBlock
=============
*/
static void EmitLightGridBlock(unsigned int columns, const unsigned short bounds[2], const unsigned short rowBounds[2], unsigned int first, unsigned int end)
{
	unsigned int height = bounds[1] - bounds[0] + 1;
	if (height > 255)
		ErrorMsg("light grid vertical variation is too extreme");
	unsigned int point = first;
	for (unsigned int column = 0; column < columns; ++column)
		for (unsigned int z = 0; z < height; ++z)
		{
			if (g_lightGridGlob.points[point].pos[2] == g_lightGridGlob.points[first].pos[2] + z)
				EmitLightGridEntry(&g_lightGridGlob.points[point++]);
			else
				EmitDefaultLightGridEntry();
		}
	unsigned int offset = bounds[0] - rowBounds[0];
	bool wide = rowBounds[1] - rowBounds[0] + 1 > 255;
	do
	{
		int count;
		if ((int)columns > 255)
			count = 255;
		else
			count = columns;
		lightGridRowData[lightGridRowDataUsed] = count;
		lightGridRowData[lightGridRowDataUsed + 1] = height;
		lightGridRowData[lightGridRowDataUsed + 2] = offset;
		lightGridRowDataUsed += 3;
		if (wide)
			lightGridRowData[lightGridRowDataUsed++] = offset >> 8;
		columns -= count;
	} while (columns);
}

/*
=============
CompressLightGridRow
=============
*/
static void CompressLightGridRow(unsigned int first, unsigned int end, unsigned short rowBounds[2])
{
	LightGridRowHeader header;
	header.firstColumn = g_lightGridGlob.points[first].pos[lightGridHeader.colAxis];
	header.columnCount = g_lightGridGlob.points[end - 1].pos[lightGridHeader.colAxis] - header.firstColumn + 1;
	header.minZ = rowBounds[0];
	header.zCount = rowBounds[1] - header.minZ + 1;
	header.firstEntry = lightGridEntryCount;
	memcpy(lightGridRowData + lightGridRowDataUsed, &header, sizeof(header));
	lightGridRowDataUsed += sizeof(header);
	unsigned int blockFirst = 0;
	unsigned short blockBounds[2] = {65535, 0};
	unsigned short blockColumn = 65535, blockColumns = 0;
	unsigned int point = first;
	while (point != end)
	{
		unsigned short column = g_lightGridGlob.points[point].pos[lightGridHeader.colAxis];
		unsigned int next = point + 1;
		while (next != end && g_lightGridGlob.points[next].pos[lightGridHeader.colAxis] == column)
			++next;
		unsigned short bounds[2] = {g_lightGridGlob.points[point].pos[2], g_lightGridGlob.points[next - 1].pos[2]};
		if (column == blockColumn + blockColumns && bounds[0] == blockBounds[0] && bounds[1] == blockBounds[1] && blockColumns < 255)
			++blockColumns;
		else
		{
			if (blockColumns)
			{
				EmitLightGridBlock(blockColumns, blockBounds, rowBounds, blockFirst, point);
				if (column != blockColumn + blockColumns)
					EmitEmptyLightGridBlock(column - blockColumn - blockColumns);
			}
			blockFirst = point;
			blockBounds[0] = bounds[0];
			blockBounds[1] = bounds[1];
			blockColumn = column;
			blockColumns = 1;
		}
		point = next;
	}
	EmitLightGridBlock(blockColumns, blockBounds, rowBounds, blockFirst, end);
	lightGridRowDataUsed = (lightGridRowDataUsed + 3) & ~3;
}

/*
=============
EncodeLightGrid
=============
*/
static void EncodeLightGrid()
{
	unsigned int first = 0;
	while (first < g_lightGridGlob.pointCount)
	{
		const GridSamplePoint *point = &g_lightGridGlob.points[first];
		unsigned short row = point->pos[lightGridHeader.rowAxis];
		unsigned short bounds[2] = {point->pos[2], point->pos[2]};
		unsigned int count = 1;
		while (first + count < g_lightGridGlob.pointCount)
		{
			point = &g_lightGridGlob.points[first + count];
			if (point->pos[lightGridHeader.rowAxis] != row)
				break;
			unsigned short height = point->pos[2];
			if (bounds[0] > height)
				bounds[0] = height;
			if (bounds[1] < height)
				bounds[1] = height;
			++count;
		}
		row -= lightGridHeader.mins[lightGridHeader.rowAxis];
		lightGridHeader.rowDataStart[row] = (unsigned int)lightGridRowDataUsed >> 2;
		CompressLightGridRow(first, first + count, bounds);
		first += count;
	}
}

/*
=============
IsBadGridPoint
=============
*/
static bool IsBadGridPoint(const GridSamplePoint *point)
{
	float origin[3];
	GridSamplePointToWorld(point, origin);
	if (IsPointOutsideMapBounds(origin) ||
	    IsGridPointInOpaqueBrushes(point, origin) || IsPointUnderGround(origin))
		return true;
	if (IsPointInSolid(origin))
		return true;
	return false;
}

/*
=============
LightGridPointCanSeeSun
=============
*/
static bool LightGridPointCanSeeSun(const float point[3])
{
	float start[3], end[3];
	TraceWork work;
	for (int i = 0; i < 4; ++i)
		work.input.start[i] = 0.0f;
	for (int i = 0; i < 4; ++i)
		work.input.end[i] = 0.0f;
	for (int i = 0; i < 4; ++i)
		work.input.invDelta[i] = 0.0f;
	Vec3Mad(point, 0.125f, options.sunDirection, end);
	Vec3Mad(point, 262144.0f, options.sunDirection, start);
	TraceSetup(end, start, 0, 0, &work);
	TraceWorld(&work);
	if (!work.out.uniqueHitCount)
		return true;
	const LitTriangle *triangle = work.out.hits[work.out.uniqueHitCount - 1].geometry.world;
	if (triangle->material->material->surfaceFlags & SURF_SKY)
		return true;
	return false;
}

/*
=============
ProcessLightGridPoint
=============
*/
static void ProcessLightGridPoint(int pointIndex, int threadIndex)
{
	float origin[3];
	GridSamplePointToWorld(&g_lightGridGlob.points[pointIndex], origin);
	float lighting[GFX_LIGHTGRID_SAMPLE_COUNT][3];
	for (int i = 0; i < GFX_LIGHTGRID_SAMPLE_COUNT; ++i)
		Vec3Copy(options.ambientColor, lighting[i]);
	for (int sample = 0; sample < options.doubleTraces; ++sample)
	{
		WeightedSample samples[4];
		int sampleCount;
		const float *sampleDirection = g_lightGridGlob.sampleDirections[sample];
		TraceHitResult traceResult = FindLightingSamplesAndNormalFromPointInDirWithLength(origin, sampleDirection, 262144.0f, true, samples, &sampleCount, 0, 0);
		if (traceResult < TRACE_SKY)
			continue;
		if (traceResult == TRACE_SKY)
			GatherIncidentEnergyInSpaceForLightFromDir(g_lightGridGlob.colorScale, g_lightGridGlob.sampleDirections[sample], lighting);
		else
		{
			for (int i = 0; i < sampleCount; ++i)
			{
				LightingSampleVars *state = samples[i].sample->vars;
				float color[3];
				WeightedTraceProduct(color, state);
				float sampleWeight = samples[i].weight;
				float scale = sampleWeight * g_lightGridGlob.sampleScale;
				Vec3Scale(color, scale, color);
				GatherIncidentEnergyInSpaceForLightFromDir(color, g_lightGridGlob.sampleDirections[sample], lighting);
			}
		}
	}
	g_lightGridGlob.points[pointIndex].primaryLight = 0;
	bool canSeeSun = LightGridPointCanSeeSun(origin);
	if (canSeeSun && options.sunPrimaryLightIndex)
		SetPrimaryLightId(g_lightGridGlob.points[pointIndex], options.sunPrimaryLightIndex, origin);
	ChoosePrimaryLightForLightGridPoint(g_lightGridGlob.points[pointIndex], origin);
	int primaryLight = g_lightGridGlob.points[pointIndex].primaryLight;
	if (canSeeSun && primaryLight != options.sunPrimaryLightIndex)
		GatherIncidentEnergyInSpaceForLightFromDir(options.sunColor, options.sunDirection, lighting);
	int count = pointLightGlob.lightCount;
	for (int light = 0; light < count; ++light)
	{
		float direction[3], color[3];
		LightInfluenceType influence = PointLightEvaluatePoint(primaryLight, light, origin, 0, 0, 0, direction, color, 0);
		if (influence == LIGHT_INFLUENCE_DIRECT)
			GatherIncidentEnergyInSpaceForLightFromDir(color, direction, lighting);
		else if (influence == LIGHT_INFLUENCE_COINCIDENT)
			GatherIncidentEnergyInSpaceForCoincidentLight(color, lighting);
	}
	StoreLightingForDir(lighting, &g_lightGridGlob.colors[pointIndex]);
	CheckGridTraces(threadIndex, origin, &g_lightGridGlob.points[pointIndex].needsTrace);
}

/*
=============
ChoosePrimaryLightForLightGridPoint
=============
*/
static void ChoosePrimaryLightForLightGridPoint(GridSamplePoint &point, const float origin[3])
{
	for (int lightIndex = options.sunPrimaryLightIndex + 1; lightIndex < primaryLightCount; ++lightIndex)
	{
		if (DoesPrimaryLightRegionContainGridPoint(lightIndex, origin))
			SetPrimaryLightId(point, lightIndex, origin);
	}
	if (!point.primaryLight)
		SetPrimaryLightId(point, ChooseOccludedSunPrimaryLight(origin), origin);
}

/*
=============
ChooseOccludedSunPrimaryLight
=============
*/
static unsigned char ChooseOccludedSunPrimaryLight(const float point[3])
{
	float mins[3], maxs[3], sample[3];
	mins[0] = point[0] - 16.0;
	mins[1] = point[1] - 16.0;
	mins[2] = point[2] - 32.0;
	maxs[0] = point[0] + 16.0;
	maxs[1] = point[1] + 16.0;
	maxs[2] = point[2] + 32.0;
	for (sample[2] = mins[2]; sample[2] <= maxs[2]; sample[2] += 16.0)
		for (sample[1] = mins[1]; sample[1] <= maxs[1]; sample[1] += 8.0)
			for (sample[0] = mins[0]; sample[0] <= maxs[0]; sample[0] += 8.0)
				if (LightGridPointCanSeeSun(sample))
					return 255;
	return 0;
}

/*
=============
RemoveBadOrDuplicateGridPoints
=============
*/
static void RemoveBadOrDuplicateGridPoints()
{
	unsigned int first = 0;
	int firstGood = -1;
	while (first < g_lightGridGlob.pointCount)
	{
		unsigned int next = first + 1;
		while (next < g_lightGridGlob.pointCount && SameGridPosition(g_lightGridGlob.points[first], g_lightGridGlob.points[next]))
			++next;
		if (IsBadGridPoint(&g_lightGridGlob.points[first]))
		{
			if (firstGood != -1)
				for (unsigned int i = first; i < next; ++i)
					g_lightGridGlob.points[i] = g_lightGridGlob.points[first - 1];
		}
		else if (firstGood == -1)
			firstGood = next - 1;
		first = next;
	}
	if (firstGood == -1)
		g_lightGridGlob.pointCount = 0;
	else
		RemoveDuplicateGridPoints(firstGood);
}

/*
=============
PrepareLightGridHeaderAndSortPoints
=============
*/
static void PrepareLightGridHeaderAndSortPoints()
{
	lightGridHeader.maxs[2] = 0;
	if (!g_lightGridGlob.pointCount)
	{
		lightGridHeader.mins[0] = 0;
		lightGridHeader.mins[1] = 0;
		lightGridHeader.mins[2] = 0;
		lightGridHeader.maxs[0] = 0;
		lightGridHeader.maxs[1] = 0;
		return;
	}
	lightGridHeader.mins[0] = 65535;
	lightGridHeader.mins[1] = 65535;
	lightGridHeader.mins[2] = 65535;
	lightGridHeader.maxs[0] = 0;
	lightGridHeader.maxs[1] = 0;
	for (unsigned int i = 0; i < g_lightGridGlob.pointCount; ++i)
	{
		for (int axis = 0; axis < 3; ++axis)
		{
			if (lightGridHeader.mins[axis] > g_lightGridGlob.points[i].pos[axis])
				lightGridHeader.mins[axis] = g_lightGridGlob.points[i].pos[axis];
			if (lightGridHeader.maxs[axis] < g_lightGridGlob.points[i].pos[axis])
				lightGridHeader.maxs[axis] = g_lightGridGlob.points[i].pos[axis];
		}
	}
	if (lightGridHeader.maxs[1] - lightGridHeader.mins[1] < lightGridHeader.maxs[0] - lightGridHeader.mins[0])
	{
		lightGridHeader.rowAxis = 1;
		lightGridHeader.colAxis = 0;
	}
	else
	{
		lightGridHeader.rowAxis = 0;
		lightGridHeader.colAxis = 1;
	}
	memset(lightGridHeader.rowDataStart, 255, sizeof(lightGridHeader.rowDataStart));
	std::sort(g_lightGridGlob.points, g_lightGridGlob.points + g_lightGridGlob.pointCount, GridSamplePointSortsBefore);
}

/*
=============
CalculateLightGrid
=============
*/
void CalculateLightGrid(int threadCount)
{
	lightGridColorCount = 0;
	lightGridEntryCount = 0;
	lightGridRowDataUsed = 0;
	LoadGridPoints();
	PrepareLightGridHeaderAndSortPoints();
	RemoveBadOrDuplicateGridPoints();
	RemoveExcludedGridPoints();
	PrepareLightGridHeaderAndSortPoints();
	InsertIntermediateGridPoints();
	if (!g_lightGridGlob.pointCount)
		return;
	if (g_lightGridGlob.pointCount > MAX_MAP_LIGHTGRID_POINTS)
		ErrorMsg("Need %i light grid sample points, but the limit is %i\n", g_lightGridGlob.pointCount, MAX_MAP_LIGHTGRID_POINTS);
	if (lightGridHeader.maxs[0] > 8192 || lightGridHeader.maxs[1] > 8192 || lightGridHeader.maxs[2] > 4096)
		ErrorMsg("light grid extends past world bounds");
	GenerateGridSamples();
	Vec3Scale(options.skyColor, 4.0 / options.doubleTraces, g_lightGridGlob.colorScale);
	g_lightGridGlob.sampleScale = 4.0 / options.doubleTraces;
	g_lightGridGlob.colors = new (std::nothrow) GfxLightGridColors[g_lightGridGlob.pointCount + 1];
	if (!g_lightGridGlob.colors)
		ErrorMsg("Couldn't allocate %i bytes to hold light grid colors", (g_lightGridGlob.pointCount + 1) * sizeof(GfxLightGridColors));
	SetupLightRegions();
	BeginProgress("Calculating light grid...");
	ForEachQuantum(g_lightGridGlob.pointCount, ProcessLightGridPoint, threadCount);
	EndProgress();
	AddSkyGridSamplePoint();
	PrintMsg("----------------------------------------\nQuantizing light grid colors...\n");
	ClusterLightGridValues(threadCount);
	PrintMsg("----------------------------------------\nEncoding light grid...\n");
	EncodeLightGrid();
	delete[] g_lightGridGlob.colors;
}
