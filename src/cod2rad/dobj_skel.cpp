/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
// DObj skeleton calculation.
#include "model_headers/model_types.h"
#include "universal/assertive.h"
#include <intrin.h>
#include "rad_math_inlines.h"
#include "scr_stringlist.h"
#include "model_headers/dobj_skel_inlines.h"

#define HIGH_BIT 0x80000000

enum
{
	DUPLICATE_BONE_INDEX = 0,
	DUPLICATE_PARENT_INDEX = 1,
	DUPLICATE_RECORD_SIZE = 2,
	DUPLICATE_INDEX_BIAS = 1,
	DOBJ_PART_BITS_WORD_COUNT = 4
};

inline void LocalQuatMultiplyEquals(const float in[4], float inout[4]);
static void LocalMatrixTransformVectorQuatTransEquals(const DObjAnimMat *parent, float vector[3]);
inline void LocalQuatMultiplyReverseEquals(const float in[4], float inout[4]);
inline void LocalQuatMultiplyReverseInverse(const float in1[4], const float in2[4], float out[4]);
static void GetControlAndDuplicatePartBits(
	const DObj_s *obj,
	const int partBits[4],
	const int ignorePartBits[4],
	const int *savedDuplicatePartBits,
	int calcPartBits[4],
	int controlPartBits[4]);
static const byte *CalcSkelDuplicateBones(
	const XModel *model,
	DSkel *skel,
	int minBoneIndex,
	const byte *pos);
static void CalcSkelRootBonesNoParentOrDuplicate(const XModel *model, DSkel *skel, int minBoneIndex, int calcPartBits[4]);
static void CalcSkelRootBonesWithParent(const XModel *model, DSkel *skel, unsigned int minBoneIndex, unsigned int modelParent, int calcPartBits[4], const int controlPartBits[4]);
static void CalcSkelNonRootBones(const XModel *model, DSkel *skel, int minBoneIndex, int calcPartBits[4], const int controlPartBits[4]);

/*
=============
LocalQuatMultiplyEquals
=============
*/
inline void LocalQuatMultiplyEquals(const float in[4], float inout[4])
{
	float temp[4];
	temp[0] = inout[0] * in[3] + inout[3] * in[0] + inout[2] * in[1] - inout[1] * in[2];
	temp[1] = inout[1] * in[3] - inout[2] * in[0] + inout[3] * in[1] + inout[0] * in[2];
	temp[2] = inout[2] * in[3] + inout[1] * in[0] - inout[0] * in[1] + inout[3] * in[2];
	temp[3] = inout[3] * in[3] - inout[0] * in[0] - inout[1] * in[1] - inout[2] * in[2];
	Vec4Copy(temp, inout);
}

/*
=============
LocalMatrixTransformVectorQuatTransEquals
=============
*/
static void LocalMatrixTransformVectorQuatTransEquals(const DObjAnimMat *parent, float vector[3])
{
	float axis[3][3], transformed[2];
	LocalConvertQuatToMat(parent, axis);
	transformed[0] = vector[0] * axis[0][0] + vector[1] * axis[1][0] + vector[2] * axis[2][0] + parent->trans[0];
	transformed[1] = vector[0] * axis[0][1] + vector[1] * axis[1][1] + vector[2] * axis[2][1] + parent->trans[1];
	vector[2] = vector[0] * axis[0][2] + vector[1] * axis[1][2] + vector[2] * axis[2][2] + parent->trans[2];
	vector[0] = transformed[0];
	vector[1] = transformed[1];
}

/*
=============
LocalQuatMultiplyReverseEquals
=============
*/
inline void LocalQuatMultiplyReverseEquals(const float in[4], float inout[4])
{
	float temp[4];
	temp[0] = in[0] * inout[3] + in[3] * inout[0] + in[2] * inout[1] - in[1] * inout[2];
	temp[1] = in[1] * inout[3] - in[2] * inout[0] + in[3] * inout[1] + in[0] * inout[2];
	temp[2] = in[2] * inout[3] + in[1] * inout[0] - in[0] * inout[1] + in[3] * inout[2];
	temp[3] = in[3] * inout[3] - in[0] * inout[0] - in[1] * inout[1] - in[2] * inout[2];
	Vec4Copy(temp, inout);
}

