import hashlib,json,tempfile,unittest,zipfile
from pathlib import Path
from tools.get_public_vst3 import PREFIX,select_artifact,verify_zip
from tools.package_public_vst3 import BUNDLES

class DownloadTests(unittest.TestCase):
    def test_select_independent_public_job(self):
        jobs=[{"name":"direct-vst3","conclusion":"failure"},{"name":"public-vst3","conclusion":"success"}]
        def a(i,expired=False):
            return {"name":PREFIX+"a"*12,"id":i,"expired":expired,"size_in_bytes":20,"created_at":"2026-12-13"}
        self.assertEqual(select_artifact(jobs,[a(1),a(2),a(3,True)])["id"],2)
        self.assertIsNone(select_artifact(jobs[:1],[a(1)]))
        self.assertIsNone(select_artifact(jobs,[a(1,True)]))
    def test_verify_archive_and_tampering(self):
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)/"a.zip"
            content={}
            for b in BUNDLES:
                content[f"{b}/Contents/x86_64-win/{b}"]=b"synthetic fixture"
                content[f"{b}/Contents/Resources/moduleinfo.json"]=b"{}"
            manifest={"schema":"skellnative-public-vst3-package-1","platform":"windows-x64",
                      "channel":"experimental-dev","physical_fl_studio":"NOT_RUN",
                      "github_run":"123","commit":"a"*40,"bundles":list(BUNDLES),
                      "files":[{"path":k,"bytes":len(v),"sha256":hashlib.sha256(v).hexdigest()} for k,v in content.items()]}
            def write(extra=None,replace=None):
                with zipfile.ZipFile(path,"w",zipfile.ZIP_DEFLATED) as z:
                    for k,v in content.items():z.writestr(k,replace if replace is not None else v)
                    z.writestr("manifest.json",json.dumps(manifest))
                    z.writestr("READ_ME.txt","DEV only")
                    if extra:z.writestr(extra,"bad")
                return {"name":PREFIX+"a"*12,"size_in_bytes":path.stat().st_size,
                        "digest":"sha256:"+hashlib.sha256(path.read_bytes()).hexdigest()}
            a=write()
            self.assertEqual(verify_zip(path,a,123),manifest)
            with self.assertRaises(ValueError):verify_zip(path,a,124)
            with self.assertRaises(ValueError):verify_zip(path,{**a,"digest":"sha256:"+"0"*64},123)
            with self.assertRaises(ValueError):verify_zip(path,write(replace=b"tampered"),123)
            with self.assertRaises(ValueError):verify_zip(path,write(extra="../evil"),123)
            with self.assertRaises(ValueError):verify_zip(path,write(extra="unknown.txt"),123)
