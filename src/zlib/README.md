# zlib 1.1.4 headers

These are the zlib 1.1.4 headers (Copyright (C) 1995-2002 Jean-loup Gailly and Mark Adler; the licence is in `zlib.h`).
The compiled zlib units are in `src/cod2rad`, where the tool's objects were built from them:
`adler32.c`, `compress.cpp`, `crc32.cpp`, `deflate.cpp`, `infblock.cpp`, `infcodes.c`, `inffast.cpp`, `inflate.cpp`,
`inftrees.cpp`, `infutil.c`, `trees.cpp`, `uncompr.cpp`, `zutil.cpp` and `zutil_tables.cpp`, plus the Quake III / minizip
reader `unzip.cpp`. Only the headers those units include are kept here.

Changes against the zlib 1.1.4 distribution, all required by the original image:

- `zlib.h`: `z_stream` has no `reserved` member (a 52-byte stream). The archive reader's `file_in_zip_read_info_s` embeds the
  stream, and every member after it sits 4 bytes lower than with the distributed header.
- The units are compiled as C++ with `extern "C"` linkage. The exported entry points carry the version prefix of the tool's
  zlib build (`z_1_1_4_inflate`, ...), defined in `src/cod2rad/zlib_prefix.h` rather than in `zconf.h`.
- `zutil_tables.cpp` holds `z_errmsg`, `zlibVersion` and `zError`, which the tool links as a separate object;
  `zutil.cpp` keeps the allocation helpers.

The decoder and encoder implementations are otherwise those of zlib 1.1.4, with their per-file notices.
