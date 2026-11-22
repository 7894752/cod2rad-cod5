/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include "lighting.h"
#include "checksum.h"
#include <windows.h>
#include "q_round.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "universal/assertive.h"
#include "universal/com_vector.h"
#include <new.h>
#include "com_math.h"
#include <float.h>
#include "bleeding.h"
#include "cmdline.h"
#include "cmdlib.h"
#include "q_shared.h"
#include "model_headers/com_math.h"
#include "pointlights.h"
#include "geometry.h"

static bool ClampColor(const float[3], float[3]);
static void DecodeNormalFromBytes(int, int, float *const);
static float GetLightingApproximationError(const float (*const)[3], const float *const, const float *const, const float *const);
static void GetColorsForHighlightDir(const float (*const)[3], const float *const, float *const, float *const);
static void GetGradientOfLightingErrorFunctionWithRespectToDir(const float (*const)[3], const float *const, const float *const, const float *const, float *const);
static void GetInitialLightingHighlightDir(const float (*const)[3], float *const);
static void DecodeSecondaryLighting(int, int, int, float *const, float *const, float *const);
static void StoreSimpleLightmapBytes(int, int, int, const float *const);
static void CalculateLightingForBasisDirs(const LightingSampleVars *, float (*const)[3]);
static void CalculateSimpleLightmapLighting(const LightingSampleVars *, float *const);
static void GetBleedFixingLightingForBasisDirs(int, int, int, float (*const)[3]);
static void GetSimpleLightmapBleedFixing(int, int, int, float *const);
static bool GetPrimaryVisibilitySample(const LightingSample *, int, int, int, int, int, float *);
static void NormalizeLightmapSample(int, int, int, int);
static bool CanUseRelightFile(FILE *);
static void ImproveLightingApproximation(const float (*const)[3], float *const, float *const, float *const);
static void GetLightingApproximation(const float (*)[3], float *, float *, float *);
static void StoreLightBytes(int, int, int, const float (*const)[3], const float (*const)[2]);
static void BuildFinalLightmapSample(int, int, int, int);
#define ARRAY_COUNT( array ) (sizeof( array ) / (sizeof( array[0] ) * (sizeof( array ) != 4 || sizeof( array[0] ) <= 4)))






inline float Dot(const float *a, const float *b);
inline float PositiveDot(const float *a, const float *b);
static void ForEachLightingSample(void(*callback)(int, int, int, int), int threads);
inline int ClampNormalByte(int value);
inline int StepNormalY(int encoded, const float gradient[2], double scale);
LightingGlobals lightingGlob;

extern const float lightmapLuminanceWeights[3] = {0.299f, 0.587f, 0.114f};

static uint64 SuppressedSampleIndex(int triangleIndex, int sampleIndex);
static float DiffuseLightFromNormal(const float normal[3]);


static int CompareSuppressedSamples(const void *left, const void *right);
static bool DoesFileFloatHaveExpectedValue(FILE *file, float expected);
static bool DoesFileIntHaveExpectedValue(FILE *file, int expected);
static bool DoesFileBoolHaveExpectedValue(FILE *file, bool expected);
static void InitUsefulSamples(LightingSample *sample, int);
static void CountUsefulSamples(LightingSample *sample, int index);
void PerLightmapCallbackWrapper(int index, int thread);
static void PerLightingSampleCallbackWrapper(int index, int thread);

static byte EncodeNormalComponent(const float *normal, int axis);
void ApplySkyLightingWork(int index, int);
static void GetPrimaryVisibilityFinalValues(const LightingSample *sample, int lightmap, int s, int t, float (*const values)[2]);
static float ClampedLightingDot(const float *a, const float *b);
static void AdjustSampleColor(LightingSample *sample, int);
static void EvaluateSecondaryLighting(const float *base, const float *highlight, const float *highlightDir, const float *normal, float *out);
static int GetMapRelightChecksum();

struct LightingSampleMap
{
	LightingSample samples[LMAP_HEIGHT_MIN][LMAP_WIDTH_MIN];
};
extern float Vec3Max(const float[3]);
extern void ApplySkyLightingToSampleVars(LightingSampleVars *);

static void StoreSimpleLightmapBytes(int lightmap, int s, int t, const float *const color);




/*
=============
Lightmap_WriteBmp

Reconstruction of unknown original code, see docs/RECONSTRUCTION_NOTES.md (R7).
=============
*/
void Lightmap_WriteBmp(const char *filename, const byte *pixels, int width, int height)
{
	FILE *file = fopen(filename, "wb");
	if (!file)
		return;
	int rowBytes = (width * 3 + 3) & ~3;
	BITMAPFILEHEADER fileHeader = {0};
	BITMAPINFOHEADER infoHeader = {0};
	fileHeader.bfType = 0x4d42;
	fileHeader.bfOffBits = sizeof(fileHeader) + sizeof(infoHeader);
	fileHeader.bfSize = fileHeader.bfOffBits + rowBytes * height;
	infoHeader.biSize = sizeof(infoHeader);
	infoHeader.biWidth = width;
	infoHeader.biHeight = height;
	infoHeader.biPlanes = 1;
	infoHeader.biBitCount = 24;
	infoHeader.biSizeImage = rowBytes * height;
	fwrite(&fileHeader, sizeof(fileHeader), 1, file);
	fwrite(&infoHeader, sizeof(infoHeader), 1, file);
	for (int row = height - 1; row >= 0; --row)
	{
		fwrite(pixels + row * width * 3, rowBytes, 1, file);
	}
	fclose(file);
}

/*
=============
DecodeNormalFromBytes
=============
*/
static void DecodeNormalFromBytes(int x, int y, float *const normal)
{
	normal[0] = x * (4.0f / 255.0f) - 2.0;
	normal[1] = y * (4.0f / 255.0f) - 2.0;
	float r = normal[0] * normal[0] + normal[1] * normal[1];
	float scale = normal[2] = 1.0f / ::sqrt((float)(r + 1.0));
	normal[0] *= scale;
	normal[1] *= scale;
}

/*
=============
EncodeNormalComponent
=============
*/
static byte EncodeNormalComponent(const float *normal, int axis)
{
	float value = normal[axis] / normal[2] * 0.25f + 0.5f;
	return EncodeFloatInByte(value);
}

/*
=============
RegisterLightmap
=============
*/
void RegisterLightmap(int lmapIndex)
{
	iassert(lmapIndex != LIGHTMAP_NONE);
	++lmapIndex;
	if (lightingGlob.lmapCount < lmapIndex)
		lightingGlob.lmapCount = lmapIndex;
}

