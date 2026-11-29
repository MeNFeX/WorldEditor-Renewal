# Phase 0 helper: copy Martysama DX11 core into Ameria, wrapped in USE_D3D11.
# Run once from repo; safe to re-run (overwrites only DX11-gated files).
import os
import shutil

SRC_LIB = r"D:\DX11 SERVERFILES\CLIENT_SOURCE\Binary\EterLib"
SRC_SH = r"D:\DX11 SERVERFILES\CLIENT_SOURCE\Binary\client shaders\shaders"
DST_LIB = os.path.dirname(os.path.abspath(__file__))
DST_SH = os.path.normpath(os.path.join(DST_LIB, "..", "GameShaders", "DX11"))

HEADERS = [
    "ShaderManager.h",
    "ShaderInit.h",
    "DX11Cache.h",
    "DX11Resource.h",
    "StateObjectCache.h",
    "GrpStateEnum.h",
    "GrpMathType.h",
    "GrpLightType.h",
]
CPPS = [
    "ShaderManager.cpp",
    "ShaderManagerCB.cpp",
    "ShaderInit.cpp",
    "DX11Cache.cpp",
    "DX11Resource.cpp",
]

def read_text(path):
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        return f.read()

def write_text(path, text):
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)

def wrap_header(text):
    body = text
    if body.startswith("#pragma once"):
        body = body[len("#pragma once"):].lstrip("\r\n")
    return "#pragma once\n#ifdef USE_D3D11\n" + body.rstrip() + "\n#endif\n"

def wrap_cpp(text):
    lines = text.splitlines(True)
    out = []
    inserted = False
    for i, line in enumerate(lines):
        out.append(line)
        if (not inserted) and ("StdAfx.h" in line or "stdafx.h" in line):
            out.append("#ifdef USE_D3D11\n")
            inserted = True
            rest = "".join(lines[i + 1 :])
            out.append(rest)
            break
    if not inserted:
        return "#ifdef USE_D3D11\n" + text.rstrip() + "\n#endif\n"
    result = "".join(out)
    if not result.rstrip().endswith("#endif"):
        result = result.rstrip() + "\n#endif\n"
    return result

def main():
    if not os.path.isdir(SRC_LIB):
        raise SystemExit("missing source: %s" % SRC_LIB)
    os.makedirs(DST_SH, exist_ok=True)
    for name in HEADERS:
        src = os.path.join(SRC_LIB, name)
        dst = os.path.join(DST_LIB, name)
        write_text(dst, wrap_header(read_text(src)))
        print("header", name)
    for name in CPPS:
        src = os.path.join(SRC_LIB, name)
        dst = os.path.join(DST_LIB, name)
        write_text(dst, wrap_cpp(read_text(src)))
        print("cpp", name)
    for fname in os.listdir(SRC_SH):
        if fname.lower().endswith(".hlsl"):
            shutil.copy2(os.path.join(SRC_SH, fname), os.path.join(DST_SH, fname))
            print("shader", fname)
    print("done")

if __name__ == "__main__":
    main()
