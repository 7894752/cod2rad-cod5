/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "r_image_types.h"
#include "q_round.h"
#include "com_memory.h"
#include <string.h>
#include "r_image_wavelet.h"
#include "com_files.h"


enum
{
	IMAGE_MIN_DIMENSION = 1,
	IMAGE_FACE_COUNT = 1,
	IMAGE_CUBEMAP_FACE_COUNT = 6,
	DXT_BLOCK_DIMENSION = 4,
	DXT_BLOCK_SHIFT = 2,
	DXT_BLOCK_ROUNDING_BIAS = DXT_BLOCK_DIMENSION - 1,
	DXT3_ALPHA_NIBBLE_MASK = 0xF,
	DXT3_ALPHA_NIBBLE_SCALE = 17
};


inline int Image_GetMipDimension(int dimension, int mipLevel);
inline int Image_GetFaceCount(unsigned char imageFlags);
static void Image_CopyBitmapData(GfxRawImage *image, GfxImageFileHeader *imageFile, unsigned char *imageData);
static int Image_CountMipmapsForFile(GfxImageFileHeader *file);
static void Image_DecodeWavelet(GfxRawImage *image, GfxImageFileHeader *file, byte *data, int bytesPerPixel);
static void Image_DecodeBitmap(GfxRawImage *image, GfxImageFileHeader *imageFile, unsigned char *imageData, int bytesPerPixel);
static void Image_DecompressDxt1_Internal(DdsBlock_Dxt1_t *block, GfxRawImage *image, int x, int y, bool fourColors);
static void Image_DecompressDxt1(byte *data, GfxRawImage *image, int x, int y);
static void Image_DecompressDxt3(byte *data, GfxRawImage *image, int x, int y);
static void Image_DecompressDxt5(unsigned char *block, GfxRawImage *image, int x, int y);
static void Image_CopyDxtcData(GfxRawImage *image, GfxImageFileHeader *imageFile, unsigned char *imageData);
static void Image_DecodeDxtc(GfxRawImage *image, GfxImageFileHeader *imageFile, unsigned char *imageData, int bytesPerBlock);
void Image_FreeRawPixels(GfxRawImage *image);

