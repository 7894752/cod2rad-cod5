# cod2rad — Call of Duty: World at War Light Compiler (Byte-Identical Source)

Compiles with Visual C++ 2005 SP1 to the exact bytes of the original `cod2rad.exe`, with the metadata stamp described below.

A source reconstruction of `cod2rad.exe`, the light compiler (lightmaps, light grid, model lighting and bounced light) that shipped
with the Call of Duty: World at War mod tools (linked 2009-03-13). The source is written so that Microsoft Visual C++ 2005 SP1 with
whole-program optimization (`/GL`, `/LTCG`) reproduces the original machine code and layout.

This project is not affiliated with or endorsed by Activision, Infinity Ward, Treyarch, id Software, ZeniMax or Microsoft.
"Call of Duty", "Quake" and "Wolfenstein" are trademarks of their respective owners and are used here only to describe what the code is.
No game data, no original binary and no Microsoft software is part of this repository.

## Status

- **782 of 782** project functions compile to the same bytes and relocations as the original, checked one by one.
- The program links normally. `--identical` writes a separate copy with the recorded link timestamp, PDB GUID and PDB age (1),
  and recomputes the PE checksum over it. That copy is **byte-identical** to the original: 466,944 bytes, SHA-256
  `bed142a50162420846eb0f6683af34dc2183d37e27400c1a3f215c5d99f90c4a`. Code, data, imports, layout, the embedded manifest and the
  Rich header come from compilation and linking; the stamp changes only the metadata fields. The ordinary linked image is retained.
- Byte identity proves the compiled image, not the source text: where several spellings compile to the same bytes, the choice among them
  is not evidence about the original. See [docs/RECONSTRUCTION_NOTES.md](docs/RECONSTRUCTION_NOTES.md).

Details: [docs/KNOWN_DIFFERENCES.md](docs/KNOWN_DIFFERENCES.md). The C runtime and zlib are accounted for separately from the project count.

## Requirements

- Windows and Python 3 (verified with Python 3.11; standard library only).
- Visual C++ 2005 with Service Pack 1: `cl.exe` 14.00.50727.762, `link.exe` / `lib.exe` 8.00.50727.762 and `mt.exe`,
  with the static CRT (`libcmt.lib`), and the Microsoft Platform SDK for Windows Server 2003 R2, as described in
  [build/README.md](build/README.md). Other compiler builds and SDK libraries do not give the same image.

## Build

With your installed, verified Visual C++ 2005 SP1 and Platform SDK:

```bat
python -I build\build.py --vc "C:\Program Files\Microsoft Visual Studio 8\VC" --sdk "C:\Program Files\Microsoft Platform SDK for Windows Server 2003 R2" --strict --identical
```

The build compiles 74 whole-program translation units and two native objects from a 145-file source set, links normally and
embeds the manifest. It prints the result's SHA-256 next to the recorded release hash and never runs the resulting program.
Add `--original C:\path\to\cod2rad.exe` for byte and section diagnostics if the result differs.
The original executable is optional. The release does not download Microsoft files automatically;
see [build/README.md](build/README.md) for the exact components, hashes, options and outputs.

## Binaries

This repository contains no executables. The program it rebuilds is the original `cod2rad.exe` from the Call of Duty: World at War
mod tools; if you just need the tool, use the official mod tools.

## How the match is established

Each function is compiled with the original compiler and measured flags. Its instruction bytes, relocation targets, jump tables and
C++ exception-handling contributions must agree with the original. Because the program was built with link-time code generation,
the complete linked image is then compared byte for byte, including headers, data, imports, resources and padding. The per-function
checks used private tooling; the standalone build needs only the source in `src/` and the manifest in `build/sources.json`.
Where several spellings give identical bytes, the choice among them is not evidence about the original source.

## Repository layout

```
src/        the reconstruction (cod2rad/ with universal/ and model_headers/, native/, zlib/ headers)
build/      build.py, build.bat, sources.json, fetch_toolchain.py, stamp_meta.py, meta_stamp.json, toolchain_manifest.json, README.md
docs/       known differences, evidence, source layout, inferred names, notes on what is proven and what is a choice
COPYING     GPLv3 with id Software's additional terms
THIRD_PARTY_NOTICES.md
```

## License

GPL-3.0-or-later with the additional terms id Software applied to its Wolfenstein source releases: see [COPYING](COPYING). Files that
descend from the Quake III Arena source keep their original headers (GPL version 2 or, at your option, any later version), which is used
here under version 3. Third-party code (zlib, minizip, the RSA MD4 reference implementation) is under its own terms: see
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Credits

- Reconstruction by Jane.
- Published by Rose.

Evidence and sources (details in [EVIDENCE.md](docs/EVIDENCE.md) and [INFERRED_NAMES.md](docs/INFERRED_NAMES.md)):

- id Software: Quake III Arena (`q3map`, `common`, `qcommon`) and the Return to Castle Wolfenstein and Wolfenstein:
  Enemy Territory source releases, the base of the engine family.
- The GtkRadiant and q3map2 authors, whose published tools show the same family of code.
- Jean-loup Gailly and Mark Adler (zlib 1.1.4), Gilles Vollant (minizip), RSA Data Security, Inc. (MD4, RFC 1320).
- Function and variable names come from strings in the binary, the published sources above and the symbol tables, link maps and
  debug information of other builds of the same game family, wherever the compiled image agrees; the rest are descriptive.

## Ports

This repository is the byte-identical reference build and stays that way. Ports to x64, to modern compilers or to other
platforms are welcome as forks; the hope is that someone takes this on.
