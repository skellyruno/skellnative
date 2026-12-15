"""Collect exact built adapter and validators for the offline Studio package."""
import hashlib,json
from pathlib import Path
import shutil
import sys
def main(build,sdk,out,rev):
    out.mkdir()
    def one(name):
        items=list(build.rglob(name))
        if len(items)!=1:raise ValueError('Expected one '+name+': '+str(items))
        return items[0]
    files={'adapter.vst3':one('SkellForgeInstantAdapter.vst3/Contents/x86_64-win/SkellForgeInstantAdapter.vst3'),
           'moduleinfotool.exe':one('moduleinfotool.exe'),'validator.exe':one('validator.exe'),
           'LICENSE-Steinberg.txt':sdk/'LICENSE.txt'}
    for name,path in files.items():shutil.copy2(path,out/name)
    m={'schema':1,'abi':'SKFGPK01+SKFGSG01','signal_ir_max':4,'native_commit':rev,'files':{name:hashlib.sha256((out/name).read_bytes()).hexdigest() for name in files}}
    (out/'native-kit.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8')
if __name__=='__main__':main(Path(sys.argv[1]),Path(sys.argv[2]),Path(sys.argv[3]),sys.argv[4])
