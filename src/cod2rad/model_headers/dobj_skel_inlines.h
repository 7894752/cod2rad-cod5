/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef DOBJ_SKEL_INLINES_H
#define DOBJ_SKEL_INLINES_H

inline void SkelSetQuatWeight(DObjAnimMat *mat)
{
	const float lengthSq = Vec4LengthSq(mat->quat);
	if (lengthSq != 0.0f)
	{
		mat->transWeight = 2.0 / lengthSq;
	}
	else
	{
		mat->quat[3] = 1.0f;
		mat->transWeight = 2.0f;
	}
}

#endif // DOBJ_SKEL_INLINES_H
