/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <float.h>
#include "model_headers/dobj.h"
#include "model_headers/xmodel.h"
#include "model_headers/xsurface.h"
#include "universal/assertive.h"
#include "model_headers/model_types.h"
#include "scr_stringlist.h"
#include "rad_math_inlines.h"
#include "universal/com_vector.h"
#include "model_headers/com_math.h"
#include "model_headers/dobj_skel_inlines.h"
#include "surfaceflags.h"
#include "cmdlib.h"

#define XMODEL_VERSION 25

#define ARRAY_COUNT(array) (sizeof(array) / sizeof((array)[0]))

extern "C" int FS_ReadFile(const char *, void **);
extern "C" void FS_FreeFile(void *buffer);
static int XModelSurfsPrecache(
	XModel *model, const char *name, void *(*alloc)(int),
	short numSurfs, const char *modelName, XModelSurfs *outSurfs);

struct ModelPiece
{
	XModel *model;
	float origin[3];
};
struct ModelPieces
{
	const char *name;
	int count;
	ModelPiece *pieces;
};

/*
=============
MatrixTransformVectorQuatTransInternal
=============
*/
inline void MatrixTransformVectorQuatTransInternal(const float *vector, const DObjAnimMat *pose, float *out)
{
	float axis[3][3];
	LocalConvertQuatToMat(pose, axis);
	out[0] = vector[0] * axis[0][0] + vector[1] * axis[1][0] + vector[2] * axis[2][0] + pose->trans[0];
	out[1] = vector[0] * axis[0][1] + vector[1] * axis[1][1] + vector[2] * axis[2][1] + pose->trans[1];
	out[2] = vector[0] * axis[0][2] + vector[1] * axis[1][2] + vector[2] * axis[2][2] + pose->trans[2];
}

/*
=============
ModelRead
=============
*/
template <class T>
T ModelRead(const byte **position)
{
	union SerializedValue
	{
		T value;
		byte bytes[sizeof(T)];
	} read;
	memcpy(read.bytes, *position, sizeof(T));
	*position += sizeof(T);
	return read.value;
}

/*
=============
ConsumeQuatNoSwap
=============
*/
static void ConsumeQuatNoSwap(const byte **position, short *quaternion)
{
	quaternion[0] = ModelRead<short>(position);
	quaternion[1] = ModelRead<short>(position);
	quaternion[2] = ModelRead<short>(position);
	int iQ[4];
	iQ[0] = quaternion[0];
	iQ[1] = quaternion[1];
	iQ[2] = quaternion[2];
	iQ[3] = 32767 * 32767 - iQ[2] * iQ[2] - iQ[1] * iQ[1] - iQ[0] * iQ[0];
	if (iQ[3] > 0)
	{
		const float rounded = ::sqrt((float)iQ[3]) + 0.5;
		iQ[3] = (int)RadFloatFloor(rounded);
	}
	else
		iQ[3] = 0;
	iassert(iQ[3] == (short)iQ[3]);
	quaternion[3] = (short)iQ[3];
}

/*
=============
XModelCalcBasePose
=============
*/
static void XModelCalcBasePose(XModelPartsLoad *parts)
{
	float tempQuat[4];
	unsigned char *parentList = parts->parentList;
	const int numBones = parts->numBones;
	short *quats = parts->quats;
	float *trans = parts->trans;
	DObjAnimMat *quatTrans = parts->baseMat;
	int remaining;

	for (remaining = parts->numRootBones; remaining; --remaining, ++quatTrans)
	{
		Vec3Set(quatTrans->quat, 0.0f, 0.0f, 0.0f);
		quatTrans->quat[3] = 1.0f;
		Vec3Set(quatTrans->trans, 0.0f, 0.0f, 0.0f);
		quatTrans->transWeight = 2.0f;
	}

	for (remaining = numBones - parts->numRootBones; remaining;
	     --remaining, quats += 4, trans += 3, ++quatTrans, ++parentList)
	{
		tempQuat[0] = quats[0] * (1.0f / 32767.0f);
		tempQuat[1] = quats[1] * (1.0f / 32767.0f);
		tempQuat[2] = quats[2] * (1.0f / 32767.0f);
		tempQuat[3] = quats[3] * (1.0f / 32767.0f);
		QuatMultiply(tempQuat, quatTrans[-*parentList].quat, quatTrans->quat);

		SkelSetQuatWeight(quatTrans);

		MatrixTransformVectorQuatTransInternal(
		    trans, &quatTrans[-*parentList], quatTrans->trans);
	}
}

