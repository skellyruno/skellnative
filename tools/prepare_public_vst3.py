"""Cache only public, exact Git dependency sources, never built DLLs or credentials."""
import argparse
import hashlib
import json
import re
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess

PINS={
    "sdk":("https://github.com/steinbergmedia/vst3sdk.git","3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96"),
    "lang":("https://github.com/skellyruno/skellLang.git","3172f7639cb75ca12dd4ace9ccdd347c62973b3e"),
    "spacer":("https://github.com/skellyruno/skell-spacer-vst.git","05373baa6fb87ed870cb572d1fff888b1747daf7"),
    "snap":("https://github.com/skellyruno/skell-snap.git","8a4876259ebf30dd100204be1cf9beae2c3b5f03"),
}
DECLARATIONS={"sdk":"skell_steinberg_sdk","lang":"skelllang_compiler",
              "spacer":"skell_spacer_reference","snap":"skellsnap_reference"}

def check_cmake_pins(source):
    for name,decl in DECLARATIONS.items():
        blocks=re.findall(r"FetchContent_Declare\s*\(\s*"+re.escape(decl)+r"\s+([^)]*)\)",source,re.I)
        if len(blocks)!=1:raise ValueError(name+": expected one public declaration")
        url=re.findall(r"\bGIT_REPOSITORY\s+(\S+)",blocks[0])
        sha=re.findall(r"\bGIT_TAG\s+(\S+)",blocks[0])
        if len(url)!=1 or len(sha)!=1 or (url[0],sha[0])!=PINS[name]:
            raise ValueError(name+": public pin mismatch; update manifest with CMake")
    return True

def cache_key(source):
    check_cmake_pins(source)
    payload=json.dumps({"schema":2,"pins":PINS},sort_keys=True,separators=(",",":")).encode()
    return hashlib.sha256(payload).hexdigest()

def git(path,*args):
    return subprocess.run(["git","-C",str(path),*args],check=True,capture_output=True,text=True,timeout=600).stdout.strip()

def prepare_one(root,name):
    url,sha=PINS[name]
    p=root/name
    if p.is_symlink():raise ValueError("dependency path must not be a symlink")
    if not p.exists():
        p.mkdir()
        git(p,"init")
        git(p,"remote","add","origin",url)
        git(p,"fetch","--depth=1","origin",sha)
        git(p,"checkout","--detach","FETCH_HEAD")
        if name=="sdk":git(p,"submodule","update","--init","--recursive","--depth=1")
        print(name+": fetched pinned source")
    else:
        print(name+": restored cached source")
    if git(p,"rev-parse","HEAD")!=sha or git(p,"remote","get-url","origin")!=url:
        raise ValueError(name+": cached dependency identity mismatch; discard invalid cache")
    if git(p,"status","--porcelain","--untracked-files=all"):
        raise ValueError(name+": cached source is not clean")
    if name=="sdk":
        sub=git(p,"submodule","status","--recursive")
        # git() strips the first leading space; a clean line starts with a SHA.
        if not sub or any(row.lstrip().startswith(("-","+","U")) for row in sub.splitlines()):
            raise ValueError("SDK submodule pin mismatch")
        for f in ("public.sdk/source/vst/vstaudioeffect.h","pluginterfaces/vst/ivstaudioprocessor.h","base/source/fobject.h","cmake/modules/SMTG_AddVST3Library.cmake"):
            if not (p/f).is_file():raise ValueError("SDK checkout incomplete")

def prepare(root,source):
    check_cmake_pins(source)
    root=Path(root).resolve()
    root.mkdir(parents=True,exist_ok=True)
    with ThreadPoolExecutor(max_workers=min(4,len(PINS))) as pool:
        jobs=[pool.submit(prepare_one,root,name) for name in PINS]
        for job in jobs:job.result()
    print("All public dependency pins verified")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path,nargs="?")
    p.add_argument("--cache-key",action="store_true")
    p.add_argument("--cmake",type=Path,default=Path(__file__).resolve().parents[1]/"native/vst3/CMakeLists.txt")
    a=p.parse_args()
    source=a.cmake.read_text(encoding="utf-8")
    if a.cache_key:print(cache_key(source))
    elif a.root is not None:prepare(a.root,source)
    else:p.error("root is required unless --cache-key is used")
