/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
bool IsPowerOf2(unsigned int value);

// Stand-in for unknown original code, see docs/RECONSTRUCTION_NOTES.md (S1).
#include <sys/utime.h>
#include <stdlib.h>
#include <time.h>
#include "compile.h"
#include "surfaceflags.h"
#include "rad_math_inlines.h"
#include "universal/com_vector.h"
#include "universal/assertive.h"
#include "lightgrid_globals.h"
#include "modelcollision.h"
#include "cmdline.h"
#include "q_shared.h"
#include "com_math.h"
#include "pointlights.h"
#include "geometry.h"
#include "lighting.h"

static void BlockAlloc_Init(BlockAllocator *, uint, uint, uint, uint);
static void *BlockAlloc_Alloc(BlockAllocator *, uint);
static void *BlockAlloc_Realloc(BlockAllocator *, void *, uint, uint);
static void AddDirectLightTransport(int, const float[3], const float[3], LightingSampleVars *);
static void AddBouncedLightTransport(int, WeightedSample *, LightingSample *, int, float);
static void AddLightInfluence(int, LightInfluenceType, const float[3], const float[3], const float[3], float, const float[3][3], float, LightingSubSample *);
static void LightTraceAtPoint(int, int, int, const float[3], const float[3], const float[3], const float[3][3], float, float, LightingSubSample *);
static float RadiositySampleRadius(int);
static void GenerateRadiositySamples();
static void GatherLightToSample(LightingSample *, int);
static float RadiosityStep(int);
static void Radiosity(float, int);
static void InitTransportBuffers(int);
static void SunTraceAtPoint(int, int, const float[3], const float[3], const float[3], const float[3][3], float, float, LightingSubSample *);
static TraceHitResult FindLightingTransferAtPointInDir(const float[3], const float[3][3], int, WeightedSample[], int *);

LightGridGlobals g_lightGridGlob;

struct CompileGlobals
{
	int compileLightCount;
	float threadMaxRadiosity[4];
	float radiositySampleWeight;
	RadiositySample *radiositySamples;
	BlockAllocator transportAllocators[2][4];
	int pingPongSource;
	int pingPongDest;
};
CompileGlobals compileGlob;

static WeightedSample s_workerSamples[4][512][124];


inline int ClampLightmapPixel(int value);
static void BlockAlloc_Init(BlockAllocator *blockAlloc, uint blockSize, uint blockGranularity, uint smallListCount, uint poolCount);
static void *BlockAlloc_Alloc(BlockAllocator *blockAlloc, uint count);
static void *BlockAlloc_Realloc(BlockAllocator *allocator, void *oldMemory, uint oldCount, uint additionalCount);
static void AddDirectLightTransport(int thread, const float energy[3], const float direction[3], LightingSampleVars *vars);
static void AddBouncedLightTransport(int thread, WeightedSample *source, LightingSample *destination, int directionIndex, float weight);
static void AddLightInfluence(int thread, LightInfluenceType influence, const float energy[3], const float unscattered[3], const float direction[3], float cosine, const float axis[3][3], float primaryVisibility, LightingSubSample *sample);
static void LightTraceAtPoint(int thread, int primaryLightIndex, int lightIndex, const float point[3], const float cross0[3], const float cross1[3], const float axis[3][3], float weight, float area, LightingSubSample *sample);
float Vec2DistanceSq(const float p1[2], const float p2[2]);
static float RadiositySampleRadius(int index);
static void GatherLightToSample(LightingSample *sample, int thread);
static float RadiosityStep(int threads);
static void Radiosity(float threshold, int threads);
static void InitTransportBuffers(int threads);
static void SunTraceAtPoint(int thread, int primaryLightIndex, const float point[3], const float cross0[3], const float cross1[3], const float axis[3][3], float weight, float subAreaX2, LightingSubSample *subSample);
static TraceHitResult FindLightingTransferAtPointInDir(const float point[3], const float basis[3][3], int directionIndex, WeightedSample out[], int *count);
void BlockAlloc_Free(BlockAllocator *allocator, uint count, void *memory);


