/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include "cmdline.h"
#include "universal/assertive.h"
#include "com_math.h"
#include <new>
#include "model_headers/model_types.h"
#include "masked_material.h"
#include "surfaceflags.h"
#include "q_shared.h"
#include "universal/com_vector.h"
#include "modelcollision.h"
#include "trace.h"
#include "aabbtree.h"
#include "geometry.h"

struct ModelCollisionAabbTree
{
	float bounds[6];
	int triangleCount;
	ModelCollisionTri *triangles;
	int childCount;
	ModelCollisionAabbTree *children;
};
struct ModelCollisionMesh
{
	const XModel *model;
	ModelCollisionAabbTree *tree;
	ModelCollisionMesh *next;
};
struct ModelCollision
{
	const ModelCollisionMesh *mesh;
	uint instanceInfo[4];
	float origin[3], inverseAxis[3][3], mins[3], maxs[3];
	bool flipped;
	ModelCollision *next;
};
struct ModelCollisionPartition
{
	int axis;
	float distance;
	int modelCount;
	ModelCollision *models;
};
struct ModelCollisionGlobals
{
	ModelCollisionMesh *meshes;
	float maxZ;
	ModelCollision *unfiltered;
	ModelCollisionPartition nodes[1024];
};

ModelCollisionGlobals modelCollisionGlob;
extern "C" void GetRotatedBounds(const float (*)[6], const float[3], const float[3][3], float[2][3]);
void MatrixInverse(const float[3][3], float[3][3]);

static void InitModelCollisionTree_r(int index, const float mins[2], const float maxs[2]);
static void FilterModelCollisionIntoTree(ModelCollision *model);
static void TraceModelList(const ModelCollision *models, TraceWork *work);

/*
=============
InitModelCollisionTree_r
=============
*/
static void InitModelCollisionTree_r(int index, const float mins[2], const float maxs[2])
{
	float splitBounds[2];
	Vec2Sub(maxs, mins, splitBounds);
	int axis = splitBounds[1] > splitBounds[0];
	float distance = (mins[axis] + maxs[axis]) * 0.5f;
	modelCollisionGlob.nodes[index].axis = axis;
	modelCollisionGlob.nodes[index].distance = distance;
	float *other = &splitBounds[1 - axis];
	splitBounds[axis] = distance;
	*other = maxs[1 - axis];
	unsigned int child = 2 * index + 1;
	if (child <= 1023)
		InitModelCollisionTree_r(child, mins, splitBounds);
	*other = mins[1 - axis];
	child = 2 * index + 2;
	if (child <= 1023)
		InitModelCollisionTree_r(child, splitBounds, maxs);
}

/*
=============
FilterModelCollisionIntoTree
=============
*/
static void FilterModelCollisionIntoTree(ModelCollision *model)
{
	if (model->maxs[2] > modelCollisionGlob.maxZ)
		modelCollisionGlob.maxZ = model->maxs[2];
	unsigned int index = 0;
	++modelCollisionGlob.nodes[0].modelCount;
	ModelCollisionPartition *node = modelCollisionGlob.nodes;
	while (2 * index + 2 < 1023)
	{
		if (model->maxs[node->axis] < node->distance - 0.001f)
			index = 2 * index + 1;
		else if (model->mins[node->axis] > node->distance + 0.001f)
			index = 2 * index + 2;
		else
			break;
		node = &modelCollisionGlob.nodes[index];
		++node->modelCount;
	}
	model->next = node->models;
	node->models = model;
}

/*
=============
BuildModelCollision
=============
*/
void BuildModelCollision(const float mins[3], const float maxs[3])
{
	InitModelCollisionTree_r(0, mins, maxs);
	ModelCollision *model = modelCollisionGlob.unfiltered;
	modelCollisionGlob.maxZ = -131072.0f;
	while (model)
	{
		ModelCollision *next = model->next;
		FilterModelCollisionIntoTree(model);
		model = next;
	}
	modelCollisionGlob.unfiltered = 0;
}

