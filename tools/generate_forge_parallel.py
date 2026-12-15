"""Build the pinned explicit-graph development product without network access."""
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
    "factory_interactive.py": "b097e84cf87c250fce0bb685d04d5161d185a35d",
    "factory_control_header.py": "f456df8ea56fe18e4e5646d495b11de55f2d2731",
    "factory_project.py": "80f425267b5b26e745ebb5109cb2b7091227357c",
}
SPEC = "05ea85a6fc323329685483296752c047d50b0057"
CLASS_IDS = ("7D737667F3BE582A9B6BBEE9204D463E", "7BEAF78BC6F05201BFA6D14FCF6D5A53")
KEYS = {"input-trim","dry-lane","warm-filter","warm-drive","warm-level","bright-drive","bright-level","output-trim"}
PRESETS = ("factory-default", "warm-color", "clean-blend")

def verified(path, expected):
    data = path.read_text(encoding="utf-8").encode("utf-8")
    actual = hashlib.sha1(("blob "+str(len(data))+"\0").encode()+data).hexdigest()
    if actual != expected:
        raise ValueError("Unreviewed Forge source: "+str(path))
    return data

def generate(source, dest):
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        package = root/"skellforge"
        package.mkdir()
        for name, expected in PINS.items():
            (package/name).write_bytes(verified(source/"skellforge"/name, expected))
        spec = root/"spec.json"
        spec.write_bytes(verified(source/"examples"/"forge-parallel-color.json", SPEC))
        result = root/"result"
        subprocess.run([sys.executable,"-E","-s","-B","-m","skellforge.factory_project",
                        "--spec",str(spec),"--out",str(result)],cwd=root,check=True,timeout=30)
        manifest=json.loads((result/"manifest.json").read_text(encoding="utf-8"))
        params=manifest["parameters"]
        if ((manifest["processor_fuid"],manifest["controller_fuid"])!=CLASS_IDS
                or manifest["state_bytes"]!=96 or {p["key"] for p in params}!=KEYS or len(params)!=8):
            raise ValueError("Unexpected parallel product identity")
        fp=bytes.fromhex(manifest["state_fingerprint"])
        order=[next(i for i,p in enumerate(params) if p["id"]==item["parameter_id"])
               for item in manifest["ui_layout"]["controls"]]
        if len(fp)!=32 or sorted(order)!=list(range(8)):
            raise ValueError("Unexpected parameter layout/state contract")
        defs="".join(f"#define FORGE_{role}_UID_{i} 0x{uid[8*i:8*i+8]}\n"
                     for role,uid in zip(("PROCESSOR","CONTROLLER"),CLASS_IDS) for i in range(4))
        ids=("#pragma once\n#include <array>\n"+defs+
             '#define FORGE_PLUGIN_NAME "Skell Forge Parallel Color DEV"\n#define FORGE_PARALLEL_LAYOUT 1\n'
             "inline constexpr std::array<unsigned char,32> forgeFingerprint{"+",".join(map(str,fp))+"};\n"+
             "inline constexpr std::array<unsigned,8> forgeDisplayOrder{"+",".join(map(str,order))+"};\n")
        dest.mkdir(parents=True,exist_ok=True)
        for name in ("graph.cpp","GeneratedControls.h","manifest.json"):
            (dest/name).write_bytes((result/name).read_bytes())
        (dest/"GeneratedIdentity.h").write_text(ids,encoding="utf-8",newline="\n")
        (dest/"presets").mkdir(exist_ok=True)
        for name in PRESETS:
            path=name+".forgepreset"
            data=(result/"presets"/path).read_bytes()
            if len(data)!=96 or data[:32]!=fp:
                raise ValueError("Unexpected preset contract: "+name)
            (dest/"presets"/path).write_bytes(data)

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path);p.add_argument("dest",type=Path)
    a=p.parse_args();generate(a.source.resolve(),a.dest.resolve())
