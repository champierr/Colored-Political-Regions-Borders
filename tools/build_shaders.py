"""Build dynamic texture shaders without per-mod capacity variants."""
from pathlib import Path
import os, subprocess, sys, tempfile
from shader_compile import compile_effect
ROOT = Path(__file__).resolve().parents[1]
SHADERS = ROOT / 'shaders'
OUT = ROOT / 'patcher' / 'shaders' / 'dynamic'
def main():
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='cprb-shaders-') as work:
        for profile, name in [('ps_2_a', 'mb_2a.fxo'), ('ps_2_b', 'mb_2b.fxo')]:
            binary, messages = compile_effect(SHADERS/'mb.fx', profile)
            (Path(work)/name).write_bytes(binary)
            (OUT/(name+'.log')).write_text(messages, encoding='utf-8')
            print(name+' compiled', flush=True)
        for name in ('mb_2a.fxo', 'mb_2b.fxo'):
            pending=OUT/(name+'.new')
            pending.write_bytes((Path(work)/name).read_bytes())
            os.replace(pending,OUT/name)
    return 0
if __name__ == '__main__': sys.exit(main())
