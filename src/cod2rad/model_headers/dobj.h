/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef DOBJ_H
#define DOBJ_H

#include <stddef.h>

typedef unsigned char byte;

enum DObjLimits
{
	DOBJ_MAX_SUBMODELS = 32,
	DOBJ_MAX_PARTS = 128
};

struct XAnimTree_s;
struct XModel;
struct XSurface;
struct DObjModel_s
{
	XModel *model;
	unsigned short boneName;
	bool ignoreCollision;
};

struct DObjAnimMat
{
	float quat[4];
	float trans[3];
	float transWeight;
};

// Shared inline quaternion helper.
inline void LocalConvertQuatToMat(
	const DObjAnimMat *mat,
	float axis[3][3])
{
	float yy;
	float xy;
	float zz;
	float zw;
	float yw;
	float xz;
	float yz;
	float xx;
	float xw;
	float scaled[3];

	const float scale = mat->transWeight;
	scaled[0] = mat->quat[0] * scale;
	scaled[1] = mat->quat[1] * scale;
	scaled[2] = mat->quat[2] * scale;

	xx = scaled[0] * mat->quat[0];
	xy = scaled[0] * mat->quat[1];
	xz = scaled[0] * mat->quat[2];
	xw = scaled[0] * mat->quat[3];
	yy = scaled[1] * mat->quat[1];
	yz = scaled[1] * mat->quat[2];
	yw = scaled[1] * mat->quat[3];
	zz = scaled[2] * mat->quat[2];
	zw = scaled[2] * mat->quat[3];

	axis[0][0] = 1.0f - (yy + zz);
	axis[0][1] = xy + zw;
	axis[0][2] = xz - yw;
	axis[1][0] = xy - zw;
	axis[1][1] = 1.0f - (xx + zz);
	axis[1][2] = yz + xw;
	axis[2][0] = xz + yw;
	axis[2][1] = yz - xw;
	axis[2][2] = 1.0f - (xx + yy);
}

struct DSkelPartBits
{
	int anim[4];
	int control[4];
	int skel[4];
};

struct DSkel
{
	DSkelPartBits partBits;
	int timeStamp;
	DObjAnimMat *mat;
};

struct DObj_s
{
	XAnimTree_s *tree;
	unsigned short duplicateParts;
	unsigned short entnum;
	byte duplicatePartsSize;
	byte numModels;
	byte numBones;
	unsigned int ignoreCollision;
	volatile unsigned int locked;
	DSkel skel;
	float radius;
	unsigned int hidePartBits[4];
	signed char localClientIndex;
	byte flags;
	unsigned short ikStateIndex;
	XModel **models;
};

void DObjCreate(
	DObjModel_s *dobjModels, unsigned int numModels,
	XAnimTree_s *tree, void *buf, unsigned int entnum);
void DObjFree(DObj_s *obj);
void DObjCreateSkel(const DObj_s *obj, char *buf, int timeStamp);
void DObjCalcAnim(const DObj_s *obj, int partBits[4]);
void DObjCalcSkel(const DObj_s *obj, int partBits[4]);
void DObjSetTree(DObj_s *obj, XAnimTree_s *tree);
void DObjInit();
void DObjShutdown();
double DObjGetRadius(const DObj_s *obj);
const char *DObjGetBoneName(const DObj_s *obj, int boneIndex);
XSurface *DObjGetSurface(const DObj_s *obj, int modelIndex, int subMatIndex, int lod);
const char *DObjGetSurfaceName(DObj_s *obj, int modelIndex, int surfaceIndex, int lod);
XAnimTree_s *DObjGetTree(const DObj_s *obj);
void DObjDumpInfo(const DObj_s *obj);
int DObjBad(const DObj_s *obj);
int DObjGetSurfaces(
	const DObj_s *obj, int partBits[4], const char lods[DOBJ_MAX_SUBMODELS]);

#endif
