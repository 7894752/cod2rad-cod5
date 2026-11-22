/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
// Shared CoD5 brush and plane services used by the physics collision-map reader.
//
#include <math.h>
#include "cmdlib.h"
#include "universal/assertive.h"
#include <stdlib.h>
#include <string.h>
#include "q_shared.h"
#include "universal/com_vector.h"
#include "q_round.h"
#include "model_headers/phys_geometry_types.h"
#include "model_headers/xmodel.h"

static void ReverseAdjacencyWinding(adjacencyWinding_t *w);
static float RepresentativeTriangleFromWinding(
	const float xyz[][3],
	int pointCount,
	const float normal[],
	int *i0,
	int *i1,
	int *i2);
static int GetPointListAllowDupes(
	int planeIndex,
	const SimplePlaneIntersection pts[],
	int ptCount,
	const SimplePlaneIntersection * xyz[],
	int xyzLimit);
static bool PlaneInCommonExcluding(
	const SimplePlaneIntersection *pt1,
	const SimplePlaneIntersection *pt2,
	int excludePlane,
	int *result);
static int SecondPlane(const SimplePlaneIntersection *point, int plane);
static int ThirdPlane(const SimplePlaneIntersection *point, int plane1, int plane2);
static const SimplePlaneIntersection *RemoveNextPointFormedByThisPlane(
	int planeIndex,
	const SimplePlaneIntersection **begin,
	const SimplePlaneIntersection **end);
static const SimplePlaneIntersection **NextPointFormedByThisPlane(
	int planeIndex,
	const SimplePlaneIntersection **begin,
	const SimplePlaneIntersection **end);
static float CyclePerimiter(const SimplePlaneIntersection * pts[], int ptsCount);
static bool CycleLess(
	bool isConvex1,
	bool isConvex2,
	float perimiter1,
	float perimiter2,
	int nodeCount1,
	int nodeCount2);
static int ReduceToACycle(int basePlane, const SimplePlaneIntersection * pts[], int ptsCount);
static bool IntAlreadyInList(const int *list, int listCount, int value);
static bool FindCycleBFS(
	int basePlane,
	const SimplePlaneIntersection * pts[],
	int ptsCount,
	const SimplePlaneIntersection *start,
	const SimplePlaneIntersection *end,
	int connectingPlane,
	const SimplePlaneIntersection * resultCycle[],
	int *resultCycleCount);
static int RemovePtsWithPlanesThatOccurLessThanTwice(const SimplePlaneIntersection * pts[], int ptsCount);
static int NumberOfOccurancesOfPlane(int planeIndex, const SimplePlaneIntersection **pts, int ptCount);
static int GetPtsFormedByPlane(
	int planeIndex,
	const SimplePlaneIntersection **pts,
	int ptCount,
	const SimplePlaneIntersection **result,
	int maxResults);
static int ChooseEdgeToRemove(
	int basePlane,
	int connectingPlane,
	const SimplePlaneIntersection * pts[],
	int ptsCount,
	const SimplePlaneIntersection * edges[]);
static int PartitionEdges(
	int basePlane,
	int connectingPlane,
	const SimplePlaneIntersection * pts[],
	int ptsCount,
	const SimplePlaneIntersection * edges[],
	int edgeCount,
	int partition[]);
static int Remove(const SimplePlaneIntersection * pts[], int ptsCount, const SimplePlaneIntersection *removePoint);
static int NumberOfUniquePoints(const SimplePlaneIntersection * pts[], int ptsCount);

/*
=============
Q_fabs
=============
*/
float Q_fabs(float value)
{
	return (float)fabs(value);
}

/*
=============
Vec3Distance
=============
*/
float Vec3Distance(
	const float v1[],
	const float v2[])
{
	float delta[3];

	Vec3Sub(v2, v1, delta);
	return Vec3Length(delta);
}

#define M_PI 3.14159265358979323846f

/*
=============
vectoangles
=============
*/
void vectoangles(const float vec[3], float angles[3])
{
	float forward;
	float yaw, pitch;

	if (vec[1] == 0.0f && vec[0] == 0.0f)
	{
		yaw = 0.0f;
		if (-vec[2] >= 0.0f)
			pitch = 90.0f;
		else
			pitch = 270.0f;
	}
	else
	{
		yaw = atan2f(vec[1], vec[0]) * 180.0 / M_PI;
		if (yaw < 0.0f)
			yaw += 360.0f;
		forward = sqrtf(vec[0] * vec[0] + vec[1] * vec[1]);
		pitch = atan2f(vec[2], forward) * -180.0 / M_PI;
		if (pitch < 0.0f)
			pitch += 360.0f;
	}
	angles[0] = pitch;
	angles[1] = yaw;
	angles[2] = 0.0f;
}

