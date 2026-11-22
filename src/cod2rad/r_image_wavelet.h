/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef R_IMAGE_WAVELET_H
#define R_IMAGE_WAVELET_H

#include <stddef.h>

#include "r_image_types.h"

enum WaveletFormatConstants
{
	WAVELET_BITS_PER_BYTE = 8,
	WAVELET_BYTE_SHIFT = 3,
	WAVELET_MAX_CONSUMED_BITS = 16,
	WAVELET_BIT_OFFSET_MASK = WAVELET_BITS_PER_BYTE - 1,
	WAVELET_HUFFMAN_TABLE_SIZE = 4096,
	WAVELET_HUFFMAN_TABLE_MASK = WAVELET_HUFFMAN_TABLE_SIZE - 1,
	WAVELET_HUFFMAN_ESCAPE_VALUE = -32768
};



struct WaveletHuffmanDecode
{
	short value;
	unsigned short bits;
};


extern const WaveletHuffmanDecode waveletDecodeBlue[WAVELET_HUFFMAN_TABLE_SIZE];
extern const WaveletHuffmanDecode waveletDecodeRedGreen[WAVELET_HUFFMAN_TABLE_SIZE];
extern const WaveletHuffmanDecode waveletDecodeAlpha[WAVELET_HUFFMAN_TABLE_SIZE];


void Wavelet_DecompressLevel(unsigned char *src, unsigned char *dst, WaveletDecode *decode);

#endif