/*
=============
BlockAlloc_Init
=============
*/
static void BlockAlloc_Init(BlockAllocator *blockAlloc, uint blockSize, uint blockGranularity, uint smallListCount, uint poolCount)
{
	iassert(blockAlloc);
	iassert(blockSize * blockGranularity >= sizeof( BlockAllocatorFreeList ));
	iassert(blockGranularity > 0 && IsPowerOf2( blockGranularity ));
	iassert((poolCount & (blockGranularity - 1)) == 0);
	iassert(poolCount > 0);
	blockAlloc->itemBytes = blockSize;
	blockAlloc->blockMask = blockGranularity - 1;
	blockAlloc->blockShift = 31 - CountLeadingZeros(blockGranularity);
	blockAlloc->smallListCount = smallListCount;
	blockAlloc->largeFree = 0;
	blockAlloc->smallFree = new (std::nothrow) BlockAllocatorFreeList *[smallListCount];
	if (!blockAlloc->smallFree)
		ErrorMsg("Out of memory initializing small lists for custom allocator");
	memset(blockAlloc->smallFree, 0, smallListCount * sizeof(BlockAllocatorFreeList *));
	blockAlloc->poolTotal = poolCount / blockGranularity;
	blockAlloc->used = blockAlloc->poolTotal;
	blockAlloc->buffer = 0;
}

/*
=============
BlockAlloc_FreeInline

Stand-in for unknown original code, see docs/RECONSTRUCTION_NOTES.md (S4).
=============
*/
static void BlockAlloc_FreeInline(BlockAllocator *allocator, uint count, BlockAllocatorFreeList *node)
{
	uint blocks = (count + allocator->blockMask) >> allocator->blockShift;

	if (blocks <= allocator->smallListCount)
	{
		node->next = allocator->smallFree[blocks - 1];
		allocator->smallFree[blocks - 1] = node;
		return;
	}

	node->blocks = blocks;
	node->next = allocator->largeFree;
	allocator->largeFree = node;
}

/*
=============
BlockAlloc_Alloc
=============
*/
static void *BlockAlloc_Alloc(BlockAllocator *blockAlloc, uint count)
{
	uint blockMask = blockAlloc->blockMask;
	uint allocCount = (count + blockMask) >> blockAlloc->blockShift;
	BlockAllocatorFreeList **link;
	BlockAllocatorFreeList *block = 0;
	if (allocCount <= blockAlloc->smallListCount)
	{
		link = &blockAlloc->smallFree[allocCount - 1];
		if (*link)
		{
			block = *link;
			*link = block->next;
			return block;
		}
	}
	else
	{
		for (link = &blockAlloc->largeFree; (block = *link) != 0; link = &block->next)
		{
			if (block->blocks >= allocCount)
				break;
		}
	}
	if (!block)
	{
		uint blockSize = blockMask + 1;
		if (blockAlloc->used + allocCount > blockAlloc->poolTotal)
		{
			uint remaining = blockAlloc->poolTotal - blockAlloc->used;
			if (remaining)
				BlockAlloc_FreeInline(blockAlloc, remaining * blockSize, (BlockAllocatorFreeList *)(blockAlloc->buffer + blockAlloc->used * blockAlloc->itemBytes * blockSize));
			blockAlloc->buffer = new (std::nothrow) byte[blockAlloc->poolTotal * blockAlloc->itemBytes * blockSize];
			if (!blockAlloc->buffer)
				ErrorMsg("Out of memory");
			blockAlloc->used = 0;
		}
		vassert(allocCount <= blockAlloc->poolTotal, "%i, %i", allocCount, blockAlloc->poolTotal);
		void *allocation = blockAlloc->buffer + blockAlloc->used * blockAlloc->itemBytes * blockSize;
		blockAlloc->used += allocCount;
		return allocation;
	}
	*link = block->next;
	const uint available = block->blocks;
	if (available > allocCount)
	{
		const uint blockSize = blockAlloc->blockMask + 1;
		BlockAllocatorFreeList *remainder = (BlockAllocatorFreeList *)((byte *)block + blockAlloc->itemBytes * blockSize * allocCount);
		const uint freeItems = (available - allocCount) * blockSize;
		BlockAlloc_FreeInline(blockAlloc, freeItems, remainder);
	}
	return block;
}

/*
=============
BlockAlloc_Realloc
=============
*/
static void *BlockAlloc_Realloc(BlockAllocator *allocator, void *oldMemory, uint oldCount, uint additionalCount)
{
	if (!oldCount)
		return BlockAlloc_Alloc(allocator, additionalCount);
	uint oldBlocks = (oldCount + allocator->blockMask) >> allocator->blockShift;
	uint extra = ((oldCount + allocator->blockMask + additionalCount) >> allocator->blockShift) - oldBlocks;
	if (!extra)
		return oldMemory;
	if (oldMemory == allocator->buffer + allocator->itemBytes * (allocator->blockMask + 1) * (allocator->used - oldBlocks) && allocator->used + extra <= allocator->poolTotal)
	{
		allocator->used += extra;
		return oldMemory;
	}
	void *memory = BlockAlloc_Alloc(allocator, oldCount + additionalCount);
	memcpy(memory, oldMemory, oldCount * allocator->itemBytes);
	BlockAlloc_FreeInline(allocator, oldCount, (BlockAllocatorFreeList *)oldMemory);
	return memory;
}

