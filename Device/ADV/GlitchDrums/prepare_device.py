# SPDX-License-Identifier: GPL-3.0-only
"""Generate the shared Cardputer DSP overlay for native and ABI 2 preview builds."""
from pathlib import Path
import shutil
def prepare(project, output=None):
    project=Path(project);repo=project.parents[2]
    up=repo/'Instruments/GlitchDrums/upstream';out=Path(output) if output else project/'.pio/generated-device';out.mkdir(parents=True,exist_ok=True)
    for source in (up/'src').glob('*'):
        if source.is_file():shutil.copy2(source,out/source.name)
    # Optimized 0.17.20 files feed native hardware and ABI 2 previews.
    # The separate historical .gsm5/browser baseline remains pinned.
    import hashlib,json
    optimized=repo/'Instruments/GlitchDrums/cardputer-upstream'
    for name,digest in json.loads((optimized/'UPSTREAM.json').read_text())['files'].items():
        source=optimized/'src'/name
        if hashlib.sha256(source.read_bytes()).hexdigest()!=digest:raise RuntimeError('Optimized source changed: '+name)
        shutil.copy2(source,out/name)
    def replace(name,old,new,count):
        p=out/name;s=p.read_text()
        if s.count(old)!=count:raise RuntimeError('Upstream adaptation needs review: '+name+' '+old)
        p.write_text(s.replace(old,new))
    # Keep all processors and voices; shorten only the delay and glitch histories.
    replace('fx.h','gd_delay[32768]','gd_delay[8192]',1)
    replace('fx.h','32767','8191',4)
    replace('roll_tables.h','#define GD_GLITCH_FRAMES 32768u','#define GD_GLITCH_FRAMES 16384u',1)
    # Echo throw shares the shortened delay. Punch tape itself remains full-size.
    replace('punch.h','if(distance>32767)distance=32767','if(distance>8191)distance=8191',1)
    replace('punch.h','gd_delay[(delay_write-distance)&32767]','gd_delay[(delay_write-distance)&8191]',1)
    replace('punch.h','gd_delay[(delay_write-distance/2u)&32767]','gd_delay[(delay_write-distance/2u)&8191]',1)
    replace('punch.h','int32_t dryL=*left,dryR=*right,l=dryL,r=dryR,mono=(l+r)/2;','int dryL=*left,dryR=*right,l=dryL,r=dryR,mono=(l+r)/2;',1)
    replace('punch.h','gd_signature_controls(&f->signature,mask,down,&p->effect[27],&l,&r);','{int32_t sl=l,sr=r;gd_signature_controls(&f->signature,mask,down,&p->effect[27],&sl,&sr);l=sl;r=sr;}',2)
    replace('synth.h','int g=(int)a->ladder_g[0],rem=32768-g,*state=a->ladder;','int g=(int)a->ladder_g[0],rem=32768-g;int32_t *state=a->ladder;',1)
    replace('parallel.h','#if GD_NATIVE_FM1 || GD_PARALLEL_TEST','#if GD_NATIVE_FM1 || GD_PARALLEL_TEST || GD_CARDPUTER_DEVICE',1)
    replace('engine.h','if(!capacity)capacity=4;','if(!capacity)capacity=4;if(capacity>GD_DEVICE_SYNTH_VOICES)capacity=GD_DEVICE_SYNTH_VOICES;',1)
    replace('engine.h','#define GD_RENDER_FRAMES 16u','#define GD_RENDER_FRAMES 32u',1)
    # ESP32 instruction-RAM placement for the shared hot voice loop. Native tests
    # use the same C implementation without a platform-specific section attribute.
    p=out/'engine.h';s=p.read_text();s='''#ifndef GD_DEVICE_SYNTH_VOICES
    #define GD_DEVICE_SYNTH_VOICES 4
    #endif
    #if defined(ESP_PLATFORM)
    #include "esp_attr.h"
    #define GD_DEVICE_HOT IRAM_ATTR __attribute__((noinline))
    #else
    #define GD_DEVICE_HOT
    #endif
    '''+s
    s=s.replace('static inline void gd_render_slots(','static GD_DEVICE_HOT void gd_render_slots(')
    p.write_text(s)
    replace('main.c','void audio(int32_t *out, uint32_t frames) {','void GD_DEVICE_HOT audio(int32_t *out, uint32_t frames) {',1)
    # Keep attributes platform-conditional for the native regression build.
    p=out/'synth.h';s=p.read_text();s=s.replace('static inline int32_t gds_ladder(','static GD_DEVICE_HOT int32_t gds_ladder(');p.write_text(s)
    # FM-1 forces this clamp out-of-line to avoid its protected ROM window.
    # ESP32 has no such requirement; restore the compiler's native min/max path.
    replace('engine.h','static __attribute__((noinline,unused)) int32_t gd_limit(','static inline int32_t gd_limit(',1)
    replace('engine.h','static inline int32_t gd_sine(','static GD_DEVICE_HOT int32_t gd_sine(',1)
    replace('engine.h','static inline uint32_t gd_random(','static GD_DEVICE_HOT uint32_t gd_random(',1)
    replace('kick_dsp.h','static inline int32_t gd_kick_tanh(','static GD_DEVICE_HOT int32_t gd_kick_tanh(',1)
    replace('main.c','k==1?4:k==2?37:0','k==1?GD_DEVICE_SYNTH_VOICES:k==2?37:0',1)
    # Balance weights are platform measurements, not part of the sound model.
    # ESP32 lane peaks differ from the FM-1 weights (notably Glitch vs drums).
    replace('engine.h','base[6]={18,12,12,12,11,17}','base[6]={16,12,12,12,10,18}',1)
    replace('engine.h','s->eco?16u:24u','s->eco?14u:24u',1)
    replace('engine.h','s->eco?30u:s->factor==4?148u:74u','s->eco?20u:s->factor==4?148u:74u',1)
    replace('main.c','message("SAVE FAILED");','pending_save=0;message("SAVE FAILED");',1)
    common=(up/'platform/common.c').read_text();helpers=common[common.index('/* ---- sound helpers */'):]
    (out/'sound_helpers.c').write_text(helpers)
    return out

if 'Import' in globals():
    Import('env')
    env.Append(CPPPATH=[str(prepare(env.subst('$PROJECT_DIR')))])
elif __name__ == '__main__':
    print(prepare(Path(__file__).resolve().parent))
