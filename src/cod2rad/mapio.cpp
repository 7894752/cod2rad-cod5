/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include <stddef.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "model_headers/dobj.h"
#include "model_headers/xmodel.h"
#include "model_headers/com_math.h"
#include "lightgrid_types.h"
#include "universal/assertive.h"
#include "universal/com_vector.h"
#include <stdarg.h>
#include "bsp_local.h"
#include "q_shared.h"
#include "model_headers/rad_options.h"
#include <ctype.h>
#include "cod2rad.h"
#include "modelcollision.h"
#include "geometry.h"


struct MaskedMaterial;
void AddPointLight(int, const float[3], float, const float[3], const char *);
void AddSpotLight(int, const float[3], float, const float[3], const char *, const float[3], float, float, int);
XModel *XModelPrecache(const char *);
void AddStaticModelToGroundLitList(entity_t *, const float[][3], unsigned int, const float[3], float, const float[3]);


const MaskedMaterial *RegisterMaskedMaterial(const char *, unsigned int);


void InitLightingSamples();

static int Map_IntForKey(const entity_t *entity, const char *key);
static void Map_FinishEntities();
void Map_ReadPolyFile(const char *name);
static float ColorNormalizeMax(float color[3]);
static const char *Map_ValueForKey(const entity_t *ent, const char *key);
static bool Map_VectorForKey(const entity_t *entity, const char *key, float vector[3]);
static const float Map_FloatForKey(const entity_t *entity, const char *key);
static const entity_t *Map_FindEntityWithKeyValue(const char *key, const char *value);
static void Map_GetEntityOrientation(const entity_t *entity, orientation_t *orientation);
static void Map_AddSurfaces(const entity_t *entity, unsigned int modelIndex);
static void Map_SetOverrideableKeyValue(entity_t *entity, const char *key, float minimum, float maximum, float *value);
inline void Map_SetOverrideableOption(entity_t *entity, const char *key, float minimum, float maximum, bool commandLineSet, float *value);
static void Map_AddSurfaces_WorldSpawnEntity(const entity_t *entity);
static void Map_WorldSpawn(entity_t *entity);
static void Map_BrushModel(entity_t *entity, const char *modelName);
static void Map_MiscModel(entity_t *entity, bool scriptModel);
static void Map_Light(entity_t *entity);
static void Map_FinishEntity(entity_t *entity);
static void Map_AddPrimaryLights();
static void Map_LoadMaterials();

/*
=============
ColorNormalizeMax
=============
*/
static float ColorNormalizeMax(float color[3])
{
	float max = color[0];
	if (color[1] > max)
		max = color[1];
	if (color[2] > max)
		max = color[2];
	if (max != 0.0f)
	{
		float scale = 1.0f / max;
		Vec3Scale(color, scale, color);
	}
	return max;
}

/*
=============
Map_ValueForKey
=============
*/
static const char *Map_ValueForKey(const entity_t *ent, const char *key)
{
	iassert(ent);
	iassert(key);
	for (epair_t *pair = ent->epairs; pair; pair = pair->next)
		if (!_stricmp(pair->key, key))
			return pair->value;
	return 0;
}

/*
=============
Map_VectorForKey
=============
*/
static bool Map_VectorForKey(const entity_t *entity, const char *key, float vector[3])
{
	const char *value = Map_ValueForKey(entity, key);
	if (!value)
		return false;
	if (sscanf(value, "%g %g %g", vector, vector + 1, vector + 2) == 3)
		return true;
	if (sscanf(value, "%g, %g, %g", vector, vector + 1, vector + 2) == 3)
		return true;
	if (sscanf(value, "( %g %g %g )", vector, vector + 1, vector + 2) == 3)
		return true;
	if (sscanf(value, "( %g, %g, %g )", vector, vector + 1, vector + 2) == 3)
		return true;
	WarningMsg(2, "key '%s' has value '%s' which is not a vector\n", key, value);
	return false;
}

/*
=============
Map_FloatForKey
=============
*/
static const float Map_FloatForKey(const entity_t *entity, const char *key)
{
	const char *value = Map_ValueForKey(entity, key);
	if (!value)
		return 0;
	return (float)atof(value);
}

