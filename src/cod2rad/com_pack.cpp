/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "com_pack.h"

/*
=============
PackUnitComponent
=============
*/
inline double PackUnitComponent(float value)
{
	return value * 127.0 + 127.5;
}

/*
=============
Vec3PackUnitVec
=============
*/
PackedUnitVec Vec3PackUnitVec(const float unitVec[3])
{
	PackedUnitVec packed;
	byte *components = packed.array;
	components[0] = (int)PackUnitComponent(unitVec[0]);
	components[1] = (int)PackUnitComponent(unitVec[1]);
	components[2] = (int)PackUnitComponent(unitVec[2]);
	components[3] = 63;
	return packed;
}

/*
=============
Vec3UnpackUnitVec
=============
*/
void Vec3UnpackUnitVec(PackedUnitVec packed, float out[3])
{
	float scale = (packed.array[3] - -192.0) / 32385.0;
	out[0] = (packed.array[0] - 127.0) * scale;
	out[1] = (packed.array[1] - 127.0) * scale;
	out[2] = (packed.array[2] - 127.0) * scale;
}

/*
=============
I_clamp
=============
*/
inline int I_clamp(int val, int min, int max)
{
	if (val >= max)
		return max;
	if (val <= min)
		return min;
	return val;
}

/*
=============
PackTexCoord
=============
*/
inline unsigned int PackTexCoord(float value)
{
	FloatBits bits;
	bits.f = value;
	unsigned int sign = (bits.i >> 16) & 0xc000;
	int quantized = (int)((bits.u * 2) ^ 0x80003fffU) >> 14;
	return sign | (I_clamp(quantized, -16384, 16383) & 0x3fff);
}

/*
=============
Vec2PackTexCoords
=============
*/
PackedTexCoords Vec2PackTexCoords(const float v[2])
{
	unsigned int encoded[2];
	for (int component = 0; component < 2; ++component)
		encoded[component] = PackTexCoord(v[component]);
	PackedTexCoords packed;
	packed.packed = (encoded[0] << 16) + encoded[1];
	return packed;
}

/*
=============
UnpackTexCoord
=============
*/
inline float UnpackTexCoord(unsigned value)
{
	if (!value)
		return 0.0f;
	FloatBits bits;
	unsigned sign = (value & ~0x7fffU) << 16;
	unsigned payload = ((value & 0x3fffU) << 14) - (0x10000000U & ~(value << 14));
	bits.u = sign | ((payload ^ 0x80000001U) >> 1);
	return bits.f;
}

/*
=============
Vec2UnpackTexCoords
=============
*/
void Vec2UnpackTexCoords(PackedTexCoords packed, float out[2])
{
	out[0] = UnpackTexCoord(packed.packed >> 16);
	out[1] = UnpackTexCoord((unsigned short)packed.packed);
}
