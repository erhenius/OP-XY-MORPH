"""Build the Morph R31 reference collection locally. No stage or device operations."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

HERE = Path(__file__).resolve().parent
MACHINE = HERE / 'morphcapture'
LAYOUT = HERE / 'layout.json'
SDK_TREE = '7fed40e09cbd419ee51abbe7cfce5f375a0a0c39'
sys.path.insert(0, str(HERE))
from prepare import PIN, verify


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def sources(sdk):
    def git(*args):
        return subprocess.check_output(['git', '-C', sdk, *args], text=True).strip()

    require(git('rev-parse', 'HEAD') == PIN, 'Wrong upstream SDK revision')
    require(git('write-tree') == SDK_TREE, 'R31 SDK patch set differs. Prepare a fresh copy.')
    git('diff', '--quiet', '--')
    require(not git('ls-files', '--others', '--exclude-standard'),
            'Unexpected files in the SDK. Prepare a fresh copy.')
    verify(sdk)
    sys.path.insert(0, str(sdk))
    from tooling import local_platform, pipeline, runtime
    from tooling.machines import read_layout

    require(read_layout(LAYOUT) == {'morphcapture': {'engine': 68, 'page': 228}},
            'Use the unmodified one-controller example layout')
    owners, providers = local_platform.prepare([{'path': str(MACHINE)}])
    require(set(owners) == {MACHINE} and {p.name for p in providers} ==
            {'auxperformance', 'liminal_notes', 'liminal_mic', 'liminal_triggers'},
            'Incomplete Morph platform dependencies')
    profile = pipeline.config()
    require(profile['id'] == 'opxy-1.2.1' and profile['reserved_bytes'] == 2097152,
            'Unexpected SDK profile')
    content = sdk / 'profiles/opxy-1.2.1/content'
    require(digest(content/'op1_factory.json') == profile['stock_catalog_sha256'],
            'SDK stock catalog mismatch')
    pins = pipeline.toolchains()
    release = pins['hosts'][pins['release']]
    require(release['compiler'][runtime.ARCHIVE] and release['download']['sha256']
            and pins['hosts']['darwin-arm64']['download']['sha256'], 'Missing SDK tool pins')
    print('Morph R31 | SDK, controller, four providers, stock catalog and layout verified', flush=True)
    return profile, content


def unpack_runtime(archive, record, member, expected):
    require(digest(archive) == record['sha256'], 'Release tool archive mismatch')
    name = record['folder'] + '/' + member
    with zipfile.ZipFile(archive) as package:
        require(package.namelist().count(name) == 1 and
                package.getinfo(name).file_size <= 16 * 1024 * 1024, 'Invalid runtime member')
        data = package.read(name)
    require(hashlib.sha256(data).hexdigest() == expected, 'Blackfin runtime mismatch')
    return data


def prepare_tools(sdk):
    from tooling import pipeline, runtime, toolchain
    tools = sdk / pipeline.TOOLCHAIN_HOME
    require(tools.resolve() == tools and not tools.with_name(tools.name+'.partial').exists(),
            'Use a fresh SDK directory without redirected or partial tools')
    toolchain.fetch(toolchain.release_record(), tools)
    pins = pipeline.toolchains()
    release = pins['hosts'][pins['release']]
    expected = release['compiler'][runtime.ARCHIVE]
    library = sdk / 'local/liminal_notes' / runtime.ARCHIVE
    require(library.resolve() == library, 'Redirected runtime path')
    if not library.exists():
        record = release['download']
        print('Checking the release tool archive for the pinned Blackfin library.', flush=True)
        with tempfile.TemporaryDirectory() as work:
            archive = Path(work) / 'release.zip'
            toolchain.download(record['url'], archive)
            data = unpack_runtime(archive, record, runtime.ARCHIVE, expected)
        library.parent.mkdir(parents=True, exist_ok=True)
        with library.open('xb') as f:
            f.write(data)
    require(digest(library) == expected, 'Cached Blackfin runtime mismatch')
    return tools


def output_path(path, sdk):
    path = path.absolute()
    require(path.name.endswith('-dev') and not path.exists() and not path.is_symlink(),
            'Choose an unused output folder ending in -dev')
    path = path.resolve()
    require(path.parent.is_dir() and not any(path.is_relative_to(r) for r in (sdk, HERE.parent)),
            'Use an existing parent directory outside both repositories')
    return path


def build_args(sdk, stock, content, output, tools):
    return [sys.executable, '-B', sdk/'sdk.py', 'build', '--machine', MACHINE,
            '--stock-os', stock, '--stock-content', content, '--layout', LAYOUT,
            '--out', output, '--profiling', 'off', '--allow-local-platform-extensions',
            '--toolchain', tools/'bin', '--compiler', tools]


def verify_result(output):
    report = json.loads((output/'verification.json').read_text())
    manifest = json.loads((output/'manifest.json').read_text())
    image = output/'candidate/os.ldr'
    require(report['fresh_source_rebuild_matches'] is True and
            report['original_entry_preserved'] is True and report['profiling'] is False
            and report['os_sha256'] == digest(image) == manifest['files']['candidate/os.ldr'],
            'SDK rebuild or image verification failed')
    require(manifest['layout'] == json.loads(LAYOUT.read_text())['machines'],
            'SDK layout changed during build')
    print('Local R31 rebuild matched |', report['os_sha256'])
    print('Review the local package at', output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('sdk', type=Path, help='Copy made by sdk2/prepare.py')
    parser.add_argument('--check', action='store_true', help='Offline source check only')
    parser.add_argument('--stock-os', type=Path, help='Local original OP-XY OS 1.2.1')
    parser.add_argument('--out', type=Path, help='New local package folder ending in -dev')
    args = parser.parse_args()
    if args.check and (args.stock_os or args.out):
        parser.error('--check takes no stock or output arguments')
    if not args.check and not (args.stock_os and args.out):
        parser.error('Choose --check, or supply both --stock-os and --out')
    sdk = args.sdk.resolve(strict=True)
    profile, content = sources(sdk)
    if args.check:
        print('Source check only. No compiler, OS image or device used.')
        return
    from tooling import pipeline
    out = output_path(args.out, sdk)
    stock = args.stock_os.resolve(strict=True)
    require(stock.is_file() and digest(stock) == profile['stock_sha256'],
            'Expected the original OP-XY OS 1.2.1. No tools downloaded.')
    require(pipeline.host_platform() == 'darwin-arm64', 'Local build requires Apple silicon macOS')
    tools = prepare_tools(sdk)
    print('Building and checking the local package. No transfer.', flush=True)
    # The SDK normally prints generic transfer instructions on success.
    # This recipe stops at local review and keeps compiler errors on stderr.
    proc = subprocess.run(build_args(sdk, stock, content, out, tools), cwd=sdk,
                          stdout=subprocess.PIPE, text=True)
    if proc.returncode:
        if proc.stdout:
            print(proc.stdout[-3000:], file=sys.stderr)
        raise ValueError('SDK build failed')
    verify_result(out)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError, zipfile.BadZipFile) as exc:
        sys.exit(f'Stopped | {exc}')
