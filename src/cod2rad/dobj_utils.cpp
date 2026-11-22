/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "model_headers/dobj.h"
#include "model_headers/xmodel.h"
#include "universal/assertive.h"

/*
=============
DObjGetSurfaces
=============
*/
int DObjGetSurfaces(const DObj_s *obj, int *partBits, const char *lods)
{
	int j;
	int numBones;
	int boneIndex;
	int numModels;
	XModel *model;
	int surfaceCount;
	int targBoneIndexLow;
	int lod;
	int targBoneIndexHigh;
	int surfPartBits[7];
	XModel **models;

	numModels = obj->numModels;
	iassert(numModels);
	models = obj->models;
	model = *models;
	numBones = XModelNumBones(model);
	lod = *lods;
	if (lod >= 0)
	{
		const XModelLodInfo *info = &model->lodInfo[lod];
		surfaceCount = info->numsurfs;
		partBits[0] = info->partBits[0];
		partBits[1] = info->partBits[1];
		partBits[2] = info->partBits[2];
		partBits[3] = info->partBits[3];
	}
	else
	{
		surfaceCount = 0;
		partBits[0] = 0;
		partBits[1] = 0;
		partBits[2] = 0;
		partBits[3] = 0;
	}
	boneIndex = numBones;
	surfPartBits[0] = 0;
	surfPartBits[1] = 0;
	surfPartBits[2] = 0;
	for (j = 1; j < numModels;)
	{
		model = models[j];
		numBones = XModelNumBones(model);
		lod = lods[j];
		if (lod >= 0)
		{
			const XModelLodInfo *info = &model->lodInfo[lod];
			surfaceCount += info->numsurfs;
			surfPartBits[3] = info->partBits[0];
			surfPartBits[4] = info->partBits[1];
			surfPartBits[5] = info->partBits[2];
			surfPartBits[6] = info->partBits[3];
			targBoneIndexHigh = boneIndex >> 5;
			targBoneIndexLow = boneIndex & 31;
			if ((boneIndex & 31) != 0)
			{
				const int leftShift = 32 - targBoneIndexLow;
				partBits[0] |= (unsigned int)surfPartBits[3 - targBoneIndexHigh] >> targBoneIndexLow;
				partBits[1] |= ((unsigned int)surfPartBits[4 - targBoneIndexHigh] >> targBoneIndexLow) | (surfPartBits[3 - targBoneIndexHigh] << leftShift);
				partBits[2] |= ((unsigned int)surfPartBits[5 - targBoneIndexHigh] >> targBoneIndexLow) | (surfPartBits[4 - targBoneIndexHigh] << leftShift);
				partBits[3] |= ((unsigned int)surfPartBits[6 - targBoneIndexHigh] >> targBoneIndexLow) | (surfPartBits[5 - targBoneIndexHigh] << leftShift);
			}
			else
			{
				partBits[0] |= surfPartBits[3 - targBoneIndexHigh];
				partBits[1] |= surfPartBits[4 - targBoneIndexHigh];
				partBits[2] |= surfPartBits[5 - targBoneIndexHigh];
				partBits[3] |= surfPartBits[6 - targBoneIndexHigh];
			}
		}
		++j;
		boneIndex += numBones;
	}
	return surfaceCount;
}

/*
=============
DObjCreateSkel
=============
*/
void DObjCreateSkel(const DObj_s *obj, char *buf, int timeStamp)
{
	DSkel *skel = (DSkel *)(&obj->skel);
	skel->mat = (DObjAnimMat *)buf;
	skel->timeStamp = timeStamp;
}
