#pragma once
/*
 * ShaderManager.h
 * DX11 Unified Shader System (Shader Model 5.0)
 *
 * Dedicated shaders
 * for each rendering type. HLSL is loaded from FoxFS/CEterPackManager and CSO is cached on disk.
 *
 * Features:
 * - Texture stage blending (MODULATE, SELECTARG1, etc.)
 * - Texture factor color modulation
 * - Multi-texture support (2 texture stages)
 * - Per-vertex lighting toggle
 * - Material properties (diffuse, specular, emissive)
 * - Alpha testing
 * - Fog
 */

#include <d3d11.h>
#include <d3dcompiler.h>
#include <DirectXMath.h>
#include <unordered_map>
#include <vector>
#include <atomic>
#include <thread>
#include "GrpBase.h"
#include "GrpLightType.h"
#include "GrpStateEnum.h"
#include "StateObjectCache.h"
#include "DX11Cache.h"
#include "../eterBase/Singleton.h"
#if (defined(_MSVC_LANG) && _MSVC_LANG >= 202002L) || (!defined(_MSVC_LANG) && __cplusplus >= 202002L)
#include <source_location>
#define HAS_SOURCE_LOCATION 1
#else
#define HAS_SOURCE_LOCATION 0
#endif

#pragma comment(lib, "d3dcompiler.lib")

using namespace DirectX;
#include <wrl/client.h>
using namespace Microsoft::WRL;
#include "DX11Resource.h"
//////////////////////////////////////////////////////////////////////////
// Shader Type Enumeration
//////////////////////////////////////////////////////////////////////////
enum EShaderType
{
	SHADER_NONE = -1,
	SHADER_UI,           // UI/2D rendering (TRANSFORMED/screen-space vertices)
	SHADER_MESH,         // 3D meshes with lighting (PNT vertices, single texture)
	SHADER_MESH_2TEX,    // 3D meshes with lighting (PNT2 vertices, two textures)
	SHADER_TERRAIN,      // Terrain rendering (PN vertices, generates texcoords)
	SHADER_WATER,        // Water surfaces (PD vertices)
	SHADER_SKY,          // Skybox rendering (PDT vertices, no lighting)
	SHADER_PARTICLE,     // Particle effects (PT/PDT vertices)
	SHADER_SHADOW,       // Shadow map rendering (depth-only pass)
	SHADER_SHADOW_SKINNED, // Shadow map rendering for GPU skinned meshes
	SHADER_SPEEDTREE,    // SpeedTree branches/fronds with wind animation
	SHADER_SPEEDTREE_LEAF, // SpeedTree leaves with GPU placement
	SHADER_MESH_NORMAL,  // Normal mapped mesh with tangent space lighting
	SHADER_MESH_SKINNED, // GPU skinned mesh (bone transforms on GPU)
	SHADER_GODRAYS,      // Volumetric light rays (god rays) post-process
	SHADER_MESH_VTF,     // VTF batched mesh rendering (instanced with vertex texture fetch)
	SHADER_SHADOW_VTF,   // VTF batched shadow rendering (instanced depth-only)
	SHADER_SPEEDTREE_VTF,// VTF batched SpeedTree rendering (instanced vegetation)
	SHADER_MESH_2TEX_VTF,// VTF batched two-texture mesh rendering (instanced dungeon blocks)
	SHADER_PARTICLE_PCT, // Particle effects with per-vertex color (PCT format, for CS output)
#ifdef ENABLE_BLOOM
	SHADER_BLOOM_BRIGHT,    // Bloom bright pass (luminance threshold)
	SHADER_BLOOM_BLUR,      // Bloom separable Gaussian blur
	SHADER_BLOOM_COMPOSITE, // Bloom scene + bloom additive composite
#endif
#ifdef ENABLE_SSAO
	SHADER_DEPTH_RESOLVE,   // MSAA depth resolve (sample 0)
#endif
	SHADER_GRASS,           // GPU instanced ground grass (SM 5.0 port of DX9 Grass.hlsl)
#ifdef ENABLE_ENTITY_OUTLINE
	SHADER_OUTLINE_MASK,        // White silhouette (shadow VS + outline mask PS)
	SHADER_OUTLINE_MASK_SKINNED,
	SHADER_OUTLINE_BLUR,
	SHADER_OUTLINE_COMPOSITE,
#endif
	SHADER_SPEEDTREE_LEAF_VTF,// VTF batched SpeedTree leaves (instanced billboards)
	SHADER_MESH_SKINNED_INST, // Instanced GPU skinning (bone palettes t7 + worlds b8)
	SHADER_SKY_PROCEDURAL,    // Dedicated procedural day sky (blue gradient + clouds + sun)
	SHADER_SMAA_EDGE,         // Shader AA (SMAA-style) pass 1: luma edge detection
	SHADER_SMAA_BLEND,        // Shader AA (SMAA-style) pass 2: edge-guided blend
	SHADER_DOF_GENERATE,      // Depth of Field pass 1: CoC generate (half-res)
	SHADER_DOF_DILATE_FAR,    // Depth of Field pass 2: dilate far CoC
	SHADER_DOF_BLUR_FAR,      // Depth of Field pass 3: blur far
	SHADER_DOF_BLUR_NEAR,     // Depth of Field pass 4: blur near
	SHADER_DOF_APPLY,         // Depth of Field pass 5: composite
	SHADER_SKY_AURORA2,       // Dedicated "Aurora 2" procedural night sky (contributed)
	SHADER_SKY_MAGMA,         // Reconstructed procedural magma sky
	SHADER_SKY_STARRY,        // Reconstructed procedural starry sky
	SHADER_SKY_COSMOS_REBUILT,// Reconstructed procedural cosmos sky
	SHADER_SKY_ICE_REBUILT,   // Reconstructed procedural ice sky
	SHADER_SKY_FOREST_REBUILT,// Reconstructed procedural forest sky
	SHADER_SKY_DUNGEON_REBUILT,// Reconstructed dungeon sky
	SHADER_SKY_NIGHTMARE_REBUILT,// Reconstructed procedural nightmare sky
	SHADER_SKY_PRISMA,        // Prisma procedural sky (gradient, sun, moon, noise clouds)
	SHADER_SKY_CLOUDS,        // Prisma cloud sheet (textured quad, not fog)
	SHADER_EFFECT_PARTICLE,
	SHADER_EFFECT_PARTICLE_PCT,
	SHADER_EFFECT_MESH,
	SHADER_EFFECT_MESH_PCT,
	SHADER_VEGETATION,       // Custom GPU-instanced vegetation (trees) with procedural wind
	SHADER_VEGETATION_WIND,  // ATH64: SpeedTree Games-wind trees (PNTW vertices, vegetation_wind_vs)
	SHADER_VEGETATION_IMPOSTOR,      // v133: far wind trees as baked-view quads (impostor_vs + mesh_vtf_ps)
	SHADER_VEGETATION_IMPOSTOR_BAKE, // v133: renders a wind tree into the impostor atlas
#ifdef ENABLE_GLASS_TOOLTIP
	SHADER_UI_GLASS,         // Frosted-glass UI panel (samples pre-UI scene copy)
#endif
	SHADER_COUNT
};

//////////////////////////////////////////////////////////////////////////
// Compute Shader Type Enumeration
//////////////////////////////////////////////////////////////////////////
// Particle colour operation (values come straight from the effect data)
enum EParticleColorOp
{
	PARTICLE_COLOROP_DISABLE = 1,
	PARTICLE_COLOROP_SELECTARG1 = 2,
	PARTICLE_COLOROP_SELECTARG2 = 3,
	PARTICLE_COLOROP_MODULATE = 4,
	PARTICLE_COLOROP_MODULATE2X = 5,
	PARTICLE_COLOROP_MODULATE4X = 6,
	PARTICLE_COLOROP_ADD = 7,
	// DX11 skill-color override (op 12): tint with selected RGB; soft coverage
	// from texture. Near-black uses alpha blend; bright/colored keep additive.
	PARTICLE_COLOROP_SKILL_OVERRIDE = 12,
	// Effect/shining color (op 13): same tint, but mask = max(lum, alpha) for
	// dark-base MSE (ridack). Do NOT use for skills (flat alpha → solid quads).
	PARTICLE_COLOROP_EFFECT_OVERRIDE = 13,
};

#ifdef ENABLE_SKILL_COLOR_SYSTEM
inline bool IsSkillColorActive(DWORD dwSkillColor)
{
	return dwSkillColor != 0 && dwSkillColor != 99999999;
}

// Near-black custom colors are invisible under additive; only they need
// SRCALPHA/INVSRCALPHA. Bright / colored / white keep the effect blend.
inline bool SkillColorNeedsAlphaBlend(DWORD dwSkillColor)
{
	if (!IsSkillColorActive(dwSkillColor))
		return false;
	const int r = (int)((dwSkillColor >> 16) & 0xFF);
	const int g = (int)((dwSkillColor >> 8) & 0xFF);
	const int b = (int)(dwSkillColor & 0xFF);
	return (r + g + b) <= 30; // matches uiskillcolor near-black snap (<=10/channel)
}
#endif

enum EComputeShader
{
	CS_PARTICLE_BILLBOARD,  // Generate particle billboard quads on GPU
	CS_SNOW_BILLBOARD,      // Generate snow billboard quads on GPU
	CS_FLYTRACE,            // Generate fly trace billboard segments on GPU
	CS_WEAPONTRACE,         // Evaluate weapon trace splines on GPU
#ifdef ENABLE_MESH_DEFORM_CS
	CS_MESH_DEFORM,         // Vestige-style Granny skinning → PNT UAV (CS_Deform)
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	CS_MESH_DEFORM_BATCHED, // N entities same mesh → one Dispatch (CS_BatchedDeform)
#endif
#endif
	CS_GRASS_CULL,          // v133: grass tuft frustum cull + blade LOD buckets (grass_cull_cs.hlsl)
	CS_HIZ_BUILD,           // v133: Hi-Z depth pyramid for occlusion culling (hiz_build_cs.hlsl)
	CS_GRASS_SCAN,          // v134: grass cull group-offset scan (grass_cull_cs.hlsl CSScan)
	CS_GRASS_COMPACT,       // v134: grass cull ordered compaction (grass_cull_cs.hlsl CSCompact)
	CS_COUNT
};

//////////////////////////////////////////////////////////////////////////
// GPU Buffer wrapper (structured/raw buffer with SRV/UAV)
//////////////////////////////////////////////////////////////////////////
struct GpuBuffer
{
	ID3D11Buffer* pBuffer{};
	ID3D11ShaderResourceView* pSRV{};
	ID3D11UnorderedAccessView* pUAV{};
	UINT elementCount{};
	UINT elementSize{};

	// [[nodiscard]] = Warns if the caller ignores the returned value
	[[nodiscard]] bool IsValid() const noexcept
	{
		return pBuffer != nullptr;
	}
};


inline constexpr int MAX_SHADER_LIGHTS = 16;

// Light types: Use ELightType enum from GrpStateEnum.h
// LIGHT_POINT = 1, LIGHT_SPOT = 2, LIGHT_DIRECTIONAL = 3

// Native DX11 light for shader constant buffers
struct DX11Light
{
	XMFLOAT4 Position;      // xyz = position, w = type (uses ELightType: 1=point, 2=spot, 3=dir)
	XMFLOAT4 Direction;     // xyz = direction, w = enabled (0 or 1)
	XMFLOAT4 Color;         // rgb = diffuse color, a = intensity
	XMFLOAT4 Attenuation;   // x = constant, y = linear, z = quadratic, w = range
};

// Native DX11 material for shader constant buffers
struct DX11Material
{
	XMFLOAT4 Diffuse;
	XMFLOAT4 Specular;
	XMFLOAT4 Emissive;
	float SpecularPower;
	float _pad[3];
};