/*
=============
AddLightingForBasisDirs
=============
*/
void AddLightingForBasisDirs(const LightingSampleVars *vars, float out[][3])
{
	float energy[3];
	for (int i = 0; i < options.traces; ++i)
	{
		if (vars->skyInfluences[i] != 0)
		{
			Vec3Scale(options.skyColor, vars->skyInfluences[i], energy);
			GatherSurfaceIncidentEnergyForLightFromDir(energy, compileGlob.radiositySamples[i].direction, out);
		}
	}
	for (uint i = 0; i < vars->directTransportCount; ++i)
	{
		const DirectLightTransport *transport = &vars->directTransport[i];
		GatherSurfaceIncidentEnergyForLightFromDir(transport->energy, transport->direction, out);
	}
	for (uint i = 0; i < vars->bouncedTransportCount; ++i)
	{
		const LightTransfer *transfer = &vars->bouncedTransport[i];
		const LightingSampleVars *source = GetLightingSampleVarsForIndex(transfer->sampleIndex);
		float reflected[3];
		WeightedTraceProduct(reflected, source);
		Vec3Scale(reflected, transfer->weight, energy);
		GatherSurfaceIncidentEnergyForLightFromDir(energy, compileGlob.radiositySamples[transfer->sampleIndex.fields.directionIndex].direction, out);
	}
}

/*
=============
AddSimpleLightmapLighting
=============
*/
void AddSimpleLightmapLighting(const LightingSampleVars *vars, float color[3])
{
	float scaled[3];
	for (int i = 0; i < options.traces; ++i)
		if (vars->skyInfluences[i] != 0.0f)
		{
			Vec3Scale(options.skyColor, vars->skyInfluences[i], scaled);
			AccumulateSimpleDirectionalLight(color, scaled, compileGlob.radiositySamples[i].direction);
		}
	Vec3Add(vars->primaryLightColor, color, color);
	for (uint i = 0; i < vars->directTransportCount; ++i)
	{
		const DirectLightTransport *transport = &vars->directTransport[i];
		AccumulateSimpleDirectionalLight(color, transport->energy, transport->direction);
	}
	for (uint i = 0; i < vars->bouncedTransportCount; ++i)
	{
		const LightTransfer *transfer = &vars->bouncedTransport[i];
		const LightingSampleVars *source = GetLightingSampleVarsForIndex(transfer->sampleIndex);
		float energy[3];
		WeightedTraceProduct(energy, source);
		Vec3Scale(energy, transfer->weight, scaled);
		AccumulateSimpleDirectionalLight(color, scaled, compileGlob.radiositySamples[transfer->sampleIndex.fields.directionIndex].direction);
	}
}

/*
=============
ApplySkyLightingToSampleVars
=============
*/
void ApplySkyLightingToSampleVars(LightingSampleVars *vars)
{
	for (int i = 0; i < options.traces; ++i)
	{
		float cosineWeight = compileGlob.radiositySamples[i].direction[2] * vars->skyInfluences[i];
		float energy[3];
		Vec3Scale(options.skyColor, cosineWeight, energy);
		float *const incident = vars->incidentLight;
		VectorAdd(incident, energy, incident);
		VectorAdd(vars->unscatteredIncidentLight[compileGlob.pingPongDest], energy, vars->unscatteredIncidentLight[compileGlob.pingPongDest]);
	}
}

/*
=============
AddDirectLightTransport
=============
*/
static void AddDirectLightTransport(int thread, const float energy[3], const float direction[3], LightingSampleVars *vars)
{
	vars->directTransport = (DirectLightTransport *)BlockAlloc_Realloc(&compileGlob.transportAllocators[1][thread], vars->directTransport, vars->directTransportCount, 1);
	DirectLightTransport *transport = &vars->directTransport[vars->directTransportCount];
	Vec3Copy(energy, transport->energy);
	Vec3Copy(direction, transport->direction);
	++vars->directTransportCount;
}

