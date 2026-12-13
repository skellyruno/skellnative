"""Cache only public, exact Git dependency sources, never built DLLs or credentials."""
import argparse
from pathlib import Path
import subprocess

PINS={
    "sdk":("https://github.com/steinbergmedia/vst3sdk.git","3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96"),
    "lang":("https://github.com/skellyruno/skellLang.git","3172f7639cb75ca12dd4ace9ccdd347c62973b3e"),
    "spacer":("https://github.com/skellyruno/skell-spacer-vst.git","05373baa6fb87ed870cb572d1fff888b1747daf7"),
    "snap":("https://github.com/skellyruno/skell-snap.git","8a4876259ebf30dd100204be1cf9beae2c3b5f03"),
}
def git(path,*args):
    return subprocess.run(["git","-C",str(path),*args],check=True,capture_output=True,text=True,timeout=600).stdout.strip()

def prepare(root):
    root=Path(root).resolve()
    root.mkdir(parents=True,exist_ok=True)
    for name,(url,sha) in PINS.items():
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
    print("All public dependency pins verified")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    prepare(p.parse_args().root)