/*
=============
IteratePointKMeans
=============
*/
static unsigned int IteratePointKMeans(const float points[][3], unsigned int pointCount, float samples[][3], unsigned int sampleCount, float *maxMoveSq)
{
	float newMeans[16][3];
	unsigned int newCounts[16];
	vassert(sampleCount <= ARRAY_COUNT(newMeans), "%i, %i", sampleCount, ARRAY_COUNT(newMeans));
	memset(newMeans, 0, sampleCount * sizeof(newMeans[0]));
	memset(newCounts, 0, sampleCount * sizeof(newCounts[0]));
	unsigned int meanIndex;
	for (unsigned int pointIndex = 0; pointIndex < pointCount; ++pointIndex)
	{
		float delta[3];
		Vec3Sub(samples[0], points[pointIndex], delta);
		float bestDistSq = Vec3LengthSq(delta);
		unsigned int bestIndex = 0;
		for (meanIndex = 1; meanIndex < sampleCount; ++meanIndex)
		{
			float delta[3];
			Vec3Sub(samples[meanIndex], points[pointIndex], delta);
			float distSq = Vec3LengthSq(delta);
			if (distSq < bestDistSq)
			{
				bestDistSq = distSq;
				bestIndex = meanIndex;
			}
		}
		Vec3Add(newMeans[bestIndex], points[pointIndex], newMeans[bestIndex]);
		++newCounts[bestIndex];
	}
	*maxMoveSq = 0;
	unsigned int usedCount = 0;
	for (meanIndex = 0; meanIndex < sampleCount; ++meanIndex)
	{
		if ((float)newCounts[meanIndex] != 0.0f)
		{
			float newMean[3];
			Vec3Scale(newMeans[meanIndex], 1.0f / (float)newCounts[meanIndex], newMean);
			float delta[3];
			Vec3Sub(samples[meanIndex], newMean, delta);
			float moveSq = Vec3LengthSq(delta);
			if (*maxMoveSq < moveSq)
				*maxMoveSq = moveSq;
			Vec3Copy(newMean, samples[usedCount]);
			++usedCount;
		}
	}
	iassert(usedCount);
	return usedCount;
}

