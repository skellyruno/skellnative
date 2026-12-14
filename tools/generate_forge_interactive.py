"""Regenerate the interactive pilot from reviewed Forge Git blobs (no network)."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

PINS = {
    "__init__.py": "6a85182c31f0669c5b5f18c4eacbf764ac1fb174",
    "factory.py": "a7fd97f1e5e25d2c91e499997278f2c5ac6d4422",
    "factory_v2.py": "eba8e74fa6156646f3ec5668b8540fd7aa555918",
    "factory_dsp.py": "32be7e98757729488f41352ec92ffeb93d736663",
    "factory_prompt.py": "90378952d65208f85efb87e9cca002cac28e938e",
    "factory_identity.py": "75d68b89bffe03a5ac6a330a5cc34b07a926eec9",
    "factory_interactive.py": "eec12600e8b5fcb1f096487f4a4615d017f643e2",
    "factory_control_header.py": "009b267a834d61d8e98d1e3b0c8d27fe28ae4b86",
}
PROMPT = "Create a stereo effect: gain -6 dB, lowpass 3.5 kHz, saturation 1.7."
PRODUCT = "fca5187c-4222-4a45-a9d4-0fb843713b87"
CLASS_IDS = ("FA5B45364FA151B1BC9FA1F3DB72BB40", "1973B7CE6EC958ECB35E014D35216E5D")

def generate(source, dest):
    with tempfile.TemporaryDirectory() as t:
        root=Path(t)
        package=root/"skellforge"
        package.mkdir()
        for name, expected in PINS.items():
            data=(source/"skellforge"/name).read_text(encoding="utf-8").encode("utf-8")
            actual=hashlib.sha1(("blob "+str(len(data))+"\0").encode()+data).hexdigest()
            if actual!=expected:
                raise ValueError("Unreviewed Forge module: "+name)
            (package/name).write_bytes(data)
        result=root/"result"
        for module, output in (("factory_interactive",result),("factory_control_header",result/"GeneratedControls.h")):
            subprocess.run([sys.executable,"-E","-s","-B","-m","skellforge."+module,
                            "--prompt",PROMPT,"--product-uuid",PRODUCT,"--out",str(output)],
                           cwd=root,check=True,timeout=30)
        manifest=json.loads((result/"manifest.json").read_text(encoding="utf-8"))
        if (manifest["processor_fuid"],manifest["controller_fuid"])!=CLASS_IDS or manifest["state_bytes"]!=56:
            raise ValueError("Unexpected interactive product identity")
        fp=bytes.fromhex(manifest["state_fingerprint"])
        if len(fp)!=32 or len(manifest["parameters"])!=3:
            raise ValueError("Unexpected state contract")
        # MSVC's traditional preprocessor cannot reliably expand a comma-list
        # macro into DECLARE_UID's arguments. Emit one token per SDK argument.
        defs="".join(f"#define FORGE_{role}_UID_{i} 0x{uid[8*i:8*i+8]}\n"
                     for role,uid in zip(("PROCESSOR","CONTROLLER"),CLASS_IDS)
                     for i in range(4))
        ids=("#pragma once\n#include <array>\n"+defs+
             "inline constexpr std::array<unsigned char,32> forgeFingerprint{"
             +",".join(map(str,fp))+"};\n")
        dest.mkdir(parents=True,exist_ok=True)
        for name in ("graph.cpp","manifest.json","GeneratedControls.h"):
            (dest/name).write_bytes((result/name).read_bytes())
        (dest/"GeneratedIdentity.h").write_text(ids,encoding="utf-8",newline="\n")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path);p.add_argument("dest",type=Path)
    a=p.parse_args();generate(a.source.resolve(),a.dest.resolve())
