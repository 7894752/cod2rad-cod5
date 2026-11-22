/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include <string.h>
#include "cmdlib.h"
#include "universal/assertive.h"
#include <math.h>
#include "model_headers/com_math.h"
typedef float vec2_t[2];
#define MAX_VERTS_PER_POLY 10
#define SIDE_FRONT 0
#define SIDE_BACK 1
#define SIDE_ON 2
/*
=============
Vector2Copy
=============
*/
inline void Vector2Copy(const float *source, float *dest)
{
	dest[0] = source[0];
	dest[1] = source[1];
}
typedef void(*AreaCallback)(float, const float[2], const float[][2], int, void *, int);

/*
=============
SwapInt
=============
*/
static void SwapInt(int *a, int *b)
{
	int swap = *a;
	*a = *b;
	*b = swap;
}

/*
=============
AreaX2AndCentroidFor2dPoly
=============
*/
float AreaX2AndCentroidFor2dPoly(const vec2_t points[], int count, vec2_t centroid)
{
	int i = count - 1;
	double area = points[0][0] * (points[i][1] - points[1][1]) + points[i][0] * (points[i - 1][1] - points[0][1]);
	double moment[2];
	moment[0] = points[0][1] * (points[1][0] - points[i][0]) * (points[1][0] + points[0][0] + points[i][0]) + points[i][1] * (points[0][0] - points[i - 1][0]) * (points[0][0] + points[i][0] + points[i - 1][0]);
	moment[1] = points[0][0] * (points[i][1] - points[1][1]) * (points[1][1] + points[0][1] + points[i][1]) + points[i][0] * (points[i - 1][1] - points[0][1]) * (points[0][1] + points[i][1] + points[i - 1][1]);
	for (i = 1; i < count - 1; i++)
	{
		area += points[i][0] * (points[i - 1][1] - points[i + 1][1]);
		moment[0] += points[i][1] * (points[i + 1][0] - points[i - 1][0]) * (points[i + 1][0] + points[i][0] + points[i - 1][0]);
		moment[1] += points[i][0] * (points[i - 1][1] - points[i + 1][1]) * (points[i + 1][1] + points[i][1] + points[i - 1][1]);
	}
	centroid[0] = moment[0] / (area * 3.0);
	centroid[1] = moment[1] / (area * 3.0);
	return (float)area;
}

/*
=============
Split2dPolyAlongAxis
=============
*/
void Split2dPolyAlongAxis(const vec2_t coords[], int vertCount, int axis, float split,
								 vec2_t coordsFront[], int *frontCountOut, vec2_t coordsBack[], int *backCountOut)
{
	int i;
	int sides[MAX_VERTS_PER_POLY];
	int numFrontVertices, numBackVertices;
	float distFront, backdist;

	iassert(coords);
	iassert(vertCount >= 3 && vertCount <= MAX_VERTS_PER_POLY);
	iassert(axis == 0 || axis == 1);
	iassert(coordsFront);
	iassert(frontCountOut);
	iassert(coordsBack);
	iassert(backCountOut);
	iassert(coords != coordsFront);
	iassert(coords != coordsBack);
	iassert(coordsFront != coordsBack);
	*frontCountOut = 0;
	*backCountOut = 0;
	numFrontVertices = 0;
	numBackVertices = 0;
	distFront = split + EQUAL_EPSILON;
	backdist = split - EQUAL_EPSILON;
	for (i = 0; i < vertCount; i++)
	{
		sides[i] = SIDE_ON;
		if (coords[i][axis] > distFront)
		{
			sides[i] = SIDE_FRONT;
			numFrontVertices++;
		}
		else if (coords[i][axis] < backdist)
		{
			sides[i] = SIDE_BACK;
			numBackVertices++;
		}
	}
	if (!numBackVertices)
	{
		memcpy(coordsFront, coords, vertCount * sizeof(vec2_t));
		*frontCountOut = vertCount;
		return;
	}
	if (!numFrontVertices)
	{
		memcpy(coordsBack, coords, vertCount * sizeof(vec2_t));
		*backCountOut = vertCount;
		return;
	}
	i = vertCount - 1;
	for (int j = 0; j < vertCount; i = j, j++)
	{
		if (sides[i] == SIDE_ON)
		{
			Vector2Copy(coords[i], coordsFront[*frontCountOut]);
			(*frontCountOut)++;
			Vector2Copy(coords[i], coordsBack[*backCountOut]);
			(*backCountOut)++;
			continue;
		}
		if (sides[i] == SIDE_FRONT)
		{
			Vector2Copy(coords[i], coordsFront[*frontCountOut]);
			(*frontCountOut)++;
		}
		else if (sides[i] == SIDE_BACK)
		{
			Vector2Copy(coords[i], coordsBack[*backCountOut]);
			(*backCountOut)++;
		}
		if (sides[j] == SIDE_ON || sides[j] == sides[i])
			continue;
		vec2_t mid;
		float fraction = (coords[i][axis] - split) / (coords[i][axis] - coords[j][axis]);
		mid[1 - axis] = coords[i][1 - axis] + fraction * (coords[j][1 - axis] - coords[i][1 - axis]);
		mid[axis] = split;
		Vector2Copy(mid, coordsFront[*frontCountOut]);
		(*frontCountOut)++;
		Vector2Copy(mid, coordsBack[*backCountOut]);
		(*backCountOut)++;
	}
	if (*frontCountOut > MAX_VERTS_PER_POLY || *backCountOut > MAX_VERTS_PER_POLY)
		Error("MAX_VERTS_PER_POLY exceeded on 2d poly\n");
}

