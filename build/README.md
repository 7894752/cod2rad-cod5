# Building CoD:WaW cod2rad.exe

Rebuild the Call of Duty: World at War light compiler (linked 2009-03-13) with Visual C++ 2005 SP1.
Python 3's standard library is sufficient (verified with Python 3.11 on Windows).
The compiler, librarian, linker and manifest tool run during the build; the resulting program is never executed.
Neither the original executable nor Microsoft software is included.

## Status

All **782 of 782 project functions** reproduce the original bytes and relocation destinations.
The 74 whole-program translation units and the two native objects link normally with no unresolved or multiply defined symbols.
After the documented metadata stamp, the image is **466,944 bytes**, SHA-256
`bed142a50162420846eb0f6683af34dc2183d37e27400c1a3f215c5d99f90c4a`. The C runtime and zlib are tracked separately from the project count.

## Requirements

| Component | Required version / source |
| --- | --- |
| Compiler | `cl.exe` 14.00.50727.762 (with `c1.dll`, `c1xx.dll`, `c2.dll`), Visual C++ 2005 with Service Pack 1 |
| Linker and librarian | `link.exe` and `lib.exe` 8.00.50727.762 from the same installation (`mspdb80.dll` from `Common7/IDE`) |
| Manifest tool | `mt.exe` 5.2.3790.2075 in the same `bin/` folder |
| CRT | VC8 SP1 `libcmt.lib`, `libcpmt.lib`, `oldnames.lib` (static multithreaded CRT, `/MT`) |
| KERNEL32 | the VC8 SP1 installation's `lib/kernel32.lib` |
| USER32, GDI32, WinMM | Microsoft Platform SDK for Windows Server 2003 R2 (March 2006), `Lib/` |
| Headers | VC8 SP1 C/C++ headers and the Windows Server 2003 R2 Platform SDK headers |
| Host | Windows, Python 3; no third-party Python packages |

The VC directory passed to `--vc` contains `bin/`, `include/` and `lib/` (for example `Microsoft Visual Studio 8\VC`; the Express
Edition with SP1 is sufficient). The SDK directory passed to `--sdk` contains `Include/` and `Lib/`.
Library search order is the VC `lib/` first, then the SDK `Lib/`; KERNEL32 therefore resolves from the VC installation.
This combination reproduces the original import table and Rich header; an arbitrary newer SDK does not.
`build/toolchain_manifest.json` records the required file hashes and provenance.
`--strict` checks the tools, CRT and import libraries against those hashes.

## Build

Run from the repository root:

```bat
python -I build\build.py --vc "C:\Program Files\Microsoft Visual Studio 8\VC" --sdk "C:\Program Files\Microsoft Platform SDK for Windows Server 2003 R2" --strict --identical
```

Supply your own licensed installation and SDK files. Automatic downloading of the toolchain is unavailable in this release.
The included `fetch_toolchain.py` checks an installation:

```bat
python -I build\fetch_toolchain.py --verify-only --vc "C:\Program Files\Microsoft Visual Studio 8\VC" --sdk "C:\Program Files\Microsoft Platform SDK for Windows Server 2003 R2"
```

`--original C:\path\to\cod2rad.exe` optionally reads your own executable for comparison, without running it.
All paths in `sources.json` are relative to the repository root; the scripts also work from other directories.

## Options and outputs

| Option | Meaning |
| --- | --- |
| `--vc DIR`, `--sdk DIR` | Compiler root and separate Platform SDK root; SDK defaults to the compiler's `PlatformSDK/` |
| `--strict` | Reject a missing or differing pinned tool/library |
| `--identical` | Keep ordinary `cod2rad.exe` and write a separate stamped `cod2rad_identical.exe` |
| `--original FILE` | Read an original copy for byte/section diagnostics when the result differs |
| `--out DIR` | Build outputs, default `build/out/`; use a fresh directory for verification |
| `--jobs N` | Compiler processes, clamped to 1 or 2 |
| `--keep-going` | Continue compilation after a failed unit |
| `--link-only` | Reuse objects in the output directory; unsuitable after source/flag changes |
| `--dry-run` | Print commands without running tools; creates output directories/response files |
| `--clean` | Delete the output directory first, even with `--dry-run` |
| `--progress` | Diagnostic forced link; unresolved/duplicate symbols make the result invalid |
| `--wine [COMMAND]` | Experimental tool execution through Wine; untested |

