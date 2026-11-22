/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include <string.h>
#include "rad_math_inlines.h"
#include "model_headers/dobj.h"
#include "model_headers/xmodel.h"
#include "model_headers/xsurface.h"
#include "scr_stringlist.h"
#include "universal/assertive.h"
#include "model_headers/model_types.h"
#include "cmdlib.h"

enum
{
	NO_BONEINDEX = 255
};
static unsigned int g_empty = 0u;

void *MT_Alloc(int numBytes, int type);
void MT_Free(void *p, int numBytes);

/*
=============
DObjInit
=============
*/
void DObjInit()
{
	unsigned int duplicatePartBits[5];

	memset(duplicatePartBits, 0, sizeof(duplicatePartBits));
	g_empty = SL_GetStringOfSize(
	    (const char *)duplicatePartBits,
	    0,
	    4 * sizeof(unsigned int) + 1,
	    MT_TYPE_MODEL_DUPLICATE_PARTS);
}

/*
=============
DObjSetTree
=============
*/
void DObjSetTree(DObj_s *obj, XAnimTree_s *tree)
{
	obj->tree = tree;
}

/*
=============
DObjDumpInfo
=============
*/
void DObjDumpInfo(const DObj_s *obj)
{
	if (!obj)
	{
		Com_Printf(CON_CHANNEL_ANIM, "No Dobj\n");
		return;
	}
	int i;
	int j;
	int numBones;
	int numModels;
	int boneIndex;
	const unsigned char *pos;
	const XModel *model;
	XModel **models;

	Com_Printf(CON_CHANNEL_ANIM, "\nModels:\n");
	numModels = obj->numModels;
	models = obj->models;
	boneIndex = 0;
	for (j = 0; j < numModels; ++j)
	{
		model = models[j];
		Com_Printf(CON_CHANNEL_ANIM, "%d: '%s'\n", boneIndex, model->name);
		boneIndex += model->numBones;
	}
	Com_Printf(CON_CHANNEL_ANIM, "\nBones:\n");
	numBones = obj->numBones;
	for (i = 0; i < numBones; ++i)
		Com_Printf(CON_CHANNEL_ANIM, "Bone %d: '%s'\n", i, DObjGetBoneName(obj, i));
	if (obj->duplicateParts)
	{
		Com_Printf(CON_CHANNEL_ANIM, "\nPart duplicates:\n");
		pos = (const unsigned char *)SL_ConvertToString(obj->duplicateParts) + 16;
		while (*pos)
		{
			Com_Printf(CON_CHANNEL_ANIM, "%d ('%s') -> %d ('%s')\n", pos[0] - 1,
			           DObjGetBoneName(obj, pos[0] - 1), pos[1] - 1, DObjGetBoneName(obj, pos[1] - 1));
			pos += 2;
		}
	}
	else
		Com_Printf(CON_CHANNEL_ANIM, "\nNo part duplicates.\n");
	Com_Printf(CON_CHANNEL_ANIM, "\n");
}

/*
=============
DObjDumpCreationInfo
=============
*/
static void DObjDumpCreationInfo(
	DObjModel_s *dobjModels,
	unsigned int numModels)
{
	int i;
	unsigned int j;
	int numBones;
	XModel *model;
	unsigned int boneIndex;

	boneIndex = 0;
	for (j = 0; j < numModels; ++j)
	{
		model = dobjModels[j].model;
		Com_Printf(CON_CHANNEL_ANIM, "Model '%s':\n", XModelGetName(model));
		numBones = XModelNumBones(model);
		for (i = 0; i < numBones; ++i)
		{
			Com_Printf(CON_CHANNEL_ANIM, "Bone %d: '%s'\n", boneIndex, SL_ConvertToString(model->boneNames[i]));
			++boneIndex;
		}
	}
}

