/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef GEOMETRY_H
#define GEOMETRY_H

struct LitTriangle;
struct GfxWorldVertex;
struct orientation_t;
struct Aabb;
struct SmallHunk;
struct GridBspLink;
struct GridBspNode;
struct LightingBspNode;
struct LightingBspLeaf;
struct DiskPlane;
struct dnode_t;
struct DiskBrush;
struct DiskBrushSide;
struct DiskMaterial;
struct DiskTriangleSoup;
struct DiskLeaf;
struct TraceHit;
struct TraceOutput;
struct TraceExtents;
struct TraceInput;
struct TraceWork;
struct TextureColorAccumulator;
struct SampleColorThreadData;
struct VectorFromCoordinates;
struct TransferThreadData;
struct ModelCollisionTri;

typedef void(*AreaCallback)(float, const float[2], const float[][2], int, void *, int);

#include "q_shared.h"
#include "qfiles.h"
#include "trace.h"
#include "modelcollision.h"
struct Aabb
{
	vec3_t midpoint, halfSize;
};

struct SmallHunk
{
	unsigned int used, capacity;
	byte *base;
};

struct GridBspLink
{
	GridBspLink *next;
	GridBspNode *node;
};

struct GridBspNode
{
	GridBspLink *links;
	int visitStamp;
	GridBspNode *parent, *children[2];
	int triangleCount;
	const LitTriangle *tris[1];
};

struct LightingBspNode
{
	vec3_t normal;
	float dist;
	int children[2];
};

struct LightingBspLeaf
{
	int triCount, firstTriangle;
};

struct TextureColorAccumulator
{
	float area;
	vec3_t color;
	const MaskedMaterial *material;
};

struct SampleColorThreadData
{
	const LitTriangle *triangle;
	float texMapping[2][3];
};

struct VectorFromCoordinates
{
	vec3_t origin, x, y;
};

struct TransferThreadData
{
	int threadIndex, triangleIndex, lightmapIndex;
	VectorFromCoordinates point, tangent, binormal, normal;
};


void AddTriangles(const DiskTriangleSoup *surf, int modelIndex, const orientation_t *orientation);
void AddInvisibleOpaqueTriangle(const MaskedMaterial *material, const float xyz0[3], const float xyz1[3], const float xyz2[3], const float st0[2], const float st1[2], const float st2[2]);
void SweepPointThroughModelTriangle(const ModelCollisionTri *triangle, bool flipped, TraceWork *work);
void TraceWorld(TraceWork *trace);
void TraceSetup(const float start[3], const float end[3], const float tangent[3], const float binormal[3], TraceWork *work);
float GetHitWeightFromSampleMask(unsigned int sampleMask);
float GetTraceVisibility(const TraceOutput *output);
bool IsPointOutsideMapBounds(const float point[3]);
bool IsPointInAnyOpaqueBrush(const float[3]);
void InitGeometry();
void SetLightingSampleAreas(int);
void SetLightingSampleColors(int);
void BuildLightTransfers(int);
bool IsPointUnderGround(const float[3]);
bool NeedToTraceGridPoint(int, const float[3], int);
void BuildCollision();
int GetTriangleCount();
void SetTriangleType(LitTriangle *);


void ForEachLightmapPixelInPoly(AreaCallback callback, int subdivision, int threads);

#endif