/*
=============
XModelPartsLoadFile
=============
*/
static XModelPartsLoad *XModelPartsLoadFile(
	XModel *model, const char *name, void *(*alloc)(int))
{
	char filename[64];
	unsigned char *buf;
	if (Com_sprintf(filename, sizeof(filename), "xmodelparts/%s", name) < 0)
	{
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: filename '%s' too long\n", filename);
		return 0;
	}

	const int fileSize = FS_ReadFile(filename, (void **)(&buf));
	if (fileSize < 0)
	{
		iassert(!buf);
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: xmodelparts '%s' not found\n", name);
		return 0;
	}
	if (!fileSize)
	{
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: xmodelparts '%s' has 0 length\n", name);
		FS_FreeFile(buf);
		return 0;
	}
	iassert(buf);

	const byte *pos = buf;
	const short version = ModelRead<short>(&pos);
	if (version != XMODEL_VERSION)
	{
		FS_FreeFile(buf);
		Com_PrintError(
		    CON_CHANNEL_ANIM, "ERROR: xmodelparts '%s' out of date (version %d, expecting %d).\n",
		    name, version, XMODEL_VERSION);
		return 0;
	}

	const short numChildBones = ModelRead<short>(&pos);
	const int numRootBones = ModelRead<short>(&pos);
	const int numBones = numRootBones + numChildBones;
	unsigned short *boneNames = (unsigned short *)alloc(2 * numBones);
	model->memUsage += 2 * numBones;
	if (numBones >= DOBJ_MAX_PARTS)
	{
		FS_FreeFile(buf);
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: xmodel '%s' has more than %d bones\n", name, DOBJ_MAX_PARTS - 1);
		return 0;
	}

	const int parentListBytes = numChildBones;
	unsigned char *parentList = parentListBytes
	                                ? (unsigned char *)alloc(parentListBytes)
	                                : 0;
	model->memUsage += parentListBytes;
	XModelPartsLoad *modelParts = (XModelPartsLoad *)alloc(sizeof(XModelPartsLoad));
	model->memUsage += sizeof(XModelPartsLoad);
	modelParts->parentList = parentList;
	modelParts->boneNames = boneNames;
	int allocationSize = sizeof(DObjAnimMat) * numBones;
	modelParts->baseMat = (DObjAnimMat *)alloc(allocationSize);
	model->memUsage += allocationSize;
	if (numChildBones)
	{
		modelParts->quats = (short *)alloc(8 * numChildBones);
		model->memUsage += 8 * numChildBones;
		allocationSize = 16 * numChildBones;
		modelParts->trans = (float *)alloc(allocationSize);
		model->memUsage += allocationSize;
	}
	else
	{
		modelParts->quats = 0;
		modelParts->trans = 0;
	}
	modelParts->partClassification = (unsigned char *)alloc(numBones);
	model->memUsage += numBones;
	modelParts->numBones = (unsigned char)numBones;
	modelParts->numRootBones = (unsigned char)numRootBones;
	iassert(modelParts->numBones == numBones);
	iassert(modelParts->numRootBones == numRootBones);

	short *quats = modelParts->quats;
	float *trans = modelParts->trans;
	int i;
	for (i = numRootBones; i < numBones; ++i)
	{
		const unsigned int index = *pos++;
		iassert(index >= 0);
		iassert(index < i);
		*parentList = (unsigned char)(i - index);
		iassert(i - index == *parentList);
		trans[0] = ModelRead<float>(&pos);
		trans[1] = ModelRead<float>(&pos);
		trans[2] = ModelRead<float>(&pos);
		ConsumeQuatNoSwap(&pos, quats);
		quats += 4;
		trans += 3;
		++parentList;
	}
	for (i = 0; i < numBones; ++i)
	{
		const char *boneName = (const char *)pos;
		const unsigned int length = strlen(boneName) + 1;
		boneNames[i] = (unsigned short)SL_GetStringOfSize(boneName, 0, length, MT_TYPE_MODEL_PART);
		pos += length;
	}
	memcpy(modelParts->partClassification, pos, numBones);
	pos += numBones;
	const bool useBones = *pos++ != 0;
	FS_FreeFile(buf);
	XModelCalcBasePose(modelParts);
	if (!useBones)
		memset(modelParts->trans, 0, 16 * numChildBones);
	return modelParts;
}

/*
=============
XModelLoadConfigFile
=============
*/
static bool XModelLoadConfigFile(const char *name, const byte **pos, XModelConfig *config)
{
	const short version = ModelRead<short>(pos);
	if (version != XMODEL_VERSION)
	{
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: xmodel '%s' out of date (version %d, expecting %d).\n",
		               name, version, XMODEL_VERSION);
		return false;
	}
	config->flags = **pos;
	++*pos;
	config->mins[0] = ModelRead<float>(pos);
	config->mins[1] = ModelRead<float>(pos);
	config->mins[2] = ModelRead<float>(pos);
	config->maxs[0] = ModelRead<float>(pos);
	config->maxs[1] = ModelRead<float>(pos);
	config->maxs[2] = ModelRead<float>(pos);
	strcpy(config->physicsPresetFilename, (const char *)(*pos));
	*pos += strlen((const char *)(*pos)) + 1;
	strcpy(config->physicsConstraintsFilename, (const char *)(*pos));
	*pos += strlen((const char *)(*pos)) + 1;
	for (int lod = 0; lod < MAX_LODS; ++lod)
	{
		config->entries[lod].dist = ModelRead<float>(pos);
		strcpy(config->entries[lod].filename, (const char *)(*pos));
		*pos += strlen((const char *)(*pos)) + 1;
	}
	config->collLod = ModelRead<int>(pos);
	return true;
}