/*
=============
PlaneFromPoints
=============
*/
int PlaneFromPoints(float plane[], const float v0[],
							const float v1[], const float v2[])
{
	float firstEdge[3];
	float secondEdge[3];
	Vec3Sub(v1, v0, firstEdge);
	Vec3Sub(v2, v0, secondEdge);
	Vec3Cross(secondEdge, firstEdge, plane);
	const float lengthSquared = Vec3Dot(plane, plane);
	if (lengthSquared < 2.0)
	{
		if (lengthSquared == 0.0f)
			return 0;
		const float firstEdgeLengthSquared = Vec3Dot(firstEdge, firstEdge);
		const float secondEdgeLengthSquared = Vec3Dot(secondEdge, secondEdge);
		if (lengthSquared <= firstEdgeLengthSquared * secondEdgeLengthSquared * 0.000001f)
		{
			Vec3Sub(v2, v1, firstEdge);
			Vec3Sub(v0, v1, secondEdge);
			Vec3Cross(secondEdge, firstEdge, plane);
			const float alternateFirstLengthSquared = Vec3Dot(firstEdge, firstEdge);
			const float alternateSecondLengthSquared = Vec3Dot(secondEdge, secondEdge);
			if (lengthSquared <= alternateFirstLengthSquared * alternateSecondLengthSquared * 0.000001f)
				return 0;
		}
	}
	const float length = (float)sqrt(lengthSquared);
	plane[0] /= length;
	plane[1] /= length;
	plane[2] /= length;
	plane[3] = Vec3Dot(v0, plane);
	return 1;
}

/*
=============
SnapPointToIntersectingPlanes
=============
*/
void SnapPointToIntersectingPlanes(
	const float *const planes[3], float xyz[3], float snapGrid, float snapEpsilon)
{
	float snapped[3];
	for (int axis = 0; axis < 3; ++axis)
	{
		float rounded = RoundToInt(xyz[axis] / snapGrid) * snapGrid;
		if ((float)fabs(rounded - xyz[axis]) < snapEpsilon)
			snapped[axis] = rounded;
		else
			snapped[axis] = xyz[axis];
	}
	if (snapped[0] == xyz[0] && snapped[1] == xyz[1] && snapped[2] == xyz[2])
		return;
	float maxSnapError = 0.0f;
	float maxBaseError = snapEpsilon;
	for (int planeIndex = 0; planeIndex < 3; ++planeIndex)
	{
		float snapError = Q_fabs(Vec3Dot(planes[planeIndex], snapped) - planes[planeIndex][3]);
		if (maxSnapError < snapError)
			maxSnapError = snapError;
		float baseError = Q_fabs(Vec3Dot(planes[planeIndex], xyz) - planes[planeIndex][3]);
		if (maxBaseError < baseError)
			maxBaseError = baseError;
	}
	if (maxSnapError < maxBaseError)
		Vec3Copy(snapped, xyz);
}

/*
=============
IntersectThreePlanes
=============
*/
int IntersectThreePlanes(const float *const planes[3], float point[3])
{
	double terms[3];
	terms[0] = (planes[2][2] * planes[1][1] - planes[2][1] * planes[1][2]) * planes[0][0];
	terms[1] = (planes[2][1] * planes[0][2] - planes[2][2] * planes[0][1]) * planes[1][0];
	terms[2] = (planes[1][2] * planes[0][1] - planes[1][1] * planes[0][2]) * planes[2][0];
	const double determinant = terms[0] + terms[1] + terms[2];
	if (fabs(determinant) < 0.001f)
		return 0;
	const double reciprocal = 1.0 / determinant;
	terms[0] = (planes[2][2] * planes[1][1] - planes[2][1] * planes[1][2]) * planes[0][3];
	terms[1] = (planes[2][1] * planes[0][2] - planes[2][2] * planes[0][1]) * planes[1][3];
	terms[2] = (planes[1][2] * planes[0][1] - planes[1][1] * planes[0][2]) * planes[2][3];
	point[0] = (terms[0] + terms[1] + terms[2]) * reciprocal;
	terms[0] = (planes[1][2] * planes[2][0] - planes[2][2] * planes[1][0]) * planes[0][3];
	terms[1] = (planes[2][2] * planes[0][0] - planes[2][0] * planes[0][2]) * planes[1][3];
	terms[2] = (planes[1][0] * planes[0][2] - planes[1][2] * planes[0][0]) * planes[2][3];
	point[1] = (terms[0] + terms[1] + terms[2]) * reciprocal;
	terms[0] = (planes[2][1] * planes[1][0] - planes[1][1] * planes[2][0]) * planes[0][3];
	terms[1] = (planes[2][0] * planes[0][1] - planes[2][1] * planes[0][0]) * planes[1][3];
	terms[2] = (planes[0][0] * planes[1][1] - planes[1][0] * planes[0][1]) * planes[2][3];
	point[2] = (terms[0] + terms[1] + terms[2]) * reciprocal;
	return 1;
}

enum
{
	BRUSH_EDGE_PLANE_COUNT = 3,
	BRUSH_EDGE_MAX_POINTS = 1024
};

static bool IsConvex(const float pts[][3], unsigned int ptCount);
static bool TestConvexWithoutNearPoints(const SimplePlaneIntersection * pts[], unsigned int ptCount);
float Vec3Distance(const float v1[], const float v2[]);

