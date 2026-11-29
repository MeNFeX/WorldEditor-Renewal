#include "StdAfx.h"
#include "ShaderManager.h"
#include "../EterBase/GraphicsPerfLog.h"
#include "ASSAO.h"
#include "StateManager.h"
#include "Camera.h"
#include "Dx11PassProfiler.h"
#include "../eterBase/Debug.h"
#include "../eterBase/StartupClientLog.h"
#include "../eterBase/ClientPath.h"
#include "../eterPack/EterPackManager.h"
#include "../eterBase/ClientDebugFiles.h"
#include <vector>
#include <algorithm>
#include <unordered_map>

thread_local UINT CShaderManager::t_subsystemDrawCount = 0;

void CShaderManager::IncrementGlobalDrawCount(UINT primitiveCount)
{
	++m_globalDrawCount;
	++t_subsystemDrawCount;
#if defined(ENABLE_DEBUG_OVERLAY) || defined(ENABLE_RENDER_PROFILE)
	STATEMANAGER.RecordDrawStats(primitiveCount);
#endif
	if (CDx11PassProfiler::Instance().IsEnabled())
		CDx11PassProfiler::Instance().RecordDraw(primitiveCount, "SHM");
}

// Name VS/PS objects after their HLSL file so render_draw_cost.txt (and PIX/RenderDoc)
// can say which shader a draw used. Zero runtime cost outside the capture frame.
static void ShaderManager_NameShaderObjects(const CD3D11Shader& sh, const char* szVSFile, const char* szPSFile)
{
	CDx11PassProfiler::SetDebugName(sh.GetVertexShader(), szVSFile);
	CDx11PassProfiler::SetDebugName(sh.GetPixelShader(), szPSFile);
}

static bool LoadRawHLSLFile(const char* szPackPath, CMappedFile& mapped, LPCVOID* ppData, std::vector<char>& disk)
{
	disk.clear();
	*ppData = nullptr;
	if (!szPackPath || !szPackPath[0])
		return false;

	const char* szFile = szPackPath;
	for (const char* p = szPackPath; *p; ++p)
	{
		if (*p == '/' || *p == '\\')
			szFile = p + 1;
	}

	// Loose files next to the exe win over the pack for these shaders only.
	// Dungeon instancing needs the lightmap branch; character light is tuned here
	// so the back of the body is not left black. Skinned-inst VS must also win —
	// a stale pack copy kept the row_major→float4x4 world transpose (tree explode).
	// Terrain/mesh receive: pack often still has exclusive C0 lerp that wipes Mid
	// tree/building shadows inside the player rectangle — always prefer disk.
	if (strcmp(szFile, "building_surface.hlsli") == 0 ||
		strcmp(szFile, "mesh2tex_vtf_ps.hlsl") == 0 ||
		strcmp(szFile, "mesh2tex_ps.hlsl") == 0 ||
		strcmp(szFile, "mesh_ps.hlsl") == 0 ||
		strcmp(szFile, "mesh_vtf_ps.hlsl") == 0 ||
		strcmp(szFile, "terrain_ps.hlsl") == 0 ||
		strcmp(szFile, "grass_ps.hlsl") == 0 ||
		strcmp(szFile, "grass_vs.hlsl") == 0 ||
		strcmp(szFile, "speedtree_leaf_ps.hlsl") == 0 ||
		strcmp(szFile, "speedtree_leaf_vs.hlsl") == 0 ||
		strcmp(szFile, "speedtree_leaf_vtf_vs.hlsl") == 0 ||
		strcmp(szFile, "speedtree_vs.hlsl") == 0 ||
		strcmp(szFile, "speedtree_vtf_vs.hlsl") == 0 ||
		strcmp(szFile, "speedtree_ps.hlsl") == 0 ||
		strcmp(szFile, "speedtree_vtf_ps.hlsl") == 0 ||
		strcmp(szFile, "mesh_skinned_ps.hlsl") == 0 ||
		strcmp(szFile, "mesh_skinned_inst_vs.hlsl") == 0 ||
		strcmp(szFile, "shadow_skinned_inst_vs.hlsl") == 0 ||
		strcmp(szFile, "ui_glass_ps.hlsl") == 0)
	{
		char exePath[MAX_PATH] = { 0 };
		GetModuleFileNameA(nullptr, exePath, MAX_PATH);
		if (char* slash = strrchr(exePath, '\\'))
			*slash = '\0';
		char diskPath[MAX_PATH] = { 0 };
		sprintf_s(diskPath, "%s\\shaders\\%s", exePath, szFile);
		FILE* fp = nullptr;
		if (fopen_s(&fp, diskPath, "rb") == 0 && fp)
		{
			fseek(fp, 0, SEEK_END);
			long sz = ftell(fp);
			fseek(fp, 0, SEEK_SET);
			if (sz > 0)
			{
				disk.resize((size_t)sz);
				fread(&disk[0], 1, (size_t)sz, fp);
				fclose(fp);
				*ppData = &disk[0];
				return true;
			}
			fclose(fp);
		}
	}

	// Production: pack first (fast boot / CSO cache). Disk walk only when debugging.
	if (CEterPackManager::Instance().Get(mapped, szPackPath, ppData) && *ppData && mapped.Size())
		return true;

#if AMERIA_DEBUG_FILES()
	// Dev: optional FoxFS SOURCE on disk when pack miss (repo tree next to client).
	char exePath[MAX_PATH] = { 0 };
	GetModuleFileNameA(nullptr, exePath, MAX_PATH);
	if (char* slash = strrchr(exePath, '\\'))
		*slash = '\0';

	static const char* const s_diskShaderDirs[] = {
		"srcs\\client\\GameShaders\\DX11",
		"tools\\FoxFSArchiver\\source\\root\\shaders",
	};

	char probe[MAX_PATH] = { 0 };
	strncpy_s(probe, exePath, _TRUNCATE);
	for (int up = 0; up < 8; ++up)
	{
		for (int d = 0; d < (int)(sizeof(s_diskShaderDirs) / sizeof(s_diskShaderDirs[0])); ++d)
		{
			char diskPath[MAX_PATH] = { 0 };
			sprintf_s(diskPath, "%s\\%s\\%s", probe, s_diskShaderDirs[d], szFile);
			FILE* fp = nullptr;
			if (fopen_s(&fp, diskPath, "rb") == 0 && fp)
			{
				fseek(fp, 0, SEEK_END);
				long sz = ftell(fp);
				fseek(fp, 0, SEEK_SET);
				if (sz > 0)
				{
					disk.resize((size_t)sz);
					fread(&disk[0], 1, (size_t)sz, fp);
					fclose(fp);
					*ppData = &disk[0];
					return true;
				}
				fclose(fp);
			}
		}
		char* slash = strrchr(probe, '\\');
		if (!slash)
			break;
		*slash = '\0';
	}
#endif

	return false;
}

// Expand the shared building material before hashing and compiling packed shaders.
static bool LoadHLSLFile(const char* path, CMappedFile& mapped, LPCVOID* data, std::vector<char>& storage)
{
	if (!LoadRawHLSLFile(path, mapped, data, storage))
		return false;
	if (!strstr(path, "mesh") || !strstr(path, "_ps.hlsl"))
		return true;
	const char* src = static_cast<const char*>(*data);
	const size_t size = storage.empty() ? mapped.Size() : storage.size();
	static const char marker[] = "#include \"building_surface.hlsli\"";
	const char* end = src + size;
	const char* at = std::search(src, end, marker, marker + sizeof(marker)-1);
	if (at == end)
		return true;
	CMappedFile header;
	std::vector<char> disk;
	LPCVOID content = nullptr;
	if (!LoadRawHLSLFile("shaders/building_surface.hlsli", header, &content, disk))
		return false;
	const char* inc = static_cast<const char*>(content);
	std::vector<char> joined(src, at);
	joined.insert(joined.end(), inc, inc + (disk.empty() ? header.Size() : disk.size()));
	joined.insert(joined.end(), at + sizeof(marker)-1, end);
	storage.swap(joined);
	*data = storage.data();
	return true;
}

// v85: true when the loaded UI shaders support the multi-texture HUD batch
// (ui_vs.hlsl + ui_ps.hlsl both contain "UI_MULTITEX_V1"). Read by
// GrpImageInstance.cpp; an old shader pack keeps the per-texture path.
bool g_bUiMultiTexShader = false;

static bool ShaderSourceHasMarker(LPCVOID pData, size_t bytes, const char* szMarker)
{
	if (!pData || !szMarker)
		return false;
	const size_t len = strlen(szMarker);
	if (len == 0 || bytes < len)
		return false;
	const char* p = static_cast<const char*>(pData);
	const char* const pEnd = p + (bytes - len);
	for (; p <= pEnd; ++p)
	{
		if (*p == szMarker[0] && memcmp(p, szMarker, len) == 0)
			return true;
	}
	return false;
}

static bool LoadCSOBlob(const char* szPath, ID3DBlob** ppBlob)
{
	if (!szPath || !ppBlob)
		return false;
	FILE* fp = nullptr;
	if (fopen_s(&fp, szPath, "rb") != 0 || !fp)
		return false;
	fseek(fp, 0, SEEK_END);
	long sz = ftell(fp);
	fseek(fp, 0, SEEK_SET);
	if (sz <= 0)
	{
		fclose(fp);
		return false;
	}
	if (FAILED(D3DCreateBlob(sz, ppBlob)))
	{
		fclose(fp);
		return false;
	}
	fread((*ppBlob)->GetBufferPointer(), 1, (size_t)sz, fp);
	fclose(fp);
	return true;
}

CShaderManager::CShaderManager()
	: m_pDevice(nullptr)
	, m_pContext(nullptr)
	, m_bInitialized(false)
	, m_iFrameCount(0)
	, m_eCurrentShader(SHADER_NONE)
	, m_bSkyGradientDirty(false)
	, m_bPerFrameDirty(true)
	, m_fWaterSurfaceShadowZ(0.0f)
	, m_bPerObjectDirty(true)
	, m_bMobForceDiffuseOnly(false)
	, m_bUIButtonGlowActive(false)
#ifdef ENABLE_GLASS_TOOLTIP
	, m_bUIGlassDrawActive(false)
#endif
	, m_dwPerObjectPoolIndex(0)
	, m_bLightingDirty(true)
	, m_bSpeedTreeDirty(true)
	, m_bSkinningDirty(false)
	, m_iActiveBoneCount(0)
	, m_bParticleBatchingActive(false)
	, m_bInterfacePass(false)
	, m_bWorldPropMeshMode(false)
	, m_bWorldParticleDepthTest(true)
	, m_bHasInterfaceProj(false)
	, m_nHudDbgRtVis(0)
	, m_globalDrawCount(0)
	, m_bGodRaysDirty(false)
	, m_bGodRaysEnabled(false)
#ifdef ENABLE_BLOOM
	, m_bBloomEnabled(false)
#endif
#ifdef ENABLE_SSAO
	, m_pASSAO(nullptr)
#endif
	, m_pDefaultTexture(nullptr)
	, m_pDefaultTextureSRV(nullptr)
	, m_pFlatNormalTexture(nullptr)
	, m_pFlatNormalTextureSRV(nullptr)
	, m_pTransparentTexture(nullptr)
	, m_pTransparentTextureSRV(nullptr)
	, m_pActiveDefaultTextureSRV(nullptr)
	, m_pSamplerLinear(nullptr)
	, m_pSamplerPoint(nullptr)
	, m_pSamplerClamp(nullptr)
	, m_pSamplerShadowCmp(nullptr)
	, m_pSamplerWorld(nullptr)
	, m_pSamplerWorldClamp(nullptr)
	, m_worldMinFilter(FILTER_LINEAR)
	, m_worldMagFilter(FILTER_LINEAR)
	, m_worldMipFilter(FILTER_LINEAR)
	, m_worldMaxAniso(1)
	// Render state management
	, m_pStateCache(nullptr)
	, m_bBlendStateDirty(true)
	, m_bRasterizerStateDirty(true)
	, m_bDepthStencilStateDirty(true)
	, m_pDynamicVertexBuffer(nullptr)
	, m_pDynamicIndexBuffer(nullptr)
	, m_CurrentInputLayout(INPUT_LAYOUT_PDT)
	, m_bLightingEnabled(true)
	, m_bFogEnabled(false)
	, m_bAlphaTestEnabled(false)
	, m_dwAlphaTestRef(0)
	, m_bTwoTextureBlend(false)
	, m_dwSkyTint(0xFFFFFFFF)
	, m_dwParticleColor(0xFFFFFFFF)
	, m_dwDynamicVBOffset(0)
	, m_dwDynamicIBOffset(0)
	, m_dwSkinningPoolIndex(0)
	, m_pParticleCSIB(nullptr)
	, m_bComputeParticlesAvailable(false)
	, m_pFlyTraceCSIB(nullptr)
	, m_bFlyTraceCSAvailable(false)
	, m_bWeaponTraceCSAvailable(false)
#ifdef ENABLE_MESH_DEFORM_CS
	, m_bMeshDeformCSAvailable(false)
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	, m_bMeshDeformCSBatchedAvailable(false)
	, m_uMeshDeformBatchBonesCapacity(0)
	, m_uMeshDeformBatchEntitiesCapacity(0)
	, m_uMeshDeformBatchFrameGen(0)
	, m_uMeshDeformBatchWriteIndex(0)
#endif
#endif
	, m_bMeshSkinnedInstAvailable(false)
	, m_uSkinnedInstBoneCapacity(0)
	, m_uLastSkinnedInstBoneMapCount(0)
{
#if defined(ENABLE_MESH_DEFORM_CS) && defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	m_uMeshDeformBatchOutputBytes[0] = 0;
	m_uMeshDeformBatchOutputBytes[1] = 0;
#endif
	memset(m_pBoundVSSRVs, 0, sizeof(m_pBoundVSSRVs));

	// Initialize SpeedTree wind matrices to identity
	for (int i = 0; i < SPEEDTREE_NUM_WIND_MATRICES; ++i)
	{
		m_cbSpeedTree.matWindMatrices[i] = XMMatrixIdentity();
	}

	// Initialize sampler states to defaults
	for (DWORD i = 0; i < MAX_SAMPLER_SLOTS; ++i)
	{
		m_SamplerStates[i].minFilter = FILTER_LINEAR;
		m_SamplerStates[i].magFilter = FILTER_LINEAR;
		m_SamplerStates[i].mipFilter = FILTER_LINEAR;
		m_SamplerStates[i].addressU = ADDRESS_WRAP;
		m_SamplerStates[i].addressV = ADDRESS_WRAP;
		m_SamplerStates[i].addressW = ADDRESS_WRAP;
		m_SamplerStates[i].dirty = true;
	}

	// Initialize default material
	m_CurrentMaterial.Diffuse = Color(1.0f, 1.0f, 1.0f, 1.0f);
	m_CurrentMaterial.Specular = Color(1.0f, 1.0f, 1.0f, 1.0f);
	m_CurrentMaterial.Emissive = Color(0.0f, 0.0f, 0.0f, 0.0f);
	m_CurrentMaterial.Ambient = Color(0.2f, 0.2f, 0.2f, 1.0f);
	m_CurrentMaterial.Power = 32.0f;

	m_RenderState.SetDefaults();

	// Initialize matrices to identity
	for (DWORD i = 0; i < MAX_TRANSFORMS; ++i)
	{
		MatrixIdentity(&m_Matrices[i]);
	}

	m_cbLighting.globalAmbient = XMFLOAT4(0.3f, 0.3f, 0.3f, 1.0f);  // Moderate ambient
	m_cbLighting.numActiveLights = 1;
	m_cbLighting.lightEnd = 1;

	m_cbLighting.lights[0].Position = XMFLOAT4(0.0f, 0.0f, 0.0f, (float)LIGHT_DIRECTIONAL);
	m_cbLighting.lights[0].Direction = XMFLOAT4(-0.5f, -0.5f, -0.707f, 1.0f);  // w=1 enabled, matches default sun direction
	m_cbLighting.lights[0].Color = XMFLOAT4(0.8f, 0.8f, 0.8f, 1.0f);  // Soft white directional
	m_cbLighting.lights[0].Attenuation = XMFLOAT4(1.0f, 0.0f, 0.0f, 10000.0f);

	// Defaults
	m_cbPerFrame.matView = XMMatrixIdentity();
	m_cbPerFrame.matProjection = XMMatrixIdentity();
	m_cbPerFrame.vCameraPos = XMFLOAT4(0.0f, 0.0f, 0.0f, 1024.0f);  // w = viewport width
	m_cbPerFrame.vFogParams = XMFLOAT4(25000.0f, 40000.0f, 768.0f, 0.0f);  // distant defaults, fog OFF
	m_cbPerFrame.vFogColor = XMFLOAT4(0.5f, 0.5f, 0.5f, 1.0f);
	m_cbPerFrame.vTime = XMFLOAT4(0.0f, 0.0f, 0.5f, 0.0f);  // z = cloud layer2 speed multiplier
	m_cbPerFrame.vSunDirection = XMFLOAT4(-0.5f, -0.5f, -0.707f, 1.0f);  // Default sun direction behind/above camera, w = intensity
	m_cbPerFrame.matPuddleReflect = XMMatrixIdentity();
	// Note: Lighting data is now in CBLighting (m_cbLighting)

	m_cbPerObject.matWorld = XMMatrixIdentity();
	m_cbPerObject.matWorldViewProj = XMMatrixIdentity();
	m_cbPerObject.matTexture0 = XMMatrixIdentity();
	m_cbPerObject.matTexture1 = XMMatrixIdentity();
	m_cbPerObject.vDiffuseColor = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
	m_cbPerObject.vSkyTint = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
	m_cbPerObject.vParticleColor = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
	m_cbPerObject.vParticleParams = XMFLOAT4((float)PARTICLE_COLOROP_MODULATE, 0.0f, 0.0f, 0.0f);
	m_cbPerObject.vSpecularColor = XMFLOAT4(0.0f, 0.0f, 0.0f, 32.0f);  // RGB = color, A = power
	m_cbPerObject.vEmissiveColor = XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);
	m_cbPerObject.vMaterialParams = XMFLOAT4(0.0f, 0.0f, 32.0f, 0.0f);
	m_cbPerObject.vPBRParams = XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);  // roughness=0 means auto-derive, metallic=0
}

CShaderManager::~CShaderManager()
{
	Shutdown();
}

bool CShaderManager::Initialize(ID3D11Device* pDevice, ID3D11DeviceContext* pContext)
{
	STARTUP_LOG_SCOPE("ShaderManager::Initialize");

	if (m_bInitialized)
		return true;

	if (!pDevice || !pContext)
		return false;

	m_pDevice = pDevice;
	m_pContext = pContext;
	m_dx11Cache.Initialize(pContext);


	if (!CompileAllShaders())
	{
		TraceError("CShaderManager: Failed to compile shaders");
		Shutdown();
		return false;
	}

	if (!CreateConstantBuffers())
	{
		TraceError("CShaderManager: Failed to create constant buffers");
		Shutdown();
		return false;
	}

	if (!CreateDefaultTexture())
	{
		TraceError("CShaderManager: Failed to create default texture");
		Shutdown();
		return false;
	}

	if (!CreateSamplerStates())
	{
		TraceError("CShaderManager: Failed to create sampler states");
		Shutdown();
		return false;
	}

#ifdef ENABLE_SSAO
	{
		// v70: read source on the main thread (pack access), compile/create on a worker.
		CMappedFile assaoMapped;
		LPCVOID assaoSource = nullptr;
		std::vector<char> assaoDisk;
		if (LoadHLSLFile("shaders/assao.hlsl", assaoMapped, &assaoSource, assaoDisk) && assaoSource)
		{
			const size_t assaoSourceSize = !assaoDisk.empty() ? assaoDisk.size() : assaoMapped.Size();
			std::vector<char> src((const char*)assaoSource, (const char*)assaoSource + assaoSourceSize);
			ID3D11Device* pDev = m_pDevice;
			pDev->AddRef();
			m_bASSAOPending.store(true);
			m_assaoThread = std::thread([this, pDev, src = std::move(src)]()
			{
				const DWORD t0 = GetTickCount();
				ASSAO_CreateDescDX11 assaoDesc(pDev, src.data(), src.size());
				ASSAO_Effect* p = ASSAO_Effect::CreateInstance(&assaoDesc);
				pDev->Release();
				m_pASSAOAsync.store(p);
				m_bASSAOPending.store(false);
				if (!p)
					TraceError("CShaderManager: ASSAO initialization failed; check shaders/assao.hlsl");
				else
					TraceError("[ASSAO] Initialization OK (worker thread, %ums)", GetTickCount() - t0);
			});
		}
		else
		{
			TraceError("CShaderManager: ASSAO initialization failed; check shaders/assao.hlsl");
		}
	}
#endif


	// Create state object cache
	m_pStateCache = new CStateObjectCache(pDevice);
	if (!m_pStateCache)
	{
		TraceError("CShaderManager: Failed to create state object cache");
		Shutdown();
		return false;
	}

	// Default world filter = trilinear; options UI overrides via SetWorldTextureFiltering.
	SetWorldTextureFiltering(FILTER_LINEAR, FILTER_LINEAR, FILTER_LINEAR, 1);

	// Create dynamic buffers for DrawDynamic
	if (!CreateDynamicBuffers())
	{
		TraceError("CShaderManager: Failed to create dynamic buffers");
		Shutdown();
		return false;
	}

	// Fly/weapon CS stay off (historically DEVICE_HUNG under heavy combat FX).
	// Particle billboard CS is safe for cross-PSI batching (UAV unbound before draw).
	m_bFlyTraceCSAvailable = false;
	m_bWeaponTraceCSAvailable = false;
	if (!InitParticleCSResources())
	{
		m_bComputeParticlesAvailable = false;
		Tracef("CShaderManager: Particle CS unavailable — CPU mesh-batch fallback\n");
	}

	m_bInitialized = true;
#if AMERIA_DEBUG_FILES()
	TraceError("HUDDBG-v28 20260910-2220 skill RT visibility sync + RenderModel sanitize");
#endif

#ifdef ENABLE_BLOOM
	// Identity color grade (zero-init would crush contrast/sat to 0)
	m_cbBloom.vColorGrade = XMFLOAT4(0.0f, 1.0f, 1.0f, 0.0f);
	m_cbBloom.vColorGrade2 = XMFLOAT4(1.0f, 0.0f, 0.0f, 0.0f);
	m_cbBloom.vAtmFog = XMFLOAT4(0.0f, 1.0f, 0.0f, 1.0f);
	m_cbBloom.vAtmFogColor = XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);
#endif

	D3D11_VIEWPORT viewport = {};
	UINT numViewports = 1;
	pContext->RSGetViewports(&numViewports, &viewport);
	if (viewport.Width > 0 && viewport.Height > 0)
	{
		SetViewportSize(viewport.Width, viewport.Height);
	}
	else
	{
		SetViewportSize(1024.0f, 768.0f);
	}

	SetSkyTint(0xFFFFFFFF);
	SetParticleColor(0xFFFFFFFF);

	m_bShadowCullActive = false;
	memset(m_afShadowCullPlane, 0, sizeof(m_afShadowCullPlane));

	// Upload initial constant buffer data with default values
	m_bPerFrameDirty = true;
	m_bPerObjectDirty = true;
	CommitChanges();

	for (UINT i = 0; i < STATEMANAGER_MAX_STAGES; ++i)
	{
		SetShaderResource(i, NULL);  // Will use transparent fallback
	}

	Tracef("CShaderManager: Initialized (DX11 native)\n");
	return true;
}

void CShaderManager::Shutdown()
{
	ReleaseHiZ();
	for (auto& shader : m_Shaders)
		shader.Reset();

	for (auto& shader : m_ComputeShaders)
		shader.Reset();

#ifdef ENABLE_SSAO
	if (m_assaoThread.joinable()) m_assaoThread.join();
	if (!m_pASSAO) m_pASSAO = m_pASSAOAsync.exchange(nullptr);
	if (m_pASSAO) { ASSAO_Effect::DestroyInstance(m_pASSAO); m_pASSAO = nullptr; }
#endif

	if (m_pDefaultTextureSRV) { m_pDefaultTextureSRV->Release(); m_pDefaultTextureSRV = nullptr; }
	if (m_pDefaultTexture) { m_pDefaultTexture->Release(); m_pDefaultTexture = nullptr; }
	if (m_pFlatNormalTextureSRV) { m_pFlatNormalTextureSRV->Release(); m_pFlatNormalTextureSRV = nullptr; }
	if (m_pFlatNormalTexture) { m_pFlatNormalTexture->Release(); m_pFlatNormalTexture = nullptr; }
	if (m_pTransparentTextureSRV) { m_pTransparentTextureSRV->Release(); m_pTransparentTextureSRV = nullptr; }
	if (m_pTransparentTexture) { m_pTransparentTexture->Release(); m_pTransparentTexture = nullptr; }
	if (m_pSamplerLinear) { m_pSamplerLinear->Release(); m_pSamplerLinear = nullptr; }
	if (m_pSamplerPoint) { m_pSamplerPoint->Release(); m_pSamplerPoint = nullptr; }
	if (m_pSamplerClamp) { m_pSamplerClamp->Release(); m_pSamplerClamp = nullptr; }
	if (m_pSamplerShadowCmp) { m_pSamplerShadowCmp->Release(); m_pSamplerShadowCmp = nullptr; }
	// World samplers are owned by the state cache — only clear pointers.
	m_pSamplerWorld = nullptr;
	m_pSamplerWorldClamp = nullptr;

	// Clean up particle CS resources
	ReleaseGpuBuffer(m_particleCSInput);
	ReleaseGpuBuffer(m_particleCSOutput);
#if defined(ATH64_PARTICLE_CS_PREPASS) && ATH64_PARTICLE_CS_PREPASS
	{
		extern void ParticleCSPrepass_Release(); // ShaderManager.cpp (FlushParticleBatches)
		ParticleCSPrepass_Release();
	}
#endif
	m_bComputeParticlesAvailable = false;

	// Clean up fly trace CS resources
	ReleaseGpuBuffer(m_flyTraceCSInput);
	ReleaseGpuBuffer(m_flyTraceCSOutput);
	if (m_pFlyTraceCSIB) { m_pFlyTraceCSIB->Release(); m_pFlyTraceCSIB = nullptr; }
	m_bFlyTraceCSAvailable = false;

	// Clean up weapon trace CS resources
	ReleaseGpuBuffer(m_weaponTraceCSInput);
	ReleaseGpuBuffer(m_weaponTraceCSOutput);
	m_bWeaponTraceCSAvailable = false;

#if defined(ENABLE_MESH_DEFORM_CS) && defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	{
		extern void MeshDeformMegaInput_Release(); // ShaderManagerMeshDeform.cpp
		MeshDeformMegaInput_Release();
	}
	ReleaseGpuBuffer(m_meshDeformBatchBones);
	ReleaseGpuBuffer(m_meshDeformBatchEntities);
	ReleaseGpuBuffer(m_meshDeformBatchOutput[0]);
	ReleaseGpuBuffer(m_meshDeformBatchOutput[1]);
	m_uMeshDeformBatchBonesCapacity = 0;
	m_uMeshDeformBatchEntitiesCapacity = 0;
	m_uMeshDeformBatchOutputBytes[0] = 0;
	m_uMeshDeformBatchOutputBytes[1] = 0;
	m_meshDeformBatchQueue.clear();
	m_meshDeformBatchBoneStaging.clear();
	m_bMeshDeformCSBatchedAvailable = false;
#endif

	ReleaseGpuBuffer(m_skinnedInstBonePalettes);
	m_uSkinnedInstBoneCapacity = 0;
	m_bMeshSkinnedInstAvailable = false;

	// Clean up render state management resources
	if (m_pDynamicVertexBuffer) { m_pDynamicVertexBuffer->Release(); m_pDynamicVertexBuffer = nullptr; }
	if (m_pDynamicIndexBuffer) { m_pDynamicIndexBuffer->Release(); m_pDynamicIndexBuffer = nullptr; }
	if (m_pStateCache) { delete m_pStateCache; m_pStateCache = nullptr; }

	m_dx11Cache.Shutdown();
	m_pDevice = nullptr;
	m_pContext = nullptr;
	m_bInitialized = false;
	m_eCurrentShader = SHADER_NONE;
}

void CShaderManager::SetDefaultState()
{
	if (!m_bInitialized || !m_pContext)
		return;

	// Reset render state tracking
	m_RenderState.SetDefaults();

	// Mark all states as needing update
	m_bBlendStateDirty = true;
	m_bRasterizerStateDirty = true;
	m_bDepthStencilStateDirty = true;


	// Reset sampler states
	for (int i = 0; i < MAX_SAMPLER_SLOTS; ++i)
	{
		m_SamplerStates[i].dirty = true;
	}


	// Reset current shader
	m_eCurrentShader = SHADER_NONE;

	m_dx11Cache.InvalidateAll();

	// Apply default blend state (alpha blending enabled)
	CommitRenderState();
}

