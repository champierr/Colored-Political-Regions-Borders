from pathlib import Path
import math
import struct
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'patcher'))
import cprb_patcher as cp
import fx_effect

class DynamicTests(unittest.TestCase):
    def test_every_center_has_a_parameter_and_update(self):
        for count in (1,320,371,641,1024,5000):
            centers=[(i,i*.25,-i*.25,'town') for i in range(count)]
            params=cp.parameter_names(count)
            ops=cp.update_script_ops(centers,60,None)
            sent=[op[1] for op in ops if isinstance(op,tuple) and op[0]==cp.set_shader_param_float4]
            self.assertEqual(sent,['@cprbcenter%d'%i for i in range(count)])
            self.assertEqual(len(params),count+3)
            self.assertFalse(any('cprbc' in name and not name.startswith('cprbcenter') for name in params))
    def test_no_coordinate_clamping(self):
        self.assertEqual(cp._coordinate(6000),24000)
        self.assertEqual(cp._coordinate(-6000),-24000)
        with self.assertRaises(cp.PatchError):cp._coordinate(1e20)
    @unittest.skipUnless(cp.shader_dir(),'Build shaders first (Windows)')
    def test_shader_round_trip_and_cpu_parameters(self):
        for file in cp.SHADER_FILES:
            effect=fx_effect.load(Path(cp.shader_dir())/file)
            cp.configure_dynamic_effect(effect,1024)
            loaded=fx_effect.Effect(effect.to_bytes())
            names=loaded.param_names()
            self.assertIn('cprbcenter1023',names)
            reference=loaded.param_definition(names.index('cprbsize'))
            for name in ('cprbcenter0','cprbcenter1023'):
                center=loaded.param_definition(names.index(name))
                self.assertEqual(center['dims'],reference['dims'])
                self.assertEqual(center['class'],reference['class'])
                self.assertEqual(center['type'],reference['type'])
            self.assertEqual(len([n for n in names if n.startswith('cprbcenter')]),1024)
            p=loaded.params[names.index('cprbcount')]
            self.assertEqual(struct.unpack_from('<f',loaded.data,p[1])[0],1024)
            for name in cp.MAP_TECHNIQUES:self.assertIn(name,loaded.technique_names())

if __name__=='__main__':unittest.main()