/*
=============
VecNCompareCustomEpsilon
=============
*/
int VecNCompareCustomEpsilon(
	const float v0[],
	const float v1[],
	float epsilon,
	int coordCount)
{
	const float epsilonSquared = epsilon * epsilon;
	for (int index = 0; index < coordCount; ++index)
	{
		const float delta = v0[index] - v1[index];
		if (epsilonSquared < delta * delta)
			return 0;
	}
	return 1;
}

/*
=============
AllocAdjacencyWinding
=============
*/
static adjacencyWinding_t *AllocAdjacencyWinding(int pointCount)
{
	const int byteCount = sizeof(int) * (pointCount + 1);
	adjacencyWinding_t *winding =
	    (adjacencyWinding_t *)malloc(byteCount);
	if (!winding)
		Error("out of memory: adjacencyWinding_t\n");
	memset(winding, 0, byteCount);
	return winding;
}

/*
=============
FreeWinding
=============
*/
void FreeWinding(adjacencyWinding_t *winding)
{
	if (winding->numsides == 0xDEADDEAD)
		Error("FreeWinding: freed a freed winding");
	winding->numsides = 0xDEADDEAD;
	free(winding);
}

/*
=============
ReallocAdjacencyWinding
=============
*/
adjacencyWinding_t *ReallocAdjacencyWinding(adjacencyWinding_t *oldWinding)
{
	adjacencyWinding_t *newWinding = AllocAdjacencyWinding(oldWinding->numsides);
	memcpy(newWinding, oldWinding,
	       sizeof(int) * (oldWinding->numsides + 1));
	return newWinding;
}

/*
=============
BuildBrushdAdjacencyWindingForSide
=============
*/
adjacencyWinding_t *BuildBrushdAdjacencyWindingForSide(
	const char *filename,
	const float sideNormal[],
	int basePlaneIndex,
	const SimplePlaneIntersection InPts[],
	int InPtCount,
	adjacencyWinding_t *optionalOutWinding,
	int optionalOutWindingCount)
{
	adjacencyWinding_t *winding;
	int i2;
	float perimeter1;
	float plane[4];
	int ptsCount;
	float windingPoints[BRUSH_EDGE_MAX_POINTS][BRUSH_EDGE_PLANE_COUNT];
	const SimplePlaneIntersection *xyz[BRUSH_EDGE_MAX_POINTS];
	const SimplePlaneIntersection *cycle[2][BRUSH_EDGE_MAX_POINTS];
	int i0;
	bool isConvex[2];
	int cycleIndex;
	int cycleCount[2];
	int i1;
	float perimeter2;
	int planeIndex;

	ptsCount = GetPointListAllowDupes(
	    basePlaneIndex,
	    InPts,
	    InPtCount,
	    xyz,
	    BRUSH_EDGE_MAX_POINTS);
	if (ptsCount < 3)
		return 0;
	if (NumberOfUniquePoints(xyz, ptsCount) < BRUSH_EDGE_PLANE_COUNT)
		return 0;
	ptsCount = ReduceToACycle(basePlaneIndex, xyz, ptsCount);
	if (ptsCount < 3)
		return 0;
	cycleIndex = 0;
	while (ptsCount)
	{
		cycle[cycleIndex][0] = xyz[--ptsCount];
		cycleCount[cycleIndex] = 1;
		planeIndex = SecondPlane(cycle[cycleIndex][0], basePlaneIndex);
		while (ptsCount)
		{
			const SimplePlaneIntersection *nextPoint = RemoveNextPointFormedByThisPlane(
			    planeIndex,
			    xyz,
			    &xyz[ptsCount]);
			cycle[cycleIndex][cycleCount[cycleIndex]] = nextPoint;
			if (!nextPoint)
				break;
			planeIndex = ThirdPlane(nextPoint, basePlaneIndex, planeIndex);
			--ptsCount;
			++cycleCount[cycleIndex];
		}

		if (cycleIndex > 0)
		{
			perimeter1 = CyclePerimiter(cycle[0], cycleCount[0]);
			perimeter2 = CyclePerimiter(cycle[1], cycleCount[1]);
			isConvex[0] = TestConvexWithoutNearPoints(cycle[0], cycleCount[0]);
			isConvex[1] = TestConvexWithoutNearPoints(cycle[1], cycleCount[1]);
			if (CycleLess(isConvex[0], isConvex[1], perimeter1, perimeter2, cycleCount[0], cycleCount[1]))
			{
				memcpy(cycle[0], cycle[1], sizeof(cycle[0][0]) * cycleCount[1]);
				cycleCount[0] = cycleCount[1];
			}
		}
		else
		{
			cycleIndex = 1;
		}
	}

	winding = 0;
	if (optionalOutWinding)
	{
		winding = optionalOutWinding;
		if (optionalOutWindingCount < cycleCount[0])
		{
			Com_PrintError(CON_CHANNEL_ERROR, "Brush face has too many edges. Approx pos(%7.2f,%7.2f,%7.2f). Map file %s.\n",
			               InPts[0].xyz[0], InPts[0].xyz[1], InPts[0].xyz[2],
			               filename ? filename : "");
			return 0;
		}
	}
	else
	{
		winding = AllocAdjacencyWinding(cycleCount[0]);
	}

	const bool haveCommonPlane = PlaneInCommonExcluding(
	                                 cycle[0][0], cycle[0][cycleCount[0] - 1], basePlaneIndex, winding->sides) != 0;

	Vec3Copy(cycle[0][0]->xyz, windingPoints[0]);

	for (winding->numsides = 1; winding->numsides < cycleCount[0]; ++winding->numsides)
	{
		winding->sides[winding->numsides] = ThirdPlane(cycle[0][winding->numsides - 1], basePlaneIndex, winding->sides[winding->numsides - 1]);

		Vec3Copy(cycle[0][winding->numsides]->xyz, windingPoints[winding->numsides]);
	}

	if (RepresentativeTriangleFromWinding(windingPoints, winding->numsides, sideNormal, &i0, &i1, &i2) < 0.001f)
	{
		if (!optionalOutWinding)
			FreeWinding(winding);
		return 0;
	}
	PlaneFromPoints(plane, windingPoints[i0], windingPoints[i1], windingPoints[i2]);
	if (Vec3Dot(plane, sideNormal) < 0.0)
		ReverseAdjacencyWinding(winding);
	return winding;
}

