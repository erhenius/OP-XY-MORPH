"""Host-only R31 loader regression suite. No release, firmware or device commands."""
from pathlib import Path
import tempfile, subprocess as sp, sys, shutil, json, os
HERE = Path(__file__).resolve().parent
SDK = Path.cwd().resolve()
sys.path[:0] = [str(SDK), str(SDK/'tests')]
from tooling import platform_files
from tooling.adapters import generate_control, generate_display, generate_screen_order
from tooling.machines import machine_at
from platform_fixture import copy_unit
from test_extension_runtime import map_stock
from tooling import boundary

M = HERE/'morphcapture'
cxx = os.environ.get('CXX','g++')
if sys.flags.optimize:
    raise SystemExit('Run tests with assertions enabled')
def exercise(folder):
    panel = folder/'morphcapture'
    shutil.copytree(M,panel,ignore=shutil.ignore_patterns('platform'))
    spec = panel/'machine.json'
    data = json.loads(spec.read_bytes())
    # Host fixtures implement the platform. This temporary machine is never packaged.
    data.pop('platformExtensions')
    spec.write_text(json.dumps(data))
    machine = machine_at(panel)
    flags = [cxx,'-std=c++17','-Wall','-Werror','-O1','-DOPXY_SDK_V2=1',
             '-I'+str(panel),'-I'+str(SDK/'sdk/include')]
    map_stock(folder)
    for name in ('TrackControl.cpp','InstrumentPanel.hpp','GuardedEdits.inc','PerformanceSources.inc',
                 'PresetStorage.inc','TrackControlProject.cpp','ProjectFiles.hpp','ProjectCompanion.hpp'):
        copy_unit(folder,name)
    generate_control(folder,machine)
    generate_display(folder,machine=machine)
    generate_screen_order(folder)
    for name in ('control_binding.cpp','display_binding.cpp'):
        obj = folder/name
        check = sp.run([*flags,'-H','-nostdinc++','-ffreestanding','-fno-exceptions','-fno-rtti',
                        '-fsyntax-only',obj],capture_output=True,text=True)
        if check.returncode: raise RuntimeError(check.stderr[-2000:])
        boundary.check_edges(check.stderr,obj,folder,strict=True)
    for path in panel.glob('*'):
        if path.suffix in ('.h','.hpp','.cpp','.inc'):
            boundary.warn_qualified(path.read_text(),path.name,strict=True)
    flags += ['-DOPXY_'+k+'=1' for k in ('INSTRUMENT_SCREEN','INSTRUMENT_INPUT','INSTRUMENT_MAPPING',
             'GUARDED_EDITS','PERFORMANCE_SOURCES','PERFORMANCE_MIDI','PERFORMANCE_PAD','PRESET_STORAGE')]
    flags.append('-DOPXY_RESIDENT_PRESETS(X)=X(morphcapture,5)')
    if '--sanitize' in sys.argv:
        flags += ['-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-sanitize-recover=all']
        if sys.platform.startswith('linux'): flags.append('-no-pie')
    notes=M/'platform/liminal_notes'
    flags.extend(['-I'+str(notes),'-I'+str(SDK/'sdk/platform/opxy-1.2.1/player'),'-DMORPH_TEST_PRINT=1'])
    def test(name,units,runs):
        binary=folder/name
        sp.run([*flags,*units,'-o',binary],check=True)
        for args in runs: sp.run([binary,*args],cwd=folder,check=True,timeout=60)
        print('PASS',name,len(runs),flush=True)
    if '--controller' not in sys.argv:
        for unit in (panel/'tests/note_test.cpp', HERE/'tests/hocket_idle.cpp',
                     HERE/'tests/spray_clock_test.cpp', HERE/'tests/spray_test.cpp'):
            test(unit.stem,['-I'+str(HERE/'tests/mock'),unit],[()])
        mic=M/'platform/liminal_triggers'
        test('mic_menu',['-I'+str(mic),HERE/'tests/mic_menu.cpp',*[mic/s for s in
             ['music.cpp','menu.cpp','core/settings.cpp','core/mic_triggers.cpp']]],[()])
    runs = [()]+[('return',x) for x in ('live','sweep','edit','capture','return','clean','mute','deferred','timed','timedmute')]
    runs += [(s,) for s in ('late','sweep','2','3','30')]
    test('controller',['-I'+str(panel/'tests'),'-I'+str(folder),'-I'+str(SDK/'tests/fixtures'),
         *platform_files.FLAGS,HERE/'tests/controller_test.cpp',folder/'display_binding.cpp',
         folder/'TrackControlProject.cpp',folder/'screen_order.cpp'],runs)
with tempfile.TemporaryDirectory(prefix='r31-host-') as name:
    exercise(Path(name))
