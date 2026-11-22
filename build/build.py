#!/usr/bin/env python3
"""Build the Call of Duty: World at War light compiler cod2rad.exe with Visual C++ 2005 SP1.

Uses Python 3's standard library and the sources.json manifest beside this script.
The build compiles and links the program; it never executes the resulting image.

Examples (run from the repository root):
    python -I build/build.py --vc <VC> --sdk <PlatformSDK> --strict --identical
    python -I build/build.py --vc <VC> --sdk <PlatformSDK> --identical --original <original-exe>

The VC directory contains bin/cl.exe, include/ and lib/; the Platform SDK directory contains Include/ and Lib/.
--identical writes a separate copy with the recorded timestamp, PDB GUID and age (and the PE checksum recomputed).
The printed SHA-256 result determines whether that copy equals the original.
See build/README.md for prerequisites, outputs and diagnostic options.
"""
from __future__ import annotations

import argparse
import concurrent.futures
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
sys.dont_write_bytecode = True
import threading

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
MANIFEST = HERE / 'sources.json'


def sibling_module(name):
    """Load a build helper by its location, including under python -I."""
    spec = importlib.util.spec_from_file_location('cod2rad_' + name, HERE / (name + '.py'))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def stamp_module():
    """Load the metadata helper without changing Python's import search path."""
    return sibling_module('stamp_meta')


# SHA-256 and size of the original cod2rad.exe (CoD:WaW mod tools). The executable is not distributed.
ORIGINAL_SHA256 = 'bed142a50162420846eb0f6683af34dc2183d37e27400c1a3f215c5d99f90c4a'
ORIGINAL_SIZE = 466944

CREATE_NO_WINDOW = (0x08000000 | 0x4000) if os.name == 'nt' else 0   # no window, BELOW_NORMAL priority (shared PC)
print_lock = threading.Lock()

# Optional Wine mode (experimental, untested by the maintainers): every tool runs as `wine tool.exe ...` and
# every path handed to a tool is converted to a Windows path (`winepath -w`, fallback: Z: drive mapping).
WINE = None        # list such as ['wine'] when active
DRY_RUN = False    # print the commands instead of running them
_wpath_cache = {}


def wpath(p):
    """Path as the tool must see it: unchanged on Windows, Windows-style under Wine."""
    p = str(p)
    if WINE is None:
        return p
    if p in _wpath_cache:
        return _wpath_cache[p]
    if len(p) > 1 and p[1] == ':' and p[0].isalpha():      # already a Windows path
        w = p
    elif DRY_RUN:
        w = 'Z:' + p.replace('/', chr(92))
    else:
        try:
            r = subprocess.run(['winepath', '-w', p], capture_output=True, timeout=60)
            w = r.stdout.decode('utf-8', 'replace').strip() if r.returncode == 0 else ''
        except OSError:
            w = ''
        if not w:
            w = 'Z:' + p.replace('/', chr(92))
    _wpath_cache[p] = w
    return w


def sub(base, name):
    """base/name, resolved case-insensitively (Platform SDK folders are `Include`/`Lib` in most installs)."""
    d = Path(base) / name
    if d.exists() or not Path(base).is_dir():
        return d
    for e in Path(base).iterdir():
        if e.name.lower() == name.lower():
            return e
    return d


def log(*a):
    """Write a complete progress message without interleaving compiler threads."""
    with print_lock:
        print(*a, flush=True)


def sha256(p):
    """Hash a file without loading it all into memory."""
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def find_vc(arg):
    """Find the VC directory (bin/cl.exe, include/, lib/) from --vc or VCINSTALLDIR."""
    if DRY_RUN and arg:
        return Path(arg.strip('"').rstrip(chr(92) + '/'))
    cand = arg or os.environ.get('VCINSTALLDIR')
    if not cand:
        raise SystemExit('Pass --vc <path to the VC folder of Visual C++ 2005 SP1> and --sdk <Platform SDK folder>.')
    p = Path(cand.strip('"').rstrip('\\/'))
    for c in (p, p / 'VC', p / 'Vc7'):
        if (c / 'bin' / 'cl.exe').is_file():
            return c.resolve()
    raise SystemExit('No bin\\cl.exe under %s. Pass --vc <VC folder>.' % p)


