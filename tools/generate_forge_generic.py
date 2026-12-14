"""Bounded native source generator, using the already reviewed Forge inputs."""
import argparse
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
import uuid
from generate_forge_live import PINS,checked

def generate(source,prompt,product,dest):
    product=str(uuid.UUID(product))
    if product in ('00000000-0000-0000-0000-000000000000','3a54ce13-c271-42ca-b50e-5b9a623309c3','fca5187c-4222-4a45-a9d4-0fb843713b87'):
        raise ValueError('Reserved product identity')
    if dest.exists():raise FileExistsError(dest)
    with tempfile.TemporaryDirectory() as tmp:
        root=Path(tmp);package=root/'skellforge';package.mkdir()
        for name,digest in PINS.items():
            (package/(name+'.py')).write_bytes(checked(source/'skellforge'/(name+'.py'),digest))
        result=root/'result'
        subprocess.run([sys.executable,'-E','-s','-B','-m','skellforge.factory_live_prompt','--prompt',prompt,
                        '--product',product,'--out',str(result)],cwd=root,check=True,timeout=30)
        m=json.loads((result/'manifest.json').read_text());spec=json.loads((result/'project.json').read_text())
        if not 1<=len(spec['chain'])<=6 or any(n['source']!='original-live' for n in spec['chain']):
            raise ValueError('Native generated DEV supports 1–6 original EQ/compressor/saturation stages')
        params=m['parameters'];fp=bytes.fromhex(m['host_state_fingerprint'])
        ids=(m['processor_fuid'],m['controller_fuid'])
        if len(fp)!=32 or not 1<=len(params)<=24 or m['host_state_bytes']!=32+8*len(params) or any(not re.fullmatch('[A-F0-9]{32}',x) for x in ids):
            raise ValueError('Unexpected generated contract')
        name='Skell Forge '+product.replace('-','')[:12].upper()+' DEV'
        controls=['#pragma once','#include <cstdint>','#include <cstddef>','namespace forge_generated {',
                  'struct Control{std::uint32_t id;const char* key;const char* title;const char* unit;double low,high,initial,normalizedDefault;bool logarithmic;};',
                  'inline constexpr Control controls[]={']
        by_id={p['id']:p for p in params}
        modules=[];ordered=[]
        for n in m['editor_contract']['module_order']:
            kind=n['family'];label={'bell-eq':'PARAMETRIC EQ','compressor':'COMPRESSOR','saturation':'SATURATION'}[kind]
            prefix={'bell-eq':'EQ','compressor':'Comp','saturation':'Color'}[kind]
            first=len(ordered)
            for item in n['controls']:
                p=by_id[item['id']];title=prefix+' '+item['label'];ordered.append(p['id'])
                controls.append(f'{{{p["id"]}u,"{p["key"]}","{title}","{p["unit"]}",{p["minimum"]!r},{p["maximum"]!r},{p["default"]!r},{p["normalized_default"]!r},{str(p["logarithmic"]).lower()}}},')
            modules.append(f'{{L"{label}",{first}u,{len(ordered)-first}u}}')
        if ordered!=[p['id'] for p in params]:raise ValueError('Control ordering differs')
        controls+=['};','inline constexpr std::size_t controlCount=sizeof(controls)/sizeof(controls[0]);','}']
        defs=''.join(f'#define FORGE_{role}_UID_{i} 0x{uid[8*i:8*i+8]}\n' for role,uid in zip(('PROCESSOR','CONTROLLER'),ids) for i in range(4))
        header='#pragma once\n#include <array>\n'+defs+'struct ForgeModule { const wchar_t* title; unsigned first,count; };\n'
        header+='inline constexpr ForgeModule forgeModules[]={'+','.join(modules)+'};\n'
        header+=f'#define FORGE_PLUGIN_NAME "{name}"\n#define FORGE_HYBRID_LAYOUT 1\n#define FORGE_GENERIC_LAYOUT 1\n'
        header+='inline constexpr std::array<unsigned char,32> forgeFingerprint{'+','.join(map(str,fp))+'};\n'
        dest.mkdir()
        for p in result.iterdir():
            if p.is_file() and (re.fullmatch(r'[a-z0-9_]+\.cpp',p.name) or p.name in ('manifest.json','project.json')):
                (dest/p.name).write_bytes(p.read_bytes())
        (dest/'GeneratedControls.h').write_text('\n'.join(controls)+'\n',encoding='utf-8',newline='\n')
        (dest/'GeneratedIdentity.h').write_text(header,encoding='utf-8',newline='\n')
        (dest/'product.txt').write_text(name,encoding='ascii')
        presets=dest/'presets';presets.mkdir()
        for label,values in (('factory-default',[p['normalized_default'] for p in params]),
                             ('dry-vocal',[.2 for p in params]),('wide-vocal',[.8 for p in params])):
            (presets/(label+'.forgepreset')).write_bytes(fp+struct.pack('<'+'d'*len(values),*values))
        print(name)
        return name

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--source',type=Path,required=True)
    p.add_argument('--prompt',required=True);p.add_argument('--product',required=True);p.add_argument('--dest',type=Path,required=True)
    a=p.parse_args();generate(a.source.resolve(),a.prompt,a.product,a.dest.resolve())