/*
=============
InitLightingSamples
=============
*/
void InitLightingSamples()
{
	iassert(lightingGlob.lmapDefs == NULL);
	iassert(lightingGlob.lmapCount >= 0);
	lightingGlob.lmapDefs = (LightingSample *)new (std::nothrow) LightingSampleMap[lightingGlob.lmapCount];
	if (!lightingGlob.lmapDefs)
		ErrorMsg("Couldn't allocate %g MB for lightmap data in %i lightmaps\n", lightingGlob.lmapCount * 6.0, lightingGlob.lmapCount);
	memset(lightingGlob.lmapDefs, 0, sizeof(LightingSampleMap) * lightingGlob.lmapCount);
	int mapCount = lightingGlob.lmapCount;
	int lightCount = GetPointLightCount();
	lightingGlob.numPointLightsPlusTwo = lightCount + 2;
	numLightBytes = 12 * (LMAP_WIDTH_MIN * LMAP_HEIGHT_MIN) * mapCount;
	lightingGlob.threadLastSuppressed[0] = -1;
	lightingGlob.threadLastSuppressed[1] = -1;
	lightingGlob.threadLastSuppressed[2] = -1;
	lightingGlob.threadLastSuppressed[3] = -1;
	lightingGlob.suppressedRangeCount = 0;
}

/*
=============
GetLightingSampleVarsForIndex
=============
*/
extern "C" LightingSampleVars *GetLightingSampleVarsForIndex(LightingSampleIndex index)
{
	LightingSample *sample = GetLightingSample(
	    index.fields.lightmapIndex, index.fields.s, index.fields.t);
	iassert(sample->vars);
	return sample->vars;
}

/*
=============
GetLightingSample
=============
*/
LightingSample *GetLightingSample(int lmapIndex, int s, int t)
{
	bcassert(lmapIndex, lightingGlob.lmapCount);
	bcassert(s, LMAP_WIDTH_MIN);
	bcassert(t, LMAP_HEIGHT_MIN);
	return lightingGlob.lmapDefs + ((lmapIndex * LMAP_HEIGHT_MIN + t) * LMAP_WIDTH_MIN + s);
}

/*
=============
GetLightingSubSample
=============
*/
void GetLightingSubSample(int lightmap, float u, float v, LightingSubSample *out)
{
	int s = (int)RadFloatFloor(u);
	int t = (int)RadFloatFloor(v);
	out->x = s & 1;
	out->y = t & 1;
	out->sample = GetLightingSample(lightmap, s / 2, t / 2);
}

/*
=============
PerUsefulLightingSampleCallbackWrapper
=============
*/
static void PerUsefulLightingSampleCallbackWrapper(int index, int thread)
{
	LightingSample *sample = &lightingGlob.lmapDefs[index];
	if (sample->area != 0.0f)
		lightingGlob.usefulSampleCallback(sample, thread);
}

/*
=============
PerLightingSampleCallbackWrapper
=============
*/
static void PerLightingSampleCallbackWrapper(int index, int thread)
{
	int lightmap = index / (LMAP_WIDTH_MIN * LMAP_HEIGHT_MIN);
	index %= LMAP_WIDTH_MIN * LMAP_HEIGHT_MIN;
	lightingGlob.sampleCoordCallback(lightmap, index % LMAP_WIDTH_MIN, index / LMAP_WIDTH_MIN, thread);
}

/*
=============
ForEachUsefulLightingSample
=============
*/
void ForEachUsefulLightingSample(void(*callback)(LightingSample *, int), int threads)
{
	lightingGlob.usefulSampleCallback = callback;
	ForEachQuantum(lightingGlob.lmapCount * LMAP_WIDTH_MIN * LMAP_HEIGHT_MIN, PerUsefulLightingSampleCallbackWrapper, threads);
}

/*
=============
ForEachLightingSample
=============
*/
static void ForEachLightingSample(void(*callback)(int, int, int, int), int threads)
{
	lightingGlob.sampleCoordCallback = callback;
	ForEachQuantum(lightingGlob.lmapCount * LMAP_WIDTH_MIN * LMAP_HEIGHT_MIN, PerLightingSampleCallbackWrapper, threads);
}

/*
=============
PerLightmapCallbackWrapper
=============
*/
void PerLightmapCallbackWrapper(int index, int thread)
{
	lightingGlob.wholeLightmapCallback(lightingGlob.lmapDefs + index * (LMAP_WIDTH_MIN * LMAP_HEIGHT_MIN), index, thread);
}

/*
=============
CountUsefulSamples
=============
*/
static void CountUsefulSamples(LightingSample *sample, int index)
{
	++lightingGlob.usefulSampleCount;
}

/*
=============
InitUsefulSamples
=============
*/
static void InitUsefulSamples(LightingSample *sample, int)
{
	iassert(sample->vars == NULL);
	sample->vars = &lightingGlob.sampleVars[lightingGlob.usefulSampleCount];
	sample->vars->skyInfluences = lightingGlob.skyInfluenceArray + lightingGlob.usefulSampleCount * options.traces;
	++lightingGlob.usefulSampleCount;
}

/*
=============
LightingSampleAreasFinished
=============
*/
void LightingSampleAreasFinished()
{
	lightingGlob.totalSampleCount = lightingGlob.lmapCount * LMAP_WIDTH_MIN * LMAP_HEIGHT_MIN;
	lightingGlob.usefulSampleCallback = CountUsefulSamples;
	ForEachQuantum(lightingGlob.totalSampleCount, PerUsefulLightingSampleCallbackWrapper, 1);
	lightingGlob.sampleVars = new (std::nothrow) LightingSampleVars[lightingGlob.usefulSampleCount];
	int bytes = (int)sizeof(LightingSampleVars) * lightingGlob.usefulSampleCount;
	if (!lightingGlob.sampleVars)
		ErrorMsg("Couldn't allocate %.2g MB for %i useful lighting samples", bytes / (1024.0 * 1024.0), lightingGlob.usefulSampleCount);
	memset(lightingGlob.sampleVars, 0, bytes);
	lightingGlob.skyInfluenceArray = new (std::nothrow) float[options.traces * lightingGlob.usefulSampleCount];
	bytes = (int)sizeof(float) * options.traces * lightingGlob.usefulSampleCount;
	if (!lightingGlob.skyInfluenceArray)
		ErrorMsg("Couldn't allocate %.2g MB for sky influences on %i useful lighting samples", bytes / (1024.0 * 1024.0), lightingGlob.usefulSampleCount);
	memset(lightingGlob.skyInfluenceArray, 0, bytes);
	lightingGlob.usefulSampleCount = 0;
	ForEachUsefulLightingSample(InitUsefulSamples, 1);
}