def tool_env(vc):
    """Find compiler DLLs and discard environment overrides of the manifest."""
    env = os.environ.copy()
    for k in ('CL', '_CL_', 'LINK', '_LINK_', 'INCLUDE', 'LIB', 'LIBPATH'):
        env.pop(k, None)
    extra = [vc / 'bin']
    for rel in ('../Common7/IDE', '../Common7/Tools', '../Common7/Tools/bin'):  # mspdb80.dll lives in Common7\IDE
        d = (vc / rel).resolve()
        if d.is_dir():
            extra.append(d)
    if WINE is None:
        env['PATH'] = os.pathsep.join([str(d) for d in extra] + [env.get('PATH', '')])
    else:
        # Wine extends the Windows PATH of the prefix from WINEPATH (Windows paths, ';' separated)
        env['WINEPATH'] = ';'.join([wpath(d) for d in extra] + ([env['WINEPATH']] if env.get('WINEPATH') else []))
    return env


def run(cmd, cwd, env, timeout=1800):
    """Run a build tool, or print its command in dry-run mode.

    cmd[0] is a native filesystem path; other arguments already use Windows paths.
    Wine receives a response file when its command line would be too long.
    """
    if WINE is not None:
        tool, args = cmd[0], list(cmd[1:])
        cmd = [*WINE, tool, *args]
        if sum(len(a) + 1 for a in cmd) > 1800:          # long command lines go through a response file
            rsp = Path(cwd) / ('cmd_%d.rsp' % (abs(hash(tuple(args))) % 10**8))
            if not DRY_RUN:
                rsp.write_text(chr(10).join('"' + a + '"' for a in args) + chr(10), encoding='ascii')
            cmd = [*WINE, tool, '@' + wpath(rsp)]
    if DRY_RUN:
        log('DRY-RUN (cwd %s): %s' % (cwd, ' '.join('"%s"' % a if ' ' in a else a for a in cmd)))
        return 0, ''
    r = subprocess.run(cmd, cwd=str(cwd), env=env, capture_output=True, timeout=timeout, creationflags=CREATE_NO_WINDOW,
                       stdin=subprocess.DEVNULL)
    return r.returncode, (r.stdout + r.stderr).decode('mbcs' if os.name == 'nt' else 'utf-8', 'replace')


def compile_one(tu, flag_sets, vc, sdk, out, env):
    """Compile one manifest entry with its own temporary files and log."""
    src = ROOT / tu['source']
    if not DRY_RUN and not src.is_file():
        return tu, 1, 'Missing source %s. Restore the source tree listed in sources.json.' % src
    stem = tu['obj'][:-4]
    work = out / 'work' / stem
    work.mkdir(parents=True, exist_ok=True)
    flags = flag_sets[tu['flags']]
    obj = out / 'obj' / tu['obj']
    # Same include search as the verified build: the TU's own directory, the source root, zlib, then the toolchain.
    cmd = [str(vc / 'bin' / 'cl.exe'), *flags, '/I' + wpath(src.parent), '/I' + wpath(ROOT / 'src' / 'cod2rad'),
           '/I' + wpath(ROOT / 'src' / 'zlib'), '/I' + wpath(sub(vc, 'include')), '/I' + wpath(sub(sdk, 'include')),
           '/Fo' + wpath(obj), '/Fd' + wpath(work / 'compiler.pdb')]
    e = dict(env)
    e['TMP'] = e['TEMP'] = wpath(work)
    cmd.append(wpath(src))
    code, text = run(cmd, work, e)
    if DRY_RUN:
        return tu, 0, ''
    (work / 'compile.log').write_text(text, encoding='utf-8')
    try:
        (work / 'compiler.pdb').unlink()
    except OSError:
        pass
    return tu, code if obj.exists() else (code or 1), text


def compile_all(man, vc, sdk, out, env, jobs, keep_going):
    """Compile the manifest with bounded concurrency; return failed source paths."""
    (out / 'obj').mkdir(parents=True, exist_ok=True)
    tus = man['translation_units']
    failed = []
    done = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as ex:
        futs = [ex.submit(compile_one, tu, man['compile_flag_sets'], vc, sdk, out, env) for tu in tus]
        for f in concurrent.futures.as_completed(futs):
            tu, code, text = f.result()
            done += 1
            if code:
                failed.append(tu['source'])
                log('FAILED  [%d/%d] %s\n%s' % (done, len(tus), tu['source'], text))
                if not keep_going:
                    for g in futs:
                        g.cancel()
                    break
            else:
                log('compiled [%d/%d] %s (%s)' % (done, len(tus), tu['source'], tu['flags']))
    return failed