bool CShaderManager::CompileAllShaders()
{
	static const char* s_ShaderNames[] = {
		"UI", "Mesh", "Mesh2Tex", "Terrain", "Water", "Sky", "Particle", "Shadow",
		"ShadowSkinned", "SpeedTree", "SpeedTreeLeaf", "MeshNormal", "MeshSkinned", "GodRays",
		"MeshVTF", "ShadowVTF", "SpeedTreeVTF", "Mesh2TexVTF", "ParticlePCT",
#ifdef ENABLE_BLOOM
		"BloomBright", "BloomBlur", "BloomComposite",
#endif
#ifdef ENABLE_SSAO
		"DepthResolve",
#endif
		"Grass",
#ifdef ENABLE_ENTITY_OUTLINE
		"OutlineMask", "OutlineMaskSkinned", "OutlineBlur", "OutlineComposite",
#endif
		"SpeedTreeLeafVTF",
		"MeshSkinnedInst",
		"SkyProcedural",
		"SmaaEdge", "SmaaBlend",
		"DoFGenerate", "DoFDilateFar", "DoFBlurFar", "DoFBlurNear", "DoFApply",
		"SkyAurora2",
		"SkyMagma",
		"SkyStarry",
		"SkyCosmosRebuilt",
		"SkyIceRebuilt",
		"SkyForestRebuilt",
		"SkyDungeonRebuilt",
		"SkyNightmareRebuilt",
		"SkyPrisma",
		"SkyClouds",
		"EffectParticle",
		"EffectParticlePCT",
		"EffectMesh",
		"EffectMeshPCT",
		"Vegetation",
		"VegetationWind",
		"VegetationImpostor",
		"VegetationImpostorBake",
#ifdef ENABLE_GLASS_TOOLTIP
		"UIGlass",
#endif
	};

	// s_ShaderNames is indexed by EShaderType: one name per enum entry.
	static_assert(_countof(s_ShaderNames) == SHADER_COUNT, "s_ShaderNames must have one entry per EShaderType");

	struct ShaderFile { EShaderType type; const char* vs; const char* ps; };
	static const ShaderFile shaders[] = {
		{ SHADER_UI, "shaders/ui_vs.hlsl", "shaders/ui_ps.hlsl" },
		{ SHADER_MESH, "shaders/mesh_vs.hlsl", "shaders/mesh_ps.hlsl" },
		{ SHADER_MESH_2TEX, "shaders/mesh2tex_vs.hlsl", "shaders/mesh2tex_ps.hlsl" },
		{ SHADER_TERRAIN, "shaders/terrain_vs.hlsl", "shaders/terrain_ps.hlsl" },
		{ SHADER_WATER, "shaders/water_vs.hlsl", "shaders/water_ps.hlsl" },
		{ SHADER_SKY, "shaders/sky_vs.hlsl", "shaders/sky_ps.hlsl" },
		{ SHADER_SKY_PROCEDURAL, "shaders/sky_vs.hlsl", "shaders/sky_procedural_ps.hlsl" },
		{ SHADER_SKY_AURORA2, "shaders/sky_vs.hlsl", "shaders/sky_aurora2_ps.hlsl" },
		{ SHADER_SKY_MAGMA, "shaders/sky_vs.hlsl", "shaders/sky_magma_ps.hlsl" },
		{ SHADER_SKY_STARRY, "shaders/sky_vs.hlsl", "shaders/sky_starry_ps.hlsl" },
		{ SHADER_SKY_COSMOS_REBUILT, "shaders/sky_cosmos_vs.hlsl", "shaders/sky_cosmos_ps.hlsl" },
		{ SHADER_SKY_ICE_REBUILT, "shaders/sky_vs.hlsl", "shaders/sky_ice_ps.hlsl" },
		{ SHADER_SKY_FOREST_REBUILT, "shaders/sky_vs.hlsl", "shaders/sky_forest_ps.hlsl" },
		{ SHADER_SKY_DUNGEON_REBUILT, "shaders/sky_vs.hlsl", "shaders/sky_dungeon_ps.hlsl" },
		{ SHADER_SKY_NIGHTMARE_REBUILT, "shaders/sky_vs.hlsl", "shaders/sky_nightmare_ps.hlsl" },
		{ SHADER_SKY_PRISMA, "shaders/sky_cosmos_vs.hlsl", "shaders/sky_prisma_ps.hlsl" },
		{ SHADER_SKY_CLOUDS, "shaders/sky_vs.hlsl", "shaders/sky_clouds_ps.hlsl" },
		{ SHADER_PARTICLE, "shaders/particle_vs.hlsl", "shaders/particle_ps.hlsl" },
		{ SHADER_SHADOW, "shaders/shadow_vs.hlsl", "shaders/shadow_ps.hlsl" },
		{ SHADER_SHADOW_SKINNED, "shaders/shadow_skinned_vs.hlsl", "shaders/shadow_skinned_ps.hlsl" },
		{ SHADER_MESH_NORMAL, "shaders/mesh_normal_vs.hlsl", "shaders/mesh_normal_ps.hlsl" },
		{ SHADER_MESH_SKINNED, "shaders/mesh_skinned_vs.hlsl", "shaders/mesh_skinned_ps.hlsl" },
		{ SHADER_GODRAYS, "shaders/godrays_vs.hlsl", "shaders/godrays_ps.hlsl" },
		{ SHADER_MESH_VTF, "shaders/mesh_vtf_vs.hlsl", "shaders/mesh_vtf_ps.hlsl" },
		{ SHADER_SHADOW_VTF, "shaders/shadow_vtf_vs.hlsl", "shaders/shadow_vtf_ps.hlsl" },
		{ SHADER_MESH_2TEX_VTF, "shaders/mesh2tex_vtf_vs.hlsl", "shaders/mesh2tex_vtf_ps.hlsl" },
		{ SHADER_PARTICLE_PCT, "shaders/particle_pct_vs.hlsl", "shaders/particle_ps.hlsl" },
		{ SHADER_EFFECT_PARTICLE, "shaders/effect_particle_vs.hlsl", "shaders/effect_particle_ps.hlsl" },
		{ SHADER_EFFECT_PARTICLE_PCT, "shaders/effect_particle_pct_vs.hlsl", "shaders/effect_particle_ps.hlsl" },
		{ SHADER_EFFECT_MESH, "shaders/effect_mesh_vs.hlsl", "shaders/effect_mesh_ps.hlsl" },
		{ SHADER_EFFECT_MESH_PCT, "shaders/effect_mesh_pct_vs.hlsl", "shaders/effect_mesh_ps.hlsl" },
		{ SHADER_VEGETATION, "shaders/vegetation_vs.hlsl", "shaders/mesh_vtf_ps.hlsl" },
		{ SHADER_VEGETATION_WIND, "shaders/vegetation_wind_vs.hlsl", "shaders/mesh_vtf_ps.hlsl" },
		{ SHADER_VEGETATION_IMPOSTOR, "shaders/impostor_vs.hlsl", "shaders/mesh_vtf_ps.hlsl" },
		{ SHADER_VEGETATION_IMPOSTOR_BAKE, "shaders/impostor_bake_vs.hlsl", "shaders/impostor_bake_ps.hlsl" },
#ifdef ENABLE_GLASS_TOOLTIP
		{ SHADER_UI_GLASS, "shaders/ui_vs.hlsl", "shaders/ui_glass_ps.hlsl" },
#endif
#ifdef ENABLE_BLOOM
		{ SHADER_BLOOM_BRIGHT, "shaders/godrays_vs.hlsl", "shaders/bloom_bright_ps.hlsl" },
		{ SHADER_BLOOM_BLUR, "shaders/godrays_vs.hlsl", "shaders/bloom_blur_ps.hlsl" },
		{ SHADER_BLOOM_COMPOSITE, "shaders/godrays_vs.hlsl", "shaders/bloom_composite_ps.hlsl" },
#endif
#ifdef ENABLE_SSAO
		{ SHADER_DEPTH_RESOLVE, "shaders/godrays_vs.hlsl", "shaders/depth_resolve_ps.hlsl" },
#endif
		{ SHADER_GRASS, "shaders/grass_vs.hlsl", "shaders/grass_ps.hlsl" },
		{ SHADER_SMAA_EDGE,  "shaders/godrays_vs.hlsl", "shaders/smaa_edge_ps.hlsl" },
		{ SHADER_SMAA_BLEND, "shaders/godrays_vs.hlsl", "shaders/smaa_blend_ps.hlsl" },
		{ SHADER_DOF_GENERATE,   "shaders/godrays_vs.hlsl", "shaders/dof_generate_ps.hlsl" },
		{ SHADER_DOF_DILATE_FAR, "shaders/godrays_vs.hlsl", "shaders/dof_dilate_far_ps.hlsl" },
		{ SHADER_DOF_BLUR_FAR,   "shaders/godrays_vs.hlsl", "shaders/dof_blur_far_ps.hlsl" },
		{ SHADER_DOF_BLUR_NEAR,  "shaders/godrays_vs.hlsl", "shaders/dof_blur_near_ps.hlsl" },
		{ SHADER_DOF_APPLY,      "shaders/godrays_vs.hlsl", "shaders/dof_apply_ps.hlsl" },
#ifdef ENABLE_ENTITY_OUTLINE
		{ SHADER_OUTLINE_MASK, "shaders/shadow_vs.hlsl", "shaders/outline_mask_ps.hlsl" },
		{ SHADER_OUTLINE_MASK_SKINNED, "shaders/shadow_skinned_vs.hlsl", "shaders/outline_mask_ps.hlsl" },
		{ SHADER_OUTLINE_BLUR, "shaders/godrays_vs.hlsl", "shaders/outline_blur_ps.hlsl" },
		{ SHADER_OUTLINE_COMPOSITE, "shaders/godrays_vs.hlsl", "shaders/outline_composite_ps.hlsl" },
#endif
	};

	// v70: cache-miss prewarm. When cache/shaders is empty/stale (new HLSL, wiped
	// folder) the 53 shaders compiled one by one took ~7s. Compile all misses in
	// parallel (D3DCompile is thread-safe) and write them to the cache; the serial
	// loop below then simply loads them from cache. Cache hits cost nothing here.
	{
		struct SPrewarmJob
		{
			EShaderType type; const char* vs; const char* ps; UINT hash;
			std::vector<char> vsSrc, psSrc;
			ComPtr<ID3DBlob> vsBlob, psBlob; bool ok = false;
		};
		std::vector<SPrewarmJob> jobs;
		GetShaderCachePath(); // init static path on the main thread
		auto addJob = [&](EShaderType type, const char* vsPath, const char* psPath)
		{
			CMappedFile vsF, psF; LPCVOID pv = nullptr, pp = nullptr; std::vector<char> vd, pd;
			if (!LoadHLSLFile(vsPath, vsF, &pv, vd) || !pv) return;
			if (!LoadHLSLFile(psPath, psF, &pp, pd) || !pp) return;
			const size_t vb = vd.empty() ? vsF.Size() : vd.size();
			size_t pb = pd.empty() ? psF.Size() : pd.size();
			std::string vegetationSource;
			if (type == SHADER_VEGETATION || type == SHADER_VEGETATION_WIND || type == SHADER_VEGETATION_IMPOSTOR)
			{
				vegetationSource = "#define GR2_VEGETATION 1\n";
				vegetationSource.append(static_cast<const char*>(pp), pb);
				pp = vegetationSource.data();
				pb = vegetationSource.size();
			}
			const UINT h = ComputeShaderHash(pv, vb, pp, pb);
			char szHash[MAX_PATH];
			sprintf_s(szHash, "%s\\shader_%d.hash", GetShaderCachePath(), (int)type);
			FILE* fp = nullptr; UINT stored = 0;
			if (fopen_s(&fp, szHash, "rb") == 0 && fp) { fread(&stored, sizeof(UINT), 1, fp); fclose(fp); }
			if (stored == h)
				return; // cache hit
			SPrewarmJob j;
			j.type = type; j.vs = vsPath; j.ps = psPath; j.hash = h;
			j.vsSrc.assign((const char*)pv, (const char*)pv + vb);
			j.psSrc.assign((const char*)pp, (const char*)pp + pb);
			jobs.push_back(std::move(j));
		};
		for (const auto& s : shaders)
			addJob(s.type, s.vs, s.ps);
		addJob(SHADER_MESH_SKINNED_INST, "shaders/mesh_skinned_inst_vs.hlsl", "shaders/mesh_skinned_ps.hlsl");

		if (!jobs.empty())
		{
			const DWORD tPw = GetTickCount();
			UINT flags = D3DCOMPILE_OPTIMIZATION_LEVEL3;
#ifdef _DEBUG
			flags = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif
			std::atomic<size_t> next(0);
			auto worker = [&]()
			{
				for (;;)
				{
					const size_t i = next.fetch_add(1);
					if (i >= jobs.size()) break;
					SPrewarmJob& j = jobs[i];
					ComPtr<ID3DBlob> err;
					if (FAILED(D3DCompile(j.vsSrc.data(), j.vsSrc.size(), j.vs, nullptr, nullptr, "main", "vs_5_0", flags, 0, j.vsBlob.GetAddressOf(), err.GetAddressOf())))
						continue; // serial path below reports the error
					err.Reset();
					if (FAILED(D3DCompile(j.psSrc.data(), j.psSrc.size(), j.ps, nullptr, nullptr, "main", "ps_5_0", flags, 0, j.psBlob.GetAddressOf(), err.GetAddressOf())))
						continue;
					j.ok = true;
				}
			};
			SYSTEM_INFO si = {};
			GetSystemInfo(&si);
			size_t nThreads = si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 4;
			if (nThreads > 12) nThreads = 12;
			if (nThreads > jobs.size()) nThreads = jobs.size();
			std::vector<std::thread> th;
			for (size_t t = 1; t < nThreads; ++t)
				th.emplace_back(worker);
			worker();
			for (auto& t : th)
				t.join();
			unsigned saved = 0;
			for (auto& j : jobs)
				if (j.ok && SaveShaderToCache(j.type, j.hash, j.vsBlob.Get(), j.psBlob.Get()))
					++saved;
			STARTUP_LOG("CompileAllShaders: parallel prewarm misses=%u saved=%u threads=%u (+%ums)",
				(unsigned)jobs.size(), saved, (unsigned)nThreads, GetTickCount() - tPw);
		}
	}

	bool bSuccess = true;
	{
		STARTUP_LOG_SCOPE("CompileAllShaders");
		unsigned cacheHits = 0;
		unsigned compiles = 0;
		for (const auto& s : shaders)
		{
			const DWORD t0 = GetTickCount();
			bool fromCache = false;
			if (!CompileShader(s.type, s.vs, s.ps, &fromCache))
			{
				TraceError("CompileAllShaders: Failed to load/compile %s shader", s_ShaderNames[s.type]);
				STARTUP_LOG("CompileShader FAIL %s (+%ums)", s_ShaderNames[s.type], GetTickCount() - t0);
				bSuccess = false;
			}
			else
			{
				const DWORD dt = GetTickCount() - t0;
				if (fromCache)
				{
					++cacheHits;
					STARTUP_LOG("CompileShader CACHE %s (+%ums)", s_ShaderNames[s.type], dt);
				}
				else
				{
					++compiles;
					STARTUP_LOG("CompileShader COMPILE %s (+%ums)", s_ShaderNames[s.type], dt);
				}
			}
		}
		STARTUP_LOG("CompileAllShaders summary cacheHits=%u compiles=%u", cacheHits, compiles);
	}

	if (!CompileComputeShader(CS_PARTICLE_BILLBOARD, "shaders/particle_billboard_cs.hlsl", "CSMain"))
		Tracef("CompileAllShaders: Particle billboard CS not available, using CPU fallback\n");
	if (!CompileComputeShader(CS_FLYTRACE, "shaders/flytrace_cs.hlsl", "CSMain"))
		Tracef("CompileAllShaders: FlyTrace CS not available, using CPU fallback\n");
	if (!CompileComputeShader(CS_WEAPONTRACE, "shaders/weapontrace_cs.hlsl", "CSMain"))
		Tracef("CompileAllShaders: WeaponTrace CS not available, using CPU fallback\n");
	if (!CompileComputeShader(CS_GRASS_CULL, "shaders/grass_cull_cs.hlsl", "CSMain"))
		Tracef("CompileAllShaders: grass cull CS not available, grass draws every tuft\n");
	if (!CompileComputeShader(CS_HIZ_BUILD, "shaders/hiz_build_cs.hlsl", "CSMain"))
		Tracef("CompileAllShaders: Hi-Z CS not available, no occlusion culling\n");
	if (!CompileComputeShader(CS_GRASS_SCAN, "shaders/grass_cull_cs.hlsl", "CSScan")
		|| !CompileComputeShader(CS_GRASS_COMPACT, "shaders/grass_cull_cs.hlsl", "CSCompact"))
		TraceError("CompileAllShaders: grass cull scan/compact CS not available, grass draws every tuft");
#ifdef ENABLE_MESH_DEFORM_CS
	m_bMeshDeformCSAvailable = false;
	if (CompileComputeShader(CS_MESH_DEFORM, "shaders/mesh_deform_cs.hlsl", "CSMain"))
	{
		m_bMeshDeformCSAvailable = true;
		Tracef("CompileAllShaders: mesh_deform_cs ENABLED\n");
	}
	else
		Tracef("CompileAllShaders: mesh_deform_cs not available, using VS skinning\n");
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	m_bMeshDeformCSBatchedAvailable = false;
	if (m_bMeshDeformCSAvailable &&
		CompileComputeShader(CS_MESH_DEFORM_BATCHED, "shaders/mesh_deform_batched_cs.hlsl", "CSMain"))
	{
		m_bMeshDeformCSBatchedAvailable = true;
		Tracef("CompileAllShaders: mesh_deform_batched_cs ENABLED\n");
		// Modest CPU reserve only — large GPU prewarm made Flush Map() thrash every frame.
		m_meshDeformBatchQueue.reserve(128);
		m_meshDeformBatchBoneStaging.reserve(128 * 256);
		m_meshDeformBatchBoneOrdered.reserve(128 * 256);
	}
	else
		Tracef("CompileAllShaders: mesh_deform_batched_cs not available, single CS only\n");
#endif
#endif
	m_bMeshSkinnedInstAvailable = false;
	if (CompileShader(SHADER_MESH_SKINNED_INST, "shaders/mesh_skinned_inst_vs.hlsl", "shaders/mesh_skinned_ps.hlsl"))
	{
		m_bMeshSkinnedInstAvailable = true;
		Tracef("CompileAllShaders: mesh_skinned_inst ENABLED\n");
	}
	else
		Tracef("CompileAllShaders: mesh_skinned_inst not available\n");

	return bSuccess;
}

//////////////////////////////////////////////////////////////////////////
// Shader Cache Implementation
//////////////////////////////////////////////////////////////////////////

const char* CShaderManager::GetShaderCachePath()
{
	static char s_szCachePath[MAX_PATH] = { 0 };

	if (!s_szCachePath[0])
	{
		const char* root = ClientPath_GetClientRoot();
		if (root && root[0])
		{
			sprintf_s(s_szCachePath, "%s\\cache\\shaders", root);
		}
		else
		{
			char exePath[MAX_PATH] = { 0 };
			GetModuleFileNameA(nullptr, exePath, MAX_PATH);
			char* slash = strrchr(exePath, '\\');
			if (slash)
				*slash = '\0';
			sprintf_s(s_szCachePath, "%s\\cache\\shaders", exePath);
		}
		ClientPath_EnsureDir(s_szCachePath);
		Tracef("Shader cache path: %s\n", s_szCachePath);
	}

	return s_szCachePath;
}

UINT CShaderManager::ComputeShaderHash(const void* pVSData, size_t vsSize, const void* pPSData, size_t psSize)
{
	const UINT FNV_PRIME = 16777619u;
	UINT hash = 2166136261u;
	auto append = [&](const void* data, size_t size)
	{
		const BYTE* p = static_cast<const BYTE*>(data);
		for (size_t i = 0; i < size; ++i) { hash ^= p[i]; hash *= FNV_PRIME; }
	};
	if (pVSData && vsSize) append(pVSData, vsSize);
	if (pPSData && psSize) append(pPSData, psSize);
#ifdef _DEBUG
	static const char profile[] = "vs_5_0|ps_5_0|main|DEBUG_SKIP_OPT|v32_forcediff_flat";
#else
	static const char profile[] = "vs_5_0|ps_5_0|main|OPT3|v32_forcediff_flat";
#endif
	append(profile, sizeof(profile) - 1);
	return hash;
}

bool CShaderManager::LoadShaderFromCache(EShaderType type, UINT hash, ID3DBlob** ppVSBlob, ID3DBlob** ppPSBlob)
{
	char szVSPath[MAX_PATH], szPSPath[MAX_PATH], szHashPath[MAX_PATH];
	sprintf_s(szVSPath, "%s\\shader_%d_vs.cso", GetShaderCachePath(), type);
	sprintf_s(szPSPath, "%s\\shader_%d_ps.cso", GetShaderCachePath(), type);
	sprintf_s(szHashPath, "%s\\shader_%d.hash", GetShaderCachePath(), type);

	// Check if hash file exists and matches
	FILE* fp = nullptr;
	if (fopen_s(&fp, szHashPath, "rb") != 0 || !fp)
		return false;

	UINT storedHash = 0;
	fread(&storedHash, sizeof(UINT), 1, fp);
	fclose(fp);

	if (storedHash != hash)
		return false;  // Hash mismatch, need to recompile

	// Load VS bytecode
	if (fopen_s(&fp, szVSPath, "rb") != 0 || !fp)
		return false;

	fseek(fp, 0, SEEK_END);
	long vsSize = ftell(fp);
	fseek(fp, 0, SEEK_SET);

	if (vsSize <= 0)
	{
		fclose(fp);
		return false;
	}

	HRESULT hr = D3DCreateBlob(vsSize, ppVSBlob);
	if (FAILED(hr))
	{
		fclose(fp);
		return false;
	}

	fread((*ppVSBlob)->GetBufferPointer(), 1, vsSize, fp);
	fclose(fp);

	// Load PS bytecode
	if (fopen_s(&fp, szPSPath, "rb") != 0 || !fp)
	{
		(*ppVSBlob)->Release();
		*ppVSBlob = nullptr;
		return false;
	}

	fseek(fp, 0, SEEK_END);
	long psSize = ftell(fp);
	fseek(fp, 0, SEEK_SET);

	if (psSize <= 0)
	{
		fclose(fp);
		(*ppVSBlob)->Release();
		*ppVSBlob = nullptr;
		return false;
	}

	hr = D3DCreateBlob(psSize, ppPSBlob);
	if (FAILED(hr))
	{
		fclose(fp);
		(*ppVSBlob)->Release();
		*ppVSBlob = nullptr;
		return false;
	}

	fread((*ppPSBlob)->GetBufferPointer(), 1, psSize, fp);
	fclose(fp);

	return true;
}

bool CShaderManager::SaveShaderToCache(EShaderType type, UINT hash, ID3DBlob* pVSBlob, ID3DBlob* pPSBlob)
{
	char szVSPath[MAX_PATH], szPSPath[MAX_PATH], szHashPath[MAX_PATH];
	sprintf_s(szVSPath, "%s\\shader_%d_vs.cso", GetShaderCachePath(), type);
	sprintf_s(szPSPath, "%s\\shader_%d_ps.cso", GetShaderCachePath(), type);
	sprintf_s(szHashPath, "%s\\shader_%d.hash", GetShaderCachePath(), type);

	FILE* fp = nullptr;

	// Save VS bytecode
	if (fopen_s(&fp, szVSPath, "wb") != 0 || !fp)
		return false;
	fwrite(pVSBlob->GetBufferPointer(), 1, pVSBlob->GetBufferSize(), fp);
	fclose(fp);

	// Save PS bytecode
	if (fopen_s(&fp, szPSPath, "wb") != 0 || !fp)
		return false;
	fwrite(pPSBlob->GetBufferPointer(), 1, pPSBlob->GetBufferSize(), fp);
	fclose(fp);

	// Save hash
	if (fopen_s(&fp, szHashPath, "wb") != 0 || !fp)
		return false;
	fwrite(&hash, sizeof(UINT), 1, fp);
	fclose(fp);

	return true;
}

bool CShaderManager::CompileShader(EShaderType type, const char* szVSFile, const char* szPSFile, bool* pOutFromCache)
{
	if (pOutFromCache)
		*pOutFromCache = false;

	if (!m_pDevice || type < 0 || type >= SHADER_COUNT || !szVSFile || !szPSFile)
		return false;

	CMappedFile vsFile, psFile;
	LPCVOID pVSData = nullptr, pPSData = nullptr;
	std::vector<char> vsDisk, psDisk;
	const bool hasVS = LoadHLSLFile(szVSFile, vsFile, &pVSData, vsDisk);
	const bool hasPS = LoadHLSLFile(szPSFile, psFile, &pPSData, psDisk);

	ComPtr<ID3DBlob> pVSBlob, pPSBlob, pErrorBlob;

	if (!hasVS || !hasPS)
	{
		// Never load bare .cso without a matching HLSL hash — that is how
		// a "first boot OK / second boot broken" happens after cache wipe.
		TraceError("CompileShader(%d): HLSL missing for '%s' / '%s' (no unhashed CSO fallback)", type, szVSFile, szPSFile);
		return false;
	}

	const size_t vsBytes = vsDisk.empty() ? vsFile.Size() : vsDisk.size();
	size_t psBytes = psDisk.empty() ? psFile.Size() : psDisk.size();
	std::string vegetationSource;
	if (type == SHADER_VEGETATION || type == SHADER_VEGETATION_WIND || type == SHADER_VEGETATION_IMPOSTOR)
	{
		vegetationSource = "#define GR2_VEGETATION 1\n";
		vegetationSource.append(static_cast<const char*>(pPSData), psBytes);
		pPSData = vegetationSource.data();
		psBytes = vegetationSource.size();
	}
	const UINT shaderHash = ComputeShaderHash(pVSData, vsBytes, pPSData, psBytes);
	if (type == SHADER_UI)
	{
		g_bUiMultiTexShader = ShaderSourceHasMarker(pVSData, vsBytes, "UI_MULTITEX_V1")
			&& ShaderSourceHasMarker(pPSData, psBytes, "UI_MULTITEX_V1");
		STARTUP_LOG("UI multi-texture HUD batch: %s", g_bUiMultiTexShader
			? "ON" : "OFF (ui_vs.hlsl/ui_ps.hlsl in pack are old - repack shaders)");
	}
	const bool fromDisk = !vsDisk.empty() || !psDisk.empty();
#if AMERIA_DEBUG_FILES()
	if (fromDisk && type == SHADER_TERRAIN)
		TraceError("CompileShader(TERRAIN): loading FoxFS DISK HLSL hash=%u", shaderHash);
#endif

	auto tryCreateFromCache = [&](UINT hash) -> bool
	{
		pVSBlob.Reset();
		pPSBlob.Reset();
		if (!LoadShaderFromCache(type, hash, pVSBlob.GetAddressOf(), pPSBlob.GetAddressOf()))
			return false;
		if (m_Shaders[type].CreateGraphics(m_pDevice, pVSBlob.Get(), pPSBlob.Get()))
		{
			ShaderManager_NameShaderObjects(m_Shaders[type], szVSFile, szPSFile);
#if AMERIA_DEBUG_FILES()
			if (type == SHADER_UI)
				TraceError("CompileShader(UI): loaded CSO cache hash=%u (pack)", shaderHash);
#endif
			if (pOutFromCache)
				*pOutFromCache = true;
			return true;
		}
		m_Shaders[type].Reset();
		pVSBlob.Reset();
		pPSBlob.Reset();
#if AMERIA_DEBUG_FILES()
		TraceError("CompileShader(%d): cache CSO invalid — recompiling", type);
#endif
		return false;
	};

	// Cache keyed by HLSL content hash — works for pack AND disk FoxFS source.
	if (tryCreateFromCache(shaderHash))
		return true;

	// When disk HLSL is preferred (dev tree next to client), NEVER fall back to
	// pack-hash CSO — that silently kept stale shaders after HLSL edits and
	// made High FPS "fixes" look like they did nothing.
	if (fromDisk)
	{
		STARTUP_LOG("CompileShader disk HLSL cache miss type=%d hash=%u — recompiling", (int)type, shaderHash);
	}
	else
	{
		// Pack-only: no alternate source.
	}

	UINT flags = D3DCOMPILE_OPTIMIZATION_LEVEL3;
#ifdef _DEBUG
	flags = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif

	HRESULT hr = D3DCompile(pVSData, vsBytes, szVSFile, nullptr, nullptr, "main", "vs_5_0", flags, 0, pVSBlob.GetAddressOf(), pErrorBlob.GetAddressOf());
	if (FAILED(hr))
	{
		if (pErrorBlob)
			TraceError("Shader %d VS [%s]: %s", type, szVSFile, (char*)pErrorBlob->GetBufferPointer());
		return false;
	}

	pErrorBlob.Reset();

	hr = D3DCompile(pPSData, psBytes, szPSFile, nullptr, nullptr, "main", "ps_5_0", flags, 0, pPSBlob.GetAddressOf(), pErrorBlob.GetAddressOf());
	if (FAILED(hr))
	{
		if (pErrorBlob)
			TraceError("Shader %d PS [%s]: %s", type, szPSFile, (char*)pErrorBlob->GetBufferPointer());
		return false;
	}

	if (!m_Shaders[type].CreateGraphics(m_pDevice, pVSBlob.Get(), pPSBlob.Get()))
	{
		TraceError("CompileShader(%d): Failed to create DX11 shader objects", type);
		return false;
	}

	ShaderManager_NameShaderObjects(m_Shaders[type], szVSFile, szPSFile);
	SaveShaderToCache(type, shaderHash, pVSBlob.Get(), pPSBlob.Get());

#if AMERIA_DEBUG_FILES()
	if (type == SHADER_UI)
		TraceError("CompileShader(UI): compiled fresh hash=%u (%s)", shaderHash, fromDisk ? "disk+pack" : "pack");
#endif


	return true;
}

bool CShaderManager::CreateDefaultTexture()
{
	D3D11_TEXTURE2D_DESC texDesc = {};
	texDesc.Width = 1;
	texDesc.Height = 1;
	texDesc.MipLevels = 1;
	texDesc.ArraySize = 1;
	texDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	texDesc.SampleDesc.Count = 1;
	texDesc.Usage = D3D11_USAGE_IMMUTABLE;
	texDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

	UINT32 whitePixel = 0xFFFFFFFF;
	D3D11_SUBRESOURCE_DATA initData = { &whitePixel, sizeof(UINT32), 0 };

	if (FAILED(m_pDevice->CreateTexture2D(&texDesc, &initData, &m_pDefaultTexture))) return false;

	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.Format = texDesc.Format;
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MipLevels = 1;

	if (FAILED(m_pDevice->CreateShaderResourceView(m_pDefaultTexture, &srvDesc, &m_pDefaultTextureSRV))) return false;

	// Flat normal (0.5, 0.5, 1.0) for tiles without companion _n.dds
	UINT32 flatNormalPixel = 0xFFFF8080; // A=255, B=255, G=128, R=128 in DXGI_FORMAT_R8G8B8A8 (little-endian ABGR in UINT32 = 0xAABBGGRR)
	// R8G8B8A8_UNORM as UINT32 little-endian: 0xAABBGGRR => R=0x80 G=0x80 B=0xFF A=0xFF => 0xFFFF8080
	D3D11_SUBRESOURCE_DATA initDataFlat = { &flatNormalPixel, sizeof(UINT32), 0 };
	if (FAILED(m_pDevice->CreateTexture2D(&texDesc, &initDataFlat, &m_pFlatNormalTexture))) return false;
	if (FAILED(m_pDevice->CreateShaderResourceView(m_pFlatNormalTexture, &srvDesc, &m_pFlatNormalTextureSRV))) return false;

	UINT32 transparentPixel = 0x00000000;
	D3D11_SUBRESOURCE_DATA initDataTransparent = { &transparentPixel, sizeof(UINT32), 0 };

	if (FAILED(m_pDevice->CreateTexture2D(&texDesc, &initDataTransparent, &m_pTransparentTexture))) return false;
	if (FAILED(m_pDevice->CreateShaderResourceView(m_pTransparentTexture, &srvDesc, &m_pTransparentTextureSRV))) return false;

	m_pActiveDefaultTextureSRV = m_pTransparentTextureSRV;

	return true;
}

bool CShaderManager::CreateSamplerStates()
{
	D3D11_SAMPLER_DESC sampDesc = {};
	sampDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	sampDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
	sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
	sampDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
	sampDesc.MinLOD = 0;
	sampDesc.MaxLOD = D3D11_FLOAT32_MAX;

	sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	if (FAILED(m_pDevice->CreateSamplerState(&sampDesc, &m_pSamplerLinear))) return false;

	sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
	sampDesc.MinLOD = 0;
	sampDesc.MaxLOD = 0;  // Force base mip level only (no mipmap selection)
	if (FAILED(m_pDevice->CreateSamplerState(&sampDesc, &m_pSamplerPoint))) return false;

	sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	sampDesc.AddressU = D3D11_TEXTURE_ADDRESS_BORDER;
	sampDesc.AddressV = D3D11_TEXTURE_ADDRESS_BORDER;
	sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
	sampDesc.BorderColor[0] = 1.0f;  // White border = no shadow outside projection
	sampDesc.BorderColor[1] = 1.0f;
	sampDesc.BorderColor[2] = 1.0f;
	sampDesc.BorderColor[3] = 1.0f;
	sampDesc.MinLOD = 0;
	sampDesc.MaxLOD = D3D11_FLOAT32_MAX;
	if (FAILED(m_pDevice->CreateSamplerState(&sampDesc, &m_pSamplerClamp))) return false;
	D3D11_SAMPLER_DESC cmpDesc = {};
	// LINEAR comparison = hardware 2x2 PCF per tap. POINT made Minecraft texel stairs.
	cmpDesc.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
	cmpDesc.AddressU = cmpDesc.AddressV = cmpDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	// Keep LESS_EQUAL — GREATER_EQUAL inverted cast shadows (light where
	// dark, dark square where lit). Empty far-cleared texels are skipped in
	// the receive shaders (raw depth >= ~1 → no shadow) so the cascade
	// interior does not paint a hard dark half.
	cmpDesc.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
	cmpDesc.MaxLOD = D3D11_FLOAT32_MAX;
	if (FAILED(m_pDevice->CreateSamplerState(&cmpDesc, &m_pSamplerShadowCmp))) return false;

	return true;
}

static int s_hudDbgImg = 0;
static int s_hudDbgUIWin = 0;
static int s_hudDbgSetIface = 0;
static int s_hudDbgDmgEmpty = 1;
static int s_hudDbgDmgDrew = 0;
static int s_hudDbgFrame = 0;
static char s_hudDbgLastWin[32] = "-";

void CShaderManager::HudDebugNoteImage()
{
	++s_hudDbgImg;
}

void CShaderManager::HudDebugNoteUIWindow(const char* name)
{
	++s_hudDbgUIWin;
	if (!name || !name[0])
		return;
	if (_stricmp(name, "GAME") == 0 || _stricmp(name, "UI") == 0 ||
		_stricmp(name, "TOP_MOST") == 0 || _stricmp(name, "CURTAIN") == 0 ||
		_stricmp(name, "UI_BOTTOM") == 0)
		return;
	if (s_hudDbgLastWin[0] == '-' && s_hudDbgLastWin[1] == 0)
		strncpy_s(s_hudDbgLastWin, name, _TRUNCATE);
}

void CShaderManager::HudDebugNoteSetInterface()
{
	++s_hudDbgSetIface;
}

void CShaderManager::HudDebugNoteDamage(bool empty, bool drew)
{
	s_hudDbgDmgEmpty = empty ? 1 : 0;
	s_hudDbgDmgDrew = drew ? 1 : 0;
}

static int s_hudDbgPoison = 0;
static int s_flyUiAlive = 0;
static int s_flyUiBadDraw = 0;
static int s_flyUiEventSeq = 0;
static DWORD s_flyUiLastTick = 0;

static const char* HudShaderName(EShaderType sh)
{
	switch (sh)
	{
	case SHADER_NONE: return "NONE";
	case SHADER_UI: return "UI";
	case SHADER_PARTICLE: return "PARTICLE";
	case SHADER_PARTICLE_PCT: return "PARTICLE_PCT";
	case SHADER_MESH: return "MESH";
	case SHADER_MESH_2TEX: return "MESH2";
	case SHADER_TERRAIN: return "TERRAIN";
	case SHADER_WATER: return "WATER";
	case SHADER_SKY: return "SKY";
	case SHADER_GRASS: return "GRASS";
	case SHADER_VEGETATION: return "VEGETATION";
	case SHADER_VEGETATION_WIND: return "VEGETATION_WIND";
	default: return "OTHER";
	}
}

void CShaderManager::FlyUiPoisonNoteFlyAlive(int n)
{
	s_flyUiAlive = n;
}

void CShaderManager::FlyUiPoisonNoteBadUiDraw()
{
	++s_flyUiBadDraw;
}

void CShaderManager::FlyUiPoisonLog(const char* /*eventTag*/)
{
	// Disabled: fly_ui_poison.log grew huge and froze the client.
}

void CShaderManager::HudDebugNotePoisonWorld()
{
	++s_hudDbgPoison;
}

bool CShaderManager::IsPure2DUIWorld(const Matrix& m)
{
	if (fabsf(m._13) > 0.02f || fabsf(m._23) > 0.02f ||
		fabsf(m._31) > 0.02f || fabsf(m._32) > 0.02f ||
		fabsf(m._33 - 1.0f) > 0.02f || fabsf(m._43) > 1.5f)
		return false;
	if (fabsf(m._12) > 0.02f || fabsf(m._21) > 0.02f)
		return false;
	if (fabsf(m._41) > 4096.0f || fabsf(m._42) > 4096.0f)
		return false;
	return true;
}

void CShaderManager::ApplyInterfaceWorldFromState()
{
	Matrix matWorldUI;
	STATEMANAGER.GetMatrix(MATRIX_WORLD, &matWorldUI);
	const Matrix& matSM = *reinterpret_cast<const Matrix*>(&matWorldUI);
	if (IsPure2DUIWorld(matSM))
		SetMatrix(MATRIX_WORLD, &matSM);
	else
		SetMatrix(MATRIX_WORLD, &CGraphicBase::GetIdentityMatrix());
}

void CShaderManager::HudDebugFormat(char* buf, size_t bufSize)
{
	if (!buf || bufSize < 8)
		return;

	Matrix matW{};
	GetMatrix(MATRIX_WORLD, &matW);
	(void)matW;
	sprintf_s(buf, bufSize,
		"HUDDBG-v53 pass=%d sh=%s img=%d uiWin=%d iface=%d dmgE=%d dmgD=%d poison=%d lock=%d emW=%.1f matW=%.1f latchZ=%.1f dst=%u msaa=%u fly=%d badUI=%d hold=%d rtVis=%d vp=%.0fx%.0f win=%s",
		m_bInterfacePass ? 1 : 0,
		HudShaderName(m_eCurrentShader),
		s_hudDbgImg,
		s_hudDbgUIWin,
		s_hudDbgSetIface,
		s_hudDbgDmgEmpty,
		s_hudDbgDmgDrew,
		s_hudDbgPoison,
		m_bHasInterfaceProj ? 1 : 0,
		m_cbPerObject.vEmissiveColor.w,
		m_cbPerObject.vMaterialParams.w,
		m_cbPerObject.vParticleParams.z,
		(unsigned)GetPipelineState(PSTATE_DESTBLEND),
		(unsigned)CGraphicBase::GetMSAASampleCount(),
		s_flyUiAlive,
		s_flyUiBadDraw,
		CGraphicBase::IsHoldingOffscreenRenderTarget() ? 1 : 0,
		m_nHudDbgRtVis,
		m_cbPerFrame.vCameraPos.w,
		m_cbPerFrame.vFogParams.z,
		s_hudDbgLastWin);
}

static char s_hudDbgSnap[512] = "HUDDBG-v57 FONT POINT crisp pad+texelUV outline1.0";

void CShaderManager::HudDebugGetSnapshot(char* buf, size_t bufSize)
{
	if (!buf || bufSize < 8)
		return;
	sprintf_s(buf, bufSize, "%s", s_hudDbgSnap);
}

void CShaderManager::HudDebugEndFrame()
{
	++s_hudDbgFrame;
	HudDebugFormat(s_hudDbgSnap, sizeof(s_hudDbgSnap));
#if AMERIA_DEBUG_FILES()
	// Light Trace every ~2s so user can confirm build without freezing (was every frame).
	if (s_hudDbgFrame <= 3 || (s_hudDbgFrame % 120) == 0)
		TraceError("%s", s_hudDbgSnap);
#endif
	s_hudDbgImg = 0;
	s_hudDbgUIWin = 0;
	s_hudDbgSetIface = 0;
	s_hudDbgPoison = 0;
	s_flyUiBadDraw = 0;
	strncpy_s(s_hudDbgLastWin, "-", _TRUNCATE);
}