/*
=============
AdjustSampleColor
=============
*/
static void AdjustSampleColor(LightingSample *sample, int)
{
	if (sample->vars)
	{
		float *color = sample->vars->color;
		float maximum = Vec3Max(color);
		if (maximum != 0.0f)
			Vec3Scale(color, I_fmin(0.99f / maximum, options.radiosityScale), sample->vars->color);
	}
}

/*
=============
LightingSampleColorsFinished
=============
*/
void LightingSampleColorsFinished()
{
	ForEachUsefulLightingSample(AdjustSampleColor, options.threads);
}

/*
=============
InitBasisDirs
=============
*/
void InitBasisDirs()
{
	lightingGlob.basisDirCount = options.basisDirCount;
	lightingGlob.basisDirs = new (std::nothrow) float[lightingGlob.basisDirCount][3];
	if (!lightingGlob.basisDirs)
		ErrorMsg("Out of memory allocating %i lighting basis directions", lightingGlob.basisDirCount);
	float step = 0.5f / lightingGlob.basisDirCount;
	float radius = 0.5 * step;
	float x = 0.0f, y = 1.0f;
	for (uint i = 0; i < lightingGlob.basisDirCount; i++)
	{
		lightingGlob.basisDirs[i][0] = radius * y;
		lightingGlob.basisDirs[i][1] = radius * x;
		lightingGlob.basisDirs[i][2] = RadFloatSqrt(1.0f - radius * radius);
		radius += step;
		float oldx = x;
		x = x * -0.7373689f - y * 0.6754903f;
		y = y * -0.7373689f - oldx * -0.6754903f;
	}
}

/*
=============
Degamma
=============
*/
float Degamma(float color)
{
	return ::pow(color, options.gamma);
}

/*
=============
DegammaColor
=============
*/
void DegammaColor(float *const color)
{
	color[0] = Degamma(color[0]);
	color[1] = Degamma(color[1]);
	color[2] = Degamma(color[2]);
}

/*
=============
GammaCorrect
=============
*/
float GammaCorrect(float color)
{
	if (color <= 0.0f)
		return 0.0f;
	float reciprocalGamma = 1.0f / options.gamma;
	return ::pow(color, reciprocalGamma);
}

/*
=============
GammaCorrectColor
=============
*/
void GammaCorrectColor(float color[3])
{
	color[0] = GammaCorrect(color[0]);
	color[1] = GammaCorrect(color[1]);
	color[2] = GammaCorrect(color[2]);
}

/*
=============
WeightedTraceProduct
=============
*/
void WeightedTraceProduct(float *dst, const LightingSampleVars *src)
{
	Vec3Mul(src->incidentLight, src->color, dst);
}

/*
=============
GatherSurfaceIncidentEnergyForLightFromDir
=============
*/
void GatherSurfaceIncidentEnergyForLightFromDir(const float energy[3], const float direction[3], float out[][3])
{
	for (uint i = 0; i < lightingGlob.basisDirCount; i++)
	{
		float cosine = Dot(lightingGlob.basisDirs[i], direction);
		if (cosine > 0.0f)
			Vec3Mad(out[i], cosine, energy, out[i]);
	}
}

/*
=============
AccumulateSimpleDirectionalLight
=============
*/
void AccumulateSimpleDirectionalLight(float color[3], const float energy[3], const float direction[3])
{
	float cosine = direction[2];
	if (cosine > 0.0f)
		Vec3Mad(color, cosine, energy, color);
}

/*
=============
ForEachLightmap
=============
*/
static void ForEachLightmap(void(*callback)(LightingSample *, int, int), int threads)
{
	lightingGlob.wholeLightmapCallback = callback;
	ForEachQuantum(lightingGlob.lmapCount, PerLightmapCallbackWrapper, threads);
}

/*
=============
EncodeFloatInByte
=============
*/
byte EncodeFloatInByte(float f)
{
	if (f <= 0.0f)
		return 0;
	if (f >= 1.0f)
		return 255;
	return (byte)RoundToInt(f * 255.0f);
}

/*
=============
DiffuseLightFromNormal
=============
*/
static float DiffuseLightFromNormal(const float normal[3])
{
	return normal[2] * 0.5 + 0.5;
}

/*
=============
ClampedLightingDot
=============
*/
static float ClampedLightingDot(const float *a, const float *b)
{
	return PositiveDot(a, b);
}

/*
=============
Dot
=============
*/
inline float Dot(const float *a, const float *b)
{
	return Vec3Dot(a, b);
}

/*
=============
GetLightingApproximationError
=============
*/
static float GetLightingApproximationError(const float (*const colors)[3], const float *const base, const float *const highlight, const float *const direction)
{
	float error = 0.0f;
	for (uint i = 0; i < lightingGlob.basisDirCount; i++)
	{
		float diffuse = lightingGlob.basisDirs[i][2] * 0.5f + 0.5f;
		float direct = ClampedLightingDot(lightingGlob.basisDirs[i], direction);
		float approximation[3] = {base[0] * diffuse + highlight[0] * direct, base[1] * diffuse + highlight[1] * direct, base[2] * diffuse + highlight[2] * direct};
		float difference[3];
		Vec3Sub(colors[i], approximation, difference);
		error += Dot(difference, difference);
	}
	return error;
}

/*
=============
ClampColor
=============
*/
static bool ClampColor(const float input[3], float output[3])
{
	bool clipped = false;
	if (input[0] < 0.0f)
	{
		output[0] = 0.0f;
		clipped = true;
	}
	else if (input[0] > 1.0f)
	{
		output[0] = 1.0f;
		clipped = true;
	}
	else
	{
		output[0] = input[0];
	}
	if (input[1] < 0.0f)
	{
		output[1] = 0.0f;
		clipped = true;
	}
	else if (input[1] > 1.0f)
	{
		output[1] = 1.0f;
		clipped = true;
	}
	else
	{
		output[1] = input[1];
	}
	if (input[2] < 0.0f)
	{
		output[2] = 0.0f;
		clipped = true;
	}
	else if (input[2] > 1.0f)
	{
		output[2] = 1.0f;
		clipped = true;
	}
	else
	{
		output[2] = input[2];
	}
	return clipped;
}

/*
=============
ClampDotToMinimum
=============
*/
inline float ClampDotToMinimum(float value, float minimum)
{
	float difference = value - minimum;
	return difference >= 0.0f ? value : minimum;
}

/*
=============
PositiveDot
=============
*/
inline float PositiveDot(const float *a, const float *b)
{
	float value = Dot(a, b);
	return ClampDotToMinimum(value, 0.0f);
}

/*
=============
StoreClampedComponent
=============
*/
inline void StoreClampedComponent(float value, float low, float high, float &out)
{
	if (value < low)
	{
		out = low;
		return;
	}
	if (value > high)
	{
		out = high;
		return;
	}
	out = value;
}