def build_native(man, vc, out, env):
    """Compile the native (non-/GL) objects and put them in a static library."""
    nat = man['native_library']
    work = out / 'work' / 'native'
    work.mkdir(parents=True, exist_ok=True)
    objdir = out / 'obj'
    objdir.mkdir(parents=True, exist_ok=True)
    e = dict(env)
    e['TMP'] = e['TEMP'] = wpath(work)
    # Include search of the verified build: the compiler headers first, then the source root (no Platform SDK).
    inc = ['/I' + wpath(sub(vc, 'include'))] + ['/I' + wpath(ROOT / d) for d in nat['include']]
    objs = []
    for m in nat['members']:
        obj = objdir / m['obj']
        code, text = run([str(vc / 'bin' / 'cl.exe'), *nat['flags'], m['lang'], *inc, '/Fo' + wpath(obj), wpath(ROOT / m['source'])], work, e)
        if not DRY_RUN:
            (work / (m['obj'][:-4] + '.compile.log')).write_text(text, encoding='utf-8')
            if code or not obj.exists():
                raise SystemExit('cl.exe failed for %s:%s%s' % (m['source'], chr(10), text))
        log('compiled native %s' % m['source'])
        objs.append(obj)
    libdir = out / 'lib'
    libdir.mkdir(parents=True, exist_ok=True)
    lib = libdir / (nat['name'] + '.lib')
    if lib.exists():
        lib.unlink()
    code, text = run([str(vc / 'bin' / 'lib.exe'), '/NOLOGO', '/OUT:' + wpath(lib), *[wpath(o) for o in objs]], libdir, env)
    if code:
        raise SystemExit('lib.exe failed for %s:%s%s' % (lib, chr(10), text))
    return {'@' + nat['name']: wpath(lib)}


def link_all(man, vc, sdk, out, env, libs, force=False):
    """Link in manifest order, record symbol errors and embed the manifest resource."""
    obj = out / 'obj'
    exe = out / 'cod2rad.exe'
    for stale in (exe, out / 'cod2rad.exe.manifest'):
        if stale.exists() and not DRY_RUN:
            stale.unlink()
    flags = list(man['link_flags'])
    flags += ['/PDB:' + wpath(out / 'cod2rad.pdb'), '/OUT:' + wpath(exe), '/MAP:' + wpath(out / 'cod2rad.map'),
              '/LIBPATH:' + wpath(sub(vc, 'lib')), '/LIBPATH:' + wpath(sub(sdk, 'lib'))]
    # This is the PDB path recorded in the original RSDS record, not an output directory. /PDB writes beneath --out.
    flags.append('/PDBALTPATH:' + man['pdbaltpath'])
    if force:
        flags += ['/FORCE:UNRESOLVED', '/FORCE:MULTIPLE']   # diagnostic output, marked invalid below
    inputs = [wpath(obj / t['obj']) for t in man['translation_units']]
    link_libs = [libs.get(l, l) for l in man['link_libraries']]
    rsp = out / 'cod2rad.rsp'
    rsp.write_text('\n'.join('"' + a + '"' for a in flags + inputs + link_libs) + '\n', encoding='ascii')
    code, text = run([str(vc / 'bin' / 'link.exe'), '@' + wpath(rsp)], out, env)
    if DRY_RUN:
        run([str(vc / 'bin' / 'mt.exe'), '-nologo', '-manifest', 'cod2rad.exe.manifest', '-outputresource:cod2rad.exe;#1'], out, env)
        return exe
    (out / 'link.log').write_text(text, encoding='utf-8')
    refs = {}
    for objname, a, b in re.findall(r'(\S+) : error LNK\d+: unresolved external symbol (?:".*?" \((\S+?)\)|(\S+))', text):
        refs.setdefault(a or b, set()).add(objname)
    unresolved = sorted(refs)
    (out / 'unresolved.txt').write_text(chr(10).join('%s <- %s' % (u, ', '.join(sorted(refs[u]))) for u in unresolved) + chr(10), encoding='utf-8')
    multiple = sorted(set(re.findall(r'(\S+) : (?:error|warning) LNK(?:2005|4006): (.*)', text)))
    (out / 'multiply_defined.txt').write_text(chr(10).join('%s: %s' % m for m in multiple) + chr(10), encoding='utf-8')
    if code and not (force and exe.is_file()):
        print(text[-6000:])
        raise SystemExit('link.exe failed (exit %d): %d unresolved external symbols. See %s, unresolved.txt and '
                         'multiply_defined.txt; check that all manifest sources and toolchain libraries are available.'
                         % (code, len(unresolved), out / 'link.log'))
    log('link: %d unresolved external symbols, %d multiply defined%s' % (len(unresolved), len(multiple), ' (forced)' if force else ''))
    # /MANIFEST writes cod2rad.exe.manifest; the original carries it as RT_MANIFEST resource 1, embedded by mt.exe.
    code, text = run([str(vc / 'bin' / 'mt.exe'), '-nologo', '-manifest', 'cod2rad.exe.manifest', '-outputresource:cod2rad.exe;#1'], out, env)
    (out / 'mt.log').write_text(text, encoding='utf-8')
    if code:
        raise SystemExit('mt.exe failed (exit %d):%s%s' % (code, chr(10), text))
    marker = out / 'FORCED_LINK_NOT_A_VALID_BUILD.txt'
    if marker.exists():
        marker.unlink()
    if force and (unresolved or multiple):
        FORCED_PROBLEMS.append((len(unresolved), len(multiple)))
        stars = '*' * 78
        banner = (stars + chr(10) + 'WARNING: this image was linked with /FORCE (%d unresolved, %d multiply defined symbols).' + chr(10) +
                  'It is NOT a valid build of cod2rad.exe. Do not run it or compare its hash.' + chr(10) + stars) % (len(unresolved), len(multiple))
        print(banner)
        marker.write_text(banner + chr(10), encoding='utf-8')
    return exe