/*
=============
DObjCreateDuplicateParts
=============
*/
static void DObjCreateDuplicateParts(DObj_s *obj, DObjModel_s *dobjModels, unsigned int numModels)
{
	XModel *models[DOBJ_MAX_SUBMODELS];
	int matOffset[DOBJ_MAX_SUBMODELS];
	byte modelParents[DOBJ_MAX_SUBMODELS];
	int duplicatePartBits[4 * sizeof(int) + 128 * 2 + 1];

	byte *duplicateParts = (byte *)(duplicatePartBits + 4);
	memset(duplicatePartBits, 0, 4 * sizeof(int));
	int len = 0;
	int boneCount = 0;
	DObjModel_s *dobjModel = dobjModels;
	for (unsigned int currNumModels = 0; currNumModels < numModels; ++currNumModels, ++dobjModel)
	{
		int boneIndex = boneCount;
		XModel *model = dobjModel->model;
		iassert(model);
		boneCount += XModelNumBones(model);
		if (boneCount > DOBJ_MAX_PARTS)
		{
			iassert(currNumModels);
			DObjDumpCreationInfo(dobjModels, numModels);
			Com_Error(ERR_DROP, "dobj for xmodel '%s' has more than %d bones (see console for details)", models[0]->name, DOBJ_MAX_PARTS);
		}
		models[currNumModels] = model;
		modelParents[currNumModels] = NO_BONEINDEX;
		matOffset[currNumModels] = boneIndex;
		if (dobjModel->ignoreCollision)
			obj->ignoreCollision |= 1u << currNumModels;
		if (!currNumModels)
			continue;

		unsigned int name = dobjModel->boneName;
		int modelIndex;
		if (name && SL_ConvertToString(name)[0])
		{
			for (modelIndex = currNumModels - 1; modelIndex >= 0; --modelIndex)
			{
				if (XModelGetBoneIndex(models[modelIndex], name, matOffset[modelIndex], &modelParents[currNumModels]))
					goto nextModel;
			}
			Com_PrintWarning(CON_CHANNEL_ANIM, "WARNING: Part '%s' not found in model '%s' or any of its descendants\n",
			                 SL_ConvertToString(name), models[0]->name);
			iassert(modelParents[currNumModels] == NO_BONEINDEX);
			continue;
		}

		{
			int numBones = model->numBones;
			unsigned short *boneNames = model->boneNames;
			bool bRootMeld = false;
			for (int localBoneIndex = 0; localBoneIndex < numBones; ++localBoneIndex)
			{
				name = boneNames[localBoneIndex];
				byte parentIndex;
				for (modelIndex = currNumModels - 1; modelIndex >= 0; --modelIndex)
				{
					if (XModelGetBoneIndex(models[modelIndex], name, matOffset[modelIndex], &parentIndex))
					{
						vassert(parentIndex != 255, "(parentIndex) = %i", parentIndex);
						vassert(parentIndex != 254, "(parentIndex) = %i", parentIndex);
						iassert(parentIndex != boneIndex + localBoneIndex);
						if (!localBoneIndex)
							bRootMeld = true;
						iassert(boneIndex + localBoneIndex + 1 < 256);
						iassert(parentIndex + 1 < 256);
						iassert(parentIndex < boneIndex + localBoneIndex);
						int index = boneIndex + localBoneIndex;
						duplicateParts[len] = (byte)(index + 1);
						duplicatePartBits[index >> 5] |= 0x80000000u >> (index & 31);
						iassert(duplicateParts[len]);
						++len;
						duplicateParts[len] = (byte)(parentIndex + 1);
						iassert(duplicateParts[len]);
						++len;
						break;
					}
				}
			}
			if (!bRootMeld)
				Com_PrintWarning(CON_CHANNEL_ANIM, "WARNING: Attempting to meld model, but root part '%s' of model '%s' not found in model '%s' or any of its descendants\n",
				                 SL_ConvertToString(boneNames[0]), model->name, models[0]->name);
		}
	nextModel:;
	}
	iassert(numModels == (byte)numModels);
	obj->numModels = (byte)numModels;
	iassert(boneCount == (byte)boneCount);
	obj->numBones = (byte)boneCount;
	iassert(numModels > 0);
	obj->models = (XModel **)(MT_Alloc((sizeof(*obj->models) + sizeof(byte)) * numModels, MT_TYPE_MODEL_LIST));
	memcpy(obj->models, models, sizeof(models[0]) * numModels);
	memcpy(obj->models + numModels, modelParents, numModels);
	if (!g_empty)
		DObjInit();
	iassert(g_empty);
	iassert(!obj->duplicateParts);
	if (len)
	{
		duplicateParts[len] = 0;
		++len;
		unsigned int size = 4 * sizeof(int) + len;
		obj->duplicatePartsSize = (byte)size;
		iassert(obj->duplicatePartsSize == size);
		obj->duplicateParts = SL_GetStringOfSize((const char *)duplicatePartBits, 0, obj->duplicatePartsSize, MT_TYPE_MODEL_DUPLICATE_PARTS);
	}
	else
	{
		obj->duplicatePartsSize = 17;
		obj->duplicateParts = (unsigned short)g_empty;
	}
}