/*
=============
Image_CopyBitmapData
=============
*/
static void Image_CopyBitmapData(GfxRawImage *image, GfxImageFileHeader *imageFile, unsigned char *imageData)
{
	int pixelCount = imageFile->dimensions[1] * imageFile->dimensions[0];
	GfxRawPixel *pixel = image->pixels;


	switch (imageFile->format)
	{
	case IMG_FORMAT_BITMAP_RGBA:
	case IMG_FORMAT_WAVELET_RGBA:
		while (pixelCount)
		{
			pixel->r = imageData[2];
			pixel->g = imageData[1];
			pixel->b = imageData[0];
			pixel->a = imageData[3];
			imageData += 4;
			++pixel;
			--pixelCount;
		}
		break;
	case IMG_FORMAT_BITMAP_RGB:
	case IMG_FORMAT_WAVELET_RGB:
		while (pixelCount)
		{
			pixel->r = imageData[2];
			pixel->g = imageData[1];
			pixel->b = imageData[0];
			pixel->a = 255;
			imageData += 3;
			++pixel;
			--pixelCount;
		}
		break;
	case IMG_FORMAT_BITMAP_LUMINANCE_ALPHA:
	case IMG_FORMAT_WAVELET_LUMINANCE_ALPHA:
		while (pixelCount)
		{
			pixel->r = imageData[0];
			pixel->g = imageData[0];
			pixel->b = imageData[0];
			pixel->a = imageData[1];
			imageData += 2;
			++pixel;
			--pixelCount;
		}
		break;
	case IMG_FORMAT_BITMAP_LUMINANCE:
	case IMG_FORMAT_WAVELET_LUMINANCE:
		while (pixelCount)
		{
			pixel->r = imageData[0];
			pixel->g = imageData[0];
			pixel->b = imageData[0];
			pixel->a = 255;
			++imageData;
			++pixel;
			--pixelCount;
		}
		break;
	case IMG_FORMAT_BITMAP_ALPHA:
	case IMG_FORMAT_WAVELET_ALPHA:
		while (pixelCount)
		{
			pixel->r = 0;
			pixel->g = 0;
			pixel->b = 0;
			pixel->a = *imageData++;
			++pixel;
			--pixelCount;
		}
		break;
	case IMG_FORMAT_RGB565:
		while (pixelCount)
		{
			pixel->r = (imageData[0] & 0xf8) | (imageData[0] >> 5);
			pixel->g = (imageData[0] << 5) | (((imageData[0] & 6) | ((imageData[1] >> 2) & 0x38)) >> 1);
			pixel->b = (imageData[1] << 3) | ((imageData[1] >> 2) & 7);
			pixel->a = 0;
			++pixel;
			--pixelCount;
		}
		break;
	case IMG_FORMAT_RGB5A3:
		while (pixelCount)
		{
			unsigned char red, green, blue, alpha;
			// The high bit selects opaque RGB555 or translucent A3RGB4.
			if (imageData[0] & 0x80)
			{
				red = (imageData[0] & 0x7c) << 1;
				green = (imageData[0] << 6) | ((imageData[1] >> 2) & 0x38);
				blue = imageData[1] << 3;
				alpha = 255;
				red |= red >> 5;
				green |= green >> 5;
				blue |= blue >> 5;
			}
			else
			{
				alpha = (imageData[0] & 0x70) << 1;
				red = imageData[0] << 4;
				green = imageData[1] & 0xf0;
				blue = imageData[1] << 4;
				alpha |= (alpha >> 3) | (alpha >> 6);
				red |= red >> 4;
				green |= green >> 4;
				blue |= blue >> 4;
			}
			pixel->r = red;
			pixel->g = green;
			pixel->b = blue;
			pixel->a = alpha;
			++pixel;
			--pixelCount;
		}
		break;
	default:
		break;
	}
}

/*
=============
Image_GetMipDimension
=============
*/
inline int Image_GetMipDimension(int dimension, int mipLevel)
{
	int mipDimension = dimension >> mipLevel;
	return mipDimension <= IMAGE_MIN_DIMENSION ? IMAGE_MIN_DIMENSION : mipDimension;
}

/*
=============
Image_CountMipmapsForFile
=============
*/
static int Image_CountMipmapsForFile(GfxImageFileHeader *file)
{
	int count = 1;
	if (!(file->flags & IMG_FLAG_NOMIPMAPS))
	{
		int width = file->dimensions[0], height = file->dimensions[1];
		while (width > 1 || height > 1)
		{
			width = Image_GetMipDimension(width, 1);
			height = Image_GetMipDimension(height, 1);
			++count;
		}
	}
	return count;
}

/*
=============
Image_GetFaceCount
=============
*/
inline int Image_GetFaceCount(unsigned char imageFlags)
{
	return imageFlags & IMG_FLAG_CUBEMAP ? IMAGE_CUBEMAP_FACE_COUNT : IMAGE_FACE_COUNT;
}

