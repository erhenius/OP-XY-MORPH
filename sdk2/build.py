"""Morph R31 loader RC3. Local source checks or a verified build. No device I/O."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess as sp
import sys
import tempfile
import zipfile

HERE = Path(__file__).resolve().parent
MACHINE = HERE / 'morphcapture'
LAYOUT = HERE / 'layout.json'
LOCK = '33dd72b180bb1a674c5d543192ce65da27c9a18a3a2207de532ed7d94c2632df'
STOCK = '60358afdaa9b58ed40411602f6d5d4e1e3e02553ff2da7e25038e71dd002b52f'
IMAGE = '5bd39c34f134d9c12d3b1582cae594c0260bd0abc9760e22a2975dc94c3af8f6'
GNU = 'e4408a15b9be6cd911283f103a1a3f69e9a6b8c0'


def require(ok, message):
    if not ok:
        raise ValueError(message)


def digest(path):
    with path.open('rb') as src:
        return hashlib.file_digest(src, 'sha256').hexdigest()


def verify_files(root):
    lock = root / 'source-lock.json'
    require(digest(lock) == LOCK, 'Wrong source lock')
    pins = json.loads(lock.read_bytes())['files']
    files = set()
    for path in (root / 'morphcapture').rglob('*'):
        require(not path.is_symlink(), 'Linked controller file')
        if path.is_file():
            files.add(path.relative_to(root).as_posix())
    require(files == {k for k in pins if k.startswith('morphcapture/')}, 'Controller file list changed')
    for name, pin in pins.items():
        path = root / name
        require(not path.is_symlink() and digest(path) == pin, 'Input differs from RC3 - ' + name)


def unpack(work):
    verify_files(HERE)
    with zipfile.ZipFile(HERE / 'rc3-sources.zip') as archive:
        archive.extractall(work)
    sdk = work / 'sdk'
    sys.path[:0] = [str(sdk), str(HERE)]
    from tooling import local_platform, native, pipeline, startup_label
    from tooling.machines import collection, read_layout
    from tooling.native import liminal_loader as resident
    layout = read_layout(LAYOUT)
    require(layout == resident.IDENTITIES, 'Wrong RC3 resident layout')
    require(startup_label.release_version() == '0.9.2', 'Wrong SDK version')
    machines = [MACHINE] + [work / 'core/machines' / name for name in list(layout)[1:]]
    entries = [dict(path=p) for p in machines]
    content = sdk / 'profiles/opxy-1.2.1/content'
    catalog = content / 'op1_factory.json'
    require(digest(catalog) == pipeline.config()['stock_catalog_sha256'], 'Wrong catalog')
    with local_platform.session(entries, True) as stage:
        base = native.Collection(collection(entries, layout), local_platform.subscribers(),
                                 {native.LOADABLE_BASE: True})
        # Source-only checks. The SDK runs the complete profile review with the real OS at build time.
        stage.verify()
        require({m.id:m.identity for m in base} == resident.IDENTITIES, 'Wrong machine IDs')
        require({i.name:resident.tree_hash(i.files) for i in stage.items} == resident.PROVIDERS,
                'Wrong platform providers')
        require(stage.patched == {'sdk/platform/opxy-1.2.1/'+k:v for k,v in resident.PATCHED.items()},
                'Platform source mismatch')
        for machine in base:
            resident.check_machine(machine)
        assets = native.prepare_assets(catalog.read_bytes(), pipeline.config(), base)
    print('PASS | 0.9.2 | five residents | four local providers | layout and artwork', flush=True)
    return sdk, machines, content, layout, assets


def private(path):
    require(not path.is_symlink(), 'Use a direct path')
    path = path.resolve()
    require(not path.is_relative_to(HERE.parent) and
            not any((d / '.git').exists() for d in (path, *path.parents)),
            'Keep firmware and output outside the checkout and all Git repositories')
    return path


def destination(path):
    out = private(path)
    require(out.parent.is_dir() and not out.exists(), 'Choose a new folder under an existing directory')
    return out


def stock_file(path):
    stock = private(path)
    require(stock.is_file() and stock.stat().st_size == 2373336 and digest(stock) == STOCK,
            'Expected the original OP-XY OS 1.2.1')
    return stock


def run(cmd, cwd):
    env = {k: v for k, v in os.environ.items() if not k.startswith(('PYTHON', 'OPXY_'))}
    sp.run(cmd, check=True, cwd=cwd, env=env)


def linux_tools(sdk):
    # The SDK publishes hashes for Linux. It publishes prebuilt downloads for Mac and Windows.
    require(shutil.which('git') and shutil.which('docker'), 'Install Git and Docker or use --compiler')
    work = sdk.parent
    fork, out = work / 'fork', work / 'out'
    out.mkdir()
    run(['git', 'init', '-q', fork], work)
    run(['git', 'fetch', '--depth=1', '--no-tags',
         'https://github.com/deanm1278/blackfin-plus-gnu.git', GNU], fork)
    run(['git', 'checkout', '-q', '--detach', GNU], fork)
    with (sdk / 'tools/gcc/linux.Dockerfile').open('rb') as src:
        image = sp.check_output(['docker','build','--quiet','-'], stdin=src, cwd=work, text=True).strip()
    root = '/opt/opxy-toolchain'
    run(['docker', 'run', '--rm', '--network', 'none', '-u', f'{os.getuid()}:{os.getgid()}',
         '-e', 'HOME=/tmp', '-v', f'{sdk}:{root}/open-xy:ro', '-v', f'{fork}:{root}/fork',
         '-v', f'{out}:{root}/out', image, 'bash', root+'/open-xy/tools/gcc/build-linux.sh',
         root+'/fork', root+'/out/blackfin'], work)
    return out / 'blackfin'


def compiler(sdk, options):
    from tooling import pipeline, toolchain
    if options.compiler:
        tools = options.compiler.resolve(strict=True)
    elif pipeline.host_platform() == 'linux-x86_64':
        require(not options.archive, 'Use --compiler or the Docker build on Linux')
        tools = linux_tools(sdk)
    else:
        tools = sdk / 'local/toolchain'
        toolchain.fetch(toolchain.release_record(), tools, options.archive)
    toolchain.verify(tools)
    return tools


def build_args(sdk, machines, content, tools, stock, target):
    args = [sys.executable, '-EBsu', sdk/'sdk.py', 'build']
    for machine in machines:
        args += ['--machine', machine]
    return args + ['--allow-local-platform-extensions', '--stock-os', stock,
                   '--stock-content', content, '--layout', LAYOUT, '--loader-base',
                   '--memory', 'full', '--profiling', 'off', '--toolchain', tools/'bin',
                   '--compiler', tools, '--out', target]


def validate(paths, assets, host):
    require(all(paths.get(k) == v for k, v in assets.items()), 'Resident content changed')
    digest_os = hashlib.sha256(paths['os.ldr']).hexdigest()
    if host == 'linux-x86_64':
        require(digest_os == IMAGE, 'Linux output differs from the hardware-tested RC3 image')
    return digest_os


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--check', action='store_true', help='Offline source and layout check')
    mode.add_argument('--test', action='store_true', help='Also run host tests with sanitizers')
    mode.add_argument('--stock-os', type=Path, help='Original local OP-XY OS 1.2.1')
    parser.add_argument('--out', type=Path, help='New local output directory')
    tools = parser.add_mutually_exclusive_group()
    tools.add_argument('--compiler', type=Path, help='Existing pinned toolchain root containing bin/')
    tools.add_argument('--archive', type=Path, help='Pinned Mac or Windows compiler ZIP')
    args = parser.parse_args()
    require(sys.version_info[:2] == (3, 12) and __debug__, 'Use Python 3.12 with assertions enabled')
    if args.stock_os:
        require(args.out, 'Supply --out for a local build')
        stock, out = stock_file(args.stock_os), destination(args.out)
    else:
        require(not (args.out or args.compiler or args.archive), 'Build options need --stock-os')
    with tempfile.TemporaryDirectory(prefix='mrc3-') as name:
        work = Path(name).resolve()
        sdk, machines, content, layout, assets = unpack(work)
        if args.test:
            for test in (['test_platform.py'], ['test_host.py', '--sanitize']):
                run([sys.executable, '-IB', HERE / test[0], *test[1:]], sdk)
        if not args.stock_os:
            return
        from tooling import pipeline
        from verify_rc3 import report
        tool = compiler(sdk, args)
        host = pipeline.host_platform()
        print('Compiler verified |', host, '| building and rebuilding locally', flush=True)
        target = work / 'rc3-dev'
        run(build_args(sdk, machines, content, tool, stock, target), sdk)
        paths = report(target, layout)
        result = validate(paths, assets, host)
        receipt = dict(sdk='0.9.2', loader='1.8', host=host, source_lock=LOCK,
                       rc3_image_match=result == IMAGE,
                       files={k: hashlib.sha256(v).hexdigest() for k,v in sorted(paths.items())})
        out.mkdir(mode=0o700)
        for key, data in paths.items():
            dest = out / 'candidate' / key
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(data)
            require(digest(dest) == receipt['files'][key], 'Output readback failed')
        shutil.copyfile(target / 'layout.json', out / 'layout.json')
        (out / 'receipt.json').write_text(json.dumps(receipt, indent=2)+'\n', encoding='utf-8')
        print('PASS | local rebuild and readback |', out / 'candidate')
        print('OS SHA-256', result, '| tested image match', result == IMAGE)
        print('No device operation. Read docs/INSTALLATION.md before transferring anything.')


if __name__ == '__main__':
    try:
        main()
    except (ValueError, KeyError, OSError, sp.CalledProcessError, zipfile.BadZipFile) as exc:
        sys.exit(f'STOP | {exc} | No device operation. Do not use partial output.')