/*
=============
LocalQuatMultiplyReverseInverse
=============
*/
inline void LocalQuatMultiplyReverseInverse(const float in1[4], const float in2[4], float out[4])
{
	out[0] = in2[0] * in1[3] - in1[0] * in2[3] - in2[2] * in1[1] + in2[1] * in1[2];
	out[1] = in2[2] * in1[0] + in2[1] * in1[3] - in1[1] * in2[3] - in1[2] * in2[0];
	out[2] = in2[2] * in1[3] - in2[1] * in1[0] + in1[1] * in2[0] - in1[2] * in2[3];
	out[3] = in2[0] * in1[0] + in1[3] * in2[3] + in2[1] * in1[1] + in2[2] * in1[2];
}

/*
=============
GetControlAndDuplicatePartBits
=============
*/
static void GetControlAndDuplicatePartBits(
	const DObj_s *obj,
	const int partBits[4],
	const int ignorePartBits[4],
	const int *savedDuplicatePartBits,
	int calcPartBits[4],
	int controlPartBits[4])
{
	const char *message;
	int boneIndex;
	DSkel *skel;
	int i;
	unsigned int boneBit;

	skel = (DSkel *)&obj->skel;
	iassert(skel);
	for (i = 0; i < DOBJ_PART_BITS_WORD_COUNT; ++i)
	{
		skel->partBits.skel[i] |= partBits[i];
		controlPartBits[i] = skel->partBits.control[i];
		calcPartBits[i] = ~(savedDuplicatePartBits[i] | ignorePartBits[i]);
#if !defined(NDEBUG)
		if (savedDuplicatePartBits[i] & controlPartBits[i])
		{
			DObjDumpInfo(obj);
			for (boneIndex = 0; boneIndex < obj->numBones; ++boneIndex)
			{
				boneBit = HIGH_BIT >> (boneIndex & PART_WORD_BIT_MASK);
				if ((boneBit & controlPartBits[boneIndex >> PART_WORD_SHIFT]) && (boneBit & savedDuplicatePartBits[boneIndex >> PART_WORD_SHIFT]))
				{
					break;
				}
			}

			if (!alwaysfails)
			{
				message = va("control/meld conflict on bone %d - see the console log for details", boneIndex);
				CoreAssert_Handler(
				    __FILE__,
				    __LINE__,
				    0,
				    message);
			}
		}
#endif
	}
}

/*
=============
CalcSkelDuplicateBones
=============
*/
static const byte *CalcSkelDuplicateBones(
	const XModel *model,
	DSkel *skel,
	int minBoneIndex,
	const byte *pos)
{
	DObjAnimMat *mat = skel->mat;
	const unsigned int maxBoneIndex = minBoneIndex + model->numBones;

	for (int boneIndex = pos[DUPLICATE_BONE_INDEX] - DUPLICATE_INDEX_BIAS;
	     boneIndex < maxBoneIndex;
	     boneIndex = pos[DUPLICATE_BONE_INDEX] - DUPLICATE_INDEX_BIAS)
	{
		iassert(pos[DUPLICATE_PARENT_INDEX] - DUPLICATE_INDEX_BIAS < boneIndex);
		memcpy(
		    &mat[boneIndex],
		    &mat[pos[DUPLICATE_PARENT_INDEX] - DUPLICATE_INDEX_BIAS],
		    sizeof(DObjAnimMat));
		pos += DUPLICATE_RECORD_SIZE;
	}

	return pos;
}

/*
=============
I_min
=============
*/
inline int I_min(int x, int y)
{
	return x <= y ? x : y;
}

