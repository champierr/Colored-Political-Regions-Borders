"""Read PE DLL exports to generate a transparent, ordinal-preserving D3DX forwarder."""
import struct
from pathlib import Path

def exports(path):
    data = Path(path).read_bytes()
    if data[:2] != b'MZ': raise ValueError('Not a PE file')
    pe = struct.unpack_from('<I', data, 0x3c)[0]
    if data[pe:pe+4] != b'PE\0\0': raise ValueError('Not a PE file')
    machine, n = struct.unpack_from('<HH', data, pe+4)
    if machine != 0x14c: raise ValueError('Warband needs a 32-bit x86 DLL')
    opt = pe+24
    if struct.unpack_from('<H', data, opt)[0] != 0x10b: raise ValueError('Not PE32')
    sections = opt + struct.unpack_from('<H', data, pe+20)[0]
    rows = [struct.unpack_from('<IIII', data, sections+40*i+8) for i in range(n)]
    def offset(rva):
        for size, start, raw_size, raw in rows:
            if start <= rva < start+max(size,raw_size): return raw+rva-start
        raise ValueError('Invalid PE RVA')
    def u32(p): return struct.unpack_from('<I', data, p)[0]
    def string(p): return data[p:data.index(b'\0',p)].decode('ascii')
    table=offset(u32(opt+96))
    base, count, named, functions, names, ordinals=struct.unpack_from('<6I',data,table+16)
    by_index={}
    for i in range(named):
        index=struct.unpack_from('<H',data,offset(ordinals)+i*2)[0]
        by_index[index]=string(offset(u32(offset(names)+i*4)))
    result=[]
    for i in range(count):
        if u32(offset(functions)+i*4): result.append((base+i,by_index.get(i)))
    return result

def definition(path):
    hooks={'D3DXCreateEffectFromFileA':'CPRB_CreateEffectFromFileA@32',
           'D3DXCreateEffectFromFileW':'CPRB_CreateEffectFromFileW@32',
           'D3DXCreateEffect':'CPRB_CreateEffect@36'}
    lines=['LIBRARY d3dx9_42','EXPORTS']
    for ordinal,name in exports(path):
        if name is None: raise ValueError('Unexpected unnamed export; refuse an incomplete forwarder')
        target=hooks.get(name,'cprb_original_d3dx9_42.'+name)
        lines.append('  %s=%s @%d' % (name,target,ordinal))
    return '\n'.join(lines)+'\n'

if __name__=='__main__':
    import sys
    Path(sys.argv[2]).write_text(definition(sys.argv[1]),encoding='ascii')