/*
=============
MaskedMaterial::AllowsModelCollision
=============
*/
unsigned char MaskedMaterial::AllowsModelCollision() const
{
	if ((material->alphaState & ALPHA_TEST_MASK) != ALPHA_TEST_DISABLE && !alphaMask)
		return false;
	if (material->surfaceFlags & SURF_NOCASTSHADOW)
		return false;
	if (!(material->contents & (CONTENTS_SOLID | CONTENTS_FOLIAGE | CONTENTS_CLIPSHOT)))
		return false;
	return true;
}

/*
=============
BuildStaticModelCollTree
=============
*/
static ModelCollisionAabbTree *BuildStaticModelCollTree(int count, ModelCollisionTri triangles[], float mins[][3], float maxs[][3])
{
	GenericAabbTree nodes[8192];
	GenericAabbTreeOptions options;
	options.itemCount = count;
	options.items = triangles;
	options.itemSize = sizeof(*triangles);
	options.reorderBounds = 1;
	options.mins = mins;
	options.maxs = maxs;
	options.nodes = nodes;
	options.maxNodes = ARRAY_COUNT(nodes);
	options.minItemsPerLeaf = 16;
	options.maxLeafItems = 32;
	int nodeCount = BuildAabbTree(&options);
	ModelCollisionAabbTree *treeNodes = new (std::nothrow) ModelCollisionAabbTree[nodeCount];
	if (!treeNodes)
		ErrorMsg("Couldn't allocate %i bytes for model collision AABB tree", nodeCount * sizeof(*treeNodes));
	for (int index = 0; index < nodeCount; ++index)
	{
		ModelCollisionAabbTree *treeNode = &treeNodes[index];
		const GenericAabbTree *node = &nodes[index];
		treeNode->triangleCount = node->itemCount;
		treeNode->triangles = triangles + node->firstItem;
		treeNode->childCount = node->childCount;
		treeNode->children = treeNodes + node->firstChild;
		ClearBounds(treeNode->bounds, treeNode->bounds + 3);
		for (int item = node->firstItem; item < node->firstItem + node->itemCount; ++item)
			ExpandBounds(mins[item], maxs[item], treeNode->bounds, treeNode->bounds + 3);
	}
	return treeNodes;
}

/*
=============
TraceStaticModels_r
=============
*/
static void TraceStaticModels_r(int index, const float start[3], const float end[3], TraceWork *work)
{
	if (start[2] >= modelCollisionGlob.maxZ && end[2] >= modelCollisionGlob.maxZ)
		return;
	for (;;)
	{
		const ModelCollisionPartition *node = &modelCollisionGlob.nodes[index];
		if (!node->modelCount)
			return;
		if (node->models)
			TraceModelList(node->models, work);
		if ((unsigned int)(2 * index + 2) >= 1023)
			return;
		if (start[node->axis] <= node->distance && end[node->axis] <= node->distance)
			index = 2 * index + 1;
		else if (start[node->axis] >= node->distance && end[node->axis] >= node->distance)
			index = 2 * index + 2;
		else
		{
			float fraction = (node->distance - start[node->axis]) / (end[node->axis] - start[node->axis]);
			float middle[3];
			for (int component = 0; component < 3; ++component)
				middle[component] = start[component] + fraction * (end[component] - start[component]);
			middle[node->axis] = node->distance;
			if (start[node->axis] < node->distance)
			{
				TraceStaticModels_r(2 * index + 1, start, middle, work);
				TraceStaticModels_r(2 * index + 2, middle, end, work);
			}
			else
			{
				TraceStaticModels_r(2 * index + 2, start, middle, work);
				TraceStaticModels_r(2 * index + 1, middle, end, work);
			}
			return;
		}
	}
}

/*
=============
TraceStaticModels
=============
*/
void TraceStaticModels(TraceWork *work)
{
	float start[3], end[3];
	Vec3Copy(work->input.start, start);
	const float fraction = work->out.fraction;
	Vec3Lerp(work->input.start, work->input.end, fraction, end);
	TraceStaticModels_r(0, start, end, work);
}

