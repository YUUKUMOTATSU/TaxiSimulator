"""Static check of the editor scripts against the `unreal-stub` package: pyright plus property names.

    pip install pyright unreal-stub && python check_python.py
"""
import ast
import json
import os
import re
import subprocess
import sys

# in the engine (5.8) or in this project's own module, but not in the stub, which stops at 5.6
NEWER = {"combine_static_meshes_behavior", "InterchangeCombineStaticMeshesBehavior", "shape_preservation", "NaniteShapePreservation", "GinzaInstances"}
HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "TokyoTaxi", "Content", "Python")


def main():
    import importlib.util
    stub = os.path.join(os.path.dirname(importlib.util.find_spec("unreal").origin), "unreal.py")
    text = open(stub, encoding="utf-8", errors="replace").read()
    names = set(re.findall(r"^\s+- ``(\w+)``", text, re.M))
    classes = dict(re.findall(r"^class (\w+)\((\w*)\)", text, re.M))
    body = {}

    def props(c):
        o = set()
        while c in classes:
            if c not in body:
                i = text.index(f"\nclass {c}(")
                j = text.find("\nclass ", i + 5)
                body[c] = set(re.findall(r"^\s+- ``(\w+)``", text[i:j], re.M))
            o |= body[c]
            c = classes[c]
        return o
    bad = []
    for f in sorted(os.listdir(SRC)):
        if not f.endswith(".py"):
            continue
        for n in ast.walk(ast.parse(open(os.path.join(SRC, f), encoding="utf-8").read())):
            if not isinstance(n, ast.Call):
                continue
            fn = n.func
            if isinstance(fn, ast.Attribute) and fn.attr in ("set_editor_property", "get_editor_property") and n.args and isinstance(n.args[0], ast.Constant) and n.args[0].value not in names:
                bad.append(f"{f}:{n.lineno} property {n.args[0].value}")
            if isinstance(fn, ast.Attribute) and fn.attr == "node" and n.args and isinstance(n.args[0], ast.Attribute):
                have = props(n.args[0].attr)
                for k in n.keywords:
                    if k.arg not in have:
                        bad.append(f"{f}:{n.lineno} {n.args[0].attr}.{k.arg}")
            if isinstance(fn, ast.Name) and fn.id == "Graph":
                bad += [f"{f}:{n.lineno} Material.{k.arg}" for k in n.keywords if k.arg not in props("Material")]
            if isinstance(fn, ast.Name) and fn.id == "dict" and any(k.arg == "auto_exposure_bias" for k in n.keywords):
                have = props("PostProcessSettings")
                for k in n.keywords:
                    o = ("override_b_" if k.arg == "mega_lights" else "override_") + k.arg
                    bad += [f"{f}:{n.lineno} PostProcessSettings.{q}" for q in (k.arg, o) if q not in have]
    cfg = os.path.join(SRC, "pyrightconfig.json")
    json.dump(dict(include=["."], typeCheckingMode="basic", pythonVersion="3.11", reportAttributeAccessIssue="error", reportOptionalMemberAccess="none"), open(cfg, "w"))
    try:
        r = subprocess.run([sys.executable, "-m", "pyright", "-p", cfg, "--pythonpath", sys.executable, "--outputjson"], capture_output=True, text=True)
    finally:
        os.remove(cfg)
    # the real module converts str, list and Python classes to Name, Array and Class by itself
    soft = re.compile(r'to parameter "\w+" of type "(Class|Name|Array|Text|Set)"')
    for d in json.loads(r.stdout)["generalDiagnostics"]:
        if d["severity"] == "error" and not soft.search(d["message"]):
            bad.append(f"{os.path.basename(d['file'])}:{d['range']['start']['line'] + 1} {d['message']}")
    bad = [b for b in bad if not NEWER & set(re.findall(r"\w+", b))]
    print(*bad, sep="\n")
    print(len(bad), "problems")
    return bool(bad)


if __name__ == "__main__":
    sys.exit(main())