/*
=============
ReverseAdjacencyWinding
=============
*/
static void ReverseAdjacencyWinding(adjacencyWinding_t *w)
{
	int count = w->numsides;
	int *start = &w->sides[0];
	int *end = &w->sides[count - 1];
	while (start < end)
	{
		int temp = *start;
		*start = *end;
		*end = temp;
		--end;
		++start;
	}
}

/*
=============
RepresentativeTriangleFromWinding
=============
*/
static float RepresentativeTriangleFromWinding(
	const float xyz[][3],
	int pointCount,
	const float normal[],
	int *i0,
	int *i1,
	int *i2)
{
	int i, j, k;
	float vb[3], vc[3], va[3];
	float signedArea, areaMagnitude, areaBest;

	*i0 = 0;
	*i1 = 1;
	*i2 = 2;
	areaBest = 0.0;
	for (k = 2; k < pointCount; ++k)
	{
		for (j = 1; j < k; ++j)
		{
			Vec3Sub(xyz[k], xyz[j], vb);
			for (i = 0; i < j; ++i)
			{
				Vec3Sub(xyz[i], xyz[j], va);
				Vec3Cross(va, vb, vc);
				signedArea = Vec3Dot(vc, normal);
				areaMagnitude = Q_fabs(signedArea);
				if (areaMagnitude > areaBest)
				{
					areaBest = areaMagnitude;
					*i0 = i;
					*i1 = j;
					*i2 = k;
				}
			}
		}
	}
	return areaBest;
}

/*
=============
GetPointListAllowDupes
=============
*/
static int GetPointListAllowDupes(
	int planeIndex,
	const SimplePlaneIntersection pts[],
	int ptCount,
	const SimplePlaneIntersection * xyz[],
	int xyzLimit)
{
	int xyzCount;
	int ptIndex;

	xyzCount = 0;
	for (ptIndex = 0; ptIndex < ptCount; ++ptIndex)
	{
		if (planeIndex == pts[ptIndex].planeIndex[0] || planeIndex == pts[ptIndex].planeIndex[1] || planeIndex == pts[ptIndex].planeIndex[2])
		{
			if (xyzCount == xyzLimit)
				return 0;
			xyz[xyzCount++] = &pts[ptIndex];
		}
	}
	return xyzCount;
}

/*
=============
IsPtFormedByThisPlane
=============
*/
static bool IsPtFormedByThisPlane(int plane, const SimplePlaneIntersection *pt)
{
	if (pt->planeIndex[0] == plane)
		return true;
	if (pt->planeIndex[1] == plane)
		return true;
	if (pt->planeIndex[2] == plane)
		return true;
	return false;
}

/*
=============
PlaneInCommonExcluding
=============
*/
static bool PlaneInCommonExcluding(
	const SimplePlaneIntersection *pt1,
	const SimplePlaneIntersection *pt2,
	int excludePlane,
	int *result)
{
	int j;
	int i;

	for (i = 0; i < 3; ++i)
	{
		for (j = 0; j < 3; ++j)
		{
			if (pt1->planeIndex[i] == pt2->planeIndex[j] && pt1->planeIndex[i] != excludePlane)
			{
				*result = pt1->planeIndex[i];
				return true;
			}
		}
	}
	return false;
}

/*
=============
SecondPlane
=============
*/
static int SecondPlane(const SimplePlaneIntersection *point, int plane)
{
	int planeIndex;

	for (planeIndex = 0; planeIndex < 3; ++planeIndex)
	{
		if (point->planeIndex[planeIndex] != plane)
			return point->planeIndex[planeIndex];
	}
	return -1;
}

