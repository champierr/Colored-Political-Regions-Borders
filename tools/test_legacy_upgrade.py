"""Regression: install the actual v1.2.0 code, update, uninstall and compare every byte."""
from pathlib import Path
import subprocess
import sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'patcher'))
sys.path.insert(0,str(ROOT/'tests'))
import cprb_patcher as current
from test_installer_integration import InstallerTests

def main():
    case=InstallerTests();case.setUp()
    try:
        parties=case.mod/'parties.txt';lines=parties.read_text().splitlines()
        lines[1]='180 180';parties.write_text('\n'.join(lines[:182])+'\n')
        factions=case.mod/'factions.txt';lines=factions.read_text().splitlines()
        lines[1]='31';lines=lines[:33];lines[2]='fac_player_supporters_faction Player 0 0'
        factions.write_text('\n'.join(lines)+'\n')
        before=current._module_files(case.mod)
        source=subprocess.check_output(['git','show',
            '589717bafdf2ff259d1b2cae3dcb858ccd5d9518:patcher/cprb_patcher.py'],cwd=ROOT,text=True)
        old={'__file__':str(ROOT/'patcher/cprb_patcher.py'),'__name__':'legacy_patcher','__package__':''}
        exec(compile(source,'historical_1_2_0.py','exec'),old)
        # Use a compiled original-format shader fixture made by the historical builder if present.
        # CI obtains the exact historical shader source and compiles it with the modern compiler.
        if not old['shader_variants']():
            from shader_compile import compile_effect
            import tempfile
            with tempfile.TemporaryDirectory(prefix='cprb-legacy-shaders-') as folder:
                temp=Path(folder)
                for name in ('mb.fx','fx_configuration.h','cprb_map.fxh'):
                    (temp/name).write_bytes(subprocess.check_output(['git','show',
                        '589717bafdf2ff259d1b2cae3dcb858ccd5d9518:shaders/'+name],cwd=ROOT))
                builder=subprocess.check_output(['git','show',
                    '589717bafdf2ff259d1b2cae3dcb858ccd5d9518:tools/build_shaders.py'],cwd=ROOT,text=True)
                scope={'__file__':str(ROOT/'tools/build_shaders.py'),'__name__':'legacy_builder'}
                exec(compile(builder,'historical_shader_builder.py','exec'),scope)
                scope['SHADERS']=str(temp);scope['write_cells'](192)
                dest=ROOT/'patcher/shaders/192';dest.mkdir(parents=True,exist_ok=True)
                for profile,name in [('ps_2_a','mb_2a.fxo'),('ps_2_b','mb_2b.fxo')]:
                    data,_=compile_effect(temp/'mb.fx',profile);(dest/name).write_bytes(data)
        old['install'](str(case.mod),log=lambda _:None)
        assert current.ModInfo(case.mod).installed['version']=='1.2.0'
        current.install(case.mod,log=lambda _:None)
        assert current.ModInfo(case.mod).installed['version']==current.VERSION
        current.uninstall(case.mod,log=lambda _:None)
        assert current._module_files(case.mod)==before
        assert (case.game/'d3dx9_42.dll').read_bytes()==b'original-dll'
        print('PASS: v1.2.0 -> dynamic -> uninstall restores original files byte for byte')
    finally:case.doCleanups()

if __name__=='__main__':main()
