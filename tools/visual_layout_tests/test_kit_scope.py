"""Qualification metadata must be bound to the actual adapter and commit."""
import json
import tempfile
import unittest
from pathlib import Path
from tools.package_instant_kit import layout_scope

class LayoutScopeTests(unittest.TestCase):
    def test_legacy_kit_has_no_capability(self):
        self.assertEqual(layout_scope(None,'r','a'),{})
    def test_scope_is_exact_and_generic_only(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/'evidence.json'
            data={'schema':1,'native_commit':'r','adapter_sha256':'a','graph_magic':'SKFGPK01','windows_custom_layout':'passed'}
            p.write_text(json.dumps(data),encoding='utf-8')
            self.assertEqual(layout_scope(p,'r','a'),{'visual_layout_abi':'SKFGUI01','visual_layout_graphs':['SKFGPK01']})
            for field,value in [('native_commit','other'),('adapter_sha256','bad'),('graph_magic','SKFGSG01'),('windows_custom_layout','pending')]:
                p.write_text(json.dumps(dict(data,**{field:value})),encoding='utf-8')
                with self.assertRaises(ValueError):layout_scope(p,'r','a')
            p.write_text(' '*4097,encoding='utf-8')
            with self.assertRaises(ValueError):layout_scope(p,'r','a')
if __name__=='__main__':unittest.main()