/*
=============
Image_DecodeWavelet
=============
*/
static void Image_DecodeWavelet(GfxRawImage *image, GfxImageFileHeader *file, byte *data, int bytesPerPixel)
{
	WaveletDecode decoder;
	decoder.value = 0;
	decoder.bit = 0;
	decoder.width = file->dimensions[0];
	decoder.height = file->dimensions[1];
	decoder.mipLevel = Image_CountMipmapsForFile(file) - 1;
	decoder.channels = bytesPerPixel;
	decoder.bpp = bytesPerPixel;
	decoder.dataInitialized = false;
	int faceCount = Image_GetFaceCount(file->flags);
	unsigned int fullBytes = bytesPerPixel * file->dimensions[0] * file->dimensions[1];
	byte *current[6], *buffers[6], *previous[6];
	for (int face = 0; face < faceCount; ++face)
	{
		current[face] = 0;
		buffers[face] = (byte *)Hunk_AllocateTempMemoryInternal(fullBytes);
	}
	decoder.data = data;
	for (; decoder.mipLevel >= 0; --decoder.mipLevel)
	{
		int width = Image_GetMipDimension(decoder.width, decoder.mipLevel);
		int height = Image_GetMipDimension(decoder.height, decoder.mipLevel);
		int levelBytes = bytesPerPixel * width * height;
		for (int face = 0; face < faceCount; ++face)
		{
			previous[face] = current[face];
			current[face] = buffers[face] + (fullBytes - levelBytes);
			Wavelet_DecompressLevel(previous[face], current[face], &decoder);
			if (!face && !decoder.mipLevel)
				Image_CopyBitmapData(image, file, current[face]);
		}
	}
	for (int face = faceCount - 1; face >= 0; --face)
		Hunk_FreeTempMemory(buffers[face]);
}

/*
=============
Image_DecodeBitmap
=============
*/
static void Image_DecodeBitmap(GfxRawImage *image, GfxImageFileHeader *imageFile, unsigned char *imageData, int bytesPerPixel)
{
	int face;
	int faceCount;
	int mipLevel;

	faceCount = Image_GetFaceCount(imageFile->flags);
	for (mipLevel = Image_CountMipmapsForFile(imageFile) - 1; mipLevel >= 0; --mipLevel)
	{
		int width = Image_GetMipDimension(imageFile->dimensions[0], mipLevel);
		int height = Image_GetMipDimension(imageFile->dimensions[1], mipLevel);
		for (face = 0; face < faceCount; ++face)
		{
			if (!face && !mipLevel)
				Image_CopyBitmapData(image, imageFile, imageData);
			imageData += bytesPerPixel * width * height;
		}
	}
}

/*
=============
Image_DecompressDxt1_Internal
=============
*/
static void Image_DecompressDxt1_Internal(DdsBlock_Dxt1_t *block, GfxRawImage *image, int x, int y, bool fourColors)
{
	float red[2], green[2], blue[2];
	red[0] = block->color0.c.r * (1.0f / 32.0f);
	green[0] = block->color0.c.g * (1.0f / 64.0f);
	blue[0] = block->color0.c.b * (1.0f / 32.0f);
	red[1] = block->color1.c.r * (1.0f / 32.0f);
	green[1] = block->color1.c.g * (1.0f / 64.0f);
	blue[1] = block->color1.c.b * (1.0f / 32.0f);
	GfxRawPixel colors[4];
	if (!fourColors && block->color0.rgb <= block->color1.rgb)
	{
		colors[0].r = RoundToInt(red[0] * 255.0f);
		colors[0].g = RoundToInt(green[0] * 255.0f);
		colors[0].b = RoundToInt(blue[0] * 255.0f);
		colors[0].a = 255;
		colors[1].r = RoundToInt(red[1] * 255.0f);
		colors[1].g = RoundToInt(green[1] * 255.0f);
		colors[1].b = RoundToInt(blue[1] * 255.0f);
		colors[1].a = 255;
		colors[2].r = RoundToInt(red[1] * 127.5f + red[0] * 127.5f);
		colors[2].g = RoundToInt(green[1] * 127.5f + green[0] * 127.5f);
		colors[2].b = RoundToInt(blue[1] * 127.5f + blue[0] * 127.5f);
		colors[2].a = 255;
		colors[3].r = 0;
		colors[3].g = 0;
		colors[3].b = 0;
		colors[3].a = 0;
	}
	else
	{
		colors[0].r = RoundToInt(red[0] * 255.0f);
		colors[0].g = RoundToInt(green[0] * 255.0f);
		colors[0].b = RoundToInt(blue[0] * 255.0f);
		colors[0].a = 255;
		colors[1].r = RoundToInt(red[1] * 255.0f);
		colors[1].g = RoundToInt(green[1] * 255.0f);
		colors[1].b = RoundToInt(blue[1] * 255.0f);
		colors[1].a = 255;
		colors[2].r = RoundToInt(red[1] * 85.0f + red[0] * 170.0f);
		colors[2].g = RoundToInt(green[1] * 85.0f + green[0] * 170.0f);
		colors[2].b = RoundToInt(blue[1] * 85.0f + blue[0] * 170.0f);
		colors[2].a = 255;
		colors[3].r = RoundToInt(red[1] * 170.0f + red[0] * 85.0f);
		colors[3].g = RoundToInt(green[1] * 170.0f + green[0] * 85.0f);
		colors[3].b = RoundToInt(blue[1] * 170.0f + blue[0] * 85.0f);
		colors[3].a = 255;
	}
	for (int row = 0; row < 4; row++)
	{
		image->pixels[(y + row) * image->width + x] = colors[block->bits[row] & 3];
		image->pixels[(y + row) * image->width + x + 1] = colors[(block->bits[row] >> 2) & 3];
		image->pixels[(y + row) * image->width + x + 2] = colors[(block->bits[row] >> 4) & 3];
		image->pixels[(y + row) * image->width + x + 3] = colors[block->bits[row] >> 6];
	}
}

