"""Recover only the exact portable Snap DSP header from a pinned local checkout."""
import argparse
import base64
import hashlib
import io
from pathlib import Path
import subprocess
import tarfile
import tempfile

OVERLAY_SHA = "ce1f4c42e89d82d10241a97f0ccb002abc8cd6e88a9907fd8f6012c67a9d5a9f"
CORE_SHA = "9bef538b0df377df49720bcd0fe8ae7c98f9d0a166e952ddc0023e430c3d9736"
PATCH_SHA = "efa900f00f5f689b6f43f93e75e598d15917fc7f390201589e86ff6b006ed768"
AUDITION_SHA = "2be1e3ebf58a2569756de678e58470d78cd101c8a66324617388e69e306a7541"


def verify(data, expected, label):
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError(f"{label} SHA-256 mismatch")
    return data


def recover(root: Path, variant: str) -> bytes:
    parts = []
    for i in range(1, 9):
        if i in (6, 8):
            raw = (root / "source-overlay/parts-b64" / f"part-{i:02}.b64").read_bytes()
            part = base64.b64decode(b"".join(raw.split()), validate=True)
        else:
            part = (root / "source-overlay/parts" / f"part-{i:02}.bin").read_bytes()
        parts.append(part)
    archive = verify(b"".join(parts), OVERLAY_SHA, "Snap overlay")
    if len(archive) != 39943:
        raise ValueError("unexpected overlay length")
    with tarfile.open(fileobj=io.BytesIO(archive), mode="r:gz") as tar:
        member = tar.getmember("Source/dsp/SnapCore.h")
        if not member.isfile() or member.size != 34746:
            raise ValueError("unexpected Snap core member")
        with tar.extractfile(member) as stream:
            core = verify(stream.read(), CORE_SHA, "Snap baseline core")
    if variant == "baseline":
        return core
    patch = verify((root / "audition/skell-snap-dsp-only.patch").read_bytes().replace(b"\r\n", b"\n"),
                   PATCH_SHA, "Snap audition patch")
    # No untrusted archive extraction, and never modify the reference checkout.
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp)
        target = path / "Source/dsp/SnapCore.h"
        target.parent.mkdir(parents=True)
        target.write_bytes(core)
        patchfile = path / "audition.patch"
        patchfile.write_bytes(patch)
        command = ["git", "-c", "core.autocrlf=false", "-c", "core.eol=lf", "apply"]
        subprocess.run(command + ["--check", str(patchfile)], cwd=path, check=True)
        subprocess.run(command + [str(patchfile)], cwd=path, check=True)
        return verify(target.read_bytes(), AUDITION_SHA, "Snap audition core")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("checkout", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("--variant", choices=("baseline", "audition"), default="audition")
    a = p.parse_args()
    core = recover(a.checkout, a.variant)
    with a.output.open("xb") as out:
        out.write(core)


if __name__ == "__main__":
    main()