void CShaderManager::BindShader(EShaderType type)
{
	if (!m_bInitialized || !m_pContext || type < 0 || type >= SHADER_COUNT)
		return;

	if (m_eCurrentShader == type && type != SHADER_UI)
	{
		if ((type == SHADER_SPEEDTREE || type == SHADER_SPEEDTREE_LEAF || type == SHADER_SPEEDTREE_VTF || type == SHADER_SPEEDTREE_LEAF_VTF)
			&& m_pContext && m_pCBSpeedTree.Get())
			m_pCBSpeedTree.BindVS(m_pContext, 3);
		return;
	}

	if (m_eMeshPartEnded != SHADER_NONE)
	{
		const EShaderType eEnded = m_eMeshPartEnded;
		m_eMeshPartEnded = SHADER_NONE;
		if (eEnded == type && m_iMeshPartScope > 0 && m_eCurrentShader == SHADER_NONE)
		{
			// Same mesh shader re-bound right after a deferred End() inside one
			// actor's part loop: VS/PS/IL, samplers and CB b0-b2 are still bound.
			// (BeginMesh*/RestoreOpaqueMeshPipeline still run in the caller.)
			m_eCurrentShader = type;
			if (m_bLightingDirty && m_pCBLighting.Update(m_pContext, m_cbLighting))
				m_bLightingDirty = false;
			return;
		}
	}

	CD3D11Shader& shader = m_Shaders[type];
	if (!shader.IsGraphicsValid())
	{
		TraceError("CShaderManager::BindShader - Shader %d not compiled", type);
		return;
	}

	if (CDx11PassProfiler::Instance().IsEnabled())
		CDx11PassProfiler::Instance().RecordShaderChange();

	m_dx11Cache.SetVertexShader(shader.GetVertexShader());
	m_dx11Cache.SetPixelShader(shader.GetPixelShader());
	m_dx11Cache.SetInputLayout(shader.GetInputLayout());

	// UI: honour current filter (fonts set POINT after BeginUI; icons use LINEAR when needed).
	// World: honour Filtrare Texturi / aniso (m_pSamplerWorld*). Never force plain linear.
	if (type == SHADER_UI)
	{
		const bool bPoint = (m_SamplerStates[0].minFilter == FILTER_POINT &&
			m_SamplerStates[0].magFilter == FILTER_POINT);
		if (bPoint && m_pSamplerPoint)
			m_dx11Cache.SetSampler(0, m_pSamplerPoint);
		else if (m_pSamplerLinear)
			m_dx11Cache.SetSampler(0, m_pSamplerLinear);
	}
	else if (m_pSamplerWorld)
		m_dx11Cache.SetSampler(0, m_pSamplerWorld);
	else if (m_pSamplerLinear)
		m_dx11Cache.SetSampler(0, m_pSamplerLinear);

	// Force — SetSampler early-outs when the cache pointer matches while ASSAO /
	// FlyTrace raw PSSetSamplers already replaced GPU s2. That left SampleCmp on a
	// linear sampler and painted the EXP-fly light/dark half-screen (esp. x64).
	if (m_pSamplerShadowCmp)
		m_dx11Cache.ForceSetSampler(2, m_pSamplerShadowCmp);

	if ((type == SHADER_TERRAIN || type == SHADER_MESH || type == SHADER_MESH_2TEX ||
		type == SHADER_MESH_SKINNED || type == SHADER_MESH_SKINNED_INST ||
		type == SHADER_MESH_VTF || type == SHADER_MESH_2TEX_VTF ||
		type == SHADER_WATER || type == SHADER_GRASS))
	{
		if (m_pSamplerWorldClamp)
			m_dx11Cache.SetSampler(1, m_pSamplerWorldClamp);
		else if (m_pSamplerClamp)
			m_dx11Cache.SetSampler(1, m_pSamplerClamp);
	}

	m_pCBPerFrame.BindVSPS(m_pContext, 0);
	m_pCBPerObject.BindVSPS(m_pContext, 1);
	m_pCBLighting.BindVSPS(m_pContext, 2);

	if (type == SHADER_SPEEDTREE || type == SHADER_SPEEDTREE_LEAF || type == SHADER_SPEEDTREE_VTF || type == SHADER_SPEEDTREE_LEAF_VTF)
		m_pCBSpeedTree.BindVS(m_pContext, 3);

	if (type == SHADER_MESH_SKINNED || type == SHADER_SHADOW_SKINNED
#ifdef ENABLE_ENTITY_OUTLINE
		|| type == SHADER_OUTLINE_MASK_SKINNED
#endif
		)
	{
		ID3D11Buffer* pSkinCB = m_pCBSkinning.Get();
		if (pSkinCB)
			m_pContext->VSSetConstantBuffers(3, 1, &pSkinCB);
	}

	if (type == SHADER_SKY)
		m_pCBSkyGradient.BindVSPS(m_pContext, 2);

	m_eCurrentShader = type;

	if (m_bLightingDirty && m_pCBLighting.Update(m_pContext, m_cbLighting))
		m_bLightingDirty = false;
}
void CShaderManager::LockInterfaceViewProj()
{
	const Matrix& proj = CGraphicBase::GetProjectionMatrix();
	if (fabsf(proj._34) < 0.5f)
	{
		m_matInterfaceProj = proj;
		m_bHasInterfaceProj = true;
	}
	SetMatrix(MATRIX_VIEW, &CGraphicBase::GetIdentityMatrix());
	if (m_bHasInterfaceProj)
		SetMatrix(MATRIX_PROJECTION, &m_matInterfaceProj);
	else
		SetMatrix(MATRIX_PROJECTION, &proj);
	Matrix matW{};
	GetMatrix(MATRIX_WORLD, &matW);
	SetWorldMatrix(&matW);
}

void CShaderManager::ApplyLockedInterfaceViewProj()
{
	SetMatrix(MATRIX_VIEW, &CGraphicBase::GetIdentityMatrix());
	if (m_bHasInterfaceProj)
		SetMatrix(MATRIX_PROJECTION, &m_matInterfaceProj);
}

void CShaderManager::SanitizeGpuStateForUI()
{
	// Particle/FLY_EXP leftovers only — no ForceFullscreen / ResetHold.
	CSUnbindResources();
	UnbindPixelShaderResources();
	InvalidateIACache();
	SetDefaultTexture(0);
	SetMaterialParams(0.0f, 0.0f, 0.0f, 0.0f);
	SetTwoTextureBlend(false);
	SetShaderResource(1, NULL);
	SetAlphaTest(false, 0.0f);
	SetAlphaTestEnabled(false);
	SetParticleColor(0xFFFFFFFF);
	SetParticleColorOp(PARTICLE_COLOROP_MODULATE);
	// Never wipe durable mob ForceDiffuse gate (emissive.w = -1).
	m_cbPerObject.vEmissiveColor.w = m_bMobForceDiffuseOnly ? -1.0f : 1.0f;
	m_cbPerObject.vParticleParams.z = 0.0f;
	m_bPerObjectDirty = true;
	SetParticleDestBlend(BLEND_INVSRCALPHA);
	SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SetPipelineState(PSTATE_STENCILENABLE, FALSE);
	SetPipelineState(PSTATE_SCISSORENABLE, FALSE);
	SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
	if (m_pContext)
		m_pContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	CommitRenderState();
	CommitChanges();
}

void CShaderManager::RestoreAfterParticlePass()
{
	FlyUiPoisonLog("RESTORE_BEFORE");
	// FLY_EXP (MSF + TailFlag FlyTrace) leaves PARTICLE_PCT + DESTBLEND_ONE +
	// possibly unbound OM after PostFX resolve. Rebind main RT first — this is
	// why RecreateMSAA / ForceMainBackbuffer "magically" healed the HUD.
	CGraphicBase::ForceMainBackbufferAndFullscreenViewport(0, 0);

	CSUnbindResources();
	UnbindPixelShaderResources();
	SetShaderResource(1, NULL);
	SetDefaultTexture(0);

	// Reset texture matrices — MiniMap mask UVs / sticky matTexture1 after fly.
	{
		Matrix matIdent;
		MatrixIdentity(&matIdent);
		SetMatrix(MATRIX_TEXTURE0, &matIdent);
		SetMatrix(MATRIX_TEXTURE1, &matIdent);
	}

	// FlyTrace / gathering MSE leave these sticky → next frame terrain CSM
	// samples wrong (diagonal light/dark split) until the fly dies.
	SetLightingEnabled(true);
	SetCharacterShadowPass(false);
	SetWorldParticleDepthTest(true);
	// Particle/UI often replace s2 with linear — SampleCmp then paints a hard
	// cascade "half screen" until BeginTerrain rebinds (too late for mid-frame).
	RestoreShadowComparisonSampler();

	SetParticleDestBlend(BLEND_INVSRCALPHA);
	SetParticleColor(0xFFFFFFFF);
	SetParticleColorOp(PARTICLE_COLOROP_MODULATE);
	SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SetPipelineState(PSTATE_BLENDOP, BLENDOP_ADD);
	SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SetPipelineState(PSTATE_FILLMODE, FILL_SOLID);
	SetPipelineState(PSTATE_STENCILENABLE, FALSE);
	SetPipelineState(PSTATE_SCISSORENABLE, FALSE);
	SetAlphaTest(false, 0.0f);
	SetAlphaTestEnabled(false);
	SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
	m_bTwoTextureBlend = false;
	m_cbPerObject.vMaterialParams.w = 0.0f;
	m_cbPerObject.vEmissiveColor.w = m_bMobForceDiffuseOnly ? -1.0f : 0.0f;
	m_cbPerObject.vParticleParams.z = 0.0f;
	m_bPerObjectDirty = true;
	if (m_pContext)
		m_pContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	CommitRenderState();
	CommitChanges();
	End();
	// Dual cache: ShaderManager End/INV must not be overwritten by StateManager
	// CommitState still holding FlyTrace DESTBLEND_ONE / unbound tex early-outs.
	STATEMANAGER.SyncUiSafePipeline();
	FlyUiPoisonLog("RESTORE_AFTER_END");
}

void CShaderManager::SetUIButtonGlow(bool bEnable, float r, float g, float b)
{
	const float v = bEnable ? 1.0f : 0.0f;
	if (!bEnable)
	{
		r = 0.0f;
		g = 0.0f;
		b = 0.0f;
	}

	// Latch before early-out — BeginUI must not wipe x while glow draw is armed.
	m_bUIButtonGlowActive = bEnable;

	XMFLOAT4& emissive = m_cbPerObject.vEmissiveColor;
	XMFLOAT4& specular = m_cbPerObject.vSpecularColor;
	if (emissive.x == v && specular.x == r && specular.y == g && specular.z == b)
		return;

	emissive.x = v;
	specular.x = r;
	specular.y = g;
	specular.z = b;
	m_bPerObjectDirty = true;
}

#ifdef ENABLE_GLASS_TOOLTIP
void CShaderManager::BeginUIGlass(float fBlurRadius, ID3D11ShaderResourceView* pBackdropSRV)
{
	m_eCurrentShader = SHADER_NONE;
	BindShader(SHADER_UI_GLASS);
	if (m_eCurrentShader != SHADER_UI_GLASS)
	{
		m_bUIGlassDrawActive = false;
		return;
	}
	m_bUIGlassDrawActive = true;

	if (CGraphicBase::IsHoldingOffscreenRenderTarget())
		SetMatrix(MATRIX_VIEW, &CGraphicBase::GetIdentityMatrix());
	else
		ApplyLockedInterfaceViewProj();
	ApplyInterfaceWorldFromState();

	SetAlphaTest(false, 0.0f);
	m_bTwoTextureBlend = false;
	m_cbPerObject.vMaterialParams.w = 0.0f;
	m_cbPerObject.vParticleParams.z = 0.0f;

	if (m_pContext)
	{
		ID3D11ShaderResourceView* nullSRVs[6] = {};
		m_pContext->PSSetShaderResources(2, 6, nullSRVs);
		m_dx11Cache.InvalidateShaderResourceSlots(2, 6);
	}
	SetShaderResource(1, NULL);
	SetShaderResourceNullable(0, pBackdropSRV);

	SetParticleDestBlend(BLEND_INVSRCALPHA);
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	// Opaque replace — PS already composites frost into rgb (alpha=1).
	SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SetPipelineState(PSTATE_SRCBLEND, BLEND_ONE);
	SetPipelineState(PSTATE_DESTBLEND, BLEND_ZERO);
	SetPipelineState(PSTATE_STENCILENABLE, FALSE);
	SetPipelineState(PSTATE_SCISSORENABLE, FALSE);

	if (!m_bUIButtonGlowActive)
		m_cbPerObject.vEmissiveColor.x = 0.0f;
	// Blur radius → mip LOD in ui_glass_ps (after GenerateMips on capture).
	m_cbPerObject.vEmissiveColor.y = fBlurRadius > 0.0f ? fBlurRadius : 28.0f;
	m_cbPerObject.vEmissiveColor.z = 0.0f;
	m_cbPerObject.vEmissiveColor.w = 1.0f; // ui_vs pixel path
	m_bPerObjectDirty = true;

	SetSamplerState(0, SAMPLER_MINFILTER, FILTER_LINEAR);
	SetSamplerState(0, SAMPLER_MAGFILTER, FILTER_LINEAR);
	SetSamplerState(0, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
	SetSamplerState(0, SAMPLER_ADDRESSV, ADDRESS_CLAMP);
	SetSamplerState(1, SAMPLER_MINFILTER, FILTER_LINEAR);
	SetSamplerState(1, SAMPLER_MAGFILTER, FILTER_LINEAR);
	SetSamplerState(1, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
	SetSamplerState(1, SAMPLER_ADDRESSV, ADDRESS_CLAMP);
	if (m_pSamplerLinear)
	{
		m_dx11Cache.ForceSetSampler(0, m_pSamplerLinear);
		m_dx11Cache.ForceSetSampler(1, m_pSamplerLinear);
	}
	CommitChanges();
}
#endif

void CShaderManager::BeginUI()
{
#ifdef ENABLE_GLASS_TOOLTIP
	m_bUIGlassDrawActive = false;
#endif
	BindShader(SHADER_UI);
	const bool bOffscreen = CGraphicBase::IsHoldingOffscreenRenderTarget();
	if (bOffscreen)
	{
		// Preview RT: keep SetOrtho2D / SetViewport from caller — do not
		// replace with fullscreen HUD ortho (that shrinks the BG to a strip).
		SetMatrix(MATRIX_VIEW, &CGraphicBase::GetIdentityMatrix());
	}
	else
	{
		ApplyLockedInterfaceViewProj();
	}
	ApplyInterfaceWorldFromState();
	SetAlphaTest(false, 0.0f);
	// Default UI: mask OFF. MiniMap re-enables w+ParticleParams.z for its tiles only.
	// Sticky w=1 after FLY_EXP / puddleThresh in z blacked/corrupt chat ThinBoard.
	// Do NOT UnbindPixelShaderResources() here — kills MiniMap mid-draw + texture cache.
	// Do NOT wipe full ParticleParams — MiniMap latch uses z; other UI may use x/y.
	m_bTwoTextureBlend = false;
	m_cbPerObject.vMaterialParams.w = 0.0f;
	m_cbPerObject.vParticleParams.z = 0.0f;
	m_bPerObjectDirty = true;
	// Drop terrain leftovers on t2..t7 only (keep t0 diffuse for HUD).
	// MUST invalidate DX11Cache for those slots — raw PSSet leaves cache thinking
	// cascades are still bound → BindDx11CascadeShadows early-outs → SampleCmp on
	// NULL = red/green noise on chars/terrain during combat.
	if (m_pContext)
	{
		ID3D11ShaderResourceView* nullSRVs[6] = {};
		m_pContext->PSSetShaderResources(2, 6, nullSRVs);
		m_dx11Cache.InvalidateShaderResourceSlots(2, 6);
	}
	SetShaderResource(1, NULL);
	SetParticleDestBlend(BLEND_INVSRCALPHA);
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SetPipelineState(PSTATE_STENCILENABLE, FALSE);
	SetPipelineState(PSTATE_SCISSORENABLE, FALSE);
	SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
	SetParticleColor(0xFFFFFFFF);
	// Esc-button sweep uses vEmissiveColor.x for one draw. FlushUiFontBatch /
	// BindHUDImageWorld / BindForInputLayout may call BeginUI mid-pass — wiping
	// x here made SystemDialog glow buttons look flat/stone again.
	if (!m_bUIButtonGlowActive)
		m_cbPerObject.vEmissiveColor.x = 0.0f;
	m_cbPerObject.vEmissiveColor.w = m_bMobForceDiffuseOnly ? -1.0f : 1.0f;
	m_bPerObjectDirty = true;
	if (bOffscreen)
	{
		const D3D11_VIEWPORT& vp = CGraphicBase::GetViewport();
		if (vp.Width >= 1.0f && vp.Height >= 1.0f)
			SetViewportSize(vp.Width, vp.Height);
	}
	else
	{
		UINT bbW = 0, bbH = 0;
		CGraphicBase::GetBackBufferSize(&bbW, &bbH);
		if (bbW < 64)
			bbW = 1024;
		if (bbH < 64)
			bbH = 768;
		const float curW = m_cbPerFrame.vCameraPos.w;
		const float curH = m_cbPerFrame.vFogParams.z;
		// Only tiny leftover RT preview sizes (both axes) — never fight UI-scale (800x600).
		const bool bPoisoned =
			curW < 64.0f || curH < 64.0f ||
			(curW < (float)bbW * 0.25f && curH < (float)bbH * 0.25f);
		if (bPoisoned)
			SetViewportSize((float)bbW, (float)bbH);
	}
	SetSamplerState(0, SAMPLER_MINFILTER, FILTER_POINT);
	SetSamplerState(0, SAMPLER_MAGFILTER, FILTER_POINT);
	SetSamplerState(0, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
	SetSamplerState(0, SAMPLER_ADDRESSV, ADDRESS_CLAMP);
	SetShaderResource(1, NULL);
	CommitRenderState();
	CommitChanges();
}

void CShaderManager::UnbindPixelShaderResources()
{
	if (!m_pContext)
		return;

	ID3D11ShaderResourceView* nullSRVs[8] = {};
	m_pContext->PSSetShaderResources(0, 8, nullSRVs);
	m_pContext->VSSetShaderResources(0, 8, nullSRVs);
	memset(m_pBoundVSSRVs, 0, sizeof(m_pBoundVSSRVs));
	m_dx11Cache.InvalidateResources();
	// Keep STATEMANAGER texture cache in sync — otherwise SetTexture early-outs
	// and HUD samples NULL (black boards/minimap) while FLY_EXP is alive.
	STATEMANAGER.InvalidateTextureCache();
}

void CShaderManager::RestoreShadowComparisonSampler()
{
	if (!m_pContext || !m_pSamplerShadowCmp)
		return;
	// ASSAO/raw paths can PSSetSamplers(0..3) without updating the cache. Force
	// both cache + GPU every time — early-out SetSampler left SampleCmp on a
	// linear/point sampler and painted the EXP-fly lit/dark half-screen.
	m_dx11Cache.ForceSetSampler(2, m_pSamplerShadowCmp);
	m_pContext->PSSetSamplers(2, 1, &m_pSamplerShadowCmp);
}

void CShaderManager::SetWorldTextureFiltering(DWORD minFilter, DWORD magFilter, DWORD mipFilter, DWORD maxAnisotropy)
{
	m_worldMinFilter = minFilter;
	m_worldMagFilter = magFilter;
	m_worldMipFilter = mipFilter;
	m_worldMaxAniso = maxAnisotropy ? maxAnisotropy : 1;

	if (!m_pStateCache)
		return;

	D3D11_SAMPLER_DESC desc = {};
	desc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	desc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
	desc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
	desc.MipLODBias = 0.0f;
	desc.MaxAnisotropy = 1;
	desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
	desc.MinLOD = 0.0f;
	desc.MaxLOD = D3D11_FLOAT32_MAX;
	desc.BorderColor[0] = desc.BorderColor[1] = desc.BorderColor[2] = desc.BorderColor[3] = 1.0f;

	const bool bAniso = (minFilter == FILTER_ANISOTROPIC || magFilter == FILTER_ANISOTROPIC);
	const bool bMipPoint = (mipFilter == FILTER_POINT || mipFilter == FILTER_NONE);
	if (bAniso)
	{
		desc.Filter = D3D11_FILTER_ANISOTROPIC;
		desc.MaxAnisotropy = max(1u, min(16u, m_worldMaxAniso));
	}
	else if (bMipPoint)
		desc.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT; // bilinear
	else
		desc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; // trilinear

	m_pSamplerWorld = m_pStateCache->GetSamplerState(desc);

	desc.AddressU = D3D11_TEXTURE_ADDRESS_BORDER;
	desc.AddressV = D3D11_TEXTURE_ADDRESS_BORDER;
	desc.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
	m_pSamplerWorldClamp = m_pStateCache->GetSamplerState(desc);

	// Apply immediately so option changes take effect before the next BindShader.
	if (m_pContext)
	{
		if (m_pSamplerWorld)
			m_dx11Cache.SetSampler(0, m_pSamplerWorld);
		if (m_pSamplerWorldClamp)
			m_dx11Cache.SetSampler(1, m_pSamplerWorldClamp);
	}
}
void CShaderManager::SetWorldPropMeshMode(bool b)
{
	m_bWorldPropMeshMode = b;
	if (b)
		BindSurfaceTune();
	else if (m_pContext)
	{
		ID3D11ShaderResourceView* empty[4] = {};
		m_pContext->PSSetShaderResources(104, 4, empty);
	}
	// Prop path pushes DepthBias=-16. Leaving it sticky after RenderArea made
	// the next character pass sink under terrain (invisible mobs/metin/horses).
	if (!b)
	{
		SetPipelineState(PSTATE_DEPTHBIAS, 0);
		float slope0 = 0.0f;
		SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, *(DWORD*)&slope0);
	}
}

void CShaderManager::RestoreOpaqueMeshPipeline()
{
	SetAlphaTest(false, 0.0f);
	SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
	SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
	SetPipelineState(PSTATE_CULLMODE, CULL_FRONT);
	SetPipelineState(PSTATE_DEPTHBIAS, 0);
	{
		float slope0 = 0.0f;
		SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, *(DWORD*)&slope0);
	}
	SetParticleColor(0xFFFFFFFF);
	// Sticky mob gate lives in emissive.w (terrain owns vPBRParams.w). Do NOT wipe.
	m_cbPerObject.vEmissiveColor.w = m_bMobForceDiffuseOnly ? -1.0f : 0.0f;
	// Clear sticky specular from prior armor / terrain yellow sun sheen so the
	// next BeginMesh* draw cannot inherit chrome before material Apply runs.
	m_cbPerObject.vSpecularColor = XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);
	m_cbPerObject.vPBRParams.x = 0.0f;
	m_cbPerObject.vPBRParams.y = 0.0f;
	m_cbPerObject.vPBRParams.z = 0.0f;
	m_cbPerObject.vPBRParams.w = m_bMobForceDiffuseOnly ? -1.0f : 0.0f;
	SetShaderResource(6, NULL);
	m_bPerObjectDirty = true;
}

void CShaderManager::BeginMesh()
{
	BindShader(SHADER_MESH);
	RestoreOpaqueMeshPipeline();
	// Actors/sash: two-sided. Map props: one-sided — yurt inner+outer roofs
	// share depth and z-fight under CULL_NONE ("2 plane pe cort").
	// Material::Apply used to force CULL_NONE after this and undid the fix.
	if (!m_bWorldPropMeshMode)
	{
		SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	}
	else
	{
		SetPipelineState(PSTATE_CULLMODE, CULL_FRONT);
		const int bias = -16;
		float slope = -1.0f;
		SetPipelineState(PSTATE_DEPTHBIAS, (DWORD)bias);
		SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, *(DWORD*)&slope);
	}
	SetCharacterShadowPass(false);
	RestoreShadowComparisonSampler();
}
void CShaderManager::BeginMesh2Tex()
{
	BindShader(SHADER_MESH_2TEX);
	RestoreOpaqueMeshPipeline();
	if (!m_bWorldPropMeshMode)
	{
		SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	}
	else
	{
		SetPipelineState(PSTATE_CULLMODE, CULL_FRONT);
		const int bias = -16;
		float slope = -1.0f;
		SetPipelineState(PSTATE_DEPTHBIAS, (DWORD)bias);
		SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, *(DWORD*)&slope);
	}
	SetCharacterShadowPass(false);
	RestoreShadowComparisonSampler();
}
void CShaderManager::BeginTerrain()
{
	BindShader(SHADER_TERRAIN);
	BindSurfaceTune(); // v130
	// Flare/UI BeginUI nulls t2..t7 (shadow SRVs) + may leave linear sampler on s2.
	// SkyMode used to share vRenderFlags.x — always clear before terrain color.
	SetCharacterShadowPass(false);
	RestoreShadowComparisonSampler();
	SetAlphaTest(false, 0.0f);
	SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
	SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
}
void CShaderManager::BeginWater()
{
	BindShader(SHADER_WATER);
	SetAlphaTest(false, 0.0f);
	SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESS);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
}
void CShaderManager::BeginSky()
{
	BindShader(SHADER_SKY);
	// sky_ps reads skyMode from CBClouds.p1.w (decoupled from CharacterShadowPass).
	if (m_pContext)
	{
		m_pCBClouds.Update(m_pContext, m_cbClouds);
		m_pCBClouds.BindPS(m_pContext, 4);
	}
	SetCharacterShadowPass(false);
}
void CShaderManager::BeginSkyProcedural()
{
	BindShader(SHADER_SKY_PROCEDURAL);
	// Upload + bind the live cloud controls (dedicated CB on PS slot 4).
	if (m_pContext)
	{
		m_pCBClouds.Update(m_pContext, m_cbClouds);
		m_pCBClouds.BindPS(m_pContext, 4);
	}
	SetCharacterShadowPass(false);
}

void CShaderManager::BeginSkyAurora2()
{
	// Dedicated "Aurora 2" night sky. Uses only CBPerFrame(b0)+CBPerObject(b1),
	// which the standard sky path already binds — no extra constant buffer.
	BindShader(SHADER_SKY_AURORA2);
}

void CShaderManager::BeginSkyMagma()
{
	BindShader(SHADER_SKY_MAGMA);
}

void CShaderManager::BeginSkyStarry()
{
	BindShader(SHADER_SKY_STARRY);
}

void CShaderManager::BeginSkyCosmosRebuilt()
{
	BindShader(SHADER_SKY_COSMOS_REBUILT);
}

void CShaderManager::BeginSkyIceRebuilt()
{
	BindShader(SHADER_SKY_ICE_REBUILT);
}

void CShaderManager::BeginSkyForestRebuilt()
{
	BindShader(SHADER_SKY_FOREST_REBUILT);
}

void CShaderManager::BeginSkyDungeonRebuilt()
{
	BindShader(SHADER_SKY_DUNGEON_REBUILT);
}

void CShaderManager::BeginSkyNightmareRebuilt()
{
	BindShader(SHADER_SKY_NIGHTMARE_REBUILT);
}

void CShaderManager::BeginSkyPrisma()
{
	BindShader(SHADER_SKY_PRISMA);
}

void CShaderManager::BeginSkyClouds()
{
	BindShader(SHADER_SKY_CLOUDS);
}

void CShaderManager::BeginParticle()
{
	// DX9 FFP had no sticky program — blend was Save/Restore local.
	// DX11: ONLY bind the particle program here. Callers (FlyTrace, MSF,
	// BeginParticleShaderRender) must set ADD blend themselves.
	// Putting DESTBLEND_ONE here re-poisoned HUD after End() via DrawDynamic.
	BindShader(SHADER_PARTICLE);
}

void CShaderManager::BeginEffectParticle()
{
	BindShader(SHADER_EFFECT_PARTICLE);
}

void CShaderManager::BeginEffectParticlePCT()
{
	BindShader(SHADER_EFFECT_PARTICLE_PCT);
}

void CShaderManager::BeginEffectMesh()
{
	BindShader(SHADER_EFFECT_MESH);
}

void CShaderManager::BeginEffectMeshPCT()
{
	BindShader(SHADER_EFFECT_MESH_PCT);
}

void CShaderManager::BeginShadow()
{
	BindShader(SHADER_SHADOW);
	// Grass/SpeedTree leave vMaterialParams.y (alpha-test) ON. shadow_ps then
	// discards from a stale/unbound t0 → sash red-cloth ground shadow flames on
	// map1. Character SM must be opaque silhouettes (no cutout).
	SetAlphaTest(false, 0.0f);
	SetAlphaTestEnabled(false);
	SetShaderResource(0, NULL);
	// Sash/hair cards + thin horse legs are two-sided. CULL_BACK cut half the
	// ribbon SM (camera-dependent "jumate esarfa") and flea'd hoof tips.
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
}
void CShaderManager::BeginShadowSkinned()
{
	BindShader(SHADER_SHADOW_SKINNED);
	ID3D11Buffer* pSkinCB = m_pCBSkinning.Get();
	if (pSkinCB)
		m_pContext->VSSetConstantBuffers(3, 1, &pSkinCB);
	SetAlphaTest(false, 0.0f);
	SetAlphaTestEnabled(false);
	SetShaderResource(0, NULL);
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
}
void CShaderManager::RestoreSpeedTreePipeline(bool bLeaves)
{
	SetAlphaTestEnabled(true);
	SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
	SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
	if (m_pContext && m_pCBSpeedTree.Get())
	{
		m_pCBSpeedTree.BindVS(m_pContext, 3);
		m_bSpeedTreeDirty = true;
	}
}

void CShaderManager::BeginSpeedTree()
{
	m_eCurrentShader = SHADER_NONE;
	BindShader(SHADER_SPEEDTREE);
	RestoreSpeedTreePipeline(false);
}
void CShaderManager::BeginSpeedTreeLeaf()
{
	m_eCurrentShader = SHADER_NONE;
	BindShader(SHADER_SPEEDTREE_LEAF);
	RestoreSpeedTreePipeline(true);
}
void CShaderManager::BeginMeshNormal()
{
	BindShader(SHADER_MESH_NORMAL);
	RestoreOpaqueMeshPipeline();
}

void CShaderManager::BeginMeshSkinned()
{
	BindShader(SHADER_MESH_SKINNED);
	RestoreOpaqueMeshPipeline();
	// Match CActorInstance::OnRender CULL_NONE. RestoreOpaqueMeshPipeline forces
	// CULL_FRONT, which erases thin sash/hair cards (pamblica) by camera angle.
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SetCharacterShadowPass(false);
	RestoreShadowComparisonSampler();
	SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
	ID3D11Buffer* pSkinCB = m_pCBSkinning.Get();
	if (pSkinCB)
		m_pContext->VSSetConstantBuffers(3, 1, &pSkinCB);
	// Solo GPU-skinned shares mesh_skinned_ps with VS_INST (reads b9.forceDiffuseOnlyMob).
	// ALWAYS rewrite meta — unbinding b9 left the last mob VS_INST pack's
	// forceDiffuseOnly=1 sticky on some GPUs → PC sash chrome dead in-game (select OK).
	if (m_pCBSkinnedInstMeta.Get())
	{
		m_cbSkinnedInstMeta.bonesPerPose = 0;
		m_cbSkinnedInstMeta.sharedSinglePose = 0;
		m_cbSkinnedInstMeta.forceDiffuseOnly = m_bMobForceDiffuseOnly ? 1u : 0u;
		m_cbSkinnedInstMeta.paletteBase = 0;
		if (UploadSkinnedInstMeta())
			m_pCBSkinnedInstMeta.BindVSPS(m_pContext, 9);
	}
}

void CShaderManager::BeginMeshSkinnedInst()
{
	BindShader(SHADER_MESH_SKINNED_INST);
	RestoreOpaqueMeshPipeline();
	// Same as BeginMeshSkinned — keep character cloth/attachments two-sided.
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SetCharacterShadowPass(false);
	RestoreShadowComparisonSampler();
	SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
	// Instance worlds @ b8; meta @ b9; bone palettes bound via UploadSkinnedInstanceBatch (t7).
	if (m_pCBInstanceWorlds.Get())
		m_pCBInstanceWorlds.BindVS(m_pContext, 8);
	if (m_pCBSkinnedInstMeta.Get())
		m_pCBSkinnedInstMeta.BindVSPS(m_pContext, 9);
}

