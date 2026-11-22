/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef AABBTREE_H
#define AABBTREE_H

struct GenericAabbTree
{
	int firstItem, itemCount, firstChild, childCount;
};
struct GenericAabbTreeOptions
{
	void *items;
	int itemCount, itemSize, reorderBounds;
	float (*mins)[3], (*maxs)[3];
	GenericAabbTree *nodes;
	int maxNodes, minItemsPerLeaf, maxLeafItems;
};

int BuildAabbTree(const GenericAabbTreeOptions *options);

#endif
