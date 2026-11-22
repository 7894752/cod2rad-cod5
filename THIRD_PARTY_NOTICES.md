# Third-party notices

The reconstruction as a whole is distributed under `COPYING` (GPL-3.0-or-later with id Software's additional terms).
The components below are included under their own terms.

## id Software (Quake III Arena, Return to Castle Wolfenstein, Wolfenstein: Enemy Territory)

The shared engine and tool files in `src/cod2rad` that descend from code published by id Software (`bspfile`, `cmdlib`, `com_files`,
`com_math`, `com_math_anglevectors`, `com_memory`, `com_shared`, `dvar`, `polylib`, `q_parse`, `q_shared`, `win_common` and their headers)
keep their original headers ("Copyright (C) 1999-2005 Id Software, Inc.", GNU GPL version 2 or, at your option, any later version)
and are used here under version 3. The id headers must not be removed. The engine family includes the Return to Castle Wolfenstein /
Enemy Territory versions; for that reason the additional terms that id Software applied to those releases are part of `COPYING`.
These reconstructed and adapted files are not an original id Software, Infinity Ward or Treyarch source release.

## zlib 1.1.4 (`src/zlib`, zlib units in `src/cod2rad`)

Copyright (C) 1995-2002 Jean-loup Gailly and Mark Adler. The zlib licence (verbatim from `zlib.h`):

> This software is provided 'as-is', without any express or implied warranty. In no event will the authors be held
> liable for any damages arising from the use of this software.
>
> Permission is granted to anyone to use this software for any purpose, including commercial applications, and to alter
> it and redistribute it freely, subject to the following restrictions:
>
> 1. The origin of this software must not be misrepresented; you must not claim that you wrote the original software.
>    If you use this software in a product, an acknowledgment in the product documentation would be appreciated but is not
>    required.
> 2. Altered source versions must be plainly marked as such, and must not be misrepresented as being the original software.
> 3. This notice may not be removed or altered from any source distribution.

The altered parts are marked in `src/zlib/README.md`: `z_stream` without its `reserved` member, C++ compilation with
`extern "C"` linkage and version-prefixed entry points, and the separate `zutil_tables.cpp` object. Original per-file copyright and
licence notices are retained.

## minizip / unzip 0.15 (`src/cod2rad/unzip.cpp`, `unzip_layout.h`)

"unzip 0.15 Copyright 1998 Gilles Vollant". The code was published by id Software inside the Quake III Arena GPL release, together
with the notice string kept in the source. This version retains both the original minizip notice (which gives the zlib conditions of use
and distribution) and the Quake-family GPL header. No licence from a newer minizip release is substituted for these notices.

## RSA Data Security, Inc. MD4 Message-Digest Algorithm (`src/cod2rad/md4.cpp`)

`md4.cpp` is derived from the RSA Data Security, Inc. MD4 Message-Digest Algorithm (RFC 1320), as carried in the Quake III Arena
source (`qcommon/md4.c`). Copyright (C) 1991-2, RSA Data Security, Inc. Created 1991. All rights reserved. The licence text,
including the requirement to identify derived works as "derived from the RSA Data Security, Inc. MD4 Message-Digest Algorithm",
is retained in the file.

## Not included

No Microsoft software (compiler, linker, libraries, manifest tool, Platform SDK headers and import libraries) and no part of the
original `cod2rad.exe` is distributed here. `build/meta_stamp.json` stores recorded constants of the original executable (link
timestamp, PDB GUID and age); it is data, not code. The Microsoft toolchain and SDK files must be supplied separately under their
own licences.
