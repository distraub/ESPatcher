#!/usr/bin/env python3
"""Build instrument-independent ABI 2 virtual-device modules. No host source changes."""
import os,struct,subprocess,json,runpy,argparse,re,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SDK=Path(os.environ.get('WASI_SDK_PATH','/private/tmp/wasi-sdk-25.0-arm64-macos'))
def leb(n):
 out=bytearray()
 while True:
  b=n&127;n>>=7;out.append(b|(128 if n else 0))
  if not n:return out
exports=['ep_version','ep_init','ep_event','ep_render','ep_tick','ep_frame','ep_feedback','ep_state_buffer','ep_save','ep_load','ep_frame_width','ep_frame_height']
def build(source,dest,identifier,name,memory=262144,extra=(),target="cardputer-adv"):
 for value,size in [(identifier,48),(name,64)]:
  if not value or len(value.encode('ascii'))>=size or any(ord(c)<32 or ord(c)>126 for c in value):raise ValueError('Invalid device descriptor text')
 if not re.fullmatch('[a-z0-9_-]+',identifier):raise ValueError('Invalid module identity')
 if memory<131072 or memory>4194304 or memory%65536:raise ValueError('Invalid fixed memory budget')
 if target not in ["cardputer-adv","sector-es1"]:raise ValueError("Unsupported device profile")
 width,height=(320,240) if target=="sector-es1" else (240,135)
 extra=[*extra,f"-DEP_WIDTH={width}",f"-DEP_HEIGHT={height}"]
 dest=ROOT/dest;dest.parent.mkdir(parents=True,exist_ok=True)
 if Path(source).suffix in ['.cpp','.cc']:
  with tempfile.TemporaryDirectory(prefix='ep-device-cpp-') as folder:
   inputs=[ROOT/source,ROOT/'Runtime/format.c',ROOT/'Runtime/profile.c']+[Path(x) for x in extra if not x.startswith('-')]
   flags=[x for x in extra if x.startswith('-')]
   objects=[]
   for index,item in enumerate(inputs):
    cpp=item.suffix in ['.cpp','.cc'];obj=Path(folder)/f'{index}.o';objects.append(str(obj))
    subprocess.run([str(SDK/('bin/clang++' if cpp else 'bin/clang')),'-O2','-mno-bulk-memory','-mno-reference-types','-mno-multivalue','-ffp-contract=off',*(['-isystem',str(SDK/'share/wasi-sysroot/include/wasm32-wasi/c++/v1'),'-std=c++17','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics'] if cpp else []),'-Dsnprintf=ep_snprintf',*[x for x in flags if item.name not in ['analog.c','bell.c'] or not x.startswith('-DINSTRUMENT=')],'-c',str(item),'-o',str(obj)],check=True)
   subprocess.run([str(SDK/'bin/clang++'),'-mexec-model=reactor',*objects,'-lm',*['-Wl,--export='+x for x in exports],*[f'-Wl,--export-if-defined={name}' for name in ['ep_ui_metadata','ep_aux_frame','ep_draw_list','ep_draw_list_size','ep_aux_draw_list','ep_aux_draw_list_size']],f'-Wl,--initial-memory={memory}',f'-Wl,--max-memory={memory}','-Wl,-z,stack-size=32768','-o',str(dest)],check=True)
 else:
  subprocess.run([str(SDK/'bin/clang'),'-O2','-mno-bulk-memory','-mno-reference-types','-mno-multivalue','-ffp-contract=off','-mexec-model=reactor',str(ROOT/source),str(ROOT/'Runtime/format.c'),str(ROOT/'Runtime/profile.c'),'-Dsnprintf=ep_snprintf','-lm',*extra,*['-Wl,--export='+x for x in exports],*[f'-Wl,--export-if-defined={name}' for name in ['ep_ui_metadata','ep_aux_frame','ep_draw_list','ep_draw_list_size','ep_aux_draw_list','ep_aux_draw_list_size']],f'-Wl,--initial-memory={memory}',f'-Wl,--max-memory={memory}','-Wl,-z,stack-size=32768','-o',str(dest)],check=True)
 descriptor=struct.pack('<II48s64s16s16s',2,memory,identifier.encode(),name.encode(),b'0.1.0',target.encode())
 payload=b'\x03epd'+descriptor;dest.write_bytes(dest.read_bytes()+b'\0'+leb(len(payload))+payload)
 label=str(dest.relative_to(ROOT)) if dest.is_relative_to(ROOT) else str(dest)
 print(label,dest.stat().st_size)
 return {'name':name,'path':label}
