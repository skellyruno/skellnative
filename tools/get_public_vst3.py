"""Retrieve the newest validated public DEV VST3 ZIP, without scanning Actions manually.

Requires the installed, authenticated GitHub CLI (gh). Never installs plugins,
changes release files, or extracts untrusted archive entries.
"""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import tempfile
import zipfile
from .package_public_vst3 import BUNDLES

REPO="skellyruno/skellnative"
PREFIX="SkellNative-Windows-x64-DEV-"
DEFAULT_BRANCH="feat/catalog-skelllang-migration-20261212"
MAX_ZIP=64*1024*1024
MAX_EXPANDED=128*1024*1024

def select_artifact(jobs,artifacts):
    if not any(j.get("name")=="public-vst3" and j.get("conclusion")=="success" for j in jobs):
        return None
    valid=[a for a in artifacts if not a.get("expired",True)
           and re.fullmatch(PREFIX+r"[0-9a-f]{12}",a.get("name",""))
           and type(a.get("id")) is int and a["id"]>0
           and type(a.get("size_in_bytes")) is int and 0<a["size_in_bytes"]<=MAX_ZIP]
    return max(valid,key=lambda a:(a.get("created_at",""),a["id"]),default=None)

def verify_zip(path,artifact,run_id):
    path=Path(path)
    if path.stat().st_size!=artifact["size_in_bytes"] or path.stat().st_size>MAX_ZIP:
        raise ValueError("artifact archive size mismatch")
    digest=hashlib.sha256(path.read_bytes()).hexdigest()
    expected=artifact.get("digest")
    if expected and expected!="sha256:"+digest:
        raise ValueError("GitHub archive digest mismatch")
    with zipfile.ZipFile(path) as z:
        infos=z.infolist()
        if len(infos)>256 or sum(i.file_size for i in infos)>MAX_EXPANDED:
            raise ValueError("archive exceeds package budget")
        files={}
        for i in infos:
            p=PurePosixPath(i.filename)
            if (p.is_absolute() or ".." in p.parts or "\\" in i.filename or
                ":" in i.filename or not p.parts or i.filename.rstrip("/")!=p.as_posix() or
                (i.external_attr>>16)&0o170000==0o120000):
                raise ValueError("unsafe archive path")
            if not i.is_dir():
                if i.filename in files:raise ValueError("duplicate archive path")
                files[i.filename]=i
        if "manifest.json" not in files or files["manifest.json"].file_size>65536:
            raise ValueError("missing or oversized manifest")
        manifest=json.loads(z.read("manifest.json"))
        if (manifest.get("schema")!="skellnative-public-vst3-package-1"
            or manifest.get("platform")!="windows-x64"
            or manifest.get("channel")!="experimental-dev"
            or manifest.get("physical_fl_studio")!="NOT_RUN"
            or manifest.get("github_run")!=str(run_id)
            or not re.fullmatch(r"[0-9a-f]{40}",manifest.get("commit",""))
            or artifact["name"]!=PREFIX+manifest["commit"][:12]
            or manifest.get("bundles")!=list(BUNDLES)):
            raise ValueError("artifact provenance mismatch")
        seen=set()
        for item in manifest["files"]:
            name=item["path"]
            if name in seen or name not in files or PurePosixPath(name).parts[0] not in BUNDLES:
                raise ValueError("invalid manifest file entry")
            content=z.read(name)
            if len(content)!=item["bytes"] or hashlib.sha256(content).hexdigest()!=item["sha256"]:
                raise ValueError("bundle file checksum mismatch")
            seen.add(name)
        required={f"{b}/Contents/x86_64-win/{b}" for b in BUNDLES}
        required.update(f"{b}/Contents/Resources/moduleinfo.json" for b in BUNDLES)
        if not required.issubset(seen) or set(files)!=seen|{"manifest.json","READ_ME.txt"}:
            raise ValueError("missing or unlisted bundle files")
        if z.testzip() is not None:raise ValueError("archive CRC mismatch")
    return manifest

def api(gh,endpoint,*fields):
    cmd=[gh,"api","--method","GET",endpoint,*fields]
    p=subprocess.run(cmd,check=True,capture_output=True,timeout=60)
    return json.loads(p.stdout)

def find(gh,branch,run_id=None):
    if run_id is None:
        runs=api(gh,f"repos/{REPO}/actions/workflows/native-vst3.yml/runs",
                 "-f","branch="+branch,"-f","status=completed","-F","per_page=30")["workflow_runs"]
    else:
        runs=[api(gh,f"repos/{REPO}/actions/runs/{run_id}")]
    for r in runs:
        rid=r["id"]
        jobs=api(gh,f"repos/{REPO}/actions/runs/{rid}/jobs","-F","per_page=100")["jobs"]
        if not any(j.get("name")=="public-vst3" and j.get("conclusion")=="success" for j in jobs):
            continue
        artifacts=api(gh,f"repos/{REPO}/actions/runs/{rid}/artifacts","-F","per_page=100")["artifacts"]
        a=select_artifact(jobs,artifacts)
        if a is not None:return rid,a
    raise ValueError("No unexpired validated public package in the searched runs. Start a public-only build.")

def download(gh,rid,artifact,output=None):
    dest=Path(output or artifact["name"]+".zip")
    if dest.exists() or dest.is_symlink():raise FileExistsError(dest)
    with tempfile.TemporaryDirectory(prefix="skell-vst3-download-") as tmp:
        path=Path(tmp)/"artifact.zip"
        with path.open("xb") as f:
            subprocess.run([gh,"api",f"repos/{REPO}/actions/artifacts/{artifact['id']}/zip"],
                           stdout=f,stderr=subprocess.PIPE,check=True,timeout=120)
        m=verify_zip(path,artifact,rid)
        with path.open("rb") as src,dest.open("xb") as out:shutil.copyfileobj(src,out)
    print(f"Verified {dest} — commit {m['commit']}, run {rid}; DEV only, FL Studio NOT RUN")
    return dest

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--branch",default=DEFAULT_BRANCH)
    p.add_argument("--run",type=int)
    p.add_argument("--output",type=Path)
    a=p.parse_args()
    gh=shutil.which("gh")
    if not gh:p.exit(1,"Install GitHub CLI and run gh auth login first.\n")
    try:
        rid,artifact=find(gh,a.branch,a.run)
        download(gh,rid,artifact,a.output)
    except (OSError,ValueError,KeyError,TypeError,subprocess.SubprocessError,zipfile.BadZipFile) as e:
        p.exit(1,f"VST3 download failed: {e}\n")

if __name__=="__main__":main()