/*
=============
XModelLoadCollData
=============
*/
static void XModelLoadCollData(
	const byte **pos, XModel *model, void *(*alloc)(int), const char *name)
{
	iassert(!model->contents);
	float plane[4], svec[4], tvec[4];
	model->numCollSurfs = ModelRead<int>(pos);
	if (model->numCollSurfs)
	{
		model->collSurfs = (XModelCollSurf_s *)alloc(sizeof(XModelCollSurf_s) * model->numCollSurfs);
		for (int surfIndex = 0; surfIndex < model->numCollSurfs; ++surfIndex)
		{
			XModelCollSurf_s *surf = &model->collSurfs[surfIndex];
			const int numCollTris = ModelRead<int>(pos);
			iassert(numCollTris);
			surf->numCollTris = numCollTris;
			surf->collTris = (XModelCollTri_s *)alloc(sizeof(XModelCollTri_s) * numCollTris);
			for (int triIndex = 0; triIndex < numCollTris; ++triIndex)
			{
				plane[0] = ModelRead<float>(pos);
				plane[1] = ModelRead<float>(pos);
				plane[2] = ModelRead<float>(pos);
				plane[3] = ModelRead<float>(pos);
				vassert((I_fabs(Vec3Length(plane) - 1.0f) < 0.01f), "(name) = %s", name);
				svec[0] = ModelRead<float>(pos);
				svec[1] = ModelRead<float>(pos);
				svec[2] = ModelRead<float>(pos);
				svec[3] = ModelRead<float>(pos);
				tvec[0] = ModelRead<float>(pos);
				tvec[1] = ModelRead<float>(pos);
				tvec[2] = ModelRead<float>(pos);
				tvec[3] = ModelRead<float>(pos);
				XModelCollTri_s *tri = &surf->collTris[triIndex];
				Vec4Copy(plane, tri->plane);
				Vec4Copy(svec, tri->svec);
				Vec4Copy(tvec, tri->tvec);
			}
			surf->mins[0] = ModelRead<float>(pos) - 0.001f;
			surf->mins[1] = ModelRead<float>(pos) - 0.001f;
			surf->mins[2] = ModelRead<float>(pos) - 0.001f;
			surf->maxs[0] = ModelRead<float>(pos) + 0.001f;
			surf->maxs[1] = ModelRead<float>(pos) + 0.001f;
			surf->maxs[2] = ModelRead<float>(pos) + 0.001f;
			surf->boneIdx = ModelRead<int>(pos);
			surf->contents = ModelRead<int>(pos) & ~(CONTENTS_TRANSLUCENT | CONTENTS_NONCOLLIDING);
			iassert(!surf->contents || (surf->boneIdx >= 0));
			surf->surfFlags = ModelRead<int>(pos);
			model->contents |= surf->contents;
		}
	}
	else
	{
		iassert(!model->collSurfs);
	}
}

/*
=============
XModelPartsPrecache
=============
*/
static XModelPartsLoad *XModelPartsPrecache(XModel *model, const char *name, void *(*alloc)(int))
{
	XModelPartsLoad *parts = XModelPartsFindData(name);
	if (parts)
		return parts;
	parts = XModelPartsLoadFile(model, name, alloc);
	if (!parts)
	{
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: Cannot find xmodelparts '%s'.\n", name);
		return 0;
	}
	XModelPartsSetData(name, parts, alloc);
	return parts;
}