//////////////////////////////////////////////////////////////////////////
// Constant Buffer Structures (16-byte aligned for HLSL)
//////////////////////////////////////////////////////////////////////////

// Lighting constant buffer - supports multiple lights
struct alignas(16) CBLighting
{
	DX11Light lights[MAX_SHADER_LIGHTS];
	XMFLOAT4 globalAmbient;     // rgb = ambient color, a = unused
	int numActiveLights;
	int lightEnd;               // highest enabled light index + 1 (PS loop bound)
	int _pad[2];
};

// Per-frame constants - updated once per frame
struct alignas(16) CBPerFrame
{
	XMMATRIX matView;
	XMMATRIX matProjection;
	XMFLOAT4 vCameraPos;      // xyz = camera position, w = viewport width
	XMFLOAT4 vFogParams;      // x = fogStart, y = fogEnd, z = viewport height, w = fogEnabled
	XMFLOAT4 vFogColor;       // rgb = fog color, a = unused
	XMFLOAT4 vTime;           // x = total time, y = delta time, z = cloud layer2 speed mult, w = unused
	XMFLOAT4 vSunDirection;   // xyz = normalized sun direction, w = sun intensity

	// CSM shadow parameters
	XMFLOAT4 vShadowParams;      // x=opacity 0-120, y=clip Z (>1) OR -surfaceZ (underwater shadow kill), z=texel, w=specular 0..2
	XMFLOAT4 vCascadeSplits;     // x,y,z,w = view-space depth thresholds for cascades 0-3
	XMMATRIX matShadowBig;       // Cascade 3 (far) — kept for backward compat naming in HLSL
	XMMATRIX matShadowLocal;     // Cascade 0 (near)
	XMMATRIX matShadowMid;       // Cascade 1
	XMMATRIX matShadowFar;       // Cascade 2
	XMMATRIX matPuddleReflect;   // terrain puddle planar mirror VP (appended — older PS ignore)
};

// Per-object constants - updated per draw call
struct alignas(16) CBPerObject
{
	XMMATRIX matWorld;
	XMMATRIX matWorldViewProj;
	XMMATRIX matTexture0;      // Texture transform matrix 0 (terrain color)
	XMMATRIX matTexture1;      // Texture transform matrix 1 (terrain splat/alpha)
	XMFLOAT4 vDiffuseColor;    // Material/vertex color multiplier (from SetDiffuseColor)
	XMFLOAT4 vSkyTint;         // sky gradient tint (SHADER_SKY)
	XMFLOAT4 vMaterialParams;  // x = alphaRef, y = alphaTestEnabled, z = specularPower, w = twoTextureBlend
	XMFLOAT4 vEmissiveColor;   // Material emissive color
	XMFLOAT4 vSpecularColor;   // Material specular color
	XMFLOAT4 vPBRParams;       // mesh: xy=specular scroll, z=spec scale, w=spec power; terrain: normals/light/spec
	XMFLOAT4 vRenderFlags;     // x = character shadow depth pass, y = mesh texture alpha enable, w = outline mask
	XMFLOAT4 vParticleColor;   // per-draw particle colour (SHADER_PARTICLE)
	XMFLOAT4 vParticleParams;  // x = EParticleColorOp, y = water wave / grass wind, z = contrast, w = tint
};

// SpeedTree constants - wind matrices and tree data
inline constexpr int SPEEDTREE_NUM_WIND_MATRICES = 4;
inline constexpr int SPEEDTREE_MAX_LEAF_TABLES = 48;

struct alignas(16) CBSpeedTree
{
	XMMATRIX matWindMatrices[SPEEDTREE_NUM_WIND_MATRICES];  // Wind rotation matrices (register 54-69)
	XMFLOAT4 vTreePos;           // Tree position (register 52)
	XMFLOAT4 vLeafTables[SPEEDTREE_MAX_LEAF_TABLES];  // Leaf billboard tables (register 4-51)
	XMFLOAT4 vLeafLightingAdj;   // Leaf lighting adjustment (register 70)
	XMFLOAT4 vLightDir;          // Light direction (register 71)
	XMFLOAT4 vLightDiffuse;      // Light diffuse (register 72)
	XMFLOAT4 vLightAmbient;      // Light ambient (register 73)
	XMFLOAT4 vMaterialDiffuse;   // Material diffuse (register 74)
	XMFLOAT4 vMaterialAmbient;   // Material ambient (register 75)
	XMFLOAT4 vFogParams;         // Fog parameters (register 85)
	// 3x3 rows: identity = camera billboards; shadow pass = cam->light (stable canopy shadow)
	XMFLOAT4 vLeafBillboardRot[3];
	int nNumLeafTables;          // Number of active leaf tables
	int _pad[3];
};

inline constexpr int MAX_BONES = 256;

struct alignas(16) CBSkinning
{
	XMMATRIX boneMatrices[MAX_BONES];  // Bone transformation matrices
};

// Instanced skinned draw: per-instance world matrices (b8)
#ifndef SKINNED_INST_MAX
#define SKINNED_INST_MAX 256
#endif
struct alignas(16) CBInstanceWorlds
{
	XMMATRIX instanceWorlds[SKINNED_INST_MAX];
};

// Instanced skinned meta (b9): dynamic bone stride + shared-pose mode.
// forceDiffuseOnly: PS-readable — survives terrain stomping vPBRParams.w.
// paletteBase: offset into t7 mega bone buffer (1 Map/frame coalesce).
struct alignas(16) CBSkinnedInstMeta
{
	UINT bonesPerPose;
	UINT sharedSinglePose;
	UINT forceDiffuseOnly;
	UINT paletteBase;
};

// God Rays (Volumetric Light Scattering) constants
struct alignas(16) CBGodRays
{
	XMFLOAT4 vLightScreenPos;  // xy = light position in screen UV space, z = intensity, w = decay
	XMFLOAT4 vRayParams;       // x = density, y = weight, z = exposure, w = numSamples
	XMFLOAT4 vRayColor;        // rgb = light color, a = unused
};

// Bloom post-process constants
#ifdef ENABLE_BLOOM
struct alignas(16) CBBloom
{
	XMFLOAT4 vBloomParams;    // x=threshold, y=intensity, z=soft-knee fraction
	XMFLOAT4 vTexelSize;      // x=1/bloomW, y=1/bloomH
	XMFLOAT4 vBlurDirection;  // x=H component, y=V component
	XMFLOAT4 vColorGrade;     // x=brightness, y=contrast, z=saturation, w=hue(degrees)
	XMFLOAT4 vColorGrade2;    // x=vibrance, y=sharpness, zw unused
	XMFLOAT4 vAtmFog;         // x=fogStart, y=fogEnd, z=proj._33, w=proj._43
	XMFLOAT4 vAtmFogColor;    // rgb = fog color, a = 1 if atmospheric fog on
	XMFLOAT4 vGaussianWeights[10]; // center followed by symmetric pair weights
	XMFLOAT4 vGaussianParams;     // z = number of sample pairs
};
#endif

// Shader anti-aliasing (SMAA-style) constants — shared by the edge + blend passes.
struct alignas(16) CBAA
{
	XMFLOAT4 vTexelSize;   // xy = 1/width, 1/height
	XMFLOAT4 vAAParams;    // x = edge threshold, y = strength, z = max search steps
};

// Depth of Field constants — shared by all DoF passes.
struct alignas(16) CBDoF
{
	XMMATRIX matInvProjection;  // reconstruct view-space Z from depth
	XMFLOAT4 vDoFParams;        // x=focusDist, y=focusRange, z=nearScale, w=maxBlurPx
	XMFLOAT4 vDoFParams2;       // x=1/halfW, y=1/halfH, z=1/fullW, w=1/fullH
};

// ASSAO user settings. The Intel implementation owns its GPU constant buffer.
#ifdef ENABLE_SSAO
struct alignas(16) CBSSAO
{
	XMFLOAT4 vSSAOParams; // x=radius, y=horizon threshold control, z=intensity
};
#endif

// Water reflection/refraction constants

inline constexpr int SKY_GRADIENT_MAX_POINTS = 8;
struct alignas(16) CBSkyGradient
{
	XMFLOAT4 colors[SKY_GRADIENT_MAX_POINTS]; // Current blended gradient control points (RGBA)
	int      colorCount;                       // Number of active control points
	int      upperSegments;                    // Number of segments in upper half (above horizon)
	float    _pad[2];
};

// Live procedural day-sky controls (GM "Clouds Control" panel).
struct alignas(16) CBClouds
{
	XMFLOAT4 p0;         // x=size, y=coverage, z=softness, w=speed
	XMFLOAT4 p1;         // x=shadow, y=windAngle(rad), z=sunGlow, w=skyMode
	XMFLOAT4 skyTop;     // zenith colour rgb
	XMFLOAT4 skyHorizon; // horizon colour rgb
	XMFLOAT4 cloudTint;  // cloud tint rgb
	XMFLOAT4 sun;        // x=azimuth(rad), y=elevation(rad), z=tightness, w=godRaysOn
};

// Particle Compute Shader constants
struct alignas(16) CBParticleCS
{
	XMFLOAT3 camUp;       float _pad0;   // Camera up vector
	XMFLOAT3 camCross;    float _pad1;   // Camera right (cross) vector
	XMFLOAT3 camView;     float _pad2;   // Camera view (forward) vector
	XMMATRIX attachMatrix;                // Attach-to-parent matrix (64 bytes)
	UINT     particleCount;               // Number of particles in this dispatch
	UINT     facesPerParticle;            // 1, 2, or 3
	UINT     hasAttachMatrix;             // 0 or 1
	UINT     _pad3;
	XMFLOAT4 faceRotations;              // x,y,z = face rotation angles in radians
};

struct ParticleGPUInput
{
	// Must match HLSL StructuredBuffer packing (float3 cannot straddle 16 bytes).
	float posX, posY, posZ, _padPos;
	float lastPosX, lastPosY, lastPosZ, _padLast;
	float halfW, halfH;
	float scaleX, scaleY;
	float rotation;
	UINT  color;
	UINT  flags;
	float _padEnd;
};
static_assert(sizeof(ParticleGPUInput) == 64, "ParticleGPUInput must stay 64 bytes for HLSL StructuredBuffer");

struct FlyTraceSegmentInput
{
	float pos1X, pos1Y, pos1Z;  // 12 bytes - segment start
	float size1;                 // 4 bytes  - cross-section size at start
	float pos2X, pos2Y, pos2Z;  // 12 bytes - segment end
	float size2;                 // 4 bytes  - cross-section size at end
	UINT  color;                 // 4 bytes  - ARGB
	UINT  _pad[3];               // 12 bytes - pad to 48
};

// Fly Trace Compute Shader constants
struct alignas(16) CBFlyTraceCS
{
	XMFLOAT3 camEye;     float _pad0;    // 16 bytes
	XMFLOAT3 camFwd;     float _pad1;    // 16 bytes
	UINT segmentCount;   UINT _pad2[3];  // 16 bytes
};

struct WeaponTraceSplineSegment
{
	XMFLOAT3 a; float timeStart;    // 16 bytes — cubic coefficient a + segment start time
	XMFLOAT3 b; float timeEnd;      // 16 bytes — cubic coefficient b + segment end time
	XMFLOAT3 c; float _pad0;        // 16 bytes — cubic coefficient c
	XMFLOAT3 d; float _pad1;        // 16 bytes — cubic coefficient d
};  // 64 bytes total

// Weapon Trace Compute Shader constants
struct alignas(16) CBWeaponTraceCS
{
	UINT numSegments;       // Number of spline segments per spline
	UINT numSamples;        // Number of output sample points
	float lifetime;         // Trace lifetime for alpha fade
	float samplingTime;     // Time step between samples
	float firstPointTime;   // Input[0].first for alpha calculation
	float totalLength;      // Sampling range = min(lifetime, back().first)
	UINT _pad[2];           // Pad to 32 bytes (16-byte aligned)
};