/*
=============
GetColorsForHighlightDir
=============
*/
static void GetColorsForHighlightDir(const float (*const colors)[3], const float *const direction, float *const base, float *const highlight)
{
	float aa = 0.0f, ab = 0.0f, bb = 0.0f;
	float ay[3] = {0, 0, 0};
	float by[3];
	by[0] = 0.0f;
	for (int k = 1; k < 3; ++k)
		by[k] = 0.0f;
	for (uint i = 0; i < lightingGlob.basisDirCount; i++)
	{
		float a = 0.5f * lightingGlob.basisDirs[i][2] + 0.5f;
		float b = PositiveDot(lightingGlob.basisDirs[i], direction);
		aa += a * a;
		ab += a * b;
		bb += b * b;
		const float *color = colors[i];
		Vec3Mad(ay, a, color, ay);
		Vec3Mad(by, b, color, by);
	}
	float det = aa * bb - ab * ab;
	if (det == 0.0f)
	{
		Vec3Set(base, 0.0f, 0.0f, 0.0f);
		Vec3Set(highlight, 0.0f, 0.0f, 0.0f);
		return;
	}
	float inverse = 1.0f / det;
	float first[3], second[3];
	for (int j = 0; j < 3; j++)
	{
		first[j] = (ay[j] * bb - by[j] * ab) * inverse;
		second[j] = (by[j] * aa - ay[j] * ab) * inverse;
	}
	if (ClampColor(second, highlight))
	{
		float negative = -ab;
		for (int j = 0; j < 3; j++)
			first[j] = ay[j] + negative * highlight[j];
		float scale = 1.0f / aa;
		for (int j = 0; j < 3; j++)
			first[j] *= scale;
	}
	if (ClampColor(first, base))
	{
		float negative = -ab;
		for (int j = 0; j < 3; j++)
			second[j] = by[j] + negative * base[j];
		float scale = 1.0f / bb;
		for (int j = 0; j < 3; j++)
			second[j] *= scale;
		const float black = 0.0f, white = 1.0f;
		for (int channel = 0; channel < 3; ++channel)
			StoreClampedComponent(second[channel], black, white, highlight[channel]);
	}
}

/*
=============
EvaluateSecondaryLighting
=============
*/
static void EvaluateSecondaryLighting(const float *base, const float *highlight, const float *highlightDir, const float *normal, float *out)
{
	float diffuse = DiffuseLightFromNormal(normal);
	float direct = ClampedLightingDot(normal, highlightDir);
	out[0] = highlight[0] * direct + base[0] * diffuse;
	out[1] = highlight[1] * direct + base[1] * diffuse;
	out[2] = highlight[2] * direct + base[2] * diffuse;
}

/*
=============
GetGradientOfLightingErrorFunctionWithRespectToDir
=============
*/
static void GetGradientOfLightingErrorFunctionWithRespectToDir(const float (*const colors)[3], const float *const base, const float *const highlight, const float *const direction, float *const gradient)
{
	float sum[2] = {0.0f, 0.0f};
	for (uint i = 0; i < lightingGlob.basisDirCount; i++)
	{
		const float *color = colors[i];
		const float *normal = lightingGlob.basisDirs[i];
		float difference[3];
		float approximation[3];
		EvaluateSecondaryLighting(base, highlight, direction, normal, approximation);
		Vec3Sub(color, approximation, difference);
		const float &green = difference[1];
		float error = highlight[1] * green + highlight[0] * difference[0] + highlight[2] * difference[2];
		float along = -Dot(direction, normal);
		float tangent[2];
		tangent[0] = normal[0] + direction[0] * along;
		tangent[1] = normal[1] + direction[1] * along;
		sum[0] += error * tangent[0];
		sum[1] += error * tangent[1];
	}
	float scale = 2.0f * direction[2];
	gradient[0] = sum[0] * scale;
	gradient[1] = sum[1] * scale;
}

/*
=============
GetInitialLightingHighlightDir
=============
*/
void GetInitialLightingHighlightDir(const float (*colors)[3], float *direction)
{
	const uint count = lightingGlob.basisDirCount;
	float brightness[256];
	for (uint i = 0; i < count; i++)
		brightness[i] = colors[i][0] + colors[i][1] + colors[i][2];
	float total = 0.0f, weight = 0.0f;
	const float (*directions)[3] = lightingGlob.basisDirs;
	for (uint i = 0; i < count; i++)
	{
		float w = 0.5f * directions[i][2] + 0.5f;
		total += brightness[i] * w;
		weight += w;
	}
	total /= weight;
	Vec3Set(direction, 0.0f, 0.0f, 0.0f);
	for (uint i = 0; i < count; i++)
	{
		const float *normal = directions[i];
		float z = normal[2];
		float w = 0.5f * z + 0.5f;
		brightness[i] -= total * w;
		float value = brightness[i];
		Vec3Mad(direction, value, normal, direction);
	}
	Vec3Normalize(direction);
}

/*
=============
DecodeSecondaryLighting
=============
*/
static void DecodeSecondaryLighting(int lightmap, int s, int t, float *const base, float *const highlight, float *const normal)
{
	const LightmapPixel *p = &diskLightmapPixels[(lightmap * (3 * LMAP_HEIGHT_MIN) + t) * LMAP_WIDTH_MIN + s];
	base[2] = p->b * (1.0f / 255.0f);
	base[1] = p->g * (1.0f / 255.0f);
	base[0] = p->r * (1.0f / 255.0f);
	byte encodedX = p->a;
	p += LMAP_WIDTH_MIN * LMAP_HEIGHT_MIN;
	highlight[2] = p->b * (1.0f / 255.0f);
	highlight[1] = p->g * (1.0f / 255.0f);
	highlight[0] = p->r * (1.0f / 255.0f);
	DecodeNormalFromBytes(encodedX, p->a, normal);
}

/*
=============
StoreSimpleLightmapBytes
=============
*/
static void StoreSimpleLightmapBytes(int lightmap, int s, int t, const float *const color)
{
	int bytes = (lightmap + 1) * LMAP_WIDTH_MIN * LMAP_HEIGHT_MIN * 3;
	if (numSimpleLightmapBytes < bytes)
		numSimpleLightmapBytes = bytes;
	int pixel = ((lightmap * LMAP_HEIGHT_MIN + t) * LMAP_WIDTH_MIN + s) * 3;
	simpleLightmapBytes[pixel] = EncodeFloatInByte(color[2]);
	simpleLightmapBytes[pixel + 1] = EncodeFloatInByte(color[1]);
	simpleLightmapBytes[pixel + 2] = EncodeFloatInByte(color[0]);
}