/*
=============
ThirdPlane
=============
*/
static int ThirdPlane(const SimplePlaneIntersection *point, int plane1, int plane2)
{
	int planeIndex;

	for (planeIndex = 0; planeIndex < 3; ++planeIndex)
	{
		if (point->planeIndex[planeIndex] != plane1 && point->planeIndex[planeIndex] != plane2)
			return point->planeIndex[planeIndex];
	}
	return -1;
}

/*
=============
RemoveNextPointFormedByThisPlane
=============
*/
static const SimplePlaneIntersection *RemoveNextPointFormedByThisPlane(
	int planeIndex,
	const SimplePlaneIntersection **begin,
	const SimplePlaneIntersection **end)
{
	const SimplePlaneIntersection **found = NextPointFormedByThisPlane(planeIndex, begin, end);
	if (found == end)
		return 0;
	const SimplePlaneIntersection *point = *found;
	memmove(found, found + 1, sizeof(*found) * (end - (found + 1)));
	return point;
}

/*
=============
NextPointFormedByThisPlane
=============
*/
static const SimplePlaneIntersection **NextPointFormedByThisPlane(
	int planeIndex,
	const SimplePlaneIntersection **begin,
	const SimplePlaneIntersection **end)
{
	while (begin != end)
	{
		const SimplePlaneIntersection *point = *begin;
		if (IsPtFormedByThisPlane(planeIndex, point))
		{
			break;
		}
		++begin;
	}
	return begin;
}

/*
=============
CyclePerimiter
=============
*/
static float CyclePerimiter(const SimplePlaneIntersection * pts[], int ptsCount)
{
	float perimeter;
	int ptsIndex;

	perimeter = Vec3Distance(pts[0]->xyz, pts[ptsCount - 1]->xyz);
	for (ptsIndex = 1; ptsIndex < ptsCount; ++ptsIndex)
		perimeter += Vec3Distance(pts[ptsIndex]->xyz, pts[ptsIndex - 1]->xyz);
	return perimeter;
}

/*
=============
TestConvexWithoutNearPoints
=============
*/
static bool TestConvexWithoutNearPoints(const SimplePlaneIntersection * pts[], unsigned int ptCount)
{
	float p1[BRUSH_EDGE_MAX_POINTS][BRUSH_EDGE_PLANE_COUNT];
	unsigned int i;
	for (i = 0; i < ptCount; ++i)
		Vec3Copy(pts[i]->xyz, p1[i]);
	i = 1;
	while (i < ptCount)
	{
		if (Vec3DistanceSq(p1[i], p1[i - 1]) < 1.0f)
		{
			memmove(&p1[i], &p1[i + 1], sizeof(p1[0]) * (ptCount - i - 1));
			--ptCount;
		}
		else
		{
			++i;
		}
	}
	if (Vec3DistanceSq(p1[0], p1[ptCount - 1]) < 1.0f)
		--ptCount;
	if (ptCount < 3)
		return false;
	return IsConvex(p1, ptCount);
}

/*
=============
IsConvex
=============
*/
static bool IsConvex(const float pts[][3], unsigned int ptCount)
{
	unsigned int ptIndex3;
	float edge1[3];
	float edge2[3];
	float normal[3];
	unsigned int ptIndex2;
	unsigned int ptIndex1;
	float normal2[3];
	float normalMag;

	ptIndex2 = ptCount - 1;
	ptIndex1 = ptIndex2 - 1;
	for (ptIndex3 = 0; ptIndex3 < ptCount; ++ptIndex3)
	{
		Vec3Sub(pts[ptIndex2], pts[ptIndex1], edge1);
		Vec3Sub(pts[ptIndex3], pts[ptIndex2], edge2);
		Vec3Cross(edge1, edge2, normal);
		normalMag = Vec3Normalize(normal);
		if (!(normalMag < 0.01))
			break;
		if (Vec3Dot(edge1, edge2) < 0.0)
			return false;
		ptIndex1 = ptIndex2;
		ptIndex2 = ptIndex3;
	}
	ptIndex1 = ptIndex2;
	ptIndex2 = ptIndex3;
	for (++ptIndex3; ptIndex3 < ptCount; ++ptIndex3)
	{
		Vec3Sub(pts[ptIndex2], pts[ptIndex1], edge1);
		Vec3Sub(pts[ptIndex3], pts[ptIndex2], edge2);
		Vec3Cross(edge1, edge2, normal2);
		normalMag = Vec3Normalize(normal2);
		if (normalMag < 0.01)
		{
			if (Vec3Dot(edge1, edge2) < 0.0)
				return false;
		}
		else if (Vec3Dot(normal, normal2) < 0.5)
		{
			return false;
		}
		ptIndex1 = ptIndex2;
		ptIndex2 = ptIndex3;
	}
	return true;
}

