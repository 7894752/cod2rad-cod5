# cod2rad source layout

| Path | Contents |
| --- | --- |
| `src/cod2rad/` | the cod2rad translation units (one .cpp per original object, names from the 2008 link map where known) and their headers |
| `src/cod2rad/universal/` | IW "universal" engine files shared with the game (assertive, com_vector, com_convexhull, blackbox) |
| `src/cod2rad/model_headers/` | xmodel / xsurface / dobj / physics-geometry types and inline helpers |
| `src/zlib/` | zlib 1.1.4 headers used by the zlib units in `src/cod2rad`; the required changes are listed in `src/zlib/README.md` |
| `src/native/` | the one native (non-`/GL`) library object (`cvn.cpp`) and the native C grid file (`oldgrid_pod.c`); see RECONSTRUCTION_NOTES R3 |
| `build/sources.json` | compile flags per unit and the link order of the objects |

Donor code: zlib 1.1.4, the Quake III `unzip.c` reader (minizip 0.15), the RSA MD4 reference implementation (RFC 1320), the
Quake III `cmdlib`/`polylib`/`q_shared` routines (with IW's changes) and the Quake III `Com_Memcpy`/`_copyDWord` assembly.
Everything else is reconstructed IW code.

## Building and checking

`python -I build/build.py --vc <VC> --sdk <PlatformSDK> --strict --identical` compiles every unit with the Visual C++ 2005 SP1
(VC8) toolchain, links, embeds the manifest, stamps the recorded metadata of the original and prints the result's SHA-256:
`RESULT: IDENTICAL to the original cod2rad.exe` means the stamped image equals the original byte for byte.
See [build/README.md](../build/README.md).

## Conventions

- Function banners follow the Quake III style (`/* ===== Name ===== */`); files that descend from Quake III keep id Software's header.
- Headers use `#ifndef` include guards named after the file (`NAME_H`); Quake III's `q_shared.h` keeps its `__Q_SHARED_H`.
- Names come from evidence where it exists; [Inferred names](INFERRED_NAMES.md) lists the rest.
- Code that only reproduces effects of unknown original code is marked in the source and explained in
  [Reconstruction notes](RECONSTRUCTION_NOTES.md).