#ifdef ENABLE_MESH_DEFORM_CS
// Must match mesh_deform_cs.hlsl MeshDeformInVert (48 bytes)
struct MeshDeformInVert
{
	float posX, posY, posZ;
	UINT  boneIndices;
	float nrmX, nrmY, nrmZ;
	UINT  boneWeights;
	float u, v;
	float pad0, pad1;
};
static_assert(sizeof(MeshDeformInVert) == 48, "MeshDeformInVert must be 48 bytes");

struct alignas(16) CBMeshDeformHeader
{
	UINT baseVertexIndex;
	UINT vertexCount;
	UINT _pad[2];
};

#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
struct MeshDeformEntityInfo
{
	UINT boneOffset;
	UINT dstVertexBase;
	UINT pad0;
	UINT pad1; // 16-byte stride — HLSL StructuredBuffer safe on NVIDIA
};
static_assert(sizeof(MeshDeformEntityInfo) == 16, "MeshDeformEntityInfo must be 16 bytes");

struct alignas(16) CBMeshDeformBatch
{
	UINT startVertex;
	UINT vertexCount;
	UINT entityCount;
	UINT bonesPerEntity;
};

// MeshDeformBatchEnqueue — moved to ShaderManagerMeshDeform.h
#include "ShaderManagerMeshDeform.h"
#endif
#endif

//////////////////////////////////////////////////////////////////////////
// Pending Render State
//////////////////////////////////////////////////////////////////////////
struct PendingRenderState
{
	// Blend state
	bool bAlphaBlendEnable;
	D3D11_BLEND srcBlend, destBlend;
	D3D11_BLEND_OP blendOp;
	D3D11_BLEND srcBlendAlpha, destBlendAlpha;
	D3D11_BLEND_OP blendOpAlpha;
	UINT8 colorWriteMask;

	// Rasterizer state
	D3D11_FILL_MODE fillMode;
	D3D11_CULL_MODE cullMode;
	bool bScissorEnable, bMultisampleEnable, bAntialiasedLineEnable;
	INT depthBias;
	float depthBiasClamp, slopeScaledDepthBias;
	bool bDepthClipEnable;

	// Depth stencil state
	bool bDepthEnable, bDepthWriteEnable;
	D3D11_COMPARISON_FUNC depthFunc;
	bool bStencilEnable;
	UINT8 stencilReadMask, stencilWriteMask;

	void SetDefaults();
};

//////////////////////////////////////////////////////////////////////////
// Sampler Slot State
//////////////////////////////////////////////////////////////////////////
struct SamplerSlotState
{
	DWORD minFilter, magFilter, mipFilter;
	DWORD addressU, addressV, addressW;
	DWORD borderColor;
	float mipLodBias;
	DWORD maxAnisotropy;
	bool dirty;
};


//////////////////////////////////////////////////////////////////////////
// Shader Manager Class
//////////////////////////////////////////////////////////////////////////

class CShaderManager : public CSingleton<CShaderManager>
{
public:
	CShaderManager();
	~CShaderManager();

	// Initialization
	bool Initialize(ID3D11Device* pDevice, ID3D11DeviceContext* pContext);
	void Shutdown();
	void SetDefaultState();  // Reset render states to defaults (after resize, etc.)
	bool IsInitialized() const
	{
		return m_bInitialized;
	}

	// Dynamic buffer size constants
	static const DWORD        DYNAMIC_VB_SIZE = 131072;  // 128KB for vertex data
	static const DWORD        DYNAMIC_IB_SIZE = 65536;   // 64KB for index data

	void BeginUI();           // For UI elements (screen-space)
#ifdef ENABLE_GLASS_TOOLTIP
	void BeginUIGlass(float fBlurRadius, ID3D11ShaderResourceView* pBackdropSRV);
	bool IsUIGlassDrawActive() const { return m_bUIGlassDrawActive; }
	// Bypass Draw() interface SRCALPHA stomp — frost stays ONE/ZERO.
	void DrawUIGlass(EPrimitiveTopology type, UINT startVertex, UINT primitiveCount);
	bool IsShaderGraphicsValid(EShaderType type) const
	{
		return type >= 0 && type < SHADER_COUNT && m_Shaders[type].IsGraphicsValid();
	}
#endif
	void SetUIButtonGlow(bool bEnable, float r = 1.0f, float g = 1.0f, float b = 1.0f);
	bool IsUIButtonGlowActive() const { return m_bUIButtonGlowActive; }
	void ApplyInterfaceWorldFromState();
	void SetInterfacePass(bool b) { m_bInterfacePass = b; }
	bool IsInterfacePass() const { return m_bInterfacePass; }
	// Area/map props (yurts, stalls): keep CULL_FRONT. CULL_NONE draws both
	// roof shells and they z-fight. Characters/sash stay two-sided.
	void SetWorldPropMeshMode(bool b);
	bool IsWorldPropMeshMode() const { return m_bWorldPropMeshMode; }
	void LockInterfaceViewProj();
	void ApplyLockedInterfaceViewProj();
	void InvalidateLockedInterfaceViewProj() { m_bHasInterfaceProj = false; }
	// Cleanup after RT / combat / particles — no viewport/window mode changes
	// (ForceMainBackbuffer / ResetHold broke minimize/fullscreen).
	void SanitizeGpuStateForUI();
	void RestoreAfterParticlePass();
	void SetHudDebugRtVisibleCount(int n) { m_nHudDbgRtVis = n; }
	void HudDebugNoteImage();
	void HudDebugNoteUIWindow(const char* name);
	void HudDebugNoteSetInterface();
	void HudDebugNoteDamage(bool empty, bool drew);
	void HudDebugNotePoisonWorld();
	void HudDebugFormat(char* buf, size_t bufSize);
	void HudDebugGetSnapshot(char* buf, size_t bufSize);
	void HudDebugEndFrame();
	// Advanced FLY_EXP / MSF particle → UI poison tracer (no-op; was fly_ui_poison.log)
	void FlyUiPoisonLog(const char* eventTag);
	void FlyUiPoisonNoteFlyAlive(int n);
	void FlyUiPoisonNoteBadUiDraw();
	static bool IsPure2DUIWorld(const Matrix& m);
	void UnbindPixelShaderResources();
	void RestoreShadowComparisonSampler();
	// Filtrare Texturi / aniso — BindShader must use these, not hardcoded linear.
	void SetWorldTextureFiltering(DWORD minFilter, DWORD magFilter, DWORD mipFilter, DWORD maxAnisotropy);
	void RestoreOpaqueMeshPipeline(); // public: GameLib clears sticky grass/SpeedTree SRVs
	void BeginMesh();         // For 3D models with lighting (single texture)
	void BeginMesh2Tex();     // For 3D models with lighting (two textures)
	void BeginTerrain();      // For terrain patches
	void BeginWater();        // For water surfaces
	void BeginSky();          // For skybox
	void BeginSkyProcedural(); // For the dedicated procedural day sky shader
	void BeginSkyAurora2();   // For the "Aurora 2" dedicated night-sky shader
	void BeginSkyMagma();     // Reconstructed magma sky
	void BeginSkyStarry();    // Reconstructed starry sky
	void BeginSkyCosmosRebuilt(); // Reconstructed cosmos sky
	void BeginSkyIceRebuilt();    // Reconstructed ice sky
	void BeginSkyForestRebuilt(); // Reconstructed forest sky
	void BeginSkyDungeonRebuilt();// Reconstructed dungeon sky
	void BeginSkyNightmareRebuilt();// Reconstructed nightmare sky
	void BeginSkyPrisma();        // Prisma procedural sky
	void BeginSkyClouds();        // Prisma textured cloud sheet
	void BeginParticle();     // For particle effects
	void BeginEffectParticle();
	void BeginEffectParticlePCT();
	void BeginEffectMesh();
	void BeginEffectMeshPCT();
	void BeginShadow();       // For shadow map rendering
	void BeginShadowSkinned(); // For GPU skinned shadow map rendering
	void BeginSpeedTree();    // For SpeedTree branches/fronds
	void BeginSpeedTreeLeaf(); // For SpeedTree leaves with GPU placement
	void BeginMeshNormal();   // For normal mapped meshes
	void BeginMeshSkinned();  // For GPU skinned meshes
	void BeginMeshSkinnedInst(); // Instanced GPU skinned (DrawIndexedInstanced)
	bool IsMeshSkinnedInstAvailable() const { return m_bMeshSkinnedInstAvailable; }
	// Upload worlds (b8) + bone palettes (t7) + meta (b9).
	// boneFloat4x4Count = poseCount * bonesPerPose. sharedSinglePose: all InstIDs use palette 0.
	// forceDiffuseOnly: enemy fur flat lighting (bound to PS b9 — terrain-safe).
	// Legacy path: one Map/Discard per batch. Prefer UploadSkinnedBonePalettes + BindSkinnedInstanceDraw.
	bool UploadSkinnedInstanceBatch(const Matrix* pWorlds, UINT instanceCount,
		const Matrix* pBonePalettes, UINT boneFloat4x4Count,
		UINT bonesPerPose, bool sharedSinglePose, bool forceDiffuseOnly = false);
	// Frame-coalesced VS_INST: one Map for all bone palettes, then Bind per draw with paletteBase.
	bool UploadSkinnedBonePalettes(const Matrix* pBonePalettes, UINT boneFloat4x4Count);
	bool BindSkinnedInstanceDraw(const Matrix* pWorlds, UINT instanceCount,
		UINT bonesPerPose, UINT paletteBase, bool sharedSinglePose, bool forceDiffuseOnly = false);
	UINT GetLastSkinnedInstBoneMapCount() const { return m_uLastSkinnedInstBoneMapCount; }
	void BeginGodRays();      // For volumetric light rays post-process
	void BeginMeshVTF();      // For VTF batched mesh rendering (instanced)
	void BeginShadowVTF();    // For VTF batched shadow rendering (instanced)
	void BeginSpeedTreeVTF(); // For VTF batched SpeedTree rendering (instanced)
	void BeginSpeedTreeLeafVTF(); // For VTF batched SpeedTree leaves (instanced)
	void BeginMesh2TexVTF();  // For VTF batched two-texture mesh rendering (instanced dungeon blocks)
	void BeginParticlePCT();  // For particle effects with per-vertex color (CS output)
	void BeginGrass();        // GPU instanced ground grass
#ifdef ENABLE_ENTITY_OUTLINE
	void BeginOutlineMask();
	void BeginOutlineMaskSkinned();
	void BeginOutlineBlur();
	void BeginOutlineComposite();
#endif
	void BeginVegetation();   // Custom vegetation (instanced trees + wind)
	void BeginVegetationWind(); // ATH64: SpeedTree wind trees (INPUT_LAYOUT_PNTW)
	void BeginVegetationImpostor();     // v133
	void BeginVegetationImpostorBake(); // v133
	void End();               // Unbind current shader
	// Mesh-part scope (one actor's parts: body/hair/weapon/wing/face...). Inside it
	// End() of a mesh shader is deferred and an immediate re-Begin of the SAME mesh
	// shader skips the full rebind (VS/PS/IL/samplers/CB b0-b2 are untouched in
	// between). Leaving the scope performs the deferred End().
	void BeginMeshPartScope() { ++m_iMeshPartScope; }
	void EndMeshPartScope();


	//--------------------------------------------------------------------
	// Sky Gradient - Per-pixel gradient via constant buffer
	//--------------------------------------------------------------------
	void SetSkyGradient(const float* pColors, int count, int upperSegments); // pColors = count * 4 floats (RGBA)

