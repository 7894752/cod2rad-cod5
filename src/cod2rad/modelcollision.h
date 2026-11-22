/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef MODELCOLLISION_H
#define MODELCOLLISION_H

typedef float vec3_t[3];
struct MaskedMaterial;

struct ModelCollisionTri
{
	vec3_t origin, edge0, edge1;
	const MaskedMaterial *material;
	float uv[3][2];
};


struct TraceWork;
struct XModel;
struct orientation_t;

void BuildModelCollision(const float mins[3], const float maxs[3]);
void TraceStaticModels(TraceWork *);
void AddStaticModelCollision(const XModel *, const float[3], const orientation_t *, bool);

#endif
