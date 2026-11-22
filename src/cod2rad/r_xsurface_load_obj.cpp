/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include <stdio.h>
#include "universal/assertive.h"
#include <string.h>
#include "model_headers/dobj.h"
#include "model_headers/xmodel.h"
#include "model_headers/xsurface.h"
#include "model_headers/model_types.h"

typedef unsigned int uint;


/*
=============
ReadBlend
=============
*/
static void ReadBlend(XSurface *surface, int partBits[], XBlendLoadInfo *weight, const byte **position)
{
	int bone = *(const short *)*position;
	*position += sizeof(short);
	partBits[bone >> 5] |= 0x80000000u >> (bone & 31);
	int boneOffset = bone * sizeof(XVertexInfo_s);
	weight->boneOffset = (unsigned short)boneOffset;
	weight->boneWeight = (unsigned short)SurfaceReadShort(position);
}

/*
=============
XModelReadSurface
=============
*/
void XModelReadSurface(XModel *model, const byte **position, void *(*alloc)(int), XSurface *surface, int surfaceIndex)
{
	XRigidVertList rigidVertListArray[129];
	int i, j;
	int weightCount[4];
	int vertListCount, totalRigidVerts;
	memset(weightCount, 0, sizeof(weightCount));
	surface->tileMode = **position;
	*position += 3;
	unsigned short vertexCount = SurfaceReadShort(position);
	surface->vertCount = vertexCount;
	surface->triCount = SurfaceReadShort(position);
	vertListCount = 0;
	totalRigidVerts = 0;
	for (;;)
	{
		iassert(vertListCount < ARRAY_COUNT( rigidVertListArray ));
		XRigidVertList *rigidList = &rigidVertListArray[vertListCount];
		rigidList->vertCount = SurfaceReadShort(position);
		if (!rigidList->vertCount)
			break;
		int localBoneIndex = (unsigned short)SurfaceReadShort(position);
		rigidList->boneOffset = (unsigned short)(localBoneIndex << 6);
		totalRigidVerts += rigidList->vertCount;
		++vertListCount;
	}
	bool deformed = totalRigidVerts != vertexCount;
	if (deformed)
		vertListCount = 0;
	surface->deformed = deformed;
	int blendCount;
	if (vertListCount != 1)
		blendCount = SurfaceReadShort(position);
	else
	{
		int bone = rigidVertListArray[0].boneOffset / sizeof(XVertexInfo_s);
		blendCount = 0;
		surface->partBits[bone >> 5] |= 0x80000000u >> (bone & 31);
	}
	XVertexBuffer *vertices = (XVertexBuffer *)Hunk_AllocateTempMemoryInternal(surface->vertCount * sizeof(XVertexInfo_s) + blendCount * sizeof(XBlendLoadInfo));
	XVertexBuffer *vertex = vertices;
	for (j = 0; j < surface->vertCount; ++j)
	{
		SurfaceReadVector(position, vertex->v.normal);
		vertex->v.color.packed = (*position)[0] | ((*position)[1] << 8) | ((*position)[2] << 16) | ((*position)[3] << 24);
		*position += 4;
		vertex->v.texCoordX = SurfaceReadFloat(position);
		vertex->v.texCoordY = SurfaceReadFloat(position);
		SurfaceReadVector(position, vertex->v.binormal);
		SurfaceReadVector(position, vertex->v.tangent);
		if (vertListCount != 1)
		{
			byte numWeights = **position;
			++*position;
			vertex->v.numWeights = numWeights;
			++weightCount[numWeights];
			int bone = SurfaceReadShort(position);
			surface->partBits[bone >> 5] |= 0x80000000u >> (bone & 31);
			vertex->v.boneOffset = (short)(bone * sizeof(XVertexInfo_s));
			SurfaceReadVector(position, vertex->v.offset);
			vertex = (XVertexBuffer *)vertex->w;
			if (numWeights)
			{
				for (i = 0; i < numWeights; ++i)
				{
					ReadBlend(surface, surface->partBits, (XBlendLoadInfo *)vertex, position);
					vertex = (XVertexBuffer *)((XBlendLoadInfo *)vertex + 1);
				}
			}
		}
		else
		{
			vertex->v.numWeights = 0;
			vertex->v.boneOffset = rigidVertListArray[0].boneOffset;
			SurfaceReadVector(position, vertex->v.offset);
			vertex = (XVertexBuffer *)vertex->w;
		}
	}
	surface->triIndices = (unsigned short *)alloc((surface->triCount + 1) * 3 * sizeof(unsigned short));
	int indexCount;
	for (indexCount = 0; indexCount < surface->triCount * 3; ++indexCount)
		surface->triIndices[indexCount] = SurfaceReadShort(position);
	if (vertListCount == 1)
	{
		int removed = 0, writeIndex = 0, oldCount = indexCount / 3;
		for (int readIndex = 0; readIndex < indexCount; readIndex += 3)
		{
			int a = surface->triIndices[readIndex], b = surface->triIndices[readIndex + 1], c = surface->triIndices[readIndex + 2];
			if (writeIndex < readIndex)
			{
				surface->triIndices[writeIndex] = a;
				surface->triIndices[writeIndex + 1] = b;
				surface->triIndices[writeIndex + 2] = c;
			}
			for (int other = readIndex + 3; other < indexCount; other += 3)
			{
				if ((surface->triIndices[other] == a && surface->triIndices[other + 1] == b && surface->triIndices[other + 2] == c) ||
				    (surface->triIndices[other] == b && surface->triIndices[other + 1] == c && surface->triIndices[other + 2] == a) ||
				    (surface->triIndices[other] == c && surface->triIndices[other + 1] == a && surface->triIndices[other + 2] == b))
				{
					++removed;
					writeIndex -= 3;
					break;
				}
			}
			writeIndex += 3;
		}
		if (removed)
		{
			surface->triCount = (unsigned short)(surface->triCount - removed);
			indexCount = surface->triCount * 3;
			printf("deleted %d duplicate polys from %d poly mesh %s\n", removed, oldCount, model->name ? model->name : "(null)");
		}
	}
	int triIndex = 0, vertLimit = 0;
	for (j = 0; j < vertListCount; ++j)
	{
		int startTriIndex = triIndex;
		rigidVertListArray[j].triOffset = (unsigned short)startTriIndex;
		vertLimit += rigidVertListArray[j].vertCount;
		while (triIndex < surface->triCount && surface->triIndices[triIndex * 3] < vertLimit)
			++triIndex;
		rigidVertListArray[j].triCount = (unsigned short)(triIndex - startTriIndex);
	}
	if (vertListCount == 1)
	{
		unsigned short *remap = (unsigned short *)Hunk_AllocateTempMemoryInternal(surface->vertCount * sizeof(unsigned short));
		memset(remap, 0, surface->vertCount * sizeof(unsigned short));
		unsigned short *indices = surface->triIndices;
		remap[indices[0]] = 1;
		remap[indices[1]] = 1;
		remap[indices[2]] = 1;
		int count = surface->triCount * 3;
		for (int index = 3; index < count; index += 3)
		{
			int best = index, bestScore = 0;
			for (int other = index; other < count; other += 3)
			{
				int a = indices[other], b = indices[other + 1], c = indices[other + 2];
				int score = ((remap[a] + remap[b] + remap[c] + 1) << 24) - a - b - c;
				if (score > bestScore)
				{
					best = other;
					bestScore = score;
				}
			}
			unsigned short a = indices[best], b = indices[best + 1], c = indices[best + 2];
			remap[a] = 1;
			remap[b] = 1;
			remap[c] = 1;
			if (best != index)
			{
				indices[best] = indices[index];
				indices[best + 1] = indices[index + 1];
				indices[best + 2] = indices[index + 2];
				indices[index] = a;
				indices[index + 1] = b;
				indices[index + 2] = c;
			}
		}
		memset(remap, 0, surface->vertCount * sizeof(unsigned short));
		int next = 1;
		for (int index = 0; index < count; ++index)
		{
			int old = indices[index];
			if (!remap[old])
				remap[old] = (unsigned short)next++;
			indices[index] = (unsigned short)(remap[old] - 1);
		}
		int index = 0;
		if (index < surface->vertCount)
		{
			XVertexInfo_s *rigidVertices = (XVertexInfo_s *)vertices;
			const XVertexInfo_s *currentVertex = rigidVertices;
			do
			{
				int source = index;
				int destination = remap[source] - 1;
				if (source != destination)
				{
					XVertexInfo_s temporary[2];
					temporary[1] = *currentVertex;
					int slot = 0;
					do
					{
						temporary[slot] = rigidVertices[destination];
						slot = 1 - slot;
						rigidVertices[destination] = temporary[slot];
						remap[source] = (unsigned short)(source + 1);
						source = destination;
						destination = remap[source] - 1;
					} while (source != destination);
				}
				++index;
				++currentVertex;
			} while (index < surface->vertCount);
		}
		Hunk_FreeTempMemory(remap);
	}
	if (surface->triCount & 1)
	{
		surface->triIndices[indexCount] = surface->triIndices[indexCount - 1];
		surface->triIndices[indexCount + 1] = surface->triIndices[indexCount - 1];
		surface->triIndices[indexCount + 2] = surface->triIndices[indexCount - 1];
		++surface->triCount;
	}
	surface->vertList = vertListCount ? (XRigidVertList *)alloc(vertListCount * sizeof(XRigidVertList)) : 0;
	surface->vertListCount = vertListCount;
	memcpy(surface->vertList, rigidVertListArray, vertListCount * sizeof(XRigidVertList));
	int packedVertexBytes = surface->vertCount * sizeof(GfxPackedVertex);
	surface->verts0 = (GfxPackedVertex *)alloc(packedVertexBytes);
	model->memUsage += packedVertexBytes;
	XSurfaceTransfer(vertices, surface->verts0, surface->verts0, surface->vertCount);
	if (deformed)
	{
		unsigned short *group0 = 0, *group1 = 0, *group2 = 0, *group3 = 0;
		if (weightCount[0])
			group0 = (unsigned short *)alloc(weightCount[0] * 2);
		if (weightCount[1])
			group1 = (unsigned short *)alloc(weightCount[1] * 6);
		if (weightCount[2])
			group2 = (unsigned short *)alloc(weightCount[2] * 10);
		if (weightCount[3])
			group3 = (unsigned short *)alloc(weightCount[3] * 14);
		short (&vertCount)[4] = surface->vertInfo.vertCount;
		for (i = 0; i < 4; ++i)
			vertCount[i] = (short)weightCount[i];
		vertex = vertices;
		unsigned short *cursor0 = group0, *cursor1 = group1, *cursor2 = group2, *cursor3 = group3;
		for (j = 0; j < surface->vertCount; ++j)
		{
			unsigned short *output, *blendOutput;
			switch (vertex->v.numWeights)
			{
			case 0:
				output = cursor0;
				blendOutput = 0;
				++cursor0;
				break;
			case 1:
				output = cursor1;
				blendOutput = cursor1 + 1;
				cursor1 += 3;
				break;
			case 2:
				output = cursor2;
				blendOutput = cursor2 + 1;
				cursor2 += 5;
				break;
			default:
				output = cursor3;
				blendOutput = cursor3 + 1;
				cursor3 += 7;
				break;
			}
			*output = vertex->v.boneOffset;
			byte weights = vertex->v.numWeights;
			vertex = (XVertexBuffer *)vertex->w;
			if (weights)
			{
				for (i = 0; i < weights; ++i)
				{
					XBlendLoadInfo *blend = (XBlendLoadInfo *)vertex;
					blendOutput[0] = blend->boneOffset;
					blendOutput[1] = blend->boneWeight;
					blendOutput += 2;
					vertex = (XVertexBuffer *)((XBlendLoadInfo *)vertex + 1);
				}
			}
		}
		int size = (vertCount[0] + vertCount[1] * 3 + vertCount[2] * 5 + vertCount[3] * 7) * sizeof(unsigned short);
		unsigned short *vertsBlendOut = size ? (unsigned short *)alloc(size) : 0;
		model->memUsage += size;
		surface->vertInfo.vertsBlend = vertsBlendOut;
		if (surface->vertInfo.vertCount[0])
		{
			cursor0 = group0;
			int j = 0;
			while (j < surface->vertInfo.vertCount[0])
			{
				*vertsBlendOut++ = *cursor0;
				++j;
				++cursor0;
			}
		}
		if (surface->vertInfo.vertCount[1])
		{
			for (j = 0; j < surface->vertInfo.vertCount[1]; ++j)
			{
				*vertsBlendOut++ = group1[j * 3];
				*vertsBlendOut++ = group1[j * 3 + 1];
				*vertsBlendOut++ = group1[j * 3 + 2];
			}
		}
		if (surface->vertInfo.vertCount[2])
		{
			for (j = 0; j < surface->vertInfo.vertCount[2]; ++j)
			{
				*vertsBlendOut++ = group2[j * 5];
				*vertsBlendOut++ = group2[j * 5 + 1];
				*vertsBlendOut++ = group2[j * 5 + 2];
				*vertsBlendOut++ = group2[j * 5 + 3];
				*vertsBlendOut++ = group2[j * 5 + 4];
			}
		}
		if (surface->vertInfo.vertCount[3])
		{
			for (j = 0; j < surface->vertInfo.vertCount[3]; ++j)
			{
				*vertsBlendOut++ = group3[j * 7];
				*vertsBlendOut++ = group3[j * 7 + 1];
				*vertsBlendOut++ = group3[j * 7 + 2];
				*vertsBlendOut++ = group3[j * 7 + 3];
				*vertsBlendOut++ = group3[j * 7 + 4];
				*vertsBlendOut++ = group3[j * 7 + 5];
				*vertsBlendOut++ = group3[j * 7 + 6];
			}
		}
		iassert((byte *)vertsBlendOut - (byte *)(surface->vertInfo.vertsBlend) == size);
	}
	iassert(surface->deformed == (surface->vertListCount == 0));
	const XSurface &surfaceData = *surface;
	for (i = 0; i != surfaceData.vertListCount; ++i)
		surfaceData.vertList[i].collisionTree = 0;
	Hunk_FreeTempMemory(vertices);
}
