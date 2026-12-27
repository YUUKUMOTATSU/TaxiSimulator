"""Compiles the Custom-node snippets of ginza_materials.py with the Slang compiler (its language is a superset of HLSL).

    pip install slangpy && python check_hlsl.py
"""
import ctypes
import glob
import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "TokyoTaxi", "Content", "Python", "ginza_materials.py")
WIDTH = dict(Base=3, P=3, N=3, Tex=3, Color=3, A=3, B=3, Cam=3, Drift=3, UV=2, TexA=3, TexA2=3, TexB=3, Color2=3, Paint=3, Tx=3, Ty=3, Tz=3)


def library():
    root = os.environ.get("SLANG_DIR") or os.path.dirname(importlib.util.find_spec("slangpy").origin)
    f = glob.glob(os.path.join(root, "**", "libslang-compiler.so*"), recursive=True) + glob.glob(os.path.join(root, "**", "slang-compiler.dll"), recursive=True)
    f = sorted(f, key=len)[0]
    os.environ["PATH"] = os.path.dirname(f) + os.pathsep + os.environ.get("PATH", "")   # Windows: the compiler loads its other parts from there
    return ctypes.CDLL(f)


def compile_hlsl(src):
    """(ok, diagnostics) using Slang's C interface: HLSL in, SPIR-V out."""
    L, P = library(), ctypes.c_void_p
    for f, r, a in (("spCreateSession", P, [ctypes.c_char_p]), ("spCreateCompileRequest", P, [P]), ("spAddCodeGenTarget", ctypes.c_int, [P, ctypes.c_int]), ("spAddTranslationUnit", ctypes.c_int, [P, ctypes.c_int, ctypes.c_char_p]),
                    ("spAddTranslationUnitSourceString", None, [P, ctypes.c_int, ctypes.c_char_p, ctypes.c_char_p]), ("spFindProfile", ctypes.c_int, [P, ctypes.c_char_p]), ("spSetTargetProfile", None, [P, ctypes.c_int, ctypes.c_int]),
                    ("spAddEntryPoint", ctypes.c_int, [P, ctypes.c_int, ctypes.c_char_p, ctypes.c_int]), ("spCompile", ctypes.c_int, [P]), ("spGetDiagnosticOutput", ctypes.c_char_p, [P])):
        getattr(L, f).restype, getattr(L, f).argtypes = r, a
    ses = L.spCreateSession(None)
    req = L.spCreateCompileRequest(ses)
    L.spAddCodeGenTarget(req, 6)                                         # SLANG_SPIRV
    unit = L.spAddTranslationUnit(req, 2, None)                          # SLANG_SOURCE_LANGUAGE_HLSL
    L.spAddTranslationUnitSourceString(req, unit, b"snippet.hlsl", src.encode())
    L.spAddEntryPoint(req, unit, b"main", 5)                             # SLANG_STAGE_FRAGMENT
    ok = L.spCompile(req) == 0
    return ok, (L.spGetDiagnosticOutput(req) or b"").decode().strip()


def main():
    text = open(SRC, encoding="utf-8").read()
    ns = {}
    exec(text[text.index("NOISE ="):text.index("INSIDE =")], ns)         # only the strings, no engine module
    bad = 0
    for name, (code, size, pins) in ns["SNIPPETS"].items():
        ty = lambda n: {1: "float", 2: "float2", 3: "float3", 4: "float4"}[n]
        args = ", ".join(f"{ty(WIDTH.get(p, 1))} {p}" for p in pins)
        k, call = 0, []
        for p in pins:
            w = WIDTH.get(p, 1)
            call.append(f"{ty(w)}({', '.join(f'I[{(k + j) // 4}][{(k + j) % 4}]' for j in range(w))})")
            k += w
        src = f"cbuffer B {{ float4 I[8]; }};\n{ty(size)} Snippet({args})\n{{\n{code}\n}}\nfloat4 main() : SV_Target {{ {ty(size)} r = Snippet({', '.join(call)}); return {('r' if size == 4 else 'float4(r, 1)' if size == 3 else 'float4(r, 0, 1)' if size == 2 else 'r.xxxx')}; }}\n"
        ok, note = compile_hlsl(src)
        print("ok  " if ok else "FAIL", name, note)
        bad += not ok
    return bad


if __name__ == "__main__":
    sys.exit(main())
