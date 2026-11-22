/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include "model_headers/xmodel.h"
#include "model_headers/xsurface.h"
#include "model_headers/dobj.h"
#include "universal/assertive.h"

/*
=============
XModelGetName
=============
*/
const char *XModelGetName(const XModel *model)
{
	return model->name;
}

/*
=============
XModelGetSurfaces
=============
*/
int XModelGetSurfaces(const XModel *model, XSurface **surfaces, int lod)
{
	const XModelLodInfo *info = &model->lodInfo[lod];
	*surfaces = model->surfs + info->surfIndex;
	return info->numsurfs;
}

/*
=============
XModelNumBones
=============
*/
int XModelNumBones(const XModel *model)
{
	return model->numBones;
}

/*
=============
XModelGetBoneIndex
=============
*/
int XModelGetBoneIndex(
	const XModel *model,
	unsigned int name,
	unsigned int offset,
	unsigned char *index)
{
	iassert(index);
	const unsigned int numBones = model->numBones;
	const unsigned short *boneNames = model->boneNames;
	iassert(numBones < DOBJ_MAX_PARTS);
	for (unsigned int localBoneIndex = 0;
	     localBoneIndex < numBones;
	     ++localBoneIndex)
	{
		if (name == boneNames[localBoneIndex])
		{
			*index = localBoneIndex + offset;
			iassert(*index == offset + localBoneIndex);
			return 1;
		}
	}
	return 0;
}

/*
=============
XModelGetBasePose
=============
*/
const DObjAnimMat *XModelGetBasePose(const XModel *model)
{
	return model->baseMat;
}