/*
=============
XModelCopyXModelParts
=============
*/
void XModelCopyXModelParts(const XModelPartsLoad *modelParts, XModel *model)
{
	model->numBones = modelParts->numBones;
	model->numRootBones = modelParts->numRootBones;
	model->boneNames = modelParts->boneNames;
	model->parentList = modelParts->parentList;
	model->quats = modelParts->quats;
	model->trans = modelParts->trans;
	model->partClassification = modelParts->partClassification;
	model->baseMat = modelParts->baseMat;
}

/*
=============
XModelAllowLoadMesh
=============
*/
static bool XModelAllowLoadMesh()
{
	return true;
}

/*
=============
XModelReadSurfaces
=============
*/
static void XModelReadSurfaces(XModel *model, const char *name, XModelSurfs *surfaces, int partBits[4], int count, const byte **position, void *(*alloc)(int))
{
	XSurface *surfaceBase = surfaces->surfs;
	for (int i = 0; i < count; ++i)
	{
		XSurface *surface = &surfaceBase[i];
		XModelReadSurface(model, position, alloc, surface, i);
		partBits[0] |= surface->partBits[0];
		partBits[1] |= surface->partBits[1];
		partBits[2] |= surface->partBits[2];
		partBits[3] |= surface->partBits[3];
	}
}