if __name__=='__main__':
 parser=argparse.ArgumentParser(description=__doc__)
 for flag in ['source','output','id','name']:parser.add_argument('--'+flag)
 parser.add_argument('--target',choices=['cardputer-adv','sector-es1'],default='cardputer-adv')
 parser.add_argument('--memory',type=int,default=262144)
 for flag in ['include','define','extra-source']:parser.add_argument('--'+flag,action='append',default=[])
 parser.add_argument('--fixtures',action='store_true')
 args=parser.parse_args()
 if args.source:
  if not all([args.output,args.id,args.name]):parser.error('--source requires --output, --id and --name')
  extra=['-I'+str(Path(x).resolve()) for x in args.include]+['-D'+x for x in args.define]+[str(Path(x).resolve()) for x in args.extra_source]
  build(Path(args.source).resolve(),args.output,args.id,args.name,args.memory,extra,target=args.target)
  raise SystemExit(0)
 if args.fixtures:
  for kind in range(1,5):build('Firmware/Examples/device_monitor.c',f'Tests/Fixtures/Device/fault-{kind}.epwasm',f'fault-{kind}','Fault fixture',extra=[f'-DEP_TEST_BAD={kind}'])
  raise SystemExit(0)
 subprocess.run(['python3',str(ROOT/'Tools/generate_factory_presets.py')],check=True)
 native_sources=[str(ROOT/'Device/ADV/src/analog.c'),str(ROOT/'Device/ADV/src/bell.c')]
 entries=[build('Firmware/AMSynth/device_native.cpp','Firmware/Modules/00-amsynth.epwasm','amsynth','AMSynth',524288,native_sources,target='sector-es1'),
 build('Firmware/AMSynth/device_native.cpp','Firmware/Modules/amsynth-fm.epwasm','amsynth-fm','AMSynth FM',524288,[*native_sources,'-DINSTRUMENT=1'],target='sector-es1'),
 build('Firmware/AMSynth/device_native.cpp','Firmware/Modules/amsynth-cardputer.epwasm','amsynth-cardputer','AMSynth - Cardputer ADV',524288,native_sources),
 build('Firmware/Examples/device_monitor.c','Firmware/Modules/device-monitor.epwasm','device-monitor','Device Monitor'),
 build('Firmware/Examples/device_monitor.c','Firmware/Modules/sector-monitor.epwasm','sector-monitor','Sector ES-1 Device Monitor',target='sector-es1')]
 generated=runpy.run_path(str(ROOT/'Device/ADV/GlitchDrums/prepare_device.py'))['prepare'](ROOT/'Device/ADV/GlitchDrums',ROOT/'build/device-generated')
 flags=['-DGD_PORT_NATIVE=1','-DGD_DEVICE_SYNTH_VOICES=2','-DFOMA_MVAVE=1','-DFOMA_USB_AUDIO=0','-DFOMA_MIDI_CLOCK=0','-DFOMA_BLUETOOTH=0','-I'+str(generated),'-I'+str(ROOT/'Instruments/GlitchDrums/upstream/platform'),'-I'+str(ROOT/'Instruments/GlitchDrums/upstream/platform/gen'),str(ROOT/'Device/ADV/GlitchDrums/src/device_platform.c')]
 entries.append(build('Instruments/GlitchDrums/device.c','Firmware/Modules/glitchdrums.epwasm','glitchdrums','GlitchDrums',2097152,flags))
 (ROOT/'Firmware/Modules/devices.json').write_text(json.dumps(entries,indent=2)+'\n')