/*
=============
CycleLess
=============
*/
static bool CycleLess(
	bool isConvex1,
	bool isConvex2,
	float perimiter1,
	float perimiter2,
	int nodeCount1,
	int nodeCount2)
{
	if (isConvex1)
	{
		if (!isConvex2)
			return false;
	}
	else if (isConvex2)
	{
		return true;
	}
	if (perimiter1 < perimiter2 - 1.0)
		return true;
	if (perimiter2 < perimiter1 - 1.0)
		return false;
	if (nodeCount1 > nodeCount2)
		return true;
	return false;
}

/*
=============
ReduceToACycle
=============
*/
static int ReduceToACycle(int basePlane, const SimplePlaneIntersection * pts[], int ptsCount)
{
	int firstRemovalCount;
	int secondRemovalCount;
	int partition[1024];
	int partitionStart;
	int listCount;
	char firstCycleFound;
	char secondCycleFound;
	int partitionSize;
	const SimplePlaneIntersection *resultCycle[1024];
	const SimplePlaneIntersection *secondCycle[1024];
	int list[1024];
	int partitionCount;
	char firstConvex;
	char secondConvex;
	int i;
	int removeIndex;
	int edgeCount;
	int k;
	int resultCycleCount;
	int ptCount;
	float perimeter1;
	float perimeter2;
	const SimplePlaneIntersection *points[4];
	int j;
	int activePointCount;

	activePointCount = RemovePtsWithPlanesThatOccurLessThanTwice(pts, ptsCount);
	if (activePointCount < 3)
		return activePointCount;
	listCount = 0;
	for (i = 0; i < activePointCount; ++i)
	{
		for (j = 0; j < 3; ++j)
		{
			if (basePlane != pts[i]->planeIndex[j] && !IntAlreadyInList(list, listCount, pts[i]->planeIndex[j]))
			{
				iassert(listCount < ARRAY_COUNT(list));
				list[listCount++] = pts[i]->planeIndex[j];
			}
		}
	}
	iassert(listCount > 2);
	for (j = 0; j < listCount; ++j)
	{
		while (1)
		{
			edgeCount = GetPtsFormedByPlane(list[j], pts, activePointCount, points, 1024);
			if (edgeCount <= 2)
				break;
			partitionCount = PartitionEdges(basePlane, list[j], pts, activePointCount, points, edgeCount, partition);
			partitionStart = 0;
			for (k = 0; k < partitionCount && k < 2; ++k)
			{
				partitionSize = partition[k] - partitionStart;
				iassert(partitionSize > 0);
				if (partitionSize == 1)
				{
					activePointCount = Remove(pts, activePointCount, points[partitionStart]);
					break;
				}
				if (partitionSize > 2)
				{
					removeIndex = ChooseEdgeToRemove(basePlane, list[j], pts, activePointCount, &points[partitionStart]);
					activePointCount = Remove(pts, activePointCount, points[partitionStart + removeIndex]);
					break;
				}
				partitionStart = partition[k];
			}
			if (k == 2)
			{
				iassert(partition[0] == 2);
				iassert(partition[1] == 4);
				firstCycleFound = FindCycleBFS(
				    basePlane,
				    pts,
				    activePointCount,
				    points[0],
				    points[1],
				    list[j],
				    resultCycle,
				    &resultCycleCount);
				secondCycleFound = FindCycleBFS(basePlane, pts, activePointCount, points[2], points[3], list[j], secondCycle, &ptCount);
				iassert(firstCycleFound && secondCycleFound);
				perimeter1 = CyclePerimiter(resultCycle, resultCycleCount);
				perimeter2 = CyclePerimiter(secondCycle, ptCount);
				firstConvex = TestConvexWithoutNearPoints(resultCycle, resultCycleCount);
				secondConvex = TestConvexWithoutNearPoints(secondCycle, ptCount);
				if (CycleLess(firstConvex, secondConvex, perimeter1, perimeter2, resultCycleCount, ptCount))
				{
					firstRemovalCount = Remove(pts, activePointCount, points[0]);
					activePointCount = Remove(pts, firstRemovalCount, points[1]);
				}
				else
				{
					secondRemovalCount = Remove(pts, activePointCount, points[2]);
					activePointCount = Remove(pts, secondRemovalCount, points[3]);
				}
			}
			if (activePointCount < 3)
				return activePointCount;
		}
	}
	return activePointCount;
}

/*
=============
IntAlreadyInList
=============
*/
static bool IntAlreadyInList(const int *list, int listCount, int value)
{
	int listIndex;

	for (listIndex = 0; listIndex < listCount; ++listIndex)
	{
		if (list[listIndex] == value)
			return true;
	}
	return false;
}