Outputs include `obj/`, `lib/native.lib`, `cod2rad.exe`, `cod2rad_identical.exe`, `cod2rad.map`, `cod2rad.pdb`, `link.log` and
`mt.log`. Compiler diagnostics are in `<out>/work/<object>/compile.log`. The batch wrapper forwards options and exit status.
There are no prebuilt executables in the release.

## Build inputs and link order

The manifest contains 74 translation units compiled with `/GL` (whole-program optimization), their measured flags and the
object order, plus the two native objects. Most units use `/O2 /Oy /MT /GS- /GR /EHsc /Zi /arch:SSE /TP /GF- /GL /Gy-`.
Measured variants:

- `/DNDEBUG` added: `bspfile`, `oldgrid`, `dobj_skel`, `scr_memorytree`, `scr_stringlist`, `xmodel_load_obj`.
- `/EHa` instead of `/EHsc`: `cod2rad.cpp`.
- `/O2 /MT /TP /GF- /GL /Gy- /Z7 /DNDEBUG /GS-` (no `/arch:SSE`, `/Oy`, `/GR`, `/EHsc`): `xmodel_load_phys_collmap`,
  `physpreset_load_obj`, `xmodel_phys_geometry`, `com_convexhull`, `assertive`, `win_main`, `blackbox`, `compress`, `uncompr`,
  `zutil_tables`; the same with `/Gy` for `harmonics`, and with `/Gy /GF` for `crc32`. Most of these files are not objects of a
  2008 build of the tool whose link map survives; see [Reconstruction notes](../docs/RECONSTRUCTION_NOTES.md).

All units are compiled as C++, including the three `.c` zlib files.

The native objects `src/native/cvn.cpp` (C++) and `src/native/oldgrid_pod.c` (C) are compiled without `/GL`
(`/O2 /MT /GS- /Gy`, compiler headers first, then `src/cod2rad`) and put in `native.lib`, which follows `libcmt.lib` on the
link line. The original image contains exactly one such native object (Rich header) and allocates `sun` as a common symbol;
see [Reconstruction notes](../docs/RECONSTRUCTION_NOTES.md).

The link uses `/BASE:0x400000 /LTCG /INCREMENTAL:NO /DEBUG /SUBSYSTEM:CONSOLE /LARGEADDRESSAWARE /FIXED /STACK:1048576 /OPT:REF,ICF
/RELEASE /MANIFEST` with WinMM, KERNEL32, USER32, GDI32, `libcmt.lib` and `native.lib`, in that order.
The embedded PDB path is `D:\cod5\cod\cod5modtools\bin\cod2rad.pdb` (`/PDBALTPATH`);
it is an original image constant, not a build-output location. `/PDB` writes beneath `--out`.
`mt.exe` then embeds the linker-written manifest as resource 1, as in the original.
Do not reorder objects, includes or definitions as a build repair: with link-time code generation they affect code and data placement.

## Metadata stamp and checking

`--identical` normalizes the COFF/debug timestamp to **1236987448** (`0x49BAEE38`, 2009-03-13), RSDS GUID bytes to
`07206b101a7b1a48b60d4c4abde783db` and PDB age to **1**, as recorded in `meta_stamp.json`, and then recomputes the PE checksum
(the linker's `/RELEASE` checksum covers those fields). The GUID in conventional notation is `106B2007-7B1A-481A-B60D-4C4ABDE783DB`.
No code, data, import, resource, padding or Rich-header bytes are copied from the original or patched.

Require `RESULT: IDENTICAL to the original cod2rad.exe` and the SHA-256 above. The driver returns build success even when
the printed hash differs, so check the result explicitly. With `--original`, a differing result also writes `diff_report.txt`.
The metadata-only `stamp_meta.py check` command is supplementary and likewise reports differences in its text.
See [Known differences](../docs/KNOWN_DIFFERENCES.md), [Evidence](../docs/EVIDENCE.md) and
[Reconstruction notes](../docs/RECONSTRUCTION_NOTES.md).

## Linux and macOS

The driver has an experimental Wine path and converts paths through `winepath` (with a `Z:` mapping fallback).
It has not been validated by the maintainers. Image identity is established for the Windows reference configuration.
No runtime testing, modern compiler compatibility or portability is implied by the static result.

## Layout

`build.py` / `build.bat` drive the build; `sources.json` fixes flags and link order;
`stamp_meta.py` / `meta_stamp.json` describe the metadata policy;
`fetch_toolchain.py` / `toolchain_manifest.json` verify the supplied Microsoft files.
The public `src/` tree contains the 144 files in the include closure and the zlib notice, with no `.inl` files.
The original executable, private verification tooling and Microsoft files are excluded.
