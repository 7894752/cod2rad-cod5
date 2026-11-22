# Reconstruction notes: CoD:WaW cod2rad

This source rebuilds the Call of Duty: World at War light compiler `cod2rad.exe` (linked 2009-03-13).
All 782 project functions reproduce their original bytes and relocation destinations. The full image is identical after
the recorded metadata stamp; see [Known differences](KNOWN_DIFFERENCES.md) and [Evidence](EVIDENCE.md).
Everything in the tree is either original-looking code supported by evidence, or listed here. Source comments only point here.

## What the image establishes

Instruction bytes, constants, strings, access widths, member offsets, virtual tables, calling behavior and linked placement
constrain the implementation. Function checks also bind relocations to their intended functions and data.
The full-file comparison covers headers, imports, initialized storage, section layout, resources and padding.
An equal image does not identify a unique source text or reveal names of locals and types that have no surviving symbol evidence.

The program was built with whole-program optimization. With link-time code generation, the set of symbols each module
declares, defines and references, the order of objects and even a module's include set influence where code and data land
and in which order the linker pulls C runtime members. Several retained forms below exist for that reason: their natural
alternatives compile to the same function bytes but move other parts of the image.

## Object set and link order

The Rich header of the original counts 74 link-time-compiled C++ objects. A link map of a 2008 build of the tool names 66 of
its 74; the eight units without map symbols are `xmodel_load_phys_collmap`, `com_convexhull`, `win_main`, `crc32`, `uncompr`,
`zutil_tables`, `xmodel_phys_geometry` and `universal/blackbox.cpp`. The last is the empty `GScr_BBPrint` that the IW engine keeps
in `blackbox.obj` (the same file in the Black Ops server and in the World at War Wii build); it leaves no code in the image
but its object is part of the count. The object order in `build/sources.json` is the order the original link used.

The image also contains exactly one native (non-`/GL`) C++ object (Rich header, identical in the 2008 build); see R3.
`src/native/oldgrid_pod.c` is the native C file of the grid code: its tentative definition of `sun` is allocated as a common
symbol, which reproduces the variable's address. The 2008 map shows `sun` as an object of `oldgrid.obj`, which places it
elsewhere in this build.

## Names, types and organization

Names come from evidence where it exists ([Evidence](EVIDENCE.md)); [Inferred names](INFERRED_NAMES.md) lists the rest and
[Source layout](SOURCE_LAYOUT.md) the file organization. Function banners follow the Quake III style.

- `cmdline` `Print*Option` helpers and `com_memory` `Z_CheckVirtualCommitResult`: the module is compiled with `/GF-` and each
  format/message string exists once in the original although the helper has several call sites, so it occurs once in source.
  Names invented.
- `materials` `MaterialTextureImage`, `MaterialHasDetailMap`, `MaterialHasNormalMap`, `MaterialHasSpecularMap`: CoD4's cod4rad keeps
  them as separate functions with identical bodies. Names invented.