/*
=============
ForEach2dArea
=============
*/
void ForEach2dArea(vec2_t buffers[][MAX_VERTS_PER_POLY + 4], int count, int columns, int rows,
				   float startX, float startY, float stepX, float stepY, AreaCallback callback, void *user)
{
	float minimumArea = 2.0f * EQUAL_EPSILON * EQUAL_EPSILON * stepX * stepY;
	float minimumCentroidArea = 0.5f * stepX * stepY;
	int src = 0, remainingVertices = count, rowPolygon = 1, cellIndex = 2, swapIndex = 3;
	int areaIndex = 0;
	float yCoord = startY;
	for (int row = 0; row < rows && remainingVertices; ++row)
	{
		int rowCount, remainderCount;
		if (row == rows - 1)
		{
			rowPolygon = src;
			rowCount = remainingVertices;
		}
		else
		{
			yCoord += stepY;
			Split2dPolyAlongAxis(buffers[src], remainingVertices, 1, yCoord,
			                     buffers[swapIndex], &remainderCount, buffers[rowPolygon], &rowCount);
			SwapInt(&src, &swapIndex);
			remainingVertices = remainderCount;
		}
		float xCoord = startX;
		for (int column = 0; column < columns && rowCount; ++column)
		{
			int cellCount;
			if (column == columns - 1)
			{
				SwapInt(&rowPolygon, &cellIndex);
				cellCount = rowCount;
			}
			else
			{
				xCoord += stepX;
				Split2dPolyAlongAxis(buffers[rowPolygon], rowCount, 0, xCoord,
				                     buffers[swapIndex], &remainderCount, buffers[cellIndex], &cellCount);
				SwapInt(&rowPolygon, &swapIndex);
				rowCount = remainderCount;
			}
			if (cellCount < 3)
				continue;
			vec2_t centroid;
			float area = (float)fabs(AreaX2AndCentroidFor2dPoly(buffers[cellIndex], cellCount, centroid));
			if (area < minimumArea)
				continue;
			if (area < minimumCentroidArea)
			{
				centroid[0] = 0.0f;
				centroid[1] = 0.0f;
				for (int vertex = 0; vertex < cellCount; ++vertex)
				{
					centroid[0] += buffers[cellIndex][vertex][0];
					centroid[1] += buffers[cellIndex][vertex][1];
				}
				float inverseCount = 1.0f / cellCount;
				centroid[0] *= inverseCount;
				centroid[1] *= inverseCount;
			}
			callback(area, centroid, buffers[cellIndex], cellCount, user, areaIndex);
			++areaIndex;
		}
	}
}