/*
=============
Map_FindEntityWithKeyValue
=============
*/
static const entity_t *Map_FindEntityWithKeyValue(const char *key, const char *value)
{
	for (int i = 0; i < num_entities; i++)
	{
		entity_t *entity = &entities[i];
		const char *test = Map_ValueForKey(entity, key);
		if (test && !_stricmp(value, test))
			return entity;
	}
	return 0;
}

/*
=============
Map_GetEntityOrientation
=============
*/
static void Map_GetEntityOrientation(const entity_t *entity, orientation_t *orientation)
{
	if (!Map_VectorForKey(entity, "origin", orientation->origin))
	{
		Vec3Set(orientation->origin, 0.0f, 0.0f, 0.0f);
	}
	float angles[3];
	if (!Map_VectorForKey(entity, "angles", angles))
	{
		Vec3Set(angles, 0.0f, 0.0f, 0.0f);
	}
	AnglesToAxis(angles, orientation->axis);
}

/*
=============
Map_AddSurfaces
=============
*/
static void Map_AddSurfaces(const entity_t *entity, unsigned int modelIndex)
{
	if (modelIndex >= (unsigned int)diskBrushModelCount)
	{
		WarningMsg(1, "ignoring bad model index %i\n", modelIndex);
		return;
	}
	orientation_t orientation;
	Map_GetEntityOrientation(entity, &orientation);
	const DiskModel *model = &diskBrushModels[modelIndex];
	for (int surface = 0; surface < model->triSoupCount[0]; ++surface)
		AddTriangles(&diskTriSoups[0][model->firstTriSoup[0] + surface], modelIndex, &orientation);
}

/*
=============
Map_IntForKey
=============
*/
static int Map_IntForKey(const entity_t *entity, const char *key)
{
	const char *value = Map_ValueForKey(entity, key);
	if (!value)
		return 0;
	return atoi(value);
}

