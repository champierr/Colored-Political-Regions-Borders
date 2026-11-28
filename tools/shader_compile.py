"""Compile legacy D3D9 effects with Windows' D3DCompiler_47, not the crashing 2009 fxc."""
import ctypes as c
from pathlib import Path

def compile_effect(path, profile):
    path=Path(path).resolve();source=path.read_bytes()
    class Macro(c.Structure):
        _fields_=[('name',c.c_char_p),('definition',c.c_char_p)]
    macros=(Macro*2)(Macro(b'PS_2_X',profile.encode()),Macro(None,None))
    compiler=c.WinDLL('d3dcompiler_47.dll').D3DCompile
    compiler.argtypes=[c.c_void_p,c.c_size_t,c.c_char_p,c.c_void_p,c.c_void_p,
        c.c_char_p,c.c_char_p,c.c_uint,c.c_uint,c.POINTER(c.c_void_p),c.POINTER(c.c_void_p)]
    compiler.restype=c.c_long
    code=c.c_void_p();errors=c.c_void_p()
    def data_and_release(blob):
        if not blob.value:return b''
        table=c.cast(blob,c.POINTER(c.POINTER(c.c_void_p))).contents
        address=c.WINFUNCTYPE(c.c_void_p,c.c_void_p)(table[3])(blob)
        size=c.WINFUNCTYPE(c.c_size_t,c.c_void_p)(table[4])(blob)
        data=c.string_at(address,size)
        c.WINFUNCTYPE(c.c_ulong,c.c_void_p)(table[2])(blob)
        return data
    # D3D_COMPILE_STANDARD_FILE_INCLUDE resolves includes relative to the source path.
    result=compiler(source,len(source),str(path).encode(),macros,c.c_void_p(1),None,
                    b'fx_2_0',0,0,c.byref(code),c.byref(errors))
    binary=data_and_release(code);messages=data_and_release(errors).decode(errors='replace').rstrip('\0')
    if result<0:raise RuntimeError('Shader compile failed: 0x%08x\n%s'%(result&0xffffffff,messages))
    return binary,messages
