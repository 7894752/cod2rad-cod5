/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#ifndef Q_ROUND_H
#define Q_ROUND_H

/*
=============
RoundToInt
=============
*/
__inline int RoundToInt( float value ) {
	double bias = 9.31322574615478515625e-10;
	int i;
	__asm {
		fld value
		fadd bias
		fistp i
	}
	return i;
}

/*
=============
CeilToInt
=============
*/
__inline int CeilToInt( float value ) {
	double bias = 0.49999999906867743;
	int i;
	__asm {
		fld value
		fadd bias
		fistp i
	}
	return i;
}

#endif
