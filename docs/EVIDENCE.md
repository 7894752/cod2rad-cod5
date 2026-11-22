# Evidence and verification

The reference is the `cod2rad.exe` of the Call of Duty: World at War mod tools (linked 2009-03-13).
[Known differences](KNOWN_DIFFERENCES.md) records its complete hash, size and metadata policy.
The original executable, Microsoft files and private verification data are not distributed.

## Evidence order

1. The executable: bytes, relocations, strings, constants, virtual tables, linked layout, the Rich header and the C runtime member order.
2. id Software's published [Quake III Arena](https://github.com/id-Software/Quake-III-Arena) source, including q3map and shared engine/tool code.
3. The related [RTCW single-player](https://github.com/id-Software/RTCW-SP), [RTCW multiplayer](https://github.com/id-Software/RTCW-MP)
   and [Enemy Territory](https://github.com/id-Software/Enemy-Territory) sources.
4. Link maps, symbol tables and debug information of other builds of the same engine family, where behavior and layout agree:
   a 2008 link map of a cod2rad build (object names, data layout, symbol names), the Black Ops server map, Modern Warfare 2 alpha
   symbols, the World at War Wii debug information (types, members, enumerators, file names) and strings of CoD4's cod4rad.
5. GtkRadiant/q3map2 for later algorithms and family conventions, checked against this executable.
6. Descriptive naming and implementation choices where stronger evidence is absent.

The earlier Call of Duty tool reconstructions (q3map, flare) provide lineage evidence. They are not original source and cannot
settle World at War-specific differences or establish original spelling by themselves.
Compression follows [zlib 1.1.4](https://github.com/madler/zlib/tree/v1.1.4); the archive reader follows the Quake III unzip 0.15
source with its retained notices; MD4 follows the RSA reference implementation of RFC 1320.

## Static checks

All 782 project functions have complete-body byte and relocation checks under Visual C++ 2005 SP1, `cl.exe` 14.00.50727.762.
Each reference is bound to the intended function, object, string or constant; equality with an unbound relocation is insufficient.
Jump/index tables, alignment and C++ exception contributions are included where applicable.
Library bodies are accounted for separately, without adding to the project count.

The standalone build compiles the 74-unit manifest and the two native objects, links normally and embeds the manifest resource.
After stamping the recorded timestamp and RSDS GUID/age and recomputing the PE checksum, the complete file equals the reference,
including headers, sections, data, imports, resources, padding and Rich header.
The original is optional for the build and is read only for comparison. No target bytes are used to supply missing code.
The build reports the expected hash and its actual result; a zero process exit alone does not establish equality.

## Repeating the image check

```text
python -I build/build.py --vc <VC> --sdk <PlatformSDK> --strict --identical --original <original-exe>
```

See [build/README.md](../build/README.md) for exact Microsoft components and outputs.
No runtime test coverage or unique historical source spelling is implied by the static proof.
Source necessity/readability review remains separate; see [Reconstruction notes](RECONSTRUCTION_NOTES.md).
