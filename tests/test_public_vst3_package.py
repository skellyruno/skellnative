import hashlib,json,tempfile,unittest
from pathlib import Path
from tools.package_public_vst3 import BUNDLES,package
from tools.prepare_public_vst3 import PINS,cache_key,check_cmake_pins

class PackageTests(unittest.TestCase):
    def test_public_pins(self):
        self.assertEqual(set(PINS),{"sdk","lang","spacer","snap"})
        for url,sha in PINS.values():
            self.assertTrue(url.startswith("https://github.com/"))
            self.assertRegex(sha,r"^[0-9a-f]{40}$")
    def test_package_preserves_bundles_and_hashes(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)/"source";root.mkdir()
            for name in BUNDLES:
                contents=root/name/"Contents"
                binary=contents/"x86_64-win"/name
                binary.parent.mkdir(parents=True)
                data=bytearray(256);data[:2]=b"MZ";data[60:64]=(128).to_bytes(4,"little")
                data[128:134]=b"PE\0\0\x64\x86";data[152:154]=b"\x0b\x02"
                binary.write_bytes(data)
                resources=contents/"Resources";resources.mkdir()
                (resources/"moduleinfo.json").write_text("{}")
            dest=Path(tmp)/"out"
            package(root,dest,"a"*40,"123")
            m=json.loads((dest/"manifest.json").read_text())
            self.assertEqual(m["bundles"],list(BUNDLES))
            self.assertEqual(m["physical_fl_studio"],"NOT_RUN")
            self.assertEqual(len(m["files"]),6)
            for r in m["files"]:
                self.assertEqual(hashlib.sha256((dest/r["path"]).read_bytes()).hexdigest(),r["sha256"])
            with self.assertRaises(FileExistsError):package(root,dest,"a"*40,"123")
            (root/BUNDLES[0]/"Contents"/"x86_64-win"/BUNDLES[0]).write_bytes(b"bad")
            with self.assertRaises(ValueError):package(root,Path(tmp)/"bad","a"*40,"123")
            self.assertFalse((Path(tmp)/"bad").exists())

    def test_cache_key_tracks_only_public_pins(self):
        source=(Path(__file__).resolve().parents[1]/"native/vst3/CMakeLists.txt").read_text(encoding="utf-8")
        self.assertTrue(check_cmake_pins(source))
        self.assertEqual(cache_key(source),cache_key(source+"\n# unrelated target edit\n"))
        for url,sha in PINS.values():
            with self.assertRaises(ValueError):cache_key(source.replace(sha,"0"*40))
            with self.assertRaises(ValueError):cache_key(source.replace(url,"https://example.invalid/changed.git"))
