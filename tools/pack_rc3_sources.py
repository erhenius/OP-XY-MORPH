"""Reproduce the build inputs from clean, pinned public Git trees. No device or firmware."""
from pathlib import Path
import argparse
import hashlib
import json
import subprocess as sp
import tempfile
import zipfile

HERE = Path(__file__).resolve().parents[1] / 'sdk2'
SDK = '43dd217ee52485f4387a30a6237ed437a827fc1d'
CORE = '46feb2202e00853761062b68d81605c33280bd17'
PATCH = '1a095c83eb02971c2b2bc46a24d277eade56f6a499a70e9815e7e68b5fdcc820'
TREES = {'sdk': '1892953cdd982b0067ed5245ffbe3774adf1dc20', 'core': '71c99530f97a87610f983c1a55584c9a9c007cc5'}
INPUTS = {
    'sdk': ('LICENSE', 'VERSION', 'sdk.py', 'builder/core.mjs', 'catalog', 'linker', 'sdk', 'profiles',
            'tooling', 'extensions', 'tools/gcc', 'tests/test_sample_services.py', 'tests/test_extension_runtime.py',
            'tests/platform_fixture.py', 'tests/machine_fixtures.py', 'tests/fixtures/track_control.cpp',
            'tests/fixtures/host_heap.hpp', 'tests/fixtures/machines/probepads/player.cpp', 'tests/fixtures/guarded_edits.inc', 'tests/fixtures/preset_storage.inc',
            'tests/fixtures/performance_sources.inc'),
    'core': ('LICENSE', 'machines/fm2op', 'machines/macroosc', 'machines/ringmod', 'machines/timestretch')
}


def git(root, *args):
    return sp.check_output(['git', '-C', str(root), *args], text=True).strip()


def require(value, message):
    if not value:
        raise ValueError(message)


def pack(parent, dest):
    with zipfile.ZipFile(dest, 'x') as out:
        for name, paths in INPUTS.items():
            repo = parent / name
            require(git(repo, 'write-tree') == TREES[name], 'Unexpected Git tree for ' + name)
            require(not git(repo, 'diff', '--name-only') and not git(repo, 'ls-files', '--others', '--exclude-standard'),
                    'Unexpected local changes in ' + name)
            for path in sorted(git(repo, 'ls-files', '--', *paths).splitlines()):
                f = repo / path
                require(f.is_file() and not f.is_symlink() and f.suffix.lower() not in
                        {'.ldr','.tfw','.oxy','.xy','.zip','.xymod','.exe','.elf','.o','.pyc','.bin'}, path)
                data = f.read_bytes()
                data.decode('utf-8')  # core.mjs contains embedded NULs in a JS string.
                info = zipfile.ZipInfo(name + '/' + path)
                info.create_system = 3
                info.external_attr = 0o100644 << 16
                out.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('out', type=Path, help='New ZIP file')
    parser.add_argument('--local', type=Path, help='Existing pinned, patched sdk/ and core/ trees')
    args = parser.parse_args()
    patch = HERE / 'rc3-sdk.patch'
    require(hashlib.sha256(patch.read_bytes()).hexdigest() == PATCH, 'Modified SDK patch')
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        if args.local:
            root = args.local.resolve()
        else:
            for name, repo, commit in [('sdk','open-xy',SDK), ('core','open-xy-core-machines',CORE)]:
                folder = root / name
                folder.mkdir()
                git(folder, 'init', '-q')
                git(folder, 'config', 'core.autocrlf', 'false')
                git(folder, 'fetch', '-q', '--no-tags', '--depth=1', 'https://github.com/etcetc000/'+repo+'.git', commit)
                git(folder, 'checkout', '-q', '--detach', 'FETCH_HEAD')
                require(git(folder,'rev-parse','HEAD') == commit, 'Wrong upstream commit')
            git(root/'sdk', 'apply', '--index', '--whitespace=nowarn', str(patch))
        pack(root, args.out)
    print(hashlib.sha256(args.out.read_bytes()).hexdigest(), args.out)


if __name__ == '__main__':
    main()
