/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "materials.h"
#include "universal/assertive.h"

#include "masked_material.h"

static int s_mtlCount, s_techSetCount;
static LoadedMaterial s_materials[4096];
static LoadedTechSet s_techSets[4096];

struct MaterialTechniqueVariant
{
	const char *techniqueSetName;
	const char *prefix;
	const char *prefixPattern;
	const char *variant;
};
static const char *MtlRaw_FindTechnique(const char *text, const char *type);
static unsigned MtlRaw_GetPrepassType(const LoadedMaterial *material);
int MtlRaw_CompareNames(const void *left, const void *right);
static const char *MtlRaw_GetShaderName(const char *text, const char *type);
static bool MtlRaw_GetTechniqueName(const char *text, const char *type, char name[64]);
static unsigned MtlRaw_GetDefaultPrepassType(const char *text);
static LoadedMaterial *MtlRaw_FindExisting(const char *name, unsigned platform);
static void MtlRaw_SetRefShaderNames(LoadedTechSet *techSet, const char *text, const char *type);
static void MtlRaw_LoadTechniqueSetInfo(LoadedTechSet *techSet, unsigned platform);
bool MtlRaw_Less(const LoadedMaterial &a, const LoadedMaterial &b);
static const LoadedTechSet *MtlRaw_GetTechniqueSetInfo(const char *name, unsigned platform);
#include "qfiles.h"
extern "C" DiskMaterial dshaders[1224];
extern "C" int numShaders;
struct MaterialTextureDefRaw
{
	unsigned nameOffset;
	byte samplerState;
	byte semantic;
	unsigned imageNameOffset;
};

/*
=============
MtlRaw_Less
=============
*/
bool MtlRaw_Less(const LoadedMaterial &a, const LoadedMaterial &b)
{
	const LoadedTechSet *techSet[2] = {a.techSet, b.techSet};
	if (a.material == b.material)
		return false;
	if (techSet[0]->hasLit != techSet[1]->hasLit)
		return techSet[0]->hasLit;
	bool hasLightmap[2] = {(a.material->gameFlags & 2) != 0, (b.material->gameFlags & 2) != 0};
	int comparison;
	if (techSet[1]->hasLit)
	{
		comparison = a.material->sortKey - b.material->sortKey;
		if (comparison)
			return comparison < 0;
		if (hasLightmap[0] != hasLightmap[1])
			return hasLightmap[0];
	}
	else
	{
		if (techSet[0]->hasEmissive != techSet[1]->hasEmissive)
			return techSet[0]->hasEmissive;
		comparison = a.material->sortKey - b.material->sortKey;
		if (comparison)
			return comparison < 0;
	}
	unsigned prepassType[2] = {MtlRaw_GetPrepassType(&a), MtlRaw_GetPrepassType(&b)};
	if (prepassType[0] != prepassType[1])
		return prepassType[0] < prepassType[1];
	if (techSet[0] != techSet[1])
	{
		comparison = strcmp(techSet[0]->pixelShaderName, techSet[1]->pixelShaderName);
		if (comparison)
			return comparison < 0;
		comparison = strcmp(techSet[0]->vertexShaderName, techSet[1]->vertexShaderName);
		if (comparison)
			return comparison < 0;
		const char *techniqueName[2] = {MaterialStringAtOffset(a.material, a.material->techniqueSetNameOffset),
		                                 MaterialStringAtOffset(b.material, b.material->techniqueSetNameOffset)};
		comparison = strcmp(techniqueName[0], techniqueName[1]);
		return comparison < 0;
	}
	else
	{
		const char *materialName[2] = {MaterialRawName(a.material), MaterialRawName(b.material)};
		comparison = strcmp(materialName[0], materialName[1]);
		return comparison < 0;
	}
}

/*
=============
MtlRaw_FindExisting
=============
*/
static LoadedMaterial *MtlRaw_FindExisting(const char *name, unsigned platform)
{
	for (int index = 0; index < s_mtlCount; ++index)
		if (s_materials[index].platform == platform && !strcmp(name, MaterialRawName(s_materials[index].material)))
			return &s_materials[index];
	return 0;
}

/*
=============
MtlRaw_GetTechniqueName
=============
*/
static bool MtlRaw_GetTechniqueName(const char *text, const char *type, char name[64])
{
	const char *beginOfName = MtlRaw_FindTechnique(text, type);
	if (!beginOfName)
		return false;
	const char *endOfName = strchr(beginOfName, ';');
	iassert(endOfName);
	beginOfName = endOfName;
	while (isalnum(beginOfName[-1]) || beginOfName[-1] == '_')
		--beginOfName;
	int nameLen = endOfName - beginOfName;
	memcpy(name, beginOfName, nameLen);
	name[nameLen] = '\0';
	return true;
}