FORCED_PROBLEMS = []   # unresolved/duplicate counts from diagnostic links


def pe_info(path):
    """Read PE sizes, entry point, timestamp and raw sections without loading code."""
    d = Path(path).read_bytes()
    pe = struct.unpack_from('<I', d, 0x3C)[0]
    nsec = struct.unpack_from('<H', d, pe + 6)[0]
    opt = pe + 24
    info = {'size': len(d), 'timestamp': struct.unpack_from('<I', d, pe + 8)[0], 'entry': struct.unpack_from('<I', d, opt + 16)[0],
            'image_size': struct.unpack_from('<I', d, opt + 56)[0], 'sections': {}}
    for i in range(nsec):
        o = opt + struct.unpack_from('<H', d, pe + 20)[0] + 40 * i
        name = d[o:o + 8].rstrip(b'\0').decode('latin1')
        vsize, vaddr, rsize, rptr = struct.unpack_from('<IIII', d, o + 8)
        info['sections'][name] = {'vsize': vsize, 'vaddr': vaddr, 'rawsize': rsize, 'data': d[rptr:rptr + rsize]}
    return info


def section_report(ours, original):
    """Compare whole-file bytes, section contents, layout and Rich object counts."""
    ours_bytes, original_bytes = Path(ours).read_bytes(), Path(original).read_bytes()
    common = min(len(ours_bytes), len(original_bytes))
    differing = sum(x != y for x, y in zip(ours_bytes, original_bytes))
    added = len(ours_bytes) - common
    missing = len(original_bytes) - common
    first = next((i for i, (x, y) in enumerate(zip(ours_bytes, original_bytes)) if x != y), None)
    if first is None and (added or missing):
        first = common
    a, b = pe_info(ours), pe_info(original)
    lines = ['file size    : ours %d, original %d (%+d)' % (a['size'], b['size'], a['size'] - b['size']),
             'file bytes   : %d differing in common part, %d added, %d missing; %d total%s' % (
                 differing, added, missing, differing + added + missing,
                 ' (first file offset 0x%X)' % first if first is not None else ''),
             'entry point  : ours 0x%X, original 0x%X' % (a['entry'], b['entry']),
             'image size   : ours 0x%X, original 0x%X' % (a['image_size'], b['image_size']),
             'timestamp    : ours 0x%X, original 0x%X (%s)' % (
                 a['timestamp'], b['timestamp'],
                 'equal' if a['timestamp'] == b['timestamp'] else 'metadata stamp available with --identical')]
    for name in sorted(set(a['sections']) | set(b['sections'])):
        x, y = a['sections'].get(name), b['sections'].get(name)
        if not x or not y:
            lines.append('%-8s only in %s' % (name, 'ours' if x else 'original'))
            continue
        n = min(len(x['data']), len(y['data']))
        diff = sum(1 for i in range(n) if x['data'][i] != y['data'][i]) if x['data'][:n] != y['data'][:n] else 0
        first = next((i for i in range(n) if x['data'][i] != y['data'][i]), None)
        lines.append('%-8s vsize ours 0x%X / orig 0x%X (%+d)   raw ours 0x%X / orig 0x%X   differing bytes in common part: %d%s' % (
            name, x['vsize'], y['vsize'], x['vsize'] - y['vsize'], x['rawsize'], y['rawsize'], diff,
            ('  first at +0x%X (VA 0x%X)' % (first, 0x400000 + y['vaddr'] + first)) if first is not None else ''))
    lines += rich_report(ours, original)
    return chr(10).join(lines)


