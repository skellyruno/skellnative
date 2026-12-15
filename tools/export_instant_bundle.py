"""Package an unchanged precompiled Instant adapter and a bounded data graph.

Used at distribution qualification, not a native compiler. No code patching.
"""
from __future__ import annotations
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import zlib

def bundle(binary,pack,dest):
    data=Path(pack).read_bytes()
    signal=data[:8]==b'SKFGSG01'
    unified=data[:8]==b'SKFGUP01'
    if not (224<=len(data)<=20100 if unified else 212<=len(data)<=1352 if signal else 220<=len(data)<=820 and data[:8]==b'SKFGPK01') or struct.unpack_from('<I',data,8)[0]!=len(data) or zlib.crc32(data[:-4])!=struct.unpack_from('<I',data,len(data)-4)[0]:
        raise ValueError('Invalid graph pack envelope')
    name='Skell Forge '+data[16:22].hex().upper()+(' Unified DEV' if unified else ' Signal DEV' if signal else ' Instant DEV')
    dest=Path(dest)/f'{name}.vst3'
    dest.mkdir(parents=True)
    arch=dest/'Contents/x86_64-win';arch.mkdir(parents=True)
    resources=dest/'Contents/Resources';resources.mkdir()
    shutil.copyfile(binary,arch/(name+'.vst3'))
    (resources/'instant.skellgraph').write_bytes(data)
    if hashlib.sha256(Path(binary).read_bytes()).digest()!=hashlib.sha256((arch/(name+'.vst3')).read_bytes()).digest():raise RuntimeError('Adapter bytes changed')
    return dest

def qualify(binary,pack,dest,tool,validator):
    dest=bundle(binary,pack,dest).resolve()
    resource=dest/'Contents/Resources/moduleinfo.json'
    subprocess.run([str(tool),'-create','-version','0.1.0','-path',dest.as_posix(),'-output',resource.as_posix()],check=True,timeout=60)
    from normalize_moduleinfo import strip_trailing_commas
    doc=json.loads(strip_trailing_commas(resource.read_text(encoding='utf-8')))
    data=Path(pack).read_bytes()
    expected={('Audio Module Class',data[32:48].hex().upper(),dest.stem),('Component Controller Class',data[48:64].hex().upper(),dest.stem+' Edit')}
    if doc['Name']!=dest.stem or doc['Version']!='0.1.0' or len(doc['Classes'])!=2 or {(c['Category'],c['CID'].upper(),c['Name']) for c in doc['Classes']}!=expected:
        raise ValueError('Actual factory metadata differs: expected '+repr((dest.stem,data[32:48].hex().upper(),data[48:64].hex().upper()))+' actual '+repr(doc))
    resource.write_text(json.dumps(doc,indent=2)+'\n',encoding='utf-8')
    subprocess.run([str(validator),dest.as_posix()],check=True,timeout=240)
    return dest
if __name__=='__main__':
    print(qualify(*map(Path,sys.argv[1:])))