	//--------------------------------------------------------------------
	// GPU Skinning - Bone Matrix Upload
	//--------------------------------------------------------------------
	void SetBoneMatrices(const Matrix* pMatrices, int count);

	EShaderType GetCurrentShader() const
	{
		return m_eCurrentShader;
	}

	//--------------------------------------------------------------------
	// Multithreaded Rendering Support (Deferred Contexts)
	//--------------------------------------------------------------------
	void SyncPerFrameToContext(ID3D11DeviceContext* pDeferredCtx, ID3D11Buffer* pCBPerFrame);

	void SyncLightingToContext(ID3D11DeviceContext* pDeferredCtx, ID3D11Buffer* pCBLighting);

	void SyncAllConstantBuffers(ID3D11DeviceContext* pDeferredCtx,
		ID3D11Buffer* pCBPerFrame, ID3D11Buffer* pCBPerObject,
		ID3D11Buffer* pCBLighting, ID3D11Buffer* pCBSkinning);

	void BindShaderToContext(ID3D11DeviceContext* pDeferredCtx, EShaderType type);

	// Update per-object constant buffer on a deferred context
	void UpdatePerObjectOnContext(ID3D11DeviceContext* pDeferredCtx, ID3D11Buffer* pCBPerObject,
		const Matrix* pWorld, const XMFLOAT4* pDiffuseColor = nullptr);

	// Update skinning constant buffer on a deferred context
	void UpdateSkinningOnContext(ID3D11DeviceContext* pDeferredCtx, ID3D11Buffer* pCBSkinning,
		const Matrix* pBoneMatrices, int boneCount);

	const CBPerFrame& GetPerFrameData() const
	{
		return m_cbPerFrame;
	}
	const CBLighting& GetLightingData() const
	{
		return m_cbLighting;
	}
	const CBPerObject& GetPerObjectData() const
	{
		return m_cbPerObject;
	}

	// Get shadow SRVs for re-binding on deferred contexts
	ID3D11ShaderResourceView* GetShadowTextureBig() const
	{
		return m_dx11Cache.GetShaderResource(2);
	}
	ID3D11ShaderResourceView* GetShadowTextureLocal() const
	{
		return m_dx11Cache.GetShaderResource(3);
	}
	ID3D11ShaderResourceView* GetShadowTextureMid() const
	{
		return m_dx11Cache.GetShaderResource(4);
	}
	ID3D11ShaderResourceView* GetShadowTextureFar() const
	{
		return m_dx11Cache.GetShaderResource(5);
	}

	// Get render state copy for thread-local initialization
	const PendingRenderState& GetRenderStateCopy() const
	{
		return m_RenderState;
	}

	void CopyTransforms(Matrix* pDest, int maxCount) const {
		int count = (maxCount < (int)MAX_TRANSFORMS) ? maxCount : (int)MAX_TRANSFORMS;
		memcpy(pDest, m_Matrices, count * sizeof(Matrix));
	}

	// Copy sampler states for thread-local use
	void CopySamplerStates(SamplerSlotState* pDest, int maxSlots) const {
		int count = (maxSlots < (int)MAX_SAMPLER_SLOTS) ? maxSlots : (int)MAX_SAMPLER_SLOTS;
		memcpy(pDest, m_SamplerStates, count * sizeof(SamplerSlotState));
	}

	// Get current input layout type
	EInputLayoutType GetCurrentInputLayout() const
	{
		return m_CurrentInputLayout;
	}

	//--------------------------------------------------------------------
	// Input Layout Binding (Native DX11)
	//--------------------------------------------------------------------
	void BindForInputLayout(EInputLayoutType type);

	//--------------------------------------------------------------------
	// Per-Frame Constant Updates (call once per frame)
	//--------------------------------------------------------------------
	void SetViewProjection(const Matrix* pView, const Matrix* pProj);
	void GetProjectionMatrix(Matrix* pProj) const;
	void SetCameraPosition(const Vector3* pCameraPos);
	void SetViewportSize(float width, float height);
	void SetFog(bool bEnabled, float fStart, float fEnd, DWORD dwColor, bool bLinear = true);
	void SetLight(const Vector3* pDirection, const Color* pColor, float fIntensity);
	void SetAmbient(const Color* pColor);
	void SetTime(float fTotalTime, float fDeltaTime);
	void SetSunDirection(float x, float y, float z, float intensity = 1.0f);
	void SetLightingEnabled(bool bEnabled);

	// Shadow system (4-cascade CSM)
	void SetShadowOpacity(float fOpacity);  // 0-120 range
	float GetShadowOpacity() const;
	void SetShadowTexelSize(float fTexelSize);   // 1.0 / shadow map resolution
	void SetGlobalSpecularLightPower(float fPower); // Specular Light Intensity 0..2 -> vShadowParams.w
	// Debug: client-test/logs/specular_light_debug.txt (slider + terrain upload + visibility hints)
	void DebugLogSpecularLight(const char* szWhere, float fSpecRawExpected = -1.0f, float fSpecUploadExpected = -1.0f);
	// Debug: client-test/logs/fog-debug.txt (UI checkbox/slider + CB fog + env/map gates)
	void DebugLogFog(const char* szWhere,
		int uiFogEnv = -1, float uiFogDist = -1.0f,
		int mapFogEnv = -1, int envFogEnable = -1,
		float envNear = -1.0f, float envFar = -1.0f,
		float viewDist = -1.0f,
		int shaderOverride = -1, float overrideNear = -1.0f, float overrideFar = -1.0f);

	void SetShadowCullPlanes(const float* pafPlanes4x4);   // NULL disables culling
	bool IsInShadowCull(float x, float y, float z, float fRadius) const;
	bool IsShadowCullActive() const
	{
		return m_bShadowCullActive;
	}
	void SetReflectionClipZ(float fWaterZ);
	// Negative vShadowParams.y = water surface Z for underwater terrain shadow kill (no clip).
	void SetWaterSurfaceShadowZ(float fWaterZ);
	void SetShadowMatrices(const Matrix* pBig, const Matrix* pLocal);
	void SetShadowMidFarMatrices(const Matrix* pMid, const Matrix* pFar);
	void SetPuddleReflectMatrix(const Matrix* pVP); // terrain puddle planar sample
	void SetCascadeSplits(float s0, float s1, float s2, float s3);
	void SetShadowTextures(ID3D11ShaderResourceView* pBig, ID3D11ShaderResourceView* pLocal);
	void SetShadowMidFarTextures(ID3D11ShaderResourceView* pMid, ID3D11ShaderResourceView* pFar);

	// God Rays (Volumetric Light Scattering)
	void SetGodRaysParams(float fScreenX, float fScreenY, float fIntensity, float fDecay);
	void SetGodRaysRayParams(float fDensity, float fWeight, float fExposure, int nSamples);
	void SetGodRaysColor(float r, float g, float b);
	bool IsGodRaysEnabled() const
	{
		return m_bGodRaysEnabled;
	}
	void SetGodRaysEnabled(bool bEnabled)
	{
		m_bGodRaysEnabled = bEnabled;
	}
#ifdef ENABLE_GODRAYS
	void RenderGodRaysPass(
		ID3D11ShaderResourceView* pSceneSRV,
		ID3D11RenderTargetView* pGodRaysRTV,
		UINT w, UINT h,
		ID3D11ShaderResourceView* pDepthSRV = nullptr);
#endif

#ifdef ENABLE_BLOOM
	// Bloom Post-Process
	void SetBloomEnabled(bool bEnabled);
	bool IsBloomEnabled() const
	{
		return m_bBloomEnabled;
	}
	void SetBloomParams(float threshold, float intensity);
	void SetColorGradeParams(float brightness, float contrast, float saturation, float hue, float vibrance, float sharpness);
	bool HasColorGrade() const;
	void BeginBloomBright();
	void BeginBloomBlur();
	void BeginBloomComposite();
	void RenderBloom(
		ID3D11ShaderResourceView* pSceneSRV,
		ID3D11RenderTargetView* pBloomRTA_RTV, ID3D11ShaderResourceView* pBloomRTA_SRV,
		ID3D11RenderTargetView* pBloomRTB_RTV, ID3D11ShaderResourceView* pBloomRTB_SRV,
		UINT bloomW, UINT bloomH,
		ID3D11ShaderResourceView* pGodRaysSRV,
		ID3D11ShaderResourceView* pSSAO_SRV,
		ID3D11RenderTargetView* pOutputRTV, UINT outputW, UINT outputH,
		ID3D11ShaderResourceView* pDepthSRV = nullptr);
#endif

	// Shader anti-aliasing (SMAA-style, 2 passes). Runs on the composited LDR image.
	void SetSMAAEnabled(bool bEnabled) { m_bSMAAEnabled = bEnabled; }
	bool IsSMAAEnabled() const { return m_bSMAAEnabled; }
	void RenderSMAA(
		ID3D11ShaderResourceView* pColorSRV,
		ID3D11RenderTargetView* pEdgesRTV, ID3D11ShaderResourceView* pEdgesSRV,
		ID3D11RenderTargetView* pOutputRTV, UINT width, UINT height);

	// Depth of Field (5 passes). Runs on the composited image; needs the depth SRV.
	void SetDoFEnabled(bool b) { m_bDoFEnabled = b; }
	bool IsDoFEnabled() const { return m_bDoFEnabled; }
	void SetDoFParams(float focusDist, float focusRange, float nearScale, float maxBlur)
	{
		m_fDoFFocusDist = focusDist; m_fDoFFocusRange = focusRange;
		m_fDoFNearScale = nearScale; m_fDoFMaxBlur = maxBlur;
	}
	// Live-tune accessors (GM panel): startMul, ramp, maxBlurPx.
	float GetDoFStartMul() const { return m_fDoFFocusDist; }
	float GetDoFRamp() const { return m_fDoFFocusRange; }
	float GetDoFMaxBlur() const { return m_fDoFMaxBlur; }
	void SetDoFDebug(float v) { m_fDoFDebug = v; }
	float GetDoFDebug() const { return m_fDoFDebug; }
	void RenderDoF(
		ID3D11ShaderResourceView* pColorSRV, ID3D11ShaderResourceView* pDepthSRV,
		ID3D11RenderTargetView* pGenRTV,    ID3D11ShaderResourceView* pGenSRV,
		ID3D11RenderTargetView* pDilRTV,    ID3D11ShaderResourceView* pDilSRV,
		ID3D11RenderTargetView* pFarRTV,    ID3D11ShaderResourceView* pFarSRV,
		ID3D11RenderTargetView* pNearRTV,   ID3D11ShaderResourceView* pNearSRV,
		ID3D11RenderTargetView* pOutputRTV, UINT fullW, UINT fullH);

#ifdef ENABLE_SSAO
	// SSAO Post-Process
	void SetSSAOEnabled(bool bEnabled);
	bool IsSSAOEnabled() const
	{
		return CGraphicBase::GetSSAOEnabled();
	}
	void RenderDepthResolve(
		ID3D11ShaderResourceView* pMSAADepthSRV,
		ID3D11RenderTargetView* pResolvedRTV,
		UINT w, UINT h);
	void RenderSSAOPass(
		ID3D11ShaderResourceView* pDepthSRV,
		ID3D11RenderTargetView* pSSAO_RTV,
		UINT ssaoW, UINT ssaoH, UINT fullW, UINT fullH);
	void RenderSSAOBlur(
		ID3D11ShaderResourceView* pSSAO_SRV,
		ID3D11ShaderResourceView* pDepthSRV,
		ID3D11RenderTargetView* pBlurRTV,
		UINT w, UINT h);
#endif