/*
=============
AddBouncedLightTransport
=============
*/
static void AddBouncedLightTransport(int thread, WeightedSample *source, LightingSample *destination, int directionIndex, float weight)
{
	vassert(weight >= -1.0e-5f, "(weight) = %g", weight);
	if (weight <= 0)
		return;
	LightingSampleIndex index;
	index.fields.s = source->s;
	index.fields.t = source->t;
	index.fields.lightmapIndex = source->lightmapIndex;
	index.fields.directionIndex = directionIndex;
	LightingSampleVars *vars = destination->vars;
	for (uint i = 0; i < vars->bouncedTransportCount; ++i)
	{
		LightTransfer *transport = &vars->bouncedTransport[i];
		if (transport->sampleIndex.packed == index.packed)
		{
			float oldWeight = transport->weight;
			transport->weight = oldWeight + weight;
			return;
		}
	}
	vars->bouncedTransport = (LightTransfer *)BlockAlloc_Realloc(&compileGlob.transportAllocators[0][thread], vars->bouncedTransport, vars->bouncedTransportCount, 1);
	LightTransfer *transport = &vars->bouncedTransport[vars->bouncedTransportCount];
	transport->sampleIndex = index;
	transport->weight = weight;
	++vars->bouncedTransportCount;
}

/*
=============
AddLightInfluence
=============
*/
static void AddLightInfluence(int thread, LightInfluenceType influence, const float energy[3], const float unscattered[3], const float direction[3], float cosine, const float axis[3][3], float primaryVisibility, LightingSubSample *sample)
{
	LightingSampleVars *vars = sample->sample->vars;
	VectorMA(vars->incidentLight, cosine, energy, vars->incidentLight);
	VectorMA(vars->unscatteredIncidentLight[compileGlob.pingPongDest], cosine, unscattered, vars->unscatteredIncidentLight[compileGlob.pingPongDest]);
	if (influence == LIGHT_INFLUENCE_PRIMARY)
	{
		Vec3Scale(energy, cosine / primaryVisibility, vars->primaryLightColor);
		vars->primaryVisibility[sample->y][sample->x] += primaryVisibility;
	}
	else if (influence == LIGHT_INFLUENCE_DIRECT)
	{
		float localDirection[3];
		localDirection[0] = Vec3Dot(axis[0], direction);
		localDirection[1] = Vec3Dot(axis[1], direction);
		localDirection[2] = Vec3Dot(axis[2], direction);
		AddDirectLightTransport(thread, energy, localDirection, vars);
	}
	else
	{
		VectorAdd(vars->coincidentLight, energy, vars->coincidentLight);
	}
}