- `harmonics` K/P/SH split: standard real spherical-harmonic evaluation (R. Green, GDC 2003). Helper names invented.
- Dvar flags are macros: the Modern Warfare 2 alpha symbols list `DVAR_TYPE_*` and `DVAR_SOURCE_*` enumerators but no `DVAR_*` flag enumerators.
- `STATE_FLAG_*` names and values: Modern Warfare 2 alpha symbols. `ALPHA_TEST_DISABLE`: invented (after IW's `GFXS0_ATEST_DISABLE`).
- Console channels `CON_CHANNEL_*`, `ASSERT_TYPE_*` (q_shared.h): names and values from the Modern Warfare 2 alpha symbols, where they
  are enumerators; here they are macros, because referenced enumerators are compiler records and change the link.
- `PHYS_GEOM_*` (xmodel_load_phys_collmap.cpp): names and values from the World at War Wii debug information (BOX 1, BRUSHMODEL 2,
  BRUSH 3, CYLINDER 4, CAPSULE 5; Modern Warfare 2 renumbers them). Macros, for the same reason.
- `PhysGeomInfo` {brush, type, orientation, offset, halfLengths} and `PhysGeomList`: World at War Wii type and member names (same
  layout). The last list member keeps the descriptive name `center`: the game's `PhysGeomList` has a `PhysMass mass` there.
- `TRACK_MISC_SWAP` (Hunk_UserCreate type 3): the Modern Warfare 2 PC name for 3; the Wii World at War enum has an extra
  `TRACK_DEBUG_MEM`, so there 3 is `TRACK_BINARIES`. The PC name is used.
- `FS_LOCATION_*`: names invented; the bits and their game-folder strings (main, dev, temp, raw, raw_shared, devraw) are original.
- `SnapPointToIntersectingPlanes(planes, xyz, snapGrid, snapEpsilon)`: Black Ops server map and Modern Warfare 2 symbols.
- `BuildBrushdAdjacencyWindingForSide`, `CyclePerimiter`, `NumberOfOccurancesOfPlane`: IW's own spellings (Black Ops server map).
- `vassert`: macro name invented (IW evidence only shows `iassert`).
- Release assert macros (universal/assertive.h): `iassert`, `vassert` and `bcassert` expand to `__noop`, `assertMsg` to
  `__assume(expression)`. The difference is measured: `__assume` keeps the functions its expression references, and the
  `XModelReplaceModel` assertion (World at War Wii debug information, Radiant tool body) is what makes xmodel.obj the owner of
  `Vec4Compare` at its original address. A release assert as `__assume(e)` is the form Microsoft's own `__assume` documentation
  gives for an `ASSERT` macro; `((void)(e))`, an empty `if (!(e)) {}` and `((void)0)` all change the image. The mixed
  design is measured too: `__assume` for `iassert`/`vassert` (with `bcassert` as `__assume` or `__noop`) also changes the image,
  so the plain asserts drop their expressions while `assertMsg` keeps them. `__noop(e)` is required as well: the plain
  `((void)0)` / `static_cast<void>(0)` release forms change the image, because `__noop` still parses its arguments and resolves the
  names in them (Microsoft documents it for debug macros: the argument list is parsed, no code is generated). The release
  definitions themselves are inferred from the image.

## Reconstructions of unknown original code (kept on purpose)

| Id | Where | What it reproduces |
| --- | --- | --- |
| R1 | `cmdlib.cpp` `Cmdlib_ProbeItoa` | The original had a dead reference to `_itoa` in a module after bspfile: it makes the linker load libcmt `xtoa.obj`, visible in the original's Rich header (165 C objects, also in the 2008 build) and in the libcmt member order (`ulldvrm`, pulled by `xtoa.obj`, after `output`). The 2009 bspfile uses `_ltoa_s`; CoD4's `PrintLumpUsage` used `_itoa`, but placing it there loads `xtoa` too early. The original function is unknown; this one is never called. |
| R2 | `lightmap_bleed.cpp` `lightmap_bleed_ProbeVec` | The original lightmap_bleed.cpp had a function using a checked STL container (vector growth that can throw `std::bad_alloc`). It is never called, so its code is gone, but its intermediate code made lightmap_bleed the first owner of the `std::bad_alloc`/exception COMDATs and the first module to reference `memcpy_s` and `_invalid_parameter_noinfo` (libcmt order stdexcpt, memcpy_s, invarg before strstr; address of the bad_alloc set). No surviving build contains it (CoD4's cod4rad has no STL; the 2008 build has the same dead use, owned by lighting). |
| R3 | `native/cvn.cpp` `Bmp_GetFileIndex` | The original linked one extra native (non-`/GL`) C++ object (Rich header, identical in the 2008 build) that references `bmpFileIndex`, which keeps that unreferenced global in the image. The object also defines `vec3_origin`. |
| R4 | `xmodel.cpp` `XModel_ProbeTraceNames` | The original image keeps the unreferenced strings `xmodeltraceline` and `xmodeltracelineanimated` in xmodel.obj's .rdata (between "Could not load replacement model." and "Could not dump model info..."): leftovers of dead functions, almost certainly IW's XModelTraceLine/XModelTraceLineAnimated profile labels, whose code the linker removed. Their bodies cannot be recovered; this never-called function only references the two strings. |
| R5 | `dobj.cpp` `DObj_ProbeTraceNames` | Same as R4 for dobj.obj: the unreferenced strings `dobjtraceline` and `geomtraceline` (profile labels of dead trace functions) stay in the original image. The function only references them and is never called. |
| R6 | `lighting.cpp` `Lighting_ProbeBitmapNames` | The original keeps the unreferenced debug file names `simplelm_%d.bmp`, `primarylm_%d.bmp`, `secondarylm_0_%d.bmp` and `secondarylm_1_%d.bmp` in lighting.obj's .rdata: the caller of the lightmap bitmap writer (still present in lighting.cpp) was dead code. The function only references the names and is never called. |
| R7 | `lighting.cpp` `Lightmap_WriteBmp` | The lightmap bitmap writer whose dead caller left the file names of R6 in the image. It is never called; removing it changes the link, so a writer of this shape was part of lighting.obj. Body reconstructed (standard 24-bit BMP writer). |
| R8 | `harmonics.cpp` `WriteBitmapHeaders`, `WriteHarmonicBitmap` (2 overloads) | The original keeps the unreferenced debug file name `zz_%04i.bmp` and the counter `bmpFileIndex` (see R3). These never-called debug writers reference them; removing them changes the link. Bodies reconstructed. |

## Stand-ins for unknown original symbols (kept on purpose)

Each removal below changes the link; for S1-S6 only the CRT (libcmt) member order, i.e. the original source had a different
set of symbols in these modules. The whole evidenced set of original symbols missing here (the 2008 build's `g_pfnPrintf`/
`g_pfnErrorNum`/`g_pfnPrintfNum`, the 21 `marker_<module>` globals, `defaultSubdivisions`, `isHandlingAssert`, `com_dedicated`,
`orIdentity`), alone and combined with removing these stand-ins, does not reproduce the original either, so they stay until the
remaining original symbols are known.

| Id | Where | Note |
| --- | --- | --- |
| S1 | `compile.cpp` `#include <sys/utime.h>` | Header choice; which headers the original included is unknown. |
| S2 | `cmdlib.cpp` `#include <sys/utime.h>` | Header choice; the 2008 build also defined `g_pfnPrintf`/`g_pfnErrorNum`/`g_pfnPrintfNum` here. |
| S3 | `mapio.cpp` `Map_SetOverrideableOption` | In 2008 the command-line branch lived in `Map_SetOverrideableKeyValue` (bool parameter in its 2008 signature). |
| S4 | `compile.cpp` `BlockAlloc_FreeInline` | Name invented; folding it into `BlockAlloc_Free` changes the CRT order. |
| S5 | `com_files.cpp` `fsReadBinaryMode` | IW used `FS_FileOpenReadBinary` (Modern Warfare 2 symbols); that form, static or global, and a direct literal change the image. |
| S6 | `com_files.cpp` `FS_CopyFile(char *, FILE *)` | The 2008 and Black Ops builds have a single `FS_CopyFile(char *, char *)`; merging the overloads changes the image. |
| S7 | `oldgrid.cpp` `float hit_extra[5]` | The 2008 map shows 36 bytes between `hit_point` (12 bytes) and `hit_normal` in oldgrid.obj's .bss: data with no map symbol, so file-static. What it was is unknown; this 20-byte global stands in for its share of the layout in this build. Removing it changes the image. |
| S8 | `oldgrid.cpp` `std::allocator<GridLightInfo> s_gridLightInfoAllocator` | An unknown original use of the GridLightInfo allocator in oldgrid.obj; this empty global stands in for it. Removing it changes the image. |

## Inline assembly (kept on purpose)

Only these blocks contain inline assembly. Each one is code the compiler (VC8, default x87 code generation for these routines)
cannot produce from C, or code taken over unchanged from a published Quake III source:

- `com_shared.cpp` `_copyDWord`, `Com_Memcpy`, `Com_Memset`: Quake III Arena `q_shared.c` (id Software source release),
  carried into the IW codebase unchanged.
- `q_round.h` `RoundToInt` / `CeilToInt` (and siblings): biased `fld; fadd; fistp` rounding, the same helper family as in
  the CoD1 q3map source; C has no float-to-int conversion that rounds with the FPU's current mode.
- `rad_math_inlines.h` `CountLeadingZeros`: `bsr` + `cmovz`. The three `_BitScanReverse` intrinsic forms (if/else, early return,
  conditional expression) all change the image.
- `rad_math_inlines.h` `SinCos`: `fsincos`, not emitted by VC8 from `sinf`/`cosf`.

`volatile` appears only on data that threads share (lock words in threads.h, the open-file flag in com_files.h,
DObj `locked`, script string reference counts), as in the IW engine.

## Retained forms and measured alternatives

Each construct below was measured against the natural rewrites listed; every listed variant changes the image.
The construct stays until a better natural form is found. The source is otherwise free of steering constructs:
no `__forceinline`/`__declspec(noinline)` steering, no `#pragma` toggles, no keep-alive references, no padding records,
no `/INCLUDE` pins, no order file and no forced link.

| File | Construct | Variants measured |
| --- | --- | --- |
| lighting.cpp | AdjustLightingContrast: `sample`/`green`/`outputRow` references, `sampleValue` copy | Vec3Scale on `color` or `colors[i]`; `color[k] *= factor`; partial alias removal |
| lighting.cpp | GetGradientOfLightingErrorFunctionWithRespectToDir: `green` reference, permuted dot | Dot(difference, highlight); Vec3Dot in both orders; no reference |
| lighting.cpp | GetColorsForHighlightDir: `by[0]` + loop init, `black`/`white` locals | `float by[3] = {0, 0, 0}`; literal 0.0f/1.0f |
| lighting.cpp | GetInitialLightingHighlightDir: `z`/`w`/`value` temporaries | two inline forms |
| lighting.cpp | NormalizeLightmapSample: mixed `vars->` / `sample->vars->` | all `vars`, all `vars` + Vec3Scale, Vec3Scale only, no `vars` local |
| lighting.cpp | AdjustSampleColor: `Vec3Scale(color, ..., sample->vars->color)` | output to `color` |
| lighting.cpp | CalculateSimpleLightmapLighting: per-component init loop | Vec3Add |
| lighting.cpp | CanUseRelightFile tail `if (...) return true; return false;`; CompareSuppressedSamples memcmp-style key compare | direct return; `a->key < b->key` |
| lighting.cpp | ClampNormalByte / StepNormalY near-duplicate clamps | one clamp shape (2 variants) |
| lighting.cpp | AdjustLightingContrast explicit sanity `Assert_MyHandler` block under `#if defined(_DEBUG) \|\| defined(RELEASE_ASSERTS)` | compiles to nothing in release; kept as the only sanity-type assert, no macro evidence |
| pointlights.cpp | CopyPoint inline wrapper, `energy` temporary | Vec3Copy; folded product |
| com_pack.cpp | PackUnitComponent inline helper | inline expression |
| bspfile.cpp | CopyVec3 inline wrapper | Vec3Copy + include |
| bspfile.cpp | constant-first lump sizes (`28 * count`) also for typed arrays | `sizeof(arr[0]) * count` |
| geometry.cpp | TraceSetup reference aliases; CopyBspNode `dplanes[...].dist`; MakeBasisOrthonormal `last` alias | direct members (whole and partial); `plane->dist`; Vec3Dot |
| geometry.cpp | FindLightingTransfersFromSample axes loop; GetTextureToWorldMappings per-component lightmap scale | two Vec3Scale calls; Vec2Scale |
| geometry.cpp | GridBsp_FilterPortalWindingToLeafLinks_r guard + do-while | plain while |
| r_xsurface.cpp | XSurfaceTransfer per-vertex aliasing and memcpy of PackedUnitVec; channel aliases; blend group-0 loop | direct assignment (2 variants); loop forms (2); direct surface members |
| r_xsurface_load_obj.cpp | rotated do-while vertex permutation loop, `vertCount` array reference | for loops (2); direct indexing |
| com_files.cpp | FS_LoadZipFile rotated do-while over zip entries; path-suffix loop counter set before `for (;` | for loop with pointer increment; counter in the for header |
| lightgrid.cpp | GridSamplePointSortsBefore redundant final compare; cluster loops with the counter declared before `for (;` | `return a.pos[2] < b.pos[2]`; counter in the for header |
| xmodel_load_obj.cpp | k-means `(float)newCounts[meanIndex] != 0.0f` test; `parentListBytes` copy | integer count test, float count array; direct `numChildBones` |
| compile.cpp | sky incident alias, bounced `weight` read-add-store, sampleTriangle aliases, uv buffer reuse | direct forms, `+=`, two buffer layouts |
| linearmapping.cpp | ImproveAnswer do-while counter loop | for loop; textbook Newton-Raphson forms (2) |
| dobj.cpp | `goto nextModel`; found flag | break + if/else; break + if + continue; flag-free search |
| modelcollision.cpp | TraceModelList axis alias + input reference; mesh surface loop counter before `for (;`; bare 1024 / 1023 tree bounds | direct members; counter in the for header; named node-count constant |
| scr_stringlist.cpp | `#ifdef _DEBUG` around six iassert blocks | plain iassert (release `__noop(expr)`): the operands change code generation |
| com_math.cpp | GetRotatedBounds byte offsets through `const unsigned char *boundsBytes` | corner-index forms (unrolled, looped) and element-offset forms |
| groundlight.cpp | per-axis loops for colour clear and origin/normal copies | Vec3Set / Vec3Copy |
| mapio.cpp | Map_AddSurfaces_WorldSpawnEntity checks the constant world model index (`const unsigned int modelIndex = 0`) with the bounds test of Map_AddSurfaces | `if (!diskBrushModelCount)` |
| mapio.cpp / compile.cpp | `center[2] = (float)(...)`, jitter `(float)(...)` casts | implicit conversion |
| xmodel_load_phys_collmap.cpp | `(float)fabs(...)` | `fabsf` |
| dvar.cpp | Dvar_ValueInDomain int/enum case shapes | range expressions (3 variants) |
| r_image_wavelet.cpp | Wavelet_ConsumeBits repeats the 32-bit input read inline | call Wavelet_ReadInputBits |
| universal/com_convexhull.cpp | anonymous namespace around static helpers | plain statics |
| lightmap_bleed.cpp | `kBleedAllocationError` message constant | inline literal (the 2008 build has it as a pooled literal; here the literal moves .rdata) |
| com_math_anglevectors.cpp / harmonics.cpp / xmodel_phys_geometry.cpp | `#define M_PI` repeated per file | one definition in rad_math_inlines.h |
| com_memory.cpp / scr_memorytree.cpp | tracking types 0 / 7 as bare numbers | `TRACK_DEBUG` / `TRACK_SCRIPT` (Modern Warfare 2 PC names) |
| poly2d.cpp | own `#define MAX_VERTS_PER_POLY 10` | include geometry_types.h (enumerator) instead |
| lightmap_bleed.cpp / materials.cpp | standard-library includes (`<new>`, `<vector>`, `<algorithm>`) after the first definitions | hoisted into the top include block (include order changes the image) |
| materials.cpp | local `extern "C"` declarations of `dshaders`/`numShaders` | `#include "bsp_local.h"` |
| 16 .cpp files | 33 local declarations (15 prototypes, 8 `extern`, 10 `extern "C"`) of functions whose home header the file does not include | home-header include after the last include and in place of the first local declaration. Minimal pair: polyfile.cpp `extern __declspec(noreturn) void ErrorMsg(const char *, ...);` replaced by `#include "cmdline.h"` changes 5,700 bytes; the link map shows libcmt `ulldiv.obj` pulled at a different point. The include sets of these files are therefore original. |

## Kept as original behaviour

- bspfile.cpp `LumpType_strings`: the last five names lack commas and concatenate; the original image has the same strings.
- r_imagedecode.cpp: the RGB565 case does not advance `imageData`; lighting.cpp GetPrimaryVisibilitySample weights only the
  denominator; geometry.cpp ForEachAreaInTriangle asserts `tBase + sCount`. Original behaviour, reproduced exactly.
  A behavior correction would change the reference image and belongs in a separate nonmatching version.

## Libraries and notices

zlib 1.1.4 (`src/cod2rad` units, headers in `src/zlib`, changes in `src/zlib/README.md`), the Quake III / minizip archive reader
`unzip.cpp`, the RSA MD4 reference implementation (`md4.cpp`) and the Quake III `cmdlib`/`polylib`/`q_shared` routines with IW's
changes keep their notices. See [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md).

## Metadata and validation

The linker writes a fresh timestamp and CodeView identity on every link. `build.py --identical` stamps the recorded values and
recomputes the PE checksum; nothing else is copied from the original. See [Known differences](KNOWN_DIFFERENCES.md).

## Credits

- Reconstruction by Jane.
- Published by Rose.
