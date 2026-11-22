/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include <float.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include "rad_math_inlines.h"
#include "com_math.h"
#include "q_round.h"
#include "aabbtree.h"

extern "C" void Error(const char *format, ...);

int g_numTreeNodes;
float *g_aabbSplitMinLimits, *g_aabbSplitMaxLimits, *g_aabbSplitPointLimits;

static int compare_floats(const void *a, const void *b);
static int PickAabbSplitPlane(float (*mins)[3], float (*maxs)[3], int *indices, int count, int *splitAxis, float *splitDistance);
static float AddedVolume(const float addedmins[3], const float addedmaxs[3], const float mins[3], const float maxs[3]);
static int SplitAabbTree(int count, const GenericAabbTreeOptions *options, int *remap, int *midStart, int *lastStart);
static GenericAabbTree *AllocAabbTreeNode(const GenericAabbTreeOptions *options);
static void CreateAabbSubTrees(GenericAabbTree *parent, const GenericAabbTreeOptions *options, int *indices, int first, int count);
static void BuildAabbTree_r(GenericAabbTree *node, const GenericAabbTreeOptions *options, int *indices);

/*
=============
compare_floats
=============
*/
static int compare_floats(const void *a, const void *b)
{
	float delta;
	delta = *(const float *)a - *(const float *)b;
	if (delta < 0)
		return -1;
	return delta > 0 ? 1 : 0;
}

/*
=============
PickAabbSplitPlane
=============
*/
static int PickAabbSplitPlane(float (*mins)[3], float (*maxs)[3], int *indices, int count, int *splitAxis, float *splitDistance)
{
	float totalMin[3], totalMax[3];
	int axisWeights[3];
	ClearBounds(totalMin, totalMax);
	for (int item = 0; item < count; ++item)
		ExpandBounds(mins[indices[item]], maxs[indices[item]], totalMin, totalMax);
	int shortest = 0;
	if (totalMax[1] - totalMin[1] < totalMax[0] - totalMin[0])
		shortest = 1;
	if (totalMax[2] - totalMin[2] < totalMax[shortest] - totalMin[shortest])
		shortest = 2;
	double denominator = (totalMax[shortest] - totalMin[shortest] + 1.0);
	for (int axis = 0; axis < 3; ++axis)
		axisWeights[axis] = CeilToInt((totalMax[axis] - totalMin[axis] + 1.0) * 10.0 / denominator);
	int bestScore = INT_MIN;
	for (int axis = 0; axis < 3; ++axis)
	{
		int limitCount = 0, pointCount = 0;
		for (int item = 0; item < count; ++item)
		{
			if (mins[indices[item]][axis] == maxs[indices[item]][axis])
				g_aabbSplitPointLimits[pointCount++] = mins[indices[item]][axis];
			else
			{
				g_aabbSplitMinLimits[limitCount] = mins[indices[item]][axis];
				g_aabbSplitMaxLimits[limitCount] = maxs[indices[item]][axis];
				++limitCount;
			}
		}
		qsort(g_aabbSplitMinLimits, limitCount, sizeof(float), compare_floats);
		qsort(g_aabbSplitMaxLimits, limitCount, sizeof(float), compare_floats);
		qsort(g_aabbSplitPointLimits, pointCount, sizeof(float), compare_floats);
		// Both first elements are read even when one of the arrays is empty.
		int sideFrontCount, sideBackCount, sideSplitCount, sideOnCount;
		sideBackCount = 0;
		sideFrontCount = count;
		sideSplitCount = 0;
		sideOnCount = 0;
		int minIndex = 0, maxIndex = 0, pointIndex = 0, entering = 0, oldOn = 0;
		float next = I_fmin(g_aabbSplitMinLimits[0], g_aabbSplitPointLimits[0]);
		while (next < FLT_MAX)
		{
			sideSplitCount += entering;
			sideFrontCount -= entering;
			float distance = next;
			next = FLT_MAX;
			entering = 0;
			while (minIndex < limitCount && g_aabbSplitMinLimits[minIndex] == distance)
			{
				++entering;
				++minIndex;
			}
			if (minIndex < limitCount && next > g_aabbSplitMinLimits[minIndex])
				next = g_aabbSplitMinLimits[minIndex];
			while (maxIndex < limitCount && g_aabbSplitMaxLimits[maxIndex] == distance)
			{
				--sideSplitCount;
				++sideBackCount;
				++maxIndex;
			}
			if (maxIndex < limitCount && next > g_aabbSplitMaxLimits[maxIndex])
				next = g_aabbSplitMaxLimits[maxIndex];
			sideBackCount += oldOn;
			sideOnCount -= oldOn;
			oldOn = 0;
			while (pointIndex < pointCount && g_aabbSplitPointLimits[pointIndex] == distance)
			{
				++oldOn;
				++pointIndex;
			}
			sideOnCount += oldOn;
			sideFrontCount -= oldOn;
			if (pointIndex < pointCount && next > g_aabbSplitPointLimits[pointIndex])
				next = g_aabbSplitPointLimits[pointIndex];
			iassert(sideFrontCount >= 0);
			iassert(sideBackCount >= 0);
			iassert(sideSplitCount >= 0);
			iassert(sideOnCount >= 0);
			iassert(sideFrontCount + sideBackCount + sideSplitCount + sideOnCount == count);
			if (sideBackCount > 1 && sideFrontCount > 1)
			{
				int score = axisWeights[axis] - 4 * sideSplitCount - sideOnCount + count - abs(sideBackCount - sideFrontCount);
				if (sideOnCount == 0 && sideSplitCount == 0 && entering == 0)
					score += RoundToInt(next - distance);
				if (score > bestScore)
				{
					bestScore = score;
					*splitAxis = axis;
					if (sideOnCount == 0 && sideSplitCount == 0 && entering == 0)
						*splitDistance = (distance + next) * 0.5f;
					else
						*splitDistance = distance;
				}
			}
		}
	}
	return bestScore != INT_MIN;
}

