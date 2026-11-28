from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'patcher'))
import cprb_patcher as cp
import runtime_install as rt

@unittest.skipUnless(cp.shader_dir(),'Build shaders first (Windows)')
class InstallerTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup)
        self.game=Path(self.tmp.name)/'game';self.game.mkdir()
        (self.game/'mb_warband.exe').write_bytes(b'game')
        self.mod=self.game/'Modules'/'Test';self.mod.mkdir(parents=True)
        files={'module.ini':'module_name = Test\n','factions.txt':'factionsfile version 1\n101\n'+''.join('fac_test_%d Test 0 0\n'%i for i in range(101)),
            'parties.txt':'partiesfile version 1\n371 371\n'+''.join('1 %d %d p_town_%d Town 0 0 0 0 0 0 0 0 0 %s %s\n'%(i,i,i,i*.25,-i*.25) for i in range(371)),
            'scripts.txt':'scriptsfile version 1\n0\n','simple_triggers.txt':'simple_triggers_file version 1\n0\n',
            'quick_strings.txt':'0\n','presentations.txt':'presentationsfile version 1\n0\n',
            'meshes.txt':'1\nmesh_white_plane 0 0 0 0 0 0 0 0 0\n'}
        for name,data in files.items():(self.mod/name).write_text(data)
        self.before=cp._module_files(self.mod)
        # DLL bytes are irrelevant to these file transaction tests; never loaded.
        self.resources=Path(self.tmp.name)/'resources';(self.resources/'runtime').mkdir(parents=True)
        (self.resources/'runtime'/rt.PROXY).write_bytes(b'test-proxy')
        self.old=cp.resource_dir
        self.resources_patch=patch.object(cp,'resource_dir',return_value=str(self.resources))
        self.resources_patch.start();self.addCleanup(self.resources_patch.stop)
        self.shaders_patch=patch.object(cp,'shader_dir',return_value=str(Path(self.old())/'shaders'/'dynamic'))
        self.shaders_patch.start();self.addCleanup(self.shaders_patch.stop)
        (self.game/rt.PROXY).write_bytes(b'original-dll')
    def test_install_update_and_uninstall(self):
        cp.install(self.mod,log=lambda _:None)
        m=cp.ModInfo(self.mod)
        self.assertEqual(len(m.centers),371);self.assertEqual(m.num_factions,101)
        self.assertTrue(m.installed)
        self.assertEqual((self.game/rt.ORIGINAL).read_bytes(),b'original-dll')
        cp.install(self.mod,opacity=45,log=lambda _:None)
        self.assertEqual(cp.ModInfo(self.mod).installed['opacity'],45)
        cp.uninstall(self.mod,log=lambda _:None)
        self.assertEqual(cp._module_files(self.mod),self.before)
        self.assertEqual((self.game/rt.PROXY).read_bytes(),b'original-dll')
    def test_runtime_failure_restores_mod(self):
        with patch.object(rt,'install',side_effect=OSError('locked DLL')):
            with self.assertRaises(cp.PatchError):cp.install(self.mod,log=lambda _:None)
        self.assertEqual(cp._module_files(self.mod),self.before)
    def test_uninstall_conflict_restores_patched_mod(self):
        cp.install(self.mod,log=lambda _:None);installed=cp._module_files(self.mod)
        (self.game/rt.PROXY).write_bytes(b'changed-by-user')
        with self.assertRaises(cp.PatchError):cp.uninstall(self.mod,log=lambda _:None)
        self.assertEqual(cp._module_files(self.mod),installed)
        self.assertEqual((self.game/rt.PROXY).read_bytes(),b'changed-by-user')

if __name__=='__main__':unittest.main()
