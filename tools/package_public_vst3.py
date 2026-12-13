"""Stage exact Windows x64 DEV VST3 bundles without flattening their directory structure."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import struct

BUNDLES=("SkellNativeGain.vst3","Skell Spacer Native DEV.vst3","Skell Snap Native DEV.vst3")
def pe64(path):
    with path.open("rb") as f:
        if f.read(2)!=b"MZ":return False
        f.seek(60)
        data=f.read(4)
        if len(data)!=4:return False
        offset=struct.unpack("<I",data)[0]
        if offset>path.stat().st_size-26:return False
        f.seek(offset)
        header=f.read(26)
        return header[:4]==b"PE\0\0" and header[4:6]==b"\x64\x86" and header[24:26]==b"\x0b\x02"

LANG_BUNDLES=("Skell Spacer Lang DEV.vst3","Skell Snap Lang DEV.vst3")

def package(source,dest,commit,run,bundles=BUNDLES):
    if not re.fullmatch("[0-9a-f]{40}",commit) or not re.fullmatch("[0-9]+",run):
        raise ValueError("exact commit and run ID required")
    source=Path(source).resolve()
    dest=Path(dest)
    if dest.exists() or dest.is_symlink():raise FileExistsError(dest)
    records=[]
    for name in bundles:
        root=source/name
        binary=root/"Contents"/"x86_64-win"/name
        if root.is_symlink() or not binary.is_file() or not pe64(binary):
            raise ValueError("missing valid Windows x64 VST3: "+name)
        files=sorted(root.rglob("*"))
        if any(p.is_symlink() or (not p.is_file() and not p.is_dir()) for p in files):
            raise ValueError("unexpected bundle entry: "+name)
        if not (root/"Contents"/"Resources"/"moduleinfo.json").is_file():
            raise ValueError("missing moduleinfo: "+name)
        for p in files:
            if p.is_file():
                records.append({"path":p.relative_to(source).as_posix(),"bytes":p.stat().st_size,
                                "sha256":hashlib.sha256(p.read_bytes()).hexdigest()})
    dest.mkdir()
    for name in bundles:shutil.copytree(source/name,dest/name)
    for r in records:
        if hashlib.sha256((dest/r["path"]).read_bytes()).hexdigest()!=r["sha256"]:
            raise ValueError("package copy verification failed")
    manifest={"schema":"skellnative-public-vst3-package-1","commit":commit,"github_run":run,
              "platform":"windows-x64","channel":"experimental-dev","physical_fl_studio":"NOT_RUN",
              "bundles":list(bundles),"files":records}
    (dest/"manifest.json").write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n",encoding="utf-8")
    (dest/"READ_ME.txt").write_text(
        "EXPERIMENTAL Windows x64 VST3 test builds - not stable releases.\n"
        "Extract the ZIP. Keep each .vst3 directory intact. Copy only the desired DEV bundle to your VST3 test location.\n"
        "Do not replace production plugin bundles. Scan in FL Studio Plugin Manager.\n"
        "Physical FL Studio validation has not been performed. Mini is not included. Snap is headless DEV.\n"
        "manifest.json identifies the exact commit, run and SHA256 of every bundled file.\n",encoding="utf-8")
    print("Packaged",len(bundles),"complete DEV bundles; verified",len(records),"files")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path);p.add_argument("dest",type=Path)
    p.add_argument("--commit",required=True);p.add_argument("--run",required=True)
    p.add_argument("--language-ports",action="store_true")
    a=p.parse_args();package(a.source,a.dest,a.commit,a.run,LANG_BUNDLES if a.language_ports else BUNDLES)