/*
=============
AddedVolume
=============
*/
static float AddedVolume(const float addedmins[3], const float addedmaxs[3], const float mins[3], const float maxs[3])
{
	float expandedMins[3], expandedMaxs[3];
	float expandedVolume, baseVolume;

	Vec3Copy(mins, expandedMins);
	Vec3Copy(maxs, expandedMaxs);
	ExpandBounds(addedmins, addedmaxs, expandedMins, expandedMaxs);

	expandedVolume = (expandedMaxs[0] - expandedMins[0]) * (expandedMaxs[1] - expandedMins[1]) * (expandedMaxs[2] - expandedMins[2]);
	baseVolume = (maxs[0] - mins[0]) * (maxs[1] - mins[1]) * (maxs[2] - mins[2]);
	return expandedVolume - baseVolume;
}

/*
=============
SplitAabbTree
=============
*/
static int SplitAabbTree(int count, const GenericAabbTreeOptions *options, int *remap, int *midStart, int *lastStart)
{
	float (*mins)[3], (*maxs)[3];
	int splitAxis;
	float splitDist;
	float bounds[2][2][3];
	int bot, top, mid;
	int swapCache;

	mins = options->mins;
	maxs = options->maxs;
	if (!PickAabbSplitPlane(mins, maxs, remap, count, &splitAxis, &splitDist))
		return 0;

	ClearBounds(bounds[0][0], bounds[0][1]);
	ClearBounds(bounds[1][0], bounds[1][1]);

	bot = 0;
	top = count - 1;
	while (bot <= top)
	{
		while (bot <= top && maxs[remap[bot]][splitAxis] <= splitDist && mins[remap[bot]][splitAxis] < splitDist)
		{
			ExpandBounds(mins[remap[bot]], maxs[remap[bot]], bounds[0][0], bounds[0][1]);
			++bot;
		}

		while (bot <= top && mins[remap[top]][splitAxis] >= splitDist && maxs[remap[top]][splitAxis] > splitDist)
		{
			ExpandBounds(mins[remap[top]], maxs[remap[top]], bounds[1][0], bounds[1][1]);
			--top;
		}

		if (bot > top)
			break;
		if ((mins[remap[bot]][splitAxis] >= splitDist && maxs[remap[bot]][splitAxis] > splitDist) ||
		    (maxs[remap[top]][splitAxis] <= splitDist && mins[remap[top]][splitAxis] < splitDist))
		{
			swapCache = remap[bot];
			remap[bot] = remap[top];
			remap[top] = swapCache;
			continue;
		}

		for (mid = bot; mid < top; ++mid)
		{
			if (mins[remap[mid]][splitAxis] >= splitDist && maxs[remap[mid]][splitAxis] > splitDist)
			{
				swapCache = remap[mid];
				remap[mid] = remap[top];
				remap[top] = swapCache;
				break;
			}
			else if (maxs[remap[mid]][splitAxis] <= splitDist && mins[remap[mid]][splitAxis] < splitDist)
			{
				swapCache = remap[mid];
				remap[mid] = remap[bot];
				remap[bot] = swapCache;
				break;
			}
		}
		if (mid == top)
			break;
	}

	if (bot <= top)
	{
		if (bot < options->minItemsPerLeaf || top - bot + 1 < options->minItemsPerLeaf || count - top - 1 < options->minItemsPerLeaf)
		{
			while (bot <= top)
			{
				while (bot <= top
				       && AddedVolume(mins[remap[bot]], maxs[remap[bot]], bounds[0][0], bounds[0][1])
				              <= AddedVolume(mins[remap[bot]], maxs[remap[bot]], bounds[1][0], bounds[1][1]))
				{
					ExpandBounds(mins[remap[bot]], maxs[remap[bot]], bounds[0][0], bounds[0][1]);
					++bot;
				}

				while (bot <= top
				       && AddedVolume(mins[remap[top]], maxs[remap[top]], bounds[1][0], bounds[1][1])
				              <= AddedVolume(mins[remap[top]], maxs[remap[top]], bounds[0][0], bounds[0][1]))
				{
					ExpandBounds(mins[remap[top]], maxs[remap[top]], bounds[1][0], bounds[1][1]);
					--top;
				}

				if (bot < top)
				{
					swapCache = remap[bot];
					remap[bot] = remap[top];
					remap[top] = swapCache;
					++bot;
					--top;
				}
				else if (bot == top)
				{
					if (bot + bot < count)
						++bot;
					else
						--top;
				}
			}
		}
	}

	if (!bot || bot == count)
		return 0;

	*midStart = bot;
	*lastStart = top + 1;
	return 1;
}