/*
=============
ClampNormalByte
=============
*/
inline int ClampNormalByte(int value)
{
	if (value >= 255)
		value = 255;
	else if (value <= 0)
		return 0;
	return value;
}

/*
=============
StepNormalY
=============
*/
inline int StepNormalY(int encoded, const float gradient[2], double scale)
{
	int coordinate = encoded + RoundToInt(gradient[1] * scale);
	if (coordinate >= 255)
		return 255;
	int clampedCoordinate = coordinate;
	if (coordinate <= 0)
		clampedCoordinate = 0;
	return clampedCoordinate;
}

/*
=============
ImproveLightingApproximation
=============
*/
void ImproveLightingApproximation(const float (*colors)[3], float *base, float *highlight, float *direction)
{
	float error = GetLightingApproximationError(colors, base, highlight, direction);
	if (error == 0.0f)
		return;
	int encodedX = EncodeNormalComponent(direction, 0);
	int encodedY = EncodeNormalComponent(direction, 1);
	int step = 4;
	for (;;)
	{
		float gradient[2];
		GetGradientOfLightingErrorFunctionWithRespectToDir(colors, base, highlight, direction, gradient);
		float largest = I_fmax((float)fabs(gradient[0]), (float)fabs(gradient[1]));
		int x, y;
		float nextDirection[3], nextBase[3], nextHighlight[3], nextError;
		for (;;)
		{
			double scale = step / largest;
			x = ClampNormalByte(encodedX + RoundToInt(gradient[0] * scale));
			y = StepNormalY(encodedY, gradient, scale);
			DecodeNormalFromBytes(x, y, nextDirection);
			GetColorsForHighlightDir(colors, nextDirection, nextBase, nextHighlight);
			nextError = GetLightingApproximationError(colors, nextBase, nextHighlight, nextDirection);
			if (nextError < error)
				break;
			step /= 2;
			if (!step)
				return;
		}
		Vec3Copy(nextBase, base);
		Vec3Copy(nextHighlight, highlight);
		Vec3Copy(nextDirection, direction);
		encodedX = x;
		encodedY = y;
		error = nextError;
	}
}

/*
=============
GetLightingApproximation
=============
*/
static void GetLightingApproximation(const float (*colors)[3], float *base, float *highlight, float *direction)
{
	GetInitialLightingHighlightDir(colors, direction);
	GetColorsForHighlightDir(colors, direction, base, highlight);
	ImproveLightingApproximation(colors, base, highlight, direction);
}

/*
=============
StoreLightBytes
=============
*/
static void StoreLightBytes(int lightmap, int s, int t, const float (*const colors)[3], const float (*const primaryVisibility)[2])
{
	float base[3], highlight[3], direction[3];
	LightmapPixel *pixel = &diskLightmapPixels[(lightmap * (3 * LMAP_HEIGHT_MIN) + t) * LMAP_WIDTH_MIN + s];
	GetLightingApproximation(colors, base, highlight, direction);
	pixel->b = EncodeFloatInByte(base[2]);
	pixel->g = EncodeFloatInByte(base[1]);
	pixel->r = EncodeFloatInByte(base[0]);
	pixel->a = EncodeNormalComponent(direction, 0);
	pixel += LMAP_WIDTH_MIN * LMAP_HEIGHT_MIN;
	pixel->b = EncodeFloatInByte(highlight[2]);
	pixel->g = EncodeFloatInByte(highlight[1]);
	pixel->r = EncodeFloatInByte(highlight[0]);
	pixel->a = EncodeNormalComponent(direction, 1);
	byte *primary = lightBytes + (lightmap * 3 + 2) * LMAP_WIDTH_MAX * LMAP_HEIGHT_MAX + 2 * (t * LMAP_WIDTH_MAX + s);
	for (int y = 0; y < 2; y++)
	{
		for (int x = 0; x < 2; x++)
			*primary++ = EncodeFloatInByte(primaryVisibility[y][x]);
		primary += LMAP_WIDTH_MAX - 2;
	}
}

/*
=============
ReadLightmapSample_Secondary
=============
*/
void ReadLightmapSample_Secondary(int lightmap, int s, int t, const float *const normal, float *const out)
{
	float base[3], highlight[3], direction[3];
	DecodeSecondaryLighting(lightmap, s, t, base, highlight, direction);
	EvaluateSecondaryLighting(base, highlight, direction, normal, out);
}

/*
=============
ReadLightmapSample_Primary
=============
*/
float ReadLightmapSample_Primary(int lightmap, int s, int t)
{
	const byte *pixels = lightBytes + (lightmap * 3 + 2) * LMAP_WIDTH_MAX * LMAP_HEIGHT_MAX + 2 * (t * LMAP_WIDTH_MAX + s);
	int intensity = 0;
	for (int rows = 2; rows; pixels += LMAP_WIDTH_MAX, --rows)
	{
		intensity += pixels[0];
		intensity += pixels[1];
	}
	return intensity * (1.0f / 1020.0f);
}

/*
=============
AdjustLightingContrast
=============
*/
void AdjustLightingContrast(int sampleCount, int baseIndex, float colors[][3])
{
	float intensity[256];
	iassert(sampleCount > 0 && sampleCount <= ARRAY_COUNT( intensity ));
	iassert((baseIndex >= 0 && baseIndex < sampleCount) || baseIndex == -1);
	float minimum = FLT_MAX, maximum = -FLT_MAX;
	const float lumaWeights[3] = {0.299f, 0.587f, 0.114f};
	for (int i = 0; i < sampleCount; i++)
	{
		intensity[i] = Dot(colors[i], lumaWeights);
		if (intensity[i] < minimum)
			minimum = intensity[i];
		if (intensity[i] > maximum)
			maximum = intensity[i];
	}
	float pivot;
	if (baseIndex == -1)
		pivot = (maximum + minimum) * 0.5f;
	else
		pivot = intensity[baseIndex];
	float contrast = maximum - minimum;
#if defined(_DEBUG) || defined(RELEASE_ASSERTS)
	if (!(contrast >= 0.0f))
		Assert_MyHandler(__FILE__, __LINE__, ASSERT_TYPE_SANITY, "%s\n\t%s", "contrast >= 0.0f",
		                 va("%g: %g <= %g", contrast, minimum, maximum));
#endif
	if (contrast == 0.0f || contrast >= 0.5f)
		return;
	float scale = ::pow(2.0f * contrast, -options.contrastGain);
	for (int i = 0; i < sampleCount; i++)
	{
		float *color = colors[i];
		const float &sample = intensity[i];
		float &green = color[1];
		float value = (sample - pivot) * scale + pivot;
		if (value <= 0.0f)
		{
			Vec3Set(color, 0.0f, 0.0f, 0.0f);
		}
		else
		{
			float (&outputRow)[3] = colors[i];
			const float sampleValue = sample;
			float factor = value / sampleValue;
			colors[i][0] = outputRow[0] * factor;
			green = color[1] * factor;
			color[2] *= factor;
		}
	}
}