	//--------------------------------------------------------------------
	// Multi-Light Support (Native DX11)
	//--------------------------------------------------------------------
	void SetLight(UINT index, const DX11Light& light);
	void GetLight(UINT index, DX11Light* pLight) const;
	void GetLight(UINT index, TLight* pLight) const;  // Conversion overload for legacy code
	bool IsLightEnabled(UINT index) const;
	void EnableLight(UINT index, bool bEnable);
	void SetGlobalAmbient(const XMFLOAT4& color);
	void SetGlobalAmbient(float r, float g, float b, float a = 1.0f);

	//--------------------------------------------------------------------
	// Per-Object Constant Updates (call before each draw)
	//--------------------------------------------------------------------
	void SetWorldMatrix(const Matrix* pWorld);
	void SetDiffuseColor(float r, float g, float b, float a);
	void SetAlphaTest(bool bEnabled, float fRef);

	// Material properties
	void SetMaterial(float fSpecularPower);
	void SetSpecularColor(float r, float g, float b);
	void SetSpecularTune(float fIntensity, float fPower);
	// Sticky mob gate — survives BeginMesh/RestoreOpaqueMeshPipeline (unlike only writing w).
	void SetMobForceDiffuseOnly(bool bForce);
	bool IsMobForceDiffuseOnly() const { return m_bMobForceDiffuseOnly; }
	// After a PC specular Apply: keep sphere intensity and clear the mob gate on b9.
	// Some GPUs keep the previous forceDiffuseOnly=1 in the meta CB (sash flat in-game).
	void LockPcMeshSpecular();
	// Sphere-map scroll UV (armor shine). Lives in vPBRParams.xy — not matTexture1.
	void SetSpecularScrollOffset(float u, float v);
	void SetSpecularPower(float power);
	void SetEmissiveColor(float r, float g, float b);
	void SetGlowLightingParams(float centerX, float centerY, float halfSize, float enable);
	void SetGlowBlobTexture(ID3D11ShaderResourceView* pSRV); // PS t8
	void SetTextureColorSwap(bool bEnabled);  // Enable R/G channel swap for BC textures in particle shader

	void SetTwoTextureBlend(bool bEnabled);
	bool IsTwoTextureBlendEnabled() const;
	void SetLightmapModulate(bool bEnabled);   // Dungeon blocks: pure tex0 * tex1 (baked lightmap)
	void SetSkyMode(int mode);                 // Sky-Modus: 0..15 (15=Damaris atmosphere)
	// Procedural day-sky live controls (GM Clouds Control)
	void SetCloudParams(float size, float coverage, float soft, float speed, float shadow, float windAngle, float sunGlow);
	void SetCloudColors(float topR, float topG, float topB, float horR, float horG, float horB, float cloudR, float cloudG, float cloudB);
	void SetCloudSun(float azimuth, float elevation, float tightness, float godRaysOn); // procedural sky sun position

	void SetParticleColorOp(BYTE byColorOp);
	void SetParticleDestBlend(DWORD destBlend);
	void SetMiniMapMaskLatch(bool bEnabled); // ParticleParams.z with MaterialParams.w for ui_ps mask
	// FLY_EXP / gathering MSE: false = draw over character/mob (no Z-test).
	void SetWorldParticleDepthTest(bool bEnable) { m_bWorldParticleDepthTest = bEnable; }
	bool GetWorldParticleDepthTest() const { return m_bWorldParticleDepthTest; }

	void SetMaterialParams(float x, float y, float z, float w);
	void SetGraphicsQuality(float quality); // 0=low, 1=medium, 2=high/ultra
	float GetGraphicsQuality() const { return m_cbPerObject.vRenderFlags.z; }
	void SetWaterVisualParams(float wave, float contrast, float tint, float reflectOpacity = -1.0f);
	// Live actor pass: mesh/mesh_vtf/mesh2tex PS skip C0 (character) shadow receive
	// (vParticleParams.w = -7 sentinel, previous value restored on end).
	void SetActorMeshPass(bool bEnabled);
	// Terrain Ultra look (DX9 TerrainBase port): normal maps + light multiply + specular
	void SetTerrainVisualParams(float normalEnable, float normalStrength, float lightMultiply, float specularEnable);
#ifdef ENABLE_SSAO
	void SetSSAOIntensity(float intensity);
	// Live-tune (GM panel): radius, bias, intensity -> vSSAOParams.xyz
	void SetSSAOParams(float radius, float bias, float intensity)
	{
		m_cbSSAO.vSSAOParams.x = radius;
		m_cbSSAO.vSSAOParams.y = bias;
		m_cbSSAO.vSSAOParams.z = intensity;
	}
	float GetSSAORadius() const { return m_cbSSAO.vSSAOParams.x; }
	float GetSSAOBias() const { return m_cbSSAO.vSSAOParams.y; }
	float GetSSAOIntensityVal() const { return m_cbSSAO.vSSAOParams.z; }
#endif
	void SetVertexShaderResource(UINT slot, ID3D11ShaderResourceView* pSRV);

	// v130: live surface-map tuning (GM panel "Surface Maps"). Constant buffer
	// b11, read by terrain_ps / mesh_vtf_ps (trees) / vegetation_vs.
	// target 0 = terrain, 1 = trees; channel 0 normal, 1 height, 2 roughness,
	// 3 metallic, 4 ao, 5 specular, 6 emissive, 7 sss, 8 opacity, 9 displacement.
	// target 2 = trees extra (F12): 0 leaf brightness, 1 leaf warmth,
	// 2 translucency, 3 leaf specular, 4 bark brightness, 5 sun, 6 sky light,
	// 7 self-shadow, 8 wind strength, 9 wind direction (x180 deg), 10 wind speed,
	// 11 leaf flutter.
	// All default to 1.0 (= the authored look). Debug view 0 = off, 1..10 =
	// show that channel's map (+1) in grayscale.
	// Static: state is process-wide, so metin2.cfg can apply it before the
	// shader manager exists (CPythonSystem::LoadConfig runs very early).
	static void SetSurfaceTune(int target, int channel, float value);
	static float GetSurfaceTune(int target, int channel);
	void SetSurfaceDebugView(int mode);
	int GetSurfaceDebugView() const;
	void BindSurfaceTune();

	// Texture transform matrices (for terrain splatting)
	void SetTextureMatrix(int slot, const Matrix* pMatrix);

	// Texture Factor (for color modulation)
	void SetSkyTint(DWORD dwColor);
	void SetParticleColor(DWORD dwColor);
	void SetMeshTextureAlphaEnabled(bool bEnabled);
	void SetCharacterShadowPass(bool bEnabled);
	// Low classic cookie: vTime.w=1 — shadow_ps writes gray; terrain samples color (not PCF).
	void SetClassicCookieShadow(bool bEnabled);
#ifdef ENABLE_ENTITY_OUTLINE
	void SetOutlineMaskPass(bool bEnabled);
#endif

	// Commit pending constant buffer updates
	void CommitChanges();


	//--------------------------------------------------------------------
	// Texture Binding
	//--------------------------------------------------------------------
	void SetShaderResource(UINT slot, ID3D11ShaderResourceView* pSRV);
	void SetShaderResourceNullable(UINT slot, ID3D11ShaderResourceView* pSRV);
	ID3D11ShaderResourceView* GetShaderResource(UINT slot) const;
	void SetDefaultTexture(UINT slot = 0);  // Explicitly bind white default texture (for UI backgrounds)
	void SetFlatNormalTexture(UINT slot = 6); // Flat normal (0.5,0.5,1) when tile has no _n.dds
	ID3D11ShaderResourceView* GetFlatNormalSRV() const { return m_pFlatNormalTextureSRV; }
	void OnFrameComplete();  // Call after each frame to track frame count
	int GetFrameCount() const
	{
		return m_iFrameCount;
	}
	ID3D11ShaderResourceView* GetDefaultTexture() const
	{
		return m_pActiveDefaultTextureSRV;
	} // Returns active (transparent during init, then white)

	//--------------------------------------------------------------------
	// Input Layout Access
	//--------------------------------------------------------------------
	ID3D11InputLayout* GetInputLayout(EShaderType type) const;

	//--------------------------------------------------------------------
	// Render State Management (from StateManager)
	//--------------------------------------------------------------------
	void SetPipelineState(EPipelineState state, DWORD value);
	DWORD GetPipelineState(EPipelineState state);

	// Stream/Buffer binding
	void SetVertexBuffer(UINT stream, ID3D11Buffer* pBuffer, UINT stride, UINT offset = 0);
	void GetVertexBuffer(UINT stream, ID3D11Buffer** pBuffer, UINT* pStride, UINT* pOffset) const;
	void SetIndexBuffer(ID3D11Buffer* pBuffer, DXGI_FORMAT format = DXGI_FORMAT_R16_UINT, UINT offset = 0);
	void GetIndexBuffer(ID3D11Buffer** pBuffer, DXGI_FORMAT* pFormat, UINT* pOffset) const;

	void SetPrimitiveTopologyIfChanged(D3D11_PRIMITIVE_TOPOLOGY topology);

	void InvalidateIACache();
	void InvalidateShaderResourceSlots(UINT first, UINT count) { m_dx11Cache.InvalidateShaderResourceSlots(first, count); }
	// After weapon traces / hit MSE / fly tails: CS UAV, SRV, IA and shader cache.
	void ResetPipelineAfter3DEffects();

	// Drawing
	void Draw(EPrimitiveTopology type, UINT startVertex, UINT primitiveCount);
	void DrawIndexed(
		EPrimitiveTopology type,
		UINT minIndex,
		UINT numVertices,
		UINT startIndex,
		UINT primitiveCount,
		INT baseVertex = 0);
	void DrawDynamic(EPrimitiveTopology type, UINT primitiveCount, const void* pVertexData, UINT stride);
	void DrawIndexedDynamic(EPrimitiveTopology type, UINT minIndex, UINT numVertices, UINT primitiveCount, const void* pIndexData, DXGI_FORMAT indexFormat, const void* pVertexData, UINT stride);
	void DrawIndexedInstanced(EPrimitiveTopology type, UINT indexCountPerInstance, UINT instanceCount, UINT startIndex = 0, INT baseVertex = 0, UINT startInstance = 0);
	// v133: GPU-driven instance count (args = D3D11 DrawIndexedInstanced args, 5 UINTs).
	void DrawIndexedInstancedIndirect(EPrimitiveTopology type, ID3D11Buffer* pArgs, UINT argsOffset);
	bool IsComputeShaderValid(EComputeShader type) const { return type >= 0 && type < CS_COUNT && m_ComputeShaders[type].IsComputeValid(); }
	bool IsShaderValid(EShaderType type) const { return type >= 0 && type < SHADER_COUNT && m_Shaders[type].IsGraphicsValid(); }
	void DrawInstanced(EPrimitiveTopology type, UINT vertexCountPerInstance, UINT instanceCount, UINT startVertex = 0, UINT startInstance = 0);
	void ResetDynamicBuffers();  // Frame start: ring offsets + PerFrame time/camera once

	//--------------------------------------------------------------------
	// Batched Rendering Support (particles, etc.)
	//--------------------------------------------------------------------
	struct MappedDynamicVB
	{
		void* pData;          // Mapped pointer (at usable region start)
		UINT  byteOffset;     // Byte offset within ring buffer
		UINT  maxBytes;       // Maximum bytes available from pData
	};

	bool MapDynamicVB(UINT requiredBytes, MappedDynamicVB& outMapped);
	void UnmapDynamicVB();
	void AdvanceDynamicVBOffset(UINT bytesUsed);
	void DrawBatchedQuads(UINT stride, UINT vbByteOffset, UINT firstQuad, UINT quadCount);