/*
=============
BuildAabbTree_r
=============
*/
static void BuildAabbTree_r(GenericAabbTree *node, const GenericAabbTreeOptions *options, int *indices)
{
	node->firstChild = g_numTreeNodes;
	node->childCount = 0;
	if (node->itemCount <= options->maxLeafItems)
		return;
	int left, right;
	if (!SplitAabbTree(node->itemCount, options, indices, &left, &right))
		return;
	GenericAabbTree *children = options->nodes + g_numTreeNodes;
	CreateAabbSubTrees(node, options, indices, 0, left);
	if (left < right)
		CreateAabbSubTrees(node, options, indices, left, right - left);
	CreateAabbSubTrees(node, options, indices, right, node->itemCount - right);
	node->childCount = g_numTreeNodes - node->firstChild;
	for (int child = 0; child < node->childCount; ++child)
		BuildAabbTree_r(children + child, options, indices + children[child].firstItem - node->firstItem);
}

/*
=============
AllocAabbTreeNode
=============
*/
static GenericAabbTree *AllocAabbTreeNode(const GenericAabbTreeOptions *options)
{
	if (g_numTreeNodes == options->maxNodes)
		Error("More than %i AABB nodes needed\n", options->maxNodes);
	GenericAabbTree *nodes = options->nodes;
	++g_numTreeNodes;
	return &nodes[g_numTreeNodes - 1];
}

/*
=============
CreateAabbSubTrees
=============
*/
static void CreateAabbSubTrees(GenericAabbTree *parent, const GenericAabbTreeOptions *options, int *indices, int first, int count)
{
	int split[2];
	GenericAabbTree *child;
	if (count > options->maxLeafItems && SplitAabbTree(count, options, indices + first, &split[0], &split[1]))
	{
		child = AllocAabbTreeNode(options);
		child->firstItem = parent->firstItem + first;
		child->itemCount = split[0];
		if (split[0] < split[1])
		{
			child = AllocAabbTreeNode(options);
			child->firstItem = parent->firstItem + first + split[0];
			child->itemCount = split[1] - split[0];
		}
		child = AllocAabbTreeNode(options);
		child->firstItem = parent->firstItem + first + split[1];
		child->itemCount = count - split[1];
	}
	else
	{
		child = AllocAabbTreeNode(options);
		child->firstItem = parent->firstItem + first;
		child->itemCount = count;
	}
}

/*
=============
BuildAabbTree
=============
*/
int BuildAabbTree(const GenericAabbTreeOptions *options)
{
	struct BuildScratch
	{
		int indices[4096];
		float minLimits[4096], maxLimits[4096], pointLimits[4096];
	} scratch;
	int *indices;
	if ((unsigned)options->itemCount <= 4096)
	{
		indices = scratch.indices;
		g_aabbSplitMinLimits = scratch.minLimits;
		g_aabbSplitMaxLimits = scratch.maxLimits;
		g_aabbSplitPointLimits = scratch.pointLimits;
	}
	else
	{
		indices = new int[options->itemCount];
		g_aabbSplitMinLimits = new float[options->itemCount];
		g_aabbSplitMaxLimits = new float[options->itemCount];
		g_aabbSplitPointLimits = new float[options->itemCount];
	}
	for (int item = 0; item < options->itemCount; ++item)
		indices[item] = item;
	options->nodes[0].firstItem = 0;
	options->nodes[0].itemCount = options->itemCount;
	g_numTreeNodes = 1;
	BuildAabbTree_r(options->nodes, options, indices);
	unsigned char *items = new unsigned char[options->itemSize * options->itemCount];
	memcpy(items, options->items, options->itemSize * options->itemCount);
	for (int item = 0; item < options->itemCount; ++item)
		memcpy((unsigned char *)options->items + item * options->itemSize, items + indices[item] * options->itemSize, options->itemSize);
	delete[] items;
	if (options->reorderBounds)
	{
		float (*bounds)[3] = new float[options->itemCount][3];
		memcpy(bounds, options->mins, options->itemCount * sizeof(*bounds));
		for (int item = 0; item < options->itemCount; ++item)
		{
			Vec3Copy(bounds[indices[item]], options->mins[item]);
		}
		memcpy(bounds, options->maxs, options->itemCount * sizeof(*bounds));
		for (int item = 0; item < options->itemCount; ++item)
		{
			Vec3Copy(bounds[indices[item]], options->maxs[item]);
		}
		delete[] bounds;
	}
	if (indices != scratch.indices)
	{
		delete[] indices;
		delete[] g_aabbSplitMinLimits;
		delete[] g_aabbSplitMaxLimits;
		delete[] g_aabbSplitPointLimits;
	}
	return g_numTreeNodes;
}
