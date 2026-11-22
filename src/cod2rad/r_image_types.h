/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef R_IMAGE_TYPES_H
#define R_IMAGE_TYPES_H
#include <stddef.h>
typedef unsigned char byte;
enum GfxImageFileFlags
{
	IMG_FLAG_NOPICMIP = 0x1,
	IMG_FLAG_NOMIPMAPS = 0x2,
	IMG_FLAG_CUBEMAP = 0x4,
	IMG_FLAG_VOLMAP = 0x8,
	IMG_FLAG_DYNAMIC = 0x10000,
	IMG_FLAG_RENDER_TARGET = 0x20000,
	IMG_FLAG_SYSTEMMEM = 0x40000
};

enum GfxImageFileFormat
{
	IMG_FORMAT_BITMAP_RGBA = 1,
	IMG_FORMAT_BITMAP_RGB = 2,
	IMG_FORMAT_BITMAP_LUMINANCE_ALPHA = 3,
	IMG_FORMAT_BITMAP_LUMINANCE = 4,
	IMG_FORMAT_BITMAP_ALPHA = 5,
	IMG_FORMAT_WAVELET_RGBA = 6,
	IMG_FORMAT_WAVELET_RGB = 7,
	IMG_FORMAT_WAVELET_LUMINANCE_ALPHA = 8,
	IMG_FORMAT_WAVELET_LUMINANCE = 9,
	IMG_FORMAT_WAVELET_ALPHA = 10,
	IMG_FORMAT_DXT1 = 11,
	IMG_FORMAT_DXT3 = 12,
	IMG_FORMAT_DXT5 = 13,
	IMG_FORMAT_RGB565 = 15,
	IMG_FORMAT_RGB5A3 = 16
};

struct GfxRawPixel
{
	unsigned char r;
	unsigned char g;
	unsigned char b;
	unsigned char a;
};

enum
{
	GFX_RAW_IMAGE_NAME_CAPACITY = 64
};

struct GfxRawImage
{
	char name[GFX_RAW_IMAGE_NAME_CAPACITY];
	int blendMode;
	bool hasAlpha;
	int width;
	int height;
	GfxRawPixel *pixels;
};

struct GfxImageFileHeader
{
	char tag[3];
	unsigned char version;
	unsigned char format;
	unsigned char flags;
	short dimensions[3];
	int fileSizeForPicmip[4];
};

union ddscolor_t
{
	struct
	{
		unsigned short b : 5;
		unsigned short g : 6;
		unsigned short r : 5;
	} c;
	unsigned short rgb;
};

struct DdsBlock_Dxt1_t
{
	ddscolor_t color0;
	ddscolor_t color1;
	unsigned char bits[4];
};

struct DdsBlock_Dxt3_t
{
	unsigned char alpha[8];
	DdsBlock_Dxt1_t color;
};

struct DdsBlock_Dxt5_t
{
	unsigned char alpha[8];
	DdsBlock_Dxt1_t color;
};

struct WaveletDecode
{
	unsigned short value;
	unsigned short bit;
	const unsigned char *data;
	int width;
	int height;
	int channels;
	int bpp;
	int mipLevel;
	bool dataInitialized;
};

bool Image_ValidateHeader(GfxImageFileHeader *file, const char *path);
void Image_GetRawPixels(const char *, GfxRawImage *);

#endif
