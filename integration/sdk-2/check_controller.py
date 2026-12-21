"""Run Morph's generated control and display bindings through the SDK host fixtures."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile


def run(sdk, cxx, sanitize):
    from assemble import HERE, MACHINE, assemble
    from platform_fixture import copy_unit
    from test_extension_runtime import map_stock
    from tooling import boundary, definition_v2, local_platform, migrate, platform_files
    from tooling.adapters import generate_control, generate_display, generate_screen_order
    from tooling.formats import require
    from tooling.machines import machine_at

    with tempfile.TemporaryDirectory(prefix='morph-controller-') as work:
        folder = Path(work)
        source = assemble(sdk, folder / 'morphcapture')
        machine = machine_at(source)
        # The release's patched SDK had four extra resource declarations.
        # Compare the exact saved identity before making an SDK-readable copy.
        prior = json.loads((MACHINE / 'definition.json').read_text())
        require(prior['id'] == machine.id and
                definition_v2.identity(prior) == definition_v2.identity(machine.definition),
                'Changed machine or saved parameter identity')
        resource = prior['resources']['trackControl']
        for field, expected in [('panelKeys', True), ('midiControl', 15),
                                ('pitchPad', True), ('filePrefix', 'morph')]:
            require(resource.pop(field) == expected, 'Review legacy declaration ' + field)
        baseline = folder / 'legacy-control-fields.json'
        baseline.write_text(json.dumps(prior))
        migrate.migrate(source, True, against=baseline, suggestions=False)
        local = assemble(sdk, folder / 'local' / 'morphcapture', with_aux_inputs=True)
        provider = local_platform.parse(local / 'platform' / 'auxperformance')
        require(len(provider.redirects) == 2, 'Missing local input declarations')
        require(all(p.read_bytes() == (local / p.name).read_bytes() for p in source.iterdir()
                    if p.name != 'machine.json'), 'Local profile changed the machine sources')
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
        binary = folder / 'controller'
        subprocess.run([*options, '-I' + str(folder), '-I' + str(sdk / 'tests/fixtures'),
                        *platform_files.FLAGS, HERE / 'controller_test.cpp',
                        folder / 'display_binding.cpp', folder / 'TrackControlProject.cpp',
                        folder / 'screen_order.cpp', '-o', binary], check=True)
        subprocess.run([binary], check=True, cwd=folder, timeout=60)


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