/*
=============
CalcSkelRootBonesNoParentOrDuplicate
=============
*/
static void CalcSkelRootBonesNoParentOrDuplicate(
	const XModel *model,
	DSkel *skel,
	int minBoneIndex,
	int calcPartBits[4])
{
	DObjAnimMat *mat;
	int boneIndexHigh;
	int boneIndexLow;
	int bits;
	int boneBit;
	int maxBoneIndex;
	int maxBoneIndexHigh;
	int maxBoneIndexLow;
	int boneIndex;

	maxBoneIndex = minBoneIndex + model->numRootBones;
	boneIndexHigh = minBoneIndex >> 5;
	maxBoneIndexHigh = (maxBoneIndex - 1) >> 5;
	maxBoneIndex -= boneIndexHigh << 5;
	mat = skel->mat;

	for (; boneIndexHigh <= maxBoneIndexHigh; ++boneIndexHigh, maxBoneIndex -= 32)
	{
		bits = calcPartBits[boneIndexHigh];
		maxBoneIndexLow = I_min(maxBoneIndex, 32);

		for (;;)
		{
			boneIndexLow = CountLeadingZeros(bits);
			if (boneIndexLow >= maxBoneIndexLow)
				break;

			boneIndex = (boneIndexHigh << 5) + boneIndexLow;
			boneBit = 0x80000000u >> boneIndexLow;
			iassert(bits & boneBit);
			bits &= ~boneBit;
			calcPartBits[boneIndexHigh] = bits;

			DObjAnimMat *boneMat = &mat[boneIndex];
			const float lengthSq = Vec4LengthSq(boneMat->quat);
			if (lengthSq != 0.0f)
			{
				boneMat->transWeight = 2.0 / lengthSq;
			}
			else
			{
				boneMat->quat[3] = 1.0f;
				boneMat->transWeight = 2.0f;
			}
			iassert(!IS_NAN((mat[boneIndex].quat)[0]) && !IS_NAN((mat[boneIndex].quat)[1]) && !IS_NAN((mat[boneIndex].quat)[2]) && !IS_NAN((mat[boneIndex].quat)[3]));
			iassert(!IS_NAN((mat[boneIndex].trans)[0]) && !IS_NAN((mat[boneIndex].trans)[1]) && !IS_NAN((mat[boneIndex].trans)[2]));
		}
	}
}

/*
=============
CalcSkelRootBonesWithParent
=============
*/
static void CalcSkelRootBonesWithParent(const XModel *model, DSkel *skel, unsigned int minBoneIndex, unsigned int modelParent, int calcPartBits[4], const int controlPartBits[4])
{
	unsigned int maxBoneIndex = minBoneIndex + model->numRootBones;
	unsigned int boneIndexHigh = minBoneIndex >> 5;
	unsigned int maxBoneIndexHigh = (maxBoneIndex - 1) >> 5;
	maxBoneIndex -= boneIndexHigh << 5;
	DObjAnimMat *rootMat = skel->mat;
	const DObjAnimMat *parentMat = &rootMat[modelParent];
	while (boneIndexHigh <= maxBoneIndexHigh)
	{
		int bits = calcPartBits[boneIndexHigh];
		int maxBoneIndexLow = maxBoneIndex;
		if (maxBoneIndexLow > 32)
			maxBoneIndexLow = 32;
		for (;;)
		{
			unsigned int boneIndexLow = CountLeadingZeros(bits);
			if (boneIndexLow >= (unsigned int)maxBoneIndexLow)
				break;
			unsigned int boneIndex = (boneIndexHigh << 5) + boneIndexLow;
			unsigned int boneBit = 0x80000000u >> boneIndexLow;
			bits &= ~boneBit;
			calcPartBits[boneIndexHigh] = bits;
			DObjAnimMat *childMat = &skel->mat[boneIndex];
			if (!(controlPartBits[boneIndexHigh] & boneBit))
				LocalQuatMultiplyEquals(parentMat->quat, childMat->quat);
			else
			{
				float relative[4];
				LocalQuatMultiplyReverseInverse(rootMat->quat, parentMat->quat, relative);
				LocalQuatMultiplyReverseEquals(relative, childMat->quat);
				LocalQuatMultiplyEquals(rootMat->quat, childMat->quat);
			}
			SkelSetQuatWeight(childMat);
			LocalMatrixTransformVectorQuatTransEquals(parentMat, childMat->trans);
		}
		++boneIndexHigh;
		maxBoneIndex -= 32;
	}
}