RICH_NAMES = {1: 'import thunks', 93: 'import-library objects (7.10)', 109: 'C objects (cl 14.00)', 110: 'C++ objects (cl 14.00)',
              113: 'C objects (cl 14.00, /GL)', 114: 'C++ objects (cl 14.00, /GL)', 120: 'linker (8.00)', 123: 'import-library objects (8.00)',
              124: 'resource converter (8.00)', 125: 'MASM objects (8.00)', 126: 'alias objects (8.00)'}


def rich_counts(path):
    """Group the Rich header's object counts by tool identifier."""
    stamp_meta = stamp_module()
    r = stamp_meta.parse_rich(Path(path).read_bytes())
    out = {}
    if r:
        for comp, count in r[3]:
            out[comp >> 16] = out.get(comp >> 16, 0) + count
    return out


def rich_report(ours, original):
    """Compare linked object counts, including CRT members and import thunks."""
    a, b = rich_counts(ours), rich_counts(original)
    lines = ['', 'Rich header object counts (ours / original / delta):']
    for pid in sorted(set(a) | set(b)):
        lines.append('  prod %-3d %-34s %5d / %5d / %+d' % (pid, RICH_NAMES.get(pid, '?'), a.get(pid, 0), b.get(pid, 0), a.get(pid, 0) - b.get(pid, 0)))
    return lines


def check_toolchain(vc, sdk, strict):
    """Check pinned tool and library hashes; reject mismatches in strict mode."""
    pins = json.loads((HERE / 'toolchain_manifest.json').read_text(encoding='utf-8'))
    bad = []
    for base, table in ((vc, pins['vc']), (vc.parent, pins.get('vs', {})), (sdk, pins['sdk'])):
        for rel, want in table.items():
            p = base / rel
            if not p.is_file():
                bad.append('missing  ' + str(p))
            elif sha256(p) != want:
                bad.append('differs  ' + str(p))
    if bad:
        log('WARNING: toolchain files differ from the verified Visual C++ 2005 SP1 (14.00.50727.762) / Platform SDK install:')
        for b in bad:
            log('   ' + b)
        if strict:
            raise SystemExit('--strict: toolchain mismatch. Use the verified VC8 SP1 files and the Windows Server 2003 R2 Platform SDK.')
    else:
        log('toolchain: all verified files match')