bool CShaderManager::UploadSkinnedBonePalettes(const Matrix* pBonePalettes, UINT boneFloat4x4Count)
{
	if (!m_bMeshSkinnedInstAvailable || !m_pContext || !pBonePalettes || boneFloat4x4Count == 0)
		return false;

	// ~8MB staging — NOT full MOB_VS_INST_MAX_FRAME_BONES (32MB Map/Discard every
	// frame tanked empty-town FPS to ~20). Grow on demand when packs exceed this.
	static const UINT kMinBoneCapacity = 131072u;
	if (m_uSkinnedInstBoneCapacity == 0)
	{
		const UINT initial = (boneFloat4x4Count > kMinBoneCapacity)
			? (boneFloat4x4Count + boneFloat4x4Count / 4u + 256u)
			: kMinBoneCapacity;
		if (!CreateStructuredBuffer(sizeof(XMMATRIX), initial, true, m_skinnedInstBonePalettes))
		{
			TraceError("UploadSkinnedBonePalettes: initial bone palette buffer failed (%u)", initial);
			return false;
		}
		m_uSkinnedInstBoneCapacity = initial;
	}
	else if (boneFloat4x4Count > m_uSkinnedInstBoneCapacity)
	{
		ReleaseGpuBuffer(m_skinnedInstBonePalettes);
		// Grow with headroom so dense packs don't recreate every frame.
		const UINT growTo = boneFloat4x4Count + (boneFloat4x4Count / 4u) + 256u;
		if (!CreateStructuredBuffer(sizeof(XMMATRIX), growTo, true, m_skinnedInstBonePalettes))
		{
			TraceError("UploadSkinnedBonePalettes: bone palette buffer failed (%u)", boneFloat4x4Count);
			m_uSkinnedInstBoneCapacity = 0;
			return false;
		}
		m_uSkinnedInstBoneCapacity = growTo;
	}

	D3D11_MAPPED_SUBRESOURCE mapped{};
	if (FAILED(m_pContext->Map(m_skinnedInstBonePalettes.pBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
		return false;
	memcpy(mapped.pData, pBonePalettes, (size_t)boneFloat4x4Count * sizeof(XMMATRIX));
	m_pContext->Unmap(m_skinnedInstBonePalettes.pBuffer, 0);
	++m_uLastSkinnedInstBoneMapCount;

	SetVertexShaderResource(7, m_skinnedInstBonePalettes.pSRV);
	return true;
}

bool CShaderManager::BindSkinnedInstanceDraw(const Matrix* pWorlds, UINT instanceCount,
	UINT bonesPerPose, UINT paletteBase, bool sharedSinglePose, bool forceDiffuseOnly)
{
	if (!m_bMeshSkinnedInstAvailable || !m_pContext || !pWorlds)
		return false;
	if (instanceCount == 0 || instanceCount > (UINT)SKINNED_INST_MAX)
		return false;
	if (bonesPerPose == 0 || bonesPerPose > (UINT)MAX_BONES)
		bonesPerPose = (UINT)MAX_BONES;

	for (UINT i = 0; i < instanceCount; ++i)
		m_cbInstanceWorlds.instanceWorlds[i] = pWorlds[i];

	if (!m_pCBInstanceWorlds.Update(m_pContext, m_cbInstanceWorlds))
		return false;
	m_pCBInstanceWorlds.BindVS(m_pContext, 8);

	// PC VS_INST (!forceDiffuseOnly): drop sticky mob ForceDiffuse on PerObject CB.
	// mesh_skinned_ps gates chrome with vPBRParams.w < 0 / emissive.w < -0.5 even
	// when forceDiffuseOnlyMob==0 — left sash flat in-game (select OK).
	if (!forceDiffuseOnly && m_bMobForceDiffuseOnly)
		SetMobForceDiffuseOnly(false);
	else if (!forceDiffuseOnly)
	{
		if (m_cbPerObject.vPBRParams.w < 0.0f || m_cbPerObject.vEmissiveColor.w < -0.5f)
		{
			// Clear the kill-switch only. .z is sphere intensity — zeroing it
			// here left the sash flat even after ApplySpecular.
			if (m_cbPerObject.vPBRParams.w < 0.0f)
				m_cbPerObject.vPBRParams.w = 0.0f;
			if (m_cbPerObject.vEmissiveColor.w < -0.5f)
				m_cbPerObject.vEmissiveColor.w = 0.0f;
			m_bPerObjectDirty = true;
		}
	}

	m_cbSkinnedInstMeta.bonesPerPose = bonesPerPose;
	m_cbSkinnedInstMeta.sharedSinglePose = sharedSinglePose ? 1u : 0u;
	m_cbSkinnedInstMeta.forceDiffuseOnly = forceDiffuseOnly ? 1u : 0u;
	m_cbSkinnedInstMeta.paletteBase = paletteBase;
	if (!UploadSkinnedInstMeta())
		return false;
	m_pCBSkinnedInstMeta.BindVSPS(m_pContext, 9);

	if (m_skinnedInstBonePalettes.pSRV)
		SetVertexShaderResource(7, m_skinnedInstBonePalettes.pSRV);
	return true;
}

bool CShaderManager::UploadSkinnedInstanceBatch(const Matrix* pWorlds, UINT instanceCount,
	const Matrix* pBonePalettes, UINT boneFloat4x4Count,
	UINT bonesPerPose, bool sharedSinglePose, bool forceDiffuseOnly)
{
	if (!UploadSkinnedBonePalettes(pBonePalettes, boneFloat4x4Count))
		return false;
	return BindSkinnedInstanceDraw(pWorlds, instanceCount, bonesPerPose, 0u,
		sharedSinglePose, forceDiffuseOnly);
}

void CShaderManager::BeginGodRays()
{
	BindShader(SHADER_GODRAYS);
	m_pCBGodRays.BindPS(m_pContext, 0);
}

#ifdef ENABLE_BLOOM
void CShaderManager::BeginBloomBright()
{
	BindShader(SHADER_BLOOM_BRIGHT);
	m_pCBBloom.BindPS(m_pContext, 2);
}

void CShaderManager::BeginBloomBlur()
{
	BindShader(SHADER_BLOOM_BLUR);
	m_pCBBloom.BindPS(m_pContext, 2);
}

void CShaderManager::BeginBloomComposite()
{
	BindShader(SHADER_BLOOM_COMPOSITE);
}

void CShaderManager::SetBloomEnabled(bool bEnabled)
{
	m_bBloomEnabled = bEnabled;
	// PostFX gate (ms_bBloomEnabled) is set by ApplyRuntimeGraphicsSettings —
	// color grade can need the composite pass with bloom bright-pass OFF.
}

#endif

void CShaderManager::BeginMeshVTF()
{
	BindShader(SHADER_MESH_VTF);
	RestoreOpaqueMeshPipeline();
	SetCharacterShadowPass(false);
	RestoreShadowComparisonSampler();
}

void CShaderManager::BeginShadowVTF()
{
	BindShader(SHADER_SHADOW_VTF);
}

void CShaderManager::BeginSpeedTreeVTF()
{
	// Same as BeginSpeedTree: a stale enum skipped the bind after ASSAO had
	// replaced the vertex shader, and the branch mesh ran through the fullscreen VS.
	m_eCurrentShader = SHADER_NONE;
	BindShader(SHADER_SPEEDTREE_VTF);
	RestoreSpeedTreePipeline(false);
}
void CShaderManager::BeginSpeedTreeLeafVTF()
{
	m_eCurrentShader = SHADER_NONE;
	BindShader(SHADER_SPEEDTREE_LEAF_VTF);
	RestoreSpeedTreePipeline(true);
}

void CShaderManager::BeginMesh2TexVTF()
{
	BindShader(SHADER_MESH_2TEX_VTF);
	RestoreOpaqueMeshPipeline();
	SetCharacterShadowPass(false);
	RestoreShadowComparisonSampler();
}

void CShaderManager::BeginParticlePCT()
{
	// Bind only — blend/depth are set by FlyTrace / MSF / callers (reference DX11).
	BindShader(SHADER_PARTICLE_PCT);
}

void CShaderManager::BeginGrass()
{
	m_eCurrentShader = SHADER_NONE;
	BindShader(SHADER_GRASS);
	// BindShader ForceSets s2; keep explicit restore so grass never inherits
	// FlyTrace/ASSAO linear sampler (EXP orb screen split on High).
	RestoreShadowComparisonSampler();
}

void CShaderManager::BeginVegetation()
{
	m_eCurrentShader = SHADER_NONE;
	BindShader(SHADER_VEGETATION);
	BindSurfaceTune(); // v130
}

void CShaderManager::BeginVegetationWind()
{
	m_eCurrentShader = SHADER_NONE;
	BindShader(SHADER_VEGETATION_WIND);
	BindSurfaceTune();
}

void CShaderManager::BeginVegetationImpostor()
{
	m_eCurrentShader = SHADER_NONE;
	BindShader(SHADER_VEGETATION_IMPOSTOR);
	BindSurfaceTune();
}

void CShaderManager::BeginVegetationImpostorBake()
{
	m_eCurrentShader = SHADER_NONE;
	BindShader(SHADER_VEGETATION_IMPOSTOR_BAKE);
}

#ifdef ENABLE_ENTITY_OUTLINE
void CShaderManager::BeginOutlineMask()
{
	BindShader(SHADER_OUTLINE_MASK);
}
void CShaderManager::BeginOutlineMaskSkinned()
{
	BindShader(SHADER_OUTLINE_MASK_SKINNED);
	ID3D11Buffer* pSkinCB = m_pCBSkinning.Get();
	if (pSkinCB)
		m_pContext->VSSetConstantBuffers(3, 1, &pSkinCB);
}
void CShaderManager::BeginOutlineBlur()
{
	BindShader(SHADER_OUTLINE_BLUR);
}
void CShaderManager::BeginOutlineComposite()
{
	BindShader(SHADER_OUTLINE_COMPOSITE);
}
#endif

static inline bool ShaderManager_IsMeshPartShader(EShaderType t)
{
	return t == SHADER_MESH || t == SHADER_MESH_2TEX || t == SHADER_MESH_SKINNED;
}

void CShaderManager::End()
{
	if (!m_pContext)
		return;

	if (m_iMeshPartScope > 0 && ShaderManager_IsMeshPartShader(m_eCurrentShader))
	{
		// Deferred: the next part of the same actor usually re-binds this shader.
		m_eMeshPartEnded = m_eCurrentShader;
		m_eCurrentShader = SHADER_NONE;
		return;
	}

	m_eMeshPartEnded = SHADER_NONE;
	m_dx11Cache.SetVertexShader(nullptr);
	m_dx11Cache.SetPixelShader(nullptr);
	m_eCurrentShader = SHADER_NONE;
}

void CShaderManager::EndMeshPartScope()
{
	if (m_iMeshPartScope <= 0)
		return;
	if (--m_iMeshPartScope > 0)
		return;
	if (m_eMeshPartEnded != SHADER_NONE)
	{
		m_eMeshPartEnded = SHADER_NONE;
		if (m_pContext && m_eCurrentShader == SHADER_NONE)
		{
			m_dx11Cache.SetVertexShader(nullptr);
			m_dx11Cache.SetPixelShader(nullptr);
		}
	}
}

void CShaderManager::BindForInputLayout(EInputLayoutType type)
{
	// HUD pass must never keep PARTICLE / world shaders (black minimap / flat icons).
	if (m_bInterfacePass &&
		(type == INPUT_LAYOUT_PT || type == INPUT_LAYOUT_PDT ||
		 type == INPUT_LAYOUT_PDT2 || type == INPUT_LAYOUT_TRANSFORMED ||
		 type == INPUT_LAYOUT_PD))
	{
		// CRITICAL: SetPDTStream → SetInputLayout(PDT) hits this every bar draw.
		// Do NOT BeginUI() over SHADER_UI_GLASS — that wiped frost and left a
		// clear SRCALPHA bar (DRAW FROST OK logged before PDT upload).
#ifdef ENABLE_GLASS_TOOLTIP
		if (m_eCurrentShader == SHADER_UI_GLASS || m_bUIGlassDrawActive)
			return;
#endif
		if (m_eCurrentShader != SHADER_UI)
			BeginUI();
		return;
	}

	// Distant SpeedTree cards are PDT in world space — do not map them to UI.
	if ((type == INPUT_LAYOUT_PDT || type == INPUT_LAYOUT_PDT2) &&
		(m_eCurrentShader == SHADER_SPEEDTREE
			|| m_eCurrentShader == SHADER_SPEEDTREE_LEAF
			|| m_eCurrentShader == SHADER_SPEEDTREE_VTF
			|| m_eCurrentShader == SHADER_SPEEDTREE_LEAF_VTF))
	{
		BeginParticlePCT();
		SetParticleColor(0xFFFFFFFF);
		SetParticleColorOp(PARTICLE_COLOROP_SELECTARG1);
		RestoreSpeedTreePipeline(true);
		SetSamplerState(0, SAMPLER_MINFILTER, FILTER_LINEAR);
		SetSamplerState(0, SAMPLER_MAGFILTER, FILTER_LINEAR);
		SetSamplerState(0, SAMPLER_MIPFILTER, FILTER_LINEAR);
		return;
	}

	// Reference DX11: sticky program — once bound, keep it until End()/Begin*.
	if (m_eCurrentShader != SHADER_NONE)
		return;

	switch (type)
	{
	case INPUT_LAYOUT_TRANSFORMED:
		BeginUI();
		break;
	case INPUT_LAYOUT_PNT:
		BeginMesh();
		break;
	case INPUT_LAYOUT_SKINNED:
		BeginMeshSkinned();
		break;
	case INPUT_LAYOUT_PNT2:
		BeginMesh2Tex();
		break;
	case INPUT_LAYOUT_PN:
	case INPUT_LAYOUT_TERRAIN_HTP:
		BeginTerrain();
		break;
	case INPUT_LAYOUT_PD:
	case INPUT_LAYOUT_WATER:
		BeginWater();
		break;
	case INPUT_LAYOUT_PDT:
	case INPUT_LAYOUT_PDT2:
	default:
		BeginUI();
		break;
	case INPUT_LAYOUT_PT:
		BeginParticle();
		break;
	}
}

ID3D11InputLayout* CShaderManager::GetInputLayout(EShaderType type) const
{
	return (type >= 0 && type < SHADER_COUNT) ? m_Shaders[type].GetInputLayout() : nullptr;
}

// Per-Frame Updates
void CShaderManager::SetShadowCullPlanes(const float* pafPlanes4x4)
{
	if (!pafPlanes4x4)
	{
		m_bShadowCullActive = false;
		return;
	}

	memcpy(m_afShadowCullPlane, pafPlanes4x4, sizeof(m_afShadowCullPlane));
	m_bShadowCullActive = true;
}

bool CShaderManager::IsInShadowCull(float x, float y, float z, float fRadius) const
{
	if (!m_bShadowCullActive)
		return true;

	for (int i = 0; i < 4; ++i)
	{
		const float* p = m_afShadowCullPlane[i];
		if (p[0] * x + p[1] * y + p[2] * z + p[3] < -fRadius)
			return false;
	}

	return true;
}
void CShaderManager::SetShadowTextures(ID3D11ShaderResourceView* pBig, ID3D11ShaderResourceView* pLocal)
{
	if (!m_pContext)
		return;

	// Force rebind — BeginUI / water may have nulled GPU while cache still matched.
	m_dx11Cache.InvalidateShaderResourceSlots(2, 2);
	m_dx11Cache.SetShaderResource(2, pBig);
	m_dx11Cache.SetShaderResource(3, pLocal);
}

void CShaderManager::SetShadowMidFarTextures(ID3D11ShaderResourceView* pMid, ID3D11ShaderResourceView* pFar)
{
	if (!m_pContext)
		return;

	m_dx11Cache.InvalidateShaderResourceSlots(4, 2);
	m_dx11Cache.SetShaderResource(4, pMid);
	m_dx11Cache.SetShaderResource(5, pFar);
}
// Per-Object Updates
void CShaderManager::SetShaderResource(UINT slot, ID3D11ShaderResourceView* pSRV)
{
	if (!m_pContext)
		return;

	ID3D11ShaderResourceView* pActualSRV = pSRV;
	if (!pActualSRV && m_pActiveDefaultTextureSRV)
		pActualSRV = m_pActiveDefaultTextureSRV;

	m_dx11Cache.SetShaderResource(slot, pActualSRV);
}

void CShaderManager::SetShaderResourceNullable(UINT slot, ID3D11ShaderResourceView* pSRV)
{
	if (!m_pContext)
		return;
	m_dx11Cache.SetShaderResource(slot, pSRV);
}

void CShaderManager::SetVertexShaderResource(UINT slot, ID3D11ShaderResourceView* pSRV)
{
	if (!m_pContext)
		return;
	if (slot < 8)
		m_pBoundVSSRVs[slot] = pSRV;
	m_pContext->VSSetShaderResources(slot, 1, &pSRV);
}

ID3D11ShaderResourceView* CShaderManager::GetShaderResource(UINT slot) const
{
	return m_dx11Cache.GetShaderResource(slot);
}

void CShaderManager::SetDefaultTexture(UINT slot)
{
	if (!m_pContext)
		return;

	if (!m_pDefaultTextureSRV)
		return;

	m_dx11Cache.SetShaderResource(slot, m_pDefaultTextureSRV);
}

void CShaderManager::SetFlatNormalTexture(UINT slot)
{
	if (!m_pContext)
		return;

	if (!m_pFlatNormalTextureSRV)
		return;

	m_dx11Cache.SetShaderResource(slot, m_pFlatNormalTextureSRV);
}

void CShaderManager::OnFrameComplete()
{
	ValidateStateStack();

	++m_iFrameCount;

	if (m_iFrameCount == 15 && m_pActiveDefaultTextureSRV == m_pTransparentTextureSRV)
	{
		m_pActiveDefaultTextureSRV = m_pDefaultTextureSRV;
	}
}

//////////////////////////////////////////////////////////////////////////
// Multi-Light Support (Native DX11)
//////////////////////////////////////////////////////////////////////////
void CShaderManager::GetLight(UINT index, DX11Light* pLight) const
{
	if (index >= MAX_SHADER_LIGHTS || !pLight) return;
	*pLight = m_cbLighting.lights[index];
}
void CShaderManager::SetGlobalAmbient(const XMFLOAT4& color)
{
	m_cbLighting.globalAmbient = color;
	m_bLightingDirty = true;
}

void PendingRenderState::SetDefaults()
{
	bAlphaBlendEnable = false;
	srcBlend = D3D11_BLEND_SRC_ALPHA;
	destBlend = D3D11_BLEND_INV_SRC_ALPHA;
	blendOp = D3D11_BLEND_OP_ADD;
	srcBlendAlpha = D3D11_BLEND_ONE;
	destBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
	blendOpAlpha = D3D11_BLEND_OP_ADD;
	colorWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

	// Rasterizer state defaults
	fillMode = D3D11_FILL_SOLID;
	cullMode = D3D11_CULL_FRONT;  // Match game convention: CULL_FRONT culls CW (front) faces, keeps CCW visible
	bScissorEnable = false;
	bMultisampleEnable = false;
	bAntialiasedLineEnable = false;
	depthBias = 0;
	depthBiasClamp = 0.0f;
	slopeScaledDepthBias = 0.0f;
	bDepthClipEnable = true;

	// Depth stencil state defaults
	bDepthEnable = true;
	bDepthWriteEnable = true;
	depthFunc = D3D11_COMPARISON_LESS_EQUAL;
	bStencilEnable = false;
	stencilReadMask = 0xFF;
	stencilWriteMask = 0xFF;
}

void CShaderManager::SetPipelineState(EPipelineState state, DWORD value)
{
	PendingRenderState& rs = m_RenderState;
	bool& bBlendDirty = m_bBlendStateDirty;
	bool& bRasterDirty = m_bRasterizerStateDirty;
	bool& bDepthDirty = m_bDepthStencilStateDirty;

	switch (state)
	{
		// Blend states
	case PSTATE_BLENDENABLE:
	{ bool v = (value != 0); if (rs.bAlphaBlendEnable == v) return; rs.bAlphaBlendEnable = v; }
	bBlendDirty = true;
	break;
	case PSTATE_SRCBLEND:
	{
		DWORD v = value;
		if (v == 12) v = BLEND_SRCALPHA;
		else if (v == 13) v = BLEND_INVSRCALPHA;
		else if (v < 1 || v > 11) v = BLEND_SRCALPHA;
		if (rs.srcBlend == (D3D11_BLEND)v) return;
		rs.srcBlend = (D3D11_BLEND)v;
		bBlendDirty = true;
		break;
	}
	case PSTATE_DESTBLEND:
	{
		DWORD v = value;
		if (v == 12) v = BLEND_INVSRCALPHA;
		else if (v == 13) v = BLEND_SRCALPHA;
		else if (v < 1 || v > 11) v = BLEND_ONE;
		if (rs.destBlend == (D3D11_BLEND)v) return;
		rs.destBlend = (D3D11_BLEND)v;
		bBlendDirty = true;
		break;
	}
	case PSTATE_BLENDOP:
		if (rs.blendOp == (D3D11_BLEND_OP)value) return;
		rs.blendOp = (D3D11_BLEND_OP)value;
		bBlendDirty = true;
		break;
	case PSTATE_RTWRITEMASK:
		if (rs.colorWriteMask == (UINT8)value) return;
		rs.colorWriteMask = (UINT8)value;
		bBlendDirty = true;
		break;

		// Rasterizer states
	case PSTATE_FILLMODE:
		rs.fillMode = (value == FILL_WIREFRAME) ? D3D11_FILL_WIREFRAME : D3D11_FILL_SOLID;
		bRasterDirty = true;
		break;
	case PSTATE_CULLMODE:
	{
		D3D11_CULL_MODE newCull = rs.cullMode;
		switch (value)
		{
		case CULL_NONE: newCull = D3D11_CULL_NONE; break;
		case CULL_FRONT:   newCull = D3D11_CULL_FRONT; break;
		case CULL_BACK:  newCull = D3D11_CULL_BACK; break;
		}
		if (rs.cullMode == newCull) return;
		rs.cullMode = newCull;
	}
	bRasterDirty = true;
	break;
	case PSTATE_SCISSORENABLE:
	{ bool v = (value != 0); if (rs.bScissorEnable == v) return; rs.bScissorEnable = v; }
	bRasterDirty = true;
	break;
	case PSTATE_MULTISAMPLEENABLE:
	{ bool v = (value != 0); if (rs.bMultisampleEnable == v) return; rs.bMultisampleEnable = v; }
	bRasterDirty = true;
	break;
	case PSTATE_DEPTHBIAS:
		if (rs.depthBias == (INT)value) return;
		rs.depthBias = (INT)value;
		bRasterDirty = true;
		break;
	case PSTATE_SLOPESCALEDDEPTHBIAS:
	{ float v = *(float*)&value; if (rs.slopeScaledDepthBias == v) return; rs.slopeScaledDepthBias = v; }
	bRasterDirty = true;
	break;

	// Depth stencil states
	case PSTATE_DEPTHENABLE:
	{ bool v = (value != 0); if (rs.bDepthEnable == v) return; rs.bDepthEnable = v; }
	bDepthDirty = true;
	break;
	case PSTATE_DEPTHWRITEMASK:
	{ bool v = (value != 0); if (rs.bDepthWriteEnable == v) return; rs.bDepthWriteEnable = v; }
	bDepthDirty = true;
	break;
	case PSTATE_DEPTHFUNC:
		if (rs.depthFunc == (D3D11_COMPARISON_FUNC)value) return;
		rs.depthFunc = (D3D11_COMPARISON_FUNC)value;
		bDepthDirty = true;
		break;
	case PSTATE_STENCILENABLE:
	{ bool v = (value != 0); if (rs.bStencilEnable == v) return; rs.bStencilEnable = v; }
	bDepthDirty = true;
	break;
	case PSTATE_STENCILREADMASK:
		if (rs.stencilReadMask == (UINT8)value) return;
		rs.stencilReadMask = (UINT8)value;
		bDepthDirty = true;
		break;
	case PSTATE_STENCILWRITEMASK:
		if (rs.stencilWriteMask == (UINT8)value) return;
		rs.stencilWriteMask = (UINT8)value;
		bDepthDirty = true;
		break;
	default:
		break;
	}
}

DWORD CShaderManager::GetPipelineState(EPipelineState state)
{
	const PendingRenderState& rs = m_RenderState;

	switch (state)
	{
	case PSTATE_BLENDENABLE: return rs.bAlphaBlendEnable ? 1 : 0;
	case PSTATE_SRCBLEND: return (DWORD)rs.srcBlend;
	case PSTATE_DESTBLEND: return (DWORD)rs.destBlend;
	case PSTATE_BLENDOP: return (DWORD)rs.blendOp;
	case PSTATE_RTWRITEMASK: return rs.colorWriteMask;
	case PSTATE_FILLMODE: return (rs.fillMode == D3D11_FILL_WIREFRAME) ? FILL_WIREFRAME : FILL_SOLID;
	case PSTATE_CULLMODE:
		switch (rs.cullMode)
		{
		case D3D11_CULL_NONE: return CULL_NONE;
		case D3D11_CULL_FRONT: return CULL_FRONT;
		case D3D11_CULL_BACK: return CULL_BACK;
		}
		return CULL_NONE;
	case PSTATE_SCISSORENABLE: return rs.bScissorEnable ? 1 : 0;
	case PSTATE_MULTISAMPLEENABLE: return rs.bMultisampleEnable ? 1 : 0;
	case PSTATE_DEPTHENABLE: return rs.bDepthEnable ? 1 : 0;
	case PSTATE_DEPTHWRITEMASK: return rs.bDepthWriteEnable ? 1 : 0;
	case PSTATE_DEPTHFUNC: return (DWORD)rs.depthFunc;
	case PSTATE_STENCILENABLE: return rs.bStencilEnable ? 1 : 0;
	case PSTATE_STENCILREADMASK: return rs.stencilReadMask;
	case PSTATE_STENCILWRITEMASK: return rs.stencilWriteMask;
	default: return 0;
	}
}

//void CShaderManager::SavePipelineState(EPipelineState state, DWORD value)
//{
//	auto& savedStates = m_SavedRenderStates;
//	savedStates[state] = GetPipelineState(state);
//	SetPipelineState(state, value);
//}
//
//void CShaderManager::RestorePipelineState(EPipelineState state)
//{
//	auto& savedStates = m_SavedRenderStates;
//	auto it = savedStates.find(state);
//	if (it != savedStates.end())
//	{
//		SetPipelineState(state, it->second);
//		savedStates.erase(it);
//	}
//}

void CShaderManager::UpdateBlendState()
{
	bool& bDirty = m_bBlendStateDirty;
	if (!bDirty || !m_pContext || !m_pStateCache) return;

	const PendingRenderState& rs = m_RenderState;

	D3D11_BLEND_DESC desc = {};
	desc.RenderTarget[0].BlendEnable = rs.bAlphaBlendEnable;
	desc.RenderTarget[0].SrcBlend = rs.srcBlend;
	desc.RenderTarget[0].DestBlend = rs.destBlend;
	desc.RenderTarget[0].BlendOp = rs.blendOp;
	desc.RenderTarget[0].SrcBlendAlpha = rs.srcBlendAlpha;
	desc.RenderTarget[0].DestBlendAlpha = rs.destBlendAlpha;
	desc.RenderTarget[0].BlendOpAlpha = rs.blendOpAlpha;
	desc.RenderTarget[0].RenderTargetWriteMask = rs.colorWriteMask;

	ID3D11BlendState* pState = m_pStateCache->GetBlendState(desc);
	if (pState)
		m_dx11Cache.SetBlendState(pState);
	bDirty = false;
}

void CShaderManager::UpdateRasterizerState()
{
	bool& bDirty = m_bRasterizerStateDirty;
	if (!bDirty || !m_pContext || !m_pStateCache) return;

	const PendingRenderState& rs = m_RenderState;

	D3D11_RASTERIZER_DESC desc = {};
	desc.FillMode = rs.fillMode;
	desc.CullMode = rs.cullMode;
	desc.FrontCounterClockwise = FALSE;
	desc.DepthBias = rs.depthBias;
	desc.DepthBiasClamp = rs.depthBiasClamp;
	desc.SlopeScaledDepthBias = rs.slopeScaledDepthBias;
	desc.DepthClipEnable = rs.bDepthClipEnable;
	desc.ScissorEnable = rs.bScissorEnable;
	desc.MultisampleEnable = rs.bMultisampleEnable;
	desc.AntialiasedLineEnable = rs.bAntialiasedLineEnable;

	ID3D11RasterizerState* pState = m_pStateCache->GetRasterizerState(desc);
	if (pState)
		m_dx11Cache.SetRasterizerState(pState);
	bDirty = false;
}

void CShaderManager::UpdateDepthStencilState()
{
	bool& bDirty = m_bDepthStencilStateDirty;
	if (!bDirty || !m_pContext || !m_pStateCache) return;

	const PendingRenderState& rs = m_RenderState;

	D3D11_DEPTH_STENCIL_DESC desc = {};
	desc.DepthEnable = rs.bDepthEnable;
	desc.DepthWriteMask = rs.bDepthWriteEnable ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
	desc.DepthFunc = rs.depthFunc;
	desc.StencilEnable = rs.bStencilEnable;
	desc.StencilReadMask = rs.stencilReadMask;
	desc.StencilWriteMask = rs.stencilWriteMask;
	desc.FrontFace.StencilFailOp = D3D11_STENCIL_OP_KEEP;
	desc.FrontFace.StencilDepthFailOp = D3D11_STENCIL_OP_KEEP;
	desc.FrontFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
	desc.FrontFace.StencilFunc = D3D11_COMPARISON_ALWAYS;
	desc.BackFace = desc.FrontFace;

	ID3D11DepthStencilState* pState = m_pStateCache->GetDepthStencilState(desc);
	if (pState)
		m_dx11Cache.SetDepthStencilState(pState);
	bDirty = false;
}

void CShaderManager::CommitRenderState()
{
	UpdateBlendState();
	UpdateRasterizerState();
	UpdateDepthStencilState();
}


void CShaderManager::SetVertexBuffer(UINT stream, ID3D11Buffer* pBuffer, UINT stride, UINT offset)
{
	m_dx11Cache.SetVertexBuffer(stream, pBuffer, stride, offset);
}

void CShaderManager::SetIndexBuffer(ID3D11Buffer* pBuffer, DXGI_FORMAT format, UINT offset)
{
	m_dx11Cache.SetIndexBuffer(pBuffer, format, offset);
}

void CShaderManager::GetVertexBuffer(UINT stream, ID3D11Buffer** pBuffer, UINT* pStride, UINT* pOffset) const
{
	m_dx11Cache.GetVertexBuffer(stream, pBuffer, pStride, pOffset);
}

void CShaderManager::GetIndexBuffer(ID3D11Buffer** pBuffer, DXGI_FORMAT* pFormat, UINT* pOffset) const
{
	m_dx11Cache.GetIndexBuffer(pBuffer, pFormat, pOffset);
}

void CShaderManager::SetPrimitiveTopologyIfChanged(D3D11_PRIMITIVE_TOPOLOGY topology)
{
	m_dx11Cache.SetPrimitiveTopology(topology);
}

void CShaderManager::InvalidateIACache()
{
	m_dx11Cache.InvalidateIA();
	m_dx11Cache.InvalidateShaders();
	m_eCurrentShader = SHADER_NONE;
}

void CShaderManager::ResetPipelineAfter3DEffects()
{
	CSUnbindResources();
	UnbindPixelShaderResources();
	InvalidateIACache();
	SetReflectionClipZ(0.0f);
	SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SetParticleDestBlend(BLEND_INVSRCALPHA);
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	{
		const float fZero = 0.0f;
		DWORD dwZero = 0;
		memcpy(&dwZero, &fZero, sizeof(DWORD));
		SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, dwZero);
		SetPipelineState(PSTATE_DEPTHBIAS, 0);
	}
	SetParticleColorOp(PARTICLE_COLOROP_MODULATE);
	if (m_pContext)
		m_pContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	CGraphicBase::RestoreMainRenderTarget();
	{
		const D3D11_VIEWPORT& vp = CGraphicBase::GetViewport();
		if (vp.Width > 1.0f && vp.Height > 1.0f)
			SetViewportSize(vp.Width, vp.Height);
	}
	m_cbPerObject.vParticleParams.z = 0.0f;
	m_bPerObjectDirty = true;
	CommitRenderState();
}

static D3D11_PRIMITIVE_TOPOLOGY GetD3D11Topology(EPrimitiveTopology type)
{
	switch (type)
	{
	case TOPOLOGY_NONE:          return D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;  // Don't change topology
	case TOPOLOGY_POINTLIST:     return D3D11_PRIMITIVE_TOPOLOGY_POINTLIST;
	case TOPOLOGY_LINELIST:      return D3D11_PRIMITIVE_TOPOLOGY_LINELIST;
	case TOPOLOGY_LINESTRIP:     return D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP;
	case TOPOLOGY_TRIANGLELIST:  return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
	case TOPOLOGY_TRIANGLESTRIP: return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;
	default:               return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
	}
}

static UINT GetPrimitiveElementCount(EPrimitiveTopology type, UINT primitiveCount)
{
	switch (type)
	{
	case TOPOLOGY_NONE:          return primitiveCount * 4;  // Tessellation patches (4 control points each)
	case TOPOLOGY_POINTLIST:     return primitiveCount;
	case TOPOLOGY_LINELIST:      return primitiveCount * 2;
	case TOPOLOGY_LINESTRIP:     return primitiveCount + 1;
	case TOPOLOGY_TRIANGLELIST:  return primitiveCount * 3;
	case TOPOLOGY_TRIANGLESTRIP: return primitiveCount + 2;
	default:               return primitiveCount * 3;
	}
}


void CShaderManager::Draw(EPrimitiveTopology type, UINT startVertex, UINT primitiveCount)
{
	GFXPERF_SUBMIT_SCOPE(); // v118 submit-time overlay (perf_bench)
	if (!m_pContext) return;
	if (primitiveCount == 0) return;  // Prevent empty draws

	UINT vertexCount = GetPrimitiveElementCount(type, primitiveCount);
	if (vertexCount == 0) return;

	if (m_bInterfacePass && !CGraphicBase::IsHoldingOffscreenRenderTarget())
	{
		if (m_eCurrentShader == SHADER_PARTICLE || m_eCurrentShader == SHADER_PARTICLE_PCT)
		{
			FlyUiPoisonNoteBadUiDraw();
			FlyUiPoisonLog("BAD_UI_DRAW_STICKY_PARTICLE");
		}
		const DWORD dstBefore = GetPipelineState(PSTATE_DESTBLEND);
#ifdef ENABLE_GLASS_TOOLTIP
		const bool bGlass = (m_eCurrentShader == SHADER_UI_GLASS) || m_bUIGlassDrawActive;
#else
		const bool bGlass = false;
#endif
		// Keep caller's sampler (fonts set POINT). Re-BindShader only when not UI —
		// avoid stomping mid-batch state that dropped thin glyphs (F/1/I).
		if (m_eCurrentShader != SHADER_UI && !bGlass)
			BindShader(SHADER_UI);
		// w < 0 is mob ForceDiffuse gate — never promote to 1.0 mid-frame.
		if (!m_bMobForceDiffuseOnly
			&& m_cbPerObject.vEmissiveColor.w >= 0.0f
			&& m_cbPerObject.vEmissiveColor.w < 0.5f)
		{
			m_cbPerObject.vEmissiveColor.w = 1.0f;
			m_bPerObjectDirty = true;
			ApplyLockedInterfaceViewProj();
		}
		// Do NOT clear MaterialParams here — minimap needs w=1 for circular mask.
		// Frost glass: keep opaque replace. Normal UI: standard alpha blend.
		if (bGlass)
		{
			// Re-assert glass PS + backdrop every draw — Draw() used to stomp blend
			// to SRCALPHA and any mid-path BindShader(UI) would leave a clear bar.
			if (m_eCurrentShader != SHADER_UI_GLASS)
				BindShader(SHADER_UI_GLASS);
			if (ID3D11ShaderResourceView* pGlass = CGraphicBase::GetUIGlassCopySRV())
				SetShaderResourceNullable(0, pGlass);
			if (m_pSamplerLinear)
			{
				m_dx11Cache.ForceSetSampler(0, m_pSamplerLinear);
				m_dx11Cache.ForceSetSampler(1, m_pSamplerLinear);
			}
			SetPipelineState(PSTATE_SRCBLEND, BLEND_ONE);
			SetPipelineState(PSTATE_DESTBLEND, BLEND_ZERO);
			SetParticleDestBlend(BLEND_ZERO);
			static bool s_loggedGlassDraw = false;
			if (!s_loggedGlassDraw)
			{
				//TraceError("UIGlass: Draw() glass path sh=%d ONE/ZERO + backdrop rebound",
				//	(int)m_eCurrentShader);
				s_loggedGlassDraw = true;
			}
		}
		else
		{
			SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
			SetParticleDestBlend(BLEND_INVSRCALPHA);
			SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		}
		SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
		SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
		if (!bGlass && dstBefore == BLEND_ONE && s_flyUiAlive > 0)
			FlyUiPoisonLog("BAD_UI_DSTBLEND_ONE_FIXED");
	}

	CommitRenderState();
	CommitChanges();

	SetPrimitiveTopologyIfChanged(GetD3D11Topology(type));
	m_pContext->Draw(vertexCount, startVertex);
	IncrementGlobalDrawCount(primitiveCount);
}

#ifdef ENABLE_GLASS_TOOLTIP
void CShaderManager::DrawUIGlass(EPrimitiveTopology type, UINT startVertex, UINT primitiveCount)
{
	GFXPERF_SUBMIT_SCOPE(); // v118 submit-time overlay (perf_bench)
	if (!m_pContext || primitiveCount == 0)
		return;

	const UINT vertexCount = GetPrimitiveElementCount(type, primitiveCount);
	if (vertexCount == 0)
		return;

	// Dedicated path: never enter Draw()'s interface SRCALPHA override.
	m_eCurrentShader = SHADER_NONE;
	BindShader(SHADER_UI_GLASS);
	if (m_eCurrentShader != SHADER_UI_GLASS)
	{
		//TraceError("UIGlass: DrawUIGlass bind failed cur=%d", (int)m_eCurrentShader);
		m_bUIGlassDrawActive = false;
		return;
	}
	m_bUIGlassDrawActive = true;

	if (ID3D11ShaderResourceView* pGlass = CGraphicBase::GetUIGlassCopySRV())
		SetShaderResourceNullable(0, pGlass);

	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SetPipelineState(PSTATE_SRCBLEND, BLEND_ONE);
	SetPipelineState(PSTATE_DESTBLEND, BLEND_ZERO);
	SetPipelineState(PSTATE_STENCILENABLE, FALSE);
	SetPipelineState(PSTATE_SCISSORENABLE, FALSE);
	SetParticleDestBlend(BLEND_ZERO);

	if (m_pSamplerLinear)
	{
		m_dx11Cache.ForceSetSampler(0, m_pSamplerLinear);
		m_dx11Cache.ForceSetSampler(1, m_pSamplerLinear);
	}

	ApplyLockedInterfaceViewProj();
	ApplyInterfaceWorldFromState();
	CommitRenderState();
	CommitChanges();

	SetPrimitiveTopologyIfChanged(GetD3D11Topology(type));
	m_pContext->Draw(vertexCount, startVertex);
	IncrementGlobalDrawCount(primitiveCount);

	static bool s_once = false;
	if (!s_once)
	{
		//TraceError("UIGlass: DrawUIGlass RAW OK (bypassed Draw interface stomp)");
		s_once = true;
	}
}
#endif

void CShaderManager::DrawIndexed(EPrimitiveTopology type, UINT minIndex, UINT numVertices, UINT startIndex, UINT primitiveCount, INT baseVertex)
{
	GFXPERF_SUBMIT_SCOPE(); // v118 submit-time overlay (perf_bench)
	if (!m_pContext)
	{
		TraceError("DrawIndexed: Context is NULL!");
		return;
	}
	if (primitiveCount == 0) return;  // Prevent empty draws

	if (m_bInterfacePass && !CGraphicBase::IsHoldingOffscreenRenderTarget())
	{
		if (m_eCurrentShader == SHADER_PARTICLE || m_eCurrentShader == SHADER_PARTICLE_PCT)
		{
			FlyUiPoisonNoteBadUiDraw();
			FlyUiPoisonLog("BAD_UI_INDEXED_STICKY_PARTICLE");
		}
		const DWORD dstBefore = GetPipelineState(PSTATE_DESTBLEND);
#ifdef ENABLE_GLASS_TOOLTIP
		const bool bGlass = (m_eCurrentShader == SHADER_UI_GLASS) || m_bUIGlassDrawActive;
#else
		const bool bGlass = false;
#endif
		// Keep LINEAR sampler from text — do not re-BindShader(UI)/POINT every batch.
		if (m_eCurrentShader != SHADER_UI && !bGlass)
			BindShader(SHADER_UI);
		// w < 0 is mob ForceDiffuse gate — never promote to 1.0 mid-frame.
		if (!m_bMobForceDiffuseOnly
			&& m_cbPerObject.vEmissiveColor.w >= 0.0f
			&& m_cbPerObject.vEmissiveColor.w < 0.5f)
		{
			m_cbPerObject.vEmissiveColor.w = 1.0f;
			m_bPerObjectDirty = true;
			ApplyLockedInterfaceViewProj();
		}
		// Do NOT SetMaterialParams(0,0,0,0) — kills MiniMap circular mask (w=1)
		// and splatters terrain atlas as a giant map on the HUD.
		if (bGlass)
		{
			SetPipelineState(PSTATE_SRCBLEND, BLEND_ONE);
			SetPipelineState(PSTATE_DESTBLEND, BLEND_ZERO);
			SetParticleDestBlend(BLEND_ZERO);
		}
		else
		{
			SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
			SetParticleDestBlend(BLEND_INVSRCALPHA);
			SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		}
		SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
		SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
		if (!bGlass && dstBefore == BLEND_ONE && s_flyUiAlive > 0)
			FlyUiPoisonLog("BAD_UI_INDEXED_DSTBLEND_ONE");
	}
	else if (m_eCurrentShader == SHADER_NONE)
	{
		if (m_CurrentInputLayout == INPUT_LAYOUT_SKINNED)
			BeginMeshSkinned();
		else if (m_CurrentInputLayout == INPUT_LAYOUT_PNT || m_CurrentInputLayout == INPUT_LAYOUT_PNT2)
			BeginMesh();
	}

	CommitRenderState();
	CommitChanges();

	{
		UINT indexCount = GetPrimitiveElementCount(type, primitiveCount);
		if (indexCount == 0) return;
		if (type != TOPOLOGY_NONE)
			SetPrimitiveTopologyIfChanged(GetD3D11Topology(type));
		m_pContext->DrawIndexed(indexCount, startIndex, baseVertex);
	}
	IncrementGlobalDrawCount(primitiveCount);
}

void CShaderManager::DrawIndexedInstanced(EPrimitiveTopology type, UINT indexCountPerInstance, UINT instanceCount, UINT startIndex, INT baseVertex, UINT startInstance)
{
	GFXPERF_SUBMIT_SCOPE(); // v118 submit-time overlay (perf_bench)
	if (!m_pContext || instanceCount == 0 || indexCountPerInstance == 0) return;

	EShaderType eActiveShader = m_eCurrentShader;
	if (eActiveShader == SHADER_NONE)
	{
		TraceError("DrawIndexedInstanced: No shader bound!");
		return;
	}

	// PC chrome: only clear ForceDiffuse kill-switch. Do NOT inject p.z / specular
	// color here — that forced fake chrome on diffuse hair/horse tris and made
	// weapon/sash specular strobe every DrawIndexedInstanced.
	if (m_eCurrentShader == SHADER_MESH_SKINNED_INST && m_pCBSkinnedInstMeta.Get())
	{
		m_cbSkinnedInstMeta.forceDiffuseOnly = m_bMobForceDiffuseOnly ? 1u : 0u;
		if (!m_bMobForceDiffuseOnly)
		{
			if (m_cbPerObject.vPBRParams.w < 0.0f)
				m_cbPerObject.vPBRParams.w = 0.0f;
			if (m_cbPerObject.vEmissiveColor.w < -0.5f)
				m_cbPerObject.vEmissiveColor.w = 0.0f;
			m_bPerObjectDirty = true;
		}
		if (UploadSkinnedInstMeta())
			m_pCBSkinnedInstMeta.BindVSPS(m_pContext, 9);
	}

	CommitRenderState();
	CommitChanges();

	for (UINT vsSlot = 0; vsSlot < 8; ++vsSlot)
	{
		if (m_pBoundVSSRVs[vsSlot])
			m_pContext->VSSetShaderResources(vsSlot, 1, &m_pBoundVSSRVs[vsSlot]);
	}

	if (type != TOPOLOGY_NONE)
		SetPrimitiveTopologyIfChanged(GetD3D11Topology(type));

	m_pContext->DrawIndexedInstanced(indexCountPerInstance, instanceCount, startIndex, baseVertex, startInstance);
	// Approximate tris for triangle lists (common for grass/instancing)
	UINT approxPrims = (indexCountPerInstance / 3) * instanceCount;
	if (approxPrims == 0)
		approxPrims = instanceCount;
	IncrementGlobalDrawCount(approxPrims);
}

void CShaderManager::DrawIndexedInstancedIndirect(EPrimitiveTopology type, ID3D11Buffer* pArgs, UINT argsOffset)
{
	GFXPERF_SUBMIT_SCOPE(); // v118 submit-time overlay (perf_bench)
	if (!m_pContext || !pArgs)
		return;
	if (m_eCurrentShader == SHADER_NONE)
	{
		TraceError("DrawIndexedInstancedIndirect: No shader bound!");
		return;
	}
	CommitRenderState();
	CommitChanges();
	for (UINT vsSlot = 0; vsSlot < 8; ++vsSlot)
	{
		if (m_pBoundVSSRVs[vsSlot])
			m_pContext->VSSetShaderResources(vsSlot, 1, &m_pBoundVSSRVs[vsSlot]);
	}
	if (type != TOPOLOGY_NONE)
		SetPrimitiveTopologyIfChanged(GetD3D11Topology(type));
	m_pContext->DrawIndexedInstancedIndirect(pArgs, argsOffset);
	IncrementGlobalDrawCount(1); // instance count lives on the GPU
}

void CShaderManager::DrawInstanced(EPrimitiveTopology type, UINT vertexCountPerInstance, UINT instanceCount, UINT startVertex, UINT startInstance)
{
	GFXPERF_SUBMIT_SCOPE(); // v118 submit-time overlay (perf_bench)
	if (!m_pContext || instanceCount == 0 || vertexCountPerInstance == 0) return;

	EShaderType eActiveShader = m_eCurrentShader;
	if (eActiveShader == SHADER_NONE)
	{
		TraceError("DrawInstanced: No shader bound!");
		return;
	}

	CommitRenderState();
	CommitChanges();

	if (type != TOPOLOGY_NONE)
		SetPrimitiveTopologyIfChanged(GetD3D11Topology(type));

	m_pContext->DrawInstanced(vertexCountPerInstance, instanceCount, startVertex, startInstance);
	UINT approxPrims = (vertexCountPerInstance / 3) * instanceCount;
	if (approxPrims == 0)
		approxPrims = instanceCount;
	IncrementGlobalDrawCount(approxPrims);
}

bool CShaderManager::CreateDynamicBuffers()
{
	D3D11_BUFFER_DESC vbDesc = {};
	vbDesc.ByteWidth = DYNAMIC_VB_SIZE;
	vbDesc.Usage = D3D11_USAGE_DYNAMIC;
	vbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	vbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

	if (FAILED(m_pDevice->CreateBuffer(&vbDesc, nullptr, &m_pDynamicVertexBuffer)))
		return false;

	D3D11_BUFFER_DESC ibDesc = {};
	ibDesc.ByteWidth = DYNAMIC_IB_SIZE;
	ibDesc.Usage = D3D11_USAGE_DYNAMIC;
	ibDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
	ibDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

	if (FAILED(m_pDevice->CreateBuffer(&ibDesc, nullptr, &m_pDynamicIndexBuffer)))
		return false;

	// Initialize ring buffer tracking
	m_dwDynamicVBOffset = 0;
	m_dwDynamicIBOffset = 0;

	return true;
}

void CShaderManager::ResetDynamicBuffers()
{
	// Called at frame start to reset ring buffer positions
	m_dwDynamicVBOffset = 0;
	m_dwDynamicIBOffset = 0;
	m_dwSkinningPoolIndex = 0;

	// Per-frame constants once here (not in CommitChanges per draw).
	{
		// Shader clock = seconds since CLIENT start, wrapped every 16384 s (~4.5 h).
		// It was GetTickCount()*0.001 = seconds since WINDOWS boot: after a few days
		// of uptime the float lost its fraction (2 days: 16 ms steps, 10 days: 62 ms),
		// so water / grass / wind / sky scrolled in visible steps and UV phases
		// "jumped" (water texture looked like it reset). 16384 keeps 1 ms precision.
		static const ULONGLONG s_ullShaderClock0 = GetTickCount64();
		const ULONGLONG ullMs = (GetTickCount64() - s_ullShaderClock0) % 16384000ull;
		const float fNow = (float)ullMs * 0.001f;
		if (fabsf(m_cbPerFrame.vTime.x - fNow) > 0.00005f)
		{
			const float fDelta = fNow - m_cbPerFrame.vTime.x;
			m_cbPerFrame.vTime.y = (fDelta > 0.0f && fDelta < 1.0f) ? fDelta : 0.0f;
			m_cbPerFrame.vTime.x = fNow;
			m_bPerFrameDirty = true;
		}
	}
	{
		CCamera* pCam = CCameraManager::Instance().GetCurrentCamera();
		if (pCam)
		{
			const Vector3& eye = pCam->GetEye();
			const float dx = eye.x - m_cbPerFrame.vCameraPos.x;
			const float dy = eye.y - m_cbPerFrame.vCameraPos.y;
			const float dz = eye.z - m_cbPerFrame.vCameraPos.z;
			if ((dx * dx + dy * dy + dz * dz) > 0.01f)
			{
				m_cbPerFrame.vCameraPos.x = eye.x;
				m_cbPerFrame.vCameraPos.y = eye.y;
				m_cbPerFrame.vCameraPos.z = eye.z;
				m_bPerFrameDirty = true;
			}
		}
	}
}

void CShaderManager::DrawDynamic(EPrimitiveTopology type, UINT primitiveCount, const void* pVertexData, UINT stride)
{
	GFXPERF_SUBMIT_SCOPE(); // v118 submit-time overlay (perf_bench)
	if (!m_pContext || !pVertexData) return;
	if (stride == 0 || primitiveCount == 0) return;  // Prevent division by zero and empty draws

	if (primitiveCount > DYNAMIC_VB_SIZE)
		return;
	UINT vertexCount = GetPrimitiveElementCount(type, primitiveCount);
	if (vertexCount == 0 || vertexCount > DYNAMIC_VB_SIZE / stride)
		return;

	if (m_bInterfacePass && !CGraphicBase::IsHoldingOffscreenRenderTarget())
	{
		if (m_eCurrentShader != SHADER_UI)
			BindShader(SHADER_UI);
		// w < 0 is mob ForceDiffuse gate — never promote to 1.0 mid-frame.
		if (!m_bMobForceDiffuseOnly
			&& m_cbPerObject.vEmissiveColor.w >= 0.0f
			&& m_cbPerObject.vEmissiveColor.w < 0.5f)
		{
			m_cbPerObject.vEmissiveColor.w = 1.0f;
			m_bPerObjectDirty = true;
			ApplyLockedInterfaceViewProj();
		}
		SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
		SetParticleDestBlend(BLEND_INVSRCALPHA);
		SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
		SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	}
	else if (m_eCurrentShader == SHADER_NONE)
	{
		// Reference DX11: NEVER auto-BeginParticle from stride — that re-poisoned
		// HUD after End() (particle_ps + ADD blend → black UI while FLY_EXP active).
		BeginUI();
	}

	UINT dataSize = vertexCount * stride;

	// Select per-thread or shared dynamic buffer
	ID3D11Buffer*& pDynVB = m_pDynamicVertexBuffer;
	DWORD& dwVBOff = m_dwDynamicVBOffset;

	if (!pDynVB) return;

	// D3D11: IASetVertexBuffers offset trebuie multiplu de stride (24 UI vs 20 bloom/godrays).
	UINT bufferOffset = dwVBOff;
	UINT rem = bufferOffset % stride;
	if (rem)
		bufferOffset += stride - rem;

	D3D11_MAP mapType = D3D11_MAP_WRITE_NO_OVERWRITE;

	if (dwVBOff == 0 || bufferOffset + dataSize > DYNAMIC_VB_SIZE)
	{
		mapType = D3D11_MAP_WRITE_DISCARD;
		bufferOffset = 0;
	}

	D3D11_MAPPED_SUBRESOURCE mapped;
	HRESULT hr = m_pContext->Map(pDynVB, 0, mapType, 0, &mapped);
	if (SUCCEEDED(hr))
	{
		memcpy((BYTE*)mapped.pData + bufferOffset, pVertexData, dataSize);
		m_pContext->Unmap(pDynVB, 0);
	}
	else
	{
		TraceError("DrawDynamic: Failed to map vertex buffer (hr=0x%08X, size=%d, offset=%d)", hr, dataSize, bufferOffset);
		return;
	}

	// Update offset for next call
	dwVBOff = bufferOffset + dataSize;

	SetVertexBuffer(0, pDynVB, stride, bufferOffset);

	CommitRenderState();
	CommitChanges();

	// PostFX CBs live on b2 (or b0 for godrays/ssao). CommitChanges must not leave
	// PerFrame masquerading as bloom — that caused fullscreen "fog on HUD".
	switch (m_eCurrentShader)
	{
#ifdef ENABLE_BLOOM
	case SHADER_BLOOM_BRIGHT:
	case SHADER_BLOOM_BLUR:
	case SHADER_BLOOM_COMPOSITE:
		m_pCBBloom.BindPS(m_pContext, 2);
		break;
#endif
#ifdef ENABLE_GODRAYS
	case SHADER_GODRAYS:
		m_pCBGodRays.BindPS(m_pContext, 0);
		break;
#endif
	case SHADER_SMAA_EDGE:
	case SHADER_SMAA_BLEND:
		m_pCBAA.BindPS(m_pContext, 2);
		break;
	case SHADER_DOF_GENERATE:
	case SHADER_DOF_DILATE_FAR:
	case SHADER_DOF_BLUR_FAR:
	case SHADER_DOF_BLUR_NEAR:
	case SHADER_DOF_APPLY:
		m_pCBDoF.BindPS(m_pContext, 2);
		break;
	default:
		break;
	}

	SetPrimitiveTopologyIfChanged(GetD3D11Topology(type));
	m_pContext->Draw(vertexCount, 0);
	IncrementGlobalDrawCount(primitiveCount);
}

//--------------------------------------------------------------------
// Batched Rendering Support
//--------------------------------------------------------------------
bool CShaderManager::MapDynamicVB(UINT requiredBytes, MappedDynamicVB& outMapped)
{
	if (!m_pContext) return false;

	ID3D11Buffer*& pDynVB = m_pDynamicVertexBuffer;
	DWORD& dwVBOff = m_dwDynamicVBOffset;

	if (!pDynVB || requiredBytes > DYNAMIC_VB_SIZE) return false;

	D3D11_MAP mapType = D3D11_MAP_WRITE_NO_OVERWRITE;
	UINT bufferOffset = dwVBOff;

	if (dwVBOff == 0 || dwVBOff + requiredBytes > DYNAMIC_VB_SIZE)
	{
		mapType = D3D11_MAP_WRITE_DISCARD;
		bufferOffset = 0;
	}

	D3D11_MAPPED_SUBRESOURCE mapped;
	if (FAILED(m_pContext->Map(pDynVB, 0, mapType, 0, &mapped)))
		return false;

	dwVBOff = bufferOffset;
	outMapped.pData = (BYTE*)mapped.pData + bufferOffset;
	outMapped.byteOffset = bufferOffset;
	outMapped.maxBytes = DYNAMIC_VB_SIZE - bufferOffset;
	return true;
}

void CShaderManager::UnmapDynamicVB()
{
	ID3D11Buffer*& pDynVB = m_pDynamicVertexBuffer;
	if (pDynVB && m_pContext)
		m_pContext->Unmap(pDynVB, 0);
}

void CShaderManager::AdvanceDynamicVBOffset(UINT bytesUsed)
{
	DWORD& dwVBOff = m_dwDynamicVBOffset;
	dwVBOff += bytesUsed;
}

void CShaderManager::DrawBatchedQuads(UINT stride, UINT vbByteOffset, UINT firstQuad, UINT quadCount)
{
	GFXPERF_SUBMIT_SCOPE(); // v118 submit-time overlay (perf_bench)
	if (!m_pContext || quadCount == 0) return;

	ID3D11Buffer*& pDynVB = m_pDynamicVertexBuffer;
	if (!pDynVB) return;

	SetVertexBuffer(0, pDynVB, stride, vbByteOffset);

	CommitRenderState();
	CommitChanges();

	SetPrimitiveTopologyIfChanged(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	m_pContext->DrawIndexed(quadCount * 6, firstQuad * 6, 0);
	IncrementGlobalDrawCount(quadCount * 2);
}

void CShaderManager::DrawIndexedDynamic(EPrimitiveTopology type, UINT minIndex, UINT numVertices, UINT primitiveCount, const void* pIndexData, DXGI_FORMAT indexFormat, const void* pVertexData, UINT stride)
{
	GFXPERF_SUBMIT_SCOPE(); // v118 submit-time overlay (perf_bench)
	if (!m_pContext || !pVertexData || !pIndexData) return;
	if (stride == 0 || primitiveCount == 0 || numVertices == 0) return;  // Prevent division by zero and empty draws

	if (primitiveCount > DYNAMIC_IB_SIZE)
		return;
	UINT indexCount = GetPrimitiveElementCount(type, primitiveCount);
	if (indexCount == 0) return;

	EShaderType eActiveShader = m_eCurrentShader;
	if (eActiveShader == SHADER_NONE)
	{
		BeginUI();
	}

	UINT indexSize = (indexFormat == DXGI_FORMAT_R32_UINT) ? 4 : 2;
	if (indexCount > DYNAMIC_IB_SIZE / indexSize || numVertices > DYNAMIC_VB_SIZE / stride)
		return;
	UINT indexDataSize = indexCount * indexSize;
	UINT vertexDataSize = numVertices * stride;

	// Select per-thread or shared dynamic buffers
	ID3D11Buffer*& pDynVB = m_pDynamicVertexBuffer;
	ID3D11Buffer*& pDynIB = m_pDynamicIndexBuffer;
	DWORD& dwVBOff = m_dwDynamicVBOffset;
	DWORD& dwIBOff = m_dwDynamicIBOffset;

	if (!pDynVB || !pDynIB) return;

	// Determine if we need to discard
	const bool bNeedVBDiscard = dwVBOff == 0 || (dwVBOff + vertexDataSize > DYNAMIC_VB_SIZE);
	const UINT alignedIBOffset = (dwIBOff + indexSize - 1) & ~(indexSize - 1);
	const bool bNeedIBDiscard = dwIBOff == 0 || alignedIBOffset + indexDataSize > DYNAMIC_IB_SIZE;

	// Track offsets
	UINT vbOffset = bNeedVBDiscard ? 0 : dwVBOff;
	UINT ibOffset = bNeedIBDiscard ? 0 : alignedIBOffset;

	// Map vertex buffer
	D3D11_MAP vbMapType = bNeedVBDiscard ? D3D11_MAP_WRITE_DISCARD : D3D11_MAP_WRITE_NO_OVERWRITE;
	D3D11_MAPPED_SUBRESOURCE mapped;
	HRESULT hr = m_pContext->Map(pDynVB, 0, vbMapType, 0, &mapped);
	if (SUCCEEDED(hr))
	{
		memcpy((BYTE*)mapped.pData + vbOffset, pVertexData, vertexDataSize);
		m_pContext->Unmap(pDynVB, 0);
	}
	else
	{
		TraceError("DrawIndexedDynamic: Failed to map vertex buffer (hr=0x%08X, size=%d, offset=%d)", hr, vertexDataSize, vbOffset);
		return;
	}

	// Map index buffer
	D3D11_MAP ibMapType = bNeedIBDiscard ? D3D11_MAP_WRITE_DISCARD : D3D11_MAP_WRITE_NO_OVERWRITE;
	hr = m_pContext->Map(pDynIB, 0, ibMapType, 0, &mapped);
	if (SUCCEEDED(hr))
	{
		memcpy((BYTE*)mapped.pData + ibOffset, pIndexData, indexDataSize);
		m_pContext->Unmap(pDynIB, 0);
	}
	else
	{
		TraceError("DrawIndexedDynamic: Failed to map index buffer (hr=0x%08X, size=%d, offset=%d)", hr, indexDataSize, ibOffset);
		return;
	}

	// Update offsets for next call
	dwVBOff = vbOffset + vertexDataSize;
	dwIBOff = ibOffset + indexDataSize;

	SetVertexBuffer(0, pDynVB, stride, vbOffset);
	SetIndexBuffer(pDynIB, indexFormat, ibOffset);

	CommitRenderState();
	CommitChanges();

	SetPrimitiveTopologyIfChanged(GetD3D11Topology(type));
	m_pContext->DrawIndexed(indexCount, 0, (INT)minIndex);
	IncrementGlobalDrawCount(primitiveCount);
}

void CShaderManager::SetMatrix(EMatrixSlot state, const Matrix* pMatrix)
{
	if (!pMatrix) return;

	if (state < MAX_TRANSFORMS)
	{
		m_Matrices[state] = *pMatrix;
	}
	else
	{
		return;
	}

	// Sync with shader constant buffers
	if (state == MATRIX_WORLD)
	{
		SetWorldMatrix(pMatrix);
	}
	else if (state == MATRIX_VIEW || state == MATRIX_PROJECTION)
	{
		SetViewProjection(&m_Matrices[MATRIX_VIEW], &m_Matrices[MATRIX_PROJECTION]);
		// vCameraPos is also sampled once at Present. Sky shaders subtract it from
		// the dome, so it must match the view that is about to draw — not whichever
		// camera was current when the previous frame was presented.
		if (state == MATRIX_VIEW)
		{
			Matrix matInvView;
			MatrixInverse(&matInvView, nullptr, pMatrix);
			Vector3 eye(matInvView._41, matInvView._42, matInvView._43);
			SetCameraPosition(&eye);
		}
	}
	else if (state == MATRIX_TEXTURE0)
	{
		SetTextureMatrix(0, pMatrix);
	}
	else if (state == MATRIX_TEXTURE1)
	{
		SetTextureMatrix(1, pMatrix);
	}
}

void CShaderManager::GetMatrix(EMatrixSlot state, Matrix* pMatrix)
{
	if (!pMatrix) return;

	if (state < MAX_TRANSFORMS)
	{
		*pMatrix = m_Matrices[state];
	}
}

void CShaderManager::SetInputLayout(EInputLayoutType type)
{
	m_CurrentInputLayout = type;
	BindForInputLayout(type);
}

void CShaderManager::SetInputLayout(ID3D11InputLayout* pLayout)
{
	if (!pLayout)
		return;

	m_dx11Cache.SetInputLayout(pLayout);
}

//--------------------------------------------------------------------
// Sampler State Management
//--------------------------------------------------------------------

void CShaderManager::SetSamplerState(UINT slot, ESamplerState state, DWORD value)
{
	if (slot >= MAX_SAMPLER_SLOTS || !m_pContext) return;

	// Slot 2 is reserved for shadow comparison sampler (SampleCmp).
	// Anisotropic/linear overwrite here crashes nvwgf2um.dll on preset switches.
	if (slot == 2)
	{
		if (m_pSamplerShadowCmp)
			m_dx11Cache.ForceSetSampler(2, m_pSamplerShadowCmp);
		return;
	}

	// Use thread-local sampler state on worker threads
	SamplerSlotState* pSlotStates = m_SamplerStates;

	// Store the state value
	switch (state)
	{
	case SAMPLER_MINFILTER: pSlotStates[slot].minFilter = value; break;
	case SAMPLER_MAGFILTER: pSlotStates[slot].magFilter = value; break;
	case SAMPLER_MIPFILTER: pSlotStates[slot].mipFilter = value; break;
	case SAMPLER_ADDRESSU:  pSlotStates[slot].addressU = value; break;
	case SAMPLER_ADDRESSV:
		pSlotStates[slot].addressV = value;
		break;
	case SAMPLER_ADDRESSW:
		pSlotStates[slot].addressW = value;
		break;
	case SAMPLER_MAXANISOTROPY:
		pSlotStates[slot].maxAnisotropy = value;
		break;
	default:
		return;
	}

	// Create and set sampler state
	if (m_pStateCache)
	{
		D3D11_SAMPLER_DESC desc = {};
		desc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;  // Default
		desc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
		desc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
		desc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
		desc.MipLODBias = 0.0f;
		desc.MaxAnisotropy = 1;
		desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
		desc.MinLOD = 0;
		desc.MaxLOD = D3D11_FLOAT32_MAX;
		desc.BorderColor[0] = 1.0f;
		desc.BorderColor[1] = 1.0f;
		desc.BorderColor[2] = 1.0f;
		desc.BorderColor[3] = 1.0f;

		// Apply stored state
		bool bMinPoint = (pSlotStates[slot].minFilter == FILTER_POINT);
		bool bMagPoint = (pSlotStates[slot].magFilter == FILTER_POINT);
		bool bMipNone = (pSlotStates[slot].mipFilter == FILTER_NONE);

		if (bMinPoint && bMagPoint)
			desc.Filter = bMipNone ? D3D11_FILTER_MIN_MAG_POINT_MIP_LINEAR : D3D11_FILTER_MIN_MAG_MIP_POINT;
		else if (bMinPoint)
			desc.Filter = bMipNone ? D3D11_FILTER_MIN_POINT_MAG_LINEAR_MIP_POINT : D3D11_FILTER_MIN_POINT_MAG_MIP_LINEAR;
		else if (bMagPoint)
			desc.Filter = bMipNone ? D3D11_FILTER_MIN_LINEAR_MAG_POINT_MIP_LINEAR : D3D11_FILTER_MIN_LINEAR_MAG_MIP_POINT;
		else
			desc.Filter = bMipNone ? D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT : D3D11_FILTER_MIN_MAG_MIP_LINEAR;

		if (pSlotStates[slot].minFilter == FILTER_ANISOTROPIC || pSlotStates[slot].magFilter == FILTER_ANISOTROPIC)
		{
			desc.Filter = D3D11_FILTER_ANISOTROPIC;
			desc.MaxAnisotropy = max(1u, min(16u, pSlotStates[slot].maxAnisotropy ? pSlotStates[slot].maxAnisotropy : 16u));
		}

		switch (pSlotStates[slot].addressU)
		{
		case ADDRESS_WRAP:   desc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP; break;
		case ADDRESS_MIRROR: desc.AddressU = D3D11_TEXTURE_ADDRESS_MIRROR; break;
		case ADDRESS_CLAMP:  desc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP; break;
		case ADDRESS_BORDER: desc.AddressU = D3D11_TEXTURE_ADDRESS_BORDER; break;
		}
		switch (pSlotStates[slot].addressV)
		{
		case ADDRESS_WRAP:   desc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP; break;
		case ADDRESS_MIRROR: desc.AddressV = D3D11_TEXTURE_ADDRESS_MIRROR; break;
		case ADDRESS_CLAMP:  desc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP; break;
		case ADDRESS_BORDER: desc.AddressV = D3D11_TEXTURE_ADDRESS_BORDER; break;
		}
		switch (pSlotStates[slot].addressW)
		{
		case ADDRESS_WRAP:   desc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP; break;
		case ADDRESS_MIRROR: desc.AddressW = D3D11_TEXTURE_ADDRESS_MIRROR; break;
		case ADDRESS_CLAMP:  desc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; break;
		case ADDRESS_BORDER: desc.AddressW = D3D11_TEXTURE_ADDRESS_BORDER; break;
		}

		if (pSlotStates[slot].maxAnisotropy > 0)
			desc.MaxAnisotropy = pSlotStates[slot].maxAnisotropy;

		ID3D11SamplerState* pSampler = m_pStateCache->GetSamplerState(desc);
		if (pSampler)
			m_dx11Cache.SetSampler(slot, pSampler);
	}
}

DWORD CShaderManager::GetSamplerState(UINT slot, ESamplerState state) const
{
	if (slot >= MAX_SAMPLER_SLOTS)
		return 0;

	const SamplerSlotState& sampler = m_SamplerStates[slot];

	switch (state)
	{
	case SAMPLER_MINFILTER:
		return sampler.minFilter;

	case SAMPLER_MAGFILTER:
		return sampler.magFilter;

	case SAMPLER_MIPFILTER:
		return sampler.mipFilter;

	case SAMPLER_ADDRESSU:
		return sampler.addressU;

	case SAMPLER_ADDRESSV:
		return sampler.addressV;

	case SAMPLER_ADDRESSW:
		return sampler.addressW;

	case SAMPLER_MAXANISOTROPY:
		return sampler.maxAnisotropy;

	default:
		return 0;
	}
}

//--------------------------------------------------------------------
// Fog/Lighting/AlphaTest State
//--------------------------------------------------------------------
void CShaderManager::SetBestFiltering(UINT slot)
{
	if (slot >= MAX_SAMPLER_SLOTS) return;
	if (slot == 2)
	{
		RestoreShadowComparisonSampler();
		return;
	}
	SetSamplerState(slot, SAMPLER_MINFILTER, FILTER_LINEAR);
	SetSamplerState(slot, SAMPLER_MAGFILTER, FILTER_LINEAR);
	SetSamplerState(slot, SAMPLER_MIPFILTER, FILTER_LINEAR);
}

//--------------------------------------------------------------------
// Multithreaded Rendering Support (Deferred Contexts)
//--------------------------------------------------------------------
void CShaderManager::BindShaderToContext(ID3D11DeviceContext* pDeferredCtx, EShaderType type)
{
	if (!pDeferredCtx || type < 0 || type >= SHADER_COUNT)
		return;

	const CD3D11Shader& shader = m_Shaders[type];
	if (!shader.IsGraphicsValid())
		return;

	pDeferredCtx->VSSetShader(shader.GetVertexShader(), nullptr, 0);
	pDeferredCtx->PSSetShader(shader.GetPixelShader(), nullptr, 0);
	pDeferredCtx->IASetInputLayout(shader.GetInputLayout());

	ID3D11SamplerState* samplers[] = { m_pSamplerLinear, m_pSamplerLinear };
	pDeferredCtx->PSSetSamplers(0, 2, samplers);
}
//--------------------------------------------------------------------
// God Rays (Volumetric Light Scattering)
//--------------------------------------------------------------------
#ifdef ENABLE_GODRAYS
void CShaderManager::RenderGodRaysPass(
	ID3D11ShaderResourceView* pSceneSRV,
	ID3D11RenderTargetView* pGodRaysRTV,
	UINT w, UINT h,
	ID3D11ShaderResourceView* pDepthSRV)
{
	if (!m_bGodRaysEnabled || !pSceneSRV || !pGodRaysRTV || !m_pContext)
		return;

	struct PTVertex
	{
		float x, y, z;
		float u, v;
	};

	PTVertex quad[4] =
	{
		{ -1.0f,  1.0f, 0.0f, 0.0f, 0.0f },
		{  1.0f,  1.0f, 0.0f, 1.0f, 0.0f },
		{ -1.0f, -1.0f, 0.0f, 0.0f, 1.0f },
		{  1.0f, -1.0f, 0.0f, 1.0f, 1.0f },
	};

	float clearColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	m_pContext->ClearRenderTargetView(pGodRaysRTV, clearColor);

	D3D11_VIEWPORT vpGodRays =
	{
		0.0f, 0.0f,
		(float)w, (float)h,
		0.0f, 1.0f
	};

	m_pContext->RSSetViewports(1, &vpGodRays);

	SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	CommitRenderState();

	ID3D11ShaderResourceView* nullSRV = nullptr;
	m_pContext->PSSetShaderResources(0, 1, &nullSRV);
	m_pContext->OMSetRenderTargets(1, &pGodRaysRTV, nullptr);

	BeginGodRays();

	m_cbGodRays.vRayColor.w = pDepthSRV ? 1.0f : 0.0f;
	m_bGodRaysDirty = true;

	if (m_bGodRaysDirty)
	{
		if (m_pCBGodRays.Update(m_pContext, m_cbGodRays))
			m_bGodRaysDirty = false;
	}

	CommitChanges();
	m_pCBGodRays.BindPS(m_pContext, 0);

	m_pContext->PSSetShaderResources(0, 1, &pSceneSRV);
	if (pDepthSRV)
		m_pContext->PSSetShaderResources(1, 1, &pDepthSRV);

	DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 2, quad, sizeof(PTVertex));

	m_pContext->PSSetShaderResources(0, 1, &nullSRV);
	m_pContext->PSSetShaderResources(1, 1, &nullSRV);

	ID3D11RenderTargetView* pRTV = CGraphicBase::GetRenderTargetView();
	ID3D11DepthStencilView* pDSV = CGraphicBase::GetDepthStencilView();
	m_pContext->OMSetRenderTargets(1, &pRTV, pDSV);

	D3D11_VIEWPORT vpRestore = CGraphicBase::GetViewport();
	m_pContext->RSSetViewports(1, &vpRestore);
}
#endif // ENABLE_GODRAYS

#ifdef ENABLE_BLOOM
void CShaderManager::RenderBloom(
	ID3D11ShaderResourceView* pSceneSRV,
	ID3D11RenderTargetView* pBloomRTA_RTV, ID3D11ShaderResourceView* pBloomRTA_SRV,
	ID3D11RenderTargetView* pBloomRTB_RTV, ID3D11ShaderResourceView* pBloomRTB_SRV,
	UINT bloomW, UINT bloomH,
	ID3D11ShaderResourceView* pGodRaysSRV,
	ID3D11ShaderResourceView* pSSAO_SRV,
	ID3D11RenderTargetView* pOutputRTV, UINT outputW, UINT outputH,
	ID3D11ShaderResourceView* pDepthSRV)
{
	if (!pSceneSRV || !pOutputRTV || !m_pContext || !m_pCBBloom.IsValid())
		return;

	struct PTVertex { float x, y, z, u, v; };
	PTVertex quad[4] = {
		{ -1.0f,  1.0f, 0.0f, 0.0f, 0.0f },
		{  1.0f,  1.0f, 0.0f, 1.0f, 0.0f },
		{ -1.0f, -1.0f, 0.0f, 0.0f, 1.0f },
		{  1.0f, -1.0f, 0.0f, 1.0f, 1.0f },
	};

	EShaderType savedShader = m_eCurrentShader;
	DWORD savedZEnable = GetPipelineState(PSTATE_DEPTHENABLE);
	DWORD savedZWrite = GetPipelineState(PSTATE_DEPTHWRITEMASK);

	const DWORD savedMSAA = GetPipelineState(PSTATE_MULTISAMPLEENABLE);

	// EXP Fly / ASSAO / particle leave sticky IA (PDT 24B), topology, samplers and
	// sometimes MSAA↔1x OM mismatch. A broken fullscreen triangle-strip then covers
	// only half the output → hard diagonal (seeded scene vs composited). Documented
	// in GetRenderTargetView: "tears the frame diagonally when combat FX rebinds OM".
	m_dx11Cache.UnbindIA();
	m_dx11Cache.InvalidateShaders();
	m_dx11Cache.InvalidateResources();
	m_dx11Cache.InvalidateStates();
	m_eCurrentShader = SHADER_NONE;
	m_bBlendStateDirty = true;
	m_bRasterizerStateDirty = true;
	m_bDepthStencilStateDirty = true;

	SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SetPipelineState(PSTATE_STENCILENABLE, FALSE);
	SetPipelineState(PSTATE_SCISSORENABLE, FALSE);
	SetPipelineState(PSTATE_MULTISAMPLEENABLE, FALSE);
	CommitRenderState();
	if (m_pSamplerLinear)
		m_dx11Cache.ForceSetSampler(0, m_pSamplerLinear);

	ID3D11ShaderResourceView* nullSRV = nullptr;
	float clearColor[4] = { 0, 0, 0, 0 };
	ID3D11ShaderResourceView* pBloomSRV = m_pTransparentTextureSRV ? m_pTransparentTextureSRV : m_pDefaultTextureSRV;

	// Bright+blur every other frame — reuse last RTA (invisible at 90+ FPS, big Present win).
	static unsigned s_bloomGenFrame = 0;
	++s_bloomGenFrame;
	const bool bGenBloom = ((s_bloomGenFrame & 1u) == 0u);

	if (m_bBloomEnabled && pBloomRTA_RTV && pBloomRTB_RTV && bGenBloom)
	{
		// Bright pass — no DSV (avoid MSAA color + 1x depth pair).
		m_pContext->PSSetShaderResources(0, 1, &nullSRV);
		m_pContext->ClearRenderTargetView(pBloomRTA_RTV, clearColor);
		m_pContext->OMSetRenderTargets(1, &pBloomRTA_RTV, nullptr);

		D3D11_VIEWPORT vpBloom = { 0.0f, 0.0f, (float)bloomW, (float)bloomH, 0.0f, 1.0f };
		m_pContext->RSSetViewports(1, &vpBloom);

		BeginBloomBright();
		if (m_pSamplerLinear)
			m_dx11Cache.ForceSetSampler(0, m_pSamplerLinear);

		m_cbBloom.vTexelSize = XMFLOAT4(1.0f / bloomW, 1.0f / bloomH, 0.0f, 0.0f);
		m_cbBloom.vBlurDirection = XMFLOAT4(0, 0, 0, 0);

		if (m_pCBBloom.Update(m_pContext, m_cbBloom))
		{
			CommitChanges();
			m_pCBBloom.BindPS(m_pContext, 2);
			m_pContext->PSSetShaderResources(0, 1, &pSceneSRV);
			DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 2, quad, sizeof(PTVertex));

			// Horizontal blur
			m_pContext->PSSetShaderResources(0, 1, &nullSRV);
			m_pContext->OMSetRenderTargets(1, &pBloomRTB_RTV, nullptr);

			BeginBloomBlur();
			if (m_pSamplerLinear)
				m_dx11Cache.ForceSetSampler(0, m_pSamplerLinear);

			m_cbBloom.vBlurDirection = XMFLOAT4(1, 0, 0, 0);
			if (m_pCBBloom.Update(m_pContext, m_cbBloom))
			{
				CommitChanges();
				m_pCBBloom.BindPS(m_pContext, 2);
				m_pContext->PSSetShaderResources(0, 1, &pBloomRTA_SRV);
				DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 2, quad, sizeof(PTVertex));

				// Vertical blur
				m_pContext->PSSetShaderResources(0, 1, &nullSRV);
				m_pContext->OMSetRenderTargets(1, &pBloomRTA_RTV, nullptr);

				m_cbBloom.vBlurDirection = XMFLOAT4(0, 1, 0, 0);
				if (m_pCBBloom.Update(m_pContext, m_cbBloom))
				{
					m_pCBBloom.BindPS(m_pContext, 2);
					m_pContext->PSSetShaderResources(0, 1, &pBloomRTB_SRV);
					DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 2, quad, sizeof(PTVertex));
					pBloomSRV = pBloomRTA_SRV;
				}
			}
		}
	}
	else if (m_bBloomEnabled && pBloomRTA_SRV)
	{
		// Reuse previous bright+blur result.
		pBloomSRV = pBloomRTA_SRV;
	}

	// Composite — re-sanitize: quarter-res passes + ASSAO can leave scissor/IA dirty.
	m_dx11Cache.UnbindIA();
	SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SetPipelineState(PSTATE_STENCILENABLE, FALSE);
	SetPipelineState(PSTATE_SCISSORENABLE, FALSE);
	SetPipelineState(PSTATE_MULTISAMPLEENABLE, FALSE);
	CommitRenderState();
	if (m_pSamplerLinear)
		m_dx11Cache.ForceSetSampler(0, m_pSamplerLinear);

	ID3D11ShaderResourceView* nullSRVs[4] = { nullptr, nullptr, nullptr, nullptr };
	m_pContext->PSSetShaderResources(0, 4, nullSRVs);
	// Output only, no DSV — mixing 1x color with MSAA depth tears diagonally.
	m_pContext->OMSetRenderTargets(1, &pOutputRTV, nullptr);

	D3D11_VIEWPORT vpFull = { 0.0f, 0.0f, (float)outputW, (float)outputH, 0.0f, 1.0f };
	m_pContext->RSSetViewports(1, &vpFull);

	BeginBloomComposite();
	if (m_pSamplerLinear)
		m_dx11Cache.ForceSetSampler(0, m_pSamplerLinear);

	// Atmospheric fog film OFF — DX9 uses per-material linear fog only (no double haze).
	m_cbBloom.vAtmFog = XMFLOAT4(0.0f, 1.0f, 0.0f, 1.0f);
	m_cbBloom.vAtmFogColor = XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);
	// Sharpness taps must use full-res texels (bright pass left 1/bloomW here).
	m_cbBloom.vTexelSize = XMFLOAT4(1.0f / (float)outputW, 1.0f / (float)outputH, 0.0f, 0.0f);

	// Upload bloom + color-grade constants for composite pass
	if (m_pCBBloom.Update(m_pContext, m_cbBloom))
	{
		CommitChanges();
		m_pCBBloom.BindPS(m_pContext, 2);
		if (m_pSamplerLinear)
			m_dx11Cache.ForceSetSampler(0, m_pSamplerLinear);

		m_pContext->PSSetShaderResources(0, 1, &pSceneSRV);
		m_pContext->PSSetShaderResources(1, 1, pBloomSRV ? &pBloomSRV : &nullSRVs[0]);
		m_pContext->PSSetShaderResources(2, 1, pGodRaysSRV ? &pGodRaysSRV : &nullSRVs[0]);

		// ASSAO is an R8 visibility texture: white means no occlusion.
		ID3D11ShaderResourceView* pSSAOBind = pSSAO_SRV ? pSSAO_SRV : m_pDefaultTextureSRV;
		if (!pSSAOBind)
			pSSAOBind = m_pDefaultTextureSRV;
		m_pContext->PSSetShaderResources(3, 1, &pSSAOBind);

		ID3D11ShaderResourceView* pDepthBind = pDepthSRV ? pDepthSRV : m_pTransparentTextureSRV;
		if (!pDepthBind)
			pDepthBind = m_pDefaultTextureSRV;
		m_pContext->PSSetShaderResources(4, 1, &pDepthBind);

		DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 2, quad, sizeof(PTVertex));
	}

	// Unbind + restore target
	ID3D11ShaderResourceView* nullSRVs5[5] = { nullptr, nullptr, nullptr, nullptr, nullptr };
	m_pContext->PSSetShaderResources(0, 5, nullSRVs5);
	UnbindPixelShaderResources();
	CGraphicBase::RestoreMainRenderTarget();

	SetPipelineState(PSTATE_DEPTHENABLE, savedZEnable);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, savedZWrite);
	// Fullscreen pass cleared this. Leaving it off made 2x/4x/8x draw as 1x.
	SetPipelineState(PSTATE_MULTISAMPLEENABLE, savedMSAA);
	CommitRenderState();

	if (savedShader != SHADER_NONE)
	{
		m_eCurrentShader = SHADER_NONE;
		BindShader(savedShader);
	}
	else
		End();
}
#endif // ENABLE_BLOOM

