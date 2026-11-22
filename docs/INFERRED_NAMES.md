# Inferred source names

Most names in `src/` come from evidence: a 2008 link map of the tool, the Black Ops server map, Modern Warfare 2 alpha symbols, the
World at War Wii debug information, CoD4 cod4rad strings and the published Quake III / q3map sources ([Evidence](EVIDENCE.md)).
This file lists the names that do not, so a reader knows which spellings are reconstructions. Local names, parameter names and
file names are descriptive unless stronger evidence is recorded.

## Names taken from a sibling game (evidence, but not from cod2rad itself)

| Name | Source |
| --- | --- |
| `CON_CHANNEL_*` | Modern Warfare 2 alpha symbols (unnamed enum); macros here because the enumerators change the link |
| `ASSERT_TYPE_ASSERT/SANITY/STACKTRACE` | Modern Warfare 2 alpha symbols |
| `TRACK_MISC_SWAP` (Hunk_UserCreate type 3) | Modern Warfare 2 PC enum; the World at War Wii enum would name 3 `TRACK_BINARIES` |
| `STATE_FLAG_*` | Modern Warfare 2 alpha symbols |
| `SnapPointToIntersectingPlanes`, its parameters `planes/xyz/snapGrid/snapEpsilon` | Black Ops server map, Modern Warfare 2 symbols |
| `PHYS_GEOM_*`, `PhysGeomInfo` {brush, type, orientation, offset, halfLengths}, `PhysGeomList` | World at War Wii debug information (same game, console build) |
| `MAX_LODS` | CoD4 cod4rad assert string `(unsigned)lodLevel < MAX_LODS` |
| `MT_TYPE_*` (EXTERNAL, MODEL_PART, MODEL_DUPLICATE_PARTS, MODEL_LIST, SCRIPT_STRING) | Modern Warfare 2 alpha symbols names; values from this binary's own `mt_type_names` table (WaW lacks MW2's SIMPLE_ANIM_TREE, so the numbers differ) |
| `MAX_BUILD_SIDES` | the collmap error strings themselves ('MAX_BUILD_SIDES for physics collmap'); Quake III q3map name |
| `ASSET_TYPE_XMODEL_SURFS`, `ASSET_TYPE_XMODEL` | Modern Warfare 2 symbols (XMODEL_SURFS = 3) and World at War Wii debug information (XMODEL = 5) names whose values match |
| `MAX_FOUND_FILES` (com_files.cpp, win_common.cpp) | Quake III files.c / win_shared.c name |
| `M_PI` as `3.14159265358979323846f` | IW's float definition (q_shared.h lineage) |

## Invented names (no evidence)

| Name | Where | Note |
| --- | --- | --- |
| `vassert` | universal/assertive.h | assert with a value format; IW evidence only shows `iassert` |
| `FS_LOCATION_*` | com_files.h | the bits and their folder strings (main, dev, temp, raw, raw_shared, devraw) are original |
| `FS_MAIN_THREAD_HANDLE_FIRST/COUNT` and the other handle-range constants | com_files.h | values are original (all referenced) |
| `PrintBoolOption`, `PrintIntOption`, `PrintFloatOption` | cmdline.cpp | real helpers (each format string occurs once in the image), names unknown |
| `Z_CheckVirtualCommitResult` | com_memory.cpp | real helper, name unknown |
| `MaterialTextureImage`, `MaterialHasDetailMap`, `MaterialHasNormalMap`, `MaterialHasSpecularMap` | materials.cpp | separate functions in CoD4 cod4rad; names unknown |
| harmonics helper names (`HarmonicNormalization`, `AssociatedLegendre`, `HarmonicBasis`) | harmonics.cpp | standard real spherical harmonics |
| `Cmdlib_Print`, `Cmdlib_PrintChannel`, `Cmdlib_WarningChannel`, `Set*Handler`, `ChannelPrintHandler` | cmdlib.cpp | |
| `ALPHA_TEST_DISABLE` | masked_material.h | after IW's GFXS0_ATEST_DISABLE |
| `CopyPoint` (pointlights), `CopyVec3` (bspfile), `PackUnitComponent`-style inline helpers that remain | various | inline wrappers; removing them changes the image |
| `ClampNormalByte`, `StepNormalY`, `ClampDotToMinimum`, `StoreClampedComponent`, `GroundClamp`, `OutsideLightRegionSlab` | lighting.cpp, groundlight.cpp, lightgrid.cpp | inline helpers kept because the natural single-expression forms change the image |
| `ModelRead<T>` | xmodel_load_obj.cpp | unaligned serialized-data read |
| enum constant names in r_image_wavelet.h, r_imagedecode.cpp, dobj_skel.cpp, harmonics.cpp, com_convexhull.cpp | | referenced enumerators (they are compiler records), values original |
| `Cmdlib_ProbeItoa`, `lightmap_bleed_ProbeVec`, `Bmp_GetFileIndex`, `XModel_ProbeTraceNames`, `DObj_ProbeTraceNames`, `Lighting_ProbeBitmapNames` | | reconstructions R1-R6, see [Reconstruction notes](RECONSTRUCTION_NOTES.md) |
| `BlockAlloc_FreeInline`, `fsReadBinaryMode`, `Map_SetOverrideableOption` | | stand-ins S3-S5, see [Reconstruction notes](RECONSTRUCTION_NOTES.md) |
| `XMODEL_VERSION`, `XMODEL_PHYS_COLL_MAP_VERSION` | xmodel_load_obj.cpp, xmodel_load_phys_collmap.cpp | file format version constants (values original) |
| `Lightmap_WriteBmp`, `WriteBitmapHeaders`, `WriteHarmonicBitmap` | lighting.cpp, harmonics.cpp | reconstructions R7-R8, see [Reconstruction notes](RECONSTRUCTION_NOTES.md) |
| `hit_extra`, `s_gridLightInfoAllocator` | oldgrid.cpp | stand-ins S7-S8, see [Reconstruction notes](RECONSTRUCTION_NOTES.md) |
| `FILE_LIST_HUNK_SIZE` | com_files.cpp | hunk size of the file-list allocations |
| `ASSET_TYPE_XMODELPARTS` | xmodel.cpp | hunk data type 4 (no enum evidence for it) |

See [Evidence](EVIDENCE.md) for the evidence order and [Reconstruction notes](RECONSTRUCTION_NOTES.md) for retained forms and limits.