/*
=============
Image_DecompressDxt1
=============
*/
static void Image_DecompressDxt1(byte *data, GfxRawImage *image, int x, int y)
{
	Image_DecompressDxt1_Internal((DdsBlock_Dxt1_t *)data, image, x, y, false);
}

/*
=============
Image_DecompressDxt3
=============
*/
static void Image_DecompressDxt3(byte *data, GfxRawImage *image, int x, int y)
{
	DdsBlock_Dxt3_t *dxt3 = (DdsBlock_Dxt3_t *)data;
	Image_DecompressDxt1_Internal(&dxt3->color, image, x, y, true);
	for (int row = 0; row < 4; row++)
	{
		image->pixels[(y + row) * image->width + x].a = (dxt3->alpha[row * 2] & DXT3_ALPHA_NIBBLE_MASK) * DXT3_ALPHA_NIBBLE_SCALE;
		image->pixels[(y + row) * image->width + x + 1].a = (dxt3->alpha[row * 2] >> 4) * DXT3_ALPHA_NIBBLE_SCALE;
		image->pixels[(y + row) * image->width + x + 2].a = (dxt3->alpha[row * 2 + 1] & DXT3_ALPHA_NIBBLE_MASK) * DXT3_ALPHA_NIBBLE_SCALE;
		image->pixels[(y + row) * image->width + x + 3].a = (dxt3->alpha[row * 2 + 1] >> 4) * DXT3_ALPHA_NIBBLE_SCALE;
	}
}