// ---------------------------------------------------------------------
// Shader anti-aliasing (SMAA-style): 2 fullscreen passes.
//   Pass 1 (edge)  : pColorSRV                -> pEdgesRTV
//   Pass 2 (blend) : pColorSRV + pEdgesSRV    -> pOutputRTV
// pColorSRV must be a different texture than pOutputRTV (no read+write hazard).
// ---------------------------------------------------------------------
void CShaderManager::RenderSMAA(
	ID3D11ShaderResourceView* pColorSRV,
	ID3D11RenderTargetView* pEdgesRTV, ID3D11ShaderResourceView* pEdgesSRV,
	ID3D11RenderTargetView* pOutputRTV, UINT width, UINT height)
{
	if (!pColorSRV || !pEdgesRTV || !pEdgesSRV || !pOutputRTV || !m_pContext || !m_pCBAA.IsValid())
		return;

	struct PTVertex { float x, y, z, u, v; };
	PTVertex quad[4] = {
		{ -1.0f,  1.0f, 0.0f, 0.0f, 0.0f },
		{  1.0f,  1.0f, 0.0f, 1.0f, 0.0f },
		{ -1.0f, -1.0f, 0.0f, 0.0f, 1.0f },
		{  1.0f, -1.0f, 0.0f, 1.0f, 1.0f },
	};

	EShaderType savedShader = m_eCurrentShader;
	DWORD savedZEnable = GetPipelineState(PSTATE_DEPTHENABLE);
	DWORD savedZWrite = GetPipelineState(PSTATE_DEPTHWRITEMASK);

	SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	CommitRenderState();

	ID3D11ShaderResourceView* nullSRVs[2] = { nullptr, nullptr };
	const float clearCol[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

	m_cbAA.vTexelSize = XMFLOAT4(1.0f / width, 1.0f / height, (float)width, (float)height);
	// x=edge threshold, y=strength, z=max search steps (reserved)
	m_cbAA.vAAParams = XMFLOAT4(0.10f, 1.0f, 8.0f, 0.0f);

	D3D11_VIEWPORT vp = { 0.0f, 0.0f, (float)width, (float)height, 0.0f, 1.0f };
	m_pContext->RSSetViewports(1, &vp);

	// ---- Pass 1: edge detection -> edges RT ----
	m_pContext->PSSetShaderResources(0, 2, nullSRVs);
	m_pContext->ClearRenderTargetView(pEdgesRTV, clearCol);
	m_pContext->OMSetRenderTargets(1, &pEdgesRTV, nullptr);

	BindShader(SHADER_SMAA_EDGE);
	if (m_pCBAA.Update(m_pContext, m_cbAA))
	{
		CommitChanges();
		m_pCBAA.BindPS(m_pContext, 2);
		m_pContext->PSSetShaderResources(0, 1, &pColorSRV);
		DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 2, quad, sizeof(PTVertex));
	}

	// ---- Pass 2: edge-guided blend -> output RT ----
	m_pContext->PSSetShaderResources(0, 2, nullSRVs);
	m_pContext->OMSetRenderTargets(1, &pOutputRTV, nullptr);

	BindShader(SHADER_SMAA_BLEND);
	if (m_pCBAA.Update(m_pContext, m_cbAA))
	{
		CommitChanges();
		m_pCBAA.BindPS(m_pContext, 2);
		m_pContext->PSSetShaderResources(0, 1, &pColorSRV);
		m_pContext->PSSetShaderResources(1, 1, &pEdgesSRV);
		DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 2, quad, sizeof(PTVertex));
	}

	// Unbind + restore
	m_pContext->PSSetShaderResources(0, 2, nullSRVs);
	UnbindPixelShaderResources();
	CGraphicBase::RestoreMainRenderTarget();

	SetPipelineState(PSTATE_DEPTHENABLE, savedZEnable);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, savedZWrite);
	CommitRenderState();

	if (savedShader != SHADER_NONE)
	{
		m_eCurrentShader = SHADER_NONE;
		BindShader(savedShader);
	}
	else
		End();
}