/*
=============
Map_AddSurfaces_WorldSpawnEntity
=============
*/
static void Map_AddSurfaces_WorldSpawnEntity(const entity_t *entity)
{
	const unsigned int modelIndex = 0;
	if (modelIndex >= (unsigned int)diskBrushModelCount)
	{
		WarningMsg(1, "ignoring bad model index %i\n", modelIndex);
		return;
	}
	orientation_t orientation = {{0, 0, 0}, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
	const DiskModel *worldModel = &diskBrushModels[modelIndex];
	for (int surface = 0; surface < worldModel->triSoupCount[0]; ++surface)
		AddTriangles(&diskTriSoups[0][worldModel->firstTriSoup[0] + surface], modelIndex, &orientation);
}

// A value given on the command line wins over the map's worldspawn key.
static const char mapCommandLineOverrideFormat[] = "\nusing command line %s %g\n\n";

/*
=============
Map_SetOverrideableKeyValue
=============
*/
static void Map_SetOverrideableKeyValue(entity_t *entity, const char *key, float minimum, float maximum, float *value)
{
	const char *text = Map_ValueForKey(entity, key);
	if (!text)
	{
		PrintMsg("\nusing default %s %g\n\n", key, *value);
		return;
	}
	float parsed = (float)atof(text);
	*value = parsed;
	if (parsed < minimum)
	{
		PrintMsg("map %s clamped from %g to %g\n\n", key, parsed, minimum);
		*value = minimum;
	}
	else if (parsed > maximum)
	{
		PrintMsg("map %s clamped from %g to %g\n\n", key, parsed, maximum);
		*value = maximum;
	}
	else
		PrintMsg("\nusing map %s %g\n\n", key, *value);
}

/*
=============
Map_SetOverrideableOption

Stand-in for unknown original code, see docs/RECONSTRUCTION_NOTES.md (S3).
=============
*/
inline void Map_SetOverrideableOption(entity_t *entity, const char *key, float minimum, float maximum, bool commandLineSet, float *value)
{
	if (commandLineSet)
		PrintMsg(mapCommandLineOverrideFormat, key, *value);
	else
		Map_SetOverrideableKeyValue(entity, key, minimum, maximum, value);
}

/*
=============
Map_WorldSpawn
=============
*/
static void Map_WorldSpawn(entity_t *entity)
{
	Map_SetOverrideableOption(entity, "radiosityScale", 0, 10, options.radiosityScaleSet, &options.radiosityScale);
	Map_SetOverrideableOption(entity, "contrastGain", 0, 1, options.contrastGainSet, &options.contrastGain);
	float sunlight = Map_FloatForKey(entity, "sunlight");
	float radiosity = Map_FloatForKey(entity, "sunradiosity");
	if (radiosity <= 0)
		radiosity = sunlight;
	float directColor[3], diffuseColor[3], mapAmbientColor[3];
	if (Map_VectorForKey(entity, "suncolor", directColor))
		ColorNormalizeMax(directColor);
	else
	{
		Vec3Set(directColor, 0, 0, 0);
	}
	float diffuseFraction = Map_FloatForKey(entity, "diffusefraction");
	if (Map_VectorForKey(entity, "sundiffusecolor", diffuseColor))
		ColorNormalizeMax(diffuseColor);
	else
	{
		Vec3Set(diffuseColor, 0, 0, 0);
	}
	float ambient = Map_FloatForKey(entity, "ambient");
	if (Map_VectorForKey(entity, "_color", mapAmbientColor))
		ColorNormalizeMax(mapAmbientColor);
	else
	{
		Vec3Set(mapAmbientColor, 0, 0, 0);
	}
	if (ambient > sunlight)
	{
		WarningMsg(0, "WARNING: ambient %g > sunlight %g, increasing sunlight to match ambient\n", ambient, sunlight);
		sunlight = ambient;
	}
	if (diffuseFraction < 0 || diffuseFraction > 1)
	{
		WarningMsg(0, "WARNING: clamping diffuseFraction %g to the range [0, 1]\n", diffuseFraction);
		diffuseFraction = I_fclamp(diffuseFraction, 0.0f, 1.0f);
	}
	float diffuse = (sunlight - ambient) * diffuseFraction;
	float direct = sunlight - ambient - diffuse;
	float indirect = radiosity - ambient - diffuse;
	if (direct < 0)
	{
		WarningMsg(0, "WARNING: increasing sunlight %g to %g to match ambient + diffuse\n", sunlight, ambient + diffuse);
		direct = 0;
	}
	if (indirect < 0)
	{
		WarningMsg(0, "WARNING: increasing sunradiosity %g to %g to match ambient + diffuse\n", radiosity, ambient + diffuse);
		indirect = 0;
	}
	for (int channel = 0; channel < 3; ++channel)
	{
		float ambientComponent = mapAmbientColor[channel] * ambient;
		float diffuseComponent = diffuseColor[channel] * diffuse;
		float directComponent = directColor[channel] * direct;
		float radiosityComponent = directColor[channel] * indirect;
		float gammaAmbient = ::pow(ambientComponent, options.gamma);
		options.ambientColor[channel] = gammaAmbient;
		double directTotal = directComponent + diffuseComponent;
		if (directTotal == 0)
			options.sunColor[channel] = 0;
		else
			options.sunColor[channel] = (::pow((float)(directTotal + ambientComponent), options.gamma) - gammaAmbient) * directComponent / directTotal;
		double radiosityTotal = radiosityComponent + diffuseComponent;
		if (radiosityTotal == 0)
		{
			options.skyColor[channel] = 0;
			options.sunUnscatteredColor[channel] = 0;
		}
		else
		{
			options.skyColor[channel] = (::pow((float)(radiosityTotal + ambientComponent), options.gamma) - options.ambientColor[channel]) * diffuseComponent / radiosityTotal;
			options.sunUnscatteredColor[channel] = (::pow((float)(radiosityTotal + ambientComponent), options.gamma) - options.ambientColor[channel]) * radiosityComponent / radiosityTotal;
		}
	}
	float angles[3];
	if (Map_VectorForKey(entity, "sundirection", angles))
		AngleVectors(angles, options.sunDirection, 0, 0);
	options.sunPrimaryLightIndex = primaryLightCount && primaryLights[1].type == 1;
	Vec3Set(entity->origin, 0, 0, 0);
	Map_AddSurfaces_WorldSpawnEntity(entity);
}

/*
=============
Map_BrushModel
=============
*/
static void Map_BrushModel(entity_t *entity, const char *modelName)
{
	int modelIndex = atoi(modelName + 1);
	if (modelIndex <= 0)
	{
		WarningMsg(1, "Entity %i has bad brush model %s\n", entity - entities, modelName);
		return;
	}
	Map_AddSurfaces(entity, modelIndex);
}

/*
=============
XModelAlloc
=============
*/
void *XModelAlloc(int size)
{
	void *buffer = new (std::nothrow) char[size];
	if (!buffer)
		ErrorMsg("Out of memory allocating %i bytes for an xmodel", size);
	memset(buffer, 0, size);
	return buffer;
}

/*
=============
Map_MiscModel
=============
*/
static void Map_MiscModel(entity_t *entity, bool scriptModel)
{
	if (Map_IntForKey(entity, "spawnflags") & 6)
		return;

	const char *modelName = Map_ValueForKey(entity, "model");
	if (!modelName)
		return;
	if (Com_IsLegacyXModelName(modelName))
		modelName += 7;

	char shadowName[128];
	strcpy(shadowName, "shadow_");
	strcat(shadowName, modelName);
	XModel *model = XModelPrecache(shadowName);
	if (!model)
	{
		model = XModelPrecache(modelName);
		if (!model)
		{
			WarningMsg(1, "failed to load misc_model '%s'\n", modelName);
			return;
		}
	}

	orientation_t orientation;
	Map_GetEntityOrientation(entity, &orientation);
	float scale = Map_FloatForKey(entity, "modelscale");
	if (scale == 0.0f)
		scale = 1.0f;

	{
		float modelScale[3] = {scale, scale, scale};
		AddStaticModelCollision(model, modelScale, &orientation, scriptModel);
	}

	float mins[3], maxs[3];
	R_GetXModelBounds(model, orientation.axis, mins, maxs);
	float center[3];
	Vec3Avg(mins, maxs, center);
	const double upperContribution = (maxs[2] * 3.0) * 0.25;
	const double lowerContribution = mins[2] * 0.25;
	center[2] = (float)(upperContribution + lowerContribution);
	Vec3Mad(orientation.origin, scale, center, center);
	AddStaticModelLightGridSample(center);

	float localSamples[8][3], worldSamples[8][3];
	unsigned int sampleCount = R_GetXModelSamplePoints(model, localSamples, 8);
	for (unsigned int sampleIndex = 0; sampleIndex < sampleCount; ++sampleIndex)
	{
		float scaledSample[3];
		Vec3Scale(localSamples[sampleIndex], scale, scaledSample);
		OrientationPosToWorldPos(&orientation, scaledSample, worldSamples[sampleIndex]);
	}

	float extent[3];
	Vec3Sub(maxs, mins, extent);
	float traceLength = Vec3Length(extent) * scale;
	AddStaticModelToGroundLitList(entity, worldSamples, sampleCount, center, traceLength, orientation.axis[2]);
}

/*
=============
Map_Light
=============
*/
static void Map_Light(entity_t *entity)
{
	if (Map_IntForKey(entity, "spawnflags") & 3)
		return;
	float origin[3], color[3];
	if (!Map_VectorForKey(entity, "origin", origin))
		return;
	const char *definition = Map_ValueForKey(entity, "def");
	if (!definition || !definition[0])
		definition = "light_point_linear";
	float radius = Map_FloatForKey(entity, "radius");
	if (radius == 0)
	{
		WarningMsg(1, "WARNING: ignoring light at (%.0f %.0f %.0f): no 'radius' key\n", origin[0], origin[1], origin[2]);
		return;
	}
	if (!Map_VectorForKey(entity, "_color", color))
	{
		WarningMsg(1, "WARNING: ignoring light at (%.0f %.0f %.0f): no '_color' key\n", origin[0], origin[1], origin[2]);
		return;
	}
	float intensity = Map_FloatForKey(entity, "intensity");
	if (intensity <= 0)
		intensity = 1;
	ColorNormalizeMax(color);
	Vec3Scale(color, intensity, color);
	const char *targetName = Map_ValueForKey(entity, "target");
	if (!targetName)
	{
		AddPointLight(0, origin, radius, color, definition);
		return;
	}
	const entity_t *target = Map_FindEntityWithKeyValue("targetname", targetName);
	if (!target)
	{
		WarningMsg(1, "WARNING: ignoring light at (%.0f %.0f %.0f): target entity '%s' not found\n", origin[0], origin[1], origin[2], targetName);
		return;
	}
	float targetOrigin[3], direction[3];
	if (!Map_VectorForKey(target, "origin", targetOrigin))
		return;
	Vec3Sub(origin, targetOrigin, direction);
	float distance = Vec3Normalize(direction);
	const float radiansPerDegree = 3.14159265358979323846f / 180.0f;
	float outer = Map_FloatForKey(entity, "fov_outer");
	if (outer == 0)
		outer = distance / sqrt(distance * distance + 64.0f * 64.0f);
	else
		outer = cosf(outer * radiansPerDegree * 0.5f);
	float inner = cosf(Map_FloatForKey(entity, "fov_inner") * radiansPerDegree * 0.5f);
	if (outer > inner)
	{
		WarningMsg(1, "WARNING: ignoring spotlight at (%.0f %.0f %.0f): fov_inner > fov_outer\n", origin[0], origin[1], origin[2]);
		return;
	}
	AddSpotLight(0, origin, radius, color, definition, direction, outer, inner, Map_IntForKey(entity, "exponent"));
}

/*
=============
Map_FinishEntity
=============
*/
static void Map_FinishEntity(entity_t *entity)
{
	const char *classname = Map_ValueForKey(entity, "classname");
	if (!classname)
	{
		const char *origin = Map_ValueForKey(entity, "origin");
		if (origin)
			WarningMsg(1, "WARNING: entity at (%s) is missing a classname.\n", origin);
		else
			WarningMsg(1, "WARNING: entity is missing a classname.\n");
		return;
	}
	if (!_stricmp(classname, "worldspawn"))
	{
		Map_WorldSpawn(entity);
		return;
	}
	if (!_stricmp(classname, "misc_model"))
	{
		Map_MiscModel(entity, false);
		return;
	}
	if (!_stricmp(classname, "script_model"))
	{
		Map_MiscModel(entity, true);
		return;
	}
	if (!_stricmp(classname, "light"))
	{
		Map_Light(entity);
		return;
	}
	const char *model = Map_ValueForKey(entity, "model");
	if (model && model[0] == '*')
		Map_BrushModel(entity, model);
}

/*
=============
Map_FinishEntities
=============
*/
static void Map_FinishEntities()
{
	for (int entity = 0; entity < num_entities; ++entity)
		Map_FinishEntity(&entities[entity]);
}

/*
=============
Map_AddPrimaryLights
=============
*/
static void Map_AddPrimaryLights()
{
	for (int index = 0; index < primaryLightCount; ++index)
	{
		const DiskPrimaryLight *light = &primaryLights[index];
		if (light->type == 3)
			AddPointLight(index, light->origin, light->radius, light->color, light->defName);
		else if (light->type == 2)
		{
			AddSpotLight(index, light->origin, light->radius, light->color, light->defName,
			             light->dir, light->cosHalfFovOuter, light->cosHalfFovInner, light->exponent);
		}
	}
}

/*
=============
Map_LoadMaterials
=============
*/
static void Map_LoadMaterials()
{
	const DiskMaterial *materials = dshaders;
	for (int i = 0; i < numShaders; i++)
	{
		const char *name = materials[i].name;
		if (name[0] != '*' && strcmp(name, "noshader") && !RegisterMaskedMaterial(name, 4))
			WarningMsg(1, "couldn't load material '%s'\n", name);
	}
}

/*
=============
Map_Read
=============
*/
bool Map_Read(const char *name)
{
	LoadBspFile(name);
	ParseEntities();
	InitGeometry();
	Map_LoadMaterials();
	Map_FinishEntities();
	Map_AddPrimaryLights();
	InitLightingSamples();
	Map_ReadPolyFile(name);
	return true;
}

/*
=============
Map_Write
=============
*/
void Map_Write(const char *name)
{
	UnparseEntities();
	WriteBspFile(name);
}
