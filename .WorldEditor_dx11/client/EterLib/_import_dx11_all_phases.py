# Dual-wrap Martysama DX11 graphics files over Ameria DX9 files.
# Result: #ifdef USE_D3D11 -> Martysama, #else -> Ameria.
import os
import shutil

SRC_ROOT = r"D:\DX11 SERVERFILES\CLIENT_SOURCE\Binary"
DST_ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
SRC_EXT = r"D:\DX11 SERVERFILES\CLIENT_SOURCE\Extern\include"

PAIRS = [
    "EterLib/GrpBase.h",
    "EterLib/GrpBase.cpp",
    "EterLib/GrpDevice.h",
    "EterLib/GrpDevice.cpp",
    "EterLib/StateManager.h",
    "EterLib/StateManager.cpp",
    "EterLib/GrpScreen.cpp",
    "EterLib/GrpVertexBuffer.h",
    "EterLib/GrpVertexBuffer.cpp",
    "EterLib/GrpIndexBuffer.h",
    "EterLib/GrpIndexBuffer.cpp",
    "EterLib/GrpTexture.h",
    "EterLib/GrpTexture.cpp",
    "EterLib/GrpImageTexture.h",
    "EterLib/GrpImageTexture.cpp",
    "EterLib/GrpFontTexture.h",
    "EterLib/GrpFontTexture.cpp",
    "EterLib/GrpPixelShader.h",
    "EterLib/GrpPixelShader.cpp",
    "EterLib/GrpVertexShader.h",
    "EterLib/GrpVertexShader.cpp",
    "EterLib/GrpDIB.h",
    "EterLib/GrpDIB.cpp",
    "EterLib/GrpLightManager.cpp",
    "EterLib/GrpRenderTargetTexture.h",
    "EterLib/GrpRenderTargetTexture.cpp",
    "EterLib/GrpShadowTexture.h",
    "EterLib/GrpShadowTexture.cpp",
    "EterLib/BlockTexture.cpp",
    "EterLib/SkyBox.cpp",
    "EterLib/GrpImageInstance.cpp",
    "EterLib/GrpExpandedImageInstance.cpp",
    "EterLib/GrpTextInstance.cpp",
    "GameLib/MapOutdoorCharacterShadow.cpp",
    "GameLib/MapOutdoorWater.cpp",
    "SpeedTreeLib/SpeedTreeWrapper.cpp",
    "SpeedTreeLib/SpeedTreeWrapper.h",
    "SpeedTreeLib/VertexShaders.h",
    "EterGrnLib/ModelInstanceRender.cpp",
    "EffectLib/ParticleSystemInstance.cpp",
    "EffectLib/EffectMeshInstance.cpp",
]

NEW_FILES = [
    "EterLib/VTFInstanceManager.h",
    "EterLib/VTFInstanceManager.cpp",
    "SpeedTreeLib/SpeedTreeForestDX11.h",
    "SpeedTreeLib/SpeedTreeForestDX11.cpp",
    "EffectLib/GpuParticlePool.h",
    "EffectLib/GpuParticlePool.cpp",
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


def wrap_new(src_text, is_header):
    if is_header:
        body = src_text
        if body.lstrip().startswith("#pragma once"):
            body = body.lstrip()[len("#pragma once"):].lstrip("\r\n")
        return "#pragma once\n#ifdef USE_D3D11\n" + body.rstrip() + "\n#endif\n"
    head, rest = split_stdafx(src_text)
    if not head.strip():
        head = '#include "StdAfx.h"\n'
    return head.rstrip() + "\n#ifdef USE_D3D11\n" + rest.rstrip() + "\n#endif\n"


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
        src_text = read_text(src)
        dst_text = read_text(dst)
        if rel.endswith(".h"):
            out = wrap_header(src_text, dst_text)
        else:
            out = wrap_cpp(src_text, dst_text)
        write_text(dst, out)
        print("PAIR", rel)
        ok += 1

    for rel in NEW_FILES:
        src = os.path.join(SRC_ROOT, rel.replace("/", os.sep))
        dst = os.path.join(DST_ROOT, rel.replace("/", os.sep))
        if not os.path.isfile(src):
            print("SKIP new missing", rel)
            skip += 1
            continue
        write_text(dst, wrap_new(read_text(src), rel.endswith(".h")))
        print("NEW", rel)
        ok += 1

    stb_src = os.path.join(SRC_EXT, "stb_image.h")
    stb_dst = os.path.normpath(os.path.join(DST_ROOT, "..", "extern", "include", "stb_image.h"))
    if os.path.isfile(stb_src):
        folder = os.path.dirname(stb_dst)
        if not os.path.isdir(folder):
            os.makedirs(folder)
        shutil.copy2(stb_src, stb_dst)
        print("copied stb_image.h")
    print("done ok=%d skip=%d" % (ok, skip))


if __name__ == "__main__":
    main()
