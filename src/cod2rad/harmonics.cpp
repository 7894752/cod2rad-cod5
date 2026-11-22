/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
// Spherical harmonics: normalization constants and the associated Legendre recurrence.
#include <math.h>
#include <stdio.h>
#include <new>
#include <windows.h>
#include "q_round.h"
#include "universal/assertive.h"
#include "cmdline.h"


#define M_PI 3.14159265358979323846f

// Note: the entries for 15! and 16! are a factor of ten low.
static const double factorial[17] = {
	1.0, 1.0, 2.0, 6.0, 24.0, 120.0, 720.0, 5040.0, 40320.0, 362880.0, 3628800.0, 39916800.0, 479001600.0, 6227020800.0, 87178291200.0, 130767436800.0, 2092278988800.0};

static const double oddFactorial[9] = {
	1.0, 1.0, 3.0, 15.0, 105.0, 945.0, 10395.0, 135135.0, 2027025.0};

/*
=============
HarmonicNormalization

Real spherical harmonics (R. Green, "Spherical Harmonic Lighting: The Gritty Details", GDC 2003).
=============
*/
static double HarmonicNormalization(int degree, int order, double solidAngle)
{
	return sqrt((2 * degree + 1) * factorial[degree - order] / (solidAngle * factorial[degree + order]));
}

/*
=============
AssociatedLegendre
=============
*/
static double AssociatedLegendre(int degree, int order, double x)
{
	double diagonal = oddFactorial[order];
	if (order > 0)
	{
		const double radialSquared = 1.0 - x * x;
		if (order & 1)
			diagonal *= sqrt(radialSquared);
		for (int i = 2; i < order; i += 2)
			diagonal *= radialSquared;
	}
	if (degree == order)
		return diagonal;

	double previous = diagonal;
	double current = (2 * order + 1) * x * diagonal;
	for (int l = order + 2; l <= degree; ++l)
	{
		const double next = ((2 * l - 1) * x * current - (l + order - 1) * previous) / (l - order);
		previous = current;
		current = next;
	}
	return current;
}

/*
=============
HarmonicBasis
=============
*/
static float HarmonicBasis(int degree, int order, double solidAngle, double phi, double z)
{
	const int m = order < 0 ? -order : order;
	const double scale = HarmonicNormalization(degree, m, solidAngle);
	const double polynomial = AssociatedLegendre(degree, m, z);
	if (order == 0)
		return (float)(scale * polynomial);
	const double angular = order > 0 ? cos(order * phi) : sin(m * phi);
	return (float)(sqrt(2.0) * scale * angular * polynomial);
}

enum
{
	HSH_COEFF_COUNT_MEM = 9,
	SH_COEFF_COUNT_MEM = 81
};

static float (*AllocHemisphericalBasis(const float (*dirs)[3], int count))[HSH_COEFF_COUNT_MEM]
{
	float (*out)[HSH_COEFF_COUNT_MEM] = new (std::nothrow) float[count][HSH_COEFF_COUNT_MEM];
	if (!out)
		ErrorMsg("Couldn't allocate %i bytes for %i hemispherical harmonic basis vectors",
		      count * HSH_COEFF_COUNT_MEM * sizeof(float), count);
	out[0][0] = 0.0f;
	for (int i = 0; i < count; ++i)
	{
		const double z = 2.0 * dirs[i][2] - 1.0;
		const double phi = atan2(dirs[i][1], dirs[i][0]);
		int coeffIndex = 0;
		for (int degree = 0; degree < 3; ++degree)
			for (int order = -degree; order <= degree; ++order)
				out[i][coeffIndex++] = HarmonicBasis(degree, order, 2 * M_PI, phi, z);
		iassert(coeffIndex == HSH_COEFF_COUNT_MEM);
	}
	return out;
}

static float (*AllocSphericalBasis(const float (*dirs)[3], int count))[SH_COEFF_COUNT_MEM]
{
	float (*out)[SH_COEFF_COUNT_MEM] = new (std::nothrow) float[count][SH_COEFF_COUNT_MEM];
	if (!out)
		ErrorMsg("Couldn't allocate %i bytes for %i hemispherical harmonic basis vectors",
		      count * SH_COEFF_COUNT_MEM * sizeof(float), count);
	out[0][0] = 0.0f;
	for (int i = 0; i < count; ++i)
	{
		const double z = dirs[i][2];
		const double phi = atan2(dirs[i][1], dirs[i][0]);
		int coeffIndex = 0;
		for (int degree = 0; degree < 9; ++degree)
			for (int order = -degree; order <= degree; ++order)
				out[i][coeffIndex++] = HarmonicBasis(degree, order, 4 * M_PI, phi, z);
		iassert(coeffIndex == SH_COEFF_COUNT_MEM);
	}
	return out;
}

int bmpFileIndex;

/*
=============
WriteBitmapHeaders

Reconstruction of unknown original code, see docs/RECONSTRUCTION_NOTES.md (R8).
=============
*/
static void WriteBitmapHeaders(FILE *fp, int width, int height)
{
	BITMAPFILEHEADER file = {0};
	BITMAPINFOHEADER info = {0};
	file.bfType = 0x4d42;
	file.bfOffBits = sizeof(file) + sizeof(info);
	file.bfSize = file.bfOffBits + width * height * 3;
	info.biSize = sizeof(info);
	info.biWidth = width;
	info.biHeight = height;
	info.biPlanes = 1;
	info.biBitCount = 24;
	info.biCompression = BI_RGB;
	fwrite(&file, sizeof(file), 1, fp);
	fwrite(&info, sizeof(info), 1, fp);
}

/*
=============
WriteHarmonicBitmap
=============
*/
void WriteHarmonicBitmap(const unsigned char *pixels, int width, int height)
{
	char path[1024];
	sprintf(path, "zz_%04i.bmp", bmpFileIndex);
	FILE *fp = fopen(path, "wb");
	if (!fp)
		return;
	++bmpFileIndex;
	WriteBitmapHeaders(fp, width, height);
	fwrite(pixels, width * height, 3, fp);
	fclose(fp);
}

/*
=============
WriteHarmonicBitmap
=============
*/
void WriteHarmonicBitmap(const float (*pixels)[3], int width, int height)
{
	char path[1024];
	sprintf(path, "zz_%04i.bmp", bmpFileIndex);
	FILE *fp = fopen(path, "wb");
	if (!fp)
		return;
	++bmpFileIndex;
	WriteBitmapHeaders(fp, width, height);
	for (int i = 0; i < width * height; ++i)
	{
		unsigned char bgr[3];
		for (int j = 2; j >= 0; --j)
		{
			const float value = pixels[i][j];
			const float clamped = value < 0.0f ? 0.0f : value > 1.0f ? 1.0f : value;
			bgr[2 - j] = (unsigned char)RoundToInt(clamped * 255.0f);
		}
		fwrite(bgr, sizeof(bgr), 1, fp);
	}
	fclose(fp);
}