/*
=============
Image_DecompressDxt5
=============
*/
static void Image_DecompressDxt5(unsigned char *block, GfxRawImage *image, int x, int y)
{
	DdsBlock_Dxt5_t *dxt5 = (DdsBlock_Dxt5_t *)block;
	Image_DecompressDxt1_Internal(&dxt5->color, image, x, y, true);
	unsigned char a[8];
	a[0] = dxt5->alpha[0];
	a[1] = dxt5->alpha[1];
	if (dxt5->alpha[0] > dxt5->alpha[1])
	{
		a[2] = RoundToInt((6 * dxt5->alpha[0] + dxt5->alpha[1]) * (1.0f / 7.0f));
		a[3] = RoundToInt((5 * dxt5->alpha[0] + 2 * dxt5->alpha[1]) * (1.0f / 7.0f));
		a[4] = RoundToInt((4 * dxt5->alpha[0] + 3 * dxt5->alpha[1]) * (1.0f / 7.0f));
		a[5] = RoundToInt((3 * dxt5->alpha[0] + 4 * dxt5->alpha[1]) * (1.0f / 7.0f));
		a[6] = RoundToInt((2 * dxt5->alpha[0] + 5 * dxt5->alpha[1]) * (1.0f / 7.0f));
		a[7] = RoundToInt((dxt5->alpha[0] + 6 * dxt5->alpha[1]) * (1.0f / 7.0f));
	}
	else
	{
		a[2] = RoundToInt((4 * dxt5->alpha[0] + dxt5->alpha[1]) * 0.2f);
		a[3] = RoundToInt((3 * dxt5->alpha[0] + 2 * dxt5->alpha[1]) * 0.2f);
		a[4] = RoundToInt((2 * dxt5->alpha[0] + 3 * dxt5->alpha[1]) * 0.2f);
		a[5] = RoundToInt((dxt5->alpha[0] + 4 * dxt5->alpha[1]) * 0.2f);
		a[6] = 0;
		a[7] = 255;
	}
	int sample = dxt5->alpha[2] | (dxt5->alpha[3] << 8);
	int bit = 0;
	unsigned int used = 2;
	for (int dy = 0; dy < 4; ++dy)
	{
		for (int i = 0; i < 4; ++i)
		{
			image->pixels[image->width * (dy + y) + i + x].a = a[(sample >> bit) & 7];
			bit += 3;
			if (bit >= 8)
			{
				bit -= 8;
				sample >>= 8;
				if (used < 6)
				{
					sample |= dxt5->alpha[used + 2] << 8;
					++used;
				}
			}
		}
	}
}

/*
=============
Image_CopyDxtcData
=============
*/
static void Image_CopyDxtcData(GfxRawImage *image, GfxImageFileHeader *imageFile, unsigned char *imageData)
{
	int blockSize;
	void(* DecompressDxtcBlock)(unsigned char *, GfxRawImage *, int, int);
	switch (imageFile->format)
	{
	case IMG_FORMAT_DXT1:
		blockSize = sizeof(DdsBlock_Dxt1_t);
		DecompressDxtcBlock = Image_DecompressDxt1;
		break;
	case IMG_FORMAT_DXT3:
		blockSize = sizeof(DdsBlock_Dxt3_t);
		DecompressDxtcBlock = Image_DecompressDxt3;
		break;
	case IMG_FORMAT_DXT5:
		blockSize = sizeof(DdsBlock_Dxt5_t);
		DecompressDxtcBlock = Image_DecompressDxt5;
		break;
	default:
		return;
	}
	for (int y = 0; y < image->height; y += DXT_BLOCK_DIMENSION)
	{
		for (int x = 0; x < image->width; x += DXT_BLOCK_DIMENSION)
		{
			DecompressDxtcBlock(imageData, image, x, y);
			imageData += blockSize;
		}
	}
}

/*
=============
Image_DecodeDxtc
=============
*/
static void Image_DecodeDxtc(GfxRawImage *image, GfxImageFileHeader *imageFile, unsigned char *imageData, int bytesPerBlock)
{
	int height;
	int width;
	int face;
	int faceCount;
	int mipLevel;

	faceCount = Image_GetFaceCount(imageFile->flags);
	for (mipLevel = Image_CountMipmapsForFile(imageFile) - 1; mipLevel >= 0; --mipLevel)
	{
		width = Image_GetMipDimension(imageFile->dimensions[0], mipLevel);
		height = Image_GetMipDimension(imageFile->dimensions[1], mipLevel);
		for (face = 0; face < faceCount; ++face)
		{
			if (!face && !mipLevel)
				Image_CopyDxtcData(image, imageFile, imageData);
			imageData += bytesPerBlock * ((height + DXT_BLOCK_ROUNDING_BIAS) >> DXT_BLOCK_SHIFT) * ((width + DXT_BLOCK_ROUNDING_BIAS) >> DXT_BLOCK_SHIFT);
		}
	}
}