def main():
    """Parse build options, compile, link and report the resulting file hash."""
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--vc', metavar='DIR', help='VC root containing bin/cl.exe, include/ and lib/ (default: %%VCINSTALLDIR%%)')
    ap.add_argument('--sdk', metavar='DIR', help='Platform SDK root containing Include/ and Lib/ (default: <vc>/PlatformSDK)')
    ap.add_argument('--out', metavar='DIR', default=str(HERE / 'out'), help='output directory (default: build/out)')
    ap.add_argument('--identical', action='store_true',
                    help='write a separate metadata-stamped cod2rad_identical.exe (timestamp, RSDS GUID/age from meta_stamp.json, '
                         'PE checksum recomputed); does not imply byte identity')
    ap.add_argument('--original', metavar='FILE', help='original cod2rad.exe to compare by section if the output hash differs')
    ap.add_argument('--progress', action='store_true',
                    help='diagnostic only: allow unresolved/duplicate symbols with /FORCE; mark such output invalid')
    ap.add_argument('--jobs', metavar='N', type=int, default=2, help='parallel compiler processes, clamped to 1..2 (default: 2)')
    ap.add_argument('--keep-going', action='store_true', help='continue after a failed compile')
    ap.add_argument('--strict', action='store_true', help='fail if toolchain file hashes differ from the verified install')
    ap.add_argument('--link-only', action='store_true', help='reuse existing <out>/obj files instead of compiling')
    ap.add_argument('--clean', action='store_true', help='delete the output directory first, including during a dry run')
    ap.add_argument('--wine', nargs='?', const='wine', default=None, metavar='WINE_CMD',
                    help='experimental, untested: run the VC8 tools under Wine (default command: wine); '
                         'enabled automatically when not on Windows')
    ap.add_argument('--dry-run', action='store_true',
                    help='print tool commands without executing them; output directories and a link response file are still created')
    args = ap.parse_args()
    global WINE, DRY_RUN
    DRY_RUN = args.dry_run
    if args.wine is None and os.name != 'nt':
        args.wine = 'wine'
        log('Not running on Windows: using Wine to run the VC8 tools (experimental, untested; see build/README.md).')
    if args.wine is not None:
        import shlex
        WINE = shlex.split(args.wine)

    man = json.loads(MANIFEST.read_text(encoding='utf-8'))
    vc = find_vc(args.vc)
    sdk = Path(args.sdk).resolve() if args.sdk else sub(vc, 'PlatformSDK')
    if not DRY_RUN and (not sub(sdk, 'lib').is_dir() or not sub(sdk, 'include').is_dir()):
        raise SystemExit('Platform SDK Include\\ and Lib\\ not found under ' + str(sdk) + ' (use --sdk)')
    out = Path(args.out).resolve()
    if args.clean and out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True, exist_ok=True)
    log('VC    :', vc)
    log('SDK   :', sdk)
    log('output:', out)
    if not DRY_RUN:
        check_toolchain(vc, sdk, args.strict)
    env = tool_env(vc)

    if not args.link_only:
        failed = compile_all(man, vc, sdk, out, env, max(1, min(args.jobs, 2)), args.keep_going)
        if failed:
            raise SystemExit('%d translation unit(s) failed: %s' % (len(failed), ', '.join(failed)))
    libs = build_native(man, vc, out, env)
    exe = link_all(man, vc, sdk, out, env, libs, force=args.progress)
    if DRY_RUN:
        log('dry run finished: no tool was executed')
        return 0
    result = exe
    log('linked', exe)
    if args.identical and FORCED_PROBLEMS:
        raise SystemExit('refusing --identical: the image was linked with /FORCE (%d unresolved, %d multiply defined); it is not a valid build'
                         % FORCED_PROBLEMS[0])
    if args.identical:
        stamp_meta = stamp_module()
        result = out / 'cod2rad_identical.exe'
        result.write_bytes(stamp_meta.apply_policy(exe.read_bytes(),
                                                   json.loads((HERE / 'meta_stamp.json').read_text(encoding='utf-8'))))
        log('stamped', result)
    digest = sha256(result)
    log('')
    log('sha256  ', digest)
    log('original', ORIGINAL_SHA256, '(%d bytes; yours: %d bytes)' % (ORIGINAL_SIZE, result.stat().st_size))
    if digest == ORIGINAL_SHA256:
        log('RESULT: IDENTICAL to the original cod2rad.exe')
        return 0
    log('RESULT: differs from the original cod2rad.exe (see build/README.md for comparison and toolchain checks)')
    if args.original:
        orig = Path(args.original)
        if sha256(orig) != ORIGINAL_SHA256:
            log('WARNING: --original is not the known cod2rad.exe (sha256 %s)' % sha256(orig))
        rep_text = section_report(result, orig)
        (out / 'diff_report.txt').write_text(rep_text + chr(10), encoding='utf-8')
        log('')
        log(rep_text)
    else:
        log('Pass --original <path to your cod2rad.exe> for byte counts, per-section differences and Rich-header counts.')
    return 0


if __name__ == '__main__':
    sys.exit(main())