/*
=============
DObjComputeBounds
=============
*/
static void DObjComputeBounds(DObj_s *obj)
{
	float maxRadius = 0.0f;
	const unsigned int numModels = obj->numModels;
	XModel **models = obj->models;
	if (numModels < 1)
	{
		obj->radius = 0.0f;
		return;
	}
	{
		// The packed model allocation appends one parent-bone byte per model.
		const byte *modelParents = (const byte *)(models + numModels);
		const byte baseModelNumBones = models[0]->numBones;
		const DObjAnimMat *boneMtxList = XModelGetBasePose(models[0]);
		for (unsigned int j = 0; j < numModels; ++j)
		{
			float modelRadius = XModelGetRadius(models[j]);
			const byte boneIndex = modelParents[j];
			float modelDistance = 0.0f;
			if (boneIndex != NO_BONEINDEX)
			{
				if (boneIndex >= baseModelNumBones)
					continue;
				const DObjAnimMat *worldBoneMtx = &boneMtxList[boneIndex];
				modelDistance = Vec3Length(worldBoneMtx->trans);
			}
			modelRadius += modelDistance;
			if (maxRadius < modelRadius)
				maxRadius = modelRadius;
		}
	}
	obj->radius = maxRadius;
	iassert(!IS_NAN(obj->radius));
}

/*
=============
DObjCreate
=============
*/
void DObjCreate(DObjModel_s *dobjModels, unsigned int numModels, XAnimTree_s *tree, void *buf, unsigned int entnum)
{
	iassert(dobjModels);
	iassert(numModels > 0);
	iassert((unsigned)numModels <= DOBJ_MAX_SUBMODELS);
	DObj_s *obj = (DObj_s *)buf;
	memset(&obj->skel, 0, sizeof(obj->skel));
	obj->duplicatePartsSize = 0;
	obj->duplicateParts = 0;
	obj->ignoreCollision = 0;
	obj->locked = 0;
	obj->entnum = entnum;
	memset(obj->hidePartBits, 0, sizeof(obj->hidePartBits));
	DObjCreateDuplicateParts(obj, dobjModels, numModels);
	DObjComputeBounds(obj);
	DObjSetTree(obj, tree);
	obj->ikStateIndex = 0;
	obj->flags = 0;
	obj->localClientIndex = -1;
}

/*
=============
DObjFree
=============
*/
void DObjFree(DObj_s *obj)
{
	unsigned short entity = obj->entnum;
	if (obj->models)
	{
		MT_Free(obj->models, (sizeof(*obj->models) + sizeof(byte)) * obj->numModels);
		obj->models = 0;
	}
	obj->numModels = 0;
	if (obj->tree)
		DObjSetTree(obj, 0);
	if (obj->duplicateParts)
	{
		if (obj->duplicateParts != g_empty)
			SL_RemoveRefToStringOfSize(obj->duplicateParts, obj->duplicatePartsSize);
		obj->duplicatePartsSize = 0;
		obj->duplicateParts = 0;
	}
	memset(obj, 0x77777777, sizeof(*obj));
	obj->entnum = entity;
}

