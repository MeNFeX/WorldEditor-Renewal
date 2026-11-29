# Dual-wrap remaining Martysama DX11 files (F3-F7).
# Do not re-wrap files that already have USE_D3D11 at the top.
import os
import shutil

SRC_ROOT = r"D:\DX11 SERVERFILES\CLIENT_SOURCE\Binary"
DST_ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

PAIRS = [
    "GameLib/MapOutdoorRender.cpp",
    "GameLib/MapOutdoorRenderHTP.cpp",
    "GameLib/MapOutdoorRenderSTP.cpp",
    "GameLib/AreaTerrain.cpp",
    "GameLib/SnowEnvironment.cpp",
    "GameLib/MapManager.cpp",
    "EterLib/LensFlare.cpp",
    "EterPythonLib/PythonGraphic.cpp",
    "EterGrnLib/Model.h",
    "EterGrnLib/Model.cpp",
    "EterGrnLib/Mesh.h",
    "EterGrnLib/Mesh.cpp",
    "EterGrnLib/Material.h",
    "EterGrnLib/Material.cpp",
    "EterGrnLib/ModelInstance.h",
    "EterGrnLib/ModelInstance.cpp",
    "EterGrnLib/ModelInstanceUpdate.cpp",
    "EterGrnLib/ModelInstanceModel.cpp",
    "EterGrnLib/ModelInstanceMotion.cpp",
    "EterGrnLib/LODController.h",
    "EterGrnLib/LODController.cpp",
    "EterGrnLib/ThingInstance.h",
    "EterGrnLib/ThingInstance.cpp",
]


def read_text(path):
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        return f.read()


def write_text(path, text):
    folder = os.path.dirname(path)
    if folder and not os.path.isdir(folder):
        os.makedirs(folder)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


def already_wrapped(text):
    head = text[:800]
    return "#ifdef USE_D3D11" in head or "#if defined(USE_D3D11)" in head


def split_stdafx(text):
    lines = text.splitlines(True)
    head = []
    rest = []
    found = False
    for i, line in enumerate(lines):
        if not found:
            head.append(line)
            if "StdAfx.h" in line or "stdafx.h" in line:
                found = True
                rest = lines[i + 1 :]
                break
        else:
            rest.append(line)
    if not found:
        return "", text
    return "".join(head), "".join(rest)


def wrap_header(src_text, dst_text):
    def strip_pragma(t):
        t = t.lstrip()
        if t.startswith("#pragma once"):
            t = t[len("#pragma once"):].lstrip("\r\n")
        return t
    return (
        "#pragma once\n"
        "#ifdef USE_D3D11\n"
        + strip_pragma(src_text).rstrip()
        + "\n#else\n"
        + strip_pragma(dst_text).rstrip()
        + "\n#endif\n"
    )


def wrap_cpp(src_text, dst_text):
    s_head, s_rest = split_stdafx(src_text)
    d_head, d_rest = split_stdafx(dst_text)
    head = d_head if d_head.strip() else s_head
    if not head.strip():
        head = '#include "StdAfx.h"\n'
    return (
        head.rstrip()
        + "\n#ifdef USE_D3D11\n"
        + s_rest.rstrip()
        + "\n#else\n"
        + d_rest.rstrip()
        + "\n#endif\n"
    )


def main():
    ok = 0
    skip = 0
    for rel in PAIRS:
        src = os.path.join(SRC_ROOT, rel.replace("/", os.sep))
        dst = os.path.join(DST_ROOT, rel.replace("/", os.sep))
        if not os.path.isfile(src) or not os.path.isfile(dst):
            print("SKIP missing", rel, "src", os.path.isfile(src), "dst", os.path.isfile(dst))
            skip += 1
            continue
        dst_text = read_text(dst)
        if already_wrapped(dst_text):
            print("SKIP already wrapped", rel)
            skip += 1
            continue
        src_text = read_text(src)
        if rel.endswith(".h"):
            out = wrap_header(src_text, dst_text)
        else:
            out = wrap_cpp(src_text, dst_text)
        write_text(dst, out)
        print("PAIR", rel)
        ok += 1
    print("done ok=%d skip=%d" % (ok, skip))


if __name__ == "__main__":
    main()