/*
=============
FindCycleBFS
=============
*/
static bool FindCycleBFS(
	int basePlane,
	const SimplePlaneIntersection * pts[],
	int ptsCount,
	const SimplePlaneIntersection *start,
	const SimplePlaneIntersection *end,
	int connectingPlane,
	const SimplePlaneIntersection * resultCycle[],
	int *resultCycleCount)
{
	struct CycleSearchNode
	{
		const SimplePlaneIntersection *point;
		int plane;
		int depth;
		CycleSearchNode *parent;
	};

	CycleSearchNode queue[BRUSH_EDGE_MAX_POINTS];
	queue[0].point = start;
	queue[0].plane = ThirdPlane(start, basePlane, connectingPlane);
	queue[0].depth = 1;
	queue[0].parent = 0;
	int queueRead = 0;
	int queueCount = 1;
	const int goalPlane = ThirdPlane(end, basePlane, connectingPlane);

	while (queueCount > queueRead)
	{
		const SimplePlaneIntersection **ptsEnd = pts + ptsCount;
		const SimplePlaneIntersection **found =
		    NextPointFormedByThisPlane(queue[queueRead].plane, pts, ptsEnd);
		while (found != ptsEnd)
		{
			const int nextPlane =
			    ThirdPlane(*found, basePlane, queue[queueRead].plane);
			if (nextPlane != connectingPlane)
			{
				int previousIndex = 0;
				while (previousIndex < queueCount && queue[previousIndex].plane != nextPlane)
					++previousIndex;

				if (previousIndex >= queueCount)
				{
					queue[queueCount].point = *found;
					queue[queueCount].plane = nextPlane;
					queue[queueCount].depth = queue[queueRead].depth + 1;
					queue[queueCount].parent = &queue[queueRead];
					++queueCount;
					if (nextPlane == goalPlane)
					{
						CycleSearchNode *goalNode = &queue[queueCount - 1];
						*resultCycleCount = goalNode->depth + 1;
						int cycleIndex = goalNode->depth;
						do
						{
							resultCycle[cycleIndex--] = goalNode->point;
							goalNode = goalNode->parent;
						} while (goalNode);
						resultCycle[0] = end;
						return true;
					}
				}
			}
			found = NextPointFormedByThisPlane(
			    queue[queueRead].plane,
			    found + 1,
			    ptsEnd);
		}
		++queueRead;
	}

	*resultCycleCount = 0;
	return false;
}

/*
=============
RemovePtsWithPlanesThatOccurLessThanTwice
=============
*/
static int RemovePtsWithPlanesThatOccurLessThanTwice(const SimplePlaneIntersection * pts[], int ptsCount)
{
	int ptsIndex;

	ptsIndex = 0;
	while (ptsIndex < ptsCount)
	{
		if (NumberOfOccurancesOfPlane(pts[ptsIndex]->planeIndex[0], pts, ptsCount) >= 2
		    && NumberOfOccurancesOfPlane(pts[ptsIndex]->planeIndex[1], pts, ptsCount) >= 2
		    && NumberOfOccurancesOfPlane(pts[ptsIndex]->planeIndex[2], pts, ptsCount) >= 2)
		{
			++ptsIndex;
		}
		else
		{
			memmove(
			    &pts[ptsIndex],
			    &pts[ptsIndex + 1],
			    sizeof(pts[0]) * (ptsCount - ptsIndex - 1));
			--ptsCount;
			ptsIndex = 0;
		}
	}
	return ptsIndex;
}

/*
=============
NumberOfOccurancesOfPlane
=============
*/
static int NumberOfOccurancesOfPlane(int planeIndex, const SimplePlaneIntersection **pts, int ptCount)
{
	const SimplePlaneIntersection **end;
	int occurrences;
	const SimplePlaneIntersection **pointCursor;

	if (!ptCount)
		return 0;
	end = &pts[ptCount];
	occurrences = 0;
	for (pointCursor = NextPointFormedByThisPlane(planeIndex, pts, end);
	     pointCursor != end;
	     pointCursor = NextPointFormedByThisPlane(planeIndex, pointCursor + 1, end))
	{
		++occurrences;
	}
	return occurrences;
}

/*
=============
GetPtsFormedByPlane
=============
*/
static int GetPtsFormedByPlane(
	int planeIndex,
	const SimplePlaneIntersection **pts,
	int ptCount,
	const SimplePlaneIntersection **result,
	int maxResults)
{
	const SimplePlaneIntersection **end;
	int occurrences;
	const SimplePlaneIntersection **pointCursor;

	if (!ptCount)
		return 0;
	end = &pts[ptCount];
	occurrences = 0;
	for (pointCursor = NextPointFormedByThisPlane(planeIndex, pts, end);
	     pointCursor != end;
	     pointCursor = NextPointFormedByThisPlane(planeIndex, pointCursor + 1, end))
	{
		result[occurrences++] = *pointCursor;
	}
	return occurrences;
}