/*
=============
FindLightingSamplesAndNormalFromPointInDirWithLength
=============
*/
TraceHitResult FindLightingSamplesAndNormalFromPointInDirWithLength(const float point[3], const float direction[3], float length, bool nearest, WeightedSample *samples, int *sampleCount, float hitPoint[3], float normal[3])
{
	*sampleCount = 0;
	TraceWork trace;
	Vec4Clear(trace.input.start);
	Vec4Clear(trace.input.end);
	Vec4Clear(trace.input.invDelta);
	float start[3], end[3];
	VectorMA(point, 0.125f, direction, start);
	VectorMA(start, length, direction, end);
	TraceSetup(start, end, 0, 0, &trace);
	TraceWorld(&trace);
	if (!trace.out.uniqueHitCount)
		return TRACE_NO_SAMPLE;
	const TraceHit *last = &trace.out.hits[trace.out.uniqueHitCount - 1];
	if (hitPoint)
	{
		Vec3Lerp(start, end, last->fraction, hitPoint);
	}
	if (normal)
		VectorCopy(last->geometry.world->normal, normal);
	const LitTriangle *triangle = last->geometry.world;
	if (triangle->material->material->surfaceFlags & SURF_SKY)
	{
		if (direction[2] < 0)
			return TRACE_NO_SAMPLE;
		if (normal)
		{
			TraceStaticModels(&trace);
			if (trace.out.hits[trace.out.uniqueHitCount - 1].geoType == TRACE_HIT_MODEL_GEO)
				return TRACE_NO_SAMPLE;
		}
		return TRACE_SKY;
	}
	if (Vec3Dot(direction, triangle->normal) >= 0)
	{
		if (!triangle->type)
			SetTriangleType((LitTriangle *)triangle);
		return last->geometry.world->type == 1 ? TRACE_BACKFACE_UNDERGROUND : TRACE_BACKFACE_OTHER;
	}
	WeightedSample *out = samples;
	for (uint hitIndex = 0; hitIndex < (uint)trace.out.uniqueHitCount; ++hitIndex)
	{
		const TraceHit *hit = &trace.out.hits[hitIndex];
		const TraceHitGeo &geometry = hit->geometry;
		const LitTriangle *tri = geometry.world;
		if (tri->lightmapIndex == LIGHTMAP_NONE)
			continue;
		float *uv = start;
		float sourceB = hit->barycentric[0];
		const double b = sourceB, c = hit->barycentric[1];
		Vec2Scale(diskGfxVertices[0][tri->indices[0]].lmapCoord, 1.0f - sourceB - hit->barycentric[1], uv);
		Vec2MA(uv, b, diskGfxVertices[0][tri->indices[1]].lmapCoord, uv);
		Vec2MA(uv, c, diskGfxVertices[0][tri->indices[2]].lmapCoord, uv);
		Vec2Scale(uv, 512.0f, uv);
		float hitWeight = GetHitWeightFromSampleMask(hit->sampleMask);
		if (nearest)
		{
			const LitTriangle *sampleTriangle = geometry.world;
			out->lightmapIndex = sampleTriangle->lightmapIndex;
			out->primaryLightIndex = sampleTriangle->primaryLightIndex;
			int s = (int)RadFloatFloor(uv[0]);
			out->s = ClampLightmapPixel(s);
			int t = (int)RadFloatFloor(uv[1]);
			out->t = ClampLightmapPixel(t);
			out->weight = hitWeight;
			out->sample = GetLightingSample(out->lightmapIndex, out->s, out->t);
			if (out->sample->area > 0)
				++out;
		}
		else
		{
			int s = (int)RadFloatFloor(uv[0]), t = (int)RadFloatFloor(uv[1]);
			float weights[2][2];
			weights[0][1] = uv[0] - s;
			weights[0][0] = 1 - weights[0][1];
			weights[1][1] = uv[1] - t;
			weights[1][0] = 1 - weights[1][1];
			float weightSum = 0;
			WeightedSample *first = out;
			for (int y = 0; y < 2; ++y)
			{
				if (t + y == 512 || weights[1][y] == 0)
					continue;
				for (int x = 0; x < 2; ++x)
				{
					if (s + x == 512 || weights[0][x] == 0)
						continue;
					const LitTriangle *sampleTriangle = geometry.world;
					out->lightmapIndex = sampleTriangle->lightmapIndex;
					out->primaryLightIndex = sampleTriangle->primaryLightIndex;
					out->s = s + x;
					out->t = t + y;
					out->weight = weights[0][x] * weights[1][y];
					out->sample = GetLightingSample(out->lightmapIndex, out->s, out->t);
					if (out->sample->area > 0)
					{
						weightSum += out++->weight;
					}
				}
			}
			if (first != out && weightSum * hitWeight < 0.999f)
			{
				float scale = hitWeight / weightSum;
				for (WeightedSample *sample = first; sample != out; ++sample)
					sample->weight *= scale;
			}
		}
	}
	if (out == samples)
		return TRACE_NO_SAMPLE;
	*sampleCount = out - samples;
	return TRACE_LIGHTING_SAMPLES;
}

/*
=============
FindLightingTransferAtPointInDir
=============
*/
static TraceHitResult FindLightingTransferAtPointInDir(const float point[3], const float basis[3][3], int directionIndex, WeightedSample out[], int *count)
{
	const RadiositySample *sample = &compileGlob.radiositySamples[directionIndex];
	float random[2], square;
	do
	{
		random[0] = rand() * (2.0f / RAND_MAX) - 1.0f;
		random[1] = rand() * (2.0f / RAND_MAX) - 1.0f;
		square = random[0] * random[0] + random[1] * random[1];
	} while (square > 1.0f);
	float radius = sample->radius;
	float local[3];
	local[0] = random[0] * radius + sample->direction[0];
	local[1] = random[1] * radius + sample->direction[1];
	float radiusSquared = local[0] * local[0] + local[1] * local[1];
	if (radiusSquared <= 1.0f)
	{
		float zSquared = 1.0f - radiusSquared;
		local[2] = ::sqrt(zSquared);
	}
	else
	{
		Vec2Normalize(local);
		local[2] = 0.001f;
	}
	bool nearest = options.traceFilter == 1;
	float direction[3];
	Vec3Scale(basis[0], local[0], direction);
	VectorMA(direction, local[1], basis[1], direction);
	VectorMA(direction, local[2], basis[2], direction);
	return FindLightingSamplesAndNormalFromPointInDirWithLength(point, direction, 262144.0f, nearest, out, count, 0, 0);
}

