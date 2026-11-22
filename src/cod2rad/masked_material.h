/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef MASKED_MATERIAL_H
#define MASKED_MATERIAL_H

struct LoadedTechSet;

struct MaterialInfoRaw
{
	unsigned nameOffset, imageNameOffset;
	unsigned char gameFlags, sortKey, atlasRows, atlasColumns;
	unsigned char reserved12[6], alphaState, reserved19[13];
	unsigned surfaceFlags, contents, reserved40, stateFlags;
	unsigned short textureCount, constantCount;
	unsigned techniqueSetNameOffset, textureTableOffset, constantTableOffset;
};

// MaterialInfoRaw::stateFlags
#define STATE_FLAG_CULL_BACK           0x1
#define STATE_FLAG_CULL_FRONT          0x2
#define STATE_FLAG_DECAL               0x4
#define STATE_FLAG_WRITES_DEPTH        0x8
#define STATE_FLAG_USES_DEPTH_BUFFER   0x10
#define STATE_FLAG_USES_STENCIL_BUFFER 0x20
#define STATE_FLAG_CULL_BACK_SHADOW    0x40
#define STATE_FLAG_CULL_FRONT_SHADOW   0x80

// MaterialInfoRaw::alphaState alpha test bits
enum
{
	ALPHA_TEST_MASK = 0x70,
	ALPHA_TEST_DISABLE = 0x10,
	ALPHA_TEST_GT_0 = 0x30,
	ALPHA_TEST_GE_128 = 0x40,
	ALPHA_TEST_LT_128 = 0x50
};

struct MaskedMaterial
{
	const MaterialInfoRaw *material;
	const LoadedTechSet *techSet;
	unsigned flags;
	int maskWidth;
	int maskHeight;
	unsigned char *alphaMask;
	unsigned char *colorMask;

	unsigned char AllowsModelCollision() const;
};

/*
=============
MaterialStringAtOffset
=============
*/
__inline const char *MaterialStringAtOffset(const MaterialInfoRaw *material, int offset)
{
	return (const char *)material + offset;
}

/*
=============
MaterialRawName
=============
*/
__inline const char *MaterialRawName(const MaterialInfoRaw *material)
{
	return MaterialStringAtOffset(material, material->nameOffset);
}

const MaskedMaterial *RegisterMaskedMaterial(const char *, unsigned int);

#endif
