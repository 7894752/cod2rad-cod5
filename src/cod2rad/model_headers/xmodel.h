/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef XMODEL_H
#define XMODEL_H

#include <stddef.h>

#define MAX_LODS 4

struct DObjAnimMat;
struct Material;
struct PhysGeomList;
struct PhysPreset;
struct PhysConstraints;
struct XSurface;
struct XModelCollSurf_s;

// Per-bone bounds, one 0x28-byte record per bone.
struct XBoneInfo
{
	float bounds[2][3];
	float offset[3];
	float radiusSquared;
};

struct XModelPartsLoad
{
	unsigned char numBones;
	unsigned char numRootBones;
	unsigned short *boneNames;
	unsigned char *parentList;
	short *quats;
	float *trans;
	unsigned char *partClassification;
	DObjAnimMat *baseMat;
};

struct XModelDefault
{
	unsigned short boneNames[1];
	unsigned char parentList[1];
	XModelPartsLoad modelParts;
	XBoneInfo boneInfo;
	unsigned char partClassification[1];
	unsigned short surfNames[1];
};

struct XModelDrawInfo
{
	unsigned short lod;
	unsigned short surfId;
};

struct XModelLodInfo
{
	float dist;
	unsigned short numsurfs;
	unsigned short surfIndex;
	unsigned int partBits[4];
};

enum XModelLodRampType
{
	XMODEL_LOD_RAMP_RIGID,
	XMODEL_LOD_RAMP_SKINNED,
	XMODEL_LOD_RAMP_COUNT
};

struct XModelStreamInfo
{
	unsigned char reserved;
};

struct XModel
{
	const char *name;
	unsigned char numBones;
	unsigned char numRootBones;
	unsigned char numsurfs;
	unsigned char lodRampType;
	unsigned short *boneNames;
	unsigned char *parentList;
	short *quats;
	float *trans;
	unsigned char *partClassification;
	DObjAnimMat *baseMat;
	XSurface *surfs;
	Material **materialHandles;
	XModelLodInfo lodInfo[MAX_LODS];
	XModelCollSurf_s *collSurfs;
	int numCollSurfs;
	int contents;
	XBoneInfo *boneInfo;
	float radius;
	float mins[3];
	float maxs[3];
	short numLods;
	short collLod;
	XModelStreamInfo streamInfo;
	int memUsage;
	unsigned char flags;
	bool bad;
	PhysPreset *physPreset;
	PhysGeomList *physGeoms;
	PhysGeomList *collmap;
	PhysConstraints *physConstraints;
};

int XModelGetSurfaces(const XModel *model, XSurface **surfaces, int lod);
const char *XModelGetName(const XModel *model);
const DObjAnimMat *XModelGetBasePose(const XModel *model);
int XModelNumBones(const XModel *model);
int XModelGetBoneIndex(
	const XModel *model, unsigned int name, unsigned int offset, unsigned char *index);
int XModelBad(const XModel *model);
float XModelGetRadius(const XModel *model);
void XModelGetBounds(
	const XModel *model,
	float mins[3],
	float maxs[3]);

void R_GetXModelBounds(XModel *model, const float axis[3][3], float mins[3], float maxs[3]);
unsigned int R_GetXModelSamplePoints(const XModel *model, float samples[][3], unsigned int maxSamples);

struct SimplePlaneIntersection;
struct XModelSurfs;
struct adjacencyWinding_t;

XModelPartsLoad *XModelPartsFindData(const char *);
void XModelPartsSetData(const char *, XModelPartsLoad *, void *(*)(int));
XModelSurfs *XModelSurfsFindData(const char *);
void XModelSurfsSetData(const char *, XModelSurfs *, void *(*)(int));
XModel *XModelLoad(const char *, void *(*)(int), void *(*)(int));
void vectoangles(const float vec[3], float angles[3]);
int PlaneFromPoints(
	float plane[],
	const float v0[],
	const float v1[],
	const float v2[]);
void SnapPointToIntersectingPlanes(
	const float *const planes[3],
	float xyz[3],
	float snapGrid,
	float snapEpsilon);
int IntersectThreePlanes(const float *const planes[3], float point[3]);
adjacencyWinding_t *BuildBrushdAdjacencyWindingForSide(
	const char *filename,
	const float sideNormal[],
	int basePlaneIndex,
	const SimplePlaneIntersection InPts[],
	int InPtCount,
	adjacencyWinding_t *optionalOutWinding,
	int optionalOutWindingCount);

#endif
