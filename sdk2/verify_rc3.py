"""Independent post-link checks for the fixed RC3 base. No device I/O."""
import json
from pathlib import Path
import struct
from tooling import formats, pipeline
from tooling.loadable import budgets as b, loader_source as ls, xymod as x
from tooling.native import liminal_loader as profile

SITES = (0x84a00000, 0x89900000, 0x8e000000)


def check(ok, why):
    if not ok:
        raise ValueError(why)


def read(path):
    check(not path.is_symlink() and path.is_file(), str(path))
    return path.read_bytes()


def report(folder, layout):
    data = json.loads(read(folder/'manifest.json'))
    verified = json.loads(read(folder/'verification.json'))
    info = json.loads(read(folder/'analysis/compile-report.json'))
    check(data['target'] == 'opxy-1.2.1' and data['memory'] == 'full' and
          data['version'] == '0.9.2' and data['layout'] == layout, 'Wrong profile')
    check(json.loads((folder/'layout.json').read_bytes())['machines'] == layout, 'Layout changed')
    check(data['loadable'] == {'base':True, 'root':'/yaffs2', 'machines':[]}, 'Expected a separate loader base')
    check(verified['fresh_source_rebuild_matches'] and verified['original_entry_preserved'] and
          verified['profiling'] is False and verified['status']=='experimental-unqualified', 'Reconstruction')
    check(verified['linked']==list(profile.IDENTITIES) and
          sorted(i['id'] for i in data['platformExtensions'])==sorted(profile.PROVIDERS), 'Residents or services')
    check({'loadable','full_memory','liminal_final_notes','liminal_spray_voice',
           'input_audio','control','mixer','liminal_bars','extensions','player_buttons','audio_tick','telemetry',
           'multi_lfo','tape','samples','control_keys'} <= set(info['services']), 'Missing runtime service')
    check(all(not Path(k).is_absolute() and '..' not in Path(k).parts and
              formats.sha(read(folder/k)) == digest for k,digest in data['files'].items()), 'SDK file checksums')
    root=folder/'candidate'
    paths = {f.relative_to(root).as_posix():read(f) for f in root.rglob('*') if f.is_file()}
    check(set(paths)=={k[10:] for k in data['files'] if k.startswith('candidate/')} and len(paths)==9, 'Base files')
    check(0 < len(paths['os.ldr']) <= 8388608 and formats.sha(paths['os.ldr'])==verified['os_sha256'], 'OS image')
    check(info['host']==pipeline.host_platform() and verified['device_operations'] is False, 'Host or device')
    start = int(verified['pool_base'],16)
    check(start % 65536 == 0 and start + verified['pool_bytes'] == 0x8ffff000 and
          verified['pool_bytes'] >= (128<<20), 'Full pool layout')
    check(all(start <= a and a + b.FULL_BUDGET <= start+verified['pool_bytes'] for a in SITES), 'Placement')
    binary = read(folder/'analysis/module.bin')
    elf = read(folder/'analysis/module.elf')
    check(formats.sha(elf)==info['elf_sha256'] and
          formats.sha(binary)==info['module_sha256'], 'Native target')
    sections, syms = formats.elf32(elf)
    offset = syms['sdk_loader_exports']['value']-sections['.text']['address']
    for k,n in profile.IDENTITIES.items():
        fields = {'engine':'engine_id','effect':'fx_id','page':'fx_page_id' if 'effect' in n else 'page_id'}
        for key,value in n.items():
            check(syms[k+'_'+fields[key]]['value']==value, k+' native number')
    check({'liminal_final_attack','liminal_final_release','liminal_final_clear','sdk_aux_midi_control',
           'sdk_aux_pitch_contact','morphcapture_register','sdk_bar_press','sdk_bar_shift_press','sdk_bar_finish_frame','sdk_bar_dense_load','sdk_extensions_activate','sdk_bar_has_parked'} <= set(syms), 'Controller inputs')
    check(len([n for n in syms if 'platform3r31' in n])==38,'R31 helpers')
    calls = [p for p in (folder/'analysis/sdk').glob('prototype_liminal_triggers_*.s')
             if 'sdk_bar_has_parked' in p.read_text()]
    check(len(calls)==1, 'Print Player eligibility guard missing')
    names=ls.export_symbols(info['services'])
    check(0<=offset<=len(binary)-4*len(names) and len(names)==len(x.EXPORT_NAMES)==288, 'Export length')
    table=struct.unpack_from('<288I', binary, offset)
    check(list(table)==[syms[key]['value'] for key in names] and
          dict(zip(x.EXPORT_NAMES,table,strict=True))==info['loadable']['exports'], 'Actual loader table')
    check([k for k,name in enumerate(names) if name=='kit_missing']==[68], 'Unexpected missing export')
    check(formats.sha(json.dumps(list(x.EXPORT_NAMES[:223])).encode()) ==
          '34d59524cf4a744ecb68637c619875b60c9e26f7f501434a338ebc8545f26563', 'RC2 export ordinals')
    return paths
