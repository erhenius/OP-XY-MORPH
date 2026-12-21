"""Assemble the SDK 2 development machine in a fresh directory, without modifying release files."""
import argparse
import json
from pathlib import Path
import re
import shutil
import sys

HERE = Path(__file__).resolve().parent
MACHINE = HERE.parents[1] / 'machine' / 'morphcapture'
FEATURES = ['instrumentScreen', 'instrumentInput', 'instrumentMapping', 'guardedEdits',
            'performanceSources', 'presetStorage']
HEADERS = {'types': 'core/Types', 'audio': 'hardware/AudioFormat', 'q31': 'math/Q31',
           'track_control': 'track_control/TrackControl', 'draw': 'ui/Drawing'}
SHARED = ('core.h engine.cpp display.h display.cpp legacy_aux.hpp stock_plot.hpp '
          'performance_art.hpp trine_sweep.hpp trine_display_tables.inc ui_ids.hpp morph_hud.hpp morph_hud_snapshot.hpp '
          'morph_grid.hpp morph_menu_delay.hpp morph_hud_delay.hpp morph_logic.hpp morph_phrases.hpp '
          'morph_midi.hpp morph_pad.hpp morph_automation.hpp').split()


def assemble(sdk, dest, *, with_aux_inputs=False):
    sys.path.insert(0, str(sdk))
    from tooling.definition_v2 import upgrade
    dest.mkdir(parents=True, exist_ok=False)
    spec = upgrade(json.loads((MACHINE / 'definition.json').read_text()))
    resource = spec['resources']['trackControl']
    for key in ('panelKeys', 'midiControl', 'pitchPad', 'filePrefix'):
        del resource[key]
    resource.update(stateBytes=7600, presetPrefix='morph')
    manifest = dict(schema=1, sdk='^2.0', kind='synth', experimental=FEATURES,
                    description='Morph controller for SDK 2 development. Unique AUX 4 assignment.')
    if with_aux_inputs:
        manifest['platformExtensions'] = ['platform/auxperformance']
    for name, value in [('machine', manifest), ('definition', spec)]:
        (dest / (name + '.json')).write_text(json.dumps(value, indent=2) + '\n')
    for name in SHARED:
        body = (MACHINE / name).read_text()
        body = re.sub(r'<opxy/(\w+)\.hpp>', lambda m: '<opxy/' + HEADERS[m[1]] + '.hpp>', body)
        body = re.sub(r'\b(d|opxy::draw)::(keep|stroke|fill_and_stroke)\b', r'\1::Paint::\2', body)
        if name == 'morph_logic.hpp':
            body = body.replace('#include <stdint.h>\n', '')
        if name == 'display.cpp':
            body = body.replace('d::Input', 'opxy::SynthScreenInput')
            body = re.sub(r'\b(in|input)\.track\b', r'\1.track().firmwareIndex()', body)
            body = body.replace('in.elapsed', 'in.elapsed()')
        (dest / name).write_text(body)
    shutil.copyfile(MACHINE / 'panel.svg.fragment', dest / 'panel.svg.fragment')
    for name in ('Motion.hpp', 'Scenes.hpp', 'Project.hpp', 'Persistence.hpp'):
        shutil.copyfile(HERE / name, dest / name)
    for path in (HERE / 'controller').iterdir():
        if path.suffix in ('.hpp', '.cpp'):
            shutil.copyfile(path, dest / path.name)
    if not with_aux_inputs:
        return dest
    provider = Path('platform/auxperformance/platform-extension.json')
    (dest / provider).parent.mkdir(parents=True)
    shutil.copyfile(HERE / provider, dest / provider)
    return dest


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('sdk', type=Path)
    parser.add_argument('output', type=Path, help='Parent of a new morphcapture folder')
    parser.add_argument('--with-aux-inputs', action='store_true',
                        help='Include the local MIDI and pitch provider. Requires authenticated stock OS.')
    args = parser.parse_args()
    print(assemble(args.sdk.resolve(), args.output.resolve() / 'morphcapture',
                   with_aux_inputs=args.with_aux_inputs))