/*
=============
MaterialTextureImage
=============
*/
static const char *MaterialTextureImage(const MaterialInfoRaw *raw, const char *name)
{
	const char *base = (const char *)raw;
	const MaterialTextureDefRaw *table = (const MaterialTextureDefRaw *)(base + raw->textureTableOffset);
	const unsigned textureCount = raw->textureCount;
	for (unsigned i = 0; i < textureCount; ++i)
	{
		if (!strcmp(base + table[i].nameOffset, name))
			return base + table[i].imageNameOffset;
	}
	return 0;
}

/*
=============
MtlRaw_GetTechniqueSetInfo
=============
*/
static const LoadedTechSet *MtlRaw_GetTechniqueSetInfo(const char *name, unsigned platform)
{
	for (int index = 0; index < s_techSetCount; ++index)
		if (s_techSets[index].platform == platform && !strcmp(name, s_techSets[index].name))
			return &s_techSets[index];
	LoadedTechSet *techSet = &s_techSets[s_techSetCount];
	techSet->name = name;
	++s_techSetCount;
	techSet->platform = platform;
	MtlRaw_LoadTechniqueSetInfo(techSet, platform);
	return techSet;
}

#define TECHNIQUE_VARIANT(key) {"l_sm_" key, "l_sm_", "l_[hsm|sm]_", key}
#define TECHNIQUE_WITH_SCO(key) TECHNIQUE_VARIANT(key), TECHNIQUE_VARIANT(key "_sco")
#define TECHNIQUE_FAMILY(prefix, entry)                                              \
	entry(prefix), entry(prefix "d0"), entry(prefix "d0n0"), entry(prefix "d0n0s0"), \
	    entry(prefix "d0s0"), entry(prefix "n0"), entry(prefix "n0s0"), entry(prefix "s0")
static const MaterialTechniqueVariant materialTechniqueVariants[] = {
	TECHNIQUE_FAMILY("a0c0", TECHNIQUE_VARIANT),
	TECHNIQUE_FAMILY("b0c0", TECHNIQUE_WITH_SCO),
	TECHNIQUE_FAMILY("r0c0", TECHNIQUE_WITH_SCO),
	TECHNIQUE_FAMILY("t0c0", TECHNIQUE_WITH_SCO),
	{"unlit_multiply", 0, 0, "m0c0"}};
#undef TECHNIQUE_FAMILY
#undef TECHNIQUE_WITH_SCO
#undef TECHNIQUE_VARIANT
#include <algorithm>
#include <new>
#include "q_shared.h"

/*
=============
PrintMaterialLayers
=============
*/
static void PrintMaterialLayers(const char *name)
{
	const DiskMaterial *table = dshaders;
	++name;
	for (;;)
	{
		int index = 0;
		do
		{
			index = index * 10 + *name++ - '0';
		} while (isdigit((unsigned char)(*name)));
		printf("        %s\n", table[index].name);
		if (*name == 'n')
			++name;
		if (!*name)
			return;
		++name;
	}
}

/*
=============
PrintMaterialList
=============
*/
static void PrintMaterialList()
{
	const DiskMaterial *table = dshaders;
	const char *names[sizeof(dshaders) / sizeof(DiskMaterial)];
	for (int i = 0; i < numShaders; ++i)
		names[i] = table[i].name;
	qsort(names, numShaders, sizeof(*names), MtlRaw_CompareNames);
	printf("\n\nMaterial list:\n");
	for (int i = 0; i < numShaders; ++i)
	{
		printf("%4i: %s\n", i + 1, names[i]);
		if (names[i][0] == '*')
			PrintMaterialLayers(names[i]);
	}
}

/*
=============
MaterialHasDetailMap
=============
*/
static bool MaterialHasDetailMap(const MaterialInfoRaw *raw)
{
	return MaterialTextureImage(raw, "detailMap") != 0;
}

/*
=============
MaterialHasNormalMap
=============
*/
static bool MaterialHasNormalMap(const MaterialInfoRaw *raw)
{
	const char *name = MaterialTextureImage(raw, "normalMap");
	return name && strcmp(name, "$identitynormalmap") != 0;
}

/*
=============
MaterialHasSpecularMap
=============
*/
static bool MaterialHasSpecularMap(const MaterialInfoRaw *raw)
{
	return MaterialTextureImage(raw, "specularMap") != 0;
}

/*
=============
MtlRaw_GetShaderName
=============
*/
static const char *MtlRaw_GetShaderName(const char *text, const char *type)
{
	char name[64];
	const char *found = strstr(text, type);
	if (!found)
		return "";
	const char *quote = strchr(found, '"');
	if (!quote)
		return "";
	const char *begin = quote + 1;
	const char *end = strchr(begin, '"');
	if (!end)
		return "";
	size_t length = end - begin;
	if (end - begin > 63)
		length = 63;
	memcpy(name, begin, length);
	name[length] = 0;
	return _strdup(name);
}

/*
=============
MtlRaw_Sort
=============
*/
void MtlRaw_Sort()
{
	std::sort(s_materials, s_materials + s_mtlCount, MtlRaw_Less);
}