	//--------------------------------------------------------------------
	// GPU Compute Shader Support
	//--------------------------------------------------------------------
	bool CompileComputeShader(EComputeShader type, const char* szCSFile, const char* szEntryPoint = "CSMain");
	void DispatchCompute(EComputeShader type, UINT groupsX, UINT groupsY = 1, UINT groupsZ = 1);
	bool CreateStructuredBuffer(UINT elementSize, UINT elementCount, bool bCpuWrite, GpuBuffer& outBuffer);
	bool CreateStructuredBufferWithData(UINT elementSize, UINT elementCount, const void* pInitData, GpuBuffer& outBuffer);
	bool CreateRawVertexUAVBuffer(UINT byteWidth, GpuBuffer& outBuffer);
	void ReleaseGpuBuffer(GpuBuffer& buffer);
	void CSSetSRV(UINT slot, ID3D11ShaderResourceView* pSRV);
	void CSSetUAV(UINT slot, ID3D11UnorderedAccessView* pUAV);
	void CSSetCB(UINT slot, ID3D11Buffer* pCB);
	void CSUnbindResources();
	ID3D11Device* GetDevice() const
	{
		return m_pDevice;
	}

#ifdef ENABLE_MESH_DEFORM_CS
	bool IsMeshDeformCSAvailable() const { return m_bMeshDeformCSAvailable; }
	// Bones must already be in m_cbSkinning via SetBoneMatrices().
	bool DispatchMeshDeformCS(ID3D11ShaderResourceView* pInputSRV, ID3D11UnorderedAccessView* pOutputUAV, UINT vertexCount);

	struct MeshDeformCSStats
	{
		UINT singleDispatches;
		UINT singleEntities;
		UINT singleVerts;
		UINT batchEnqueued;
		UINT batchDispatches;
		UINT batchGroups;
		UINT batchEntities;
		UINT batchVerts;
		UINT maxEntitiesPerDispatch;
		UINT skippedCleanPalette;   // enqueue skipped: !BonePaletteDirty && hasValid
		UINT cpuSubmitUs;        // QPC ticks spent in FlushMeshDeformBatch (Map/Dispatch/Copy)
	};
	const MeshDeformCSStats& GetMeshDeformCSStats() const { return m_meshDeformCSStats; }
	void ResetMeshDeformCSStats() { memset(&m_meshDeformCSStats, 0, sizeof(m_meshDeformCSStats)); }
	void NoteMeshDeformSkippedCleanPalette();

#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	bool IsMeshDeformCSBatchedAvailable() const { return m_bMeshDeformCSBatchedAvailable; }
	void BeginMeshDeformBatchFrame();
	bool EnqueueMeshDeformBatch(const MeshDeformBatchEnqueue& item);
	void FlushMeshDeformBatch();
	UINT GetMeshDeformBatchFrameGen() const { return m_uMeshDeformBatchFrameGen; }
#endif
#endif

	//--------------------------------------------------------------------
	// Particle Compute Shader Billboard System
	//--------------------------------------------------------------------
	static const UINT MAX_CS_PARTICLES = 4096;     // Max particles per dispatch
	static const UINT MAX_CS_QUADS = MAX_CS_PARTICLES * 3;  // Max quads (3FACE worst case)

	bool InitParticleCSResources();
	// pOutUAV / pVB+vbOffset: v102 particle batch prepass (whole-frame output buffer).
	// nullptr = old shared m_particleCSOutput (all other callers unchanged).
	bool DispatchParticleBillboardCS(const ParticleGPUInput* pParticles, UINT count,
		UINT facesPerParticle, const float fRotations[3], const Matrix* pAttachMatrix,
		ID3D11UnorderedAccessView* pOutUAV = nullptr);
	void DrawParticleCSOutput(UINT quadCount, bool effectParticle = false,
		ID3D11Buffer* pVB = nullptr, UINT vbOffset = 0);
	bool IsComputeParticlesAvailable() const
	{
		return m_bComputeParticlesAvailable;
	}

	// Particle + effect-mesh batch key/stats types — extracted to ShaderManagerParticleBatch.h.
	// Included inside the class body so CShaderManager::ParticleBatchKey et al. stay unchanged.
#include "ShaderManagerParticleBatch.h"

	void ResetParticleBatcher();
	bool IsParticleBatchingActive() const
	{
		return m_bParticleBatchingActive;
	}
	void SetParticleBatchingActive(bool b)
	{
		m_bParticleBatchingActive = b;
	}
	void AddParticleToBatch(const ParticleBatchKey& key, const ParticleGPUInput& input);
	// One hash lookup per (PSI, texture frame) instead of per particle.
	std::vector<ParticleGPUInput>& GetParticleBatchBucket(const ParticleBatchKey& key)
	{
		return m_particleBatches[key];
	}
	void NoteParticlesBatched(UINT n)
	{
		m_particleBatchStats.particlesBatched += n;
	}
	void FlushParticleBatches();

	// EffectMeshBatchKey / EffectMeshBatchKeyHash — defined in ShaderManagerParticleBatch.h (included above)

	void ResetEffectMeshBatcher();
	void AddEffectMeshToBatch(const EffectMeshBatchKey& key, const TPDTVertex* pVerts, UINT vertCount);
	void FlushEffectMeshBatches();

	// ParticleBatchStats — defined in ShaderManagerParticleBatch.h (included above)

	void StatsNoteMeshElem()
	{
		m_particleBatchStats.meshElemsDrawn++;
	}
	size_t GetParticleBatchKeyCount() const { return m_particleBatches.size(); }
	size_t GetEffectMeshBatchKeyCount() const { return m_effectMeshBatches.size(); }
	const ParticleBatchStats& GetParticleBatchStats() const
	{
		return m_particleBatchStats;
	}
	void ResetParticleBatchStats()
	{
		memset(&m_particleBatchStats, 0, sizeof(m_particleBatchStats));
	}
	void StatsNotePSIContribution()
	{
		m_particleBatchStats.psisContributed++;
	}
	void StatsNoteParticlesBatched(UINT n)
	{
		m_particleBatchStats.particlesBatched += n;
	}

	UINT GetGlobalDrawCount() const
	{
		return m_globalDrawCount;
	}
	void ResetGlobalDrawCount()
	{
		m_globalDrawCount = 0;
	}
	void IncrementGlobalDrawCount(UINT primitiveCount = 0);

	static void ResetSubsystemDrawCount()
	{
		t_subsystemDrawCount = 0;
	}
	static UINT GetSubsystemDrawCount()
	{
		return t_subsystemDrawCount;
	}

	void SnapshotPhase0_AfterShadow()
	{
		m_drawPhase0 = m_globalDrawCount;
	}
	void SnapshotPhase1_AfterWorkers()
	{
		m_drawPhase1 = m_globalDrawCount;
	}
	void SnapshotPhase2_AfterWater()
	{
		m_drawPhase2 = m_globalDrawCount;
	}
	UINT GetPhaseDraws_Shadow()  const
	{
		return m_drawPhase0;
	}
	UINT GetPhaseDraws_Workers() const
	{
		return m_drawPhase1 >= m_drawPhase0 ? m_drawPhase1 - m_drawPhase0 : 0;
	}
	UINT GetPhaseDraws_Water()   const
	{
		return m_drawPhase2 >= m_drawPhase1 ? m_drawPhase2 - m_drawPhase1 : 0;
	}
	UINT GetPhaseDraws_AfterWater() const
	{
		return m_globalDrawCount >= m_drawPhase2 ? m_globalDrawCount - m_drawPhase2 : 0;
	}

	UINT terrainJobDraws = 0;
	UINT characterJobDraws = 0;
	UINT effectJobDraws = 0;
	void StoreTerrainJobDraws(UINT n)
	{
		terrainJobDraws = n;
	}
	void StoreCharacterJobDraws(UINT n)
	{
		characterJobDraws = n;
	}
	void StoreEffectJobDraws(UINT n)
	{
		effectJobDraws = n;
	}

	double cpuMs_Frame = 0.0;
	double cpuMs_Deform = 0.0;
	double cpuMs_Shadow = 0.0;
	double cpuMs_WorkerWait = 0.0;

	double cpuMs_Sky = 0.0;   // RenderSky .. RenderCloud
	double cpuMs_Terrain = 0.0;   // m_pyBackground.Render()
	double cpuMs_Char = 0.0;   // m_kChrMgr.Render()  (main pass only)
	double cpuMs_Water = 0.0;   // refraction copy + reflection pass + RenderWater
	double cpuMs_Effects = 0.0;   // RenderEffect + m_kEftMgr.Render()
	double cpuMs_Misc = 0.0;   // items, flying, PC blocker, lens flare, state resets

	//--------------------------------------------------------------------
	// Fly Trace Compute Shader Billboard System
	//--------------------------------------------------------------------
	static const UINT MAX_FLYTRACE_SEGMENTS = 1024;  // Max segments per dispatch

	bool InitFlyTraceCSResources();
	bool DispatchFlyTraceCS(const FlyTraceSegmentInput* pSegments, UINT count);
	void DrawFlyTraceCSOutput(UINT segmentCount);
	bool IsFlyTraceCSAvailable() const
	{
		return m_bFlyTraceCSAvailable;
	}

	//--------------------------------------------------------------------
	// Weapon Trace Compute Shader Spline System
	//--------------------------------------------------------------------
	static const UINT MAX_WEAPONTRACE_SEGMENTS = 300;  // Max spline segments per spline
	static const UINT MAX_WEAPONTRACE_SAMPLES = 1024;  // Max output samples

	bool InitWeaponTraceCSResources();
	bool DispatchWeaponTraceCS(const WeaponTraceSplineSegment* pSegments, UINT numSegments, const CBWeaponTraceCS& params);
	void DrawWeaponTraceCSOutput(UINT numSamples);
	bool IsWeaponTraceCSAvailable() const
	{
		return m_bWeaponTraceCSAvailable;
	}

	// Transform management
	void SetMatrix(EMatrixSlot state, const Matrix* pMatrix);
	void GetMatrix(EMatrixSlot state, Matrix* pMatrix);

	// Input layout by type
	void SetInputLayout(EInputLayoutType type);
	void SetInputLayout(ID3D11InputLayout* pLayout);  // Direct binding overload

	// Sampler state management
	void SetSamplerState(UINT slot, ESamplerState state, DWORD value);
	DWORD GetSamplerState(UINT slot, ESamplerState state) const;

	bool GetLightingEnabled() const
	{
		return m_bLightingEnabled;
	}

	// Fog state
	void SetFogEnabled(bool bEnabled);
	bool GetFogEnabled() const
	{
		return m_bFogEnabled;
	}
	float GetFogStart() const { return m_cbPerFrame.vFogParams.x; }
	float GetFogEnd() const { return m_cbPerFrame.vFogParams.y; }
	const XMFLOAT4& GetFogColorVec() const { return m_cbPerFrame.vFogColor; }
	// Post-process atmospheric fog owns the film — clear w so trees/meshes don't double-tint.
	void SetPerMaterialFogEnabled(bool bEnabled)
	{
		if (!bEnabled)
			m_cbPerFrame.vFogParams.w = 0.0f;
		else if (m_bFogEnabled)
			m_cbPerFrame.vFogParams.w = 1.0f;
		m_bPerFrameDirty = true;
	}
	void SetFogColor(DWORD dwColor);
	void SetFogParams(float fStart, float fEnd, DWORD dwColor);
	// Volumetric-fog dials, stored in spare CBPerFrame fields so no layout change is needed:
	//   vFogParams.x = start distance (world units)   vFogColor.a = density multiplier (0..4)
	// The dial VALUES live here, not only in the CB: MapManager calls SetFogParams()/SetFogColor()
	// every frame from the env data, which was overwriting both CB fields and made the sliders
	// look dead. ReapplyVolFogDials() restores them after any such write.
	void  SetVolFogDensity(float d)
	{
		m_volFogDensity = (d < 0.0f) ? 0.0f : (d > 4.0f ? 4.0f : d);
		ReapplyVolFogDials();
	}
	void  SetVolFogStart(float v)
	{
		m_volFogStart = (v < 0.0f) ? 0.0f : v;
		ReapplyVolFogDials();
	}
	float GetVolFogDensity() const
	{
		return m_volFogDensity;
	}
	float GetVolFogStart() const
	{
		return m_volFogStart;
	}
	void  ReapplyVolFogDials()
	{
		// Density is NOT a screen film — keep alpha unused for fog blend.
		m_cbPerFrame.vFogColor.w = 1.0f;
		float start = m_cbPerFrame.vFogParams.x;
		float endV = m_cbPerFrame.vFogParams.y;
		// Dial is world distance (thousands). Ignore tiny leftovers (0..4 density-era values).
		// Do NOT push start past a stale huge dial (that hid haze and painted near meshes when cam=0).
		if (m_volFogStart >= 1000.0f && m_volFogStart > start && m_volFogStart < endV)
			start = m_volFogStart;
		if (m_cbPerFrame.vFogParams.w > 0.5f)
		{
			if (endV < start)
			{
				float tmp = start;
				start = endV;
				endV = tmp;
			}
			if (start < 8000.0f)
				start = 8000.0f;
			if (endV < start + 4000.0f)
				endV = start + 8000.0f;
			m_cbPerFrame.vFogParams.x = start;
			m_cbPerFrame.vFogParams.y = endV;
		}
		m_bPerFrameDirty = true;
	}
	float m_volFogDensity = 1.0f;
	float m_volFogStart   = 0.0f;

