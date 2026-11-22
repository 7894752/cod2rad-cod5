/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include <stdio.h>
#include "cmdlib.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "masked_material.h"
#include "geometry.h"
struct MaskedMaterial;
extern "C" const char *GetPolyFileExtension();
extern __declspec(noreturn) void ErrorMsg(const char *, ...);

/*
=============
Map_ReadPolyFile
=============
*/
void Map_ReadPolyFile(const char *name)
{
	char filename[256], materialName[1024], line[1024];
	float points[16][3], texcoords[16][2];
	strcpy(filename, name);
	StripExtension(filename);
	strcat(filename, GetPolyFileExtension());
	FILE *file = fopen(filename, "r");
	if (!file)
		return;
	while (fgets(materialName, 1024, file))
	{
		unsigned length = strlen(materialName);
		while (isspace(materialName[length - 1]))
			--length;
		materialName[length] = 0;
		if (!fgets(line, 1024, file))
			ErrorMsg("Unexpected end of file in %s\n", filename);
		int count = atoi(line);
		for (int vertex = 0; vertex < count; ++vertex)
		{
			if (!fgets(line, 1024, file))
				ErrorMsg("Unexpected end of file in %s\n", filename);
			if (sscanf(line, "( %g %g %g %g %g )\n", &points[vertex][0], &points[vertex][1],
			           &points[vertex][2], &texcoords[vertex][0], &texcoords[vertex][1]) != 5)
				ErrorMsg("File %s has been corrupted\n", filename);
		}
		const MaskedMaterial *material = RegisterMaskedMaterial(materialName, 4);
		for (int vertex = 2; vertex < count; ++vertex)
			AddInvisibleOpaqueTriangle(material, points[0], points[1], points[vertex],
			                           texcoords[0], texcoords[1], texcoords[vertex]);
	}
	fclose(file);
}