/*
=============
Image_GetRawPixels
=============
*/
void Image_GetRawPixels(const char *imageName, GfxRawImage *image)
{

	char filepath[GFX_RAW_IMAGE_NAME_CAPACITY];
	Com_AssembleFilepath(
	    "images/",
	    imageName,
	    ".iwi",
	    filepath,
	    sizeof(filepath));
	GfxImageFileHeader *imageFile;
	if (FS_ReadFile(filepath, (void **)(&imageFile)) < 0)
		Com_Error(ERR_DROP,
		    "image '%s' is missing",
		    filepath);
	if (!Image_ValidateHeader(imageFile, filepath))
		Com_Error(ERR_DROP,
		    "image '%s' is not valid",
		    filepath);
	strcpy(image->name, imageName);
	image->width = imageFile->dimensions[0];
	image->height = imageFile->dimensions[1];
	image->pixels = (GfxRawPixel *)Z_Malloc(sizeof(*image->pixels) * image->height * image->width);
	unsigned char *imageData = (unsigned char *)(imageFile + 1);
	switch (imageFile->format)
	{
	case IMG_FORMAT_BITMAP_RGBA:
		image->hasAlpha = true;
		Image_DecodeBitmap(image, imageFile, imageData, sizeof(GfxRawPixel));
		break;
	case IMG_FORMAT_BITMAP_RGB:
		image->hasAlpha = false;
		Image_DecodeBitmap(image, imageFile, imageData, 3);
		break;
	case IMG_FORMAT_BITMAP_LUMINANCE_ALPHA:
		image->hasAlpha = true;
		Image_DecodeBitmap(
		    image,
		    imageFile,
		    imageData,
		    2);
		break;
	case IMG_FORMAT_BITMAP_LUMINANCE:
		image->hasAlpha = false;
		Image_DecodeBitmap(
		    image,
		    imageFile,
		    imageData,
		    1);
		break;
	case IMG_FORMAT_BITMAP_ALPHA:
		image->hasAlpha = true;
		Image_DecodeBitmap(
		    image,
		    imageFile,
		    imageData,
		    1);
		break;
	case IMG_FORMAT_WAVELET_RGBA:
		image->hasAlpha = true;
		Image_DecodeWavelet(image, imageFile, imageData, sizeof(GfxRawPixel));
		break;
	case IMG_FORMAT_WAVELET_RGB:
		image->hasAlpha = false;
		Image_DecodeWavelet(image, imageFile, imageData, 3);
		break;
	case IMG_FORMAT_WAVELET_LUMINANCE_ALPHA:
		image->hasAlpha = true;
		Image_DecodeWavelet(
		    image,
		    imageFile,
		    imageData,
		    2);
		break;
	case IMG_FORMAT_WAVELET_LUMINANCE:
		image->hasAlpha = false;
		Image_DecodeWavelet(
		    image,
		    imageFile,
		    imageData,
		    1);
		break;
	case IMG_FORMAT_WAVELET_ALPHA:
		image->hasAlpha = true;
		Image_DecodeWavelet(
		    image,
		    imageFile,
		    imageData,
		    1);
		break;
	case IMG_FORMAT_DXT1:
		image->hasAlpha = false;
		Image_DecodeDxtc(
		    image,
		    imageFile,
		    imageData,
		    8);
		break;
	case IMG_FORMAT_DXT3:
	case IMG_FORMAT_DXT5:
		image->hasAlpha = true;
		Image_DecodeDxtc(
		    image,
		    imageFile,
		    imageData,
		    16);
		break;
	case IMG_FORMAT_RGB565:
		image->hasAlpha = false;
		Image_DecodeBitmap(
		    image,
		    imageFile,
		    imageData,
		    2);
		break;
	case IMG_FORMAT_RGB5A3:
		image->hasAlpha = true;
		Image_DecodeBitmap(
		    image,
		    imageFile,
		    imageData,
		    2);
		break;
	default:
		break;
	}
	FS_FreeFile(imageFile);
}

/*
=============
Image_FreeRawPixels
=============
*/
void Image_FreeRawPixels(GfxRawImage *image)
{
	Z_Free(image->pixels);
}