/*
=============
LightTraceAtPoint
=============
*/
static void LightTraceAtPoint(int thread, int primaryLightIndex, int lightIndex, const float point[3], const float cross0[3], const float cross1[3], const float axis[3][3], float weight, float area, LightingSubSample *sample)
{
	float color[3], direction[3], cosine;
	LightInfluenceType influence = PointLightEvaluatePoint(primaryLightIndex, lightIndex - 2, point, cross0, cross1, axis[2], direction, color, &cosine);
	if (influence != LIGHT_INFLUENCE_NONE)
	{
		float energy[3];
		Vec3Scale(color, weight, energy);
		AddLightInfluence(thread, influence, energy, energy, direction, cosine, axis, area, sample);
	}
}

/*
=============
ClampLightmapPixel
=============
*/
inline int ClampLightmapPixel(int value)
{
	if (value >= 511)
		value = 511;
	else if (value <= 0)
		return 0;
	return value;
}

/*
=============
InitialRadiosityRadiusSq
=============
*/
inline float InitialRadiosityRadiusSq(const float direction[3], float edge)
{
	float square = direction[0] * direction[0] + direction[1] * direction[1];
	float radiusSquared = edge - RadFloatSqrt(square);
	return radiusSquared * radiusSquared;
}

/*
=============
RadiositySampleRadius
=============
*/
static float RadiositySampleRadius(int index)
{
	float radiusSquared = InitialRadiosityRadiusSq(compileGlob.radiositySamples[index].direction, 0.999f);
	for (int i = 0; i < options.traces; ++i)
		if (i != index)
		{
			float quarter = 0.25f * Vec2DistanceSq(compileGlob.radiositySamples[index].direction, compileGlob.radiositySamples[i].direction);
			if (radiusSquared > quarter)
				radiusSquared = quarter;
		}
	return RadFloatSqrt(radiusSquared);
}

/*
=============
GenerateRadiositySamples
=============
*/
static void GenerateRadiositySamples()
{
	RadiositySample *samples = new (std::nothrow) RadiositySample[options.traces];
	compileGlob.radiositySamples = samples;
	if (!samples)
		ErrorMsg("Out of memory allocating %i radiosity samples\n", options.traces);
	UniformPointsOnHemisphere(options.traces, samples, sizeof(RadiositySample));
	if (options.traces == 1)
	{
		RadiositySample *firstSample = &compileGlob.radiositySamples[0];
		firstSample->direction[0] = 0;
		firstSample->direction[1] = 0;
	}
	for (int i = 0; i < options.traces; ++i)
		compileGlob.radiositySamples[i].radius = RadiositySampleRadius(i) * options.jitter;
	compileGlob.radiositySampleWeight = 2.0f / options.traces;
}

/*
=============
Radiosity
=============
*/
static void Radiosity(float threshold, int threads)
{
	float firstEnergy = FLT_MAX;
	int bounce = 0;
	for (;;)
	{
		BeginProgress(va("Radiosity bounce %i...", ++bounce));
		float energy = RadiosityStep(threads);
		EndProgress();
		if (bounce == 1)
			firstEnergy = energy;
		else if (energy > firstEnergy + firstEnergy)
		{
			PrintMsg("\n\nAborting radiosity due to a positive feedback loop.\n");
			PrintMsg("This can usually be fixed by changing '-traces' slightly (currently %i).\n", options.traces);
			PrintMsg("Reducing the radiosity scale can also help this (currently %g).\n", options.radiosityScale);
			return;
		}
		if (!(energy > threshold) || bounce + 1 == options.maxBounces)
			return;
	}
}

/*
=============
AddScaledLight
=============
*/
inline void AddScaledLight(float light[3], float weight, const float color[3])
{
	light[0] += weight * color[0];
	light[1] += weight * color[1];
	light[2] += weight * color[2];
}

/*
=============
GatherLightToSample
=============
*/
static void GatherLightToSample(LightingSample *sample, int thread)
{
	LightingSampleVars *vars = sample->vars;
	float *incoming = vars->unscatteredIncidentLight[compileGlob.pingPongDest];
	incoming[2] = incoming[1] = incoming[0] = 0.0f;
	for (uint i = 0; i < vars->bouncedTransportCount; ++i)
	{
		const LightTransfer *transfer = &vars->bouncedTransport[i];
		const LightingSampleVars *source = GetLightingSampleVarsForIndex(transfer->sampleIndex);
		float reflected[3];
		Vec3Mul(source->unscatteredIncidentLight[compileGlob.pingPongSource], source->color, reflected);
		AddScaledLight(incoming, compileGlob.radiositySamples[transfer->sampleIndex.fields.directionIndex].direction[2] * transfer->weight, reflected);
	}
	VectorAdd(vars->incidentLight, incoming, vars->incidentLight);
	float magnitude = (incoming[0] + incoming[1] + incoming[2]) * (1.0f / 3.0f);
	if (compileGlob.threadMaxRadiosity[thread] < magnitude)
		compileGlob.threadMaxRadiosity[thread] = magnitude;
}