/*
=============
MtlRaw_SetRefShaderNames
=============
*/
static void MtlRaw_SetRefShaderNames(LoadedTechSet *techSet, const char *text, const char *type)
{
	char name[64], filename[1024];
	void *file;
	MtlRaw_GetTechniqueName(text, type, name);
	sprintf(filename, "techniques/%s.tech", name);
	if (FS_ReadFile(filename, &file) < 0)
	{
		techSet->pixelShaderName = "";
		techSet->vertexShaderName = "";
		return;
	}
	const char *technique = (const char *)file;
	techSet->pixelShaderName = MtlRaw_GetShaderName(technique, "pixelShader");
	techSet->vertexShaderName = MtlRaw_GetShaderName(technique, "vertexShader");
	FS_FreeFile(file);
}

/*
=============
MtlRaw_CompareNames
=============
*/
int MtlRaw_CompareNames(const void *left, const void *right)
{
	const char *a = *(const char *const *)left;
	const char *b = *(const char *const *)right;
	if (a[0] == '*')
	{
		if (b[0] != '*')
			return 1;
	}
	else if (b[0] == '*')
		return -1;
	return _stricmp(a, b);
}

/*
=============
MtlRaw_GetPrepassType
=============
*/
static unsigned MtlRaw_GetPrepassType(const LoadedMaterial *material)
{
	if (!(material->material->stateFlags & (STATE_FLAG_USES_DEPTH_BUFFER | STATE_FLAG_USES_STENCIL_BUFFER)))
		return 3;
	return material->techSet->defaultPrepassType;
}

/*
=============
MtlRaw_FindTechnique
=============
*/
static const char *MtlRaw_FindTechnique(const char *text, const char *type)
{
	return strstr(text, type);
}

/*
=============
MtlRaw_GetDefaultPrepassType
=============
*/
static unsigned MtlRaw_GetDefaultPrepassType(const char *text)
{
	char depthName[64];
	if (!MtlRaw_GetTechniqueName(text, "\"depth prepass\":", depthName))
	{
		char floatZName[64];
		if (MtlRaw_GetTechniqueName(text, "build floatz", floatZName))
			return 2;
		return 3;
	}
	if (!strcmp(depthName, "zprepass"))
		return 0;
	return 1;
}

static const char *techsetPrefixes[5] = {"", "m_", "mc_", "w_", "wc_"};

/*
=============
MtlRaw_LoadTechniqueSetInfo
=============
*/
static void MtlRaw_LoadTechniqueSetInfo(LoadedTechSet *techSet, unsigned platform)
{
	char filename[1024];
	void *file;
	Com_sprintf(filename, 1024, "techsets/%s%s.techset", techsetPrefixes[platform], techSet->name);
	if (FS_ReadFile(filename, &file) < 0)
	{
		techSet->hasShadowMap = false;
		techSet->hasLit = false;
		techSet->hasEmissive = false;
		techSet->defaultPrepassType = 3;
		techSet->pixelShaderName = "";
		techSet->vertexShaderName = "";
		return;
	}
	const char *text = (const char *)file;
	iassert(!strchr(text, '/'));
	techSet->hasShadowMap = MtlRaw_FindTechnique(text, "\"build shadowmap depth\":") != 0;
	techSet->hasLit = MtlRaw_FindTechnique(text, "\"lit\":") != 0;
	techSet->hasEmissive = MtlRaw_FindTechnique(text, "\"emissive\":") != 0;
	techSet->defaultPrepassType = MtlRaw_GetDefaultPrepassType(text);
	if (techSet->hasLit)
	{
		MtlRaw_SetRefShaderNames(techSet, text, "\"lit\":");
		FS_FreeFile(file);
		return;
	}
	if (techSet->hasEmissive)
	{
		MtlRaw_SetRefShaderNames(techSet, text, "\"emissive\":");
		FS_FreeFile(file);
		return;
	}
	techSet->pixelShaderName = "";
	techSet->vertexShaderName = "";
	FS_FreeFile(file);
}

/*
=============
MtlRaw_Register
=============
*/
const LoadedMaterial *MtlRaw_Register(const char *name, unsigned platform)
{
	LoadedMaterial *material = MtlRaw_FindExisting(name, platform);
	if (material)
		return material;
	bool isDefault = strcmp(name, "$default") == 0;
	char filename[1024];
	void *file;
	sprintf(filename, "materials/%s", name);
	int length = FS_ReadFile(filename, &file);
	if (length < 0)
	{
		if (isDefault)
			Error("Cannot find material '$default'");
		printf("Material '%s' is missing\n", name);
		return MtlRaw_Register("$default", platform);
	}
	if ((unsigned)length < sizeof(MaterialInfoRaw))
	{
		if (isDefault)
			Error("Material '$default' is corrupt");
		printf("Material '%s' is corrupt\n", name);
		return MtlRaw_Register("$default", platform);
	}
	material = &s_materials[s_mtlCount];
	material->material = (MaterialInfoRaw *)file;
	material->platform = platform;
	material->techSet = MtlRaw_GetTechniqueSetInfo(MaterialStringAtOffset(material->material, (material->material)->techniqueSetNameOffset), platform);
	++s_mtlCount;
	return material;
}