// ---------------------------------------------------------------------
// Depth of Field: 5 fullscreen passes (generate/dilate-far/blur-far/blur-near/apply).
// Passes 1-4 run at half resolution; apply runs full-res onto pOutputRTV.
// pColorSRV must differ from pOutputRTV (no read+write hazard).
// ---------------------------------------------------------------------
void CShaderManager::RenderDoF(
	ID3D11ShaderResourceView* pColorSRV, ID3D11ShaderResourceView* pDepthSRV,
	ID3D11RenderTargetView* pGenRTV,    ID3D11ShaderResourceView* pGenSRV,
	ID3D11RenderTargetView* pDilRTV,    ID3D11ShaderResourceView* pDilSRV,
	ID3D11RenderTargetView* pFarRTV,    ID3D11ShaderResourceView* pFarSRV,
	ID3D11RenderTargetView* pNearRTV,   ID3D11ShaderResourceView* pNearSRV,
	ID3D11RenderTargetView* pOutputRTV, UINT fullW, UINT fullH)
{
	if (!pColorSRV || !pDepthSRV || !pGenRTV || !pDilRTV || !pFarRTV || !pNearRTV ||
		!pOutputRTV || !m_pContext || !m_pCBDoF.IsValid())
		return;

	const UINT halfW = max(1u, fullW / 2);
	const UINT halfH = max(1u, fullH / 2);

	struct PTVertex { float x, y, z, u, v; };
	PTVertex quad[4] = {
		{ -1.0f,  1.0f, 0.0f, 0.0f, 0.0f },
		{  1.0f,  1.0f, 0.0f, 1.0f, 0.0f },
		{ -1.0f, -1.0f, 0.0f, 0.0f, 1.0f },
		{  1.0f, -1.0f, 0.0f, 1.0f, 1.0f },
	};

	EShaderType savedShader = m_eCurrentShader;
	DWORD savedZEnable = GetPipelineState(PSTATE_DEPTHENABLE);
	DWORD savedZWrite = GetPipelineState(PSTATE_DEPTHWRITEMASK);
	SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	CommitRenderState();

	// Linear-depth constants (scalar, convention-proof): eyeZ = proj43 / (d - proj33).
	const XMFLOAT4X4* pProj = reinterpret_cast<const XMFLOAT4X4*>(&CGraphicBase::GetProjectionMatrix());
	const float proj33 = pProj->_33;
	const float proj43 = pProj->_43;
	m_cbDoF.matInvProjection = XMMatrixIdentity();   // unused now
	m_cbDoF.vDoFParams  = XMFLOAT4(m_fDoFFocusDist, m_fDoFFocusRange, m_fDoFDebug, m_fDoFMaxBlur);
	m_cbDoF.vDoFParams2 = XMFLOAT4(1.0f / halfW, 1.0f / halfH, proj33, proj43);

	ID3D11ShaderResourceView* nullSRVs[4] = { nullptr, nullptr, nullptr, nullptr };
	const float clearCol[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	D3D11_VIEWPORT vpHalf = { 0.0f, 0.0f, (float)halfW, (float)halfH, 0.0f, 1.0f };
	D3D11_VIEWPORT vpFull = { 0.0f, 0.0f, (float)fullW, (float)fullH, 0.0f, 1.0f };

	// Always regenerate. Skipping frames reused the previous half-res blur which
	// already had ASSAO baked in — during combat that looked like black stains
	// that stuck to the camera until motion stopped (AO Off hid it).

	// ---- Pass 1: generate (half-res): scene + depth -> gen ----
	m_pContext->PSSetShaderResources(0, 4, nullSRVs);
	m_pContext->OMSetRenderTargets(1, &pGenRTV, nullptr);
	m_pContext->RSSetViewports(1, &vpHalf);
	BindShader(SHADER_DOF_GENERATE);
	if (m_pCBDoF.Update(m_pContext, m_cbDoF))
	{
		CommitChanges();
		m_pCBDoF.BindPS(m_pContext, 2);
		m_pContext->PSSetShaderResources(0, 1, &pColorSRV);
		m_pContext->PSSetShaderResources(1, 1, &pDepthSRV);
		DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 2, quad, sizeof(PTVertex));
	}

	// ---- Pass 2: dilate far (half-res): gen -> dilate ----
	m_pContext->PSSetShaderResources(0, 4, nullSRVs);
	m_pContext->OMSetRenderTargets(1, &pDilRTV, nullptr);
	BindShader(SHADER_DOF_DILATE_FAR);
	CommitChanges();
	m_pCBDoF.BindPS(m_pContext, 2);
	m_pContext->PSSetShaderResources(0, 1, &pGenSRV);
	DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 2, quad, sizeof(PTVertex));

	// ---- Pass 3: blur far (half-res): dilate -> far ----
	m_pContext->PSSetShaderResources(0, 4, nullSRVs);
	m_pContext->OMSetRenderTargets(1, &pFarRTV, nullptr);
	BindShader(SHADER_DOF_BLUR_FAR);
	CommitChanges();
	m_pCBDoF.BindPS(m_pContext, 2);
	m_pContext->PSSetShaderResources(0, 1, &pDilSRV);
	DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 2, quad, sizeof(PTVertex));

	// ---- Pass 4: blur far VERTICAL (half-res): far(H) -> near ----
	m_pContext->PSSetShaderResources(0, 4, nullSRVs);
	m_pContext->OMSetRenderTargets(1, &pNearRTV, nullptr);
	BindShader(SHADER_DOF_BLUR_NEAR);
	CommitChanges();
	m_pCBDoF.BindPS(m_pContext, 2);
	m_pContext->PSSetShaderResources(0, 1, &pFarSRV);   // read the horizontal blur
	DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 2, quad, sizeof(PTVertex));

	// ---- Pass 5: apply (full-res): scene + far + near + depth -> output ----
	m_pContext->PSSetShaderResources(0, 4, nullSRVs);
	m_pContext->OMSetRenderTargets(1, &pOutputRTV, nullptr);
	m_pContext->RSSetViewports(1, &vpFull);
	BindShader(SHADER_DOF_APPLY);
	CommitChanges();
	m_pCBDoF.BindPS(m_pContext, 2);
	m_pContext->PSSetShaderResources(0, 1, &pColorSRV);
	m_pContext->PSSetShaderResources(1, 1, &pNearSRV);   // final (H+V) far blur is in the near buffer
	m_pContext->PSSetShaderResources(2, 1, &pNearSRV);
	m_pContext->PSSetShaderResources(3, 1, &pDepthSRV);
	DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 2, quad, sizeof(PTVertex));

	// Unbind + restore
	m_pContext->PSSetShaderResources(0, 4, nullSRVs);
	UnbindPixelShaderResources();
	CGraphicBase::RestoreMainRenderTarget();

	SetPipelineState(PSTATE_DEPTHENABLE, savedZEnable);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, savedZWrite);
	CommitRenderState();

	if (savedShader != SHADER_NONE)
	{
		m_eCurrentShader = SHADER_NONE;
		BindShader(savedShader);
	}
	else
		End();
}

#ifdef ENABLE_SSAO
void CShaderManager::SetSSAOEnabled(bool bEnabled)
{
	CGraphicBase::SetSSAOEnabled(bEnabled);
}

void CShaderManager::SetSSAOIntensity(float intensity)
{
	if (intensity < 0.0f)
		intensity = 0.0f;
	else if (intensity > 2.0f)
		intensity = 2.0f;
	m_cbSSAO.vSSAOParams.z = intensity;
}

void CShaderManager::RenderDepthResolve(
	ID3D11ShaderResourceView* pMSAADepthSRV,
	ID3D11RenderTargetView* pResolvedRTV,
	UINT w, UINT h)
{
	if (!pMSAADepthSRV || !pResolvedRTV || !m_pContext)
		return;

	struct PTVertex { float x, y, z; float u, v; };
	PTVertex quad[4] = {
		{ -1.0f,  1.0f, 0.0f, 0.0f, 0.0f },
		{  1.0f,  1.0f, 0.0f, 1.0f, 0.0f },
		{ -1.0f, -1.0f, 0.0f, 0.0f, 1.0f },
		{  1.0f, -1.0f, 0.0f, 1.0f, 1.0f },
	};

	// FlyTrace / FLY_EXP leave sticky IA (24B PDT) + topology. A broken
	// fullscreen strip then only covers part of the resolved-depth RT — the
	// rest stays at 0 (near). ASSAO treats that as contact AO on the sky and
	// paints camera-locked black stains during combat.
	m_dx11Cache.UnbindIA();
	m_dx11Cache.InvalidateShaders();
	m_dx11Cache.InvalidateResources();
	m_dx11Cache.InvalidateStates();
	m_eCurrentShader = SHADER_NONE;
	m_bBlendStateDirty = true;
	m_bRasterizerStateDirty = true;
	m_bDepthStencilStateDirty = true;

	DWORD savedZEnable = GetPipelineState(PSTATE_DEPTHENABLE);
	DWORD savedZWrite = GetPipelineState(PSTATE_DEPTHWRITEMASK);
	SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SetPipelineState(PSTATE_SCISSORENABLE, FALSE);
	SetPipelineState(PSTATE_STENCILENABLE, FALSE);
	SetPipelineState(PSTATE_MULTISAMPLEENABLE, FALSE);
	CommitRenderState();

	ID3D11ShaderResourceView* nullSRV = nullptr;
	m_pContext->PSSetShaderResources(0, 1, &nullSRV);
	m_pContext->OMSetRenderTargets(1, &pResolvedRTV, nullptr);

	// Far-plane clear first: any pixel the resolve miss leaves is sky, not near.
	const float farDepth[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	m_pContext->ClearRenderTargetView(pResolvedRTV, farDepth);

	D3D11_VIEWPORT vp = { 0.0f, 0.0f, (float)w, (float)h, 0.0f, 1.0f };
	m_pContext->RSSetViewports(1, &vp);

	BindShader(SHADER_DEPTH_RESOLVE);
	if (m_pSamplerPoint)
		m_dx11Cache.ForceSetSampler(1, m_pSamplerPoint);
	m_pContext->PSSetShaderResources(0, 1, &pMSAADepthSRV);
	DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 2, quad, sizeof(PTVertex));

	m_pContext->PSSetShaderResources(0, 1, &nullSRV);
	// Caller (ResolveAndGetDepthSRV) restores the saved OM pair — do not
	// RestoreMainRenderTarget here (PostFX may have redirected Get* to swapchain).

	SetPipelineState(PSTATE_DEPTHENABLE, savedZEnable);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, savedZWrite);
	CommitRenderState();
}

void CShaderManager::RenderSSAOPass(
	ID3D11ShaderResourceView* pDepthSRV,
	ID3D11RenderTargetView* pSSAO_RTV,
	UINT ssaoW, UINT ssaoH, UINT fullW, UINT fullH)
{
	if (!m_pASSAO)
	{
		m_pASSAO = m_pASSAOAsync.exchange(nullptr);
		if (!m_pASSAO && m_bASSAOPending.load())
			return; // v70: still compiling on the worker (first ~0.3s only) — skip silently
		if (m_pASSAO && m_assaoThread.joinable())
			m_assaoThread.join();
	}
	if (!pDepthSRV || !pSSAO_RTV || !m_pContext || !m_pASSAO)
	{
		TraceError("[ASSAO] RenderSSAOPass rejected: depth=%d output=%d context=%d effect=%d",
			pDepthSRV ? 1 : 0, pSSAO_RTV ? 1 : 0, m_pContext ? 1 : 0, m_pASSAO ? 1 : 0);
		return;
	}

	ASSAO_Settings settings;
	// Quality 3 (adaptive) runs extra passes and a UAV. That left the comparison
	// sampler on slot 2 replaced. Quality 2 = full kernel without that pass.
	settings.QualityLevel = 2;
	// Extra edge-aware blur: depth-derived normals on animated meshes/grass are
	// noisy; less blur left hard black flecks that read as screen stains in combat.
	settings.BlurPassCount = 3;
	// Contact scale: a character is ~150–200 units tall. A 70-unit hemisphere
	// darkened whole bodies and read as extra shadows.
	float radius = m_cbSSAO.vSSAOParams.x;
	// Stored default is 1.0 (old multiplier), not world units.
	if (radius <= 2.0f)
		radius = 22.0f;
	if (radius < 8.0f) radius = 8.0f;
	if (radius > 48.0f) radius = 48.0f;
	settings.Radius = radius;
	float strength = m_cbSSAO.vSSAOParams.z;
	if (strength < 0.15f) strength = 0.15f;
	if (strength > 1.25f) strength = 1.25f;
	settings.ShadowMultiplier = strength;
	settings.ShadowPower = 1.35f;
	// Cap how black a contact can go — hard 0.50 clamps looked like ink stains
	// on overlapping combat meshes / dense grass depth.
	settings.ShadowClamp = 0.72f;
	settings.HorizonAngleThreshold = min(0.20f, max(0.06f, m_cbSSAO.vSSAOParams.y * 6.0f));
	settings.FadeOutFrom = 1400.0f;
	settings.FadeOutTo = 3800.0f;
	settings.AdaptiveQualityLimit = 0.45f;
	settings.Sharpness = 0.70f;
	// Neighbor-depth detail AO sparkles on animated combat meshes — off.
	settings.DetailShadowStrength = 0.0f;

	ASSAO_InputsDX11 inputs;
	inputs.DeviceContext = m_pContext;
	inputs.DepthSRV = pDepthSRV;
	inputs.NormalSRV = nullptr;
	inputs.OverrideOutputRTV = pSSAO_RTV;
	inputs.ViewportWidth = (int)fullW;
	inputs.ViewportHeight = (int)fullH;
	inputs.ScissorLeft = 0;
	inputs.ScissorTop = 0;
	inputs.ScissorRight = (int)fullW;
	inputs.ScissorBottom = (int)fullH;
	inputs.MatricesRowMajorOrder = true;
	inputs.DrawOpaque = true;
	// RH projection: ASSAODX11::UpdateConstants already corrects handedness for
	// DepthUnpackConsts. Do NOT flip _33/_34 here — that broke far/sky fade and
	// painted ASSAO noise onto the sky during combat.
	memcpy(inputs.ProjectionMatrix.arr, &CGraphicBase::GetProjectionMatrix(), sizeof(inputs.ProjectionMatrix.arr));

	// Same FlyTrace IA poison as depth resolve — sanitize before ASSAO's own draws.
	m_dx11Cache.UnbindIA();
	m_dx11Cache.InvalidateShaders();
	m_dx11Cache.InvalidateResources();
	m_dx11Cache.InvalidateStates();
	m_eCurrentShader = SHADER_NONE;
	SetPipelineState(PSTATE_SCISSORENABLE, FALSE);
	SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SetPipelineState(PSTATE_MULTISAMPLEENABLE, FALSE);
	CommitRenderState();

	const float clearColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	m_pContext->ClearRenderTargetView(pSSAO_RTV, clearColor);
	m_pASSAO->Draw(settings, &inputs);

	// ASSAO swaps the vertex shader and the 3-vertex fullscreen buffer, and does
	// not put either back. The cache still says the last tree mesh is bound, so
	// that tree skips the bind and its branches are read from the fullscreen
	// triangle — one canopy blows into shards and the shadow map turns into the
	// long spikes on the road. Clear the GPU copy before the cache.
	m_dx11Cache.SetVertexShader(nullptr);
	m_dx11Cache.SetPixelShader(nullptr);
	m_dx11Cache.UnbindIA();
	m_eCurrentShader = SHADER_NONE;
	m_bBlendStateDirty = true;
	m_bRasterizerStateDirty = true;
	m_bDepthStencilStateDirty = true;
	m_dx11Cache.InvalidateShaders();
	m_dx11Cache.InvalidateResources();
	m_dx11Cache.InvalidateStates();
	m_pCBPerFrame.BindVSPS(m_pContext, 0);
	m_pCBPerObject.BindVSPS(m_pContext, 1);
	m_pCBLighting.BindVSPS(m_pContext, 2);
	if (m_pCBSpeedTree.Get())
		m_pCBSpeedTree.BindVS(m_pContext, 3);
	m_bPerFrameDirty = true;
	m_bPerObjectDirty = true;
	m_bLightingDirty = true;
	m_bSpeedTreeDirty = true;
	RestoreShadowComparisonSampler();
	// ASSAO enables scissor for its apply pass — leave it on and later PostFX/
	// combat draws clip to a stale rect (dark smears / half-frame).
	SetPipelineState(PSTATE_SCISSORENABLE, FALSE);
#ifdef ENABLE_MSAA
	if (CGraphicBase::GetMSAASampleCount() > 1)
		SetPipelineState(PSTATE_MULTISAMPLEENABLE, TRUE);
#endif
	ID3D11ShaderResourceView* nullSRVs[8] = {};
	m_pContext->PSSetShaderResources(0, 8, nullSRVs);
	ID3D11ShaderResourceView* nullVSSRV = nullptr;
	m_pContext->VSSetShaderResources(8, 1, &nullVSSRV);
	ID3D11RenderTargetView* pRestoreRTV = CGraphicBase::GetRenderTargetView();
	m_pContext->OMSetRenderTargets(1, &pRestoreRTV, CGraphicBase::GetDepthStencilView());
	CommitRenderState();

	// v76: diagnostic full-screen readback (new 2560x1369 staging texture +
	// blocking Map + syserr line) used to run every 600 frames in release —
	// a CPU<->GPU sync hitch ~once per second at 500 FPS. Debug builds only.
#if AMERIA_DEBUG_FILES()
	// One-shot GPU readback. This proves whether ASSAO generated occlusion or a flat white mask.
	static unsigned int s_lastOutputLogFrame = 0;
	const unsigned int diagnosticFrame = (unsigned int)GetFrameCount();
	if (s_lastOutputLogFrame == 0 || diagnosticFrame - s_lastOutputLogFrame >= 600)
	{
		s_lastOutputLogFrame = diagnosticFrame;
		ID3D11Resource* outputResource = nullptr;
		pSSAO_RTV->GetResource(&outputResource);
		ID3D11Texture2D* outputTexture = nullptr;
		if (outputResource && SUCCEEDED(outputResource->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&outputTexture)))
		{
			D3D11_TEXTURE2D_DESC desc = {};
			outputTexture->GetDesc(&desc);
			D3D11_TEXTURE2D_DESC stagingDesc = desc;
			stagingDesc.Usage = D3D11_USAGE_STAGING;
			stagingDesc.BindFlags = 0;
			stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
			stagingDesc.MiscFlags = 0;
			ID3D11Texture2D* staging = nullptr;
			HRESULT createHR = m_pDevice->CreateTexture2D(&stagingDesc, nullptr, &staging);
			if (SUCCEEDED(createHR) && staging)
			{
				m_pContext->OMSetRenderTargets(0, nullptr, nullptr);
				m_pContext->CopyResource(staging, outputTexture);
				D3D11_MAPPED_SUBRESOURCE mapped = {};
				HRESULT mapHR = m_pContext->Map(staging, 0, D3D11_MAP_READ, 0, &mapped);
				if (SUCCEEDED(mapHR))
				{
					unsigned int minValue = 255, maxValue = 0;
					unsigned __int64 sum = 0, occluded = 0;
					for (UINT y = 0; y < desc.Height; ++y)
					{
						const BYTE* row = (const BYTE*)mapped.pData + y * mapped.RowPitch;
						for (UINT x = 0; x < desc.Width; ++x)
						{
							const unsigned int value = row[x];
							minValue = min(minValue, value);
							maxValue = max(maxValue, value);
							sum += value;
							if (value < 250) ++occluded;
						}
					}
					m_pContext->Unmap(staging, 0);
					const unsigned __int64 pixelCount = (unsigned __int64)desc.Width * desc.Height;
					const double average = pixelCount ? (double)sum / (double)pixelCount : 0.0;
					TraceError("[ASSAO] GPU output: %ux%u format=%u min=%u max=%u avg=%.2f occluded(<250)=%llu/%llu params={radius:%.1f fade:%.0f..%.0f horizon:%.3f intensity:%.3f}",
						desc.Width, desc.Height, (unsigned int)desc.Format, minValue, maxValue, average,
						occluded, pixelCount, settings.Radius, settings.FadeOutFrom, settings.FadeOutTo,
						settings.HorizonAngleThreshold, settings.ShadowMultiplier);
				}
				else
					TraceError("[ASSAO] GPU output readback Map failed: 0x%08X", mapHR);
				staging->Release();
			}
			else
				TraceError("[ASSAO] GPU output staging creation failed: 0x%08X", createHR);
			outputTexture->Release();
		}
		else
			TraceError("[ASSAO] GPU output resource is not a Texture2D");
		if (outputResource)
			outputResource->Release();

		// Readback unbound OM — restore before bloom/godrays or MSAA frames tear diagonally.
		{
			ID3D11RenderTargetView* pRTV = CGraphicBase::GetRenderTargetView();
			if (pRTV)
				m_pContext->OMSetRenderTargets(1, &pRTV, CGraphicBase::GetDepthStencilView());
		}
	}
#endif
}

void CShaderManager::RenderSSAOBlur(
	ID3D11ShaderResourceView* pSSAO_SRV,
	ID3D11ShaderResourceView* pDepthSRV,
	ID3D11RenderTargetView* pBlurRTV,
	UINT w, UINT h)
{
	// ASSAO performs its own edge-aware blur internally.
}
#endif // ENABLE_SSAO

//--------------------------------------------------------------------
// GPU Compute Shader Support
//--------------------------------------------------------------------

bool CShaderManager::CompileComputeShader(EComputeShader type, const char* szCSFile, const char* szEntryPoint)
{
	if (!m_pDevice || type < 0 || type >= CS_COUNT || !szCSFile || !szEntryPoint)
		return false;

	m_ComputeShaders[type].Reset();

	CMappedFile csFile;
	LPCVOID pCSData = nullptr;
	std::vector<char> csDisk;
	ComPtr<ID3DBlob> pCSBlob, pErrorBlob;

	if (!LoadHLSLFile(szCSFile, csFile, &pCSData, csDisk))
	{
		char numberedCSO[MAX_PATH];
		sprintf_s(numberedCSO, "%s\\compute_%d.cso", GetShaderCachePath(), type);
		if (LoadCSOBlob(numberedCSO, pCSBlob.GetAddressOf()) &&
			m_ComputeShaders[type].CreateCompute(m_pDevice, pCSBlob.Get()))
			return true;
		TraceError("CompileComputeShader(%d): HLSL missing in pack and no CSO for '%s'", type, szCSFile);
		return false;
	}
	const size_t csBytes = csDisk.empty() ? csFile.Size() : csDisk.size();

	const UINT FNV_PRIME = 16777619u;
	UINT hash = 2166136261u;

	auto hashBytes = [&](const void* data, size_t size)
		{
			const BYTE* p = static_cast<const BYTE*>(data);
			for (size_t i = 0; i < size; ++i)
			{
				hash ^= p[i];
				hash *= FNV_PRIME;
			}
		};

	hashBytes(pCSData, csBytes);
	hashBytes(szEntryPoint, strlen(szEntryPoint));

#ifdef _DEBUG
	static const char profile[] = "cs_5_0|DEBUG_SKIP_OPT";
#else
	static const char profile[] = "cs_5_0|OPT3";
#endif

	hashBytes(profile, sizeof(profile) - 1);

	char csoPath[MAX_PATH], hashPath[MAX_PATH];
	sprintf_s(csoPath, "%s\\compute_%d.cso", GetShaderCachePath(), type);
	sprintf_s(hashPath, "%s\\compute_%d.hash", GetShaderCachePath(), type);

	FILE* fp = nullptr;
	UINT storedHash = 0;

	if (fopen_s(&fp, hashPath, "rb") == 0 && fp)
	{
		fread(&storedHash, sizeof(storedHash), 1, fp);
		fclose(fp);
		fp = nullptr;

		if (storedHash == hash && fopen_s(&fp, csoPath, "rb") == 0 && fp)
		{
			fseek(fp, 0, SEEK_END);
			long size = ftell(fp);
			fseek(fp, 0, SEEK_SET);

			if (size > 0 && SUCCEEDED(D3DCreateBlob(size, pCSBlob.GetAddressOf())))
				fread(pCSBlob->GetBufferPointer(), 1, size, fp);

			fclose(fp);
			fp = nullptr;
		}
	}

	if (pCSBlob)
	{
		if (m_ComputeShaders[type].CreateCompute(m_pDevice, pCSBlob.Get()))
			return true;

		TraceError("CompileComputeShader(%d): cached CSO invalid, recompiling '%s'", type, szCSFile);
		pCSBlob.Reset();
	}

	UINT flags = D3DCOMPILE_OPTIMIZATION_LEVEL3;

#ifdef _DEBUG
	flags = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif

	HRESULT hr = D3DCompile(pCSData, csBytes, szCSFile, nullptr, nullptr, szEntryPoint,
							"cs_5_0", flags, 0, pCSBlob.GetAddressOf(), pErrorBlob.GetAddressOf());

	if (FAILED(hr))
	{
		if (pErrorBlob)
			TraceError("CompileComputeShader(%d) [%s]: %s", type, szCSFile, (char*)pErrorBlob->GetBufferPointer());

		return false;
	}

	if (!m_ComputeShaders[type].CreateCompute(m_pDevice, pCSBlob.Get()))
	{
		TraceError("CompileComputeShader(%d): CreateComputeShader failed", type);
		return false;
	}

	if (fopen_s(&fp, csoPath, "wb") == 0 && fp)
	{
		fwrite(pCSBlob->GetBufferPointer(), 1, pCSBlob->GetBufferSize(), fp);
		fclose(fp);
	}

	if (fopen_s(&fp, hashPath, "wb") == 0 && fp)
	{
		fwrite(&hash, sizeof(hash), 1, fp);
		fclose(fp);
	}

	return true;
}

void CShaderManager::DispatchCompute(EComputeShader type, UINT groupsX, UINT groupsY, UINT groupsZ)
{
	if (!m_pContext || type < 0 || type >= CS_COUNT)
		return;
	if (groupsX == 0 || groupsY == 0 || groupsZ == 0)
		return;
	// D3D11 max thread groups per dimension is 65535. The old 128/128/8 clamp
	// silently truncated MeshDeform batch dispatches (verts*entities/64 >> 128)
	// → unwritten mega-UAV garbage copied to private VBs → spike/explode meshes
	// as soon as SHARED_INPUT made entityCount>1 groups real.
	if (groupsX > 65535u) groupsX = 65535u;
	if (groupsY > 65535u) groupsY = 65535u;
	if (groupsZ > 65535u) groupsZ = 65535u;

	const CD3D11Shader& shader = m_ComputeShaders[type];
	if (!shader.IsComputeValid())
		return;

	m_pContext->CSSetShader(shader.GetComputeShader(), nullptr, 0);
	m_pContext->Dispatch(groupsX, groupsY, groupsZ);
}