/*
=============
XModelLoadFile
=============
*/
static XModel *XModelLoadFile(const char *name, void *(*alloc)(int), void *(*allocColl)(int))
{
	char path[64];
	char materialName[256];
	void *buf;
	const byte *pos;
	XModelConfig config;
	XModelSurfs loadedSurfs;
	float diff[3];
	float axis[3][3];

	if (Com_IsLegacyXModelName(name))
	{
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: Remove xmodel prefix from model name '%s'\n", name);
		return 0;
	}
	if (Com_sprintf(path, sizeof(path), "xmodel/%s", name) < 0)
	{
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: filename '%s' too long\n", path);
		return 0;
	}

	const int length = FS_ReadFile(path, &buf);
	if (length < 0)
	{
		iassert(!buf);
		if (strstr(name, "shadow"))
			return 0;
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: xmodel '%s' not found\n", name);
		return 0;
	}
	if (!length)
	{
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: xmodel '%s' has 0 length\n", name);
		FS_FreeFile(buf);
		return 0;
	}
	pos = (unsigned char *)buf;
	if (!XModelLoadConfigFile(name, &pos, &config))
	{
		FS_FreeFile(buf);
		return 0;
	}

	XModel *model = (XModel *)alloc(sizeof(XModel));
	model->memUsage = sizeof(XModel);
	XModelLoadCollData(&pos, model, allocColl, name);
	model->numLods = 0;
	const byte *surfaceNames = pos;
	int numsurfs = 0;
	for (int i = 0; i < MAX_LODS; ++i)
	{
		XModelLodInfo *info = &model->lodInfo[i];
		if (config.entries[i].filename[0])
		{
			iassert(i == model->numLods);
			++model->numLods;
			info->numsurfs = ModelRead<unsigned short>(&pos);
			numsurfs += info->numsurfs;
			for (int surface = 0; surface < info->numsurfs; ++surface)
			{
				const char *surfaceName = (const char *)pos;
				pos += strlen(surfaceName) + 1;
			}
		}
		info->dist = config.entries[i].dist == 0.0f ? 1000000.0f : config.entries[i].dist;
	}
	iassert(model->numLods);
	XModelPartsLoad *parts = XModelPartsPrecache(model, config.entries[0].filename, alloc);
	if (!parts)
	{
		FS_FreeFile(buf);
		return 0;
	}
	XModelCopyXModelParts(parts, model);
	const int numBones = model->numBones;
	XBoneInfo *boneInfos = (XBoneInfo *)alloc(sizeof(XBoneInfo) * numBones);
	model->memUsage += sizeof(XBoneInfo) * numBones;
	for (int bone = 0; bone < numBones; ++bone)
	{
		XBoneInfo *info = &boneInfos[bone];
		float *mins = info->bounds[0];
		mins[0] = ModelRead<float>(&pos);
		mins[1] = ModelRead<float>(&pos);
		mins[2] = ModelRead<float>(&pos);
		float *maxs = info->bounds[1];
		maxs[0] = ModelRead<float>(&pos);
		maxs[1] = ModelRead<float>(&pos);
		maxs[2] = ModelRead<float>(&pos);
		float *offset = info->offset;
		offset[0] = (mins[0] + maxs[0]) * 0.5;
		offset[1] = (mins[1] + maxs[1]) * 0.5;
		offset[2] = (mins[2] + maxs[2]) * 0.5;
		Vec3Sub(maxs, offset, diff);
		info->radiusSquared = Vec3LengthSq(diff);
	}
	model->boneInfo = boneInfos;
	model->lodRampType = XMODEL_LOD_RAMP_RIGID;
	pos = surfaceNames;
	if (XModelAllowLoadMesh())
	{
		iassert(config.entries[0].filename[0]);
		model->numsurfs = (unsigned char)numsurfs;
		iassert(model->numsurfs == numsurfs);
		model->surfs = (XSurface *)alloc(sizeof(XSurface) * numsurfs);
		model->materialHandles = (Material **)alloc(sizeof(Material *) * numsurfs);
		int surfIndex = 0;
		for (int i = 0; i < MAX_LODS; ++i)
		{
			XModelLodInfo *modelLodInfo = &model->lodInfo[i];
			if (!config.entries[i].filename[0])
				continue;
			pos += sizeof(unsigned short);
			if (!XModelSurfsPrecache(model, config.entries[i].filename, alloc,
			                         modelLodInfo->numsurfs, name, &loadedSurfs))
			{
				FS_FreeFile(buf);
				return 0;
			}
			memcpy(modelLodInfo->partBits, loadedSurfs.partBits, sizeof(modelLodInfo->partBits));
			modelLodInfo->surfIndex = (unsigned short)surfIndex;
			iassert(modelLodInfo->surfIndex == surfIndex);
			for (int surface = 0; surface < modelLodInfo->numsurfs; ++surface)
			{
				const char *material = (const char *)pos;
				pos += strlen(material) + 1;
				if (!strcmp(material, "$default"))
					material = "$default3d";
				I_strncpyz(materialName, material, sizeof(materialName));
				I_strlwr(materialName);
				model->materialHandles[surfIndex] = (Material *)alloc(strlen(materialName) + 1);
				strcpy((char *)model->materialHandles[surfIndex], materialName);
				if (loadedSurfs.surfs[surface].deformed)
					model->lodRampType = XMODEL_LOD_RAMP_SKINNED;
				memcpy(&model->surfs[surfIndex], &loadedSurfs.surfs[surface], sizeof(XSurface));
				++surfIndex;
			}
		}
		iassert(surfIndex == numsurfs);
		Vec3Set(axis[0], 1.0f, 0.0f, 0.0f);
		Vec3Set(axis[1], 0.0f, 1.0f, 0.0f);
		Vec3Set(axis[2], 0.0f, 0.0f, 1.0f);
		R_GetXModelBounds(model, axis, model->mins, model->maxs);
	}
	FS_FreeFile(buf);
	iassert(config.maxs[0] >= 0.0f);
	model->radius = config.maxs[0];
	model->collLod = (short)config.collLod;
	iassert(model->collLod < model->numLods);
	model->flags = config.flags;
	model->physPreset = 0;
	model->physConstraints = 0;
	model->physGeoms = 0;
	model->collmap = 0;
	return model;
}

