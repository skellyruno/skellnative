"""Generate the short-prompt 21-control vocal suite from pinned sources."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

PINS = {
    "__init__": "6a85182c31f0669c5b5f18c4eacbf764ac1fb174",
    "factory": "a7fd97f1e5e25d2c91e499997278f2c5ac6d4422",
    "factory_v2": "eba8e74fa6156646f3ec5668b8540fd7aa555918",
    "factory_dsp": "32be7e98757729488f41352ec92ffeb93d736663",
    "factory_prompt": "90378952d65208f85efb87e9cca002cac28e938e",
    "factory_identity": "75d68b89bffe03a5ac6a330a5cc34b07a926eec9",
    "factory_interactive": "b097e84cf87c250fce0bb685d04d5161d185a35d",
    "factory_control_header": "f456df8ea56fe18e4e5646d495b11de55f2d2731",
    "factory_project": "80f425267b5b26e745ebb5109cb2b7091227357c",
    "factory_core_chain": "2ee1e01e2da5738347bc11c3b69d6f0200b38c98",
    "factory_lab": "5d9c9d6e1370e435b9ed0a9a22d2ebb5bbdb2dec",
    "factory_temporal": "0f7b9853ae615e7efbd82332d6b235c0cda8b172",
    "factory_hybrid": "f534e403504b081f4243f50e7ac65d963c5f7074",
    "factory_hybrid_host": "c0f76f9faa6a8617e56f3a78474a511a78f290b2",
    "factory_live": "3402afdac0a6902b386611bbc95ddf6b15c5c9a6",
    "factory_live_prompt": "e6d039e15432ca68c993a16c11a5dce51f59438a"
}
CLASS_IDS=("71F41EABCD735DF8A335CF1A01E5510E","999A000ED6BB5F44946B8FD9C970AB29")
PRODUCT="3a54ce13-c271-42ca-b50e-5b9a623309c3"
CORE="6d3fd06b82225ab8f831510b7e46e7349526bcc6"
FLANG="029d888a9efc80ddb1653b7d8053ae5d45fb8fdb"
KEYS=("tune--speed","tune--amount","tune--mix","presence--frequency","presence--gain","presence--q","dynamics--threshold","dynamics--ratio","dynamics--attack","dynamics--release","color--drive","ensemble--speed","ensemble--depth","ensemble--spread","ensemble--mix","echo--time","echo--feedback","echo--mix","space--decay","space--damping","space--mix")
TITLES=("Tune Speed","Tune Amount","Tune Mix","EQ Frequency","EQ Gain","EQ Q","Comp Threshold","Comp Ratio","Comp Attack","Comp Release","Color Drive","Chorus Rate","Chorus Depth","Chorus Spread","Chorus Mix","Delay Time","Delay Feedback","Delay Mix","Reverb Decay","Reverb Damping","Reverb Mix")

def checked(path,expected):
    data=path.read_text(encoding="utf-8").encode("utf-8")
    if hashlib.sha1(("blob "+str(len(data))+"\0").encode()+data).hexdigest()!=expected:
        raise ValueError("Unreviewed generator input: "+str(path))
    return data

def generate(source,core,flang,dest):
    for path,rev in ((core,CORE),(flang,FLANG)):
        if subprocess.check_output(["git","-C",str(path),"rev-parse","HEAD"],text=True).strip()!=rev:
            raise ValueError("Wrong DSP revision: "+str(path))
        if subprocess.check_output(["git","-C",str(path),"status","--porcelain","--untracked-files=no"],text=True).strip():
            raise ValueError("Modified DSP checkout: "+str(path))
    with tempfile.TemporaryDirectory() as tmp:
        root=Path(tmp);package=root/"skellforge";package.mkdir()
        for name,digest in PINS.items():
            (package/(name+".py")).write_bytes(checked(source/"skellforge"/(name+".py"),digest))
        result=root/"result"
        subprocess.run([sys.executable,"-E","-s","-B","-m","skellforge.factory_live_prompt","--prompt","Build a vocal suite","--product",PRODUCT,"--out",str(result)],
                       cwd=root,check=True,timeout=30)
        m=json.loads((result/"manifest.json").read_text(encoding="utf-8"))
        params=m["parameters"];fp=bytes.fromhex(m["host_state_fingerprint"])
        if ((m["processor_fuid"],m["controller_fuid"])!=CLASS_IDS or m["host_state_bytes"]!=200
            or tuple(p["key"] for p in params)!=KEYS or len(fp)!=32 or len(m["stages"])!=5):
            raise ValueError("Unexpected hybrid contract")
        dest.mkdir(parents=True,exist_ok=True)
        for name in ("hybrid.cpp","host.cpp","manifest.json","project.json",*(f"forge_stage_{i:02d}.cpp" for i in range(5))):
            (dest/name).write_bytes((result/name).read_bytes())
        controls=['#pragma once','#include <cstdint>','#include <cstddef>','namespace forge_generated {',
                  'struct Control{std::uint32_t id;const char* key;const char* title;const char* unit;double low,high,initial,normalizedDefault;bool logarithmic;};',
                  'inline constexpr Control controls[]={']
        for p,title in zip(params,TITLES):
            controls.append(f'{{{p["id"]}u,"{p["key"]}","{title}","{p["unit"]}",{p["minimum"]!r},{p["maximum"]!r},{p["default"]!r},{p["normalized_default"]!r},{str(p["logarithmic"]).lower()}}},')
        controls+=['};','inline constexpr std::size_t controlCount=sizeof(controls)/sizeof(controls[0]);','}']
        (dest/"GeneratedControls.h").write_text("\n".join(controls)+"\n",encoding="utf-8",newline="\n")
        defs="".join(f"#define FORGE_{role}_UID_{i} 0x{uid[8*i:8*i+8]}\n"
                     for role,uid in zip(("PROCESSOR","CONTROLLER"),CLASS_IDS) for i in range(4))
        groups=[]
        labels={"tune":"PITCH CORRECTION","presence":"PARAMETRIC EQ","dynamics":"COMPRESSOR","color":"SATURATION","ensemble":"CHORUS","echo":"DELAY","space":"REVERB"}
        for i,p in enumerate(params):
            key=p["key"].split("--",1)[0]
            if not groups or groups[-1][0]!=key:groups.append([key,i,1])
            else:groups[-1][2]+=1
        if len(groups)!=7 or any(not 1<=group[2]<=4 for group in groups):
            raise ValueError("Unexpected vocal module layout")
        layout="struct ForgeModule { const wchar_t* title; unsigned first,count; };\n"
        layout+="inline constexpr ForgeModule forgeModules[]={"+",".join(
            f'{{L"{labels[key]}",{first}u,{count}u}}' for key,first,count in groups)+"};\n"
        (dest/"GeneratedIdentity.h").write_text("#pragma once\n#include <array>\n"+defs+layout+
            '#define FORGE_PLUGIN_NAME "Skell Forge Vocal Suite Live DEV"\n#define FORGE_HYBRID_LAYOUT 1\n#define FORGE_LIVE_LAYOUT 1\n'+
            "inline constexpr std::array<unsigned char,32> forgeFingerprint{"+",".join(map(str,fp))+"};\n",encoding="utf-8",newline="\n")
        presets=dest/"presets";presets.mkdir(exist_ok=True)
        for name,overrides in (("factory-default",{}),("dry-vocal",{"ensemble--mix":0.,"echo--mix":0.,"space--mix":0.}),
                               ("wide-vocal",{"ensemble--mix":.35,"echo--mix":.25,"space--mix":.4})):
            vals=[overrides.get(p["key"],p["normalized_default"]) for p in params]
            (presets/(name+".forgepreset")).write_bytes(fp+struct.pack("<21d",*vals))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("source","core","flang","dest"):p.add_argument(name,type=Path)
    a=p.parse_args();generate(*(getattr(a,n).resolve() for n in ("source","core","flang","dest")))
