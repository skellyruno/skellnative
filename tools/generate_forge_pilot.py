"""Regenerate the immutable DEV graph from an exact local Forge checkout."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile

PINS = {
    "__init__.py": "85e2ed332ed8a8f1f125da25e63d4b01829a8f08e846e8ed7d311d60ec5a66d4",
    "factory_dsp.py": "ffb8e7d570c869d113408c681259eea395bbe2699b4cfb3743ae24cc270d1181",
    "factory_v2.py": "53a34b53e90f59ccf53933545ed475122b6a1004ae4a94ce951a5a9821510170",
    "factory_prompt.py": "542afb621a0e7e2f35e4962fb279d246093f5913d010e2f78f0814fccae97feb",
}
PROMPT = "Create a stereo effect: gain -6 dB, lowpass 3.5 kHz, saturation 1.7."
GRAPH_SHA = "aedf1f9be1706b036523ac1b3e238889f9f783ac7d3b36fafd8c9a8815f46679"

def normalized(path):
    return path.read_text(encoding="utf-8").encode("utf-8")

def generate(source, output):
    source = source.resolve()
    for name, expected in PINS.items():
        if hashlib.sha256(normalized(source / "skellforge" / name)).hexdigest() != expected:
            raise ValueError("Unqualified Forge source: " + name)
    # Run only the reviewed, pinned module. Copy reviewed sources to an isolated
    # directory to avoid loading other code or bytecode from the source checkout.
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        package = tmp / "skellforge"
        package.mkdir()
        for name, expected in PINS.items():
            data = normalized(source / "skellforge" / name)
            if hashlib.sha256(data).hexdigest() != expected:
                raise ValueError("Source changed during verification")
            (package / name).write_bytes(data)
        generated = tmp / "graph.cpp"
        subprocess.run([sys.executable, "-E", "-s", "-B", "-m", "skellforge.factory_prompt",
                        "--prompt", PROMPT, "--out", str(generated)], cwd=tmp, check=True, timeout=30)
        data = normalized(generated)
        if hashlib.sha256(data).hexdigest() != GRAPH_SHA:
            raise ValueError("Generated graph differs from immutable pilot identity")
        output.write_bytes(data)

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    generate(args.source, args.output)
