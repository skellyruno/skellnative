"""Package native demo evidence; RMS-match on active six seconds.

The input and wet arrays come from the loaded VST3 test host. No Python
DSP substitute. Keep original RMS, applied gains and tail length explicit.
"""
import array,csv,json,math,sys,wave,struct
from pathlib import Path

def read(p):
    v=array.array('f');v.frombytes(p.read_bytes())
    if sys.byteorder!='little':v.byteswap()
    if len(v)!=8*48000*2 or any(not math.isfinite(x) for x in v):
        raise ValueError('Invalid native render')
    return v

def rms(v):
    n=6*48000*2
    return math.sqrt(math.fsum(x*x for x in v[:n])/n)

def wav(path,v,gain):
    pcm=array.array('h',(round(max(-1.,min(1.,x*gain))*32767) for x in v))
    if sys.byteorder!='little':pcm.byteswap()
    with wave.open(str(path),'wb') as w:
        w.setnchannels(2);w.setsampwidth(2);w.setframerate(48000);w.writeframes(pcm.tobytes())

def inspect_bmp(path,accent):
    # Uncompressed Windows BMP, actual screenshot. Check the knob area,
    # not the header or value labels. No generated mockup.
    b=path.read_bytes()
    if b[:2]!=b'BM':raise ValueError('Not BMP')
    offset=struct.unpack_from('<I',b,10)[0]
    width,height=struct.unpack_from('<ii',b,18)
    bits=struct.unpack_from('<H',b,28)[0]
    if width!=420 or abs(height) not in (320,470) or bits not in (24,32):
        raise ValueError(f'Unexpected editor capture {width}x{height} {bits}')
    stride=((width*bits+31)//32)*4;size=bits//8
    matches=0;legacy=0
    for y in range(130,220):
        row=offset+(height-1-y if height>0 else y)*stride
        for x in range(20,400):
            bb,gg,rr=b[row+x*size:row+x*size+3]
            matches+=(rr,gg,bb)==accent
            legacy+=(rr,gg,bb)==(141,255,68)
    if matches<12 or legacy>0:raise ValueError(f'Knob accent mismatch: {matches}, legacy {legacy}')
    return matches

def main(src,dest,key):
    dest.mkdir(parents=True,exist_ok=False)
    a,b=read(src/'dry.f32'),read(src/'wet.f32')
    ra,rb=rms(a),rms(b)
    if not ra>0 or not rb>0:raise ValueError('Silent render')
    wet_gain=ra/rb
    common=min(1.,.95/max(max(map(abs,a)),max(map(abs,b))*wet_gain))
    wav(dest/'A-dry.wav',a,common)
    wav(dest/'B-processed-level-matched.wav',b,wet_gain*common)
    wav(dest/'B-processed-original-level.wav',b,min(1.,.95/max(map(abs,b))))
    rows=list(csv.DictReader((src/'stress.csv').open()))
    misses=list(csv.DictReader((src/'deadline-exceedances.csv').open()))
    if len(rows)!=2 or sum(int(r['deadline_exceedances']) for r in rows)!=len(misses):
        raise ValueError('Incomplete timing evidence')
    for name in ('stress.csv','deadline-exceedances.csv'):
        (dest/name).write_bytes((src/name).read_bytes())
    accents={'ember':(255,177,71),'strike':(255,105,98),'ghost':(106,224,199),'veil':(173,157,255),'grasp':(101,183,255),'grasp_pro':(113,214,255)}
    count=inspect_bmp(src.parent/'vocal-100percent-0.bmp',accents[key])
    paced=list(csv.DictReader((src/'paced.csv').open()))
    late=list(csv.DictReader((src/'paced-exceedances.csv').open()))
    if len(paced)!=2 or any(int(r['instances'])!=3 for r in paced):
        raise ValueError('Incomplete paced evidence')
    if sum(int(r['completion_exceedances']) for r in paced)!=sum(float(r['completion_late_us'])>0 for r in late):
        raise ValueError('Missing paced completion exceedances')
    periods={(r['rate'],r['block']):float(r['period_us']) for r in paced}
    if sum(int(r['work_exceedances']) for r in paced)!=sum(float(r['work_us'])>periods[(r['rate'],r['block'])] for r in late):
        raise ValueError('Missing paced work exceedances')
    for name in ('paced.csv','paced-exceedances.csv'):
        (dest/name).write_bytes((src/name).read_bytes())
    report={'source':'actual loaded VST3; deterministic synthetic fixture; no recorded vocals',
            'sample_rate':48000,'channels':2,'duration_seconds':8,'active_seconds':6,
            'dry_rms':ra,'wet_original_rms':rb,'wet_matching_gain_db':20*math.log10(wet_gain),
            'common_gain':common,'matched_rms':ra*common,
            'stress_method':'unpaced kRealtime host callbacks; not physical DAW or paced realtime',
            'stress_frames':sum(int(r['frames']) for r in rows),
            'stress_callbacks':sum(int(r['callbacks']) for r in rows),
            'deadline_exceedances':len(misses),'deadline_test_passed':len(misses)==0,
            'paced_instances':3,'paced_cycles':sum(int(r['cycles']) for r in paced),
            'paced_work_exceedances':sum(int(r['work_exceedances']) for r in paced),
            'paced_completion_exceedances':sum(int(r['completion_exceedances']) for r in paced),
            'paced_method':'absolute schedule using high-resolution waitable timer when supported; three plugin callbacks plus finite-output scan; CI wake latency included only in completion',
            'paced_timer_modes':[r['timer_mode'] for r in paced],
            'paced_timer_fallbacks':sum(int(r['fallback_waits']) for r in paced),
            'actual_knob_accent_pixels':count,'physical_fl_studio':'NOT_RUN',
            'listening_approved':False,'release_qualified':False}
    (dest/'evidence.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report),flush=True)
if __name__=='__main__':main(Path(sys.argv[1]),Path(sys.argv[2]),sys.argv[3])