/*
=============
CalcSkelNonRootBones
=============
*/
static void CalcSkelNonRootBones(const XModel *model, DSkel *skel, int minBoneIndex, int calcPartBits[4], const int controlPartBits[4])
{
	int maxBoneIndex = minBoneIndex + (model->numBones - model->numRootBones);
	int boneIndexHigh = minBoneIndex >> 5;
	int maxBoneIndexHigh = (maxBoneIndex - 1) >> 5;
	maxBoneIndex -= boneIndexHigh << 5;
	DObjAnimMat *mat = skel->mat;
	while (boneIndexHigh <= maxBoneIndexHigh)
	{
		int bits = calcPartBits[boneIndexHigh];
		int limit = maxBoneIndex;
		if (limit > 32)
			limit = 32;
		for (;;)
		{
			int boneIndexLow = CountLeadingZeros(bits);
			if (boneIndexLow >= limit)
				break;
			int boneIndex = (boneIndexHigh << 5) + boneIndexLow;
			unsigned int boneBit = 0x80000000u >> boneIndexLow;
			bits &= ~boneBit;
			calcPartBits[boneIndexHigh] = bits;
			DObjAnimMat *childMat = &mat[boneIndex];
			int local = boneIndex - minBoneIndex;
			int boneOffset = model->parentList[local];
			iassert(skel->partBits.anim[(boneIndex - boneOffset) >> 5] & (HIGH_BIT >> ((boneIndex - boneOffset) & 31)));
			iassert(skel->partBits.skel[(boneIndex - boneOffset) >> 5] & (HIGH_BIT >> ((boneIndex - boneOffset) & 31)));
			const DObjAnimMat *parentMat = childMat - boneOffset;
			if (!(controlPartBits[boneIndexHigh] & boneBit))
				LocalQuatMultiplyEquals(parentMat->quat, childMat->quat);
			else
			{
				float quat[4];
				LocalQuatMultiplyReverseInverse(mat->quat, parentMat->quat, quat);
				LocalQuatMultiplyReverseEquals(quat, childMat->quat);
				LocalQuatMultiplyEquals(mat->quat, childMat->quat);
			}
			SkelSetQuatWeight(childMat);
			const float *trans = &model->trans[3 * local];
			Vec3Add(childMat->trans, trans, childMat->trans);
			LocalMatrixTransformVectorQuatTransEquals(parentMat, childMat->trans);
		}
		++boneIndexHigh;
		maxBoneIndex -= 32;
	}
}

/*
=============
DObjCalcSkel
=============
*/
void DObjCalcSkel(const DObj_s *obj, int partBits[4])
{
	const byte *pos;
	int j;
	const byte *modelParents;
	const byte *duplicateParts;
	unsigned int boneIndex;
	int controlPartBits[DOBJ_PART_BITS_WORD_COUNT];
	int numModels;
	XModel *model;
	unsigned int modelParent;
	DSkel *skel;
	int calcPartBits[DOBJ_PART_BITS_WORD_COUNT];
	int ignorePartBits[DOBJ_PART_BITS_WORD_COUNT];
	int i;
	XModel **models;
	bool bFinished;
	const int *savedDuplicatePartBits;

	iassert(obj);
	skel = (DSkel *)(&obj->skel);
	iassert(skel);
	bFinished = true;
	for (i = 0; i < DOBJ_PART_BITS_WORD_COUNT; ++i)
	{
		ignorePartBits[i] = skel->partBits.skel[i] | ~partBits[i];
		if (~ignorePartBits[i])
			bFinished = false;
	}
	if (bFinished)
		return;

	DObjCalcAnim(obj, partBits);
	iassert(obj->duplicateParts);
	savedDuplicatePartBits = (const int *)SL_ConvertToString(obj->duplicateParts);
	duplicateParts = (const byte *)(
	    savedDuplicatePartBits + DOBJ_PART_BITS_WORD_COUNT);
	GetControlAndDuplicatePartBits(obj, partBits, ignorePartBits,
	                               savedDuplicatePartBits, calcPartBits, controlPartBits);

	numModels = obj->numModels;
	boneIndex = 0;
	pos = duplicateParts;
	models = obj->models;
	modelParents = (const byte *)(&models[numModels]);
	for (j = 0; j < numModels; ++j, boneIndex += model->numBones)
	{
		model = models[j];
		modelParent = modelParents[j];
		pos = CalcSkelDuplicateBones(model, skel, boneIndex, pos);
		if (modelParent == 255)
			CalcSkelRootBonesNoParentOrDuplicate(model, skel, boneIndex, calcPartBits);
		else
		{
			iassert(modelParent < boneIndex);
			iassert(skel->partBits.anim[modelParent >> 5] & (HIGH_BIT >> (modelParent & 31)));
			iassert(skel->partBits.skel[modelParent >> 5] & (HIGH_BIT >> (modelParent & 31)));
			CalcSkelRootBonesWithParent(model, skel, boneIndex,
			                            modelParent, calcPartBits, controlPartBits);
		}
		CalcSkelNonRootBones(model, skel, boneIndex + model->numRootBones,
		                     calcPartBits, controlPartBits);
	}
	iassert(!*pos);
}