/*
=============
CalculateLightingForBasisDirs
=============
*/
void CalculateLightingForBasisDirs(const LightingSampleVars *vars, float (*colors)[3])
{
	for (uint i = 0; i < lightingGlob.basisDirCount; i++)
	{
		Vec3Add(vars->coincidentLight, options.ambientColor, colors[i]);
	}
	AddLightingForBasisDirs(vars, colors);
	for (uint i = 0; i < lightingGlob.basisDirCount; i++)
		GammaCorrectColor(colors[i]);
	AdjustLightingContrast(lightingGlob.basisDirCount, 0, colors);
}

/*
=============
CalculateSimpleLightmapLighting
=============
*/
static void CalculateSimpleLightmapLighting(const LightingSampleVars *vars, float *const color)
{
	for (int i = 0; i < 3; i++)
		color[i] = vars->coincidentLight[i] + options.ambientColor[i];
	AddSimpleLightmapLighting(vars, color);
	GammaCorrectColor(color);
	float colors[1][3];
	Vec3Copy(color, colors[0]);
	AdjustLightingContrast(1, 0, colors);
	Vec3Copy(colors[0], color);
}

/*
=============
GetBleedFixingLightingForBasisDirs
=============
*/
static void GetBleedFixingLightingForBasisDirs(int lightmap, int s, int t, float (*colors)[3])
{
	float neighborColors[256][3];
	memset(colors, 0, lightingGlob.basisDirCount * sizeof(vec3_t));
	float weight = 0.0f;
	int x0 = s - 1 >= 0 ? s - 1 : 0;
	int y0 = t - 1 >= 0 ? t - 1 : 0;
	int x1 = s + 1 <= 511 ? s + 1 : 511;
	int y1 = t + 1 <= 511 ? t + 1 : 511;
	for (int y = y0; y <= y1; y++)
		for (int x = x0; x <= x1; x++)
		{
			if (x == s && y == t)
				continue;
			LightingSample *sample = GetLightingSample(lightmap, x, y);
			if (!sample->vars || !sample->vars->validSubsamples)
				continue;
			float w = Lmap_GetBleedWeight_Secondary(lightmap, s, t, x, y);
			if (w == 0.0f)
				continue;
			weight += w;
			CalculateLightingForBasisDirs(sample->vars, neighborColors);
			for (uint i = 0; i < lightingGlob.basisDirCount; i++)
			{
				Vec3Mad(colors[i], w, neighborColors[i], colors[i]);
			}
		}
	if (weight != 0.0f && weight != 1.0f)
	{
		float scale = 1.0f / weight;
		for (uint i = 0; i < lightingGlob.basisDirCount; i++)
		{
			Vec3Scale(colors[i], scale, colors[i]);
		}
	}
}

/*
=============
GetSimpleLightmapBleedFixing
=============
*/
static void GetSimpleLightmapBleedFixing(int lightmap, int s, int t, float *const color)
{
	color[0] = color[1] = color[2] = 0.0f;
	float weight = 0.0f;
	int x0 = s - 1 >= 0 ? s - 1 : 0;
	int y0 = t - 1 >= 0 ? t - 1 : 0;
	int x1 = s + 1 <= 511 ? s + 1 : 511;
	int y1 = t + 1 <= 511 ? t + 1 : 511;
	for (int y = y0; y <= y1; y++)
		for (int x = x0; x <= x1; x++)
		{
			if (x == s && y == t)
				continue;
			LightingSample *sample = GetLightingSample(lightmap, x, y);
			if (!sample->vars || !sample->vars->validSubsamples)
				continue;
			float w = Lmap_GetBleedWeight_SimpleLightmap(lightmap, s, t, x, y);
			if (w == 0.0f)
				continue;
			weight += w;
			float neighbor[3];
			CalculateSimpleLightmapLighting(sample->vars, neighbor);
			Vec3Mad(color, w, neighbor, color);
		}
	if (weight == 0.0f || weight == 1.0f)
		return;
	float scale = 1.0f / weight;
	Vec3Scale(color, scale, color);
}

/*
=============
GetPrimaryVisibilitySample
=============
*/
bool GetPrimaryVisibilitySample(const LightingSample *sample, int lightmap, int lmapS, int lmapT, int subS, int subT, float *visibility)
{
	bcassert(lmapS, LMAP_WIDTH_MIN);
	bcassert(lmapT, LMAP_HEIGHT_MIN);
	if (sample->vars && (sample->vars->validSubsamples & (1 << (subS + 2 * subT))))
	{
		*visibility = sample->vars->primaryVisibility[subT][subS];
		return true;
	}
	*visibility = 0.0f;
	float weight = 0.0f;
	lmapS = 2 * lmapS + subS;
	lmapT = 2 * lmapT + subT;
	int x0 = lmapS - 1 >= 0 ? lmapS - 1 : 0;
	int y0 = lmapT - 1 >= 0 ? lmapT - 1 : 0;
	int x1 = lmapS + 1 <= 1023 ? lmapS + 1 : 1023;
	int y1 = lmapT + 1 <= 1023 ? lmapT + 1 : 1023;
	for (int y = y0; y <= y1; y++)
		for (int x = x0; x <= x1; x++)
		{
			if (x == lmapS && y == lmapT)
				continue;
			int subX = x % 2, subY = y % 2;
			const LightingSample *neighbor = GetLightingSample(lightmap, x / 2, y / 2);
			if (!neighbor->vars || !(neighbor->vars->validSubsamples & (1 << (subX + 2 * subY))))
				continue;
			float w = Lmap_GetBleedWeight_Primary(lightmap, lmapS, lmapT, x, y);
			if (w == 0.0f)
				continue;
			weight += w;
			// Only the denominator is weighted.
			*visibility += neighbor->vars->primaryVisibility[subY][subX];
		}
	if (weight == 0.0f)
		return false;
	*visibility /= weight;
	return true;
}

/*
=============
GetPrimaryVisibilityFinalValues
=============
*/
static void GetPrimaryVisibilityFinalValues(const LightingSample *sample, int lightmap, int s, int t, float (*const values)[2])
{
	bool valid[2][2];
	float sum = 0.0f;
	int validCount = 0;
	for (int y = 0; y < 2; ++y)
		for (int x = 0; x < 2; ++x)
		{
			valid[y][x] = GetPrimaryVisibilitySample(sample, lightmap, s, t, x, y, &values[y][x]);
			sum += values[y][x];
			validCount += valid[y][x];
		}
	if (validCount && validCount != 4)
	{
		float average = sum / validCount;
		for (int y = 0; y < 2; ++y)
			for (int x = 0; x < 2; ++x)
				if (!valid[y][x])
					values[y][x] = average;
	}
}