/*
=============
RadiosityStep
=============
*/
static float RadiosityStep(int threads)
{
	compileGlob.pingPongSource = compileGlob.pingPongDest;
	compileGlob.pingPongDest = 1 - compileGlob.pingPongDest;
	memset(compileGlob.threadMaxRadiosity, 0, sizeof(compileGlob.threadMaxRadiosity));
	ForEachUsefulLightingSample(GatherLightToSample, threads);
	for (int i = 1; i < threads; ++i)
		if (compileGlob.threadMaxRadiosity[i] > compileGlob.threadMaxRadiosity[0])
			compileGlob.threadMaxRadiosity[0] = compileGlob.threadMaxRadiosity[i];
	return compileGlob.threadMaxRadiosity[0];
}

/*
=============
InitTransportBuffers
=============
*/
static void InitTransportBuffers(int threads)
{
	uint directBytes = (256 * sizeof(DirectLightTransport) * compileGlob.compileLightCount + 0xFFFFF) & ~0xFFFFF;
	uint bouncedBytes = (options.traces * options.traceFilter * 256 * sizeof(LightTransfer) + 0xFFFFF) & ~0xFFFFF;
	uint directItems = directBytes / (sizeof(DirectLightTransport) * 8) * 8;
	uint bouncedItems = bouncedBytes / (sizeof(LightTransfer) * 16) * 16;
	for (int i = 0; i < threads; ++i)
	{
		BlockAlloc_Init(&compileGlob.transportAllocators[1][i], sizeof(DirectLightTransport), 8, 32, directItems);
		BlockAlloc_Init(&compileGlob.transportAllocators[0][i], sizeof(LightTransfer), 16, 256, bouncedItems);
	}
}

/*
=============
Compile
=============
*/
void Compile(int threads)
{
	compileGlob.compileLightCount = GetPointLightCount() + 2;
	InitBasisDirs();
	InitBleeding();
	InitTransportBuffers(threads);
	BuildCollision();
	BeginProgress("Calculating sample areas...");
	SetLightingSampleAreas(threads);
	EndProgress();
	LightingSampleAreasFinished();
	BeginProgress("Getting radiosity color for each sample...");
	SetLightingSampleColors(threads);
	EndProgress();
	BeginProgress("Applying radiosity scale...");
	LightingSampleColorsFinished();
	EndProgress();
	GenerateRadiositySamples();
	if (options.relight && LoadForRelight())
	{
		options.saveRelight = false;
		BeginProgress("Building light transport for light sources...");
	}
	else
	{
		options.relight = false;
		BeginProgress("Building light transport for everything...");
	}
	BuildLightTransfers(threads);
	EndProgress();
	if (options.saveRelight)
		SaveForRelight();
	BeginProgress("Normalizing transport weights...");
	NormalizeLightTransfers(threads);
	EndProgress();
	BeginProgress("Seeding sky light...");
	ApplySkyLighting(threads);
	EndProgress();
	if (options.maxBounces > 1)
		Radiosity(0.001f, threads);
	BeginProgress("Finding lightmap bleeding...");
	FindBleeding(threads);
	EndProgress();
	BeginProgress("Building final lightmaps...");
	BuildFinalLightmaps(threads);
	EndProgress();
	BeginProgress("Calculating ground lighting for static models...");
	CalculateGroundLightingForAllStaticModels();
	EndProgress();
	CalculateLightGrid(threads);
}

