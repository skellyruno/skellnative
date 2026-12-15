"""Check the actual product declarations, not only illustrative snippets."""
import sys
from pathlib import Path
sys.path.insert(0, sys.argv[1])
from skelllang.talk import compile_talk, compatibility_errors, read_talk
from skelllang.native_controls import compile_controls
from skelllang.legacy_controls import compile_legacy

root = Path(sys.argv[2])
for path, compiler in (("Source/Gain", compile_controls), ("Mini/Mini", compile_controls),
                       ("Spacer/Spacer", compile_legacy), ("migration/Smile", compile_controls)):
    original = (root / (path + ".skell")).read_text(encoding="utf-8")
    talk = (root / (path + ".talk.skell")).read_text(encoding="utf-8")
    if compatibility_errors(original, talk):
        raise SystemExit("incompatible talk declaration: " + path)
    generated = compile_talk(talk)
    expected = compiler(original)
    if path.endswith("Smile"):
        if not generated.startswith(expected) or len(read_talk(talk).choices["preset"]) != 16:
            raise SystemExit("Smile contract or choices changed")
    elif generated != expected:
        raise SystemExit("generated C++ differs: " + path)
    print("PASS: exact talk contract " + path)
