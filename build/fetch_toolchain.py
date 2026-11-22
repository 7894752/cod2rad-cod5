"""Verify a supplied Visual C++ 2005 SP1 / Platform SDK installation. No automatic download is provided.

Microsoft binaries, headers and libraries must be supplied under their own
licences. This release requires the components described in build/README.md.

Example (run from the repository root):
    python -I build/fetch_toolchain.py --verify-only --vc <VC> --sdk <PlatformSDK>
"""
import argparse
import hashlib
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--verify-only', action='store_true')
    parser.add_argument('--vc', type=Path, help='VC root containing bin/cl.exe, include/ and lib/')
    parser.add_argument('--sdk', type=Path, help='Platform SDK root containing Include/ and Lib/')
    args = parser.parse_args(argv)
    if not args.verify_only or not args.vc or not args.sdk:
        print('Automatic toolchain download is unavailable. Supply Visual C++ 2005 SP1 and the Platform SDK described in build/README.md.')
        print('Use --verify-only --vc <VC> --sdk <PlatformSDK> to check the installation.')
        return 1
    manifest = json.loads((HERE / 'toolchain_manifest.json').read_text(encoding='utf-8'))
    bad = []
    for base, pins in ((args.vc, manifest['vc']), (args.sdk, manifest['sdk'])):
        for name, expected in pins.items():
            path = base / name
            if not path.is_file() or hashlib.sha256(path.read_bytes()).hexdigest() != expected:
                bad.append(str(path))
    for name in bad:
        print('missing or differing: ' + name)
    print('%d required files checked; %d files missing or differing' %
          (len(manifest['vc']) + len(manifest['sdk']), len(bad)))
    return int(bool(bad))


if __name__ == '__main__':
    raise SystemExit(main())