/*
=============
BuildStaticModelCollisionTri
=============
*/
static void BuildStaticModelCollisionTri(const MaskedMaterial *material, const unsigned short indices[3], const float positions[][3], const float texcoords[][2], ModelCollisionTri *triangle, float mins[3], float maxs[3])
{
	Vec3Copy(positions[indices[0]], triangle->origin);
	Vec3Sub(triangle->origin, positions[indices[1]], triangle->edge0);
	Vec3Sub(triangle->origin, positions[indices[2]], triangle->edge1);
	triangle->material = material;
	for (int vertex = 0; vertex < 3; ++vertex)
	{
		const float *texcoord = texcoords[indices[vertex]];
		triangle->uv[vertex][0] = texcoord[0];
		triangle->uv[vertex][1] = texcoord[1];
	}
	Vec3Copy(positions[indices[0]], mins);
	Vec3Copy(positions[indices[0]], maxs);
	AddPointToBounds(positions[indices[1]], mins, maxs);
	AddPointToBounds(positions[indices[2]], mins, maxs);
}

/*
=============
BuildStaticModelCollisionMesh
=============
*/
const ModelCollisionMesh *BuildStaticModelCollisionMesh(const XModel *model)
{
	ModelCollisionMesh *mesh = new (std::nothrow) ModelCollisionMesh;
	if (!mesh)
		ErrorMsg("Out of memory for model collision mesh (%i bytes)", sizeof(*mesh));
	mesh->model = model;
	mesh->tree = 0;
	mesh->next = modelCollisionGlob.meshes;
	modelCollisionGlob.meshes = mesh;
	if (XModelBad(model))
		return mesh;
	DObjModel_s part;
	part.model = (XModel *)model;
	part.boneName = 0;
	part.ignoreCollision = false;
	__declspec(align(16)) DObj_s object;
	DObjCreate(&part, 1, 0, &object, 0);
	__declspec(align(16)) DObjAnimMat pose[128];
	DObjCreateSkel(&object, (char *)pose, 0);
	int requested[4] = {-1, -1, -1, -1};
	DObjCalcSkel(&object, requested);
	char lods[32];
	memset(lods, 0, sizeof(lods));
	int surfaceCount = DObjGetSurfaces(&object, requested, lods);
	const MaskedMaterial *materials[128];
	unsigned int index = 0;
	int used = 0;
	for (; index < surfaceCount; ++index)
	{
		const char *materialName = DObjGetSurfaceName(&object, 0, index, 0);
		materials[index] = RegisterMaskedMaterial(materialName, 2);
		if (!materials[index]->AllowsModelCollision())
			materials[index] = 0;
		else
			used += XSurfaceGetNumTris(DObjGetSurface(&object, 0, index, 0));
	}
	if (!used)
	{
		DObjFree(&object);
		return mesh;
	}
	ModelCollisionTri *triangles = new (std::nothrow) ModelCollisionTri[used];
	if (!triangles)
		ErrorMsg("Out of memory for model collision triangles (%i bytes for %i tris)", sizeof(*triangles) * used, used);
	float (*bounds)[3] = new (std::nothrow) float[2 * used][3];
	if (!bounds)
		ErrorMsg("Out of memory for model collision triangle bounds (%i bytes for %i tris)", sizeof(*bounds) * 2 * used, used);
	float (*maxs)[3] = bounds + used;
	float positions[32768][3], texcoords[32768][2];
	unsigned short indices[32704];
	used = 0;
	for (index = 0; index < surfaceCount; ++index)
	{
		if (!materials[index])
			continue;
		XSurface *surface = DObjGetSurface(&object, 0, index, 0);
		XSurfaceGetTris(surface, indices, 0);
		XSurfaceGetVerts(surface, positions[0], texcoords[0], 0);
		int count = XSurfaceGetNumTris(surface);
		// Skip the trailing degenerate triangle.
		if (indices[count * 3 - 3] == indices[count * 3 - 2])
			--count;
		for (int triangle = 0; triangle < count; ++triangle)
			BuildStaticModelCollisionTri(materials[index], indices + 3 * triangle, positions, texcoords, triangles + used + triangle, bounds[used + triangle], maxs[used + triangle]);
		used += count;
	}
	mesh->tree = BuildStaticModelCollTree(used, triangles, bounds, maxs);
	delete[] bounds;
	DObjFree(&object);
	return mesh;
}