	// Texture factor — must read thread-local on workers (setter writes thread-local)
	DWORD GetSkyTint() const
	{
		return m_dwSkyTint;
	}
	DWORD GetParticleColor() const
	{
		return m_dwParticleColor;
	}

	// Best filtering helper
	void SetBestFiltering(UINT slot);

	// Alpha test state — must read thread-local on workers (setter writes thread-local)
	void SetAlphaTestEnabled(bool bEnabled);
	bool GetAlphaTestEnabled() const {
		return m_bAlphaTestEnabled;
	}
	void SetAlphaTestRefByte(DWORD dwRef);
	DWORD GetAlphaTestRef() const {
		return m_dwAlphaTestRef;
	}

	// Legacy material API (TMaterial)
	void SetMaterial(const TMaterial* pMaterial);
	void GetMaterial(TMaterial* pMaterial) const;

	// Legacy light API (TLight)
	void SetLight(UINT index, const TLight* pLight);
	void LightEnable(UINT index, BOOL bEnable);

	void SetSpeedTreeWindMatrix(int nIndex, const float* pMatrix16);
	void SetSpeedTreeTreePosition(const float* pPos4);
	void SetSpeedTreeLeafTables(int nFirstEntry, const float* pTables, UINT uiEntryCount);
	void SetSpeedTreeLeafBillboardRotation(const float* pRowMajor3x3); // 9 floats; null = identity
	void SetSpeedTreeLeafLightingAdjustment(const float* pAdj4);
	void SetSpeedTreeLight(const float* pLight12);
	void SetSpeedTreeMaterial(const float* pMaterial8);
	void SetSpeedTreeFogParams(const float* pFog4);
	void SetSpeedTreeCompoundMatrix(const float* pMatrix16);

	// Commit all pending state changes
	void CommitRenderState();
	ID3D11DeviceContext* GetActiveContext() const
	{
		return m_pContext;
	}
	// v133: the view / projection the shaders use (MATRIX_VIEW, MATRIX_PROJECTION).
	const Matrix& GetTransformMatrix(int index) const { return m_Matrices[index]; }
	// v133 Hi-Z occlusion: farthest-depth pyramid of the previous frame.
	// CaptureHiZViewProj: call while the main camera is bound (after the world
	// background). BuildHiZ: after the world pass, with the scene depth SRV.
	void CaptureHiZViewProj();
	void BuildHiZ(ID3D11ShaderResourceView* pDepthSRV);
	void ReleaseHiZ();
	// GPU users (grass cull). viewProj row-major (v * M); info = P11, P22, depth width, depth height.
	// False: no usable pyramid this frame (camera jumped / turned) -> do not occlusion-cull.
	bool GetHiZForGpu(ID3D11ShaderResourceView** ppSRV, float viewProj[16], float eye[3], float info[4], UINT& mips) const;
	// CPU users (trees): sphere completely behind the depth of a recent frame.
	bool IsSphereOccludedCPU(float x, float y, float z, float radius) const;
	// v133 general occlusion for buildings, terrain patches, actors, effects, items:
	// hidden in two tests in a row (per key, e.g. the object pointer). With
	// requireMainPass only between CaptureHiZViewProj and BuildHiZ, i.e. never in
	// water reflection, render-target previews or shadow passes.
	bool IsOccludedCached(const void* key, float x, float y, float z, float radius, bool requireMainPass = true);
	void SetOcclusionPassActive(bool b) { m_bOcclusionPass = b; }
	bool IsOcclusionPassActive() const { return m_bOcclusionPass; }
	// Names / text above occluded characters and items (F12, saved in metin2.cfg). Off = classic.
	static void SetOcclusionTextTails(bool b) { ms_bOcclusionTextTails = b; }
	static bool IsOcclusionTextTails() { return ms_bOcclusionTextTails; }
	// v133: camera position as the shaders see it (vCameraPos.xyz).
	void GetShaderCameraPosition(float out[3]) const { out[0] = m_cbPerFrame.vCameraPos.x; out[1] = m_cbPerFrame.vCameraPos.y; out[2] = m_cbPerFrame.vCameraPos.z; }
private:
	// Shader compilation with caching
	bool CompileAllShaders();
	bool CompileShader(EShaderType type, const char* szVSFile, const char* szPSFile, bool* pOutFromCache = nullptr);

	// Shader cache helpers
	static UINT ComputeShaderHash(const void* pVSData, size_t vsSize, const void* pPSData, size_t psSize);
	bool LoadShaderFromCache(EShaderType type, UINT hash, ID3DBlob** ppVSBlob, ID3DBlob** ppPSBlob);
	bool SaveShaderToCache(EShaderType type, UINT hash, ID3DBlob* pVSBlob, ID3DBlob* pPSBlob);
	static const char* GetShaderCachePath();

	// Resource creation
	bool CreateConstantBuffers();
	bool CreateDefaultTexture();
	bool CreateSamplerStates();

	// Internal binding
	void BindShader(EShaderType type);
	void RestoreSpeedTreePipeline(bool bLeaves);

private:

	ID3D11Device* m_pDevice;
	ID3D11DeviceContext* m_pContext;
	bool                    m_bInitialized;
	int                     m_iFrameCount;  // Frame counter for startup - use transparent texture for first few frames

	// Shader resources per type
	EShaderType   m_eCurrentShader;
	int           m_iMeshPartScope = 0;
	EShaderType   m_eMeshPartEnded = SHADER_NONE;

	// Constant buffers
	CD3D11ConstantBuffer<CBPerFrame> m_pCBPerFrame;
	CD3D11ConstantBuffer<CBPerObject> m_pCBPerObject;
	// Ring of PerObject CBs — single Map(WRITE_DISCARD) on one buffer stalls when GPU
	// still reads last frame's draws (~1500/frame in-game). Skinning already pools.
	static const UINT         PEROBJECT_CB_POOL_SIZE = 128;
	CD3D11ConstantBuffer<CBPerObject> m_pPerObjectCBPool[PEROBJECT_CB_POOL_SIZE]{};
	UINT                      m_dwPerObjectPoolIndex;
	CD3D11ConstantBuffer<CBLighting> m_pCBLighting;
	CD3D11ConstantBuffer<CBSpeedTree> m_pCBSpeedTree;
	CD3D11ConstantBuffer<CBSkinning> m_pCBSkinning;
	CD3D11ConstantBuffer<CBInstanceWorlds> m_pCBInstanceWorlds;
	CBInstanceWorlds m_cbInstanceWorlds{};
	CD3D11ConstantBuffer<CBSkinnedInstMeta> m_pCBSkinnedInstMeta;
	CBSkinnedInstMeta m_cbSkinnedInstMeta{};
	// ATH64 v99: b9 meta is only ever written through UploadSkinnedInstMeta(). The
	// buffer's GPU contents therefore always equal m_cbSkinnedInstMetaGpu, so an
	// identical upload (hundreds per frame from LockPcMeshSpecular / packs) is skipped.
	CBSkinnedInstMeta m_cbSkinnedInstMetaGpu{};
	bool m_bSkinnedInstMetaGpuValid = false;
	bool UploadSkinnedInstMeta()
	{
		if (!m_pContext || !m_pCBSkinnedInstMeta.Get())
			return false;
		if (m_bSkinnedInstMetaGpuValid
			&& memcmp(&m_cbSkinnedInstMetaGpu, &m_cbSkinnedInstMeta, sizeof(CBSkinnedInstMeta)) == 0)
			return true;
		if (!m_pCBSkinnedInstMeta.Update(m_pContext, m_cbSkinnedInstMeta))
		{
			m_bSkinnedInstMetaGpuValid = false;
			return false;
		}
		m_cbSkinnedInstMetaGpu = m_cbSkinnedInstMeta;
		m_bSkinnedInstMetaGpuValid = true;
		return true;
	}
	bool m_bMeshSkinnedInstAvailable;
	GpuBuffer m_skinnedInstBonePalettes;
	UINT m_uSkinnedInstBoneCapacity;
	UINT m_uLastSkinnedInstBoneMapCount;
	CD3D11ConstantBuffer<CBGodRays> m_pCBGodRays;
	CD3D11ConstantBuffer<CBSkyGradient> m_pCBSkyGradient;
	CD3D11ConstantBuffer<CBClouds> m_pCBClouds;
	CBClouds m_cbClouds{};

	CBPerFrame    m_cbPerFrame{};
	bool          m_bOcclusionPass = false;   // v133 inside the main camera pass
	static bool   ms_bOcclusionTextTails;     // v133
	CBPerObject   m_cbPerObject{};
	CBLighting    m_cbLighting{};
	CBSpeedTree   m_cbSpeedTree{};
	CBSkinning    m_cbSkinning{};
	CBGodRays     m_cbGodRays{};

	CBSkyGradient m_cbSkyGradient{};
	bool          m_bSkyGradientDirty;
	bool          m_bPerFrameDirty;

	float         m_fWaterSurfaceShadowZ; // remembered Z for underwater terrain shadow kill
	float         m_afShadowCullPlane[4][4];   // 4 SIDE planes of the cascade being rendered
	bool          m_bShadowCullActive;
	bool          m_bPerObjectDirty;
	bool          m_bMobForceDiffuseOnly; // enemies/fur — keep vPBRParams.w < 0 across BeginMesh*
	bool          m_bUIButtonGlowActive;  // keep vEmissiveColor.x across BeginUI mid glow-pass
#ifdef ENABLE_GLASS_TOOLTIP
	bool          m_bUIGlassDrawActive;   // keep SHADER_UI_GLASS across PDT/Draw for one panel
#endif
	bool          m_bLightingDirty;
	bool          m_bSpeedTreeDirty;
	bool          m_bSkinningDirty;
	int           m_iActiveBoneCount;
	bool          m_bGodRaysDirty;
	bool          m_bGodRaysEnabled;
#ifdef ENABLE_BLOOM
	CD3D11ConstantBuffer<CBBloom> m_pCBBloom;
	CBBloom       m_cbBloom{};
	bool          m_bBloomEnabled;
#endif
	// Shader anti-aliasing (SMAA-style) — always compiled; gated at runtime.
	CD3D11ConstantBuffer<CBAA> m_pCBAA;
	CBAA          m_cbAA{};
	bool          m_bSMAAEnabled = false;
	// Depth of Field — always compiled; gated at runtime.
	CD3D11ConstantBuffer<CBDoF> m_pCBDoF;
	CBDoF         m_cbDoF{};
	bool          m_bDoFEnabled = false;
	float         m_fDoFFocusDist = 2.60f;   // blur-start multiplier (× auto focus distance)
	float         m_fDoFFocusRange = 2.80f;  // gradient distance (relative)
	float         m_fDoFNearScale = 0.0f;    // near/foreground blur disabled
	float         m_fDoFMaxBlur = 5.50f;
	float         m_fDoFDebug = 0.0f;        // 0=off, 1=show CoC mask, 2=show normalized depth
#ifdef ENABLE_SSAO
	class ASSAO_Effect* m_pASSAO;
	// v70: ASSAO compiles ~20 HLSL shaders (D3DCompile O3) — ~300ms of every startup.
	// Built on a worker thread (ID3D11Device is free-threaded); published here when done.
	std::atomic<class ASSAO_Effect*> m_pASSAOAsync{ nullptr };
	std::atomic<bool> m_bASSAOPending{ false };
	std::thread   m_assaoThread;
	CBSSAO        m_cbSSAO{};
#endif