/*
=============
R_XModelSurfsLoadFile
=============
*/
static XModelSurfs *R_XModelSurfsLoadFile(
	XModel *model, const char *name, void *(*alloc)(int),
	short modelNumSurfs, const char *modelName)
{
	const byte *pos;
	char filename[64];
	unsigned char *buffer;
	if (Com_sprintf(filename, sizeof(filename), "xmodelsurfs/%s", name) < 0)
	{
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: filename '%s' too long\n", filename);
		return 0;
	}
	const int fileSize = FS_ReadFile(filename, (void **)(&buffer));
	if (fileSize < 0)
	{
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: xmodelsurf '%s' not found\n", name);
		return 0;
	}
	if (!fileSize)
	{
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: xmodelsurf '%s' has 0 length\n", name);
		FS_FreeFile(buffer);
		return 0;
	}
	pos = buffer;
	const short version = ModelRead<short>(&pos);
	if (version != XMODEL_VERSION)
	{
		FS_FreeFile(buffer);
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: xmodelsurfs '%s' out of date (version %d, expecting %d).\n", name, version, XMODEL_VERSION);
		return 0;
	}
	const short numSurfs = ModelRead<short>(&pos);
	if (numSurfs != modelNumSurfs)
	{
		FS_FreeFile(buffer);
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: File conflict (between non-iwd and iwd file) on xmodelsurfs '%s' for xmodel '%s'.\n"
		               "Rename the export file to fix.\n",
		               name, modelName);
		return 0;
	}
	const int size = sizeof(XSurface) * modelNumSurfs + sizeof(XModelSurfs);
	XModelSurfs *modelSurfs = (XModelSurfs *)alloc(size);
	model->memUsage += size;
	modelSurfs->surfs = (XSurface *)(modelSurfs + 1);
	XModelReadSurfaces(model, name, modelSurfs, modelSurfs->partBits, modelNumSurfs, &pos, alloc);
	FS_FreeFile(buffer);
	return modelSurfs;
}

/*
=============
XModelSurfsPrecache
=============
*/
static int XModelSurfsPrecache(
	XModel *model, const char *name, void *(*alloc)(int),
	short numSurfs, const char *modelName, XModelSurfs *outSurfs)
{
	XModelSurfs *surfs = XModelSurfsFindData(name);
	if (surfs)
	{
		memcpy(outSurfs, surfs, sizeof(*outSurfs));
		return 1;
	}
	surfs = R_XModelSurfsLoadFile(model, name, alloc, numSurfs, modelName);
	if (!surfs)
	{
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: Cannot find 'xmodelsurfs '%s'.\n", name);
		return 0;
	}
	XModelSurfsSetData(name, surfs, alloc);
	memcpy(outSurfs, surfs, sizeof(*outSurfs));
	return 1;
}

/*
=============
R_GetXModelBounds
=============
*/
void R_GetXModelBounds(XModel *model, const float axis[3][3], float mins[3], float maxs[3])
{
	Vec3Set(mins, FLT_MAX, FLT_MAX, FLT_MAX);
	Vec3Set(maxs, -FLT_MAX, -FLT_MAX, -FLT_MAX);
	XSurface *surfaces;
	int surfaceCount = XModelGetSurfaces(model, &surfaces, 0);
	iassert(surfaceCount > 0);
	float (*verts)[3] = (float (*)[3])Hunk_AllocateTempMemoryInternal(32768 * 3 * sizeof(float));
	for (int surfIndex = 0; surfIndex < surfaceCount; ++surfIndex)
	{
		XSurface *surface = &surfaces[surfIndex];
		int vertCount = XSurfaceGetNumVerts(surface);
		iassert(vertCount > 0);
		XSurfaceGetVerts(surface, verts[0], 0, 0);
		for (int vertIndex = 0; vertIndex < vertCount; ++vertIndex)
			for (int component = 0; component < 3; ++component)
			{
				float coordinate = verts[vertIndex][0] * axis[0][component] + verts[vertIndex][1] * axis[1][component] + verts[vertIndex][2] * axis[2][component];
				if (coordinate < mins[component])
					mins[component] = coordinate;
				if (coordinate > maxs[component])
					maxs[component] = coordinate;
			}
	}
	Hunk_FreeTempMemory(verts);
}