/*
=============
NormalizeLightmapSample
=============
*/
static void NormalizeLightmapSample(int lightmap, int s, int t, int thread)
{
	LightingSample *sample = GetLightingSample(lightmap, s, t);
	if (!sample->vars || !sample->vars->validSubsamples)
		return;
	if (sample->area <= 0.0f)
	{
		sample->vars->validSubsamples = 0;
		return;
	}
	float scale = 1.0f / sample->area;
	LightingSampleVars *vars = sample->vars;
	Vec3Scale(vars->incidentLight, scale, vars->incidentLight);
	Vec3Scale(sample->vars->unscatteredIncidentLight[0], scale, sample->vars->unscatteredIncidentLight[0]);
	Vec3Scale(sample->vars->coincidentLight, scale, sample->vars->coincidentLight);
	for (int i = 0; i < options.traces; ++i)
		sample->vars->skyInfluences[i] *= scale;
	for (uint i = 0; i < sample->vars->directTransportCount; i++)
	{
		float *energy = sample->vars->directTransport[i].energy;
		for (int channel = 0; channel < 3; ++channel)
			energy[channel] *= scale;
	}
	for (uint i = 0; i < sample->vars->bouncedTransportCount; i++)
		sample->vars->bouncedTransport[i].weight *= scale;
	for (int y = 0; y < 2; y++)
		for (int x = 0; x < 2; x++)
		{
			if (sample->vars->validSubsamples & (1 << (x + 2 * y)))
			{
				if (sample->subarea[y][x] <= 0.0f)
					sample->vars->validSubsamples &= ~(1 << (x + 2 * y));
				else
					sample->vars->primaryVisibility[y][x] /= sample->subarea[y][x];
			}
		}
}

/*
=============
NormalizeLightTransfers
=============
*/
void NormalizeLightTransfers(int threads)
{
	ForEachLightingSample(NormalizeLightmapSample, threads);
}

/*
=============
InitBleeding
=============
*/
void InitBleeding()
{
	Lmap_InitBilinearBleeding(lightingGlob.lmapCount);
}

/*
=============
FindBleeding
=============
*/
void FindBleeding(int threads)
{
	Lmap_FindBilinearBleeding(threads);
}

/*
=============
ApplySkyLightingWork
=============
*/
void ApplySkyLightingWork(int index, int)
{
	ApplySkyLightingToSampleVars(&lightingGlob.sampleVars[index]);
}

/*
=============
ApplySkyLighting
=============
*/
void ApplySkyLighting(int threads)
{
	ForEachQuantum(lightingGlob.usefulSampleCount, ApplySkyLightingWork, threads);
}

/*
=============
GetMapRelightChecksum
=============
*/
static int GetMapRelightChecksum()
{
	return Com_BlockChecksum32(diskGfxVertices[0], sizeof(GfxWorldVertex) * diskVertCount[0]);
}

/*
=============
SaveForRelight
=============
*/
void SaveForRelight()
{
	char filename[256];
	strcpy(filename, options.mapFilename);
	StripExtension(filename);
	strcat(filename, ".radtrans");
	FILE *file = fopen(filename, "wb");
	if (!file)
		return;
	int version = 3;
	fwrite(&version, 4, 1, file);
	fwrite(&lightingGlob.totalSampleCount, 4, 1, file);
	fwrite(&lightingGlob.usefulSampleCount, 4, 1, file);
	fwrite(&options.traces, 4, 1, file);
	fwrite(&options.superSample, 4, 1, file);
	fwrite(&options.traceFilter, 4, 1, file);
	fwrite(&options.jitter, 4, 1, file);
	fwrite(&options.modelShadows, 1, 1, file);
	int triangles = GetTriangleCount();
	fwrite(&triangles, 4, 1, file);
	int checksum = GetMapRelightChecksum();
	fwrite(&checksum, 4, 1, file);
	fwrite(&lightingGlob.suppressedRangeCount, 4, 1, file);
	fwrite(lightingGlob.suppressedRanges, sizeof(SuppressedSampleRange), lightingGlob.suppressedRangeCount, file);
	fwrite(lightingGlob.skyInfluenceArray, sizeof(float), lightingGlob.usefulSampleCount * options.traces, file);
	for (int i = 0; i < lightingGlob.usefulSampleCount; i++)
	{
		const LightingSampleVars *vars = &lightingGlob.sampleVars[i];
		fwrite(&vars->bouncedTransportCount, 4, 1, file);
		fwrite(vars->bouncedTransport, sizeof(LightTransfer), vars->bouncedTransportCount, file);
	}
	fclose(file);
}

/*
=============
DoesFileBoolHaveExpectedValue
=============
*/
static bool DoesFileBoolHaveExpectedValue(FILE *file, bool expected)
{
	bool value;
	fread(&value, 1, 1, file);
	return value == expected;
}

/*
=============
DoesFileIntHaveExpectedValue
=============
*/
static bool DoesFileIntHaveExpectedValue(FILE *file, int expected)
{
	int value;
	fread(&value, 4, 1, file);
	return value == expected;
}

/*
=============
DoesFileFloatHaveExpectedValue
=============
*/
static bool DoesFileFloatHaveExpectedValue(FILE *file, float expected)
{
	float value;
	fread(&value, 4, 1, file);
	return value == expected;
}

/*
=============
CanUseRelightFile
=============
*/
bool CanUseRelightFile(FILE *file)
{
	if (!DoesFileIntHaveExpectedValue(file, 3))
		return false;
	if (!DoesFileIntHaveExpectedValue(file, lightingGlob.totalSampleCount))
		return false;
	if (!DoesFileIntHaveExpectedValue(file, lightingGlob.usefulSampleCount))
		return false;
	if (!DoesFileIntHaveExpectedValue(file, options.traces))
		return false;
	if (!DoesFileIntHaveExpectedValue(file, options.superSample))
		return false;
	if (!DoesFileIntHaveExpectedValue(file, options.traceFilter))
		return false;
	if (!DoesFileFloatHaveExpectedValue(file, options.jitter))
		return false;
	if (!DoesFileBoolHaveExpectedValue(file, options.modelShadows))
		return false;
	if (!DoesFileIntHaveExpectedValue(file, GetTriangleCount()))
		return false;
	if (DoesFileIntHaveExpectedValue(file, GetMapRelightChecksum()))
		return true;
	return false;
}

