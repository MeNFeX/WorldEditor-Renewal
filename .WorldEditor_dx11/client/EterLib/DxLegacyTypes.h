#pragma once
//////////////////////////////////////////////////////////////////////////
// DxLegacyTypes.h
// Plain value types / constants still referenced by leftover call sites.
// No d3d9.h / d3d9types.h / d3d9.lib.
//////////////////////////////////////////////////////////////////////////

#include <windef.h>  // DWORD, BYTE, WORD, FLOAT

//--------------------------------------------------------------------------
// D3DCOLOR — packed 32-bit ARGB colour
//--------------------------------------------------------------------------
typedef DWORD D3DCOLOR;

#ifndef D3DCOLOR_ARGB
#define D3DCOLOR_ARGB(a,r,g,b) \
    ((D3DCOLOR)(((DWORD)(a)<<24)|((DWORD)(r)<<16)|((DWORD)(g)<<8)|(DWORD)(b)))
#endif
#ifndef D3DCOLOR_XRGB
#define D3DCOLOR_XRGB(r,g,b) D3DCOLOR_ARGB(0xff,r,g,b)
#endif
#ifndef D3DCOLOR_RGBA
#define D3DCOLOR_RGBA(r,g,b,a) D3DCOLOR_ARGB(a,r,g,b)
#endif

//--------------------------------------------------------------------------
// D3DVECTOR — plain three-float vector
//--------------------------------------------------------------------------
#ifndef D3DVECTOR_DEFINED
#define D3DVECTOR_DEFINED
typedef struct _D3DVECTOR {
    float x, y, z;
} D3DVECTOR;
#endif

//--------------------------------------------------------------------------
// D3DCOLORVALUE — four-float RGBA colour value
//--------------------------------------------------------------------------
#ifndef D3DCOLORVALUE_DEFINED
#define D3DCOLORVALUE_DEFINED
typedef struct _D3DCOLORVALUE {
    float r, g, b, a;
} D3DCOLORVALUE;
#endif

//--------------------------------------------------------------------------
// D3DMATRIX — 4×4 float matrix (legacy packed layout)
//--------------------------------------------------------------------------
#ifndef D3DMATRIX_DEFINED
#define D3DMATRIX_DEFINED
typedef struct _D3DMATRIX {
    union {
        struct {
            float _11, _12, _13, _14;
            float _21, _22, _23, _24;
            float _31, _32, _33, _34;
            float _41, _42, _43, _44;
        };
        float m[4][4];
    };
} D3DMATRIX;
#endif

//--------------------------------------------------------------------------
// Legacy D3DX image filter flags (defaults on CGraphicImage ctors)
//--------------------------------------------------------------------------
#ifndef D3DX_FILTER_NONE
#define D3DX_FILTER_NONE 1
#endif
#ifndef D3DX_FILTER_POINT
#define D3DX_FILTER_POINT 2
#endif
#ifndef D3DX_FILTER_LINEAR
#define D3DX_FILTER_LINEAR 3
#endif
#ifndef D3DX_FILTER_TRIANGLE
#define D3DX_FILTER_TRIANGLE 4
#endif
#ifndef D3DX_FILTER_BOX
#define D3DX_FILTER_BOX 5
#endif

//--------------------------------------------------------------------------
// Texture-stage color ops (numeric values match D3D9 / ETextureOp)
//--------------------------------------------------------------------------
#ifndef D3DTOP_DISABLE
#define D3DTOP_DISABLE                 1
#define D3DTOP_SELECTARG1              2
#define D3DTOP_SELECTARG2              3
#define D3DTOP_MODULATE                4
#define D3DTOP_MODULATE2X              5
#define D3DTOP_MODULATE4X              6
#define D3DTOP_ADD                     7
#define D3DTOP_ADDSIGNED               8
#define D3DTOP_ADDSIGNED2X             9
#define D3DTOP_SUBTRACT                10
#define D3DTOP_ADDSMOOTH               11
#define D3DTOP_BLENDDIFFUSEALPHA       12
#define D3DTOP_BLENDTEXTUREALPHA       13
#define D3DTOP_BLENDFACTORALPHA        14
#define D3DTOP_BLENDTEXTUREALPHAPM     15
#define D3DTOP_BLENDCURRENTALPHA       16
#define D3DTOP_PREMODULATE             17
#define D3DTOP_MODULATEALPHA_ADDCOLOR  18
#define D3DTOP_MODULATECOLOR_ADDALPHA  19
#define D3DTOP_MODULATEINVALPHA_ADDCOLOR 20
#define D3DTOP_MODULATEINVCOLOR_ADDALPHA 21
#define D3DTOP_BUMPENVMAP              22
#define D3DTOP_BUMPENVMAPLUMINANCE     23
#define D3DTOP_DOTPRODUCT3             24
#define D3DTOP_MULTIPLYADD             25
#define D3DTOP_LERP                    26
#endif

//--------------------------------------------------------------------------
// D3DLIGHT9 — still used by EffectLib / GrpLightManager bridge into TLight
//--------------------------------------------------------------------------
#ifndef D3DLIGHTTYPE_DEFINED
#define D3DLIGHTTYPE_DEFINED
typedef enum _D3DLIGHTTYPE {
    D3DLIGHT_POINT       = 1,
    D3DLIGHT_SPOT        = 2,
    D3DLIGHT_DIRECTIONAL = 3,
    D3DLIGHT_FORCE_DWORD = 0x7fffffff
} D3DLIGHTTYPE;
#endif

#ifndef D3DLIGHT9_DEFINED
#define D3DLIGHT9_DEFINED
typedef struct _D3DLIGHT9 {
    D3DLIGHTTYPE  Type;
    D3DCOLORVALUE Diffuse;
    D3DCOLORVALUE Specular;
    D3DCOLORVALUE Ambient;
    D3DVECTOR     Position;
    D3DVECTOR     Direction;
    float         Range;
    float         Falloff;
    float         Attenuation0;
    float         Attenuation1;
    float         Attenuation2;
    float         Theta;
    float         Phi;
} D3DLIGHT9;
#endif