/*
=============
R_GetXModelSamplePoints
=============
*/
unsigned int R_GetXModelSamplePoints(const XModel *model, float samples[][3], unsigned int maxSamples)
{
	unsigned int samplesUsed = maxSamples;
	XSurface *surfaces;
	unsigned int surfCount = XModelGetSurfaces(model, &surfaces, 0);
	iassert(surfCount > 0);
	float (*points)[3] = (float (*)[3])Hunk_AllocateTempMemoryInternal(surfCount * 32768 * 3 * sizeof(float));
	unsigned int count = 0;
	for (unsigned int surfIndex = 0; surfIndex < surfCount; ++surfIndex)
	{
		XSurface *surface = &surfaces[surfIndex];
		unsigned int vertexCount = XSurfaceGetNumVerts(surface);
		XSurfaceGetVerts(surface, points[count], 0, 0);
		count += vertexCount;
	}
	// Seed each cluster with the midpoint of its range of vertices.
	for (unsigned int seed = 0; seed < maxSamples; ++seed)
	{
		const float *point = points[(2 * seed + 1) * count / (2 * maxSamples)];
		Vec3Copy(point, samples[seed]);
	}
	for (unsigned int iteration = 0; iteration < 100; ++iteration)
	{
		float maximumMove;
		samplesUsed = IteratePointKMeans(points, count, samples, samplesUsed, &maximumMove);
		if (maximumMove < 0.25f)
			break;
	}
	Hunk_FreeTempMemory(points);
	return samplesUsed;
}

/*
=============
XModelLoadPiecesFile
=============
*/
ModelPieces *XModelLoadPiecesFile(const char *name, void *(*alloc)(int))
{
	char filename[64];
	char pieceName[64];
	if (Com_sprintf(filename, sizeof(filename), "xmodelpieces/%s", name) < 0)
	{
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: filename '%s' too long\n", filename);
		return 0;
	}
	unsigned char *buffer;
	const int length = FS_ReadFile(filename, (void **)(&buffer));
	if (length < 0)
	{
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: xmodelpieces '%s' not found\n", name);
		return 0;
	}
	if (!length)
	{
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: xmodelpieces '%s' has 0 length\n", name);
		FS_FreeFile(buffer);
		return 0;
	}
	const unsigned char *readCursor = buffer;
	const int version = ModelRead<short>(&readCursor);
	if (version != 1)
	{
		FS_FreeFile(buffer);
		Com_PrintError(CON_CHANNEL_ANIM, "ERROR: xmodelpieces '%s' out of date (version %d, expecting %d).\n", name, version, 1);
		return 0;
	}
	ModelPieces *modelPieces = (ModelPieces *)alloc(sizeof(ModelPieces));
	modelPieces->count = ModelRead<short>(&readCursor);
	modelPieces->pieces = (ModelPiece *)alloc(sizeof(ModelPiece) * modelPieces->count);
	for (int i = 0; i < modelPieces->count; ++i)
	{
		ModelPiece *piece = &modelPieces->pieces[i];
		const int nameLength = strlen((const char *)readCursor) + 1;
		if (nameLength > (int)sizeof(pieceName))
		{
			Com_PrintError(CON_CHANNEL_ANIM, "ERROR: piecename '%s' too long\n", readCursor);
			FS_FreeFile(buffer);
			return 0;
		}
		strcpy(pieceName, (const char *)readCursor);
		readCursor += nameLength;
		piece->model = 0;
		piece->origin[0] = ModelRead<float>(&readCursor);
		piece->origin[1] = ModelRead<float>(&readCursor);
		piece->origin[2] = ModelRead<float>(&readCursor);
	}
	FS_FreeFile(buffer);
	return modelPieces;
}

/*
=============
XModelLoad
=============
*/
XModel *XModelLoad(const char *name, void *(*alloc)(int), void *(*allocColl)(int))
{
	return XModelLoadFile(name, alloc, allocColl);
}