/*
=============
SunTraceAtPoint
=============
*/
static void SunTraceAtPoint(int thread, int primaryLightIndex, const float point[3], const float cross0[3], const float cross1[3], const float axis[3][3], float weight, float subAreaX2, LightingSubSample *subSample)
{
	TraceWork trace;
	Vec4Clear(trace.input.start);
	Vec4Clear(trace.input.end);
	Vec4Clear(trace.input.invDelta);
	iassert(subSample);
	iassert(subSample->sample);
	iassert(subSample->sample->vars);
	vassert((subAreaX2 > 0), "(subAreaX2) = %g", subAreaX2);
	float cosine = Vec3Dot(options.sunDirection, axis[2]);
	if (cosine <= 0)
		return;
	int retries = options.sunTraceRetries;
	for (;;)
	{
		float start[3], end[3];
		VectorMA(point, 0.125f, axis[2], start);
		VectorMA(start, 262144.0f, options.sunDirection, end);
		float jitter0 = (float)(rand() / 32767.0 - 0.5);
		float jitter1 = (float)(rand() / 32767.0 - 0.5);
		VectorMA(start, jitter0, cross0, start);
		VectorMA(start, jitter1, cross1, start);
		TraceSetup(start, end, cross0, cross1, &trace);
		TraceWorld(&trace);
		if (trace.out.uniqueHitCount > 0 && (trace.out.hits[trace.out.uniqueHitCount - 1].geometry.world->material->material->surfaceFlags & SURF_SKY))
			break;
		if (!--retries)
			return;
	}
	TraceStaticModels(&trace);
	iassert(trace.out.uniqueHitCount);
	const TraceHit *hit = &trace.out.hits[trace.out.uniqueHitCount - 1];
	float visibility;
	if (hit->geoType == TRACE_HIT_MODEL_GEO)
	{
		if (!hit->geometry.modelFlipped)
			return;
		visibility = 0.01f;
	}
	else
	{
		if (!(hit->geometry.world->material->material->surfaceFlags & SURF_SKY))
			return;
		visibility = GetHitWeightFromSampleMask(hit->sampleMask);
	}
	LightInfluenceType influence = (primaryLightIndex == options.sunPrimaryLightIndex && !options.noPrimaryVis) ? LIGHT_INFLUENCE_PRIMARY : LIGHT_INFLUENCE_DIRECT;
	float energy[3], unscattered[3];
	Vec3Scale(options.sunColor, visibility * weight, energy);
	Vec3Scale(options.sunUnscatteredColor, visibility * weight, unscattered);
	AddLightInfluence(thread, influence, energy, unscattered, options.sunDirection, cosine, axis, visibility * subAreaX2, subSample);
}

/*
=============
FindLightingTransfers
=============
*/
bool FindLightingTransfers(int thread, int model, const float point[3], const float tangent[3], const float binormal[3], const float basis[3][3], float area, float subArea, LightingSubSample *subSample)
{
	LightingSampleVars *vars = subSample->sample->vars;
	iassert(vars != NULL);
	if (options.relight)
		AcquireThreadLock(vars);
	else
	{
		TraceHitResult results[512];
		int sampleCounts[512];
		bool anyUnderground = false, allBlocked = true;
		int i;
		for (i = 0; i < options.traces; ++i)
		{
			results[i] = FindLightingTransferAtPointInDir(point, basis, i, s_workerSamples[thread][i], &sampleCounts[i]);
			if (results[i] == TRACE_BACKFACE_UNDERGROUND)
				anyUnderground = true;
			else if (results[i] > TRACE_BACKFACE_OTHER)
				allBlocked = false;
		}
		if (allBlocked)
			return false;
		if (anyUnderground)
		{
			float shifted[3] = {basis[2][0] * 0.1f + point[0], basis[2][1] * 0.1f + point[1], basis[2][2] * 0.1f + point[2]};
			if (IsPointUnderGround(shifted))
				return false;
		}
		AcquireThreadLock(vars);
		float scale = compileGlob.radiositySampleWeight * area;
		for (i = 0; i < options.traces; ++i)
		{
			if (results[i] == TRACE_SKY)
				vars->skyInfluences[i] += scale;
			else if (results[i] == TRACE_LIGHTING_SAMPLES)
				for (int j = 0; j < sampleCounts[i]; ++j)
				{
					WeightedSample *weighted = &s_workerSamples[thread][i][j];
					float weight = weighted->weight * scale;
					AddBouncedLightTransport(thread, weighted, subSample->sample, i, weight);
				}
		}
	}
	vars->validSubsamples |= 1 << (subSample->x + 2 * subSample->y);
	SunTraceAtPoint(thread, model, point, tangent, binormal, basis, area, subArea, subSample);
	for (int light = 2; light < compileGlob.compileLightCount; ++light)
		LightTraceAtPoint(thread, model, light, point, tangent, binormal, basis, area, subArea, subSample);
	ReleaseThreadLock(vars);
	return true;
}

/*
=============
BlockAlloc_Free
=============
*/
void BlockAlloc_Free(BlockAllocator *allocator, uint count, void *memory)
{
	BlockAlloc_FreeInline(allocator, count, (BlockAllocatorFreeList *)memory);
}