/*
=============
FindStaticModelCollisionMesh
=============
*/
const ModelCollisionMesh *FindStaticModelCollisionMesh(const XModel *model)
{
	const ModelCollisionMesh *mesh = modelCollisionGlob.meshes;
	while (mesh && mesh->model != model)
		mesh = mesh->next;
	if (mesh)
		return mesh->tree ? mesh : 0;
	mesh = BuildStaticModelCollisionMesh(model);
	return mesh->tree ? mesh : 0;
}

/*
=============
AddStaticModelCollision
=============
*/
void AddStaticModelCollision(const XModel *model, const float scale[3], const orientation_t *orientation, bool flipped)
{
	const ModelCollisionMesh *mesh = FindStaticModelCollisionMesh(model);
	if (!mesh)
		return;
	float axis[3][3], absBounds[2][3];
	Vec3Scale(orientation->axis[0], scale[0], axis[0]);
	Vec3Scale(orientation->axis[1], scale[1], axis[1]);
	Vec3Scale(orientation->axis[2], scale[2], axis[2]);
	GetRotatedBounds(&mesh->tree->bounds, orientation->origin, axis, absBounds);
	iassert(absBounds[1][0] - absBounds[0][0] >= 0);
	iassert(absBounds[1][1] - absBounds[0][1] >= 0);
	iassert(absBounds[1][2] - absBounds[0][2] >= 0);
	if (!options.modelShadows)
		return;
	ModelCollision *instance = new (std::nothrow) ModelCollision;
	if (!instance)
		ErrorMsg("Out of memory on static model instance");
	instance->next = modelCollisionGlob.unfiltered;
	modelCollisionGlob.unfiltered = instance;
	instance->flipped = flipped;
	instance->mesh = mesh;
	Vec3Copy(orientation->origin, instance->origin);
	MatrixInverse(axis, instance->inverseAxis);
	Vec3Copy(absBounds[0], instance->mins);
	Vec3Copy(absBounds[1], instance->maxs);
}

/*
=============
TraceModelCollisionTree_r
=============
*/
static void TraceModelCollisionTree_r(const ModelCollisionAabbTree *tree, bool flipped, TraceWork *work)
{
	if (CM_TraceBox(&work->input, tree->bounds, tree->bounds + 3, work->out.fraction))
		return;
	if (tree->childCount)
	{
		for (int child = 0; child < tree->childCount; ++child)
			TraceModelCollisionTree_r(tree->children + child, flipped, work);
	}
	else
		for (int triangle = 0; triangle < tree->triangleCount; ++triangle)
			SweepPointThroughModelTriangle(tree->triangles + triangle, flipped, work);
}

/*
=============
TraceModelList
=============
*/
static void TraceModelList(const ModelCollision *models, TraceWork *work)
{
	TraceInput original = work->input;
	const bool supersampleAlpha = original.supersampleAlpha;
	for (const ModelCollision *instance = models; instance; instance = instance->next)
	{
		if (CM_TraceBox(&original, instance->mins, instance->maxs, work->out.fraction))
			continue;
		const float (*axis)[3] = instance->inverseAxis;
		float point[3];
		Vec3Sub(original.start, instance->origin, point);
		MatrixTransformVector(point, axis, work->input.start);
		Vec3Sub(original.end, instance->origin, point);
		MatrixTransformVector(point, instance->inverseAxis, work->input.end);
		Vec3Sub(work->input.end, work->input.start, work->input.delta);
		CM_CalcTraceExtents(&work->input);
		if (supersampleAlpha)
		{
			TraceInput &input = work->input;
			MatrixTransformVector(original.sampleCross0, instance->inverseAxis, input.sampleCross0);
			MatrixTransformVector(original.sampleCross1, instance->inverseAxis, input.sampleCross1);
		}
		TraceModelCollisionTree_r(instance->mesh->tree, instance->flipped, work);
	}
	work->input = original;
}
