"""Extract original portable Smile routines from a verified pinned checkout."""
import argparse
import hashlib
import subprocess
from pathlib import Path

# The pinned git blob SHA checks the bytes, not the checkout line-ending policy.
def git_blob(data):
    return hashlib.sha1(b"blob " + str(len(data)).encode() + b"\0" + data).hexdigest()

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("checkout", type=Path)
    p.add_argument("output", type=Path)
    a = p.parse_args()
    raw = subprocess.check_output(["git", "show", "aac30bb854c705dec8ef1d7adbc97fe868e760ff:Source/PluginProcessor.h"], cwd=a.checkout)
    if git_blob(raw) != "2112a287e6d1572c851c09b4ba069f2480f23210":
        raise ValueError("Smile processor header differs from pinned reference")
    src = raw.decode("utf-8")
    band = src[src.index("class ResonantBandPass"):src.index("class EndlessSmileInspiredAudioProcessor")].strip()
    processor_raw = subprocess.check_output(["git", "show", "aac30bb854c705dec8ef1d7adbc97fe868e760ff:Source/PluginProcessor.cpp"], cwd=a.checkout)
    if git_blob(processor_raw) != "890c7d4fd3cbde3e529bf0260bff98e8e6413ea2":
        raise ValueError("Smile processor source differs from pinned reference")
    processor = processor_raw.decode("utf-8").replace("\r\n", "\n")
    start = processor.index("inline float softCeiling")
    end = processor.index("\n    }", start)+len("\n    }")
    ceiling = processor[start:end]
    # The only JUCE dependency in these two functions is the float pi constant.
    content = "#pragma once\n#include <cmath>\nnamespace reference_smile {\nnamespace juce { template<class T> struct MathConstants { static constexpr T pi = T(3.14159265358979323846264338327950288); }; }\n" + band + "\n" + ceiling + "\n}\n"
    with a.output.open("x", encoding="utf-8", newline="\n") as stream:
        stream.write(content)

if __name__ == "__main__":
    main()
