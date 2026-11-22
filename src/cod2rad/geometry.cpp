/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include <windows.h>
#include "lighting_globals.h"
#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>
#include <new>
#include <intrin.h>
#include "cmdline.h"
#include "lightgrid_types.h"
#include "lighting_public.h"
#include "materials.h"
#include "masked_material.h"
#include "geometry.h"
#include "universal/assertive.h"
#include "com_math.h"
#include "q_round.h"
#include "polylib.h"
#include "linearmapping.h"
#include "surfaceflags.h"
#include "universal/com_vector.h"
#include "model_headers/trace_extents_inlines.h"
#include "bsp_local.h"
#include "lighting.h"
#include "compile.h"

typedef void(*AreaCallback)(float, const float[2], const float[][2], int, void *, int);


#define VectorScale(a, b, c)   \
	{                          \
		(c)[0] = (b) * (a)[0]; \
		(c)[1] = (b) * (a)[1]; \
		(c)[2] = (b) * (a)[2]; \
	}

enum
{
	MAX_MAP_TRIANGLES = 0x60000,
	MAX_MAP_DRAW_VERTS = 0x90000
};


enum
{
	MAX_VERTS_PER_POLY = 10
};
void ForEach2dArea(float buffers[][MAX_VERTS_PER_POLY + 4][2], int, int, int, float, float, float, float, AreaCallback, void *);
static int CompareAxialLimits(const void *, const void *);

// The BSP stores these lumps as raw bytes.

struct GeometryGlobals
{
	int triangleCount;
	LitTriangle triangles[MAX_MAP_TRIANGLES];
	unsigned int vertexCount;
	vec3_t worldSpaceXyz[MAX_MAP_DRAW_VERTS];
	vec3_t mins;
	vec3_t maxs;
	orientation_t modelOrientation[0x3FFF];
	int triRefCount;
	int triRefCapacity;
	LitTriangle **triangleRefs;
	int bspNodeCount;
	LightingBspNode *bspNodes;
	int bspLeafCount;
	LightingBspLeaf *bspLeaves;
	int sampleSubdivision;
	AreaCallback sampleCallback;
	int *firstBrushSide;
	SmallHunk hunk[4];
	float supersampleAlphaOffset[31][2];
	float *triangleMins;
	float *triangleMaxs;
	float *trianglePlanes;
};

GeometryGlobals geoGlob;


static bool DeriveTriangleNormal(LitTriangle *triangle);
static void GetTriangleVert(unsigned int vertex, const orientation_t *orientation);
static bool TriangleHasDegenerateLightmapCoords(const LitTriangle *triangle);
static void AddSingleTriangle(const DiskTriangleSoup *surf, int modelIndex, const orientation_t *orientation, const MaskedMaterial *material, int triangleIndex);
static int AddInvisibleOpaqueVert(const float xyz[3], const float st[2]);
static bool MaterialAlphaIsOpaque(const MaskedMaterial *material, const float st[2]);
static unsigned int SampleAlpha(const MaskedMaterial *material, const float st0[2], const float st1[2], const float st2[2], float inverseDet, const float edge1[3], const float edge0[3], float bary0, float bary1, const TraceInput *input, unsigned int sampleMask);
static void AddTraceHit(TraceHitGeoType type, TraceHitGeo geometry, const MaskedMaterial *material, float fraction, float baryNumer0, float baryNumer1, float sampleScale, float determinant, const float edge1[3], const float edge0[3], const float st0[2], const float st1[2], const float st2[2], TraceWork *work);
static void TracePointThroughTriangle(LitTriangle *triangle, TraceWork *work);
static void TraceWalk_r(int nodeIndex, double startFraction, double endFraction, TraceWork *work);
static bool IsPointInBrush(const float point[3], unsigned int brushIndex);
static int AabbOnPlaneSide(const Aabb *box, const float normal[3], float dist);
static int ClassifyTriangle(const LitTriangle *tri, const float plane[4], float epsilon);
static void GetTriBoundsOnAxis(const LitTriangle *triangle, int axis, float bounds[2]);
static int ChooseAxialSplitPlane(const LitTriangle *triangles[], int triCount, float plane[4]);
static bool ChooseBspSplitPlane(const LitTriangle *triangles[], int count, float plane[4]);
static int MakeBspLeaf(const LitTriangle *triangles[], int count);
static int SortTriListOnPlaneSide(const float plane[4], float epsilon, int side, const LitTriangle *triangles[], int count);
static int ExtendBsp_r(int index, const LitTriangle *triangles[], int count);
static void CompleteBsp();
static void CopyBspNode(dnode_t *dnode, LightingBspNode *bspNode);
static void InitialBsp();
static void ForEachAreaInTriangle(LitTriangle *triangle, int subdivisionCount, AreaCallback callback, void *userData);
static void AddAreaToLightingSample(float area, const float centroid[2], const float[][2], int, void *user, int);
static void LookupTextureColor(float area, const float center[2], const float points[][2], int count, void *userData, int threadIndex);
static void GetAverageTextureColor(const SampleColorThreadData *data, const float polygon[][2], int pointCount, float color[3]);
static float GetClampedAreaX2(float areaX2, float maxAreaX2);
static void AddColorToLightingSample(float area, const float center[2], const float points[][2], int count, void *userData, int threadIndex);
static void MakeBasisOrthonormal(float basis[3][3]);
static void GetVectorFromCoords(const VectorFromCoordinates *mapping, const float coords[2], float output[3]);
static void SuppressLightingSubSample(LightingSubSample *subsample, float area, float subarea);
static void FindLightingTransfersFromSample(float area, const float center[2], const float polygon[][2], int pointCount, void *opaque, int sampleIndex);
static void AddLightingAreaForTri(int triangleIndex, int);
static void SetColorForTri(int triangleIndex, int threadIndex);
static bool GetTextureToWorldMappings(LitTriangle *triangle, TransferThreadData *data);
static void ForEachLightTransfer(int triangleIndex, int threadIndex, int subdivision, AreaCallback callback);
static void GetTransfersForTri(int triangleIndex, int threadIndex);
static void ForEachLightmapPixel(int triangleIndex, int);
static bool DoesTriangleOverlapAxis(float p0, float p1, float p2, float radius);
static bool DoesTriangleIntersectBox(const LitTriangle *triangle, const Aabb *bounds);
static int FindLeafTrianglesInBox(LitTriangle *triangles[], int count, const Aabb *box, const LitTriangle *out[], int outCount, int maxCount);
static int FindTrianglesInBox_r(int index, const Aabb *box, const LitTriangle *out[], int count, int maxCount);
static GridBspNode *GridBsp_NewNode(GridBspNode *parent, const LitTriangle *triangles[], int count, SmallHunk *hunk);
static GridBspNode *GridBsp_BuildTree_r(GridBspNode *parent, const LitTriangle *triangles[], int count, SmallHunk *hunk);
static void GridBsp_FilterPortalWindingToLeafLinks_r(GridBspNode *node0, GridBspNode *node1, winding_t *winding, SmallHunk *hunk);
static void GetLitTriangleSidePlane(const LitTriangle *tri, int ptIndexPrev, int ptIndex, float sidePlane[4]);
static void GridBsp_FindLinksForWinding_r(GridBspNode *node, int triangleIndex, winding_t *winding, SmallHunk *hunk);
static winding_t *GridBsp_MakeNodeWinding(const GridBspNode *node, const Aabb *aabb);
static void GridBsp_FindLinks_r(GridBspNode *node, const Aabb *bounds, SmallHunk *hunk);
static bool GridBsp_HasPath(GridBspNode *from, GridBspNode *to, int stamp);
static GridBspNode *GridBsp_LeafForPoint(GridBspNode *node, const float point[3]);
static bool IsPointBelowMap(const float point[3]);
bool IsPointAboveMap(const float point[3]);
static void GetLitTrianglePlane(const LitTriangle *triangle, float *plane);
static void AabbCorner(const float midpoint[3], const float halfSize[3], int index, float out[3]);
static void *SmallHunk_Alloc(unsigned int bytes, SmallHunk *hunk);
static void TraceLeafTriangles(TraceWork *work, LitTriangle **triangles, int count);
static int GetTriangleSplitCost(const LitTriangle **triangles, int count, const float plane[4], float epsilon, bool allowUnbalanced);
void TracePointThroughWorld(const float start[3], const float end[3], TraceWork *work);
static void InitializeAlphaSampleOffsets();
static int AddUniqueTriangle(const LitTriangle *triangle, const LitTriangle **triangles, int count);
static int FindTrianglesInBox(const Aabb *box, const LitTriangle **out, int maxCount);

static int GetPartitionCost(const int sides[4]);

static bool MaterialHasShadowGeometry(const MaskedMaterial *material);
static bool GridBsp_HasLink(GridBspNode *node0, GridBspNode *node1);