	// Default resources
	ID3D11Texture2D* m_pDefaultTexture;        // White texture for UI solid color rendering
	ID3D11ShaderResourceView* m_pDefaultTextureSRV;
	ID3D11Texture2D* m_pFlatNormalTexture;     // Flat normal map fallback (0.5,0.5,1)
	ID3D11ShaderResourceView* m_pFlatNormalTextureSRV;
	ID3D11Texture2D* m_pTransparentTexture;    // Transparent texture for null fallback
	ID3D11ShaderResourceView* m_pTransparentTextureSRV;
	ID3D11ShaderResourceView* m_pActiveDefaultTextureSRV;  // Active pointer that switches between transparent/white
	ID3D11ShaderResourceView* m_pBoundVSSRVs[8];
	ID3D11SamplerState* m_pSamplerLinear;
	ID3D11SamplerState* m_pSamplerPoint;
	ID3D11SamplerState* m_pSamplerClamp;
	ID3D11SamplerState* m_pSamplerShadowCmp;   // hardware PCF comparison sampler (s2)
	// From state cache (do not Release) — rebuilt by SetWorldTextureFiltering.
	ID3D11SamplerState* m_pSamplerWorld;
	ID3D11SamplerState* m_pSamplerWorldClamp;
	DWORD m_worldMinFilter;
	DWORD m_worldMagFilter;
	DWORD m_worldMipFilter;
	DWORD m_worldMaxAniso;

	//--------------------------------------------------------------------
	// Render State Management (moved from StateManager)
	//--------------------------------------------------------------------
	CStateObjectCache* m_pStateCache;

	PendingRenderState        m_RenderState;

	// Currently bound native DX11 state/bindings
	CDX11Cache m_dx11Cache;

	// Dirty flags
	bool                      m_bBlendStateDirty;
	bool                      m_bRasterizerStateDirty;
	bool                      m_bDepthStencilStateDirty;


	// Transform matrices
	static const DWORD MAX_TRANSFORMS = 300;
	Matrix                    m_Matrices[MAX_TRANSFORMS]{};
	// View*Projection cache for SetWorldMatrix (1 multiply per object instead of 2).
	// Invalidated by SetViewProjection and state restore.
	XMFLOAT4X4                m_matViewProjCache{};
	bool                      m_bViewProjCacheDirty = true;


	ID3D11Buffer* m_pDynamicVertexBuffer;
	ID3D11Buffer* m_pDynamicIndexBuffer;
	DWORD                     m_dwDynamicVBOffset;       // Current write position
	DWORD                     m_dwDynamicIBOffset;       // Current write position

	static const UINT         SKINNING_CB_POOL_SIZE = 256;
	CD3D11ConstantBuffer<CBSkinning> m_pSkinningCBPool[SKINNING_CB_POOL_SIZE]{};
	UINT                      m_dwSkinningPoolIndex;

	// Cross-PSI particle batcher storage
	bool                      m_bParticleBatchingActive;
	bool                      m_bInterfacePass;
	bool                      m_bWorldPropMeshMode;
	bool                      m_bWorldParticleDepthTest;
	bool                      m_bHasInterfaceProj;
	int                       m_nHudDbgRtVis;
	Matrix                    m_matInterfaceProj;
	std::unordered_map<ParticleBatchKey, std::vector<ParticleGPUInput>, ParticleBatchKeyHash> m_particleBatches;
	std::unordered_map<EffectMeshBatchKey, std::vector<TPDTVertex>, EffectMeshBatchKeyHash> m_effectMeshBatches;
	ParticleBatchStats        m_particleBatchStats;
	UINT                      m_globalDrawCount;
	static thread_local UINT  t_subsystemDrawCount;
	UINT                      m_drawPhase0 = 0;
	UINT                      m_drawPhase1 = 0;
	UINT                      m_drawPhase2 = 0;

	CD3D11Shader m_Shaders[SHADER_COUNT];
	CD3D11Shader m_ComputeShaders[CS_COUNT];

	// Particle CS resources
	GpuBuffer                 m_particleCSInput;      // Structured buffer (CPU write, SRV)
	GpuBuffer                 m_particleCSOutput;     // Raw VB+UAV buffer
	CD3D11ConstantBuffer<CBParticleCS> m_pCBParticleCS;        // Particle CS constant buffer
	ID3D11Buffer* m_pParticleCSIB;        // Index buffer for CS output quads
	CBParticleCS              m_cbParticleCS{};          // CPU-side CB data
	bool                      m_bComputeParticlesAvailable;

	// FlyTrace CS resources
	GpuBuffer                 m_flyTraceCSInput;      // Structured buffer (CPU write, SRV)
	GpuBuffer                 m_flyTraceCSOutput;     // Raw VB+UAV buffer
	CD3D11ConstantBuffer<CBFlyTraceCS> m_pCBFlyTraceCS;        // FlyTrace CS constant buffer
	ID3D11Buffer* m_pFlyTraceCSIB;        // Index buffer for CS output segments
	CBFlyTraceCS              m_cbFlyTraceCS{};          // CPU-side CB data
	bool                      m_bFlyTraceCSAvailable;

	// WeaponTrace CS resources
	GpuBuffer                 m_weaponTraceCSInput;   // Structured buffer (short+long segments, CPU write, SRV)
	GpuBuffer                 m_weaponTraceCSOutput;  // Raw VB+UAV buffer (triangle strip vertices)
	CD3D11ConstantBuffer<CBWeaponTraceCS> m_pCBWeaponTraceCS;     // WeaponTrace CS constant buffer
	CBWeaponTraceCS           m_cbWeaponTraceCS{};       // CPU-side CB data
	bool                      m_bWeaponTraceCSAvailable;

#ifdef ENABLE_MESH_DEFORM_CS
	CD3D11ConstantBuffer<CBMeshDeformHeader> m_pCBMeshDeformHeader;
	CBMeshDeformHeader        m_cbMeshDeformHeader{};
	bool                      m_bMeshDeformCSAvailable;
	MeshDeformCSStats         m_meshDeformCSStats{};
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	CD3D11ConstantBuffer<CBMeshDeformBatch> m_pCBMeshDeformBatch;
	CBMeshDeformBatch         m_cbMeshDeformBatch{};
	bool                      m_bMeshDeformCSBatchedAvailable;
	GpuBuffer                 m_meshDeformBatchBones;
	GpuBuffer                 m_meshDeformBatchEntities;
	GpuBuffer                 m_meshDeformBatchOutput[2]; // ping-pong: skip-deform can keep prev frame
	UINT                      m_uMeshDeformBatchBonesCapacity;
	UINT                      m_uMeshDeformBatchEntitiesCapacity;
	UINT                      m_uMeshDeformBatchOutputBytes[2];
	UINT                      m_uMeshDeformBatchFrameGen;
	UINT                      m_uMeshDeformBatchWriteIndex;
	struct MeshDeformBatchItemInternal
	{
		void* pModelKey;
		ID3D11ShaderResourceView* pInputSRV;
		UINT vertexCount;
		UINT boneCount;
		UINT boneStagingOffset;
		ID3D11Buffer* pPrivateOutputBuf;
		ID3D11UnorderedAccessView* pPrivateOutputUAV;
		ID3D11Buffer** ppOutBuffer;
		UINT* pOutByteOffset;
		UINT* pOutGeneration;
		bool* pOutHasValid;
		bool* pBonePaletteDirty;
	};
	std::vector<MeshDeformBatchItemInternal> m_meshDeformBatchQueue;
	std::vector<XMMATRIX> m_meshDeformBatchBoneStaging;
	std::vector<XMMATRIX> m_meshDeformBatchBoneOrdered;     // reuse across flushes
	std::vector<UINT> m_meshDeformBatchBoneOffsets;         // per-entity offset in packed palette
	std::vector<MeshDeformEntityInfo> m_meshDeformBatchEntitiesScratch;
#endif
#endif

	// Input layout
	EInputLayoutType          m_CurrentInputLayout;

	// Lighting/Fog/AlphaTest state
	bool                      m_bLightingEnabled;
	bool                      m_bFogEnabled;
	bool                      m_bAlphaTestEnabled;
	DWORD                     m_dwAlphaTestRef;

	// Saved material for Save/Restore pattern
	TMaterial                 m_CurrentMaterial{};

	// Sampler state storage
	static const DWORD MAX_SAMPLER_SLOTS = 8;
	static const DWORD STATEMANAGER_MAX_STAGES = 8;  // Max texture stages
	SamplerSlotState        m_SamplerStates[MAX_SAMPLER_SLOTS]{};


	// Texture factor color
	bool                      m_bTwoTextureBlend;
	DWORD                     m_dwSkyTint;
	DWORD                     m_dwParticleColor;

	// Internal state update methods
	void UpdateBlendState();
	void UpdateRasterizerState();
	void UpdateDepthStencilState();
	bool CreateDynamicBuffers();

	public:
	struct SShaderStateSnapshot
	{
		PendingRenderState renderState{};

		SamplerSlotState samplers[MAX_SAMPLER_SLOTS]{};

		Matrix matrices[MAX_TRANSFORMS]{};

		ID3D11ShaderResourceView* textures[STATEMANAGER_MAX_STAGES]{};

		TMaterial material{};

		EInputLayoutType inputLayout{ INPUT_LAYOUT_PDT };
		EShaderType shaderType{ SHADER_NONE };

		bool lightingEnabled{};
		bool fogEnabled{};
		bool alphaTestEnabled{};
		bool twoTextureBlend{};

		DWORD alphaTestRef{};
		DWORD skyTint{};
		DWORD particleColor{};

		CBPerFrame perFrame{};
		CBPerObject perObject{};
		CBLighting lighting{};

#if HAS_SOURCE_LOCATION
		const char* pushFile = nullptr;
		const char* pushFunction = nullptr;
		uint_least32_t pushLine = 0;
#endif
	};

#if HAS_SOURCE_LOCATION
	void PushState(const std::source_location& loc = std::source_location::current());
	void PopState(const std::source_location& loc = std::source_location::current());
	void ValidateStateStack(const std::source_location& loc = std::source_location::current());
#else
	void PushState();
	void PopState();
	void ValidateStateStack();
#endif

	std::vector<SShaderStateSnapshot> m_stateStack;

};

#define SHADERMANAGER CShaderManager::Instance()

struct CShaderMeshPartScope
{
	CShaderMeshPartScope() { SHADERMANAGER.BeginMeshPartScope(); }
	~CShaderMeshPartScope() { SHADERMANAGER.EndMeshPartScope(); }
	CShaderMeshPartScope(const CShaderMeshPartScope&) = delete;
	CShaderMeshPartScope& operator=(const CShaderMeshPartScope&) = delete;
};