bool CShaderManager::CreateStructuredBuffer(UINT elementSize, UINT elementCount, bool bCpuWrite, GpuBuffer& outBuffer)
{
	if (!m_pDevice || elementSize == 0 || elementCount == 0)
		return false;

	ReleaseGpuBuffer(outBuffer);

	D3D11_BUFFER_DESC desc = {};
	desc.ByteWidth = elementSize * elementCount;
	desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	desc.StructureByteStride = elementSize;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

	if (bCpuWrite)
	{
		desc.Usage = D3D11_USAGE_DYNAMIC;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	}
	else
	{
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags |= D3D11_BIND_UNORDERED_ACCESS;
	}

	HRESULT hr = m_pDevice->CreateBuffer(&desc, nullptr, &outBuffer.pBuffer);
	if (FAILED(hr))
	{
		TraceError("CreateStructuredBuffer: CreateBuffer failed (size=%d, hr=0x%08X)", desc.ByteWidth, hr);
		return false;
	}

	// Create SRV
	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
	srvDesc.Format = DXGI_FORMAT_UNKNOWN;
	srvDesc.Buffer.FirstElement = 0;
	srvDesc.Buffer.NumElements = elementCount;

	hr = m_pDevice->CreateShaderResourceView(outBuffer.pBuffer, &srvDesc, &outBuffer.pSRV);
	if (FAILED(hr))
	{
		TraceError("CreateStructuredBuffer: CreateSRV failed (hr=0x%08X)", hr);
		ReleaseGpuBuffer(outBuffer);
		return false;
	}

	// Create UAV for non-CPU-write buffers
	if (!bCpuWrite)
	{
		D3D11_UNORDERED_ACCESS_VIEW_DESC uavDesc = {};
		uavDesc.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
		uavDesc.Format = DXGI_FORMAT_UNKNOWN;
		uavDesc.Buffer.FirstElement = 0;
		uavDesc.Buffer.NumElements = elementCount;

		hr = m_pDevice->CreateUnorderedAccessView(outBuffer.pBuffer, &uavDesc, &outBuffer.pUAV);
		if (FAILED(hr))
		{
			TraceError("CreateStructuredBuffer: CreateUAV failed (hr=0x%08X)", hr);
			ReleaseGpuBuffer(outBuffer);
			return false;
		}
	}

	outBuffer.elementCount = elementCount;
	outBuffer.elementSize = elementSize;
	return true;
}

bool CShaderManager::CreateStructuredBufferWithData(UINT elementSize, UINT elementCount, const void* pInitData, GpuBuffer& outBuffer)
{
	if (!m_pDevice || elementSize == 0 || elementCount == 0 || !pInitData)
		return false;

	ReleaseGpuBuffer(outBuffer);

	D3D11_BUFFER_DESC desc = {};
	desc.ByteWidth = elementSize * elementCount;
	desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	desc.StructureByteStride = elementSize;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	desc.Usage = D3D11_USAGE_IMMUTABLE;

	D3D11_SUBRESOURCE_DATA init = {};
	init.pSysMem = pInitData;

	HRESULT hr = m_pDevice->CreateBuffer(&desc, &init, &outBuffer.pBuffer);
	if (FAILED(hr))
	{
		TraceError("CreateStructuredBufferWithData: CreateBuffer failed (size=%d, hr=0x%08X)", desc.ByteWidth, hr);
		return false;
	}

	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
	srvDesc.Format = DXGI_FORMAT_UNKNOWN;
	srvDesc.Buffer.FirstElement = 0;
	srvDesc.Buffer.NumElements = elementCount;

	hr = m_pDevice->CreateShaderResourceView(outBuffer.pBuffer, &srvDesc, &outBuffer.pSRV);
	if (FAILED(hr))
	{
		TraceError("CreateStructuredBufferWithData: CreateSRV failed (hr=0x%08X)", hr);
		ReleaseGpuBuffer(outBuffer);
		return false;
	}

	outBuffer.elementCount = elementCount;
	outBuffer.elementSize = elementSize;
	return true;
}

#ifdef ENABLE_MESH_DEFORM_CS
bool CShaderManager::DispatchMeshDeformCS(ID3D11ShaderResourceView* pInputSRV, ID3D11UnorderedAccessView* pOutputUAV, UINT vertexCount)
{
	if (!m_bMeshDeformCSAvailable || !pInputSRV || !pOutputUAV || vertexCount == 0 || !m_pContext)
		return false;

	if (m_bSkinningDirty)
	{
		if (!m_pCBSkinning.Update(m_pContext, m_cbSkinning))
			return false;
		m_bSkinningDirty = false;
	}

	m_cbMeshDeformHeader.baseVertexIndex = 0;
	m_cbMeshDeformHeader.vertexCount = vertexCount;
	m_cbMeshDeformHeader._pad[0] = 0;
	m_cbMeshDeformHeader._pad[1] = 0;
	if (!m_pCBMeshDeformHeader.Update(m_pContext, m_cbMeshDeformHeader))
		return false;

	// Private deform VB may still be IA-bound from last draw — unbind before UAV.
	m_dx11Cache.UnbindIA();
	m_eCurrentShader = SHADER_NONE;

	CSSetSRV(0, pInputSRV);
	CSSetUAV(0, pOutputUAV);
	m_pCBMeshDeformHeader.BindCS(m_pContext, 0);
	m_pCBSkinning.BindCS(m_pContext, 3);

	UINT groups = (vertexCount + 63u) / 64u;
	DispatchCompute(CS_MESH_DEFORM, groups, 1, 1);

	m_meshDeformCSStats.singleDispatches++;
	m_meshDeformCSStats.singleEntities++;
	m_meshDeformCSStats.singleVerts += vertexCount;

	CSUnbindResources();
	m_dx11Cache.UnbindIA();
	m_eCurrentShader = SHADER_NONE;
	return true;
}
#endif // ENABLE_MESH_DEFORM_CS


bool CShaderManager::CreateRawVertexUAVBuffer(UINT byteWidth, GpuBuffer& outBuffer)
{
	if (!m_pDevice || byteWidth == 0)
		return false;

	ReleaseGpuBuffer(outBuffer);

	D3D11_BUFFER_DESC desc = {};
	desc.ByteWidth = byteWidth;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_VERTEX_BUFFER | D3D11_BIND_UNORDERED_ACCESS;
	desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS;

	HRESULT hr = m_pDevice->CreateBuffer(&desc, nullptr, &outBuffer.pBuffer);
	if (FAILED(hr))
	{
		TraceError("CreateRawVertexUAVBuffer: CreateBuffer failed (size=%d, hr=0x%08X)", byteWidth, hr);
		return false;
	}

	// Create raw UAV (RWByteAddressBuffer in HLSL)
	D3D11_UNORDERED_ACCESS_VIEW_DESC uavDesc = {};
	uavDesc.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
	uavDesc.Format = DXGI_FORMAT_R32_TYPELESS;
	uavDesc.Buffer.FirstElement = 0;
	uavDesc.Buffer.NumElements = byteWidth / 4;
	uavDesc.Buffer.Flags = D3D11_BUFFER_UAV_FLAG_RAW;

	hr = m_pDevice->CreateUnorderedAccessView(outBuffer.pBuffer, &uavDesc, &outBuffer.pUAV);
	if (FAILED(hr))
	{
		TraceError("CreateRawVertexUAVBuffer: CreateUAV failed (hr=0x%08X)", hr);
		ReleaseGpuBuffer(outBuffer);
		return false;
	}

	outBuffer.elementCount = byteWidth;
	outBuffer.elementSize = 1;
	return true;
}

void CShaderManager::ReleaseGpuBuffer(GpuBuffer& buffer)
{
	if (buffer.pUAV) { buffer.pUAV->Release(); buffer.pUAV = nullptr; }
	if (buffer.pSRV) { buffer.pSRV->Release(); buffer.pSRV = nullptr; }
	if (buffer.pBuffer) { buffer.pBuffer->Release(); buffer.pBuffer = nullptr; }
	buffer.elementCount = 0;
	buffer.elementSize = 0;
}

void CShaderManager::CSSetSRV(UINT slot, ID3D11ShaderResourceView* pSRV)
{
	if (m_pContext)
		m_pContext->CSSetShaderResources(slot, 1, &pSRV);
}

void CShaderManager::CSSetUAV(UINT slot, ID3D11UnorderedAccessView* pUAV)
{
	if (m_pContext)
	{
		UINT initialCount = (UINT)-1;
		m_pContext->CSSetUnorderedAccessViews(slot, 1, &pUAV, &initialCount);
	}
}

void CShaderManager::CSSetCB(UINT slot, ID3D11Buffer* pCB)
{
	if (m_pContext)
		m_pContext->CSSetConstantBuffers(slot, 1, &pCB);
}

void CShaderManager::CSUnbindResources()
{
	if (!m_pContext) return;

	ID3D11ShaderResourceView* nullSRV = nullptr;
	ID3D11UnorderedAccessView* nullUAV = nullptr;
	UINT initialCount = (UINT)-1;

	m_pContext->CSSetShaderResources(0, 1, &nullSRV);
	m_pContext->CSSetShaderResources(1, 1, &nullSRV);
	m_pContext->CSSetShaderResources(2, 1, &nullSRV);
	m_pContext->CSSetUnorderedAccessViews(0, 1, &nullUAV, &initialCount);
	m_pContext->CSSetShader(nullptr, nullptr, 0);
}

//////////////////////////////////////////////////////////////////////////
// Particle Compute Shader Billboard System
//////////////////////////////////////////////////////////////////////////

bool CShaderManager::InitParticleCSResources()
{
	if (!m_pDevice || !m_ComputeShaders[CS_PARTICLE_BILLBOARD].IsComputeValid())
		return false;

	if (!m_Shaders[SHADER_PARTICLE_PCT].HasVertexShader())
		return false;

	if (!CreateStructuredBuffer(sizeof(ParticleGPUInput), MAX_CS_PARTICLES, true, m_particleCSInput))
	{
		TraceError("InitParticleCSResources: Failed to create input structured buffer");
		return false;
	}

	UINT outputVBSize = MAX_CS_QUADS * 4 * 24;
	if (!CreateRawVertexUAVBuffer(outputVBSize, m_particleCSOutput))
	{
		TraceError("InitParticleCSResources: Failed to create output VB/UAV buffer");
		return false;
	}

	if (!m_pCBParticleCS.IsValid())
	{
		TraceError("InitParticleCSResources: Particle constant buffer is invalid");
		return false;
	}

	const UINT ibSize = MAX_CS_QUADS * 6 * sizeof(WORD);
	std::vector<WORD> indices(MAX_CS_QUADS * 6);

	for (UINT q = 0; q < MAX_CS_QUADS; ++q)
	{
		const WORD base = (WORD)(q * 4);
		const UINT i = q * 6;

		indices[i + 0] = base + 0;
		indices[i + 1] = base + 2;
		indices[i + 2] = base + 1;
		indices[i + 3] = base + 2;
		indices[i + 4] = base + 3;
		indices[i + 5] = base + 1;
	}

	D3D11_BUFFER_DESC ibDesc{};
	ibDesc.ByteWidth = ibSize;
	ibDesc.Usage = D3D11_USAGE_IMMUTABLE;
	ibDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;

	D3D11_SUBRESOURCE_DATA ibData{};
	ibData.pSysMem = indices.data();

	if (FAILED(m_pDevice->CreateBuffer(&ibDesc, &ibData, &m_pParticleCSIB)))
	{
		TraceError("InitParticleCSResources: Failed to create IB");
		return false;
	}

	// GPU billboard path: CS builds quads, particle_pct_vs/ps tint via vertex color.
	// COLOROP comes from batch key (MODULATE default). CB particle color stays white.
	m_bComputeParticlesAvailable = true;
	Tracef("InitParticleCSResources: GPU particle billboard CS ENABLED (max %u particles/dispatch)\n",
		MAX_CS_PARTICLES);
	return true;
}

bool CShaderManager::DispatchParticleBillboardCS(const ParticleGPUInput* pParticles, UINT count,
	UINT facesPerParticle, const float fRotations[3], const Matrix* pAttachMatrix,
	ID3D11UnorderedAccessView* pOutUAV)
{
	if (!m_bComputeParticlesAvailable || !pParticles || count == 0)
		return false;

	if (count > MAX_CS_PARTICLES)
		count = MAX_CS_PARTICLES;

	ID3D11DeviceContext* pCtx = m_pContext;
	if (!pCtx)
		return false;

	D3D11_MAPPED_SUBRESOURCE mapped{};
	if (FAILED(pCtx->Map(m_particleCSInput.pBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
		return false;

	memcpy(mapped.pData, pParticles, count * sizeof(ParticleGPUInput));
	pCtx->Unmap(m_particleCSInput.pBuffer, 0);

	CCamera* pCam = CCameraManager::Instance().GetCurrentCamera();
	if (!pCam)
		return false;

	const Vector3& vUp = pCam->GetUp();
	const Vector3& vCross = pCam->GetCross();
	const Vector3& vView = pCam->GetView();

	m_cbParticleCS.camUp = XMFLOAT3(vUp.x, vUp.y, vUp.z);
	m_cbParticleCS.camCross = XMFLOAT3(vCross.x, vCross.y, vCross.z);
	m_cbParticleCS.camView = XMFLOAT3(vView.x, vView.y, vView.z);
	m_cbParticleCS.particleCount = count;
	if (facesPerParticle < 1)
		facesPerParticle = 1;
	if (facesPerParticle > 3)
		facesPerParticle = 3;
	m_cbParticleCS.facesPerParticle = facesPerParticle;
	m_cbParticleCS.faceRotations = XMFLOAT4(fRotations[0], fRotations[1], fRotations[2], 0.0f);

	if (pAttachMatrix)
	{
		m_cbParticleCS.hasAttachMatrix = 1;
		m_cbParticleCS.attachMatrix = XMMatrixTranspose(XMLoadFloat4x4(reinterpret_cast<const XMFLOAT4X4*>(pAttachMatrix)));
	}
	else
	{
		m_cbParticleCS.hasAttachMatrix = 0;
		m_cbParticleCS.attachMatrix = XMMatrixIdentity();
	}

	if (!m_pCBParticleCS.Update(pCtx, m_cbParticleCS))
		return false;

	CSSetSRV(0, m_particleCSInput.pSRV);
	CSSetUAV(0, pOutUAV ? pOutUAV : m_particleCSOutput.pUAV);
	m_pCBParticleCS.BindCS(pCtx, 0);

	UINT groups = (count + 63) / 64;
	DispatchCompute(CS_PARTICLE_BILLBOARD, groups);

	CSUnbindResources();
	InvalidateIACache();
	return true;
}

void CShaderManager::DrawParticleCSOutput(UINT quadCount, bool effectParticle,
	ID3D11Buffer* pVB, UINT vbOffset)
{
	if (!m_bComputeParticlesAvailable || quadCount == 0)
		return;

	ID3D11DeviceContext* pCtx = m_pContext;
	if (!pCtx) return;

	// DispatchParticleBillboardCS → InvalidateIACache clears shader cache.
	// Rebind PCT like DrawFlyTraceCSOutput so VS/PS/input layout stay valid.
	m_eCurrentShader = SHADER_NONE;
	if (effectParticle)
		BeginEffectParticlePCT();
	else
		BeginParticlePCT();

	Matrix matIdent;
	MatrixIdentity(&matIdent);
	SetMatrix(MATRIX_WORLD, &matIdent);

	// Bind CS output buffer as vertex buffer
	UINT stride = 24;  // float3 pos + DWORD color + float2 texcoord
	UINT offset = pVB ? vbOffset : 0;
	SetVertexBuffer(0, pVB ? pVB : m_particleCSOutput.pBuffer, stride, offset);

	// Bind particle CS index buffer
	SetIndexBuffer(m_pParticleCSIB, DXGI_FORMAT_R16_UINT, 0);

	// Commit render state and constant buffers
	CommitRenderState();
	CommitChanges();

	SetPrimitiveTopologyIfChanged(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	pCtx->DrawIndexed(quadCount * 6, 0, 0);
	IncrementGlobalDrawCount(quadCount * 2);
}

//--------------------------------------------------------------------
// Cross-PSI Particle Batcher Implementation
//--------------------------------------------------------------------
void CShaderManager::ResetParticleBatcher()
{
	for (auto& pair : m_particleBatches)
		pair.second.clear();
	ResetEffectMeshBatcher();
}

void CShaderManager::AddParticleToBatch(const ParticleBatchKey& key, const ParticleGPUInput& input)
{
	m_particleBatches[key].push_back(input);
	m_particleBatchStats.particlesBatched++;
}

void CShaderManager::ResetEffectMeshBatcher()
{
	for (auto& pair : m_effectMeshBatches)
		pair.second.clear();
}

void CShaderManager::AddEffectMeshToBatch(const EffectMeshBatchKey& key, const TPDTVertex* pVerts, UINT vertCount)
{
	if (!pVerts || vertCount == 0)
		return;
	auto& bucket = m_effectMeshBatches[key];
	bucket.insert(bucket.end(), pVerts, pVerts + vertCount);
	m_particleBatchStats.meshElemsDrawn++;
	m_particleBatchStats.meshBatchVerts += vertCount;
}

void CShaderManager::FlushEffectMeshBatches()
{
	if (m_effectMeshBatches.empty())
		return;

	SetParticleColor(0xFFFFFFFF);
	{
		Matrix matIdent;
		MatrixIdentity(&matIdent);
		SetMatrix(MATRIX_WORLD, &matIdent);
	}

	// Buff auras are double-sided meshes. The batch is flushed after
	// EffectInstance restores cull, so force none for this draw only.
	const DWORD prevCull = GetPipelineState(PSTATE_CULLMODE);
	SetPipelineState(PSTATE_CULLMODE, CULL_NONE);

	const UINT maxVertsPerDraw = (DYNAMIC_VB_SIZE / sizeof(TPDTVertex));
	const UINT maxVertsPerDrawAligned = (maxVertsPerDraw / 3) * 3; // triangle list

	// Cap map growth under Extreme FX storms — drop empty buckets after flush.
	const size_t kMaxMeshBatchKeys = 256;

	for (auto& groupPair : m_effectMeshBatches)
	{
		const EffectMeshBatchKey& key = groupPair.first;
		std::vector<TPDTVertex>& verts = groupPair.second;
		if (verts.empty())
			continue;

		if (key.effectKind == 1)
			BeginEffectMeshPCT();
		else
			BeginEffectParticlePCT();

		m_particleBatchStats.meshBatchGroups++;

		SetShaderResource(0, key.pTexture);
		DWORD srcBlend = key.srcBlend;
		DWORD destBlend = key.destBlend;
		if (srcBlend < 1)
			srcBlend = BLEND_SRCALPHA;
		if (destBlend < 1)
			destBlend = BLEND_ONE;
		SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		SetPipelineState(PSTATE_SRCBLEND, srcBlend);
		SetPipelineState(PSTATE_DESTBLEND, destBlend);
		SetParticleDestBlend(destBlend);
		if (srcBlend == BLEND_SRCALPHA && destBlend == BLEND_INVSRCALPHA)
		{
			const int bias = -6000;
			float slope = -0.75f;
			SetPipelineState(PSTATE_DEPTHBIAS, (DWORD)bias);
			SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, *(DWORD*)&slope);
		}
		else
		{
			SetPipelineState(PSTATE_DEPTHBIAS, 0);
			float slope0 = 0.0f;
			SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, *(DWORD*)&slope0);
		}
		SetParticleColorOp(key.colorOp);
		SetPipelineState(PSTATE_DEPTHENABLE, key.depthTest ? TRUE : FALSE);
		SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
		SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);

		UINT offset = 0;
		const UINT total = (UINT)verts.size();
		while (offset < total)
		{
			UINT chunk = min(total - offset, maxVertsPerDrawAligned);
			chunk = (chunk / 3) * 3;
			if (chunk == 0)
				break;
			DrawDynamic(TOPOLOGY_TRIANGLELIST, chunk / 3, verts.data() + offset, sizeof(TPDTVertex));
			m_particleBatchStats.meshBatchDraws++;
			offset += chunk;
		}

		verts.clear();
	}

	if (m_effectMeshBatches.size() > kMaxMeshBatchKeys)
	{
		for (auto it = m_effectMeshBatches.begin(); it != m_effectMeshBatches.end(); )
		{
			if (it->second.empty())
				it = m_effectMeshBatches.erase(it);
			else
				++it;
		}
	}

	SetPipelineState(PSTATE_CULLMODE, prevCull);
}

static const size_t kMaxParticleBatchKeys = 192;

#if defined(ATH64_PARTICLE_CS_PREPASS) && ATH64_PARTICLE_CS_PREPASS
// v102 (NETESTAT LA RUNTIME). Before: every batch bucket did Dispatch(CS) -> Draw
// into the SAME m_particleCSOutput buffer, so the next bucket's Dispatch had to wait
// until the GPU finished drawing the previous one (write-after-read on the buffer):
// the whole particle pass ran as dispatch/drain/draw/drain... (GPU efx 2.4-3.4 ms).
// Now each chunk writes its own page range of one frame-wide buffer (raw UAV view
// at a page offset; the shader is unchanged because RWByteAddressBuffer addresses
// are relative to the view), all Dispatches run first, then all Draws in the exact
// same order with the exact same state. Same quads, same draw order -> same image.
// Two buffers alternate between flushes. Any failure falls back to the old loop.
namespace
{
	constexpr UINT kPcsPageQuads = 256u;
	constexpr UINT kPcsQuadBytes = 4u * 24u;                    // 4 verts x 24 B
	constexpr UINT kPcsPageBytes = kPcsPageQuads * kPcsQuadBytes; // 24576
	constexpr UINT kPcsMinBytes = 4u * 1024u * 1024u;
	constexpr UINT kPcsMaxBytes = 64u * 1024u * 1024u;

	struct SPcsOut
	{
		ID3D11Buffer* pBuf = nullptr;
		UINT bytes = 0;
		std::vector<ID3D11UnorderedAccessView*> pageUAV; // view = [page start, buffer end)
	};
	SPcsOut s_pcsOut[2];
	UINT s_pcsFlip = 0;

	void PcsRelease(SPcsOut& o)
	{
		for (ID3D11UnorderedAccessView* v : o.pageUAV)
			if (v)
				v->Release();
		o.pageUAV.clear();
		if (o.pBuf)
		{
			o.pBuf->Release();
			o.pBuf = nullptr;
		}
		o.bytes = 0;
	}

	bool PcsEnsure(ID3D11Device* pDev, SPcsOut& o, UINT64 needBytes)
	{
		if (!pDev || needBytes == 0 || needBytes > kPcsMaxBytes)
			return false;
		if (o.pBuf && o.bytes >= needBytes)
			return true;
		UINT64 want = o.bytes ? o.bytes : kPcsMinBytes;
		while (want < needBytes)
			want *= 2u;
		if (want > kPcsMaxBytes)
			want = kPcsMaxBytes;
		PcsRelease(o);

		D3D11_BUFFER_DESC desc = {};
		desc.ByteWidth = (UINT)want;
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_VERTEX_BUFFER | D3D11_BIND_UNORDERED_ACCESS;
		desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS;
		if (FAILED(pDev->CreateBuffer(&desc, nullptr, &o.pBuf)) || !o.pBuf)
		{
			o.pBuf = nullptr;
			TraceError("Particle CS prepass: output buffer %u bytes failed - old path", (UINT)want);
			return false;
		}
		o.bytes = (UINT)want;
		o.pageUAV.assign(o.bytes / kPcsPageBytes, nullptr);
		return true;
	}

	ID3D11UnorderedAccessView* PcsPageUAV(ID3D11Device* pDev, SPcsOut& o, UINT page)
	{
		if (!pDev || !o.pBuf || page >= o.pageUAV.size())
			return nullptr;
		ID3D11UnorderedAccessView*& v = o.pageUAV[page];
		if (!v)
		{
			D3D11_UNORDERED_ACCESS_VIEW_DESC d = {};
			d.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
			d.Format = DXGI_FORMAT_R32_TYPELESS;
			d.Buffer.FirstElement = page * (kPcsPageBytes / 4u);
			d.Buffer.NumElements = (o.bytes - page * kPcsPageBytes) / 4u;
			d.Buffer.Flags = D3D11_BUFFER_UAV_FLAG_RAW;
			if (FAILED(pDev->CreateUnorderedAccessView(o.pBuf, &d, &v)))
				v = nullptr;
		}
		return v;
	}
}

void ParticleCSPrepass_Release()
{
	PcsRelease(s_pcsOut[0]);
	PcsRelease(s_pcsOut[1]);
	s_pcsFlip = 0;
}
#endif

void CShaderManager::FlushParticleBatches()
{
	// GPU CS path: many PSI → few Dispatch+DrawIndexed (billboards built on GPU).
	if (m_bComputeParticlesAvailable && !m_particleBatches.empty())
	{
		BeginEffectParticlePCT();
		SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
		SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
		{
			Matrix matIdent;
			MatrixIdentity(&matIdent);
			SetMatrix(MATRIX_WORLD, &matIdent);
		}
		// Vertex color carries tint — keep CB white to avoid double multiply.
		SetParticleColor(0xFFFFFFFF);
		// Original EffectInstance::OnRender draws every particle with CULL_NONE.
		const DWORD prevCull = GetPipelineState(PSTATE_CULLMODE);
		SetPipelineState(PSTATE_CULLMODE, CULL_NONE);

		// Keys are (SRV*, blend, ...): effect textures that were unloaded/reloaded
		// leave dead keys behind, and every frame walked all of them (FPS kept
		// dropping after long farming). Drop keys unused this frame past a cap.
		const bool bPruneKeys = m_particleBatches.size() > kMaxParticleBatchKeys;

		bool bPrepassDone = false;
#if defined(ATH64_PARTICLE_CS_PREPASS) && ATH64_PARTICLE_CS_PREPASS
		{
			// Same pruning as the loop below, done up front.
			if (bPruneKeys)
			{
				for (auto it = m_particleBatches.begin(); it != m_particleBatches.end(); )
				{
					if (it->second.empty())
						it = m_particleBatches.erase(it);
					else
						++it;
				}
			}

			struct SPcsChunk
			{
				const ParticleBatchKey* pKey;
				const ParticleGPUInput* pData;
				UINT count;
				UINT faces;      // raw key value, exactly as the old path passed it
				UINT drawQuads;  // count * faces, exactly as the old path drew
				UINT page;
				size_t bucket;
				bool ok;
			};
			static std::vector<SPcsChunk> s_chunks;
			static std::vector<std::vector<ParticleGPUInput>*> s_vecs;
			s_chunks.clear();
			s_vecs.clear();
			UINT64 totalPages = 0;
			for (auto& gp : m_particleBatches)
			{
				std::vector<ParticleGPUInput>& v = gp.second;
				if (v.empty())
					continue;
				const size_t b = s_vecs.size();
				s_vecs.push_back(&v);
				const UINT faces = (UINT)gp.first.facesPerParticle;
				const UINT clampF = faces < 1 ? 1u : (faces > 3 ? 3u : faces); // CS clamp
				const UINT total = (UINT)v.size();
				UINT off = 0;
				while (off < total)
				{
					const UINT n = min(total - off, MAX_CS_PARTICLES);
					SPcsChunk ch;
					ch.pKey = &gp.first;
					ch.pData = v.data() + off;
					ch.count = n;
					ch.faces = faces;
					ch.drawQuads = n * faces;
					ch.page = (UINT)totalPages;
					ch.bucket = b;
					ch.ok = true;
					const UINT allocQuads = max(n * faces, n * clampF);
					totalPages += (allocQuads + kPcsPageQuads - 1u) / kPcsPageQuads;
					s_chunks.push_back(ch);
					off += n;
				}
			}

			if (s_chunks.empty())
			{
				bPrepassDone = true;
			}
			else
			{
				SPcsOut& o = s_pcsOut[s_pcsFlip & 1u];
				bool bReady = PcsEnsure(m_pDevice, o, totalPages * (UINT64)kPcsPageBytes);
				if (bReady)
				{
					// Resolve every view before the first Dispatch: a failure here
					// still leaves the old loop with nothing drawn twice.
					for (const SPcsChunk& ch : s_chunks)
					{
						if (!PcsPageUAV(m_pDevice, o, ch.page))
						{
							bReady = false;
							break;
						}
					}
				}
				if (bReady)
				{
					++s_pcsFlip;
					// Phase A: all dispatches. A failed dispatch skips the rest of its
					// bucket (old: break out of that bucket's chunk loop).
					size_t failedBucket = (size_t)-1;
					for (SPcsChunk& ch : s_chunks)
					{
						if (ch.bucket == failedBucket)
						{
							ch.ok = false;
							continue;
						}
						const float fRots[3] = { ch.pKey->rot0, ch.pKey->rot1, ch.pKey->rot2 };
						if (!DispatchParticleBillboardCS(ch.pData, ch.count, ch.faces, fRots, nullptr,
							PcsPageUAV(m_pDevice, o, ch.page)))
						{
							ch.ok = false;
							failedBucket = ch.bucket;
						}
					}

					// Phase B: all draws, same order + same state as the old loop.
					size_t curBucket = (size_t)-1;
					for (const SPcsChunk& ch : s_chunks)
					{
						if (ch.bucket != curBucket)
						{
							curBucket = ch.bucket;
							m_particleBatchStats.batchGroups++;
						}
						if (!ch.ok)
							continue;
						const ParticleBatchKey& key = *ch.pKey;
						DWORD srcBlend = key.srcBlend;
						DWORD destBlend = key.destBlend;
						if (srcBlend < 1)
							srcBlend = BLEND_SRCALPHA;
						if (destBlend < 1)
							destBlend = BLEND_ONE;
						SetShaderResource(0, key.pTexture);
						SetPipelineState(PSTATE_BLENDENABLE, TRUE);
						SetPipelineState(PSTATE_SRCBLEND, srcBlend);
						SetPipelineState(PSTATE_DESTBLEND, destBlend);
						SetParticleDestBlend(destBlend);
						SetPipelineState(PSTATE_DEPTHENABLE, key.depthTest ? TRUE : FALSE);
						if (srcBlend == BLEND_SRCALPHA && destBlend == BLEND_INVSRCALPHA)
						{
							const int bias = -1800;
							float slope = -0.22f;
							SetPipelineState(PSTATE_DEPTHBIAS, (DWORD)bias);
							SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, *(DWORD*)&slope);
						}
						else
						{
							SetPipelineState(PSTATE_DEPTHBIAS, 0);
							float slope0 = 0.0f;
							SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, *(DWORD*)&slope0);
						}
						BYTE colorOp = key.colorOp;
						if (colorOp == PARTICLE_COLOROP_SELECTARG2 || colorOp == PARTICLE_COLOROP_DISABLE)
							colorOp = PARTICLE_COLOROP_MODULATE;
						SetParticleColorOp(colorOp);
						DrawParticleCSOutput(ch.drawQuads, true, o.pBuf, ch.page * kPcsPageBytes);
						m_particleBatchStats.dispatches++;
						m_particleBatchStats.drawsIssued++;
					}

					for (std::vector<ParticleGPUInput>* pv : s_vecs)
						pv->clear();
					bPrepassDone = true;
				}
			}
		}
#endif

		for (auto itGroup = m_particleBatches.begin(); !bPrepassDone && itGroup != m_particleBatches.end(); )
		{
			auto& groupPair = *itGroup;
			const ParticleBatchKey& key = groupPair.first;
			std::vector<ParticleGPUInput>& particles = groupPair.second;
			if (particles.empty())
			{
				if (bPruneKeys)
					itGroup = m_particleBatches.erase(itGroup);
				else
					++itGroup;
				continue;
			}
			++itGroup;

			m_particleBatchStats.batchGroups++;

			SetShaderResource(0, key.pTexture);
			DWORD srcBlend = key.srcBlend;
			DWORD destBlend = key.destBlend;
			if (srcBlend < 1)
				srcBlend = BLEND_SRCALPHA;
			if (destBlend < 1)
				destBlend = BLEND_ONE;
			SetPipelineState(PSTATE_BLENDENABLE, TRUE);
			SetPipelineState(PSTATE_SRCBLEND, srcBlend);
			SetPipelineState(PSTATE_DESTBLEND, destBlend);
			SetParticleDestBlend(destBlend);
			// key.depthTest is latched at enqueue (IgnoreDepthTest flies → 0).
			// Do NOT AND with GetWorldParticleDepthTest() — EffectInstance already
			// restored that flag to true before Flush runs.
			SetPipelineState(PSTATE_DEPTHENABLE, key.depthTest ? TRUE : FALSE);
			const bool bSoftAlpha = (srcBlend == BLEND_SRCALPHA && destBlend == BLEND_INVSRCALPHA);
			if (bSoftAlpha)
			{
				// Same idea as the non-batch path: a small pull so foot dust
				// is not eaten by the terrain. Original DX9 has Z test on and
				// no bias; a large bias draws the puff through skill FX.
				const int bias = -1800;
				float slope = -0.22f;
				SetPipelineState(PSTATE_DEPTHBIAS, (DWORD)bias);
				SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, *(DWORD*)&slope);
			}
			else
			{
				SetPipelineState(PSTATE_DEPTHBIAS, 0);
				float slope0 = 0.0f;
				SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, *(DWORD*)&slope0);
			}
			// Never SELECTARG2 alone here — that drew solid tint quads (old CS bug).
			BYTE colorOp = key.colorOp;
			if (colorOp == PARTICLE_COLOROP_SELECTARG2 || colorOp == PARTICLE_COLOROP_DISABLE)
				colorOp = PARTICLE_COLOROP_MODULATE;
			SetParticleColorOp(colorOp);

			const float fRots[3] = { key.rot0, key.rot1, key.rot2 };
			const UINT faces = (UINT)key.facesPerParticle;
			const UINT totalParticles = (UINT)particles.size();

			UINT offset = 0;
			while (offset < totalParticles)
			{
				UINT chunkSize = min(totalParticles - offset, MAX_CS_PARTICLES);
				if (!DispatchParticleBillboardCS(particles.data() + offset, chunkSize, faces, fRots, nullptr))
					break;
				// DrawParticleCSOutput rebinds PCT; restore batch blend/color/tex.
				SetShaderResource(0, key.pTexture);
				SetPipelineState(PSTATE_BLENDENABLE, TRUE);
				SetPipelineState(PSTATE_SRCBLEND, srcBlend);
				SetPipelineState(PSTATE_DESTBLEND, destBlend);
				SetParticleDestBlend(destBlend);
				SetParticleColorOp(colorOp);
				DrawParticleCSOutput(chunkSize * faces, true);
				m_particleBatchStats.dispatches++;
				m_particleBatchStats.drawsIssued++;
				offset += chunkSize;
			}

			particles.clear();
		}

		SetPipelineState(PSTATE_CULLMODE, prevCull);
	}
	else
	{
		// Drop unused CS-format leftovers (CPU fallback used EffectMeshBatches).
		if (m_particleBatches.size() > kMaxParticleBatchKeys)
			m_particleBatches.clear();
		else
			for (auto& pair : m_particleBatches)
				pair.second.clear();
	}

	FlushEffectMeshBatches();

	// FLY_EXP / MSE leave linear s2 + sticky CharacterShadowPass. Terrain next
	// frame SampleCmp's C0 footprint until RestoreAfterParticlePass (UI) —
	// too late. Heal comparison sampler + lighting flags right after particles.
	SetLightingEnabled(true);
	SetCharacterShadowPass(false);
	SetWorldParticleDepthTest(true);
	RestoreShadowComparisonSampler();
	SetParticleDestBlend(BLEND_INVSRCALPHA);
	SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
}

//////////////////////////////////////////////////////////////////////////
// Fly Trace Compute Shader Billboard System
//////////////////////////////////////////////////////////////////////////

