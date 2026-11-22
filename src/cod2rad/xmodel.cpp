/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "rad_math_inlines.h"
#include "model_headers/xmodel.h"
#include "q_shared.h"
#include "model_headers/dobj.h"
#include "universal/assertive.h"
#include "cmdlib.h"

#define ASSET_TYPE_XMODEL_SURFS 3
#define ASSET_TYPE_XMODELPARTS 4
#define ASSET_TYPE_XMODEL 5

struct XModelSurfs;
struct trace_t;

extern "C" const char *Hunk_SetDataForFile(int type, const char *name, void *data, void *(*alloc)(int));
extern "C" void *Hunk_FindDataForFile(int type, const char *name);
XModel *XModelPrecache(const char *name, void *(*alloc)(int), void *(*allocColl)(int));
void *XModelAlloc(int size);

/*
=============
XModelBad
=============
*/
int XModelBad(const XModel *model)
{
	return model->bad;
}

/*
=============
XModelPartsFindData
=============
*/
XModelPartsLoad *XModelPartsFindData(const char *name)
{
	return (XModelPartsLoad *)Hunk_FindDataForFile(ASSET_TYPE_XMODELPARTS, name);
}

/*
=============
XModelPartsSetData
=============
*/
void XModelPartsSetData(const char *name, XModelPartsLoad *data, void *(*alloc)(int))
{
	Hunk_SetDataForFile(ASSET_TYPE_XMODELPARTS, name, data, alloc);
}

/*
=============
XModelSurfsFindData
=============
*/
XModelSurfs *XModelSurfsFindData(const char *name)
{
	return (XModelSurfs *)Hunk_FindDataForFile(ASSET_TYPE_XMODEL_SURFS, name);
}

/*
=============
XModelSurfsSetData
=============
*/
void XModelSurfsSetData(const char *name, XModelSurfs *data, void *(*alloc)(int))
{
	Hunk_SetDataForFile(ASSET_TYPE_XMODEL_SURFS, name, data, alloc);
}

/*
=============
XModelPrecache
=============
*/
XModel *XModelPrecache(const char *name)
{
	return XModelPrecache(name, XModelAlloc, XModelAlloc);
}

/*
=============
XModelPrecache
=============
*/
XModel *XModelPrecache(const char *name, void *(*alloc)(int), void *(*allocColl)(int))
{
	XModel *model = (XModel *)Hunk_FindDataForFile(ASSET_TYPE_XMODEL, name);
	if (model)
		return model;
	model = XModelLoad(name, alloc, allocColl);
	if (model)
	{
		model->name = Hunk_SetDataForFile(ASSET_TYPE_XMODEL, name, model, alloc);
		return model;
	}
	return 0;
}

/*
=============
XModelGetRadius
=============
*/
float XModelGetRadius(const XModel *model)
{
	return model->radius;
}

/*
=============
XModelReplaceModel
=============
*/
void XModelReplaceModel(XModel *model, const XModel *replacement)
{
	if (replacement->bad)
		Com_Error(ERR_DROP, "Could not load replacement model.");
	const char *name = model->name;
	assertMsg(!Vec4Compare(model->baseMat->quat, replacement->baseMat->quat), "replacement model has the same base pose");
	*model = *replacement;
	model->name = name;
}

/*
=============
XModel_ProbeTraceNames

Reconstruction of unknown original code, see docs/RECONSTRUCTION_NOTES.md (R4).
=============
*/
void XModel_ProbeTraceNames(const char **out)
{
	out[0] = "xmodeltraceline";
	out[1] = "xmodeltracelineanimated";
}

/*
=============
XModelDumpInfo
=============
*/
void XModelDumpInfo()
{
	Com_PrintError(CON_CHANNEL_ERROR, "Could not dump model info.  Not implemented for this platform.\n");
}

/*
=============
XModelBoneNames
=============
*/
unsigned short *XModelBoneNames(XModel *model)
{
	return model->boneNames;
}