/*
=============
CompareSuppressedSamples
=============
*/
static int CompareSuppressedSamples(const void *left, const void *right)
{
	const SuppressedSampleRange *a = (const SuppressedSampleRange *)left;
	const SuppressedSampleRange *b = (const SuppressedSampleRange *)right;
	uint64 first, second;
	memcpy(&first, &a->key, sizeof(first));
	memcpy(&second, &b->key, sizeof(second));
	return first < second ? -1 : 1;
}

/*
=============
LoadForRelight
=============
*/
bool LoadForRelight()
{
	char filename[256];
	strcpy(filename, options.mapFilename);
	StripExtension(filename);
	strcat(filename, ".radtrans");
	FILE *file = fopen(filename, "rb");
	if (!file)
		return false;
	if (!CanUseRelightFile(file))
	{
		fclose(file);
		return false;
	}
	PrintMsg("----------------------------------------\nLoading saved light transport for sky and radiosity...\n");
	fread(&lightingGlob.suppressedRangeCount, 4, 1, file);
	if (!lightingGlob.suppressedRangeCount)
		lightingGlob.suppressedRanges = 0;
	else
	{
		lightingGlob.suppressedRanges = (SuppressedSampleRange *)malloc(sizeof(SuppressedSampleRange) * lightingGlob.suppressedRangeCount);
		if (!lightingGlob.suppressedRanges)
			ErrorMsg("Out of memory loading relight file");
		fread(lightingGlob.suppressedRanges, sizeof(SuppressedSampleRange), lightingGlob.suppressedRangeCount, file);
		qsort(lightingGlob.suppressedRanges, lightingGlob.suppressedRangeCount, sizeof(SuppressedSampleRange), CompareSuppressedSamples);
	}
	fread(lightingGlob.skyInfluenceArray, sizeof(float), lightingGlob.usefulSampleCount * options.traces, file);
	for (int i = 0; i < lightingGlob.usefulSampleCount; i++)
	{
		LightingSampleVars *vars = &lightingGlob.sampleVars[i];
		fread(&vars->bouncedTransportCount, 4, 1, file);
		if (!vars->bouncedTransportCount)
			vars->bouncedTransport = 0;
		else
		{
			vars->bouncedTransport = new (std::nothrow) LightTransfer[vars->bouncedTransportCount];
			if (!vars->bouncedTransport)
				ErrorMsg("Out of memory loading relight file");
			fread(vars->bouncedTransport, sizeof(LightTransfer), vars->bouncedTransportCount, file);
		}
	}
	fclose(file);
	return true;
}

/*
=============
SuppressedSampleIndex
=============
*/
static uint64 SuppressedSampleIndex(int triangleIndex, int sampleIndex)
{
	return ((uint64)triangleIndex << 32) | (uint64)sampleIndex;
}

/*
=============
WasSuppressedLightingSubSample
=============
*/
bool WasSuppressedLightingSubSample(int triangleIndex, int sampleIndex)
{
	uint64 index = SuppressedSampleIndex(triangleIndex, sampleIndex);
	int first = 0, last = lightingGlob.suppressedRangeCount;
	while (first < last)
	{
		int middle = (first + last) / 2;
		if (index < lightingGlob.suppressedRanges[middle].key)
			last = middle;
		else if (index >= lightingGlob.suppressedRanges[middle].key + lightingGlob.suppressedRanges[middle].count)
			first = middle + 1;
		else
			return true;
	}
	return false;
}

/*
=============
RememberSuppressedLightingSubSample
=============
*/
void RememberSuppressedLightingSubSample(int thread, int triangleIndex, int sampleIndex)
{
	AcquireThreadLock(&lightingGlob.suppressedRangeCount);
	uint64 key = SuppressedSampleIndex(triangleIndex, sampleIndex);
	int last = lightingGlob.threadLastSuppressed[thread];
	if (last >= 0)
	{
		SuppressedSampleRange *prevSuppressed = &lightingGlob.suppressedRanges[last];
		iassert(prevSuppressed->key + prevSuppressed->count <= key);
		if (prevSuppressed->key + prevSuppressed->count == key)
		{
			++prevSuppressed->count;
			ReleaseThreadLock(&lightingGlob.suppressedRangeCount);
			return;
		}
	}
	if (!(lightingGlob.suppressedRangeCount & 1023))
	{
		lightingGlob.suppressedRanges = (SuppressedSampleRange *)realloc(lightingGlob.suppressedRanges, (lightingGlob.suppressedRangeCount + 1024) * sizeof(SuppressedSampleRange));
		if (!lightingGlob.suppressedRanges)
			ErrorMsg("Out of memory for %i suppressed lighting samples", lightingGlob.suppressedRangeCount + 1024);
	}
	lightingGlob.threadLastSuppressed[thread] = lightingGlob.suppressedRangeCount;
	lightingGlob.suppressedRanges[lightingGlob.suppressedRangeCount].key = key;
	lightingGlob.suppressedRanges[lightingGlob.suppressedRangeCount].count = 1;
	lightingGlob.suppressedRangeCount++;
	ReleaseThreadLock(&lightingGlob.suppressedRangeCount);
}

/*
=============
BuildFinalLightmapSample
=============
*/
static void BuildFinalLightmapSample(int lightmap, int s, int t, int thread)
{
	float colors[256][3], simple[3], visibility[2][2];
	LightingSample *sample = GetLightingSample(lightmap, s, t);
	if (sample->vars && sample->vars->validSubsamples)
	{
		CalculateLightingForBasisDirs(sample->vars, colors);
		CalculateSimpleLightmapLighting(sample->vars, simple);
	}
	else
	{
		GetBleedFixingLightingForBasisDirs(lightmap, s, t, colors);
		GetSimpleLightmapBleedFixing(lightmap, s, t, simple);
	}
	GetPrimaryVisibilityFinalValues(sample, lightmap, s, t, visibility);
	StoreLightBytes(lightmap, s, t, colors, visibility);
	StoreSimpleLightmapBytes(lightmap, s, t, simple);
}

/*
=============
BuildFinalLightmaps
=============
*/
void BuildFinalLightmaps(int threads)
{
	ForEachLightingSample(BuildFinalLightmapSample, threads);
}

/*
=============
Lighting_ProbeBitmapNames

Reconstruction of unknown original code, see docs/RECONSTRUCTION_NOTES.md (R6).
=============
*/
void Lighting_ProbeBitmapNames(const char **out)
{
	out[0] = "simplelm_%d.bmp";
	out[1] = "primarylm_%d.bmp";
	out[2] = "secondarylm_0_%d.bmp";
	out[3] = "secondarylm_1_%d.bmp";
}
