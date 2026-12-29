"""Compila os shaders e grava shaders.h. Usa a d3dcompiler_47.dll do proprio Windows."""
import ctypes, pathlib
here = pathlib.Path(__file__).parent
dll = ctypes.WinDLL('d3dcompiler_47.dll')
def call(blob, i, res, *a):
    vt = ctypes.cast(blob, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents
    return ctypes.WINFUNCTYPE(res, ctypes.c_void_p, *[type(x) for x in a])(vt[i])(blob, *a)
def data(blob):
    return ctypes.string_at(call(blob, 3, ctypes.c_void_p), call(blob, 4, ctypes.c_size_t))
out = ['/* Gerado por shaders/build.py; nao editar. */']
for name, target in (('quad_vs', 'vs_3_0'), ('icon_ps', 'ps_3_0'), ('post_ps', 'ps_3_0')):
    src = (here / f'{name}.hlsl').read_bytes()
    code, err = ctypes.c_void_p(), ctypes.c_void_p()
    hr = dll.D3DCompile(src, ctypes.c_size_t(len(src)), name.encode(), None, None, b'main', target.encode(),
                        ctypes.c_uint(1 << 15), 0, ctypes.byref(code), ctypes.byref(err))   # OPTIMIZATION_LEVEL3
    if hr: raise SystemExit(data(err).decode() if err else hex(hr & 0xffffffff))
    b = data(code); w = [int.from_bytes(b[i:i+4], 'little') for i in range(0, len(b), 4)]
    out.append(f'static const DWORD {name}[] = {{')
    out += ['    ' + ','.join(f'0x{x:x}' for x in w[i:i+12]) + ',' for i in range(0, len(w), 12)]
    out.append('};'); print(name, len(b), 'bytes')
(here / 'shaders.h').write_text('\n'.join(out) + '\n', encoding='ascii')