/*
=============
ChooseEdgeToRemove
=============
*/
static int ChooseEdgeToRemove(
	int basePlane,
	int connectingPlane,
	const SimplePlaneIntersection * pts[],
	int ptsCount,
	const SimplePlaneIntersection * edges[])
{
	const SimplePlaneIntersection *cycles[3][BRUSH_EDGE_MAX_POINTS];
	int cycleCount[3];
	float cyclePerimeter[3];
	bool isConvex[3];
	int bestCycle;

	FindCycleBFS(
	    basePlane,
	    pts,
	    ptsCount,
	    edges[0],
	    edges[1],
	    connectingPlane,
	    cycles[0],
	    &cycleCount[0]);
	FindCycleBFS(
	    basePlane,
	    pts,
	    ptsCount,
	    edges[0],
	    edges[2],
	    connectingPlane,
	    cycles[1],
	    &cycleCount[1]);
	FindCycleBFS(
	    basePlane,
	    pts,
	    ptsCount,
	    edges[1],
	    edges[2],
	    connectingPlane,
	    cycles[2],
	    &cycleCount[2]);

	cyclePerimeter[0] = CyclePerimiter(cycles[0], cycleCount[0]);
	cyclePerimeter[1] = CyclePerimiter(cycles[1], cycleCount[1]);
	cyclePerimeter[2] = CyclePerimiter(cycles[2], cycleCount[2]);

	isConvex[0] = TestConvexWithoutNearPoints(cycles[0], cycleCount[0]);
	isConvex[1] = TestConvexWithoutNearPoints(cycles[1], cycleCount[1]);
	isConvex[2] = TestConvexWithoutNearPoints(cycles[2], cycleCount[2]);

	if (CycleLess(
	        isConvex[0],
	        isConvex[1],
	        cyclePerimeter[0],
	        cyclePerimeter[1],
	        cycleCount[0],
	        cycleCount[1]))
	{
		bestCycle = 1;
	}
	else
	{
		bestCycle = 0;
	}
	if (CycleLess(
	        isConvex[bestCycle],
	        isConvex[2],
	        cyclePerimeter[bestCycle],
	        cyclePerimeter[2],
	        cycleCount[bestCycle],
	        cycleCount[2]))
	{
		bestCycle = 2;
	}
	return 2 - bestCycle;
}

/*
=============
PartitionEdges
=============
*/
static int PartitionEdges(
	int basePlane,
	int connectingPlane,
	const SimplePlaneIntersection * pts[],
	int ptsCount,
	const SimplePlaneIntersection * edges[],
	int edgeCount,
	int partition[])
{
	const SimplePlaneIntersection *edgeToMove;
	const SimplePlaneIntersection *resultCycle[BRUSH_EDGE_MAX_POINTS];
	int partitionCount;
	int i;
	int resultCycleCount;
	int j;
	int nextEdgeIndex;

	partitionCount = 1;
	partition[0] = 1;
	while (partition[partitionCount - 1] < edgeCount)
	{
		nextEdgeIndex = partition[partitionCount - 1];
		for (i = 0; i < partitionCount; ++i)
		{
			if (FindCycleBFS(
			        basePlane,
			        pts,
			        ptsCount,
			        edges[partition[i] - 1],
			        edges[nextEdgeIndex],
			        connectingPlane,
			        resultCycle,
			        &resultCycleCount))
			{
				if (i < partitionCount - 1)
				{
					edgeToMove = edges[nextEdgeIndex];
					memmove(
					    &edges[partition[i] + 1],
					    &edges[partition[i]],
					    sizeof(edges[0]) * (nextEdgeIndex - partition[i]));
					edges[partition[i]] = edgeToMove;
				}
				for (j = i; j < partitionCount; ++j)
					++partition[j];
				break;
			}
		}
		if (i == partitionCount)
			partition[partitionCount++] = nextEdgeIndex + 1;
	}
	return partitionCount;
}

/*
=============
Remove
=============
*/
static int Remove(const SimplePlaneIntersection * pts[], int ptsCount, const SimplePlaneIntersection *removePoint)
{
	int ptsIndex;
	for (ptsIndex = 0; ptsIndex < ptsCount; ++ptsIndex)
	{
		if (pts[ptsIndex] == removePoint)
			break;
	}
	if (ptsIndex == ptsCount)
		return ptsCount;
	memmove(&pts[ptsIndex], &pts[ptsIndex + 1],
	        sizeof(pts[0]) * (ptsCount - ptsIndex - 1));
	--ptsCount;
	if (ptsCount < 3)
		return ptsCount;
	return RemovePtsWithPlanesThatOccurLessThanTwice(pts, ptsCount);
}

/*
=============
NumberOfUniquePoints
=============
*/
static int NumberOfUniquePoints(const SimplePlaneIntersection * pts[], int ptsCount)
{
	const SimplePlaneIntersection *uniquePoints[BRUSH_EDGE_MAX_POINTS];
	int uniquePointCount;
	int uniqueIndex;
	int pointIndex;

	uniquePointCount = 0;
	for (pointIndex = 0; pointIndex < ptsCount; ++pointIndex)
	{
		for (uniqueIndex = 0; uniqueIndex < uniquePointCount; ++uniqueIndex)
		{
			if (VecNCompareCustomEpsilon(
			        pts[pointIndex]->xyz,
			        uniquePoints[uniqueIndex]->xyz,
			        0.01f,
			        BRUSH_EDGE_PLANE_COUNT))
				break;
		}
		if (uniqueIndex == uniquePointCount)
			uniquePoints[uniquePointCount++] = pts[pointIndex];
	}
	return uniquePointCount;
}
