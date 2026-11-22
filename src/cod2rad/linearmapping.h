/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef LINEARMAPPING_H
#define LINEARMAPPING_H
typedef double LinearMappingMatrix[3][3];
typedef double LinearMappingVector[3];
struct LinearMappingSolver
{
	LinearMappingMatrix matrix;
	LinearMappingMatrix factor;
	int permutation[3];
	int xIndex, yIndex, zIndex;
};
bool SetupLinearMapping(const float normal[3], const float first[3], const float second[3], const float third[3], LinearMappingSolver *solver);
void SolveLinearMapping(const LinearMappingSolver *solver, float x, float y, float z, float solution[4]);
#endif
