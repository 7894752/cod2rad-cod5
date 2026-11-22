# Known differences and limits

The verified stamped CoD:WaW image has **zero differing, added or missing bytes** compared with the original
`cod2rad.exe`: **466,944 bytes**, SHA-256 `bed142a50162420846eb0f6683af34dc2183d37e27400c1a3f215c5d99f90c4a`.
All **782 project functions** pass complete-body byte and relocation checks; the C runtime and zlib are counted separately.
The manifest's 74 whole-program translation units and two native objects link normally without forced unresolved or duplicate symbols.

## Metadata that changes with each link

The ordinary linked image receives a fresh link timestamp and CodeView identity, and with them a different PE checksum.
`--identical` keeps that ordinary image and writes a separate `cod2rad_identical.exe` with the recorded values:

| Field | Original value |
| --- | --- |
| COFF and debug timestamp | 1236987448 / `0x49BAEE38` (2009-03-13) |
| RSDS GUID bytes | `07206b101a7b1a48b60d4c4abde783db` |
| GUID notation | `106B2007-7B1A-481A-B60D-4C4ABDE783DB` |
| PDB age | 1 |
| PE checksum | recomputed over the stamped file (`0x00073350`, as in the original) |

The original PDB path, `D:\cod5\cod\cod5modtools\bin\cod2rad.pdb`, is supplied to the linker as an embedded string.
The stamp changes only the timestamps, the RSDS GUID/age and the checksum that covers them. Headers, sections, instructions,
constants, initialized data, imports, the manifest resource, padding and the Rich table otherwise come from ordinary compilation and linking.

## Repeat the comparison

```text
python -I build/build.py --vc <VC> --sdk <PlatformSDK> --strict --identical --original <original-exe>
python -I build/stamp_meta.py check --input <built-exe> --original <original-exe>
```

Require the full hash above and `RESULT: IDENTICAL to the original cod2rad.exe`.
The driver's successful exit status alone does not establish equality. The second command compares metadata only.
Neither command executes the resulting program. See [build instructions](../build/README.md).

## Source-level limits

Image identity does not recover exact local names, class keys, helper spelling, file names or header organization.
Equivalent source expressions can generate the same bytes. Record layouts can be constrained by accesses without revealing
every member's original type or purpose. With link-time code generation, the set of declarations and references in each module
and its include set also shape the image; where the original set is unknown, the source carries documented reconstructions and
stand-ins (R1-R8, S1-S8). Descriptive names and organization are explained in [Reconstruction notes](RECONSTRUCTION_NOTES.md),
[Inferred names](INFERRED_NAMES.md) and [Source layout](SOURCE_LAYOUT.md).

Source readability and necessity review are separate from binary verification. The review covers every translation unit;
retained forms and the natural alternatives measured against them are listed in the reconstruction notes.
`volatile` appears only on data shared between threads. No runtime testing or correction of original defects is claimed.