/*
=============
DObjGetSurface
=============
*/
XSurface *DObjGetSurface(const DObj_s *obj, int modelIndex, int subMatIndex, int lod)
{
	iassert(lod >= 0);
	bcassert(subMatIndex, obj->models[modelIndex]->lodInfo[lod].numsurfs);
	const XModel *model = obj->models[modelIndex];
	int surfIndex = model->lodInfo[lod].surfIndex + subMatIndex;
	bcassert(surfIndex, model->numsurfs);
	return &model->surfs[surfIndex];
}

/*
=============
DObjGetSurfaceName
=============
*/
const char *DObjGetSurfaceName(DObj_s *obj, int modelIndex, int surfaceIndex, int lod)
{
	const XModel *model = obj->models[modelIndex];
	const char *name = (const char *)model->materialHandles[model->lodInfo[lod].surfIndex + surfaceIndex];
	return name ? name : "DEFAULT";
}

/*
=============
DObjGetBoneName
=============
*/
const char *DObjGetBoneName(const DObj_s *obj, int boneIndex)
{
	for (int i = 0; i < obj->numModels; ++i)
	{
		const XModel *model = obj->models[i];
		if (boneIndex < model->numBones)
		{
			scr_string_t name = model->boneNames[boneIndex];
			return name ? SL_ConvertToString(name) : 0;
		}
		boneIndex -= model->numBones;
	}
	return 0;
}

/*
=============
DObjCalcAnim
=============
*/
void DObjCalcAnim(const DObj_s *obj, int partBits[4])
{
	iassert(obj);
	DSkel *skel = (DSkel *)(&obj->skel);
	int animPartBits[4];
	bool endEarly = true;
	for (int i = 0; i < 4; ++i)
	{
		animPartBits[i] = ~partBits[i] | skel->partBits.anim[i];
		if (~animPartBits[i])
			endEarly = false;
	}
	if (endEarly)
		return;

	for (int i = 0; i < 4; ++i)
		skel->partBits.anim[i] |= partBits[i];

	DObjAnimMat *mat = skel->mat;
	int boneIndex = 0;
	for (int modelIndex = 0; modelIndex < obj->numModels; ++modelIndex)
	{
		const XModel *model = obj->models[modelIndex];
		int remaining = model->numRootBones;
		while (remaining)
		{
			float *trans = mat->trans;
			if (!(animPartBits[boneIndex >> 5] & (0x80000000u >> (boneIndex & 31))))
			{
				iassert(boneIndex < obj->numBones);
				mat->quat[0] = 0.0f;
				mat->quat[1] = 0.0f;
				mat->quat[2] = 0.0f;
				mat->quat[3] = 1.0f;
				Vec3Set(trans, 0.0f, 0.0f, 0.0f);
			}
			--remaining;
			++mat;
			++boneIndex;
		}

		const short *quats = model->quats;
		remaining = model->numBones - model->numRootBones;
		while (remaining)
		{
			float *trans = mat->trans;
			if (!(animPartBits[boneIndex >> 5] & (0x80000000u >> (boneIndex & 31))))
			{
				mat->quat[0] = quats[0] * (1.0f / 32767.0f);
				mat->quat[1] = quats[1] * (1.0f / 32767.0f);
				mat->quat[2] = quats[2] * (1.0f / 32767.0f);
				mat->quat[3] = quats[3] * (1.0f / 32767.0f);
				Vec3Set(trans, 0.0f, 0.0f, 0.0f);
			}
			--remaining;
			++mat;
			++boneIndex;
			quats += 4;
		}
	}
}

/*
=============
DObj_ProbeTraceNames

Reconstruction of unknown original code, see docs/RECONSTRUCTION_NOTES.md (R5).
=============
*/
void DObj_ProbeTraceNames(const char **out)
{
	out[0] = "dobjtraceline";
	out[1] = "geomtraceline";
}
