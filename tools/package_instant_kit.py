"""Collect exact built adapter and validators for the offline Studio package."""
import hashlib,json
from pathlib import Path
import shutil
import argparse
def layout_scope(evidence,rev,adapter_hash):
    if evidence is None:return {}
    if evidence.stat().st_size>4096:raise ValueError('Oversized layout qualification evidence')
    data=json.loads(evidence.read_text(encoding='utf-8-sig'))
    expected={'schema':1,'native_commit':rev,'adapter_sha256':adapter_hash,
              'graph_magic':'SKFGPK01','windows_custom_layout':'passed'}
    if data!=expected:raise ValueError('Layout qualification evidence does not match adapter and revision')
    return {'visual_layout_abi':'SKFGUI01','visual_layout_graphs':['SKFGPK01']}

def main(build,sdk,out,rev,*,signal_ir_max=4,unified=False,visual_layout_evidence=None):
    if signal_ir_max not in (4,5):raise ValueError('Unsupported qualified instruction maximum')
    out.mkdir()
    def one(name):
        items=list(build.rglob(name))
        if len(items)!=1:raise ValueError('Expected one '+name+': '+str(items))
        return items[0]
    files={'adapter.vst3':one('SkellForgeInstantAdapter.vst3/Contents/x86_64-win/SkellForgeInstantAdapter.vst3'),
           'moduleinfotool.exe':one('moduleinfotool.exe'),'validator.exe':one('validator.exe'),
           'LICENSE-Steinberg.txt':sdk/'LICENSE.txt'}
    for name,path in files.items():shutil.copy2(path,out/name)
    m={'schema':1,'abi':'SKFGPK01+SKFGSG01'+('+SKFGUP01' if unified else ''),'signal_ir_max':signal_ir_max,'native_commit':rev,'files':{name:hashlib.sha256((out/name).read_bytes()).hexdigest() for name in files}}
    m.update(layout_scope(visual_layout_evidence,rev,m['files']['adapter.vst3']))
    (out/'native-kit.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('build',type=Path);p.add_argument('sdk',type=Path);p.add_argument('out',type=Path);p.add_argument('revision')
    p.add_argument('--signal-ir-max',type=int,choices=(4,5),default=4);p.add_argument('--unified',action='store_true');p.add_argument('--visual-layout-evidence',type=Path)
    a=p.parse_args();main(a.build,a.sdk,a.out,a.revision,signal_ir_max=a.signal_ir_max,unified=a.unified,visual_layout_evidence=a.visual_layout_evidence)
