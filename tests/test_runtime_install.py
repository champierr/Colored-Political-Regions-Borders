import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'patcher'))
import runtime_install as r

class RuntimeTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup)
        self.root=Path(self.tmp.name);(self.root/'mb_warband.exe').write_bytes(b'game')
        self.proxy=self.root/'payload';self.proxy.write_bytes(b'new-proxy')
        self.system=self.root/'system';self.system.write_bytes(b'Microsoft-original')
        self.module=self.root/'Modules'/'A'
    def install(self,module=None):r.install(self.root,module or self.module,self.proxy,self.system)
    def test_no_previous_dll(self):
        self.install();self.assertEqual((self.root/r.ORIGINAL).read_bytes(),b'Microsoft-original')
        r.uninstall(self.root,self.module)
        self.assertFalse((self.root/r.PROXY).exists());self.assertFalse((self.root/r.ORIGINAL).exists())
    def test_existing_dlls_restored_exactly_after_update(self):
        (self.root/r.PROXY).write_bytes(b'old-custom');(self.root/r.ORIGINAL).write_bytes(b'previous-file')
        self.install();self.proxy.write_bytes(b'updated-proxy');self.install()
        r.uninstall(self.root,self.module)
        self.assertEqual((self.root/r.PROXY).read_bytes(),b'old-custom')
        self.assertEqual((self.root/r.ORIGINAL).read_bytes(),b'previous-file')
        self.assertTrue(list((self.root/r.BACKUP/'history').glob('*/*')))
    def test_multiple_mods_share_runtime(self):
        self.install();other=self.root/'Modules'/'B';self.install(other)
        r.uninstall(self.root,self.module);self.assertTrue((self.root/r.PROXY).exists())
        r.uninstall(self.root,other);self.assertFalse((self.root/r.PROXY).exists())
    def test_external_edit_is_preserved(self):
        self.install();(self.root/r.PROXY).write_bytes(b'users-new-DLL')
        with self.assertRaises(r.RuntimeError):r.uninstall(self.root,self.module)
        self.assertEqual((self.root/r.PROXY).read_bytes(),b'users-new-DLL')
    def test_failure_rolls_back_both_files(self):
        (self.root/r.PROXY).write_bytes(b'old-custom');original=r.atomic;failed=False
        def fail_once(path,data):
            nonlocal failed
            if Path(path)==self.root/r.PROXY and data==b'new-proxy' and not failed:
                failed=True;raise OSError('simulated locked DLL')
            original(path,data)
        with patch.object(r,'atomic',side_effect=fail_once):
            with self.assertRaises(OSError):self.install()
        self.assertEqual((self.root/r.PROXY).read_bytes(),b'old-custom')
        self.assertFalse((self.root/r.ORIGINAL).exists())
    def test_corrupt_backup_blocks_restore(self):
        (self.root/r.PROXY).write_bytes(b'old');self.install()
        record=r.read(self.root/r.BACKUP/'install.json')
        (self.root/record['originals'][r.PROXY]['path']).write_bytes(b'damaged')
        with self.assertRaises(r.RuntimeError):r.uninstall(self.root,self.module)
        self.assertEqual((self.root/r.PROXY).read_bytes(),b'new-proxy')

if __name__=='__main__':unittest.main()
