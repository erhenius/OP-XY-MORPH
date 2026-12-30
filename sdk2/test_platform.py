"""Host compiler check of local provider C++ and exact, freshly rebased platform fragments."""
import sys, os, re, subprocess as sp, tempfile
from pathlib import Path
SDK=Path.cwd()
sys.path.insert(0,str(SDK))
from tooling import local_platform as lp, platform_files as pf, full_memory
from tooling.native.services import stock_symbols
from tooling.pipeline import config
from tooling.native.units import sdk_unit_defines
M = Path(__file__).resolve().parent/'morphcapture'
if sys.flags.optimize: sys.exit("Assertions must be enabled")
with lp.session([dict(path=M)],True) as stage, tempfile.TemporaryDirectory() as tmp:
    stage.verify()
    assert len(stage.patched)==4 and len(stage.units)==16
    assert {i.name:len(i.redirects) for i in stage.items}==dict(auxperformance=2,liminal_mic=2,liminal_notes=0,liminal_triggers=0)
    platform=stage.root/pf.BASE
    sdk=config()
    profile=full_memory.full_profile(sdk)
    place=full_memory.place_for(profile)
    layout=full_memory.load_map()
    ranges=full_memory.parsed_ranges(layout)
    assert layout['stock_sha256']==sdk['stock_sha256']
    references=dict(re.findall(r'OPXY_STOCK_AT\((\w+), ([0-9a-f]{8})\);',(platform/'track/TrackControl.cpp').read_text().split('namespace opxy::platform::r31 {')[-1]))
    assert len(references)==len(set(references.values()))==36
    original={'stock_'+k for k in references.values()}
    mapped=stock_symbols(original,place)
    assert len(set(mapped.values()))==36 and all(v!=int(k[6:],16) and v==full_memory.translate_address(ranges,int(k[6:],16)) for k,v in mapped.items())
    print('PASS 36 named R31 references relocated once against the SDK map',flush=True)
    for p in (M/'platform').rglob('*'):
        if p.suffix in ('.hpp','.cpp','.inc'):
            assert not re.search(r'\b0x8[4-f][a-f0-9]{6}\b',p.read_text()),p
    from tooling import native
    from tooling.native import liminal_loader as rc, mic_transport, settings, bar_service, services, units
    from tooling.machines import collection
    # Exercise the resident layout and service graph without making an image.
    entries=[dict(path=M)]+[dict(path=SDK.parent/'core/machines'/k) for k in list(rc.IDENTITIES)[1:]]
    base=native.Collection(collection(entries, rc.IDENTITIES),lp.subscribers(),{native.LOADABLE_BASE:True})
    assert {m.id:m.identity for m in base}==rc.IDENTITIES
    assert {x.name:rc.tree_hash(x.files) for x in stage.items}==rc.PROVIDERS
    assert stage.patched=={'sdk/platform/opxy-1.2.1/'+k:v for k,v in rc.PATCHED.items()}
    for m in base: rc.check_machine(m)
    assert [x.id for x in base.extensions]==['liminal_notes']
    assert mic_transport.with_transport(sdk,stage,base) is sdk
    notes=next(x for x in stage.items if x.name=='liminal_notes')
    bars=bar_service.with_bar_service(settings.spray_profile(sdk,notes))
    loaded=full_memory.full_profile(bars)
    selected=services.selected_services(loaded,base)
    assert {'telemetry','audio_tick','control_keys','samples','tape','multi_lfo',
            'drum_locks','liminal_bars',settings.SPRAY_SERVICE}<=selected
    services.check_companion_room(base, selected)
    steps=[step for _,_,step in native.plan(base,loaded)]
    assert all(steps.count(name)==1 for name in (*units.BAR_UNITS,'telemetry_native','track_control',
                                                'track_control_project','extension_stock'))
    assert not any('liminal_sampler_input' in name for name in loaded['services'])
    # Compare declared ranges only. The build still requires authenticated stock bytes.
    declared=[(int(p['address'],16), p['length']) for p in bars['patches']]
    declared.extend((int(row['at'],16),4) for item in stage.items for row in item.redirects)
    declared.extend((address,8) for _,address,_ in settings.LIMINAL_SITES)
    assert len(declared)==rc.RESIDENT_EDITS+rc.BAR_EDITS
    for where in (lambda x:x,place):
        spans=sorted((where(a),where(a)+n) for a,n in declared)
        assert all(i[1]<=j[0] for i,j in zip(spans,spans[1:]))
    print('PASS 5 resident sources, loader services, 4 providers, 569 disjoint declarations before and after placement')
    opts=list(sdk_unit_defines(loaded,base))
    # Exercise both input paths in the host fixture. Runtime redirects still require stock verification.
    performance=next(item for item in stage.items if item.name=='auxperformance')
    assert {r['to'] for r in performance.redirects}=={'sdk_aux_midi_control','sdk_aux_pitch_contact'}
    opts.extend(['-DOPXY_PERFORMANCE_MIDI=1','-DOPXY_PERFORMANCE_PAD=1','-DOPXY_SDK_V2=1'])
    print('Host platform options',opts,flush=True)
    common=[os.environ.get('CXX','g++'),'-std=gnu++17','-Wall','-Werror','-ffreestanding','-fno-exceptions','-fno-rtti','-nostdinc++','-O2','-fno-threadsafe-statics','-c','-I'+str(SDK/'sdk/include'),*opts]
    flags=[s.replace(str(SDK/'sdk/platform'),str(stage.root/'sdk/platform')) for s in pf.FLAGS]
    targets=[(path,stage.paths(item)) for path,item in stage.units.values()]
    targets.extend((path,[]) for path in stage.handlers.values())
    targets.extend((stage.root/f,[]) for f in stage.patched if f.endswith('.cpp'))
    targets.extend((platform/file,[]) for file in ('track/TrackControlProject.cpp','project/ProjectCompanion.cpp'))
    failed=[]
    target_only=[]
    imports=set()
    exported=set()
    stock=set(re.findall(r'OPXY_STOCK(?:_AT)?\((?:\w+, )?([0-9a-f]{8})\)',(platform/'runtime/Stock.hpp').read_text()))
    old_addresses=stock | set(references.values())
    for i,(src,extra) in enumerate(targets):
        if src.name == 'TelemetryNative.cpp':
            # XyStock.hpp requires real Blackfin code generation and 32-bit pointers.
            target_only.append(src.name)
            continue
        obj=Path(tmp)/f'{i}.o'
        loader_flags=[]
        if src.name in ('TrackControl.cpp','TrackControlProject.cpp','ProjectCompanion.cpp','ExtensionStock.cpp'):
            loader_flags.append('-DOPXY_MULTI_LFO')
        if src.name=='TrackControl.cpp':
            loader_flags.append('-DOPXY_TAPE_HOST=1')
        p=sp.run(common+loader_flags+flags+['-I'+p for p in extra]+[src,'-o',obj],capture_output=True,text=True)
        if p.returncode:
            print(src.name,p.stderr[:1350],flush=True)
            failed.append(src.name)
            continue
        if not sys.platform.startswith("linux"): continue
        symbols=sp.check_output(['nm','-C',obj],text=True)
        for t,name in re.findall(r'\b(\w) opxy::platform::r31::(\w+)',symbols):
            if t=='U': imports.add(name)
            else: exported.add(name)
        if src.is_relative_to(M):
            # Host stock helpers would inline the old platform addresses as constants.
            # Catch those calls even when the SDK header itself has no raw import.
            code=sp.check_output(['objdump','-dr',obj],text=True)
            literals=set(re.findall(r'\b(?:0x)?(8[4-f][a-f0-9]{6})\b',code))
            assert not literals & old_addresses,(src.name,literals & old_addresses)
    if not failed and sys.platform.startswith('linux'):
        expected=set(references) | {'shiftHeld','projectTempo'}
        assert imports == exported == expected,(imports ^ expected, exported ^ expected)
        assert {'shiftHeld','projectTempo'} <= imports
        print('Host platform bindings',len(imports),'used,',len(exported),'defined')
    stage.verify()
    print('Host objects',len(targets)-len(target_only)-len(failed),'/',len(targets),'failed',failed,'Blackfin only',target_only)
    if failed: sys.exit(1)
