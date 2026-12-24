"""Run Morph's generated control and display bindings through the SDK host fixtures."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile


HERE = Path(__file__).resolve().parent
MACHINE = HERE / 'morphcapture'


def run(sdk, cxx, sanitize):
    from platform_fixture import copy_unit
    from prepare import verify
    from tooling import local_platform
    from tooling.machines import read_layout
    verify(sdk)
    layout = read_layout(HERE / 'layout.json')
    if layout.get('morphcapture') != dict(engine=68, page=228):
        raise SystemExit('R31 requires Morph 68 / 228')
    prototypes = [local_platform.parse(p) for p in (MACHINE/'platform').iterdir() if p.is_dir()]
    if {p.name:len(p.redirects) for p in prototypes} != dict(
            auxperformance=2, liminal_notes=0, liminal_mic=2, liminal_triggers=0):
        raise SystemExit('R31 platform provider mismatch')
    from test_extension_runtime import map_stock
    from tooling import boundary, platform_files
    from tooling.adapters import generate_control, generate_display, generate_screen_order
    from tooling.formats import require
    from tooling.machines import machine_at

    # Host fixtures provide the platform services. Preserve the target manifest on disk.
    with tempfile.TemporaryDirectory(prefix='morph-r31-') as work:
        import shutil
        folder = Path(work)
        source = folder / 'morphcapture'
        shutil.copytree(MACHINE, source, ignore=shutil.ignore_patterns('platform'))
        path = source / 'machine.json'
        spec = json.loads(path.read_text())
        spec.pop('platformExtensions')
        path.write_text(json.dumps(spec))
        machine = machine_at(source)
        map_stock(folder)
        for name in ('TrackControl.cpp', 'InstrumentPanel.hpp', 'GuardedEdits.inc',
                     'PerformanceSources.inc', 'PresetStorage.inc', 'TrackControlProject.cpp',
                     'ProjectFiles.hpp', 'ProjectCompanion.hpp'):
            copy_unit(folder, name)
        generate_control(folder, machine)
        generate_display(folder, machine=machine)
        generate_screen_order(folder)
        options = [cxx, '-std=c++17', '-Wall', '-Werror', '-O1', '-DOPXY_SDK_V2=1',
                   '-I' + str(source), '-I' + str(sdk / 'sdk/include')]
        for name in ('control_binding.cpp', 'display_binding.cpp'):
            unit = folder / name
            result = subprocess.run([*options, '-H', '-nostdinc++', '-ffreestanding', '-fno-exceptions',
                                     '-fno-rtti', '-fsyntax-only', unit], capture_output=True, text=True)
            require(result.returncode == 0, result.stderr)
            boundary.check_edges(result.stderr, unit, folder, strict=True)
        for path in source.glob('*'):
            if path.suffix in ('.h', '.hpp', '.cpp', '.inc'):
                boundary.warn_qualified(path.read_text(), path.name, strict=True)
        flags = ['INSTRUMENT_SCREEN', 'INSTRUMENT_INPUT', 'INSTRUMENT_MAPPING', 'GUARDED_EDITS',
                 'PERFORMANCE_SOURCES', 'PERFORMANCE_MIDI', 'PERFORMANCE_PAD', 'PRESET_STORAGE']
        options += ['-DOPXY_' + flag + '=1' for flag in flags]
        if sanitize:
            options += ['-fsanitize=address,undefined', '-fno-omit-frame-pointer',
                        '-fno-sanitize-recover=all']
            if sys.platform.startswith('linux'):
                options.append('-no-pie')
        notes = MACHINE / 'platform/liminal_notes'
        options.extend(['-I'+str(notes), '-I'+str(sdk/'sdk/platform/opxy-1.2.1/player'),
                        '-DMORPH_TEST_PRINT=1'])
        for unit in (source/'tests/note_test.cpp', HERE/'tests/hocket_idle.cpp',
                     HERE/'tests/spray_clock_test.cpp', HERE/'tests/spray_test.cpp'):
            target = folder / unit.stem
            subprocess.run([*options, '-I'+str(HERE/'tests/mock'), unit, '-o', target], check=True)
            subprocess.run([target], cwd=folder, check=True, timeout=60)
        mic = MACHINE / 'platform/liminal_triggers'
        units = [mic / name for name in ('music.cpp','menu.cpp','core/settings.cpp','core/mic_triggers.cpp')]
        subprocess.run([*options, '-I'+str(mic), HERE/'tests/mic_menu.cpp', *units,
                        '-o', folder/'mic_menu'], check=True)
        subprocess.run([folder/'mic_menu'], cwd=folder, check=True, timeout=30)
        binary = folder / 'controller'
        subprocess.run([*options, '-I'+str(source/'tests'), '-I' + str(folder), '-I' + str(sdk / 'tests/fixtures'),
                        *platform_files.FLAGS, HERE / 'tests/controller_test.cpp',
                        folder / 'display_binding.cpp', folder / 'TrackControlProject.cpp',
                        folder / 'screen_order.cpp', '-o', binary], check=True)
        subprocess.run([binary], check=True, cwd=folder, timeout=60)
        for case in ('live','sweep','edit','capture','return','clean','mute','deferred','timed','timedmute'):
            subprocess.run([binary, 'return', case], check=True, cwd=folder, timeout=60)
        for engine in ('late', 'sweep', '2', '3', '30'):
            subprocess.run([binary, engine], check=True, cwd=folder, timeout=60)


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('sdk', type=Path)
    parser.add_argument('--cxx', default='c++')
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    sdk = args.sdk.resolve()
    sys.path[:0] = [str(Path(__file__).resolve().parent), str(sdk), str(sdk / 'tests')]
    run(sdk, args.cxx, args.sanitize)