bool CShaderManager::InitFlyTraceCSResources()
{
	if (!m_pDevice || !m_ComputeShaders[CS_FLYTRACE].IsComputeValid())
		return false;

	if (!m_Shaders[SHADER_PARTICLE_PCT].HasVertexShader())
		return false;

	if (!CreateStructuredBuffer(sizeof(FlyTraceSegmentInput), MAX_FLYTRACE_SEGMENTS, true, m_flyTraceCSInput))
	{
		TraceError("InitFlyTraceCSResources: Failed to create input structured buffer");
		return false;
	}

	UINT outputVBSize = MAX_FLYTRACE_SEGMENTS * 6 * 24;
	if (!CreateRawVertexUAVBuffer(outputVBSize, m_flyTraceCSOutput))
	{
		TraceError("InitFlyTraceCSResources: Failed to create output VB/UAV buffer");
		return false;
	}

	UINT ibSize = MAX_FLYTRACE_SEGMENTS * 12 * sizeof(WORD);
	std::vector<WORD> indices(MAX_FLYTRACE_SEGMENTS * 12);

	for (UINT s = 0; s < MAX_FLYTRACE_SEGMENTS; ++s)
	{
		WORD base = (WORD)(s * 6);
		UINT i = s * 12;

		indices[i + 0] = base + 0; indices[i + 1] = base + 1; indices[i + 2] = base + 2;
		indices[i + 3] = base + 2; indices[i + 4] = base + 1; indices[i + 5] = base + 3;
		indices[i + 6] = base + 2; indices[i + 7] = base + 3; indices[i + 8] = base + 4;
		indices[i + 9] = base + 4; indices[i + 10] = base + 3; indices[i + 11] = base + 5;
	}

	D3D11_BUFFER_DESC ibDesc{};
	ibDesc.ByteWidth = ibSize;
	ibDesc.Usage = D3D11_USAGE_IMMUTABLE;
	ibDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;

	D3D11_SUBRESOURCE_DATA ibData{};
	ibData.pSysMem = indices.data();

	if (FAILED(m_pDevice->CreateBuffer(&ibDesc, &ibData, &m_pFlyTraceCSIB)))
	{
		TraceError("InitFlyTraceCSResources: Failed to create IB");
		return false;
	}

	m_bFlyTraceCSAvailable = false;
	Tracef("InitFlyTraceCSResources: CPU fly traces (CS off)\n");
	return true;
}


void CShaderManager::DrawFlyTraceCSOutput(UINT segmentCount)
{
	if (!m_bFlyTraceCSAvailable || segmentCount == 0)
		return;

	ID3D11DeviceContext* pCtx = m_pContext;
	if (!pCtx) return;

	m_eCurrentShader = SHADER_NONE;
	BeginParticlePCT();
	SetPipelineState(PSTATE_DESTBLEND, BLEND_ONE);
	SetParticleDestBlend(BLEND_ONE);
	SetParticleColorOp(PARTICLE_COLOROP_SELECTARG2);
	SetDefaultTexture(0);
	SetShaderResource(1, nullptr);

	// Bind CS output buffer as vertex buffer
	UINT stride = 24;  // float3 pos + DWORD color + float2 texcoord
	UINT offset = 0;
	SetVertexBuffer(0, m_flyTraceCSOutput.pBuffer, stride, offset);

	// Bind fly trace CS index buffer
	SetIndexBuffer(m_pFlyTraceCSIB, DXGI_FORMAT_R16_UINT, 0);

	// Commit render state and constant buffers
	CommitRenderState();
	CommitChanges();

	SetPrimitiveTopologyIfChanged(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	pCtx->DrawIndexed(segmentCount * 12, 0, 0);  // 12 indices per segment (4 triangles)
	IncrementGlobalDrawCount(segmentCount * 4);
}

//////////////////////////////////////////////////////////////////////////
// Weapon Trace Compute Shader Spline System
//////////////////////////////////////////////////////////////////////////

bool CShaderManager::InitWeaponTraceCSResources()
{
	if (!m_pDevice || !m_ComputeShaders[CS_WEAPONTRACE].IsComputeValid())
		return false;

	if (!m_Shaders[SHADER_PARTICLE_PCT].HasVertexShader())
		return false;

	if (!CreateStructuredBuffer(sizeof(WeaponTraceSplineSegment), MAX_WEAPONTRACE_SEGMENTS * 2, true, m_weaponTraceCSInput))
	{
		TraceError("InitWeaponTraceCSResources: Failed to create input structured buffer");
		return false;
	}

	UINT outputVBSize = MAX_WEAPONTRACE_SAMPLES * 2 * 24;
	if (!CreateRawVertexUAVBuffer(outputVBSize, m_weaponTraceCSOutput))
	{
		TraceError("InitWeaponTraceCSResources: Failed to create output VB/UAV buffer");
		return false;
	}

	m_bWeaponTraceCSAvailable = false;
	Tracef("InitWeaponTraceCSResources: CPU weapon traces (CS off, same as particles)\n");
	return true;
}

bool CShaderManager::DispatchWeaponTraceCS(const WeaponTraceSplineSegment* pSegments, UINT numSegments, const CBWeaponTraceCS& params)
{
	if (!m_bWeaponTraceCSAvailable || !pSegments || numSegments == 0)
		return false;

	if (numSegments > MAX_WEAPONTRACE_SEGMENTS)
		numSegments = MAX_WEAPONTRACE_SEGMENTS;

	UINT numSamples = params.numSamples;
	if (numSamples > MAX_WEAPONTRACE_SAMPLES)
		numSamples = MAX_WEAPONTRACE_SAMPLES;

	ID3D11DeviceContext* pCtx = m_pContext;
	if (!pCtx)
		return false;

	D3D11_MAPPED_SUBRESOURCE mapped{};
	if (FAILED(pCtx->Map(m_weaponTraceCSInput.pBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
		return false;

	memcpy(mapped.pData, pSegments, numSegments * 2 * sizeof(WeaponTraceSplineSegment));
	pCtx->Unmap(m_weaponTraceCSInput.pBuffer, 0);

	m_cbWeaponTraceCS = params;
	m_cbWeaponTraceCS.numSegments = numSegments;
	m_cbWeaponTraceCS.numSamples = numSamples;

	if (!m_pCBWeaponTraceCS.Update(pCtx, m_cbWeaponTraceCS))
		return false;

	CSSetSRV(0, m_weaponTraceCSInput.pSRV);
	CSSetUAV(0, m_weaponTraceCSOutput.pUAV);
	m_pCBWeaponTraceCS.BindCS(pCtx, 0);

	UINT groups = (numSamples + 63) / 64;
	DispatchCompute(CS_WEAPONTRACE, groups);

	CSUnbindResources();
	InvalidateIACache();

	return true;
}

void CShaderManager::DrawWeaponTraceCSOutput(UINT numSamples)
{
	if (!m_bWeaponTraceCSAvailable || numSamples < 2)
		return;

	ID3D11DeviceContext* pCtx = m_pContext;
	if (!pCtx) return;

	m_eCurrentShader = SHADER_NONE;
	BeginParticlePCT();
	SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SetParticleDestBlend(BLEND_INVSRCALPHA);
	SetParticleColorOp(PARTICLE_COLOROP_SELECTARG2);
	SetDefaultTexture(0);
	SetShaderResource(1, nullptr);

	Matrix matIdent;
	MatrixIdentity(&matIdent);
	SetMatrix(MATRIX_WORLD, &matIdent);

	UINT stride = 24;
	UINT offset = 0;
	SetVertexBuffer(0, m_weaponTraceCSOutput.pBuffer, stride, offset);

	CommitRenderState();
	CommitChanges();

	SetPrimitiveTopologyIfChanged(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	pCtx->Draw(numSamples * 2, 0);
}

#if HAS_SOURCE_LOCATION
void CShaderManager::PushState(const std::source_location& loc)
#else
void CShaderManager::PushState()
#endif
{
	// Build the snapshot in place (was: zero-init a ~20 KB local, fill it, then
	// copy/move it into the vector = 3 full passes over 300 matrices per push).
	m_stateStack.emplace_back();
	SShaderStateSnapshot& state = m_stateStack.back();

	state.renderState = m_RenderState;
	state.perFrame = m_cbPerFrame;
	state.perObject = m_cbPerObject;
	state.lighting = m_cbLighting;

	for (UINT i = 0; i < MAX_SAMPLER_SLOTS; ++i)
		state.samplers[i] = m_SamplerStates[i];

	for (UINT i = 0; i < MAX_TRANSFORMS; ++i)
		state.matrices[i] = m_Matrices[i];

	for (UINT i = 0; i < STATEMANAGER_MAX_STAGES; ++i)
		state.textures[i] = GetShaderResource(i);

	state.material = m_CurrentMaterial;
	state.inputLayout = m_CurrentInputLayout;
	state.shaderType = m_eCurrentShader;
	state.lightingEnabled = m_bLightingEnabled;
	state.fogEnabled = m_bFogEnabled;
	state.alphaTestEnabled = m_bAlphaTestEnabled;
	state.twoTextureBlend = m_bTwoTextureBlend;
	state.alphaTestRef = m_dwAlphaTestRef;
	state.skyTint = m_dwSkyTint;
	state.particleColor = m_dwParticleColor;

#if HAS_SOURCE_LOCATION
	state.pushFile = loc.file_name();
	state.pushFunction = loc.function_name();
	state.pushLine = loc.line();
#endif
}

#if HAS_SOURCE_LOCATION
void CShaderManager::PopState(const std::source_location& loc)
#else
void CShaderManager::PopState()
#endif
{
	if (m_stateStack.empty())
	{
		char buf[1024];

#if HAS_SOURCE_LOCATION
		sprintf_s(buf,
			"[ShaderState] ERROR: PopState() without PushState()\n"
			"  File: %s\n"
			"  Line: %u\n"
			"  Function: %s\n",
			loc.file_name(),
			(unsigned)loc.line(),
			loc.function_name());
#else
		sprintf_s(buf, "[ShaderState] ERROR: PopState() without PushState()\n");
#endif

		OutputDebugStringA(buf);
		return;
	}

	// Restore straight from the stack entry (was: move the ~20 KB snapshot into a
	// local first = one extra full copy per pop). The entry is popped before any
	// call that could push again; only small values are kept as locals.
	ID3D11ShaderResourceView* savedTextures[STATEMANAGER_MAX_STAGES];
	EShaderType savedShaderType;
	bool savedLightingEnabled;
	{
		const SShaderStateSnapshot& state = m_stateStack.back();

		m_RenderState = state.renderState;
		m_cbPerFrame = state.perFrame;
		m_cbPerObject = state.perObject;
		m_cbLighting = state.lighting;

		m_CurrentMaterial = state.material;
		m_CurrentInputLayout = state.inputLayout;
		m_bFogEnabled = state.fogEnabled;
		m_bAlphaTestEnabled = state.alphaTestEnabled;
		m_bTwoTextureBlend = state.twoTextureBlend;
		m_dwAlphaTestRef = state.alphaTestRef;
		m_dwSkyTint = state.skyTint;
		m_dwParticleColor = state.particleColor;

		memcpy(m_Matrices, state.matrices, sizeof(m_Matrices));
		m_bViewProjCacheDirty = true;

		for (UINT i = 0; i < MAX_SAMPLER_SLOTS; ++i)
		{
			m_SamplerStates[i] = state.samplers[i];
			m_SamplerStates[i].dirty = true;
		}

		for (UINT i = 0; i < STATEMANAGER_MAX_STAGES; ++i)
			savedTextures[i] = state.textures[i];
		savedShaderType = state.shaderType;
		savedLightingEnabled = state.lightingEnabled;
	}
	m_stateStack.pop_back();

	for (UINT i = 0; i < STATEMANAGER_MAX_STAGES; ++i)
		SetShaderResource(i, savedTextures[i]);

	if (savedShaderType != m_eCurrentShader)
	{
		if (savedShaderType == SHADER_NONE)
			End(); // DX11: clear sticky VS/PS — setting enum alone left particle_ps on GPU
		else
			BindShader(savedShaderType);
	}

	m_bBlendStateDirty = true;
	m_bRasterizerStateDirty = true;
	m_bDepthStencilStateDirty = true;
	m_bPerFrameDirty = true;
	m_bPerObjectDirty = true;
	m_bLightingDirty = true;

	CommitRenderState();
	CommitChanges();

	// FlyTrace/PushState used to only restore m_bLightingEnabled bool — EnableLight(0)
	// stayed FALSE after SetLightingEnabled(false) inside the push. Next terrain
	// frame then SampleCmp'd with sticky CB/light state → lit/dark EXP split.
	SetLightingEnabled(savedLightingEnabled);
	// Slot 2 must stay comparison SampleCmp. PopState marks sampler descs dirty;
	// never let a later SetSamplerState rebuild slot 2 as LINEAR/NEVER.
	RestoreShadowComparisonSampler();
}

#if HAS_SOURCE_LOCATION
void CShaderManager::ValidateStateStack(const std::source_location& loc)
#else
void CShaderManager::ValidateStateStack()
#endif
{
	if (m_stateStack.empty())
		return;

	char buf[2048];

#if HAS_SOURCE_LOCATION
	sprintf_s(buf,
		"[ShaderState] ERROR: %zu PushState() without PopState()\n"
		"  Detectat la: %s(%u) %s\n",
		m_stateStack.size(),
		loc.file_name(),
		(unsigned)loc.line(),
		loc.function_name());
#else
	sprintf_s(buf,
		"[ShaderState] ERROR: %zu PushState() without PopState()\n",
		m_stateStack.size());
#endif

	OutputDebugStringA(buf);

#if HAS_SOURCE_LOCATION
	for (size_t i = 0; i < m_stateStack.size(); ++i)
	{
		const auto& state = m_stateStack[i];

		sprintf_s(buf,
			"[ShaderState] #%zu PushState left open:\n"
			"  File: %s\n"
			"  Line: %u\n"
			"  Function: %s\n",
			i,
			state.pushFile ? state.pushFile : "?",
			(unsigned)state.pushLine,
			state.pushFunction ? state.pushFunction : "?");

		OutputDebugStringA(buf);
	}
#endif
}

// ---------------------------------------------------------------------------
// v133 Hi-Z occlusion culling (ATH64)
// ---------------------------------------------------------------------------
namespace
{
	struct SHiZState
	{
		ID3D11Texture2D* tex = nullptr;
		ID3D11ShaderResourceView* srvAll = nullptr;
		std::vector<ID3D11ShaderResourceView*> srvMip;
		std::vector<ID3D11UnorderedAccessView*> uavMip;
		ID3D11Buffer* cb = nullptr;
		UINT w = 0, h = 0, mips = 0, srcW = 0, srcH = 0;

		// Camera of the frame being rendered (captured mid-frame).
		float capVP[16] = {};
		float capEye[3] = {};
		float capP[2] = {};
		float capFwd[3] = {};
		bool captured = false;

		// Camera the finished pyramid belongs to.
		float vp[16] = {};
		float eye[3] = {};
		float p[2] = {};
		float fwd[3] = {};
		bool valid = false;

		// CPU readback of a small mip (trees), 3 frames in flight.
		enum { RB = 3 };
		ID3D11Texture2D* staging[RB] = {};
		float rbVP[RB][16] = {};
		float rbEye[RB][3] = {};
		float rbP[RB][2] = {};
		float rbFwd[RB][3] = {};
		UINT rbW = 0, rbH = 0, rbMip = 0;
		bool rbPending[RB] = {};
		UINT rbIndex = 0;
		std::vector<float> cpu;
		float cpuVP[16] = {};
		float cpuEye[3] = {};
		float cpuP[2] = {};
		float cpuFwd[3] = {};
		UINT cpuW = 0, cpuH = 0;
		bool cpuValid = false;
		// CPU max-mips of the readback (level 0 = readback itself), so a large
		// object reads a handful of texels instead of hundreds.
		std::vector<std::vector<float>> cpuMip;
		std::vector<UINT> cpuMipW, cpuMipH;

		// Main camera of the latest frame (the "current" camera for the jump guard,
		// also valid while the UI pass has other matrices bound).
		float mainEye[3] = {};
		float mainFwd[3] = {};
		bool mainValid = false;
	};
	SHiZState s_hiz;

	struct SHiZCB
	{
		UINT size[4];
		UINT mode[4];
	};

	void HiZReleaseTextures()
	{
		for (auto* v : s_hiz.srvMip) if (v) v->Release();
		for (auto* v : s_hiz.uavMip) if (v) v->Release();
		s_hiz.srvMip.clear();
		s_hiz.uavMip.clear();
		if (s_hiz.srvAll) { s_hiz.srvAll->Release(); s_hiz.srvAll = nullptr; }
		if (s_hiz.tex) { s_hiz.tex->Release(); s_hiz.tex = nullptr; }
		for (int i = 0; i < SHiZState::RB; ++i)
		{
			if (s_hiz.staging[i]) { s_hiz.staging[i]->Release(); s_hiz.staging[i] = nullptr; }
			s_hiz.rbPending[i] = false;
		}
		s_hiz.w = s_hiz.h = s_hiz.mips = s_hiz.srcW = s_hiz.srcH = 0;
		s_hiz.valid = false;
		s_hiz.cpuValid = false;
	}

	// sphere vs. one farthest-depth level (row-major v * M). Off the old screen
	// or touching the near plane = unknown = visible.
	bool HiZSphereOccluded(const float* m, const float eye[3], const float p[2],
		const float* depth, UINT w, UINT h, UINT srcW, UINT srcH, UINT texelPx,
		float x, float y, float z, float r)
	{
		const float cw = x * m[3] + y * m[7] + z * m[11] + m[15];
		if (cw - r < 30.0f)
			return false;
		float tx = eye[0] - x, ty = eye[1] - y, tz = eye[2] - z;
		const float len = sqrtf(tx * tx + ty * ty + tz * tz);
		if (len <= r * 1.05f)
			return false;
		tx /= len; ty /= len; tz /= len;
		const float nx = x + tx * r, ny = y + ty * r, nz = z + tz * r;
		const float nzc = nx * m[2] + ny * m[6] + nz * m[10] + m[14];
		const float nwc = nx * m[3] + ny * m[7] + nz * m[11] + m[15];
		if (nwc <= 1.0f)
			return false;
		const float zNear = nzc / nwc;
		if (zNear <= 0.0f)
			return false;
		const float cx = (x * m[0] + y * m[4] + z * m[8] + m[12]) / cw;
		const float cy = (x * m[1] + y * m[5] + z * m[9] + m[13]) / cw;
		const float rx = r * fabsf(p[0]) / cw * 1.25f;
		const float ry = r * fabsf(p[1]) / cw * 1.25f;
		const float u0 = (cx - rx) * 0.5f + 0.5f, u1 = (cx + rx) * 0.5f + 0.5f;
		const float v0 = -(cy + ry) * 0.5f + 0.5f, v1 = -(cy - ry) * 0.5f + 0.5f;
		if (u0 < 0.0f || u1 > 1.0f || v0 < 0.0f || v1 > 1.0f)
			return false; // not fully on the old screen: no depth for all of it
		const UINT x0 = (std::min)((UINT)(u0 * srcW) / texelPx, w - 1), x1 = (std::min)((UINT)(u1 * srcW) / texelPx, w - 1);
		const UINT y0 = (std::min)((UINT)(v0 * srcH) / texelPx, h - 1), y1 = (std::min)((UINT)(v1 * srcH) / texelPx, h - 1);
		float farthest = 0.0f;
		for (UINT yy = y0; yy <= y1; ++yy)
			for (UINT xx = x0; xx <= x1; ++xx)
				farthest = (std::max)(farthest, depth[yy * w + xx]);
		return zNear > farthest + 1e-6f;
	}
}

void CShaderManager::ReleaseHiZ()
{
	HiZReleaseTextures();
	if (s_hiz.cb) { s_hiz.cb->Release(); s_hiz.cb = nullptr; }
	s_hiz.captured = false;
}

void CShaderManager::CaptureHiZViewProj()
{
	const Matrix& view = m_Matrices[MATRIX_VIEW];
	const Matrix& proj = m_Matrices[MATRIX_PROJECTION];
	const Matrix vp = view * proj;
	memcpy(s_hiz.capVP, &vp, sizeof(s_hiz.capVP));
	s_hiz.capEye[0] = m_cbPerFrame.vCameraPos.x;
	s_hiz.capEye[1] = m_cbPerFrame.vCameraPos.y;
	s_hiz.capEye[2] = m_cbPerFrame.vCameraPos.z;
	s_hiz.capP[0] = proj._11;
	s_hiz.capP[1] = proj._22;
	// Camera forward in world space = third column of the (left-handed) view matrix.
	float fx = view._13, fy = view._23, fz = view._33;
	const float fl = sqrtf(fx * fx + fy * fy + fz * fz);
	if (fl > 1e-6f) { fx /= fl; fy /= fl; fz /= fl; }
	s_hiz.capFwd[0] = fx;
	s_hiz.capFwd[1] = fy;
	s_hiz.capFwd[2] = fz;
	s_hiz.captured = true;
	memcpy(s_hiz.mainEye, s_hiz.capEye, sizeof(s_hiz.mainEye));
	memcpy(s_hiz.mainFwd, s_hiz.capFwd, sizeof(s_hiz.mainFwd));
	s_hiz.mainValid = true;
	m_bOcclusionPass = true;
}

void CShaderManager::BuildHiZ(ID3D11ShaderResourceView* pDepthSRV)
{
	m_bOcclusionPass = false; // the main camera pass ends here
	if (!m_pDevice || !m_pContext || !pDepthSRV || !s_hiz.captured || !IsComputeShaderValid(CS_HIZ_BUILD))
	{
		s_hiz.valid = false;
		return;
	}
	s_hiz.captured = false;

	UINT srcW = 0, srcH = 0;
	{
		ID3D11Resource* pRes = nullptr;
		pDepthSRV->GetResource(&pRes);
		ID3D11Texture2D* pTex = nullptr;
		if (pRes && SUCCEEDED(pRes->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&pTex)) && pTex)
		{
			D3D11_TEXTURE2D_DESC d = {};
			pTex->GetDesc(&d);
			if (d.SampleDesc.Count == 1)
			{
				srcW = d.Width;
				srcH = d.Height;
			}
			pTex->Release();
		}
		if (pRes)
			pRes->Release();
	}
	if (srcW < 16 || srcH < 16)
	{
		s_hiz.valid = false;
		return;
	}

	const UINT w0 = (srcW + 7) / 8, h0 = (srcH + 7) / 8;
	if (!s_hiz.tex || s_hiz.srcW != srcW || s_hiz.srcH != srcH)
	{
		HiZReleaseTextures();
		UINT mips = 1;
		for (UINT s = (std::max)(w0, h0); s > 1; s >>= 1)
			++mips;
		D3D11_TEXTURE2D_DESC td = {};
		td.Width = w0;
		td.Height = h0;
		td.MipLevels = mips;
		td.ArraySize = 1;
		td.Format = DXGI_FORMAT_R32_FLOAT;
		td.SampleDesc.Count = 1;
		td.Usage = D3D11_USAGE_DEFAULT;
		td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
		bool ok = SUCCEEDED(m_pDevice->CreateTexture2D(&td, nullptr, &s_hiz.tex));
		if (ok)
			ok = SUCCEEDED(m_pDevice->CreateShaderResourceView(s_hiz.tex, nullptr, &s_hiz.srvAll));
		for (UINT m = 0; ok && m < mips; ++m)
		{
			D3D11_SHADER_RESOURCE_VIEW_DESC sd = {};
			sd.Format = DXGI_FORMAT_R32_FLOAT;
			sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
			sd.Texture2D.MostDetailedMip = m;
			sd.Texture2D.MipLevels = 1;
			ID3D11ShaderResourceView* pS = nullptr;
			ok = SUCCEEDED(m_pDevice->CreateShaderResourceView(s_hiz.tex, &sd, &pS));
			s_hiz.srvMip.push_back(pS);
			D3D11_UNORDERED_ACCESS_VIEW_DESC ud = {};
			ud.Format = DXGI_FORMAT_R32_FLOAT;
			ud.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE2D;
			ud.Texture2D.MipSlice = m;
			ID3D11UnorderedAccessView* pU = nullptr;
			if (ok)
				ok = SUCCEEDED(m_pDevice->CreateUnorderedAccessView(s_hiz.tex, &ud, &pU));
			s_hiz.uavMip.push_back(pU);
		}
		// Readback level: the first mip at most 256 texels wide (1080p: the full
		// 240x135 level, ~130 KB a frame) - fine enough for mobs and items.
		UINT rbMip = 0, rbW = w0, rbH = h0;
		while (rbW > 256 && rbMip + 1 < mips)
		{
			++rbMip;
			rbW = (std::max)(1u, w0 >> rbMip);
			rbH = (std::max)(1u, h0 >> rbMip);
		}
		for (int i = 0; ok && i < SHiZState::RB; ++i)
		{
			D3D11_TEXTURE2D_DESC sd = {};
			sd.Width = rbW;
			sd.Height = rbH;
			sd.MipLevels = 1;
			sd.ArraySize = 1;
			sd.Format = DXGI_FORMAT_R32_FLOAT;
			sd.SampleDesc.Count = 1;
			sd.Usage = D3D11_USAGE_STAGING;
			sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
			ok = SUCCEEDED(m_pDevice->CreateTexture2D(&sd, nullptr, &s_hiz.staging[i]));
		}
		if (!s_hiz.cb && ok)
		{
			D3D11_BUFFER_DESC bd = {};
			bd.ByteWidth = sizeof(SHiZCB);
			bd.Usage = D3D11_USAGE_DYNAMIC;
			bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
			bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
			ok = SUCCEEDED(m_pDevice->CreateBuffer(&bd, nullptr, &s_hiz.cb));
		}
		if (!ok)
		{
			HiZReleaseTextures();
			return;
		}
		s_hiz.w = w0;
		s_hiz.h = h0;
		s_hiz.mips = mips;
		s_hiz.srcW = srcW;
		s_hiz.srcH = srcH;
		s_hiz.rbMip = rbMip;
		s_hiz.rbW = rbW;
		s_hiz.rbH = rbH;
	}

	ID3D11ShaderResourceView* nullSRV = nullptr;
	ID3D11UnorderedAccessView* nullUAV = nullptr;
	m_pContext->CSSetConstantBuffers(0, 1, &s_hiz.cb);
	UINT prevW = srcW, prevH = srcH;
	for (UINT m = 0; m < s_hiz.mips; ++m)
	{
		const UINT dw = (std::max)(1u, s_hiz.w >> m), dh = (std::max)(1u, s_hiz.h >> m);
		D3D11_MAPPED_SUBRESOURCE mapped;
		if (FAILED(m_pContext->Map(s_hiz.cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
			break;
		SHiZCB cb = { { dw, dh, prevW, prevH }, { m == 0 ? 0u : 1u, 0u, 0u, 0u } };
		memcpy(mapped.pData, &cb, sizeof(cb));
		m_pContext->Unmap(s_hiz.cb, 0);
		ID3D11ShaderResourceView* pSrc = (m == 0) ? pDepthSRV : s_hiz.srvMip[m - 1];
		m_pContext->CSSetShaderResources(0, 1, &pSrc);
		m_pContext->CSSetUnorderedAccessViews(0, 1, &s_hiz.uavMip[m], nullptr);
		DispatchCompute(CS_HIZ_BUILD, (dw + 7) / 8, (dh + 7) / 8);
		m_pContext->CSSetUnorderedAccessViews(0, 1, &nullUAV, nullptr);
		m_pContext->CSSetShaderResources(0, 1, &nullSRV);
		prevW = dw;
		prevH = dh;
	}
	ID3D11Buffer* nullCB = nullptr;
	m_pContext->CSSetConstantBuffers(0, 1, &nullCB);
	m_pContext->CSSetShader(nullptr, nullptr, 0);

	memcpy(s_hiz.vp, s_hiz.capVP, sizeof(s_hiz.vp));
	memcpy(s_hiz.eye, s_hiz.capEye, sizeof(s_hiz.eye));
	memcpy(s_hiz.p, s_hiz.capP, sizeof(s_hiz.p));
	memcpy(s_hiz.fwd, s_hiz.capFwd, sizeof(s_hiz.fwd));
	s_hiz.valid = true;

	// CPU copy for the trees: queue this frame, read the oldest one that is ready.
	const UINT slot = s_hiz.rbIndex;
	m_pContext->CopySubresourceRegion(s_hiz.staging[slot], 0, 0, 0, 0, s_hiz.tex, s_hiz.rbMip, nullptr);
	memcpy(s_hiz.rbVP[slot], s_hiz.vp, sizeof(s_hiz.vp));
	memcpy(s_hiz.rbEye[slot], s_hiz.eye, sizeof(s_hiz.eye));
	memcpy(s_hiz.rbP[slot], s_hiz.p, sizeof(s_hiz.p));
	memcpy(s_hiz.rbFwd[slot], s_hiz.fwd, sizeof(s_hiz.fwd));
	s_hiz.rbPending[slot] = true;
	s_hiz.rbIndex = (slot + 1) % SHiZState::RB;
	const UINT oldest = s_hiz.rbIndex; // written RB-1 frames ago
	if (s_hiz.rbPending[oldest])
	{
		D3D11_MAPPED_SUBRESOURCE mapped;
		if (SUCCEEDED(m_pContext->Map(s_hiz.staging[oldest], 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &mapped)))
		{
			s_hiz.cpu.resize((size_t)s_hiz.rbW * s_hiz.rbH);
			for (UINT y = 0; y < s_hiz.rbH; ++y)
				memcpy(&s_hiz.cpu[(size_t)y * s_hiz.rbW], (const BYTE*)mapped.pData + (size_t)y * mapped.RowPitch, s_hiz.rbW * sizeof(float));
			m_pContext->Unmap(s_hiz.staging[oldest], 0);
			memcpy(s_hiz.cpuVP, s_hiz.rbVP[oldest], sizeof(s_hiz.cpuVP));
			memcpy(s_hiz.cpuEye, s_hiz.rbEye[oldest], sizeof(s_hiz.cpuEye));
			memcpy(s_hiz.cpuP, s_hiz.rbP[oldest], sizeof(s_hiz.cpuP));
			memcpy(s_hiz.cpuFwd, s_hiz.rbFwd[oldest], sizeof(s_hiz.cpuFwd));
			s_hiz.cpuW = s_hiz.rbW;
			s_hiz.cpuH = s_hiz.rbH;
			s_hiz.cpuValid = true;
			// CPU max chain (texel size doubles each level, last row/col takes the rest).
			s_hiz.cpuMip.resize(1);
			s_hiz.cpuMipW.assign(1, s_hiz.cpuW);
			s_hiz.cpuMipH.assign(1, s_hiz.cpuH);
			s_hiz.cpuMip[0] = s_hiz.cpu;
			while (s_hiz.cpuMipW.back() > 1 || s_hiz.cpuMipH.back() > 1)
			{
				const UINT pw = s_hiz.cpuMipW.back(), ph = s_hiz.cpuMipH.back();
				const UINT nw = (std::max)(1u, pw / 2), nh = (std::max)(1u, ph / 2);
				std::vector<float> next((size_t)nw * nh, 0.0f);
				const std::vector<float>& prev = s_hiz.cpuMip.back();
				for (UINT y = 0; y < ph; ++y)
				{
					const UINT ny = (std::min)(y / 2, nh - 1);
					for (UINT x = 0; x < pw; ++x)
					{
						const UINT nx = (std::min)(x / 2, nw - 1);
						float& d = next[(size_t)ny * nw + nx];
						d = (std::max)(d, prev[(size_t)y * pw + x]);
					}
				}
				s_hiz.cpuMip.push_back(std::move(next));
				s_hiz.cpuMipW.push_back(nw);
				s_hiz.cpuMipH.push_back(nh);
			}
			s_hiz.rbPending[oldest] = false;
		}
	}
}

bool CShaderManager::GetHiZForGpu(ID3D11ShaderResourceView** ppSRV, float viewProj[16], float eye[3], float info[4], UINT& mips) const
{
	if (!s_hiz.valid || !s_hiz.srvAll || !ppSRV)
		return false;
	// The pyramid is one frame old: after a camera jump / fast turn it is not
	// a safe occluder for this frame.
	const float dx = m_cbPerFrame.vCameraPos.x - s_hiz.eye[0];
	const float dy = m_cbPerFrame.vCameraPos.y - s_hiz.eye[1];
	const float dz = m_cbPerFrame.vCameraPos.z - s_hiz.eye[2];
	if (dx * dx + dy * dy + dz * dz > 300.0f * 300.0f)
		return false;
	const Matrix& view = m_Matrices[MATRIX_VIEW];
	float fx = view._13, fy = view._23, fz = view._33;
	const float fl = sqrtf(fx * fx + fy * fy + fz * fz);
	if (fl < 1e-6f || (fx * s_hiz.fwd[0] + fy * s_hiz.fwd[1] + fz * s_hiz.fwd[2]) / fl < 0.94f)
		return false;
	*ppSRV = s_hiz.srvAll;
	memcpy(viewProj, s_hiz.vp, sizeof(s_hiz.vp));
	memcpy(eye, s_hiz.eye, sizeof(s_hiz.eye));
	info[0] = s_hiz.p[0];
	info[1] = s_hiz.p[1];
	info[2] = (float)s_hiz.srcW;
	info[3] = (float)s_hiz.srcH;
	mips = s_hiz.mips;
	return true;
}

bool CShaderManager::IsSphereOccludedCPU(float x, float y, float z, float radius) const
{
	if (!s_hiz.cpuValid || s_hiz.cpuMip.empty() || s_hiz.srcW == 0 || !s_hiz.mainValid)
		return false;
	// Jump / fast-turn guard: readback camera vs. the latest main camera.
	const float dx = s_hiz.mainEye[0] - s_hiz.cpuEye[0];
	const float dy = s_hiz.mainEye[1] - s_hiz.cpuEye[1];
	const float dz = s_hiz.mainEye[2] - s_hiz.cpuEye[2];
	if (dx * dx + dy * dy + dz * dz > 300.0f * 300.0f)
		return false;
	if (s_hiz.mainFwd[0] * s_hiz.cpuFwd[0] + s_hiz.mainFwd[1] * s_hiz.cpuFwd[1] + s_hiz.mainFwd[2] * s_hiz.cpuFwd[2] < 0.94f)
		return false;

	// Projected size -> level with at most ~4x4 texels to read.
	const float* m = s_hiz.cpuVP;
	const float cw = x * m[3] + y * m[7] + z * m[11] + m[15];
	if (cw - radius < 30.0f)
		return false;
	const float rPx = radius * (std::max)(fabsf(s_hiz.cpuP[0]) * s_hiz.srcW, fabsf(s_hiz.cpuP[1]) * s_hiz.srcH) / cw * 1.25f;
	const UINT basePx = 8u << s_hiz.rbMip;
	UINT level = 0;
	while (level + 1 < s_hiz.cpuMip.size() && rPx > (float)(basePx << level) * 2.0f)
		++level;
	return HiZSphereOccluded(s_hiz.cpuVP, s_hiz.cpuEye, s_hiz.cpuP, s_hiz.cpuMip[level].data(),
		s_hiz.cpuMipW[level], s_hiz.cpuMipH[level], s_hiz.srcW, s_hiz.srcH, basePx << level, x, y, z, radius);
}

bool CShaderManager::ms_bOcclusionTextTails = false;

bool CShaderManager::IsOccludedCached(const void* key, float x, float y, float z, float radius, bool requireMainPass)
{
	if (!key || (requireMainPass && !m_bOcclusionPass))
		return false;
	struct SEntry { UINT lastFrame = 0xFFFFFFFFu; BYTE count = 0; };
	static std::unordered_map<const void*, SEntry> s_cache;
	static UINT s_lastPrune = 0;
	const UINT frame = (UINT)GetFrameCount();
	SEntry& e = s_cache[key];
	if (e.lastFrame != frame)
	{
		// A gap (object not tested last frame) restarts the count.
		if (e.lastFrame + 1 != frame)
			e.count = 0;
		if (IsSphereOccludedCPU(x, y, z, radius))
			e.count = (BYTE)(std::min)(255, e.count + 1);
		else
			e.count = 0;
		e.lastFrame = frame;
	}
	if (frame - s_lastPrune > 600)
	{
		s_lastPrune = frame;
		for (auto it = s_cache.begin(); it != s_cache.end();)
		{
			if (frame - it->second.lastFrame > 600)
				it = s_cache.erase(it);
			else
				++it;
		}
	}
	return e.count >= 2;
}