/*
=============
DeriveTriangleNormal
=============
*/
static bool DeriveTriangleNormal(LitTriangle *triangle)
{
	const float *a = geoGlob.worldSpaceXyz[triangle->indices[0]], *b = geoGlob.worldSpaceXyz[triangle->indices[1]], *c = geoGlob.worldSpaceXyz[triangle->indices[2]];
	float ab[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
	float ac[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
	float *normal = triangle->normal;
	normal[0] = ac[1] * ab[2] - ac[2] * ab[1];
	normal[1] = ac[2] * ab[0] - ab[2] * ac[0];
	normal[2] = ab[1] * ac[0] - ac[1] * ab[0];
	return Vec3Normalize(normal) != 0.0f;
}

/*
=============
AabbCorner
=============
*/
static void AabbCorner(const float midpoint[3], const float halfSize[3], int index, float out[3])
{
	out[0] = midpoint[0] + ((index & 1) ? -halfSize[0] : halfSize[0]);
	out[1] = midpoint[1] + ((index & 2) ? -halfSize[1] : halfSize[1]);
	out[2] = midpoint[2] + ((index & 4) ? -halfSize[2] : halfSize[2]);
}

/*
=============
GetTriangleVert
=============
*/
static void GetTriangleVert(unsigned int vertex, const orientation_t *orientation)
{
	const float *in = diskGfxVertices[0][vertex].xyz;
	float *out = geoGlob.worldSpaceXyz[vertex];
	OrientationPosToWorldPos(orientation, in, out);
	AddPointToBounds(out, geoGlob.mins, geoGlob.maxs);
}

/*
=============
I_fabs
=============
*/
inline float I_fabs(float val)
{
	return (float)fabs(val);
}

/*
=============
SmallHunk_Alloc
=============
*/
static void *SmallHunk_Alloc(unsigned int bytes, SmallHunk *hunk)
{
	if (hunk->used + bytes > hunk->capacity)
		ErrorMsg("Small hunk ran out of memory attempting to alloc %d bytes", bytes);
	byte *allocation = hunk->base + hunk->used;
	hunk->used += bytes;
	return allocation;
}

/*
=============
TriangleHasDegenerateLightmapCoords
=============
*/
static bool TriangleHasDegenerateLightmapCoords(const LitTriangle *triangle)
{
	if (Vec2Compare(diskGfxVertices[0][triangle->indices[0]].lmapCoord,
	                diskGfxVertices[0][triangle->indices[1]].lmapCoord))
		return true;
	if (Vec2Compare(diskGfxVertices[0][triangle->indices[1]].lmapCoord,
	                diskGfxVertices[0][triangle->indices[2]].lmapCoord))
		return true;
	if (Vec2Compare(diskGfxVertices[0][triangle->indices[2]].lmapCoord,
	                diskGfxVertices[0][triangle->indices[0]].lmapCoord))
		return true;
	return false;
}

/*
=============
AddSingleTriangle
=============
*/
static void AddSingleTriangle(const DiskTriangleSoup *surf, int modelIndex, const orientation_t *orientation, const MaskedMaterial *material, int triangleIndex)
{
	LitTriangle *triangle = &geoGlob.triangles[geoGlob.triangleCount];
	triangle->material = material;
	triangle->modelIndex = modelIndex;
	iassert((surf->primaryLightIndex >= 0 && surf->primaryLightIndex < primaryLightCount) || surf->primaryLightIndex == 0);
	triangle->primaryLightIndex = surf->primaryLightIndex;
	triangle->lightmapIndex = surf->lightmapIndex;
	triangle->castsShadow = surf->castsShadow;
	if (triangle->lightmapIndex != LIGHTMAP_NONE)
		RegisterLightmap(triangle->lightmapIndex);
	const unsigned short *indices = drawIndexes[0] + surf->firstIndex;
	for (int corner = 0; corner < 3; ++corner)
	{
		triangle->indices[corner] = surf->firstVertex + indices[3 * triangleIndex + corner];
		GetTriangleVert(triangle->indices[corner], orientation);
	}
	if (DeriveTriangleNormal(triangle))
		++geoGlob.triangleCount;
}

/*
=============
AddTriangles
=============
*/
void AddTriangles(const DiskTriangleSoup *surf, int modelIndex, const orientation_t *orientation)
{
	iassert(modelIndex >= 0 && modelIndex < ARRAY_COUNT( geoGlob.modelOrientation ));
	geoGlob.modelOrientation[modelIndex] = *orientation;
	int i;
	const char *mtlName = dshaders[surf->materialIndex].name;
	if (*mtlName == '*')
	{
		int materialIndex = 0;
		for (i = 1; isdigit(mtlName[i]); ++i)
			materialIndex = materialIndex * 10 + mtlName[i] - '0';
		mtlName = dshaders[materialIndex].name;
	}
	iassert(mtlName[0] != '*');
	const MaskedMaterial *material = RegisterMaskedMaterial(mtlName, 4);
	int count = surf->indexCount / 3;
	for (i = 0; i < count; ++i)
		AddSingleTriangle(surf, modelIndex, orientation, material, i);
}

/*
=============
AddInvisibleOpaqueVert
=============
*/
static int AddInvisibleOpaqueVert(const float xyz[3], const float st[2])
{
	unsigned int vertCount = geoGlob.vertexCount;
	unsigned int originalCount = diskVertCount[0];
	unsigned int first;
	if (vertCount - 2000 > originalCount)
		first = vertCount - 2000;
	else
		first = originalCount;
	for (unsigned int vertex = vertCount - 1; vertex >= first; --vertex)
	{
		if (Vec3Compare(xyz, geoGlob.worldSpaceXyz[vertex]) &&
		    Vec2Compare(st, diskGfxVertices[0][vertex].texCoord))
			return vertex;
	}
	if (geoGlob.vertexCount == MAX_MAP_DRAW_VERTS)
		ErrorMsg("MAX_MAP_DRAW_VERTS (%i) exceeded.  The BSP has %i verts for visible geometry, leaving only %i verts for invisible shadow casters.", geoGlob.vertexCount, diskVertCount[0], geoGlob.vertexCount - diskVertCount[0]);
	if (geoGlob.triangleCount == MAX_MAP_TRIANGLES)
		ErrorMsg("MAX_MAP_TRIANGLES (%i) exceeded.  The BSP has %i triangles for visible geometry, leaving only %i triangles for invisible shadow casters.", MAX_MAP_TRIANGLES, MAX_MAP_TRIANGLES, 0);
	unsigned int vertex = geoGlob.vertexCount;
	++geoGlob.vertexCount;
	Vec3Copy(xyz, geoGlob.worldSpaceXyz[vertex]);
	Vec3Copy(xyz, diskGfxVertices[0][vertex].xyz);
	float *texCoord = diskGfxVertices[0][vertex].texCoord;
	texCoord[0] = st[0];
	texCoord[1] = st[1];
	diskGfxVertices[0][vertex].lmapCoord[0] = 0;
	diskGfxVertices[0][vertex].lmapCoord[1] = 0;
	Vec3Set(diskGfxVertices[0][vertex].normal, 0.0f, 0.0f, 1.0f);
	Vec3Set(diskGfxVertices[0][vertex].tangent, 1.0f, 0.0f, 0.0f);
	Vec3Set(diskGfxVertices[0][vertex].binormal, 0.0f, 1.0f, 0.0f);
	diskGfxVertices[0][vertex].color = 0xffffffffu;
	return vertex;
}

/*
=============
MaterialHasShadowGeometry
=============
*/
static bool MaterialHasShadowGeometry(const MaskedMaterial *material)
{
	if (!(material->material->surfaceFlags & SURF_SKY))
	{
		if (material->material->surfaceFlags & SURF_NOCASTSHADOW)
			return false;
		if ((material->material->alphaState & ALPHA_TEST_MASK) != ALPHA_TEST_DISABLE && !material->alphaMask)
			return false;
	}
	return true;
}

/*
=============
AddInvisibleOpaqueTriangle
=============
*/
void AddInvisibleOpaqueTriangle(const MaskedMaterial *material, const float xyz0[3], const float xyz1[3], const float xyz2[3], const float st0[2], const float st1[2], const float st2[2])
{
	if (!MaterialHasShadowGeometry(material))
		return;
	LitTriangle *triangle = &geoGlob.triangles[geoGlob.triangleCount];
	triangle->indices[0] = AddInvisibleOpaqueVert(xyz0, st0);
	triangle->indices[1] = AddInvisibleOpaqueVert(xyz1, st1);
	triangle->indices[2] = AddInvisibleOpaqueVert(xyz2, st2);
	triangle->material = material;
	triangle->modelIndex = 0;
	triangle->primaryLightIndex = 0;
	triangle->lightmapIndex = 31;
	if (DeriveTriangleNormal(triangle))
		++geoGlob.triangleCount;
}

/*
=============
MaterialAlphaIsOpaque
=============
*/
static bool MaterialAlphaIsOpaque(const MaskedMaterial *material, const float st[2])
{
	int x = RoundToInt(st[0] * material->maskWidth) & (material->maskWidth - 1);
	int y = RoundToInt(st[1] * material->maskHeight) & (material->maskHeight - 1);
	int index = x + y * material->maskWidth;
	byte mask = (byte)(1u << (index & 7));
	if (material->alphaMask[index >> 3] & mask)
		return true;
	return false;
}

/*
=============
Vec2MadMad
=============
*/
inline void Vec2MadMad(const float origin[2], float k0, const float dir0[2], float k1, const float dir1[2], float out[2])
{
	out[0] = k0 * dir0[0] + origin[0] + k1 * dir1[0];
	out[1] = k0 * dir0[1] + origin[1] + k1 * dir1[1];
}

/*
=============
SampleAlpha
=============
*/
static unsigned int SampleAlpha(const MaskedMaterial *material, const float st0[2], const float st1[2], const float st2[2], float inverseDet, const float edge1[3], const float edge0[3], float bary0, float bary1, const TraceInput *input, unsigned int sampleMask)
{
	float delta0[2], delta1[2];
	Vec2Sub(st1, st0, delta0);
	Vec2Sub(st2, st0, delta1);
	float center[2];
	Vec2MadMad(st0, bary0, delta0, bary1, delta1, center);
	if (!input->supersampleAlpha)
		return MaterialAlphaIsOpaque(material, center) ? sampleMask : 0;
	float scale = Vec3Dot(input->sampleCross0, edge0) * -inverseDet;
	Vec2Scale(delta0, scale, delta0);
	scale = Vec3Dot(input->sampleCross1, edge1) * inverseDet;
	Vec2Scale(delta1, scale, delta1);
	unsigned int opaqueMask = 0, bit = 1;
	for (int sample = 0; sample < options.supersampleAlphaCount; ++sample, bit <<= 1)
	{
		if (sampleMask & bit)
		{
			float st[2];
			Vec2MadMad(center, geoGlob.supersampleAlphaOffset[sample][0], delta0, geoGlob.supersampleAlphaOffset[sample][1], delta1, st);
			if (MaterialAlphaIsOpaque(material, st))
				opaqueMask |= bit;
		}
	}
	return opaqueMask;
}

/*
=============
InitializeAlphaSampleOffsets
=============
*/
static void InitializeAlphaSampleOffsets()
{
	UniformPointsInCircle(options.supersampleAlphaCount, geoGlob.supersampleAlphaOffset, sizeof(geoGlob.supersampleAlphaOffset[0]));
}

/*
=============
AddTraceHit
=============
*/
static void AddTraceHit(TraceHitGeoType type, TraceHitGeo geometry, const MaskedMaterial *material, float fraction, float baryNumer0, float baryNumer1, float sampleScale, float determinant, const float edge1[3], const float edge0[3], const float st0[2], const float st1[2], const float st2[2], TraceWork *work)
{
	unsigned int index = work->out.uniqueHitCount;
	while (index > 0 && work->out.hits[index - 1].fraction > fraction)
	{
		work->out.hits[index] = work->out.hits[index - 1];
		--index;
	}
	TraceHit *hit = &work->out.hits[index];
	hit->geoType = type;
	hit->geometry = geometry;
	float bary0 = -baryNumer0 / determinant;
	hit->barycentric[0] = bary0;
	float bary1 = baryNumer1 / determinant;
	hit->barycentric[1] = bary1;
	hit->fraction = fraction;
	unsigned int available = ((1u << options.supersampleAlphaCount) - 1u);
	for (unsigned int i = 0; i < index; ++i)
		available &= ~work->out.hits[i].sampleMask;
	if (!available)
		return;
	if (!material->alphaMask)
	{
		hit->sampleMask = available;
		work->out.fraction = fraction;
		work->out.uniqueHitCount = index + 1;
		return;
	}
	unsigned int mask = SampleAlpha(material, st0, st1, st2, sampleScale / determinant, edge1, edge0, bary0, bary1, &work->input, available);
	unsigned int remainingMask = ~mask;
	available &= remainingMask;
	unsigned int write = index + (mask != 0);
	hit->sampleMask = mask;
	for (index = write; index <= work->out.uniqueHitCount; ++index)
	{
		work->out.hits[index].sampleMask &= remainingMask;
		if (work->out.hits[index].sampleMask)
		{
			work->out.hits[write++] = work->out.hits[index];
			available &= ~work->out.hits[index].sampleMask;
			if (!available)
				break;
		}
	}
	work->out.uniqueHitCount = write;
}

/*
=============
TracePointThroughTriangle
=============
*/
static void TracePointThroughTriangle(LitTriangle *triangle, TraceWork *work)
{
	float denominator = Vec3Dot(work->input.delta, triangle->normal);
	float sign = 1;
	if (denominator >= 0)
	{
		denominator = -denominator;
		sign = -1;
	}
	float offset[3];
	const unsigned int vertex0 = triangle->indices[0];
	const float *vertex = geoGlob.worldSpaceXyz[vertex0];
	Vec3Sub(vertex, work->input.start, offset);
	float distance = Vec3Dot(offset, triangle->normal) * sign;
	if (distance > 0 || denominator * work->out.fraction >= distance)
		return;
	float cross[3], edge0[3], edge1[3];
	Vec3Cross(work->input.delta, offset, cross);
	const unsigned int vertex1 = triangle->indices[1];
	Vec3Sub(vertex, geoGlob.worldSpaceXyz[vertex1], edge0);
	float u = Vec3Dot(edge0, cross) * sign;
	if (u > 0)
		return;
	const unsigned int vertex2 = triangle->indices[2];
	Vec3Sub(vertex, geoGlob.worldSpaceXyz[vertex2], edge1);
	float v = Vec3Dot(edge1, cross) * sign;
	if (v < 0)
		return;
	float normal[3];
	Vec3Cross(edge1, edge0, normal);
	float determinant = Vec3Dot(work->input.delta, normal) * sign;
	if (u - v < determinant)
		return;
	const float *st[3] = {
	    diskGfxVertices[0][vertex0].texCoord,
	    diskGfxVertices[0][vertex1].texCoord,
	    diskGfxVertices[0][vertex2].texCoord};
	TraceHitGeo geometry;
	geometry.world = triangle;
	AddTraceHit(TRACE_HIT_WORLD_GEO, geometry, triangle->material, distance / denominator, v, u, sign, determinant,
	            edge0, edge1, st[0], st[1], st[2], work);
}

/*
=============
SweepPointThroughModelTriangle
=============
*/
void SweepPointThroughModelTriangle(const ModelCollisionTri *triangle, bool flipped, TraceWork *work)
{
	float normal[3], offset[3], cross[3];
	Vec3Cross(triangle->edge1, triangle->edge0, normal);
	float determinant = Vec3Dot(work->input.delta, normal);
	float sign = 1.0f;
	if (determinant >= 0)
	{
		determinant = -determinant;
		sign = -1.0f;
	}
	Vec3Sub(triangle->origin, work->input.start, offset);
	float distance = Vec3Dot(normal, offset) * sign;
	if (distance > 0 || determinant >= distance)
		return;
	Vec3Cross(work->input.delta, offset, cross);
	float u = Vec3Dot(cross, triangle->edge0) * sign;
	if (u > 0 || determinant > u)
		return;
	float v = Vec3Dot(cross, triangle->edge1) * sign;
	if (v < 0 || u - v < determinant)
		return;
	TraceHitGeo geometry;
	geometry.modelFlipped = flipped;
	AddTraceHit(TRACE_HIT_MODEL_GEO, geometry, triangle->material, distance / determinant, v, u, sign, determinant,
	            triangle->edge0, triangle->edge1, triangle->uv[0], triangle->uv[1], triangle->uv[2], work);
}

/*
=============
TraceLeafTriangles
=============
*/
static void TraceLeafTriangles(TraceWork *work, LitTriangle **triangles, int count)
{
	for (int i = 0; i < count; i++)
		TracePointThroughTriangle(triangles[i], work);
}

/*
=============
TraceWalk_r
=============
*/
static void TraceWalk_r(int nodeIndex, double startFraction, double endFraction, TraceWork *work)
{
	if (nodeIndex < 0)
	{
		if (nodeIndex != -1)
		{
			const LightingBspLeaf *bspLeaf = &geoGlob.bspLeaves[-nodeIndex - 2];
			iassert(bspLeaf->triCount >= 0);
			TraceLeafTriangles(work, geoGlob.triangleRefs + bspLeaf->firstTriangle, bspLeaf->triCount);
		}
		return;
	}
	const LightingBspNode *node = &geoGlob.bspNodes[nodeIndex];
	double start = Vec3Dot(work->input.start, node->normal) - node->dist;
	double end = Vec3Dot(work->input.end, node->normal) - node->dist;
	double delta = start - end;
	if (delta == 0.0)
	{
		TraceWalk_r(node->children[start > 0.0 ? 0 : 1], startFraction, endFraction, work);
		return;
	}
	double fraction = start / delta;
	if (fraction < startFraction)
	{
		TraceWalk_r(node->children[end > 0.0 ? 0 : 1], startFraction, endFraction, work);
		return;
	}
	int side;
	if (start >= 0.0)
		side = 0;
	else
		side = 1;
	if (fraction > endFraction)
	{
		TraceWalk_r(node->children[side], startFraction, endFraction, work);
		return;
	}
	TraceWalk_r(node->children[side], startFraction, fraction, work);
	if (work->out.fraction <= fraction)
		return;
	TraceWalk_r(node->children[1 - side], fraction, endFraction, work);
}

/*
=============
IsPointAboveMap
=============
*/
bool IsPointAboveMap(const float point[3])
{
	TraceWork trace;
	float end[3];
	ClearTraceExtents(&trace);
	end[0] = point[0];
	end[1] = point[1];
	end[2] = point[2] + 262144.0;
	TracePointThroughWorld(point, end, &trace);
	if (!trace.out.uniqueHitCount)
		return true;
	if (trace.out.hits[trace.out.uniqueHitCount - 1].geometry.world->material->material->surfaceFlags & SURF_SKY)
		return true;
	return false;
}

/*
=============
IsPointBelowMap
=============
*/
static bool IsPointBelowMap(const float point[3])
{
	TraceWork trace;
	float end[3];
	ClearTraceExtents(&trace);
	end[0] = point[0];
	end[1] = point[1];
	end[2] = point[2] - 262144.0;
	TracePointThroughWorld(point, end, &trace);
	if (!trace.out.uniqueHitCount)
		return true;
	const TraceHit *lastHit = &trace.out.hits[trace.out.uniqueHitCount - 1];
	assertMsg(lastHit->geoType == TRACE_HIT_WORLD_GEO, "%i, %i", lastHit->geoType, TRACE_HIT_WORLD_GEO);
	const MaterialInfoRaw *material = lastHit->geometry.world->material->material;
	if (material->surfaceFlags & SURF_SKY)
		return true;
	if (material->contents == CONTENTS_SOLID && (material->surfaceFlags & SURF_NODRAW))
		return true;
	return false;
}

/*
=============
TracePointThroughWorld
=============
*/
void TracePointThroughWorld(const float start[3], const float end[3], TraceWork *work)
{
	TraceSetup(start, end, 0, 0, work);
	TraceWalk_r(0, 0.0, 1.0, work);
}

/*
=============
TraceWorld
=============
*/
void TraceWorld(TraceWork *trace)
{
	TraceWalk_r(0, 0.0, 1.0, trace);
}

/*
=============
TraceSetup
=============
*/
void TraceSetup(const float start[3], const float end[3], const float tangent[3], const float binormal[3], TraceWork *work)
{
	TraceInput &input = work->input;
	Vec3Copy(start, input.start);
	Vec3Copy(end, input.end);
	Vec3Sub(end, start, input.delta);
	CM_CalcTraceExtents(&input);
	input.supersampleAlpha = options.supersampleAlphaCount > 1 && tangent && binormal;
	if (input.supersampleAlpha)
	{
		double radians = rand();
		radians *= 6.2831855f / 32768.0;
		float angle = float(radians);
		float s, c;
		SinCos(angle, &s, &c);
		vec3_t rotatedBasis[2];
		vec3_t &rotatedTangent = rotatedBasis[0];
		Vec3ScaleMad(c, tangent, -s, binormal, rotatedTangent);
		Vec3ScaleMad(s, tangent, c, binormal, rotatedBasis[1]);
		vec3_t &firstCross = input.sampleCross0;
		vec3_t &secondCross = input.sampleCross1;
		const float *delta = input.delta;
		Vec3Cross(delta, rotatedTangent, firstCross);
		Vec3Cross(delta, rotatedBasis[1], secondCross);
	}
	work->out.uniqueHitCount = 0;
	work->out.fraction = 1.0f;
}

/*
=============
GetHitWeightFromSampleMask
=============
*/
float GetHitWeightFromSampleMask(unsigned int sampleMask)
{
	if (sampleMask == ((1u << options.supersampleAlphaCount) - 1u))
		return 1.0f;
	iassert(sampleMask);
	unsigned int count = 0;
	do
	{
		++count;
		sampleMask &= 0x7fffffffu >> CountLeadingZeros(sampleMask);
	} while (sampleMask);
	return (float)count / options.supersampleAlphaCount;
}

/*
=============
GetTraceVisibility
=============
*/
float GetTraceVisibility(const TraceOutput *output)
{
	unsigned int mask = ((1u << options.supersampleAlphaCount) - 1u);
	for (unsigned int i = 0; i < output->uniqueHitCount; i++)
		mask &= ~output->hits[i].sampleMask;
	if (!mask)
		return 0.0f;
	return GetHitWeightFromSampleMask(mask);
}

/*
=============
IsPointOutsideMapBounds
=============
*/
bool IsPointOutsideMapBounds(const float point[3])
{
	return PointInBounds(point, geoGlob.mins, geoGlob.maxs) == 0;
}

/*
=============
IsPointInBrush
=============
*/
static bool IsPointInBrush(const float point[3], unsigned int brushIndex)
{
	const DiskBrushSide *side = dbrushsides + geoGlob.firstBrushSide[brushIndex];
	if (point[0] < side[0].axialDistance + 0.1f || point[0] > side[1].axialDistance - 0.1f ||
	    point[1] < side[2].axialDistance + 0.1f || point[1] > side[3].axialDistance - 0.1f ||
	    point[2] < side[4].axialDistance + 0.1f || point[2] > side[5].axialDistance - 0.1f)
		return false;
	for (int i = 6; i < dbrushes[brushIndex].numSides; i++)
	{
		const DiskPlane *plane = &dplanes[side[i].planeIndex];
		float dot = Vec3Dot(plane->normal, point);
		if (dot - plane->dist > -0.1f)
			return false;
	}
	return true;
}

/*
=============
IsPointInAnyOpaqueBrush
=============
*/
bool IsPointInAnyOpaqueBrush(const float point[3])
{
	int nodeIndex = 0;
	while (nodeIndex >= 0)
	{
		const DiskPlane *plane = &dplanes[dnodes[nodeIndex].planeIndex];
		int side;
		if (Vec3Dot(point, plane->normal) >= plane->dist)
			side = 0;
		else
			side = 1;
		nodeIndex = dnodes[nodeIndex].children[side];
	}
	int leafIndex = -1 - nodeIndex;
	unsigned int firstBrush = dleafs[leafIndex].firstLeafBrush;
	unsigned int brushCount = dleafs[leafIndex].leafBrushCount;
	const unsigned int *brushIndices = dleafbrushes + firstBrush;
	for (unsigned int i = 0; i < brushCount; ++i)
	{
		unsigned int brush = brushIndices[i];
		if (!(dshaders[(short)dbrushes[brush].materialIndex].contentFlags & CONTENTS_TRANSLUCENT) &&
		    IsPointInBrush(point, brush))
			return true;
	}
	return false;
}

/*
=============
AabbOnPlaneSide
=============
*/
static int AabbOnPlaneSide(const Aabb *box, const float normal[3], float dist)
{
	float radius = I_fabs(normal[0]) * box->halfSize[0] + I_fabs(normal[1]) * box->halfSize[1] + I_fabs(normal[2]) * box->halfSize[2];
	float d = Vec3Dot(box->midpoint, normal) - dist;
	if (d >= radius)
		return 0;
	if (d <= -radius)
		return 1;
	return 3;
}

/*
=============
GetPartitionCost
=============
*/
static int GetPartitionCost(const int sides[4])
{
	return abs(sides[0] - sides[1]) + 2 * (sides[3] + sides[2]);
}

/*
=============
InitGeometry
=============
*/
void InitGeometry()
{
	geoGlob.vertexCount = diskVertCount[0];
	geoGlob.triangleCount = 0;
	geoGlob.firstBrushSide = new (std::nothrow) int[numbrushes];
	if (!geoGlob.firstBrushSide)
		ErrorMsg("Couldn't allocate %i bytes for first brush sides\n", numbrushes * sizeof(int));
	geoGlob.firstBrushSide[0] = 0;
	const DiskBrush *brushes = dbrushes;
	for (int brushIndex = 1; brushIndex < numbrushes; ++brushIndex)
		geoGlob.firstBrushSide[brushIndex] = brushes[brushIndex - 1].numSides + geoGlob.firstBrushSide[brushIndex - 1];
	for (int threadIndex = 0; threadIndex < options.threads; ++threadIndex)
	{
		iassert(geoGlob.hunk[threadIndex].used == 0);
		geoGlob.hunk[threadIndex].capacity = 0xc0000;
		geoGlob.hunk[threadIndex].base = new (std::nothrow) byte[geoGlob.hunk[threadIndex].capacity];
		if (!geoGlob.hunk[threadIndex].base)
			ErrorMsg("Couldn't allocate %i bytes for small hunk memory", geoGlob.hunk[threadIndex].capacity);
	}
	ClearBounds(geoGlob.mins, geoGlob.maxs);
}

/*
=============
ClassifyTriangle
=============
*/
static int ClassifyTriangle(const LitTriangle *tri, const float plane[4], float epsilon)
{
	bool front = false, back = false;
	for (int i = 0; i < 3; i++)
	{
		const float *v = geoGlob.worldSpaceXyz[tri->indices[i]];
		float dot = Vec3Dot(v, plane);
		float distance = dot - plane[3];
		if (distance > epsilon)
			front = true;
		else if (distance < -epsilon)
			back = true;
	}
	if (front)
		return back ? 3 : 0;
	return back ? 1 : 2;
}

/*
=============
CompareAxialLimits
=============
*/
static int CompareAxialLimits(const void *a, const void *b)
{
	float delta;
	delta = *(const float *)a - *(const float *)b;
	if (delta < 0)
		return -1;
	return delta > 0 ? 1 : 0;
}

/*
=============
GetTriBoundsOnAxis
=============
*/
static void GetTriBoundsOnAxis(const LitTriangle *triangle, int axis, float bounds[2])
{
	bounds[0] = geoGlob.worldSpaceXyz[triangle->indices[0]][axis];
	bounds[1] = bounds[0];
	for (int vertex = 1; vertex < 3; ++vertex)
	{
		float value = geoGlob.worldSpaceXyz[triangle->indices[vertex]][axis];
		if (bounds[0] > value)
			bounds[0] = value;
		else if (bounds[1] < value)
			bounds[1] = value;
	}
}

/*
=============
GetTriangleSplitCost
=============
*/
static int GetTriangleSplitCost(const LitTriangle **triangles, int count, const float plane[4], float epsilon, bool allowUnbalanced)
{
	int sides[4];
	memset(sides, 0, sizeof(sides));
	for (int i = 0; i < count; i++)
		++sides[ClassifyTriangle(triangles[i], plane, epsilon)];
	if (allowUnbalanced || (sides[SIDE_FRONT] && sides[SIDE_BACK]))
		return GetPartitionCost(sides);
	return INT_MAX;
}

/*
=============
ChooseAxialSplitPlane
=============
*/
static int ChooseAxialSplitPlane(const LitTriangle *triangles[], int triCount, float plane[4])
{
	int bestCost = INT_MAX, bestAxis = -1;
	float bestDistance = 0;
	for (int axis = 0; axis < 3; ++axis)
	{
		int sideCount[4];
		int countMinMax = 0, countCoplanar = 0;
		for (int triangle = 0; triangle < triCount; ++triangle)
		{
			float limits[2];
			GetTriBoundsOnAxis(triangles[triangle], axis, limits);
			if (limits[0] == limits[1])
				geoGlob.trianglePlanes[countCoplanar++] = limits[0];
			else
			{
				geoGlob.triangleMins[countMinMax] = limits[0];
				geoGlob.triangleMaxs[countMinMax] = limits[1];
				++countMinMax;
			}
		}
		iassert(countMinMax <= triCount);
		iassert(countCoplanar <= triCount);
		iassert(countMinMax + countCoplanar == triCount);
		qsort(geoGlob.triangleMins, countMinMax, sizeof(float), CompareAxialLimits);
		qsort(geoGlob.triangleMaxs, countMinMax, sizeof(float), CompareAxialLimits);
		qsort(geoGlob.trianglePlanes, countCoplanar, sizeof(float), CompareAxialLimits);
		float distance = -131073.0f;
		sideCount[SIDE_ON] = 0;
		sideCount[SIDE_FRONT] = 0;
		sideCount[SIDE_BACK] = triCount;
		sideCount[SIDE_CROSS] = 0;
		int nextMin = 0, nextMax = 0, nextPlane = 0;
		int entering = 0, oldOn = 0;
		float next = geoGlob.triangleMins[0] < geoGlob.trianglePlanes[0] ? geoGlob.triangleMins[0] : geoGlob.trianglePlanes[0];
		while (next < FLT_MAX)
		{
			sideCount[SIDE_CROSS] += entering;
			sideCount[SIDE_BACK] -= entering;
			const float previous = distance;
			distance = next;
			next = FLT_MAX;
			entering = 0;
			while (nextMin < countMinMax && geoGlob.triangleMins[nextMin] == distance)
			{
				++entering;
				++nextMin;
			}
			if (nextMin < countMinMax && geoGlob.triangleMins[nextMin] < next)
				next = geoGlob.triangleMins[nextMin];
			while (nextMax < countMinMax && geoGlob.triangleMaxs[nextMax] == distance)
			{
				--sideCount[SIDE_CROSS];
				++sideCount[SIDE_FRONT];
				++nextMax;
			}
			if (nextMax < countMinMax && geoGlob.triangleMaxs[nextMax] < next)
				next = geoGlob.triangleMaxs[nextMax];
			sideCount[SIDE_ON] -= oldOn;
			sideCount[SIDE_FRONT] += oldOn;
			oldOn = 0;
			while (nextPlane < countCoplanar && geoGlob.trianglePlanes[nextPlane] == distance)
			{
				++oldOn;
				++nextPlane;
			}
			sideCount[SIDE_ON] += oldOn;
			sideCount[SIDE_BACK] -= oldOn;
			if (nextPlane < countCoplanar && geoGlob.trianglePlanes[nextPlane] < next)
				next = geoGlob.trianglePlanes[nextPlane];
			iassert(sideCount[SIDE_FRONT] + sideCount[SIDE_BACK] + sideCount[SIDE_CROSS] + sideCount[SIDE_ON] == triCount);
			iassert(sideCount[SIDE_FRONT] >= 0);
			iassert(sideCount[SIDE_BACK] >= 0);
			iassert(sideCount[SIDE_CROSS] >= 0);
			iassert(sideCount[SIDE_ON] >= 0);
			if (next - distance < 0.002f || distance - previous < 0.002f || !sideCount[SIDE_FRONT] || !sideCount[SIDE_BACK])
				continue;
			int balance = abs(sideCount[SIDE_FRONT] - sideCount[SIDE_BACK]);
			if (balance > triCount / 2)
				continue;
			int cost = balance + 2 * (sideCount[SIDE_CROSS] + sideCount[SIDE_ON]);
			if (cost < bestCost)
			{
				bestCost = cost;
				bestAxis = axis;
				bestDistance = distance;
			}
		}
	}
	if (bestAxis >= 0)
	{
		Vec3Set(plane, 0.0f, 0.0f, 0.0f);
		plane[bestAxis] = 1;
		plane[3] = bestDistance;
	}
	return bestCost;
}

/*
=============
GetLitTrianglePlane
=============
*/
static void GetLitTrianglePlane(const LitTriangle *triangle, float *plane)
{
	Vec3Copy(triangle->normal, plane);
	const float *vertex = geoGlob.worldSpaceXyz[triangle->indices[0]];
	plane[3] = Vec3Dot(vertex, triangle->normal);
}

/*
=============
ChooseBspSplitPlane
=============
*/
static bool ChooseBspSplitPlane(const LitTriangle *triangles[], int count, float plane[4])
{
	if (count <= 16)
		return false;
	int bestCost = ChooseAxialSplitPlane(triangles, count, plane);
	if (count <= 128)
	{
		for (int triangle = 0; triangle < count; ++triangle)
		{
			float candidate[4];
			GetLitTrianglePlane(triangles[triangle], candidate);
			int cost = GetTriangleSplitCost(triangles, count, candidate, 0.001f, 0);
			if (bestCost > cost)
			{
				bestCost = cost;
				Vec4Copy(candidate, plane);
			}
		}
	}
	return bestCost < INT_MAX;
}

/*
=============
MakeBspLeaf
=============
*/
static int MakeBspLeaf(const LitTriangle *triangles[], int count)
{
	if (geoGlob.triRefCount + count > geoGlob.triRefCapacity)
		ErrorMsg("Ran out of triangle refs.\nThis can happen in a big map with simple geometry and default blocksize.\nTry using -blocksize 0 in cod2map.");
	int index = geoGlob.bspLeafCount++;
	LightingBspLeaf *leaf = &geoGlob.bspLeaves[index];
	leaf->triCount = count;
	leaf->firstTriangle = geoGlob.triRefCount;
	geoGlob.triRefCount += count;
	memcpy(&geoGlob.triangleRefs[leaf->firstTriangle], triangles, sizeof(*triangles) * count);
	return -2 - index;
}

/*
=============
SortTriListOnPlaneSide
=============
*/
static int SortTriListOnPlaneSide(const float plane[4], float epsilon, int side, const LitTriangle *triangles[], int count)
{
	int i = 0;
	while (i < count)
	{
		const LitTriangle *triangle = triangles[i];
		if (ClassifyTriangle(triangle, plane, epsilon) == side)
			++i;
		else
		{
			const LitTriangle *last = triangles[--count];
			triangles[count] = triangle;
			triangles[i] = last;
		}
	}
	return count;
}

/*
=============
ExtendBsp_r
=============
*/
static int ExtendBsp_r(int index, const LitTriangle *triangles[], int count)
{
	if (!count)
		return -1;
	LightingBspNode *node;
	if (index < 0)
	{
		index = geoGlob.bspNodeCount;
		node = &geoGlob.bspNodes[index];
		if (geoGlob.bspNodeCount == 262144 || !ChooseBspSplitPlane(triangles, count, node->normal))
			return MakeBspLeaf(triangles, count);
		node->children[0] = -1;
		node->children[1] = -1;
		++geoGlob.bspNodeCount;
	}
	else
		node = &geoGlob.bspNodes[index];
	for (int childIndex = 0; childIndex < 2; ++childIndex)
	{
		int first = SortTriListOnPlaneSide(node->normal, 0.001f, 1 - childIndex, triangles, count);
		node->children[childIndex] = ExtendBsp_r(node->children[childIndex], triangles + first, count - first);
	}
	return index;
}

/*
=============
CompleteBsp
=============
*/
static void CompleteBsp()
{
	const LitTriangle **triangles = new (std::nothrow) const LitTriangle *[geoGlob.triangleCount];
	if (!triangles)
		ErrorMsg("Couldn't allocate %i bytes for triangle refs\n", sizeof(*triangles) * geoGlob.triangleCount);
	int count = 0;
	for (int i = 0; i < geoGlob.triangleCount; i++)
	{
		const LitTriangle *tri = &geoGlob.triangles[i];
		if (tri->castsShadow && !tri->modelIndex)
		{
			if (MaterialHasShadowGeometry(tri->material))
				triangles[count++] = tri;
		}
	}
	geoGlob.triangleMins = new (std::nothrow) float[count];
	geoGlob.triangleMaxs = new (std::nothrow) float[count];
	geoGlob.trianglePlanes = new (std::nothrow) float[count];
	if (!geoGlob.triangleMins || !geoGlob.triangleMaxs || !geoGlob.trianglePlanes)
		ErrorMsg("Couldn't allocate %i bytes for triangle bounds\n", 12 * count);
	ExtendBsp_r(0, triangles, count);
	delete[] geoGlob.trianglePlanes;
	delete[] geoGlob.triangleMaxs;
	delete[] geoGlob.triangleMins;
	delete[] triangles;
}

/*
=============
CopyBspNode
=============
*/
static void CopyBspNode(dnode_t *dnode, LightingBspNode *bspNode)
{
	const DiskPlane *plane = &dplanes[dnode->planeIndex];
	Vec3Copy(plane->normal, bspNode->normal);
	bspNode->dist = dplanes[dnode->planeIndex].dist;
	bspNode->children[0] = dnode->children[0];
	bspNode->children[1] = dnode->children[1];
}

/*
=============
InitialBsp
=============
*/
static void InitialBsp()
{
	geoGlob.bspNodeCount = numnodes;
	for (int i = 0; i < geoGlob.bspNodeCount; i++)
	{
		CopyBspNode(&dnodes[i], &geoGlob.bspNodes[i]);
	}
}

/*
=============
ForEachAreaInTriangle
=============
*/
static void ForEachAreaInTriangle(LitTriangle *triangle, int subdivisionCount, AreaCallback callback, void *userData)
{
	float buffers[4][MAX_VERTS_PER_POLY + 4][2];
	float (*points)[2] = buffers[0];
	float mins[2];
	float maxs[2];
	ClearBounds2D(mins, maxs);
	for (int corner = 0; corner < 3; ++corner)
	{
		const float *lightmapCoord = diskGfxVertices[0][triangle->indices[corner]].lmapCoord;
		Vec2Scale(lightmapCoord, 512.0f, points[corner]);
		AddPointToBounds2D(points[corner], mins, maxs);
	}
	vassert(mins[0] >= 0 && maxs[0] <= LMAP_WIDTH_MIN && mins[0] <= maxs[0], "%s", va("%g %g", mins[0], maxs[0]));
	vassert(mins[1] >= 0 && maxs[1] <= LMAP_HEIGHT_MIN && mins[1] <= maxs[1], "%s", va("%g %g", mins[1], maxs[1]));
	subdivisionCount *= 2;
	int sBase = (int)RadFloatFloor(mins[0] * subdivisionCount);
	int tBase = (int)RadFloatFloor(mins[1] * subdivisionCount);
	int sCount = (int)::ceil(maxs[0] * subdivisionCount) - sBase;
	int tCount = (int)::ceil(maxs[1] * subdivisionCount) - tBase;
	vassert(sBase >= 0 && sBase < LMAP_WIDTH_MAX * subdivisionCount, "(sBase) = %i", sBase);
	vassert(tBase >= 0 && tBase < LMAP_HEIGHT_MAX * subdivisionCount, "(tBase) = %i", tBase);
	vassert(sBase + sCount >= 0 && sBase + sCount <= LMAP_WIDTH_MAX * subdivisionCount, "%s", va("%i %i", sBase, sCount));
	vassert(tBase + sCount >= 0 && tBase + sCount <= LMAP_HEIGHT_MAX * subdivisionCount, "%s", va("%i %i", tBase, tCount));
	float step = 1.0f / subdivisionCount;
	ForEach2dArea(buffers, 3, sCount, tCount, sBase * step, tBase * step, step, step, callback, userData);
}

/*
=============
GetClampedAreaX2
=============
*/
static float GetClampedAreaX2(float areaX2, float maxAreaX2)
{
	return I_fmax(0, I_fmin(areaX2, maxAreaX2));
}

/*
=============
AddAreaToLightingSample
=============
*/
static void AddAreaToLightingSample(float area, const float centroid[2], const float[][2], int, void *user, int)
{
	const LitTriangle *tri = (const LitTriangle *)user;
	LightingSubSample sub;
	GetLightingSubSample(tri->lightmapIndex, centroid[0] * 2.0f, centroid[1] * 2.0f, &sub);
	AcquireThreadLock(sub.sample);
	sub.sample->area += area;
	sub.sample->subarea[sub.y][sub.x] += area;
	ReleaseThreadLock(sub.sample);
}

/*
=============
LookupTextureColor
=============
*/
static void LookupTextureColor(float area, const float center[2], const float points[][2], int count, void *userData, int threadIndex)
{
	TextureColorAccumulator *accumulator = (TextureColorAccumulator *)userData;
	const MaskedMaterial *material = accumulator->material;
	int x = ((int)center[0] & (material->maskWidth - 1)) / 4;
	int y = ((int)center[1] & (material->maskHeight - 1)) / 4;
	int pixel = 3 * (y * (material->maskWidth / 4) + x);
	accumulator->color[0] += area * Degamma(material->colorMask[pixel + 0] * (1.0f / 255.0f));
	accumulator->color[1] += area * Degamma(material->colorMask[pixel + 1] * (1.0f / 255.0f));
	accumulator->color[2] += area * Degamma(material->colorMask[pixel + 2] * (1.0f / 255.0f));
	accumulator->area += area;
}

/*
=============
GetAverageTextureColor
=============
*/
static void GetAverageTextureColor(const SampleColorThreadData *data, const float polygon[][2], int pointCount, float color[3])
{
	float textureBuffers[4][MAX_VERTS_PER_POLY + 4][2];
	float minimum[2], maximum[2];
	ClearBounds2D(minimum, maximum);
	for (int i = 0; i < pointCount; ++i)
	{
		textureBuffers[0][i][0] = Vec2Dot(data->texMapping[0], polygon[i]) + data->texMapping[0][2];
		textureBuffers[0][i][1] = Vec2Dot(data->texMapping[1], polygon[i]) + data->texMapping[1][2];
		AddPointToBounds2D(textureBuffers[0][i], minimum, maximum);
	}
	float minX = floor(minimum[0]);
	float stepX = I_fmax(1.0f, ::ceilf((maximum[0] - minX) * 0.25f));
	int width = (int)::ceilf((maximum[0] - minX) / stepX);
	float minY = floor(minimum[1]);
	float stepY = I_fmax(1.0f, ::ceilf((maximum[1] - minY) * 0.25f));
	int height = (int)::ceilf((maximum[1] - minY) / stepY);
	TextureColorAccumulator accumulator;
	accumulator.area = 0;
	Vec3Set(accumulator.color, 0.0f, 0.0f, 0.0f);
	accumulator.material = data->triangle->material;
	ForEach2dArea(textureBuffers, pointCount, width, height, minX, minY, stepX, stepY, LookupTextureColor, &accumulator);
	if (accumulator.area > 0)
	{
		float inverseArea = 1.0f / accumulator.area;
		VectorScale(accumulator.color, inverseArea, color);
	}
	else
		Vec3Set(color, 1.0f, 1.0f, 1.0f);
}

/*
=============
AddColorToLightingSample
=============
*/
static void AddColorToLightingSample(float area, const float center[2], const float points[][2], int count, void *userData, int threadIndex)
{
	const SampleColorThreadData *data = (const SampleColorThreadData *)userData;
	int sampleIndex = ((int)RadFloatFloor(center[1]) + LMAP_HEIGHT_MIN * data->triangle->lightmapIndex) * LMAP_WIDTH_MIN + (int)RadFloatFloor(center[0]);
	LightingSample *sample = &lightingGlob.lmapDefs[sampleIndex];
	float fraction = GetClampedAreaX2(area, sample->area) / sample->area;
	float color[3];
	GetAverageTextureColor(data, points, count, color);
	AcquireThreadLock(sample);
	LightingSampleVars *state = sample->vars;
	Vec3Mad(state->color, fraction, color, state->color);
	ReleaseThreadLock(sample);
}

/*
=============
MakeBasisOrthonormal
=============
*/
static void MakeBasisOrthonormal(float basis[3][3])
{
	Vec3Normalize(basis[0]);
	Vec3Mad(basis[1], -Vec3Dot(basis[1], basis[0]), basis[0], basis[1]);
	Vec3Normalize(basis[1]);
	const float *last = basis[2];
	float projection = last[1] * basis[0][1] + basis[0][0] * last[0] + last[2] * basis[0][2];
	Vec3Mad(basis[2], -projection, basis[0], basis[2]);
	Vec3Mad(basis[2], -Vec3Dot(basis[2], basis[1]), basis[1], basis[2]);
	Vec3Normalize(basis[2]);
}

/*
=============
GetVectorFromCoords
=============
*/
static void GetVectorFromCoords(const VectorFromCoordinates *mapping, const float coords[2], float output[3])
{
	Vec3MadMad(mapping->origin, coords[0], mapping->x, coords[1], mapping->y, output);
}

/*
=============
SuppressLightingSubSample
=============
*/
static void SuppressLightingSubSample(LightingSubSample *subsample, float area, float subarea)
{
	AcquireThreadLock(subsample->sample);
	subsample->sample->area -= area;
	subsample->sample->subarea[subsample->y][subsample->x] -= subarea;
	ReleaseThreadLock(subsample->sample);
}

/*
=============
FindLightingTransfersFromSample
=============
*/
static void FindLightingTransfersFromSample(float area, const float center[2], const float polygon[][2], int pointCount, void *opaque, int sampleIndex)
{
	TransferThreadData *data = (TransferThreadData *)opaque;
	LightingSubSample subSample;
	GetLightingSubSample(data->lightmapIndex, 2 * center[0], 2 * center[1], &subSample);
	float subArea = GetClampedAreaX2(area, subSample.sample->subarea[subSample.y][subSample.x]);
	if (subArea == 0)
		return;
	float sampleArea = GetClampedAreaX2(area, subSample.sample->area);
	float point[3], basis[3][3], sampleX[3], sampleY[3];
	GetVectorFromCoords(&data->point, center, point);
	GetVectorFromCoords(&data->tangent, center, basis[0]);
	GetVectorFromCoords(&data->binormal, center, basis[1]);
	GetVectorFromCoords(&data->normal, center, basis[2]);
	MakeBasisOrthonormal(basis);
	float radius = ::sqrt(subArea * 0.125f) * 0.75f;
	const float *sourceAxes[2] = { data->point.x, data->point.y };
	float *sampleAxes[2] = { sampleX, sampleY };
	for (int side = 0; side < 2; ++side)
	{
		Vec3Scale(sourceAxes[side], radius, sampleAxes[side]);
	}
	int primaryLightIndex = geoGlob.triangles[data->triangleIndex].primaryLightIndex;
	if (options.relight)
	{
		if (WasSuppressedLightingSubSample(data->triangleIndex, sampleIndex))
			SuppressLightingSubSample(&subSample, sampleArea, subArea);
		else
			FindLightingTransfers(data->threadIndex, primaryLightIndex, point, sampleX, sampleY, basis, sampleArea, subArea, &subSample);
	}
	else if (!FindLightingTransfers(data->threadIndex, primaryLightIndex, point, sampleX, sampleY, basis, sampleArea, subArea, &subSample))
	{
		SuppressLightingSubSample(&subSample, sampleArea, subArea);
		RememberSuppressedLightingSubSample(data->threadIndex, data->triangleIndex, sampleIndex);
	}
}

/*
=============
AddLightingAreaForTri
=============
*/
static void AddLightingAreaForTri(int triangleIndex, int)
{
	LitTriangle *tri = &geoGlob.triangles[triangleIndex];
	if (tri->lightmapIndex != LIGHTMAP_NONE)
		ForEachAreaInTriangle(tri, 1, AddAreaToLightingSample, tri);
}

/*
=============
SetColorForTri
=============
*/
static void SetColorForTri(int triangleIndex, int threadIndex)
{
	LitTriangle *triangle = &geoGlob.triangles[triangleIndex];
	if (triangle->lightmapIndex == LIGHTMAP_NONE || !triangle->material->colorMask)
		return;
	float planeNormal[3] = {0, 0, 1};
	float lightmap[3][3], texture[3][2];
	for (int corner = 0; corner < 3; ++corner)
	{
		const GfxWorldVertex *vertex = &diskGfxVertices[0][triangle->indices[corner]];
		Vec2Scale(vertex->lmapCoord, 512.0f, lightmap[corner]);
		lightmap[corner][2] = 0;
		texture[corner][0] = vertex->texCoord[0] * triangle->material->maskWidth;
		texture[corner][1] = vertex->texCoord[1] * triangle->material->maskHeight;
	}
	LinearMappingSolver solver;
	if (!SetupLinearMapping(planeNormal, lightmap[0], lightmap[1], lightmap[2], &solver))
		return;
	SampleColorThreadData data;
	data.triangle = triangle;
	for (int axis = 0; axis < 2; ++axis)
	{
		float coefficients[4];
		SolveLinearMapping(&solver, texture[0][axis], texture[1][axis], texture[2][axis], coefficients);
		data.texMapping[axis][0] = coefficients[0];
		data.texMapping[axis][1] = coefficients[1];
		data.texMapping[axis][2] = coefficients[3];
	}
	ForEachAreaInTriangle(triangle, 1, AddColorToLightingSample, &data);
}

/*
=============
GetTextureToWorldMappings
=============
*/
static bool GetTextureToWorldMappings(LitTriangle *triangle, TransferThreadData *data)
{
	float planeNormal[3] = {0, 0, 1};
	float lightmap[3][3], tangent[3][3], binormal[3][3], normal[3][3];
	const float *world[3];
	for (int corner = 0; corner < 3; ++corner)
	{
		const GfxWorldVertex *vertex = &diskGfxVertices[0][triangle->indices[corner]];
		lightmap[corner][0] = vertex->lmapCoord[0] * 512.0f;
		lightmap[corner][1] = vertex->lmapCoord[1] * 512.0f;
		lightmap[corner][2] = 0;
		world[corner] = geoGlob.worldSpaceXyz[triangle->indices[corner]];
		OrientationDirToWorldDir(&geoGlob.modelOrientation[triangle->modelIndex], vertex->tangent, tangent[corner]);
		OrientationDirToWorldDir(&geoGlob.modelOrientation[triangle->modelIndex], vertex->binormal, binormal[corner]);
		OrientationDirToWorldDir(&geoGlob.modelOrientation[triangle->modelIndex], vertex->normal, normal[corner]);
	}
	LinearMappingSolver solver;
	if (!SetupLinearMapping(planeNormal, lightmap[0], lightmap[1], lightmap[2], &solver))
		return false;
	for (int axis = 0; axis < 3; ++axis)
	{
		float coefficients[4];
		SolveLinearMapping(&solver, world[0][axis], world[1][axis], world[2][axis], coefficients);
		data->point.origin[axis] = coefficients[3];
		data->point.x[axis] = coefficients[0];
		data->point.y[axis] = coefficients[1];
		SolveLinearMapping(&solver, tangent[0][axis], tangent[1][axis], tangent[2][axis], coefficients);
		data->tangent.origin[axis] = coefficients[3];
		data->tangent.x[axis] = coefficients[0];
		data->tangent.y[axis] = coefficients[1];
		SolveLinearMapping(&solver, binormal[0][axis], binormal[1][axis], binormal[2][axis], coefficients);
		data->binormal.origin[axis] = coefficients[3];
		data->binormal.x[axis] = coefficients[0];
		data->binormal.y[axis] = coefficients[1];
		SolveLinearMapping(&solver, normal[0][axis], normal[1][axis], normal[2][axis], coefficients);
		data->normal.origin[axis] = coefficients[3];
		data->normal.x[axis] = coefficients[0];
		data->normal.y[axis] = coefficients[1];
	}
	return true;
}

/*
=============
ForEachLightTransfer
=============
*/
static void ForEachLightTransfer(int triangleIndex, int threadIndex, int subdivision, AreaCallback callback)
{
	LitTriangle *tri = &geoGlob.triangles[triangleIndex];
	if (tri->lightmapIndex != LIGHTMAP_NONE && !TriangleHasDegenerateLightmapCoords(tri))
	{
		TransferThreadData data;
		if (GetTextureToWorldMappings(tri, &data))
		{
			data.threadIndex = threadIndex;
			data.triangleIndex = triangleIndex;
			data.lightmapIndex = tri->lightmapIndex;
			ForEachAreaInTriangle(tri, subdivision, callback, &data);
		}
	}
}

/*
=============
GetTransfersForTri
=============
*/
static void GetTransfersForTri(int triangleIndex, int threadIndex)
{
	ForEachLightTransfer(triangleIndex, threadIndex, options.superSample, FindLightingTransfersFromSample);
}

/*
=============
SetLightingSampleAreas
=============
*/
void SetLightingSampleAreas(int threads)
{
	ForEachQuantum(geoGlob.triangleCount, AddLightingAreaForTri, threads);
}

/*
=============
SetLightingSampleColors
=============
*/
void SetLightingSampleColors(int threads)
{
	ForEachQuantum(geoGlob.triangleCount, SetColorForTri, threads);
}

/*
=============
BuildLightTransfers
=============
*/
void BuildLightTransfers(int threads)
{
	ForEachQuantum(geoGlob.triangleCount, GetTransfersForTri, threads);
}

/*
=============
ForEachLightmapPixel
=============
*/
static void ForEachLightmapPixel(int triangleIndex, int)
{
	LitTriangle *tri = &geoGlob.triangles[triangleIndex];
	if (tri->lightmapIndex != LIGHTMAP_NONE)
		ForEachAreaInTriangle(tri, geoGlob.sampleSubdivision, geoGlob.sampleCallback, &tri->lightmapIndex);
}

/*
=============
ForEachLightmapPixelInPoly
=============
*/
void ForEachLightmapPixelInPoly(AreaCallback callback, int subdivision, int threads)
{
	geoGlob.sampleCallback = callback;
	geoGlob.sampleSubdivision = subdivision;
	ForEachQuantum(geoGlob.triangleCount, ForEachLightmapPixel, threads);
}

/*
=============
DoesTriangleOverlapAxis
=============
*/
static bool DoesTriangleOverlapAxis(float p0, float p1, float p2, float radius)
{
	if (p0 > radius)
		return p1 < radius || p2 < radius;
	radius = -radius;
	if (p0 < radius)
		return p1 > radius || p2 > radius;
	return true;
}

/*
=============
DoesTriangleIntersectBox
=============
*/
static bool DoesTriangleIntersectBox(const LitTriangle *triangle, const Aabb *bounds)
{
	float vertices[3][3], edges[3][3];
	for (int axis = 0; axis < 3; ++axis)
	{
		vertices[0][axis] = geoGlob.worldSpaceXyz[triangle->indices[0]][axis] - bounds->midpoint[axis];
		vertices[1][axis] = geoGlob.worldSpaceXyz[triangle->indices[1]][axis] - bounds->midpoint[axis];
		vertices[2][axis] = geoGlob.worldSpaceXyz[triangle->indices[2]][axis] - bounds->midpoint[axis];
		if (!DoesTriangleOverlapAxis(vertices[0][axis], vertices[1][axis], vertices[2][axis], bounds->halfSize[axis]))
			return false;
	}
	Vec3Sub(vertices[1], vertices[0], edges[0]);
	float halfSizeY = bounds->halfSize[1];
	float halfSizeX = bounds->halfSize[0];
	float halfSizeZ = bounds->halfSize[2];
	float radius = I_fabs(triangle->normal[0]) * halfSizeX +
	               I_fabs(triangle->normal[1]) * halfSizeY +
	               I_fabs(triangle->normal[2]) * halfSizeZ;
	if (I_fabs(Vec3Dot(vertices[0], triangle->normal)) > radius)
		return false;
	Vec3Sub(vertices[2], vertices[1], edges[1]);
	Vec3Sub(vertices[0], vertices[2], edges[2]);
	float p0, p1, p2, extent;
	{
		p0 = vertices[1][1] * vertices[0][2] - vertices[0][1] * vertices[1][2];
		p1 = edges[0][1] * vertices[2][2] - edges[0][2] * vertices[2][1];
		extent = I_fabs(edges[0][2]) * halfSizeY + I_fabs(edges[0][1]) * halfSizeZ;
		if (I_fmin(p0, p1) > extent || I_fmax(p0, p1) < -extent)
			return false;
	}
	{
		p1 = vertices[2][1] * vertices[1][2] - vertices[2][2] * vertices[1][1];
		p2 = edges[1][1] * vertices[0][2] - edges[1][2] * vertices[0][1];
		extent = I_fabs(edges[1][2]) * halfSizeY + I_fabs(edges[1][1]) * halfSizeZ;
		if (I_fmin(p1, p2) > extent || I_fmax(p1, p2) < -extent)
			return false;
	}
	{
		p2 = vertices[0][1] * vertices[2][2] - vertices[0][2] * vertices[2][1];
		p0 = edges[2][1] * vertices[1][2] - edges[2][2] * vertices[1][1];
		extent = I_fabs(edges[2][2]) * halfSizeY + I_fabs(edges[2][1]) * halfSizeZ;
		if (I_fmin(p2, p0) > extent || I_fmax(p2, p0) < -extent)
			return false;
	}
	{
		p0 = vertices[1][2] * vertices[0][0] - vertices[1][0] * vertices[0][2];
		p1 = edges[0][2] * vertices[2][0] - edges[0][0] * vertices[2][2];
		extent = I_fabs(edges[0][0]) * halfSizeZ + I_fabs(edges[0][2]) * halfSizeX;
		if (I_fmin(p0, p1) > extent || I_fmax(p0, p1) < -extent)
			return false;
	}
	{
		p1 = vertices[2][2] * vertices[1][0] - vertices[2][0] * vertices[1][2];
		p2 = edges[1][2] * vertices[0][0] - edges[1][0] * vertices[0][2];
		extent = I_fabs(edges[1][0]) * halfSizeZ + I_fabs(edges[1][2]) * halfSizeX;
		if (I_fmin(p1, p2) > extent || I_fmax(p1, p2) < -extent)
			return false;
	}
	{
		p2 = vertices[0][2] * vertices[2][0] - vertices[0][0] * vertices[2][2];
		p0 = edges[2][2] * vertices[1][0] - edges[2][0] * vertices[1][2];
		extent = I_fabs(edges[2][0]) * halfSizeZ + I_fabs(edges[2][2]) * halfSizeX;
		if (I_fmin(p2, p0) > extent || I_fmax(p2, p0) < -extent)
			return false;
	}
	{
		p0 = vertices[1][0] * vertices[0][1] - vertices[1][1] * vertices[0][0];
		p1 = edges[0][0] * vertices[2][1] - edges[0][1] * vertices[2][0];
		extent = I_fabs(edges[0][1]) * halfSizeX + I_fabs(edges[0][0]) * halfSizeY;
		if (I_fmin(p0, p1) > extent || I_fmax(p0, p1) < -extent)
			return false;
	}
	{
		p1 = vertices[2][0] * vertices[1][1] - vertices[2][1] * vertices[1][0];
		p2 = edges[1][0] * vertices[0][1] - edges[1][1] * vertices[0][0];
		extent = I_fabs(edges[1][1]) * halfSizeX + I_fabs(edges[1][0]) * halfSizeY;
		if (I_fmin(p1, p2) > extent || I_fmax(p1, p2) < -extent)
			return false;
	}
	{
		p2 = vertices[0][0] * vertices[2][1] - vertices[0][1] * vertices[2][0];
		p0 = edges[2][0] * vertices[1][1] - edges[2][1] * vertices[1][0];
		extent = I_fabs(edges[2][1]) * halfSizeX + I_fabs(edges[2][0]) * halfSizeY;
		if (I_fmin(p2, p0) > extent || I_fmax(p2, p0) < -extent)
			return false;
	}
	return true;
}

/*
=============
AddUniqueTriangle
=============
*/
static int AddUniqueTriangle(const LitTriangle *triangle, const LitTriangle **triangles, int count)
{
	for (int i = 0; i < count; ++i)
		if (triangles[i] == triangle)
			return count;
	triangles[count] = triangle;
	return count + 1;
}

/*
=============
GridBsp_HasLink
=============
*/
static bool GridBsp_HasLink(GridBspNode *node0, GridBspNode *node1)
{
	for (GridBspLink *link = node0->links; link; link = link->next)
		if (link->node == node1)
			return true;
	return false;
}

/*
=============
FindLeafTrianglesInBox
=============
*/
static int FindLeafTrianglesInBox(LitTriangle *triangles[], int count, const Aabb *box, const LitTriangle *out[], int outCount, int maxCount)
{
	for (int i = 0; i < count; i++)
	{
		if (outCount >= maxCount)
			break;
		if (!DoesTriangleIntersectBox(triangles[i], box))
			continue;
		outCount = AddUniqueTriangle(triangles[i], out, outCount);
	}
	return outCount;
}

/*
=============
FindTrianglesInBox_r
=============
*/
static int FindTrianglesInBox_r(int index, const Aabb *box, const LitTriangle *out[], int count, int maxCount)
{
	while (index >= 0)
	{
		const LightingBspNode *node = &geoGlob.bspNodes[index];
		int side = AabbOnPlaneSide(box, node->normal, node->dist);
		if (side == 0)
			index = node->children[0];
		else
		{
			if (side == 3)
				count = FindTrianglesInBox_r(node->children[0], box, out, count, maxCount);
			index = node->children[1];
		}
	}
	if (index != -1)
	{
		const LightingBspLeaf *leaf = &geoGlob.bspLeaves[-2 - index];
		return FindLeafTrianglesInBox(geoGlob.triangleRefs + leaf->firstTriangle, leaf->triCount, box, out, count, maxCount);
	}
	return count;
}

/*
=============
GridBsp_NewNode
=============
*/
static GridBspNode *GridBsp_NewNode(GridBspNode *parent, const LitTriangle *triangles[], int count, SmallHunk *hunk)
{
	GridBspNode *node = (GridBspNode *)SmallHunk_Alloc(offsetof(GridBspNode, tris) + count * sizeof(LitTriangle *), hunk);
	if (!node)
		ErrorMsg("Out of memory");
	memset(node, 0, offsetof(GridBspNode, tris));
	node->parent = parent;
	node->triangleCount = count;
	if (count)
		memcpy(node->tris, triangles, count * sizeof(LitTriangle *));
	return node;
}

/*
=============
GridBsp_BuildTree_r
=============
*/
static GridBspNode *GridBsp_BuildTree_r(GridBspNode *parent, const LitTriangle *triangles[], int count, SmallHunk *hunk)
{
	if (!count)
		return GridBsp_NewNode(parent, triangles, 0, hunk);
	int bestTriIndex = -1, bestCost = INT_MAX;
	float bestPlane[4];
	for (int i = 0; i < count; ++i)
	{
		float plane[4];
		const LitTriangle *triangle = triangles[i];
		Vec3Copy(triangle->normal, plane);
		plane[3] = Vec3Dot(geoGlob.worldSpaceXyz[triangle->indices[0]], plane);
		int cost = GetTriangleSplitCost(triangles, count, plane, 0.1f, 1);
		if (bestCost > cost)
		{
			bestCost = cost;
			bestTriIndex = i;
			Vec4Copy(plane, bestPlane);
		}
	}
	iassert(bestTriIndex >= 0);
	const LitTriangle *splitTriangle = triangles[bestTriIndex];
	triangles[bestTriIndex] = triangles[0];
	triangles[0] = splitTriangle;
	int coplanar = 1 + SortTriListOnPlaneSide(bestPlane, 0.1f, 2, triangles + 1, count - 1);
	GridBspNode *node = GridBsp_NewNode(parent, triangles, coplanar, hunk);
	triangles += coplanar;
	count -= coplanar;
	for (int side = 0; side < 2; ++side)
	{
		int start = SortTriListOnPlaneSide(bestPlane, 0.1f, side, triangles, count);
		node->children[side] = GridBsp_BuildTree_r(node, triangles + start, count - start, hunk);
	}
	return node;
}

/*
=============
FindTrianglesInBox
=============
*/
static int FindTrianglesInBox(const Aabb *box, const LitTriangle **out, int maxCount)
{
	return FindTrianglesInBox_r(0, box, out, 0, maxCount);
}

/*
=============
GridBsp_AddLink
=============
*/
static void GridBsp_AddLink(GridBspNode *node0, GridBspNode *node1, SmallHunk *hunk)
{
	GridBspLink *link = (GridBspLink *)SmallHunk_Alloc(sizeof(GridBspLink), hunk);
	link->node = node1;
	link->next = node0->links;
	node0->links = link;
}

/*
=============
GridBsp_FilterPortalWindingToLeafLinks_r
=============
*/
static void GridBsp_FilterPortalWindingToLeafLinks_r(GridBspNode *node0, GridBspNode *node1, winding_t *winding, SmallHunk *hunk)
{
	if (node0->triangleCount)
	{
		do
		{
			float plane[4];
			GetLitTrianglePlane(node0->tris[0], plane);
			winding_t *front, *back;
			ClipWindingEpsilon(winding, plane, plane[3], 0.1f, &front, &back, 0);
			FreeWinding(winding);
			if (front)
			{
				if (back)
					GridBsp_FilterPortalWindingToLeafLinks_r(node0->children[0], node1, back, hunk);
				node0 = node0->children[1];
				winding = front;
			}
			else
			{
				node0 = node0->children[0];
				winding = back;
			}
		} while (node0->triangleCount);
	}
	if (node1->triangleCount)
	{
		GridBsp_FilterPortalWindingToLeafLinks_r(node1, node0, winding, hunk);
		return;
	}
	FreeWinding(winding);
	if (GridBsp_HasLink(node0, node1))
		return;
	GridBsp_AddLink(node0, node1, hunk);
	GridBsp_AddLink(node1, node0, hunk);
}

/*
=============
GetLitTriangleSidePlane
=============
*/
static void GetLitTriangleSidePlane(const LitTriangle *tri, int ptIndexPrev, int ptIndex, float sidePlane[4])
{
	vec3_t edge;
	Vec3Sub(geoGlob.worldSpaceXyz[tri->indices[ptIndex]],
	        geoGlob.worldSpaceXyz[tri->indices[ptIndexPrev]], edge);
	Vec3Cross(tri->normal, edge, sidePlane);
	Vec3Normalize(sidePlane);
	sidePlane[3] = Vec3Dot(geoGlob.worldSpaceXyz[tri->indices[ptIndexPrev]], sidePlane);
}

/*
=============
GridBsp_FindLinksForWinding_r
=============
*/
static void GridBsp_FindLinksForWinding_r(GridBspNode *node, int triangleIndex, winding_t *winding, SmallHunk *hunk)
{
	if (triangleIndex == node->triangleCount)
	{
		GridBsp_FilterPortalWindingToLeafLinks_r(node->children[0], node->children[1], winding, hunk);
		return;
	}
	const LitTriangle *tri = node->tris[triangleIndex];
	int ptIndexPrev = 2;
	for (int ptIndex = 0; ptIndex < 3 && winding; ++ptIndex)
	{
		float sidePlane[4];
		GetLitTriangleSidePlane(tri, ptIndexPrev, ptIndex, sidePlane);
		vassert(Vec3Dot( geoGlob.worldSpaceXyz[tri->indices[3 - ptIndexPrev - ptIndex]], sidePlane ) - sidePlane[3] <= EQUAL_EPSILON, "%g, %g", Vec3Dot(geoGlob.worldSpaceXyz[tri->indices[3 - ptIndexPrev - ptIndex]], sidePlane) - sidePlane[3], EQUAL_EPSILON);
		winding_t *front, *back;
		ClipWindingEpsilon(winding, sidePlane, sidePlane[3], 0.1f, &front, &back, 0);
		FreeWinding(winding);
		if (front)
			GridBsp_FindLinksForWinding_r(node, triangleIndex + 1, front, hunk);
		ptIndexPrev = ptIndex;
		winding = back;
	}
	if (winding)
		FreeWinding(winding);
}

/*
=============
GridBsp_MakeNodeWinding
=============
*/
static winding_t *GridBsp_MakeNodeWinding(const GridBspNode *node, const Aabb *aabb)
{
	float plane[4];
	iassert(DoesTriangleIntersectBox( node->tris[0], aabb ));
	GetLitTrianglePlane(node->tris[0], plane);
	winding_t *winding = BaseWindingForPlane(plane, plane[3]);
	plane[0] = 0;
	plane[1] = 0;
	plane[2] = 0;
	for (int axis = 0; axis < 3; ++axis)
	{
		for (int side = 0; side < 2; ++side)
		{
			plane[axis] = side ? -1.0f : 1.0f;
			plane[3] = aabb->midpoint[axis] * plane[axis] - aabb->halfSize[axis];
			ChopWindingInPlace(&winding, plane, plane[3], 0.1f);
			if (!winding)
				return 0;
		}
		plane[axis] = 0;
	}
	while (node->parent)
	{
		const GridBspNode *parent = node->parent;
		GetLitTrianglePlane(parent->tris[0], plane);
		if (node == parent->children[0])
		{
			plane[0] = -plane[0];
			plane[1] = -plane[1];
			plane[2] = -plane[2];
			plane[3] = -plane[3];
		}
		ChopWindingInPlace(&winding, plane, plane[3], 0.1f);
		if (!winding)
			return 0;
		node = parent;
	}
	return winding;
}

/*
=============
GridBsp_FindLinks_r
=============
*/
static void GridBsp_FindLinks_r(GridBspNode *node, const Aabb *bounds, SmallHunk *hunk)
{
	if (node->triangleCount)
	{
		winding_t *winding = GridBsp_MakeNodeWinding(node, bounds);
		if (winding)
			GridBsp_FindLinksForWinding_r(node, 0, winding, hunk);
		GridBsp_FindLinks_r(node->children[0], bounds, hunk);
		GridBsp_FindLinks_r(node->children[1], bounds, hunk);
	}
}

/*
=============
GridBsp_HasPath
=============
*/
static bool GridBsp_HasPath(GridBspNode *from, GridBspNode *to, int stamp)
{
	if (from == to)
		return true;
	from->visitStamp = stamp;
	for (GridBspLink *link = from->links; link; link = link->next)
		if (link->node->visitStamp != stamp && GridBsp_HasPath(link->node, to, stamp))
			return true;
	return false;
}

/*
=============
IsPointUnderGround
=============
*/
bool IsPointUnderGround(const float point[3])
{
	return IsPointBelowMap(point) && !IsPointAboveMap(point);
}

/*
=============
GridBsp_LeafForPoint
=============
*/
static GridBspNode *GridBsp_LeafForPoint(GridBspNode *node, const float point[3])
{
	while (node->triangleCount)
	{
		float plane[4];
		GetLitTrianglePlane(node->tris[0], plane);
		int side;
		if (Vec3Dot(point, plane) <= plane[3])
			side = 0;
		else
			side = 1;
		node = node->children[side];
	}
	return node;
}

/*
=============
NeedToTraceGridPoint
=============
*/
bool NeedToTraceGridPoint(int threadIndex, const float point[3], int corner)
{
	Aabb bounds;
	Vec3Set(bounds.halfSize, 16.0f, 16.0f, 32.0f);
	AabbCorner(point, bounds.halfSize, corner, bounds.midpoint);
	SmallHunk *hunk = &geoGlob.hunk[threadIndex];
	hunk->used = 0;
	const LitTriangle **triangles = (const LitTriangle **)hunk->base;
	int count = FindTrianglesInBox(&bounds, triangles, hunk->capacity / sizeof(*triangles));
	if (!count)
		return false;
	SmallHunk_Alloc(count * sizeof(*triangles), hunk);
	GridBspNode *root = GridBsp_BuildTree_r(0, triangles, count, hunk);
	GridBsp_FindLinks_r(root, &bounds, hunk);
	for (int axis = 0; axis < 3; ++axis)
		bounds.halfSize[axis] -= 0.125f;
	const int oppositeCorner = corner ^ 7;
	float testPoint[3];
	AabbCorner(bounds.midpoint, bounds.halfSize, oppositeCorner, testPoint);
	GridBspNode *start = GridBsp_LeafForPoint(root, testPoint);
	for (int test = 0; test < 8; ++test)
	{
		if (test == oppositeCorner)
			continue;
		AabbCorner(bounds.midpoint, bounds.halfSize, test, testPoint);
		if (IsWorldSpacePointInLightGrid(testPoint) && !IsPointInAnyOpaqueBrush(testPoint))
		{
			GridBspNode *end = GridBsp_LeafForPoint(root, testPoint);
			if (!GridBsp_HasPath(start, end, test + 1))
				return true;
		}
	}
	return false;
}

/*
=============
BuildCollision
=============
*/
void BuildCollision()
{
	PrintMsg("building collision data...\n");
	unsigned int start = timeGetTime();
	geoGlob.triRefCapacity = 2 * (16 * geoGlob.triangleCount + numnodes);
	geoGlob.triangleRefs = new (std::nothrow) LitTriangle *[geoGlob.triRefCapacity];
	if (!geoGlob.triangleRefs)
		ErrorMsg("Couldn't allocate %i bytes for triangle refs\n", geoGlob.triRefCapacity * sizeof(LitTriangle *));
	geoGlob.bspNodes = (LightingBspNode *)malloc(262144 * sizeof(LightingBspNode));
	if (!geoGlob.bspNodes)
		ErrorMsg("Couldn't allocate %i bytes for internal bsp nodes\n", 262144 * sizeof(LightingBspNode));
	geoGlob.bspLeaves = (LightingBspLeaf *)malloc(262145 * sizeof(LightingBspLeaf));
	if (!geoGlob.bspLeaves)
		ErrorMsg("Couldn't allocate %i bytes for internal bsp leafs\n", 262145 * sizeof(LightingBspLeaf));
	InitialBsp();
	CompleteBsp();
	PrintMsg("building collision took %.1f seconds\n", (int)(timeGetTime() - start) * 0.001f);
	geoGlob.bspNodes = (LightingBspNode *)realloc(geoGlob.bspNodes, geoGlob.bspNodeCount * sizeof(LightingBspNode));
	geoGlob.bspLeaves = (LightingBspLeaf *)realloc(geoGlob.bspLeaves, geoGlob.bspLeafCount * sizeof(LightingBspLeaf));
	const dnode_t &root = dnodes[0];
	const float mins[3] = {float(root.mins[0]), float(root.mins[1]), float(root.mins[2])};
	const float maxs[3] = {float(root.maxs[0]), float(root.maxs[1]), float(root.maxs[2])};
	BuildModelCollision(mins, maxs);
	InitializeAlphaSampleOffsets();
}

/*
=============
GetTriangleCount
=============
*/
int GetTriangleCount()
{
	return geoGlob.triangleCount;
}

/*
=============
SetTriangleType
=============
*/
void SetTriangleType(LitTriangle *triangle)
{
	if (triangle->normal[2] < 0.5f)
	{
		triangle->type = 2;
		return;
	}
	float center[3] = {0, 0, 0};
	for (int corner = 0; corner < 3; ++corner)
	{
		const float *vertex = geoGlob.worldSpaceXyz[triangle->indices[corner]];
		Vec3Add(center, vertex, center);
	}
	Vec3Scale(center, 1.0f / 3.0f, center);
	for (int axis = 0; axis < 3; ++axis)
		center[axis] -= triangle->normal[axis] * 0.1f;
	triangle->type = IsPointBelowMap(center) ? 1 : 2;
}
