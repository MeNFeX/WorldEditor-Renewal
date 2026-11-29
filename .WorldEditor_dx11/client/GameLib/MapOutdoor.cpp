#include "StdAfx.h"
#include "../eterlib/StateManager.h"
#include "../eterlib/Camera.h"
#include "../PRTerrainLib/StdAfx.h"
#include "../EffectLib/EffectManager.h"
#include "../eterBase/ClientPath.h"
#include "../eterBase/ClientDebugFiles.h"

#include "MapOutdoor.h"
#include "FlyingObjectManager.h"
#include "MapUtil.h"
#include "TerrainPatch.h"
#include "AreaTerrain.h"
#include "PropertyManager.h"
#include "../eterlib/AttributeData.h"
#include "../eterlib/ResourceManager.h"
#include "../UserInterface/PythonBackground.h"
#include "../UserInterface/Locale_inc.h"
#include <math.h>
#include "../eterlib/ShaderManager.h"
#include "TerrainTextureNormal.h"
#include "../UserInterface/Locale_inc.h"
#include "../UserInterface/PythonSystem.h"
#include "../SphereLib/frustum.h"

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
void CMapOutdoor::CreateShadowmapShaders()
{
}

void CMapOutdoor::ReleaseShadowmapShaders()
{
#ifdef AET2_GRASS_GPU
	ReleaseGrass();
#endif
}
#endif

//#define USE_LEVEL
// unsigned int uiNumSplat;

struct FGetObjectHeight
{
	bool m_bHeightFound;
	float m_fReturnHeight;
	float m_fRequestX, m_fRequestY;
	FGetObjectHeight(float fRequestX, float fRequestY)
	{
		m_fRequestX=fRequestX;
		m_fRequestY=fRequestY;
		m_bHeightFound=false;
		m_fReturnHeight=0.0f;
	}
	void operator () (CGraphicObjectInstance * pObject)
	{
		if (pObject->GetObjectHeight(m_fRequestX, m_fRequestY, &m_fReturnHeight))
		{
#ifdef SPHERELIB_STRICT
			printf("FIND %f\n", m_fReturnHeight);
#endif
			m_bHeightFound = true;
		}
	}
};

struct FCollectObjectHeights
{
	float m_fRequestX, m_fRequestY;
	std::vector<float> m_kVec_fHeights;

	FCollectObjectHeights(float fRequestX, float fRequestY)
		: m_fRequestX(fRequestX), m_fRequestY(fRequestY)
	{
	}

	void operator () (CGraphicObjectInstance * pObject)
	{
		float fHeight = 0.0f;
		if (pObject->GetObjectHeight(m_fRequestX, m_fRequestY, &fHeight))
			m_kVec_fHeights.push_back(fHeight);
	}
};

static const float VERTICAL_SNAP_THRESHOLD = 200.0f;

static float ChooseBestHeight(float fTerrainHeight, const std::vector<float>& heights, float fCurrentZ)
{
	float fBestHeight = fTerrainHeight;
	for (size_t i = 0; i < heights.size(); ++i)
	{
		float fSurface = heights[i];
		if (fSurface <= fCurrentZ + VERTICAL_SNAP_THRESHOLD)
		{
			if (fSurface > fBestHeight)
				fBestHeight = fSurface;
		}
	}
	return fBestHeight;
}

struct FGetPickingPoint
{
	Vector3 m_v3Start;
	Vector3 m_v3Dir;
	Vector3 m_v3PickingPoint;
	bool		m_bPicked;

	FGetPickingPoint(Vector3 & v3Start, Vector3 & v3Dir) : m_v3Start(v3Start), m_v3Dir(v3Dir), m_bPicked(false) {}
	void operator() (CGraphicObjectInstance * pInstance)
	{
		if( pInstance && pInstance->GetType() == CGraphicThingInstance::ID )
		{
			CGraphicThingInstance * pThing = (CGraphicThingInstance *)pInstance;
			if (!pThing->IsObjectHeight())
				return;

			float fX, fY, fZ;
			if (pThing->Picking(m_v3Start, m_v3Dir, fX, fY))
			{
				if (pThing->GetObjectHeight(fX, -fY, &fZ))
				{
					m_v3PickingPoint.x = fX;
					m_v3PickingPoint.y = fY;
					m_v3PickingPoint.z = fZ;
					m_bPicked = true;
				}
			}
		}
	}
};

CMapOutdoor::CMapOutdoor()
{
#ifdef ENABLE_MAP_INSTANCE_CACHE
	++ms_iAliveInstanceCount;
#endif
	m_dwMarkedPatchDrawCount = 0;

	CGraphicImage * pAlphaFogImage = (CGraphicImage *) CResourceManager::Instance().GetResourcePointer("D:/ymir work/special/fog.tga");
	CGraphicImage * pAttrImage = (CGraphicImage *)CResourceManager::Instance().GetResourcePointer("d:/ymir work/special/white.dds");
	CGraphicImage * pBuildTransparentImage = (CGraphicImage *)CResourceManager::Instance().GetResourcePointer("d:/ymir Work/special/PCBlockerAlpha.dds");
	m_AlphaFogImageInstance.SetImagePointer(pAlphaFogImage);
	m_attrImageInstance.SetImagePointer(pAttrImage);
	m_BuildingTransparentImageInstance.SetImagePointer(pBuildTransparentImage);

	Initialize();

	__SoftwareTransformPatch_Initialize();
	__SoftwareTransformPatch_Create();
}

CMapOutdoor::~CMapOutdoor()
{
	__SoftwareTransformPatch_Destroy();

	// 2004.10.14.myevan.TEMP_CAreaLoaderThread
	//ms_AreaLoaderThread.Shutdown();
	Destroy();
#ifdef ENABLE_MAP_INSTANCE_CACHE
	if (ms_iAliveInstanceCount > 0)
		--ms_iAliveInstanceCount;
#endif
}

bool CMapOutdoor::Initialize()
{
	BYTE i;
	for (i = 0; i < AROUND_AREA_NUM; ++i)
	{
 		m_pArea[i] = NULL;
		m_pTerrain[i] = NULL;
	}

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	m_iPreloadAreaIndex = 0;
	m_dwPreloadObjectIndex = 0;
	m_bPreloadObjectsActive = false;
#endif

	m_pTerrainPatchProxyList = NULL;

#ifdef ENABLE_GODRAYS
	m_bGodRaysEnabled = false;
#else
	m_bGodRaysEnabled = false;
#endif
	m_fGodRaysDensity = 0.65f;
	m_fGodRaysDecay = 0.92f;
	m_fGodRaysExposure = 0.28f;
	m_fGodRaysIntensity = 0.35f;

	m_lViewRadius	= 0L;
	m_fHeightScale	= 0.0f;

	m_sTerrainCountX = m_sTerrainCountY = 0;

	m_CurCoordinate.m_sTerrainCoordX = -1;
	m_CurCoordinate.m_sTerrainCoordY = -1;
	m_PrevCoordinate.m_sTerrainCoordX = -1;
	m_PrevCoordinate.m_sTerrainCoordY = -1;

	m_EntryPointMap.clear();

	m_lCenterX = m_lCenterY = 0;
	m_lOldReadX = m_lOldReadY = -1;

#ifdef WORLD_EDITOR
	m_pwIndices = NULL;
#else
	memset(m_pwaIndices, 0, sizeof(m_pwaIndices));
	for (i = 0; i < TERRAINPATCH_LODMAX; ++i)
		m_IndexBuffer[i].Destroy();
#endif

	m_bSettingTerrainVisible = false;
	m_bDrawWireFrame	= false;
	m_bDrawShadow		= false;
	m_bDrawChrShadow	= false;
	m_bCharShadowMatrixReady = false;
	MatrixIdentity(&m_matCharShadowForTerrain);

	m_iSplatLimit = 50000;

	m_wPatchCount = 0;

	m_pRootNode = NULL;

	//////////////////////////////////////////////////////////////////////////
	// Character Shadow
	for (int iCascade = 0; iCascade < 4; ++iCascade)
	{
		m_lpShadowMapTexture[iCascade] = NULL;
		m_lpShadowMapSRV[iCascade] = NULL;
		m_lpShadowMapRTV[iCascade] = NULL;
		m_lpShadowMapDSV[iCascade] = NULL;
		m_bShadowCascadeValid[iCascade] = false;
		m_wCascadeMapSize[iCascade] = 512;
	}
	m_lpCharacterShadowMapTexture = NULL;
	m_lpCharacterShadowMapRenderTargetSurface = NULL;
	m_lpCharacterShadowMapDepthSurface = NULL;
	m_lpTreeCookieSRV = NULL;
	m_lpTreeCookieRTV = NULL;
	MatrixIdentity(&m_matTreeShadowForTerrain);
	m_v3CharCookieSnap = Vector3(0.0f, 0.0f, 0.0f);
	m_v3TreeCookieSnap = Vector3(0.0f, 0.0f, 0.0f);
	m_bCharCookieValid = false;
	m_bTreeCookieValid = false;
	m_lpBackupRenderTargetSurface = NULL;
	m_lpBackupDepthSurface = NULL;
	m_pPuddleColorTex = NULL;
	m_pPuddleRTV = NULL;
	m_pPuddleSRV = NULL;
	m_pPuddleDepthTex = NULL;
	m_pPuddleDSV = NULL;
	m_lpBackupPuddleRTV = NULL;
	m_lpBackupPuddleDSV = NULL;
	m_nBackupPuddleViewports = 0;
	m_pGlowBlobTex = NULL;
	m_pGlowBlobSRV = NULL;
	m_fGlowCenterX = 0.0f;
	m_fGlowCenterY = 0.0f;
	m_fGlowHalf = 8000.0f;
	MatrixIdentity(&m_matPuddleReflectVP);
	m_bHasPuddleReflectVP = false;
	m_uPuddleRTWidth = 0;
	m_uPuddleRTHeight = 0;
	memset(&m_WaterReflectionSavedViewport, 0, sizeof(m_WaterReflectionSavedViewport));
	m_bWaterReflectionSavedViewport = false;
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
	m_pWaterReflColorTex = NULL;
	m_pWaterReflRTV = NULL;
	m_pWaterReflSRV = NULL;
	m_pWaterReflDepthTex = NULL;
	m_pWaterReflDSV = NULL;
	MatrixIdentity(&m_matWaterReflectVP);
	m_bHasWaterReflectVP = false;
	m_iWaterReflectionTexWidth = 0;
	m_iWaterReflectionTexHeight = 0;
#endif
	m_bShadowSunLatched = false;
	m_bShadowSunStepped = false;
	m_fShadowSunBlendBoost = 0.0f;
	m_bShadowRenderActive = false;
	m_dwShadowFrameIndex = 0;
	m_fShadowOpacity = 80.0f;
	m_wShadowMapSize = 1024;
	m_iShadowCascadeCount = 4;
	// local 600 → mid 2800 → 5000 → 10000 (detail-preserving texel density).
	m_fCascadeSize[0] = SHADOW_LOCAL_MAP_SIZE;
	m_fCascadeSize[1] = (SHADOW_LOCAL_MAP_SIZE + SHADOW_BIG_MAP_SIZE) * 0.5f;
	m_fCascadeSize[2] = SHADOW_BIG_MAP_SIZE;
	m_fCascadeSize[3] = SHADOW_BIG_MAP_SIZE * 2.0f;
	m_v3ShadowSunDir = Vector3(-0.552f, -0.552f, 0.625f);
	for (int iCascadeCenter = 0; iCascadeCenter < 4; ++iCascadeCenter)
		m_v3ShadowCascadeCenter[iCascadeCenter] = Vector3(0.0f, 0.0f, 0.0f);
	m_current_v3SunPosition = Vector3(-0.707f, -0.300f, 0.707f);
	MatrixIdentity(&m_matLightProj);
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
	MatrixIdentity(&m_MatLightViewProj);
	MatrixIdentity(&m_matDepthShadowViewProj);
	MatrixIdentity(&m_matDepthShadowViewProjLocal);
	MatrixIdentity(&m_MatLightViewProj2);
	MatrixIdentity(&m_matCharShadowUV);
	m_v3DepthShadowEye = m_current_v3SunPosition;
	m_bCharacterShadowPassActive = false;
	m_bDepthShadowPassActive = false;
	m_bDepthShadowMatricesReady = false;
#endif
	// Character Shadow
	//////////////////////////////////////////////////////////////////////////

	m_iRenderedPatchNum = 0;
	m_iRenderedSplatNum = 0;

	//////////////////////////////////////////////////////////////////////////
	m_fOpaqueWaterDepth = 400.0f;

	//////////////////////////////////////////////////////////////////////////
	m_TerrainVector.clear();
#ifndef ENABLE_MAP_PERFORMANCE
	m_TerrainDeleteVector.clear();
	m_TerrainLoadRequestVector.clear();
	m_TerrainLoadWaitVector.clear();
#endif

	m_AreaVector.clear();
#ifndef ENABLE_MAP_PERFORMANCE
	m_AreaDeleteVector.clear();
	m_AreaLoadRequestVector.clear();
	m_AreaLoadWaitVector.clear();
#endif
	//////////////////////////////////////////////////////////////////////////

	m_PatchVector.clear();

	// 2004.10.14.myevan.TEMP_CAreaLoaderThread
	//m_bBGLoadingEnable = false;
	m_eTerrainRenderSort = DISTANCE_SORT;

	MatrixIdentity(&m_matWorldForCommonUse);

	InitializeFog();
	InitializeVisibleParts();

	m_dwBaseX = 0;
	m_dwBaseY = 0;

	m_settings_envDataName = "";
	m_bShowEntirePatchTextureCount = false;
	m_bTransparentTree = true;

	CMapBase::Clear();

	__XMasTree_Initialize();
	SpecialEffect_Destroy();

	m_bEnableTerrainOnlyForHeight = FALSE;
	m_bEnablePortal = FALSE;
	m_kObjHeightCells.clear();
	m_dwObjHeightCacheThread = GetCurrentThreadId();

	m_wShadowMapSize = 512;
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
	CreateShadowmapShaders();
#endif
	return true;
}


bool CMapOutdoor::Destroy()
{
	m_bEnableTerrainOnlyForHeight = FALSE;
	m_kObjHeightCells.clear();
	m_bEnablePortal = FALSE;

	XMasTree_Destroy();

	DestroyTerrain();
 	DestroyArea();
	DestroyTerrainPatchProxyList();

	FreeQuadTree();
	ReleaseCharacterShadowTexture();
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
	ReleaseShadowmapShaders();
	DestroyGlowLightingResources();
#endif

	// Shared pools + SpeedTree forest are process-wide. Only tear them down when
	// this is the last live CMapOutdoor (parked maps keep their Area/Terrain alive).
#ifdef ENABLE_MAP_INSTANCE_CACHE
	const bool bLastInstance = (ms_iAliveInstanceCount <= 1);
#else
	const bool bLastInstance = true;
#endif
	if (bLastInstance)
	{
		ReleaseWaterRenderResources();
		CTerrain::DestroySystem();
		CArea::DestroySystem();
	}

	RemoveAllMonsterAreaInfo();

	m_rkList_kGuildArea.clear();
	m_kPool_kMonsterAreaInfo.Destroy();
	m_AlphaFogImageInstance.Destroy();

	return true;
}

void CMapOutdoor::Clear()
{
	UnloadWaterTexture();
	Destroy();		// ï¿½ï¿½ï¿½ï¿½
	Initialize();	// ï¿½Ê±ï¿½È­
}

#ifdef ENABLE_MAP_INSTANCE_CACHE
int CMapOutdoor::ms_iAliveInstanceCount = 0;

#ifdef AET2_CUSTOM_VEGETATION
#include "../AthVegetation/VegetationManager.h"
#endif

// Park: hide + unregister from the process-wide cull tree so parked props cannot
// inflate GetHeight / VisibilityCallback while another map is active.
// Resume: re-show + re-register + force a full spatial remount in Update().
static void MapOutdoor_SetAreaParked(CArea* pArea, bool bPark)
{
	if (!pArea)
		return;
	const DWORD dwCount = pArea->GetObjectInstanceCount();
	for (DWORD i = 0; i < dwCount; ++i)
	{
		const CArea::TObjectInstance* pObj = NULL;
		if (!pArea->GetObjectInstancePointer(i, &pObj) || !pObj)
			continue;

		if (pObj->pTree)
		{
			if (bPark)
			{
				pObj->pTree->Hide();
				pObj->pTree->UnregisterBoundingSphere();
			}
			else
			{
				pObj->pTree->Show();
				pObj->pTree->RegisterBoundingSphere();
			}
		}
#ifdef AET2_CUSTOM_VEGETATION
		if (pObj->vegHandle != 0xffffffffu && CVegetationManager::InstancePtr() &&
			CVegetationManager::Instance().IsInitialized())
		{
			CVegetationManager::Instance().SetInstanceParked(pObj->vegHandle, bPark);
		}
#endif
		if (pObj->pThingInstance)
		{
			if (bPark)
			{
				pObj->pThingInstance->Hide();
				pObj->pThingInstance->UnregisterBoundingSphere();
			}
			else
			{
				pObj->pThingInstance->Show();
				pObj->pThingInstance->RegisterBoundingSphere();
			}
		}
		if (pObj->pDungeonBlock)
		{
			if (bPark)
			{
				pObj->pDungeonBlock->Hide();
				pObj->pDungeonBlock->UnregisterBoundingSphere();
			}
			else
			{
				pObj->pDungeonBlock->Show();
				pObj->pDungeonBlock->RegisterBoundingSphere();
			}
		}
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
		if (pObj->dwEffectInstanceIndex)
		{
			CEffectInstance* pFx = reinterpret_cast<CEffectInstance*>(pObj->dwEffectInstanceIndex);
			if (pFx)
			{
				if (bPark)
					pFx->Hide();
				else
					pFx->Show();
			}
		}
#else
		if (pObj->dwEffectInstanceIndex != 0xffffffff)
		{
			CEffectInstance* pFx = NULL;
			if (CEffectManager::Instance().GetEffectInstance((DWORD)pObj->dwEffectInstanceIndex, &pFx) && pFx)
			{
				if (bPark)
					pFx->Hide();
				else
					pFx->Show();
			}
		}
#endif
	}
}

void CMapOutdoor::ParkForCache()
{
	Leave();
	for (DWORD i = 0; i < m_AreaVector.size(); ++i)
		MapOutdoor_SetAreaParked(m_AreaVector[i], true);
	// Drop shadow RTs while parked — recreate on Resume (VRAM).
	ReleaseCharacterShadowTexture();
}

void CMapOutdoor::ResumeFromCache(float x, float y, float z)
{
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
	CreateShadowmapShaders();
#endif
	CreateCharacterShadowTexture();
	// Invalidate CSM so light matrices rebuild for the new player position.
	m_bShadowSunLatched = false;
	m_bShadowSunStepped = false;
	m_fShadowSunBlendBoost = 0.0f;
	m_bShadowRenderActive = false;
	m_dwShadowFrameIndex = 0;
	m_bCharCookieValid = false;
	m_bTreeCookieValid = false;
	for (int i = 0; i < CSM_NUM_CASCADES; ++i)
	{
		m_bShadowCascadeValid[i] = false;
		m_v3ShadowCascadeCenter[i] = Vector3(0.0f, 0.0f, 0.0f);
	}
	for (DWORD i = 0; i < m_AreaVector.size(); ++i)
		MapOutdoor_SetAreaParked(m_AreaVector[i], false);

	// Force Update() to remount terrain/area pointers around the warp position.
	m_PrevCoordinate.m_sTerrainCoordX = -1;
	m_PrevCoordinate.m_sTerrainCoordY = -1;
	m_lOldReadX = -1;
	m_lOldReadY = -1;
	__HeightCache_Init();

	Enter();
	Update(x, y, z);
#ifdef AET2_GRASS_GPU
	// Cache resume can leave an empty carpet after a prior ReleaseGrass; force
	// bootstrap. mapWithGrass is decided by RenderGrassHelper (dungeon-aware).
	RefreshGrassPlacement();
#endif
}
#endif

bool CMapOutdoor::SetTerrainCount(short sTerrainCountX, short sTerrainCountY)
{
	if (0 == sTerrainCountX || MAX_MAPSIZE < sTerrainCountX)
		return false;

	if (0 == sTerrainCountY || MAX_MAPSIZE < sTerrainCountY)
		return false;

	m_sTerrainCountX = sTerrainCountX;
	m_sTerrainCountY = sTerrainCountY;
	return true;
}

void CMapOutdoor::OnBeginEnvironment()
{
	if (!mc_pEnvironmentData)
		return;

	CAthTreeForestDX11& rkForest = CAthTreeForestDX11::Instance();
	// Use wind override from game options if set, otherwise use environment data
	float fBaseWind = rkForest.HasEnvWindOverride() ? rkForest.GetEnvWindOverride() : mc_pEnvironmentData->fWindStrength;
	rkForest.SetWindStrength(fBaseWind * rkForest.GetTreeWindMultiplier());
}

void CMapOutdoor::OnSetEnvironmentDataPtr()
{
	SetEnvironmentScreenFilter();
	SetEnvironmentSkyBox();
	SetEnvironmentLensFlare();

	// Keep latch — blend sun/shadows smoothly to new ENV (not instant snap,
	// not 0.5s "replay" steps).
	m_fShadowSunBlendBoost = 1.25f;
	InvalidateTreeCookie();
}

void CMapOutdoor::OnResetEnvironmentDataPtr()
{
	m_SkyBox.Unload();
	SetEnvironmentScreenFilter();
	SetEnvironmentSkyBox();
	SetEnvironmentLensFlare();
	m_fShadowSunBlendBoost = 1.25f;
	InvalidateTreeCookie();
}

void CMapOutdoor::SetEnvironmentScreenFilter()
{
	if (!mc_pEnvironmentData)
		return;

	m_ScreenFilter.SetEnable(mc_pEnvironmentData->bFilteringEnable);
	m_ScreenFilter.SetBlendType(mc_pEnvironmentData->byFilteringAlphaSrc, mc_pEnvironmentData->byFilteringAlphaDest);
	m_ScreenFilter.SetColor(mc_pEnvironmentData->FilteringColor);
}

void CMapOutdoor::SetEnvironmentSkyBox()
{
	if (!mc_pEnvironmentData)
		return;

	// Dungeon / ceiling maps: no skybox faces + black gradient. Mark so procedural
	// Sky-Modus and bright fog tints cannot wash the void white.
	const bool bEnclosed = Environment_IsEnclosedNoSky(*mc_pEnvironmentData);
	CSkyBox::SetEnclosedNoSky(bEnclosed);
	// Hide underlay terrain (often bright/white placeholder) — same as classic RegisterDungeonMapName.
	// Low cookie lighting made that terrain read as a white void when dungeon blocks didn't cover it.
	// Only set TRUE here; map reload / Initialize() clears it for outdoor maps.
	Frustum::Instance().isIndoor = bEnclosed;
	if (bEnclosed)
		EnableTerrainOnlyForHeight(TRUE);

	m_SkyBox.SetSkyBoxScale(mc_pEnvironmentData->v3SkyBoxScale);
	m_SkyBox.SetGradientLevel(mc_pEnvironmentData->bySkyBoxGradientLevelUpper, mc_pEnvironmentData->bySkyBoxGradientLevelLower);
	m_SkyBox.SetRenderMode( (mc_pEnvironmentData->bSkyBoxTextureRenderMode == TRUE) ? CSkyObject::SKY_RENDER_MODE_TEXTURE : CSkyObject::SKY_RENDER_MODE_DIFFUSE);

	for( int i = 0; i < 6; ++i )
	{
		if (!mc_pEnvironmentData->strSkyBoxFaceFileName[i].empty())
			m_SkyBox.SetFaceTexture( mc_pEnvironmentData->strSkyBoxFaceFileName[i].c_str(), i );
	}

	if (!mc_pEnvironmentData->strCloudTextureFileName.empty())
		m_SkyBox.SetCloudTexture(mc_pEnvironmentData->strCloudTextureFileName.c_str());

	m_SkyBox.SetCloudScale(mc_pEnvironmentData->v2CloudScale);
	m_SkyBox.SetCloudHeight(mc_pEnvironmentData->fCloudHeight);
	m_SkyBox.SetCloudTextureScale(mc_pEnvironmentData->v2CloudTextureScale);
	m_SkyBox.SetCloudScrollSpeed(mc_pEnvironmentData->v2CloudSpeed);
	m_SkyBox.Refresh();

	// Temporary
	m_SkyBox.SetCloudColor(mc_pEnvironmentData->CloudGradientColor, mc_pEnvironmentData->CloudGradientColor, 1);

	if (!mc_pEnvironmentData->SkyBoxGradientColorVector.empty())
		m_SkyBox.SetSkyColor(mc_pEnvironmentData->SkyBoxGradientColorVector, mc_pEnvironmentData->SkyBoxGradientColorVector, 1);
	// Temporary

	m_SkyBox.StartTransition();
}

void CMapOutdoor::SetEnvironmentLensFlare()
{
	if (!mc_pEnvironmentData)
		return;

	bool bEnable = (mc_pEnvironmentData->bLensFlareEnable == 1);
	bool bMain = (mc_pEnvironmentData->bMainFlareEnable == 1);
#ifdef AETHERUM2_SYSTEM_GRAFIC
	// LOW preset: no lens flare
	if (CPythonSystem::Instance().GetRenderPreset() == 1)
	{
		bEnable = false;
		bMain = false;
	}
#endif
	m_LensFlare.CharacterizeFlare(bEnable, bMain,
								  mc_pEnvironmentData->fLensFlareMaxBrightness,
								  mc_pEnvironmentData->LensFlareBrightnessColor);

	m_LensFlare.Initialize("d:/ymir work/environment");

	if (bMain && !mc_pEnvironmentData->strMainFlareTextureFileName.empty())
		m_LensFlare.SetMainFlare(mc_pEnvironmentData->strMainFlareTextureFileName.c_str(),
								 mc_pEnvironmentData->fMainFlareSize);

#ifdef ENABLE_CELESTIAL_BODY
	m_SkyBox.SetCelestialBodyTexture(
		mc_pEnvironmentData->strMainFlareTextureFileName.c_str(),
		NULL);
#endif
}

void CMapOutdoor::SetWireframe(bool bWireFrame)
{
	m_bDrawWireFrame = bWireFrame;
}

bool CMapOutdoor::IsWireframe()
{
	return m_bDrawWireFrame;
}

//////////////////////////////////////////////////////////////////////////
// TerrainPatchList
//////////////////////////////////////////////////////////////////////////
void CMapOutdoor::CreateTerrainPatchProxyList()
{
	m_wPatchCount = ((m_lViewRadius * 2) / TERRAIN_PATCHSIZE) + 2;

	m_pTerrainPatchProxyList = new CTerrainPatchProxy[m_wPatchCount * m_wPatchCount];

	m_iPatchTerrainVertexCount = (TERRAIN_PATCHSIZE+1)*(TERRAIN_PATCHSIZE+1);
	m_iPatchWaterVertexCount = TERRAIN_PATCHSIZE * TERRAIN_PATCHSIZE * 6;
	m_iPatchTerrainVertexSize = 24;
	m_iPatchWaterVertexSize = 16;

	SetIndexBuffer();
}

void CMapOutdoor::DestroyTerrainPatchProxyList()
{
	if (m_pTerrainPatchProxyList)
	{
		delete [] m_pTerrainPatchProxyList;
		m_pTerrainPatchProxyList = NULL;
	}

#ifdef WORLD_EDITOR
	m_IndexBuffer.Destroy();
#else
	for (int i = 0; i < TERRAINPATCH_LODMAX; ++i)
		m_IndexBuffer[i].Destroy();
#endif
}

//////////////////////////////////////////////////////////////////////////
// Area
//////////////////////////////////////////////////////////////////////////

void CMapOutdoor::EnablePortal(bool bFlag)
{
	m_bEnablePortal = bFlag;

	for (int i = 0; i < AROUND_AREA_NUM; ++i)
		if (m_pArea[i])
			m_pArea[i]->EnablePortal(bFlag);
}

void CMapOutdoor::DestroyArea()
{
	// Null around-slots first (they alias entries in m_AreaVector / delete queue).
	for (int i = 0; i < AROUND_AREA_NUM; ++i)
		m_pArea[i] = NULL;

	// Must Clear()+Free each area — FreeAll() alone does NOT call Clear(), so
	// GraphicThing/Tree/Effect instances leaked and floated after Warp Destroy.
	for (DWORD i = 0; i < m_AreaVector.size(); ++i)
	{
		if (m_AreaVector[i])
			CArea::Delete(m_AreaVector[i]);
	}
	m_AreaVector.clear();

#ifndef ENABLE_MAP_PERFORMANCE
	for (DWORD i = 0; i < m_AreaDeleteVector.size(); ++i)
	{
		if (m_AreaDeleteVector[i])
			CArea::Delete(m_AreaDeleteVector[i]);
	}
	m_AreaDeleteVector.clear();
#endif

#ifdef ENABLE_MAP_INSTANCE_CACHE
	if (ms_iAliveInstanceCount <= 1)
#endif
		CArea::ms_kPool.FreeAll();
}

//////////////////////////////////////////////////////////////////////////
// Terrain
//////////////////////////////////////////////////////////////////////////

void CMapOutdoor::DestroyTerrain()
{
	for (int i = 0; i < AROUND_AREA_NUM; ++i)
		m_pTerrain[i] = NULL;

	for (DWORD i = 0; i < m_TerrainVector.size(); ++i)
	{
		if (m_TerrainVector[i])
			CTerrain::Delete(m_TerrainVector[i]);
	}
	m_TerrainVector.clear();

#ifndef ENABLE_MAP_PERFORMANCE
	for (DWORD i = 0; i < m_TerrainDeleteVector.size(); ++i)
	{
		if (m_TerrainDeleteVector[i])
			CTerrain::Delete(m_TerrainDeleteVector[i]);
	}
	m_TerrainDeleteVector.clear();
#endif

#ifdef ENABLE_MAP_INSTANCE_CACHE
	if (ms_iAliveInstanceCount <= 1)
#endif
		CTerrain::ms_kPool.FreeAll();
}

//////////////////////////////////////////////////////////////////////////
// New
//////////////////////////////////////////////////////////////////////////

bool CMapOutdoor::GetTerrainNum(float fx, float fy, BYTE * pbyTerrainNum)
{
	if (fy < 0)
		fy = -fy;

	int ix, iy;

	PR_FLOAT_TO_INT(fx, ix);
	PR_FLOAT_TO_INT(fy, iy);

	WORD wTerrainNumX = ix / (CTerrainImpl::TERRAIN_XSIZE);
	WORD wTerrainNumY = iy / (CTerrainImpl::TERRAIN_YSIZE);

	return GetTerrainNumFromCoord(wTerrainNumX, wTerrainNumY, pbyTerrainNum);
}

bool CMapOutdoor::GetPickingPoint(Vector3 * v3IntersectPt)
{
	return GetPickingPointWithRay(ms_Ray, v3IntersectPt);
}

bool CMapOutdoor::__PickTerrainHeight(float& fPos, const Vector3& v3Start, const Vector3& v3End, float fStep, float fRayRange, float fLimitRange, Vector3* pv3Pick)
{
	CTerrain * pTerrain;

	Vector3 v3CurPos;

	float fRayRangeInv=1.0f/fRayRange;
	while (fPos < fRayRange && fPos<fLimitRange)
	{
		Vec3Lerp(&v3CurPos, &v3Start, &v3End, fPos*fRayRangeInv);
		BYTE byTerrainNum;
		float fMultiplier = 1.0f;
		if (GetTerrainNum(v3CurPos.x, v3CurPos.y, &byTerrainNum))
		{
			if (GetTerrainPointer(byTerrainNum, &pTerrain))
			{
				int ix, iy;
				PR_FLOAT_TO_INT(v3CurPos.x, ix);
				PR_FLOAT_TO_INT(fabs(v3CurPos.y), iy);
				float fMapHeight = pTerrain->GetHeight(ix, iy);
				if ( fMapHeight >= v3CurPos.z)
				{
					*pv3Pick = v3CurPos;
					return true;
				}
				else
				{
					fMultiplier = fMAX(1.0f, 0.01f * ( v3CurPos.z - fMapHeight ) );
				}
			}
		}
		fPos += fStep * fMultiplier;
	}

	return false;
}
bool CMapOutdoor::GetPickingPointWithRay(const CRay & rRay, Vector3 * v3IntersectPt)
{
	bool bObjectPick = false;
	bool bTerrainPick = false;
	Vector3 v3ObjectPick, v3TerrainPick;

	Vector3 v3Start, v3End, v3Dir, v3CurPos;
 	float fRayRange;
	rRay.GetStartPoint(&v3Start);
	rRay.GetDirection(&v3Dir, &fRayRange);
	rRay.GetEndPoint(&v3End);

	Vector3d v3dStart, v3dEnd;
	v3dStart.Set(v3Start.x, v3Start.y, v3Start.z);
	v3dEnd.Set(v3End.x - v3Start.x, v3End.y - v3Start.y, v3End.z - v3Start.z);

	if (!m_bEnableTerrainOnlyForHeight)
	{
		//DWORD baseTime = timeGetTime();
		CCullingManager & rkCullingMgr = CCullingManager::Instance();
		FGetPickingPoint kGetPickingPoint(v3Start, v3Dir);
		rkCullingMgr.ForInRange2d(v3dStart, &kGetPickingPoint);

		if (kGetPickingPoint.m_bPicked)
		{
			bObjectPick = true;
			v3ObjectPick = kGetPickingPoint.m_v3PickingPoint;
		}
	}

	float fPos = 0.0f;
	//float fStep = 1.0f;
	//float fRayRangeInv=1.0f/fRayRange;

	bTerrainPick=true;
	if (!__PickTerrainHeight(fPos, v3Start, v3End, 5.0f, fRayRange, 5000.0f, &v3TerrainPick))
		if (!__PickTerrainHeight(fPos, v3Start, v3End, 10.0f, fRayRange, 10000.0f, &v3TerrainPick))
			if (!__PickTerrainHeight(fPos, v3Start, v3End, 100.0f, fRayRange, 100000.0f, &v3TerrainPick))
					bTerrainPick=false;


	if (bObjectPick && bTerrainPick)
	{
		const auto vv = (v3TerrainPick - v3Start);
		const auto vv2 = (v3ObjectPick - v3Start);
		if (Vec3Length(&vv2) >= Vec3Length(&vv))
			*v3IntersectPt = v3TerrainPick;
		else
			*v3IntersectPt = v3ObjectPick;
		return true;
	}
	else if (bObjectPick)
	{
		*v3IntersectPt = v3ObjectPick;
		return true;
	}
	else if (bTerrainPick)
	{
		*v3IntersectPt = v3TerrainPick;
		return true;
	}

	return false;
}

bool CMapOutdoor::GetPickingPointWithRayOnlyTerrain(const CRay & rRay, Vector3 * v3IntersectPt)
{
	bool bTerrainPick = false;
	Vector3 v3TerrainPick;

	Vector3 v3Start, v3End, v3Dir, v3CurPos;
 	float fRayRange;
	rRay.GetStartPoint(&v3Start);
	rRay.GetDirection(&v3Dir, &fRayRange);
	rRay.GetEndPoint(&v3End);

	Vector3d v3dStart, v3dEnd;
	v3dStart.Set(v3Start.x, v3Start.y, v3Start.z);
	v3dEnd.Set(v3End.x - v3Start.x, v3End.y - v3Start.y, v3End.z - v3Start.z);



	float fPos = 0.0f;
	bTerrainPick=true;
	if (!__PickTerrainHeight(fPos, v3Start, v3End, 5.0f, fRayRange, 5000.0f, &v3TerrainPick))
		if (!__PickTerrainHeight(fPos, v3Start, v3End, 10.0f, fRayRange, 10000.0f, &v3TerrainPick))
			if (!__PickTerrainHeight(fPos, v3Start, v3End, 100.0f, fRayRange, 100000.0f, &v3TerrainPick))
					bTerrainPick=false;

	if (bTerrainPick)
	{
		*v3IntersectPt = v3TerrainPick;
		return true;
	}

	return false;
}
/*
{
	bool bTerrainPick = false;
	Vector3 v3TerrainPick;

	CTerrain * pTerrain;

	Vector3 v3Start, v3End, v3Dir, v3CurPos;
 	float fRayRange;
	rRay.GetStartPoint(&v3Start);
	rRay.GetDirection(&v3Dir, &fRayRange);
	rRay.GetEndPoint(&v3End);

	Vector3d v3dStart, v3dEnd;
	v3dStart.Set(v3Start.x, v3Start.y, v3Start.z);
	v3dEnd.Set(v3End.x - v3Start.x, v3End.y - v3Start.y, v3End.z - v3Start.z);

	float fAdd = 1.0f / fRayRange;

	float ft = 0.0f;
	while (ft < 1.0f)
	{
		Vec3Lerp(&v3CurPos, &v3Start, &v3End, ft);
		BYTE byTerrainNum;
		float fMultiplier = 1.0f;
		if (GetTerrainNum(v3CurPos.x, v3CurPos.y, &byTerrainNum))
		{
			if (GetTerrainPointer(byTerrainNum, &pTerrain))
			{
				int ix, iy;
				PR_FLOAT_TO_INT(v3CurPos.x, ix);
				PR_FLOAT_TO_INT(fabs(v3CurPos.y), iy);
				float fMapHeight = pTerrain->GetHeight(ix, iy);
				if ( fMapHeight >= v3CurPos.z)
				{
					bTerrainPick = true;
					v3TerrainPick = v3CurPos;
					break;
				}
				else
					fMultiplier = fMAX(1.0f, 0.01f * ( v3CurPos.z - fMapHeight ) );
			}
		}
		ft += fAdd * fMultiplier;
	}

	if (bTerrainPick)
	{
		*v3IntersectPt = v3TerrainPick;
		return true;
	}

	return false;
}
*/

void CMapOutdoor::GetHeightMap(const BYTE & c_rucTerrainNum, WORD ** pwHeightMap)
{
	if (c_rucTerrainNum < 0 || c_rucTerrainNum > AROUND_AREA_NUM - 1 || !m_pTerrain[c_rucTerrainNum])
	{
		*pwHeightMap = NULL;
		return;
	}

	*pwHeightMap = m_pTerrain[c_rucTerrainNum]->GetHeightMap();
}

void CMapOutdoor::GetNormalMap(const BYTE & c_rucTerrainNum, char ** pucNormalMap)
{
	if (c_rucTerrainNum < 0 || c_rucTerrainNum > AROUND_AREA_NUM - 1 || !m_pTerrain[c_rucTerrainNum])
	{
		*pucNormalMap = NULL;
		return;
	}

	*pucNormalMap = m_pTerrain[c_rucTerrainNum]->GetNormalMap();
}

void CMapOutdoor::GetWaterMap(const BYTE & c_rucTerrainNum, BYTE ** pucWaterMap)
{
	if (c_rucTerrainNum < 0 || c_rucTerrainNum > AROUND_AREA_NUM - 1 || !m_pTerrain[c_rucTerrainNum])
	{
		*pucWaterMap = NULL;
		return;
	}

	*pucWaterMap = m_pTerrain[c_rucTerrainNum]->GetWaterMap();
}

void CMapOutdoor::GetWaterHeight(BYTE byTerrainNum, BYTE byWaterNum, long * plWaterHeight)
{
	if (byTerrainNum < 0 || byTerrainNum > AROUND_AREA_NUM - 1 || !m_pTerrain[byTerrainNum])
	{
		*plWaterHeight = -1;
		return;
	}

	m_pTerrain[byTerrainNum]->GetWaterHeight(byWaterNum, plWaterHeight);
}

bool CMapOutdoor::GetWaterHeight(int iX, int iY, long * plWaterHeight)
{
	if (iX < 0 || iY < 0 || iX > m_sTerrainCountX * CTerrainImpl::TERRAIN_XSIZE || iY > m_sTerrainCountY * CTerrainImpl::TERRAIN_YSIZE)
		return false;

	WORD wTerrainCoordX, wTerrainCoordY;
	wTerrainCoordX = iX / CTerrainImpl::TERRAIN_XSIZE;
	wTerrainCoordY = iY / CTerrainImpl::TERRAIN_YSIZE;

	BYTE byTerrainNum;
	if (!GetTerrainNumFromCoord(wTerrainCoordX, wTerrainCoordY, &byTerrainNum))
		return false;
	CTerrain * pTerrain;
	if (!GetTerrainPointer(byTerrainNum, &pTerrain))
		return false;

	WORD wLocalX, wLocalY;
	wLocalX = (iX - wTerrainCoordX * CTerrainImpl::TERRAIN_XSIZE) / (CTerrainImpl::WATERMAP_XSIZE);
	wLocalY = (iY - wTerrainCoordY * CTerrainImpl::TERRAIN_YSIZE) / (CTerrainImpl::WATERMAP_YSIZE);

	return pTerrain->GetWaterHeight(wLocalX, wLocalY, plWaterHeight);
}

//////////////////////////////////////////////////////////////////////////
// Update
//////////////////////////////////////////////////////////////////////////

bool CMapOutdoor::GetTerrainNumFromCoord(WORD wCoordX, WORD wCoordY, BYTE * pbyTerrainNum)
{
	*pbyTerrainNum = (wCoordY - m_CurCoordinate.m_sTerrainCoordY + LOAD_SIZE_WIDTH) * 3 +
		(wCoordX - m_CurCoordinate.m_sTerrainCoordX + LOAD_SIZE_WIDTH);

	if (*pbyTerrainNum < 0 || *pbyTerrainNum > AROUND_AREA_NUM)
		return false;
	return true;
}

void CMapOutdoor::BuildViewFrustum(Matrix & mat)
{
	//m_plane[0] = Plane(mat._14 + mat._13, mat._24 + mat._23, mat._34 + mat._33, mat._44 + mat._43);
	m_plane[0] = Plane(          mat._13,           mat._23,           mat._33,           mat._43);		// Near
	m_plane[1] = Plane(mat._14 - mat._13, mat._24 - mat._23, mat._34 - mat._33, mat._44 - mat._43);		// Far
	m_plane[2] = Plane(mat._14 + mat._11, mat._24 + mat._21, mat._34 + mat._31, mat._44 + mat._41);		// Left
	m_plane[3] = Plane(mat._14 - mat._11, mat._24 - mat._21, mat._34 - mat._31, mat._44 - mat._41);		// Right
	m_plane[4] = Plane(mat._14 + mat._12, mat._24 + mat._22, mat._34 + mat._32, mat._44 + mat._42);		// Bottom
	m_plane[5] = Plane(mat._14 - mat._12, mat._24 - mat._22, mat._34 - mat._32, mat._44 - mat._42);		// Top

	for (int i = 0; i < 6; ++i)
		PlaneNormalize(&m_plane[i],&m_plane[i]);
}

bool MAPOUTDOOR_GET_HEIGHT_USE2D = true;
bool MAPOUTDOOR_GET_HEIGHT_TRACE = false;

void CMapOutdoor::__HeightCache_Update()
{
	m_kHeightCache.m_isUpdated=true;
}

void CMapOutdoor::__HeightCache_Init()
{
	m_kHeightCache.m_isUpdated=false;

	for (UINT uIndex=0; uIndex!=SHeightCache::HASH_SIZE; ++uIndex)
		m_kHeightCache.m_akVct_kItem[uIndex].clear();
}

namespace
{
	struct FAnyObjectHeight
	{
		bool m_bFound = false;
		void operator () (CGraphicObjectInstance * pObject)
		{
			if (!m_bFound && pObject && pObject->IsObjectHeight() && pObject->IsHeightProvider())
				m_bFound = true;
		}
	};

	constexpr float OBJ_HEIGHT_CELL = 128.0f;
	constexpr DWORD OBJ_HEIGHT_CELL_TTL_MS = 2000;
}

bool CMapOutdoor::__CellMayHaveObjectHeight(float fx, float fyCull)
{
	// Only the thread that owns the map uses the cache; others take the exact path.
	if (GetCurrentThreadId() != m_dwObjHeightCacheThread)
		return true;

	const int ix = (int)floorf(fx / OBJ_HEIGHT_CELL);
	const int iy = (int)floorf(fyCull / OBJ_HEIGHT_CELL);
	const unsigned long long key = ((unsigned long long)(unsigned int)ix << 32) | (unsigned int)iy;

	const long lEpoch = CGraphicObjectInstance::GetObjectHeightEpoch();
	const DWORD dwNow = ELTimer_GetMSec();

	auto it = m_kObjHeightCells.find(key);
	if (it != m_kObjHeightCells.end()
		&& it->second.lEpoch == lEpoch
		&& (dwNow - it->second.dwTime) < OBJ_HEIGHT_CELL_TTL_MS)
		return it->second.bHasObj;

	if (m_kObjHeightCells.size() > 65536)
		m_kObjHeightCells.clear();

	// Disc covering the whole cell (half-diagonal + 1). A sphere that contains any
	// point of the cell in XY overlaps this disc, so "no hit" is exact.
	Vector3d c;
	c.Set((ix + 0.5f) * OBJ_HEIGHT_CELL, (iy + 0.5f) * OBJ_HEIGHT_CELL, 0.0f);
	FAnyObjectHeight f;
	RangeTester<FAnyObjectHeight> r(&f);
	CCullingManager::Instance().DiscTest2d(c, OBJ_HEIGHT_CELL * 0.70711f + 1.0f, &r);

	SObjHeightCell& cell = m_kObjHeightCells[key];
	cell.lEpoch = lEpoch;
	cell.dwTime = dwNow;
	cell.bHasObj = f.m_bFound;
	return f.m_bFound;
}

float CMapOutdoor::GetHeight(float fx, float fy)
{
	float fTerrainHeight = GetTerrainHeight(fx, fy);

	if (!m_bEnableTerrainOnlyForHeight && __CellMayHaveObjectHeight(fx, -fy))
	{
		CCullingManager & rkCullingMgr = CCullingManager::Instance();

		float CHECK_HEIGHT = 25000.0f;
		float fObjectHeight = -CHECK_HEIGHT;

		Vector3d aVector3d;
		aVector3d.Set(fx, -fy, fTerrainHeight);

		FGetObjectHeight kGetObjHeight(fx, fy); // not called (if cculling not process|update()ed)

		RangeTester<FGetObjectHeight> kRangeTester_kGetObjHeight(&kGetObjHeight);
		rkCullingMgr.PointTest2d(aVector3d, &kRangeTester_kGetObjHeight);

		if (kGetObjHeight.m_bHeightFound)
			fObjectHeight = kGetObjHeight.m_fReturnHeight;

		return fMAX(fObjectHeight, fTerrainHeight);
	}

	return fTerrainHeight;
}

float CMapOutdoor::GetHeightForPosition(float fx, float fy, float fCurrentZ)
{
	float fTerrainHeight = GetTerrainHeight(fx, fy);

	if (!m_bEnableTerrainOnlyForHeight && __CellMayHaveObjectHeight(fx, -fy))
	{
		CCullingManager & rkCullingMgr = CCullingManager::Instance();

		Vector3d aVector3d;
		aVector3d.Set(fx, -fy, fTerrainHeight);

		FCollectObjectHeights kCollectHeights(fx, fy);

		RangeTester<FCollectObjectHeights> kRangeTester(&kCollectHeights);
		rkCullingMgr.PointTest2d(aVector3d, &kRangeTester);

		if (!kCollectHeights.m_kVec_fHeights.empty())
			return ChooseBestHeight(fTerrainHeight, kCollectHeights.m_kVec_fHeights, fCurrentZ);
	}

	return fTerrainHeight;
}

float CMapOutdoor::GetCacheHeight(float fx, float fy)
{
	unsigned int nx=int(fx);
	unsigned int ny=int(fy);

	DWORD dwKey=0;

#ifdef __HEIGHT_CACHE_TRACE__
	static DWORD s_dwTotalCount=0;
	static DWORD s_dwHitCount=0;
	static DWORD s_dwErrorCount=0;

	s_dwTotalCount++;
#endif

	std::vector<SHeightCache::SItem>* pkVct_kItem=NULL;
	if (m_kHeightCache.m_isUpdated && nx<16*30000 && ny<16*30000)
	{
		nx>>=4;
		ny>>=4;
		//short aPos[2]={nx, ny};

		dwKey=(ny<<16)|nx;//CalcCRC16Words(2, aPos);
		pkVct_kItem=&m_kHeightCache.m_akVct_kItem[dwKey%SHeightCache::HASH_SIZE];
		std::vector<SHeightCache::SItem>::iterator i;
		for (i=pkVct_kItem->begin(); i!=pkVct_kItem->end(); ++i)
		{
			SHeightCache::SItem& rkItem=*i;
			if (rkItem.m_dwKey==dwKey)
			{
#ifdef __HEIGHT_CACHE_TRACE__
				s_dwHitCount++;

				if (s_dwTotalCount>1000)
				{
					DWORD dwHitRate=s_dwHitCount*1000/s_dwTotalCount;
					static DWORD s_dwMaxHitRate=0;
					if (s_dwMaxHitRate<dwHitRate)
					{
						s_dwMaxHitRate=dwHitRate;
						printf("HitRate %f\n", s_dwMaxHitRate*0.1f);
					}


				}
#endif
				return rkItem.m_fHeight;
			}
		}
	}
	else
	{
#ifdef __HEIGHT_CACHE_TRACE__
		s_dwErrorCount++;
		//printf("NoCache (%f, %f)\n", fx/100.0f, fy/100.0f);
#endif
	}
#ifdef __HEIGHT_CACHE_TRACE__
	if (s_dwTotalCount>=1000000)
	{
		printf("HitRate %f\n", s_dwHitCount*1000/s_dwTotalCount*0.1f);
		printf("ErrRate %f\n", s_dwErrorCount*1000/s_dwTotalCount*0.1f);
		s_dwHitCount=0;
		s_dwTotalCount=0;
		s_dwErrorCount=0;
	}
#endif

	float fTerrainHeight = GetTerrainHeight(fx, fy);
#ifdef SPHERELIB_STRICT
	if (MAPOUTDOOR_GET_HEIGHT_TRACE)
		printf("Terrain %f\n", fTerrainHeight);
#endif
	CCullingManager & rkCullingMgr = CCullingManager::Instance();

	float CHECK_HEIGHT = 25000.0f;
	float fObjectHeight = -CHECK_HEIGHT;

	if (MAPOUTDOOR_GET_HEIGHT_USE2D)
	{
		Vector3d aVector3d;
		aVector3d.Set(fx, -fy, fTerrainHeight);

		FGetObjectHeight kGetObjHeight(fx, fy);

		RangeTester<FGetObjectHeight> kRangeTester_kGetObjHeight(&kGetObjHeight);
		rkCullingMgr.PointTest2d(aVector3d, &kRangeTester_kGetObjHeight);

		if (kGetObjHeight.m_bHeightFound)
			fObjectHeight = kGetObjHeight.m_fReturnHeight;
	}
	else
	{
		Vector3d aVector3d;
		aVector3d.Set(fx, -fy, fTerrainHeight);

		Vector3d toTop;
		toTop.Set(0,0,CHECK_HEIGHT);

		FGetObjectHeight kGetObjHeight(fx, fy);
		rkCullingMgr.ForInRay(aVector3d, toTop, &kGetObjHeight);

		if (kGetObjHeight.m_bHeightFound)
			fObjectHeight = kGetObjHeight.m_fReturnHeight;
	}

	float fHeight=fMAX(fObjectHeight, fTerrainHeight);

	if (pkVct_kItem)
	{
		if (pkVct_kItem->size()>=200)
		{
#ifdef __HEIGHT_CACHE_TRACE__
			printf("ClearCacheHeight[%d]\n", dwKey%SHeightCache::HASH_SIZE);
#endif
			pkVct_kItem->clear();
		}

		SHeightCache::SItem kItem;
		kItem.m_dwKey=dwKey;
		kItem.m_fHeight=fHeight;
		pkVct_kItem->push_back(kItem);
	}

	return fHeight;
}

bool CMapOutdoor::GetNormal(int ix, int iy, Vector3 * pv3Normal)
{
	if (ix <= 0)
		ix = 0;
	else if (ix >= m_sTerrainCountX * CTerrainImpl::TERRAIN_XSIZE)
		ix = m_sTerrainCountX * CTerrainImpl::TERRAIN_XSIZE;

	if (iy <= 0)
		iy = 0;
	else if (iy >= m_sTerrainCountY * CTerrainImpl::TERRAIN_YSIZE)
		iy = m_sTerrainCountY * CTerrainImpl::TERRAIN_YSIZE;

	WORD usCoordX, usCoordY;

	usCoordX = (WORD) (ix / (CTerrainImpl::TERRAIN_XSIZE));
	usCoordY = (WORD) (iy / (CTerrainImpl::TERRAIN_YSIZE));

	if (usCoordX >= m_sTerrainCountX - 1)
		usCoordX = m_sTerrainCountX - 1;

	if (usCoordY >= m_sTerrainCountY - 1)
		usCoordY = m_sTerrainCountY - 1;

	BYTE byTerrainNum;
	if (!GetTerrainNumFromCoord(usCoordX, usCoordY, &byTerrainNum))
		return false;

	CTerrain * pTerrain;

	if (!GetTerrainPointer(byTerrainNum, &pTerrain))
		return false;

	while (ix >= CTerrainImpl::TERRAIN_XSIZE)
		ix -= CTerrainImpl::TERRAIN_XSIZE;

	while (iy >= CTerrainImpl::TERRAIN_YSIZE)
		iy -= CTerrainImpl::TERRAIN_YSIZE;

	return pTerrain->GetNormal(ix, iy, pv3Normal);
}

float CMapOutdoor::GetTerrainHeight(float fx, float fy)
{
	if (fy < 0)
		fy = -fy;
	long lx, ly;
	PR_FLOAT_TO_INT(fx, lx);
	PR_FLOAT_TO_INT(fy, ly);

	WORD usCoordX, usCoordY;

	usCoordX = (WORD) (lx / CTerrainImpl::TERRAIN_XSIZE);
	usCoordY = (WORD) (ly / CTerrainImpl::TERRAIN_YSIZE);

	BYTE byTerrainNum;
	if (!GetTerrainNumFromCoord(usCoordX, usCoordY, &byTerrainNum))
		return 0.0f;

	CTerrain * pTerrain;

	if (!GetTerrainPointer(byTerrainNum, &pTerrain))
		return 0.0f;

	return pTerrain->GetHeight(lx, ly);
}

//////////////////////////////////////////////////////////////////////////
// For Grass
float CMapOutdoor::GetHeight(float * pPos)
{
	pPos[2] = GetHeight(pPos[0], pPos[1]);
	return pPos[2];
}

bool CMapOutdoor::GetBrushColor(float fX, float fY, float* pLowColor, float* pHighColor)
{
	bool bSuccess = false;

//	float fU, fV;
//
//	GetOneToOneMappingCoordinates(fX, fY, fU, fV);
//
//	if (fU >= 0.0f && fU <= 1.0f && fV >= 0.0f && fV <= 1.0f)
//	{
//		int nImageCol = (m_cBrushMap.GetWidth() - 1) * fU;
//		int nImageRow = (m_cBrushMap.GetHeight() - 1) * fV;
//
//		// low
//		BYTE* pPixel = m_cBrushMap.GetPixel(nImageCol, nImageRow);
//		pLowColor[0] = (pPixel[0] / 255.0f);
//		pLowColor[1] = (pPixel[1] / 255.0f);
//		pLowColor[2] = (pPixel[2] / 255.0f);
//		pLowColor[3] = (pPixel[3] / 255.0f);
//
//		// high
//		pPixel = m_cBrushMap2.GetPixel(nImageCol, nImageRow);
//		pHighColor[0] = (pPixel[0] / 255.0f);
//		pHighColor[1] = (pPixel[1] / 255.0f);
//		pHighColor[2] = (pPixel[2] / 255.0f);
//		pHighColor[3] = (pPixel[3] / 255.0f);
//
//		bSuccess = true;
//	}
	pLowColor[0] = (1.0f);
	pLowColor[1] = (1.0f);
	pLowColor[2] = (1.0f);
	pLowColor[3] = (1.0f);
	pHighColor[0] = (1.0f);
	pHighColor[1] = (1.0f);
	pHighColor[2] = (1.0f);
	pHighColor[3] = (1.0f);

	return bSuccess;
}

// End of for grass
//////////////////////////////////////////////////////////////////////////
BOOL CMapOutdoor::GetAreaPointer(const BYTE c_byAreaNum, CArea ** ppArea)
{
	if (c_byAreaNum >= AROUND_AREA_NUM)
	{
		*ppArea = NULL;
		return FALSE;
	}

	if (NULL == m_pArea[c_byAreaNum])
	{
		*ppArea = NULL;
		return FALSE;
	}

	*ppArea = m_pArea[c_byAreaNum];
	return TRUE;
}

BOOL CMapOutdoor::GetTerrainPointer(const BYTE c_byTerrainNum, CTerrain ** ppTerrain)
{
	if (c_byTerrainNum >= AROUND_AREA_NUM)
	{
		*ppTerrain = NULL;
		return FALSE;
	}

	if (NULL == m_pTerrain[c_byTerrainNum])
	{
		*ppTerrain = NULL;
		return FALSE;
	}

	*ppTerrain = m_pTerrain[c_byTerrainNum];
	return TRUE;
}

void CMapOutdoor::InitializeFog()
{
	memset(&m_matAlphaFogTexture, 0, sizeof(Matrix));
	m_matAlphaFogTexture._31 = -0.001f;
	m_matAlphaFogTexture._41 = -7.0f;
	m_matAlphaFogTexture._42 = 0.5f;
}

void CMapOutdoor::SaveAlphaFogOperation()
{
	STATEMANAGER.SetMatrix(MATRIX_WORLD, &m_matAlphaFogTexture);
	STATEMANAGER.SavePipelineState(PSTATE_BLENDENABLE, TRUE);
	STATEMANAGER.SetTexture(1, m_AlphaFogImageInstance.GetTexturePointer()->GetD3DTexture());
}

void CMapOutdoor::RestoreAlphaFogOperation()
{
	STATEMANAGER.RestorePipelineState(PSTATE_BLENDENABLE);
}


void CMapOutdoor::SetDrawShadow(bool bDrawShadow)
{
	m_bDrawShadow = bDrawShadow;
}

void CMapOutdoor::SetDrawCharacterShadow(bool bDrawChrShadow)
{
	m_bDrawChrShadow = bDrawChrShadow;
}

DWORD CMapOutdoor::GetShadowMapColor(float fx, float fy)
{
	if (fy < 0)
		fy = -fy;

	float fTerrainSize = (float) (CTerrainImpl::TERRAIN_XSIZE);
	float fXRef = fx - (float) (m_lCurCoordStartX);
	float fYRef = fy - (float) (m_lCurCoordStartY);

	CTerrain * pTerrain;

	if (fYRef < -fTerrainSize)
		return 0xFFFFFFFF;
	else if (fYRef >= -fTerrainSize && fYRef < 0.0f)
	{
		if (fXRef < -fTerrainSize)
			return 0xFFFFFFFF;
		else if (fXRef >= -fTerrainSize && fXRef < 0.0f)
		{
			if (GetTerrainPointer(0, &pTerrain))
				return pTerrain->GetShadowMapColor(fXRef + fTerrainSize, fYRef + fTerrainSize);
			else
				return 0xFFFFFFFF;
		}
		else if (fXRef >= 0.0f && fXRef < fTerrainSize)
		{
			if (GetTerrainPointer(1, &pTerrain))
				return pTerrain->GetShadowMapColor(fXRef, fYRef + fTerrainSize);
			else
				return 0xFFFFFFFF;
		}
		else if (fXRef >= fTerrainSize && fXRef < 2.0f * fTerrainSize)
		{
			if (GetTerrainPointer(2, &pTerrain))
				return pTerrain->GetShadowMapColor(fXRef - fTerrainSize, fYRef + fTerrainSize);
			else
				return 0xFFFFFFFF;
		}
		else
			return 0xFFFFFFFF;
	}
	else if (fYRef >= 0.0f && fYRef < fTerrainSize)
	{
		if (fXRef < -fTerrainSize)
			return 0xFFFFFFFF;
		else if (fXRef >= -fTerrainSize && fXRef < 0.0f)
		{
			if (GetTerrainPointer(3, &pTerrain))
				return pTerrain->GetShadowMapColor(fXRef + fTerrainSize, fYRef);
			else
				return 0xFFFFFFFF;
		}
		else if (fXRef >= 0.0f && fXRef < fTerrainSize)
		{
			if (GetTerrainPointer(4, &pTerrain))
				return pTerrain->GetShadowMapColor(fXRef, fYRef);
			else
				return 0xFFFFFFFF;
		}
		else if (fXRef >= fTerrainSize && fXRef < 2.0f * fTerrainSize)
		{
			if (GetTerrainPointer(5, &pTerrain))
				return pTerrain->GetShadowMapColor(fXRef - fTerrainSize, fYRef);
			else
				return 0xFFFFFFFF;
		}
		else
			return 0xFFFFFFFF;
	}
	else if (fYRef >= fTerrainSize && fYRef < 2.0f * fTerrainSize)
	{
		if (fXRef < -fTerrainSize)
			return 0xFFFFFFFF;
		else if (fXRef >= -fTerrainSize && fXRef < 0.0f)
		{
			if (GetTerrainPointer(6, &pTerrain))
				return pTerrain->GetShadowMapColor(fXRef + fTerrainSize, fYRef - fTerrainSize);
			else
				return 0xFFFFFFFF;
		}
		else if (fXRef >= 0.0f && fXRef < fTerrainSize)
		{
			if (GetTerrainPointer(7, &pTerrain))
				return pTerrain->GetShadowMapColor(fXRef, fYRef - fTerrainSize);
			else
				return 0xFFFFFFFF;
		}
		else if (fXRef >= fTerrainSize && fXRef < 2.0f * fTerrainSize)
		{
			if (GetTerrainPointer(8, &pTerrain))
				return pTerrain->GetShadowMapColor(fXRef - fTerrainSize, fYRef - fTerrainSize);
			else
				return 0xFFFFFFFF;
		}
		else
			return 0xFFFFFFFF;
	}
	else
		return 0xFFFFFFFF;

	return 0xFFFFFFFF;
}

bool CMapOutdoor::isAttrOn(float fX, float fY, BYTE byAttr)
{
	int iX, iY;
	PR_FLOAT_TO_INT(fX, iX);
	PR_FLOAT_TO_INT(fY, iY);

	return isAttrOn(iX, iY, byAttr);
}

bool CMapOutdoor::GetAttr(float fX, float fY, BYTE * pbyAttr)
{
	int iX, iY;
	PR_FLOAT_TO_INT(fX, iX);
	PR_FLOAT_TO_INT(fY, iY);

	return GetAttr(iX, iY, pbyAttr);
}

bool CMapOutdoor::isAttrOn(int iX, int iY, BYTE byAttr)
{
	if (iX < 0 || iY < 0 || iX > m_sTerrainCountX * CTerrainImpl::TERRAIN_XSIZE || iY > m_sTerrainCountY * CTerrainImpl::TERRAIN_YSIZE)
		return false;

	WORD wTerrainCoordX, wTerrainCoordY;
	wTerrainCoordX = iX / CTerrainImpl::TERRAIN_XSIZE;
	wTerrainCoordY = iY / CTerrainImpl::TERRAIN_YSIZE;

	BYTE byTerrainNum;
	if (!GetTerrainNumFromCoord(wTerrainCoordX, wTerrainCoordY, &byTerrainNum))
		return false;
	CTerrain * pTerrain;
	if (!GetTerrainPointer(byTerrainNum, &pTerrain))
		return false;

	WORD wLocalX, wLocalY;
	wLocalX = (iX - wTerrainCoordX * CTerrainImpl::TERRAIN_XSIZE) / (CTerrainImpl::HALF_CELLSCALE);
	wLocalY = (iY - wTerrainCoordY * CTerrainImpl::TERRAIN_YSIZE) / (CTerrainImpl::HALF_CELLSCALE);

	return pTerrain->isAttrOn(wLocalX, wLocalY, byAttr);
}

#ifdef AET2_GRASS_GPU
// World position -> terrain base texture filename (for the GPU grass texture-driven placement config).
bool CMapOutdoor::GetTerrainTextureNameAt(float fX, float fY, std::string& strOut)
{
	int iX, iY;
	PR_FLOAT_TO_INT(fX, iX);
	PR_FLOAT_TO_INT(fY, iY);

	if (iX < 0 || iY < 0 || iX > m_sTerrainCountX * CTerrainImpl::TERRAIN_XSIZE || iY > m_sTerrainCountY * CTerrainImpl::TERRAIN_YSIZE)
		return false;

	WORD wTerrainCoordX = iX / CTerrainImpl::TERRAIN_XSIZE;
	WORD wTerrainCoordY = iY / CTerrainImpl::TERRAIN_YSIZE;

	BYTE byTerrainNum;
	if (!GetTerrainNumFromCoord(wTerrainCoordX, wTerrainCoordY, &byTerrainNum))
		return false;
	CTerrain * pTerrain;
	if (!GetTerrainPointer(byTerrainNum, &pTerrain))
		return false;

	WORD wLocalX = (iX - wTerrainCoordX * CTerrainImpl::TERRAIN_XSIZE) / (CTerrainImpl::HALF_CELLSCALE);
	WORD wLocalY = (iY - wTerrainCoordY * CTerrainImpl::TERRAIN_YSIZE) / (CTerrainImpl::HALF_CELLSCALE);

	BYTE byTileNum;
	if (!pTerrain->GetTileNum(wLocalX, wLocalY, &byTileNum))
		return false;

	CTextureSet * pTextureSet = CTerrainImpl::GetTextureSet();
	if (!pTextureSet || byTileNum >= pTextureSet->GetTextureCount())
		return false;

	strOut = pTextureSet->GetTexture(byTileNum).stFilename;
	return true;
}
#endif

bool CMapOutdoor::GetAttr(int iX, int iY, BYTE * pbyAttr)
{
	if (iX < 0 || iY < 0 || iX > m_sTerrainCountX * CTerrainImpl::TERRAIN_XSIZE || iY > m_sTerrainCountY * CTerrainImpl::TERRAIN_YSIZE)
		return false;

	WORD wTerrainCoordX, wTerrainCoordY;
	wTerrainCoordX = iX / CTerrainImpl::TERRAIN_XSIZE;
	wTerrainCoordY = iY / CTerrainImpl::TERRAIN_YSIZE;

	BYTE byTerrainNum;
	if (!GetTerrainNumFromCoord(wTerrainCoordX, wTerrainCoordY, &byTerrainNum))
		return false;
	CTerrain * pTerrain;
	if (!GetTerrainPointer(byTerrainNum, &pTerrain))
		return false;

	WORD wLocalX, wLocalY;
	wLocalX = (WORD) (iX - wTerrainCoordX * CTerrainImpl::TERRAIN_XSIZE) / (CTerrainImpl::HALF_CELLSCALE);
	wLocalY = (WORD) (iY - wTerrainCoordY * CTerrainImpl::TERRAIN_YSIZE) / (CTerrainImpl::HALF_CELLSCALE);

	BYTE byAttr = pTerrain->GetAttr(wLocalX, wLocalY);

	*pbyAttr = byAttr;

	return true;
}

bool CMapOutdoor::BuildPathFindingWalkGrid(std::vector<BYTE> & rGrid, int & riWidth, int & riHeight, bool bStampObjects)
{
	riWidth = 0;
	riHeight = 0;
	rGrid.clear();

	if (m_sTerrainCountX <= 0 || m_sTerrainCountY <= 0)
		return false;

	const int iAttrW = CTerrainImpl::ATTRMAP_XSIZE; // 256
	const int iAttrH = CTerrainImpl::ATTRMAP_YSIZE; // 256
	riWidth = m_sTerrainCountX * iAttrW;
	riHeight = m_sTerrainCountY * iAttrH;

	if (riWidth <= 0 || riHeight <= 0)
		return false;

	// Default blocked until we know attr (safer than treating unknown as walkable)
	rGrid.assign((size_t)riWidth * (size_t)riHeight, 0);
	std::vector<BYTE> kGapMask((size_t)riWidth * (size_t)riHeight, 0); // water OR attr-block (river/gorge)

	int iTerrainFilled = 0;
	for (size_t i = 0; i < m_TerrainVector.size(); ++i)
	{
		CTerrain * pTerrain = m_TerrainVector[i];
		if (!pTerrain)
			continue;

		WORD wCoordX = 0;
		WORD wCoordY = 0;
		pTerrain->GetCoordinate(&wCoordX, &wCoordY);
		if (wCoordX >= (WORD)m_sTerrainCountX || wCoordY >= (WORD)m_sTerrainCountY)
			continue;

		BYTE * pAttr = pTerrain->GetAttrMap();
		if (!pAttr)
			continue;

		const int iBaseX = (int)wCoordX * iAttrW;
		const int iBaseY = (int)wCoordY * iAttrH;

		for (int ay = 0; ay < iAttrH; ++ay)
		{
			for (int ax = 0; ax < iAttrW; ++ax)
			{
				const BYTE byAttr = pAttr[ay * iAttrW + ax];
				const bool bWater = (byAttr & CTerrainImpl::ATTRIBUTE_WATER) != 0;
				const bool bAttrBlock = (byAttr & CTerrainImpl::ATTRIBUTE_BLOCK) != 0;
				const bool bBlocked = bAttrBlock || bWater;

				const size_t idx = (size_t)(iBaseY + ay) * (size_t)riWidth + (size_t)(iBaseX + ax);
				rGrid[idx] = bBlocked ? 0 : 1;
				kGapMask[idx] = bBlocked ? 1 : 0;
			}
		}
		++iTerrainFilled;
	}

	int iObjectStamps = 0;
	int iBridgeStamps = 0;
	{
		CResourceManager& rkResMgr = CResourceManager::Instance();

		struct SStampObj
		{
			float fPixelX;
			float fPixelY;
			float fRadius;
			float fHalfLen;
			float fHalfWidth;
			float fYawDeg;
			bool bWalkableSurface;
			std::string strName;
			int iHeightCount;
			bool bNameBridge;
		};
		struct SSolidDisk
		{
			float fPixelX;
			float fPixelY;
			float fRadius;
		};

		std::vector<SStampObj> kStamps;
		std::vector<SSolidDisk> kSolidDisks;
		kStamps.reserve(256);
		kSolidDisks.reserve(2048);

		for (size_t i = 0; i < m_AreaVector.size(); ++i)
		{
			CArea * pArea = m_AreaVector[i];
			if (!pArea)
				continue;

			const DWORD dwObjCount = pArea->GetObjectDataCount();
			for (DWORD j = 0; j < dwObjCount; ++j)
			{
				const CArea::TObjectData * pData = NULL;
				if (!pArea->GetObjectDataPointer(j, &pData) || !pData)
					continue;

				CProperty * pProperty = NULL;
				if (!CPropertyManager::Instance().Get(pData->dwCRC, &pProperty) || !pProperty)
					continue;

				const char * c_szType = NULL;
				if (!pProperty->GetString("PropertyType", &c_szType) || !c_szType)
					continue;

				const DWORD dwType = prt::GetPropertyType(c_szType);
				if (dwType != prt::PROPERTY_TYPE_BUILDING && dwType != prt::PROPERTY_TYPE_DUNGEON_BLOCK)
					continue;

				float fRadius = 140.0f;
				bool bWalkableSurface = false;
				bool bNameBridge = false;
				int iHeightCount = 0;
				std::string strFileLower;
				CAttributeData * pAttrData = NULL;

				if (dwType == prt::PROPERTY_TYPE_BUILDING)
				{
					prt::TPropertyBuilding kBuilding;
					if (prt::PropertyBuildingStringToData(pProperty, &kBuilding))
					{
						strFileLower = kBuilding.strFileName;
						for (size_t n = 0; n < strFileLower.size(); ++n)
						{
							char c = strFileLower[n];
							if (c >= 'A' && c <= 'Z')
								strFileLower[n] = (char)(c - 'A' + 'a');
						}

						// ONLY real bridges by filename
						if (strFileLower.find("bridge") != std::string::npos ||
							strFileLower.find("suspension") != std::string::npos ||
							strFileLower.find("most") != std::string::npos)
						{
							bWalkableSurface = true;
							bNameBridge = true;
						}

						if (!kBuilding.strAttributeDataFileName.empty())
						{
							pAttrData = (CAttributeData *)rkResMgr.GetResourcePointer(kBuilding.strAttributeDataFileName.c_str());
							if (pAttrData)
							{
								pAttrData->AddReference();
								float fMax = pAttrData->GetMaximizeRadius();
								iHeightCount = (int)pAttrData->GetHeightDataCount();
								if (fMax > 40.0f)
								{
									if (bWalkableSurface)
										fRadius = fMax * 0.85f;
									else
										fRadius = fMax * 0.70f;
								}
							}
						}
					}
				}
				else
				{
					fRadius = 160.0f;
				}

				if (!bWalkableSurface && !bStampObjects)
				{
					if (pAttrData)
						pAttrData->Release();
					continue;
				}

				float fHalfLen = 0.0f;
				float fHalfWidth = 0.0f;
				if (bWalkableSurface)
				{
					// Cover small and very long bridges on the whole map
					fHalfLen = fRadius;
					if (fHalfLen < 3000.0f)
						fHalfLen = 3000.0f;
					if (fHalfLen > 12000.0f)
						fHalfLen = 12000.0f;
					fHalfWidth = 280.0f; // narrow deck — wide stamps pushed A* into railings
					fRadius = fHalfLen;

					SStampObj kStamp;
					kStamp.fPixelX = pData->Position.x;
					kStamp.fPixelY = -pData->Position.y;
					kStamp.fRadius = fRadius;
					kStamp.fHalfLen = fHalfLen;
					kStamp.fHalfWidth = fHalfWidth;
					kStamp.fYawDeg = pData->m_fYaw;
					kStamp.bWalkableSurface = true;
					kStamp.strName = strFileLower.empty() ? "dungeon_block" : strFileLower;
					kStamp.iHeightCount = iHeightCount;
					kStamp.bNameBridge = bNameBridge;
					kStamps.push_back(kStamp);
				}
				else
				{
					// Solids: stamp REAL mdatr collision pieces (not one tiny center circle)
					Matrix matObj;
					MatrixRotationYawPitchRoll(
						&matObj,
						ToRadian(pData->m_fYaw),
						ToRadian(pData->m_fPitch),
						ToRadian(pData->m_fRoll));
					matObj._41 = pData->Position.x;
					matObj._42 = pData->Position.y;
					matObj._43 = pData->Position.z + pData->m_fHeightBias;

					bool bAddedDisk = false;
					const float fObjBaseZ = pData->Position.z + pData->m_fHeightBias;
					// Same idea as CylinderCollision: walk sphere ~ ground+50..150.
					// Arch/gate beams above this must NOT stamp as 2D walls (blocks "pe sub").
					const float fElevatedAbove = 170.0f;
					if (pAttrData)
					{
						const CStaticCollisionDataVector & rkCols = pAttrData->GetCollisionDataVector();
						for (size_t ci = 0; ci < rkCols.size(); ++ci)
						{
							const CStaticCollisionData & rkCol = rkCols[ci];
							Vector3 vWorld;
							Vec3TransformCoord(&vWorld, &rkCol.v3Position, &matObj);

							float fBottomZ = vWorld.z;
							float fDiskR = 60.0f;
							switch (rkCol.dwType)
							{
							case COLLISION_TYPE_SPHERE:
								fDiskR = rkCol.fDimensions[0];
								fBottomZ = vWorld.z - rkCol.fDimensions[0];
								break;
							case COLLISION_TYPE_CYLINDER:
								fDiskR = rkCol.fDimensions[0];
								fBottomZ = vWorld.z; // cylinder base
								break;
							case COLLISION_TYPE_BOX:
							case COLLISION_TYPE_AABB:
							case COLLISION_TYPE_OBB:
								// Exact half-extent — *1.15 sealed village gaps between house/trees
								fDiskR = fMAX(rkCol.fDimensions[0], rkCol.fDimensions[1]);
								fBottomZ = vWorld.z - rkCol.fDimensions[2];
								break;
							case COLLISION_TYPE_PLANE:
								fDiskR = fMAX(rkCol.fDimensions[0], rkCol.fDimensions[1]) * 0.55f;
								fBottomZ = vWorld.z;
								break;
							default:
								fDiskR = 80.0f;
								break;
							}

							if (fBottomZ > fObjBaseZ + fElevatedAbove)
							{
								// Overhead collider (arch lintel / roof) — skip 2D stamp
								continue;
							}

							// Light character pad only — heavy +70 forced huge detours on open roads
							fDiskR += 25.0f;
							if (fDiskR < 50.0f)
								fDiskR = 50.0f;
							if (fDiskR > 480.0f)
								fDiskR = 480.0f;

							SSolidDisk kDisk;
							kDisk.fPixelX = vWorld.x;
							kDisk.fPixelY = -vWorld.y;
							kDisk.fRadius = fDiskR;
							kSolidDisks.push_back(kDisk);
							bAddedDisk = true;
						}

						// Fallback footprint from height verts when mdatr has no collision primitives
						if (!bAddedDisk)
						{
							const THeightDataVector & rkHeights = pAttrData->GetHeightDataVector();
							for (size_t hi = 0; hi < rkHeights.size(); ++hi)
							{
								const THeightData & rkH = rkHeights[hi];
								for (size_t vi = 0; vi < rkH.v3VertexVector.size(); ++vi)
								{
									Vector3 vWorld;
									Vec3TransformCoord(&vWorld, &rkH.v3VertexVector[vi], &matObj);
									if (vWorld.z > fObjBaseZ + fElevatedAbove)
										continue;

									SSolidDisk kDisk;
									kDisk.fPixelX = vWorld.x;
									kDisk.fPixelY = -vWorld.y;
									kDisk.fRadius = 70.0f;
									kSolidDisks.push_back(kDisk);
									bAddedDisk = true;
								}
							}
						}
					}

					if (!bAddedDisk)
					{
						if (fRadius < 140.0f)
							fRadius = 140.0f;
						if (fRadius > 420.0f)
							fRadius = 420.0f;

						SSolidDisk kDisk;
						kDisk.fPixelX = pData->Position.x;
						kDisk.fPixelY = -pData->Position.y;
						kDisk.fRadius = fRadius;
						kSolidDisks.push_back(kDisk);
					}
				}

				if (pAttrData)
					pAttrData->Release();
			}
		}

		// Pass 1: solid obstacles — collision disks from mdatr
		for (size_t i = 0; i < kSolidDisks.size(); ++i)
		{
			const int iCx = (int)(kSolidDisks[i].fPixelX / (float)CTerrainImpl::HALF_CELLSCALE);
			const int iCy = (int)(kSolidDisks[i].fPixelY / (float)CTerrainImpl::HALF_CELLSCALE);
			const int iR = (int)(kSolidDisks[i].fRadius / (float)CTerrainImpl::HALF_CELLSCALE) + 1;
			const int iR2 = iR * iR;

			for (int dy = -iR; dy <= iR; ++dy)
			{
				for (int dx = -iR; dx <= iR; ++dx)
				{
					if (dx * dx + dy * dy > iR2)
						continue;
					const int gx = iCx + dx;
					const int gy = iCy + dy;
					if (gx < 0 || gy < 0 || gx >= riWidth || gy >= riHeight)
						continue;
					rGrid[(size_t)gy * (size_t)riWidth + (size_t)gx] = 0;
				}
			}
			++iObjectStamps;
		}

		// Pass 2: bridges — oriented plus corridor (yaw and yaw+90) so banks connect
		for (size_t i = 0; i < kStamps.size(); ++i)
		{
			if (!kStamps[i].bWalkableSurface)
				continue;

			const int iCx = (int)(kStamps[i].fPixelX / (float)CTerrainImpl::HALF_CELLSCALE);
			const int iCy = (int)(kStamps[i].fPixelY / (float)CTerrainImpl::HALF_CELLSCALE);
			const float fHalfLen = kStamps[i].fHalfLen;
			const float fHalfWidth = kStamps[i].fHalfWidth;
			const float fYaw0 = kStamps[i].fYawDeg * 3.14159265f / 180.0f;
			const float fYaw1 = fYaw0 + 3.14159265f * 0.5f;
			const int iPad = (int)(fHalfLen / (float)CTerrainImpl::HALF_CELLSCALE) + 2;

			int iOpenedWater = 0;
			for (int dy = -iPad; dy <= iPad; ++dy)
			{
				for (int dx = -iPad; dx <= iPad; ++dx)
				{
					const float wx = (float)dx * (float)CTerrainImpl::HALF_CELLSCALE;
					const float wy = (float)dy * (float)CTerrainImpl::HALF_CELLSCALE;

					bool bInside = false;
					for (int o = 0; o < 2 && !bInside; ++o)
					{
						const float yaw = (o == 0) ? fYaw0 : fYaw1;
						const float c = cosf(yaw);
						const float s = sinf(yaw);
						const float lx = wx * c + wy * s;
						const float ly = -wx * s + wy * c;
						if (fabsf(lx) <= fHalfLen && fabsf(ly) <= fHalfWidth)
							bInside = true;
					}

					if (!bInside)
						continue;

					const int gx = iCx + dx;
					const int gy = iCy + dy;
					if (gx < 0 || gy < 0 || gx >= riWidth || gy >= riHeight)
						continue;

					const size_t idx = (size_t)gy * (size_t)riWidth + (size_t)gx;
					if (rGrid[idx] == 0)
						++iOpenedWater;
					rGrid[idx] = 1;
				}
			}

#ifdef ENABLE_PATH_FINDING_DEBUG
			TraceError("[PathFind] BRIDGE stamp #%d name=%s pos=(%.0f,%.0f) cell=(%d,%d) halfLen=%.0f halfW=%.0f yaw=%.0f heightCnt=%d openedCells=%d",
				iBridgeStamps,
				kStamps[i].strName.c_str(),
				kStamps[i].fPixelX,
				kStamps[i].fPixelY,
				iCx, iCy,
				fHalfLen,
				fHalfWidth,
				kStamps[i].fYawDeg,
				kStamps[i].iHeightCount,
				iOpenedWater);
#endif

			++iBridgeStamps;
		}

		// Pass 3: for every bridge, open the REAL water gap to both land banks
		// (works for short and very long bridges — measures ATTR water until land)
		{
			const int iMaxSpan = 130; // cells — long suspension bridges
			const int iCorridorHalfW = 2; // stay in deck center (was 6 → zigzag on ropes)

			for (size_t i = 0; i < kStamps.size(); ++i)
			{
				if (!kStamps[i].bWalkableSurface)
					continue;

				const int iCx = (int)(kStamps[i].fPixelX / (float)CTerrainImpl::HALF_CELLSCALE);
				const int iCy = (int)(kStamps[i].fPixelY / (float)CTerrainImpl::HALF_CELLSCALE);

				auto findLand = [&](int dx, int dy) -> int
				{
					// Cross WATER or ATTR_BLOCK gorge, then hit far bank.
					bool bSeenGap = false;
					for (int step = 1; step <= iMaxSpan; ++step)
					{
						const int gx = iCx + dx * step;
						const int gy = iCy + dy * step;
						if (gx < 0 || gy < 0 || gx >= riWidth || gy >= riHeight)
							return -1;

						const size_t idx = (size_t)gy * (size_t)riWidth + (size_t)gx;
						if (kGapMask[idx])
						{
							bSeenGap = true;
							continue;
						}

						if (bSeenGap)
							return step; // land after gap

						// still on near-bank land — keep going toward gap
					}
					return -1;
				};

				const int dE = findLand(1, 0);
				const int dW = findLand(-1, 0);
				const int dN = findLand(0, -1);
				const int dS = findLand(0, 1);

				// Need at least one direction that crossed water to a far bank.
				// Other side may be the near bank (pivot on abutment) → pad 2 cells.
				const bool bEW = (dE > 0 || dW > 0);
				const bool bNS = (dN > 0 || dS > 0);
				const int iPadE = (dE > 0) ? dE : 2;
				const int iPadW = (dW > 0) ? dW : 2;
				const int iPadN = (dN > 0) ? dN : 2;
				const int iPadS = (dS > 0) ? dS : 2;
				const int ewCost = bEW ? (iPadE + iPadW) : 9999;
				const int nsCost = bNS ? (iPadN + iPadS) : 9999;

				if (ewCost >= 9999 && nsCost >= 9999)
					continue;

				// Prefer the LONGER water span (= real bridge across the river)
				bool bUseEW = false;
				if (ewCost < 9999 && nsCost < 9999)
					bUseEW = (ewCost >= nsCost);
				else
					bUseEW = (ewCost < 9999);
				int iOpened = 0;

				auto openCell = [&](int gx, int gy)
				{
					if (gx < 0 || gy < 0 || gx >= riWidth || gy >= riHeight)
						return;
					const size_t idx = (size_t)gy * (size_t)riWidth + (size_t)gx;
					if (rGrid[idx] == 0)
						++iOpened;
					rGrid[idx] = 1;
				};

				if (bUseEW)
				{
					for (int x = iCx - iPadW; x <= iCx + iPadE; ++x)
					{
						for (int w = -iCorridorHalfW; w <= iCorridorHalfW; ++w)
							openCell(x, iCy + w);
					}
				}
				else
				{
					for (int y = iCy - iPadN; y <= iCy + iPadS; ++y)
					{
						for (int w = -iCorridorHalfW; w <= iCorridorHalfW; ++w)
							openCell(iCx + w, y);
					}
				}

#ifdef ENABLE_PATH_FINDING_DEBUG
				TraceError("[PathFind] BRIDGE banks name=%s cell=(%d,%d) axis=%s spanEWNS=(%d,%d,%d,%d) opened=%d",
					kStamps[i].strName.c_str(),
					iCx, iCy,
					bUseEW ? "EW" : "NS",
					dE, dW, dN, dS,
					iOpened);
#endif
			}
		}
	}

#ifdef ENABLE_PATH_FINDING_DEBUG
	TraceError("[PathFind] walkgrid build terrains=%d solidDisks=%d bridgeStamps=%d stampObjects=%d size=%dx%d",
		iTerrainFilled, iObjectStamps, iBridgeStamps, bStampObjects ? 1 : 0, riWidth, riHeight);
#endif

	return iTerrainFilled > 0;
}

// MonsterAreaInfo
CMonsterAreaInfo * CMapOutdoor::AddMonsterAreaInfo(long lOriginX, long lOriginY, long lSizeX, long lSizeY)
{
	CMonsterAreaInfo * pMonsterAreaInfo = m_kPool_kMonsterAreaInfo.Alloc();
	pMonsterAreaInfo->Clear();
	pMonsterAreaInfo->SetOrigin(lOriginX, lOriginY);
	pMonsterAreaInfo->SetSize(lSizeX, lSizeY);
	m_MonsterAreaInfoPtrVector.push_back(pMonsterAreaInfo);

	return pMonsterAreaInfo;
}

void CMapOutdoor::RemoveAllMonsterAreaInfo()
{
	m_MonsterAreaInfoPtrVectorIterator = m_MonsterAreaInfoPtrVector.begin();
	while (m_MonsterAreaInfoPtrVectorIterator != m_MonsterAreaInfoPtrVector.end())
	{
		CMonsterAreaInfo * pMonsterAreaInfo = *m_MonsterAreaInfoPtrVectorIterator;
		pMonsterAreaInfo->Clear();
		++m_MonsterAreaInfoPtrVectorIterator;
	}
	m_kPool_kMonsterAreaInfo.FreeAll();
	m_MonsterAreaInfoPtrVector.clear();
}

bool CMapOutdoor::GetMonsterAreaInfoFromVectorIndex(DWORD dwMonsterAreaInfoVectorIndex, CMonsterAreaInfo ** ppMonsterAreaInfo)
{
	if (dwMonsterAreaInfoVectorIndex >= m_MonsterAreaInfoPtrVector.size())
		return false;

	*ppMonsterAreaInfo = m_MonsterAreaInfoPtrVector[dwMonsterAreaInfoVectorIndex];
	return true;
}

//////////////////////////////////////////////////////////////////////////
CMonsterAreaInfo * CMapOutdoor::AddNewMonsterAreaInfo(long lOriginX, long lOriginY, long lSizeX, long lSizeY,
										CMonsterAreaInfo::EMonsterAreaInfoType eMonsterAreaInfoType,
										DWORD dwVID, DWORD dwCount, CMonsterAreaInfo::EMonsterDir eMonsterDir)
{
	CMonsterAreaInfo * pMonsterAreaInfo = m_kPool_kMonsterAreaInfo.Alloc();
	pMonsterAreaInfo->Clear();
	pMonsterAreaInfo->SetOrigin(lOriginX, lOriginY);
	pMonsterAreaInfo->SetSize(lSizeX, lSizeY);

	pMonsterAreaInfo->SetMonsterAreaInfoType(eMonsterAreaInfoType);

	if (CMonsterAreaInfo::MONSTERAREAINFOTYPE_MONSTER == eMonsterAreaInfoType)
		pMonsterAreaInfo->SetMonsterVID(dwVID);
	else if (CMonsterAreaInfo::MONSTERAREAINFOTYPE_GROUP == eMonsterAreaInfoType)
		pMonsterAreaInfo->SetMonsterGroupID(dwVID);
	pMonsterAreaInfo->SetMonsterCount(dwCount);
	pMonsterAreaInfo->SetMonsterDirection(eMonsterDir);
	m_MonsterAreaInfoPtrVector.push_back(pMonsterAreaInfo);

	return pMonsterAreaInfo;
}

//////////////////////////////////////////////////////////////////////////
void CMapOutdoor::GetBaseXY(DWORD * pdwBaseX, DWORD * pdwBaseY)
{
	*pdwBaseX = m_dwBaseX;
	*pdwBaseY = m_dwBaseY;
}

void CMapOutdoor::SetBaseXY(DWORD dwBaseX, DWORD dwBaseY)
{
	m_dwBaseX = dwBaseX;
	m_dwBaseY = dwBaseY;
}

void CMapOutdoor::SetEnvironmentDataName(const std::string& strEnvironmentDataName)
{
	m_envDataName = strEnvironmentDataName;
}

void CMapOutdoor::__XMasTree_Initialize()
{
	m_kXMas.m_pkTree=NULL;
	m_kXMas.m_iEffectID=-1;
}

void CMapOutdoor::XMasTree_Destroy()
{
	if (m_kXMas.m_pkTree)
	{
		CAthTreeForestDX11& rkForest=CAthTreeForestDX11::Instance();
		m_kXMas.m_pkTree->Clear();
		rkForest.DeleteInstance(m_kXMas.m_pkTree);
		m_kXMas.m_pkTree=NULL;
	}
	if (-1 != m_kXMas.m_iEffectID)
	{
		CEffectManager& rkEffMgr = CEffectManager::Instance();
		rkEffMgr.DestroyEffectInstance(m_kXMas.m_iEffectID);
		m_kXMas.m_iEffectID=-1;
	}
}

void CMapOutdoor::__XMasTree_Create(float x, float y, float z, const char* c_szTreeName, const char* c_szEffName)
{
	assert(NULL==m_kXMas.m_pkTree);
	assert(-1==m_kXMas.m_iEffectID);

	CAthTreeForestDX11& rkForest=CAthTreeForestDX11::Instance();
	DWORD dwCRC32 = GetCaseCRC32(c_szTreeName, strlen(c_szTreeName));
	m_kXMas.m_pkTree=rkForest.CreateInstance(x, y, z, dwCRC32, c_szTreeName);

	CEffectManager& rkEffMgr = CEffectManager::Instance();
	rkEffMgr.RegisterEffect(c_szEffName);
	m_kXMas.m_iEffectID = rkEffMgr.CreateEffect(c_szEffName,
												Vector3(x, y, z),
												Vector3(0.0f, 0.0f, 0.0f));
}

void CMapOutdoor::XMasTree_Set(float x, float y, float z, const char* c_szTreeName, const char* c_szEffName)
{
	XMasTree_Destroy();
	__XMasTree_Create(x, y, z, c_szTreeName, c_szEffName);
}

void CMapOutdoor::SpecialEffect_Create(DWORD dwID, float x, float y, float z, const char* c_szEffName)
{
	CEffectManager& rkEffMgr = CEffectManager::Instance();

	TSpecialEffectMap::iterator itor = m_kMap_dwID_iEffectID.find(dwID);
	if (m_kMap_dwID_iEffectID.end() != itor)
	{
		DWORD dwEffectID = itor->second;
		if (rkEffMgr.SelectEffectInstance(dwEffectID))
		{
			Matrix mat;
			MatrixIdentity(&mat);
			mat._41 = x;
			mat._42 = y;
			mat._43 = z;
			rkEffMgr.SetEffectInstanceGlobalMatrix(mat);
			return;
		}

		// Stale entry after destroy — remove so we can recreate cleanly
		m_kMap_dwID_iEffectID.erase(itor);
	}

	rkEffMgr.RegisterEffect(c_szEffName);
	DWORD dwEffectID = rkEffMgr.CreateEffect(c_szEffName,
											 Vector3(x, y, z),
											 Vector3(0.0f, 0.0f, 0.0f));
	m_kMap_dwID_iEffectID.insert(std::make_pair(dwID, dwEffectID));
}

void CMapOutdoor::SpecialEffect_Delete(DWORD dwID)
{
	TSpecialEffectMap::iterator itor = m_kMap_dwID_iEffectID.find(dwID);

	if (m_kMap_dwID_iEffectID.end() == itor)
		return;

	CEffectManager& rkEffMgr = CEffectManager::Instance();
	int iEffectID = itor->second;
	rkEffMgr.DestroyEffectInstance(iEffectID);
	m_kMap_dwID_iEffectID.erase(itor);
}

void CMapOutdoor::SpecialEffect_Destroy()
{
	CEffectManager& rkEffMgr = CEffectManager::Instance();

	TSpecialEffectMap::iterator itor = m_kMap_dwID_iEffectID.begin();
	for (; itor != m_kMap_dwID_iEffectID.end(); ++itor)
	{
		int iEffectID = itor->second;
		rkEffMgr.DestroyEffectInstance(iEffectID);
	}
	m_kMap_dwID_iEffectID.clear();
}

void CMapOutdoor::ClearGuildArea()
{
	m_rkList_kGuildArea.clear();
}

void CMapOutdoor::RegisterGuildArea(int isx, int isy, int iex, int iey)
{
	RECT rect;
	rect.left = isx;
	rect.top = isy;
	rect.right = iex;
	rect.bottom = iey;
	m_rkList_kGuildArea.push_back(rect);
}

void CMapOutdoor::VisibleMarkedArea()
{
	const DWORD dwStartTime = ELTimer_GetMSec();

	std::map<int, BYTE*> kMap_pbyMarkBuf;
	std::set<int> kSet_iProcessedMapIndex;

	//TraceError("[GUILD_BUILD] CMapOutdoor::VisibleMarkedArea - begin, %d area(s)\n", (int)m_rkList_kGuildArea.size());

	std::list<RECT>::iterator itorRect = m_rkList_kGuildArea.begin();
	for (; itorRect != m_rkList_kGuildArea.end(); ++itorRect)
	{
		const RECT & rkRect = *itorRect;

		const int iPixelW = rkRect.right - rkRect.left;
		const int iPixelH = rkRect.bottom - rkRect.top;
		if (iPixelW <= 0 || iPixelH <= 0 ||
			iPixelW > 2 * CTerrainImpl::TERRAIN_XSIZE || iPixelH > 2 * CTerrainImpl::TERRAIN_YSIZE)
		{
			//TraceError("[GUILD_BUILD] CMapOutdoor::VisibleMarkedArea - skip area (%d,%d ~ %d,%d): invalid size %dx%d\n",
				//(int)rkRect.left, (int)rkRect.top, (int)rkRect.right, (int)rkRect.bottom, iPixelW, iPixelH);
			continue;
		}

		int ix1Cell;
		int iy1Cell;
		BYTE byx1SubCell;
		BYTE byy1SubCell;
		WORD wx1TerrainNum;
		WORD wy1TerrainNum;

		int ix2Cell;
		int iy2Cell;
		BYTE byx2SubCell;
		BYTE byy2SubCell;
		WORD wx2TerrainNum;
		WORD wy2TerrainNum;

		ConvertToMapCoords(float(rkRect.left), float(rkRect.top), &ix1Cell, &iy1Cell, &byx1SubCell, &byy1SubCell, &wx1TerrainNum, &wy1TerrainNum);
		ConvertToMapCoords(float(rkRect.right), float(rkRect.bottom), &ix2Cell, &iy2Cell, &byx2SubCell, &byy2SubCell, &wx2TerrainNum, &wy2TerrainNum);

		ix1Cell = ix1Cell + wx1TerrainNum*CTerrain::ATTRMAP_XSIZE;
		iy1Cell = iy1Cell + wy1TerrainNum*CTerrain::ATTRMAP_YSIZE;
		ix2Cell = ix2Cell + wx2TerrainNum*CTerrain::ATTRMAP_XSIZE;
		iy2Cell = iy2Cell + wy2TerrainNum*CTerrain::ATTRMAP_YSIZE;

		if (ix1Cell > ix2Cell)
		{
			int iSwap = ix1Cell;
			ix1Cell = ix2Cell;
			ix2Cell = iSwap;
		}
		if (iy1Cell > iy2Cell)
		{
			int iSwap = iy1Cell;
			iy1Cell = iy2Cell;
			iy2Cell = iSwap;
		}

		const int iCellSpanX = ix2Cell - ix1Cell + 1;
		const int iCellSpanY = iy2Cell - iy1Cell + 1;

		// Guard against invalid/huge regions during map load (would freeze the client).
		if (iCellSpanX <= 0 || iCellSpanY <= 0 || iCellSpanX > 1024 || iCellSpanY > 1024)
		{
			//TraceError("[GUILD_BUILD] CMapOutdoor::VisibleMarkedArea - skip area (%d,%d ~ %d,%d): cell span %dx%d out of range\n",
				//(int)rkRect.left, (int)rkRect.top, (int)rkRect.right, (int)rkRect.bottom, iCellSpanX, iCellSpanY);
			continue;
		}

		//TraceError("[GUILD_BUILD] CMapOutdoor::VisibleMarkedArea - marking area (%d,%d ~ %d,%d), cells %dx%d\n",
			//(int)rkRect.left, (int)rkRect.top, (int)rkRect.right, (int)rkRect.bottom, iCellSpanX, iCellSpanY);

		// Fill the whole parcel so the player sees exactly where building is allowed
		// (same splat overlay style as the terrain attribute view).
		for (int ixCell = ix1Cell; ixCell <= ix2Cell; ++ixCell)
		for (int iyCell = iy1Cell; iyCell <= iy2Cell; ++iyCell)
		{
			int ixLocalCell = ixCell % CTerrain::ATTRMAP_XSIZE;
			int iyLocalCell = iyCell % CTerrain::ATTRMAP_YSIZE;
			int ixTerrain = ixCell / CTerrain::ATTRMAP_XSIZE;
			int iyTerrain = iyCell / CTerrain::ATTRMAP_YSIZE;
			int iTerrainNum = ixTerrain+iyTerrain*100;

			BYTE byTerrainNum;
			if (!GetTerrainNumFromCoord(ixTerrain, iyTerrain, &byTerrainNum))
				continue;
			CTerrain * pTerrain;
			if (!GetTerrainPointer(byTerrainNum, &pTerrain))
				continue;

			if (kMap_pbyMarkBuf.end() == kMap_pbyMarkBuf.find(iTerrainNum))
			{
				BYTE * pbyBuf = new BYTE [CTerrain::ATTRMAP_XSIZE*CTerrain::ATTRMAP_YSIZE];
				ZeroMemory(pbyBuf, CTerrain::ATTRMAP_XSIZE*CTerrain::ATTRMAP_YSIZE);
				kMap_pbyMarkBuf[iTerrainNum] = pbyBuf;
			}

			BYTE * pbyBuf = kMap_pbyMarkBuf[iTerrainNum];
			pbyBuf[ixLocalCell+iyLocalCell*CTerrain::ATTRMAP_XSIZE] = 0xff;
		}
	}

	std::map<int, BYTE*>::iterator itorTerrain = kMap_pbyMarkBuf.begin();
	for (; itorTerrain != kMap_pbyMarkBuf.end(); ++itorTerrain)
	{
		int iTerrainNum = itorTerrain->first;
		int ixTerrain = iTerrainNum%100;
		int iyTerrain = iTerrainNum/100;
		BYTE * pbyBuf = itorTerrain->second;

		BYTE byTerrainNum;
		if (!GetTerrainNumFromCoord(ixTerrain, iyTerrain, &byTerrainNum))
			continue;
		CTerrain * pTerrain;
		if (!GetTerrainPointer(byTerrainNum, &pTerrain))
			continue;

		pTerrain->AllocateMarkedSplats(pbyBuf);
	}

	//TraceError("[GUILD_BUILD] CMapOutdoor::VisibleMarkedArea - done, %d terrain(s) marked in %u ms\n",
		//(int)kMap_pbyMarkBuf.size(), ELTimer_GetMSec() - dwStartTime);

	stl_wipe_second(kMap_pbyMarkBuf);
}

void CMapOutdoor::DisableMarkedArea()
{
	for (int i = 0; i < AROUND_AREA_NUM; ++i)
	{
		if (!m_pTerrain[i])
			continue;

		m_pTerrain[i]->DeallocateMarkedSplats();
	}
}

void CMapOutdoor::ConvertToMapCoords(float fx, float fy, int *iCellX, int *iCellY, BYTE * pucSubCellX, BYTE * pucSubCellY, WORD * pwTerrainNumX, WORD * pwTerrainNumY)
{
	if ( fy < 0 )
		fy = -fy;

	int ix, iy;
	PR_FLOAT_TO_INT(fx, ix);
	PR_FLOAT_TO_INT(fy, iy);

	*pwTerrainNumX = ix / (CTerrainImpl::TERRAIN_XSIZE);
	*pwTerrainNumY = iy / (CTerrainImpl::TERRAIN_YSIZE);

	float maxx = (float) CTerrainImpl::TERRAIN_XSIZE;
	float maxy = (float) CTerrainImpl::TERRAIN_YSIZE;

	while (fx < 0)
		fx += maxx;

	while (fy < 0)
		fy += maxy;

	while (fx >= maxx)
		fx -= maxx;

	while (fy >= maxy)
		fy -= maxy;

	float fooscale = 1.0f / (float)(CTerrainImpl::HALF_CELLSCALE);

	float fCellX, fCellY;

	fCellX = fx * fooscale;
	fCellY = fy * fooscale;

	PR_FLOAT_TO_INT(fCellX, *iCellX);
	PR_FLOAT_TO_INT(fCellY, *iCellY);

	float fRatioooscale = ((float)CTerrainImpl::HEIGHT_TILE_XRATIO) * fooscale;

	float fSubcellX, fSubcellY;
	fSubcellX = fx * fRatioooscale;
	fSubcellY = fy * fRatioooscale;

	PR_FLOAT_TO_INT(fSubcellX, *pucSubCellX);
	PR_FLOAT_TO_INT(fSubcellY, *pucSubCellY);
	*pucSubCellX = (*pucSubCellX) % CTerrainImpl::HEIGHT_TILE_XRATIO;
	*pucSubCellY = (*pucSubCellY) % CTerrainImpl::HEIGHT_TILE_YRATIO;
}

Vector3 CMapOutdoor::GetStableEnvironmentSunDirection() const
{
	if (m_bShadowSunLatched)
	{
		Vector3 vInto(-m_v3ShadowSunDir.x, -m_v3ShadowSunDir.y, -m_v3ShadowSunDir.z);
		Vec3Normalize(&vInto, &vInto);
		return vInto;
	}

	Vector3 v3SunDir = m_current_v3SunPosition;
	if (mc_pEnvironmentData)
	{
		v3SunDir = mc_pEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Direction;
		if (v3SunDir.z > 0.0f)
			v3SunDir = -v3SunDir;
	}
	Vec3Normalize(&v3SunDir, &v3SunDir);
	return v3SunDir;
}

void CMapOutdoor::BeginTerrainShaderRender()
{
	if (SHADERMANAGER.IsInitialized())
	{
		// EnsureGraphicsFrustumSynced removed from here — High leaf=1 vs expect=2
		// re-ran ApplyGraphicsEnabled every terrain pass (main + water reflect) for free.
		SHADERMANAGER.BeginTerrain();
		// FLY_EXP / ASSAO can leave GPU s2 as linear while the DX11 cache still
		// thinks comparison is bound — Force restore before cascade receive.
		SHADERMANAGER.SetCharacterShadowPass(false);
		SHADERMANAGER.SetLightingEnabled(true);
		SHADERMANAGER.RestoreShadowComparisonSampler();
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
		const float fLightScale = Frustum::Instance().userTerrainLightScale;
		float fSpec = Frustum::Instance().fLightSpecularPower;
#ifdef AETHERUM2_SYSTEM_GRAFIC
		if (CPythonSystem::Instance().GetRenderPreset() == 1)
			fSpec = 0.0f; // Low: no specular light on terrain
#endif
		SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
		SHADERMANAGER.SetSpecularColor(0.98f, 0.89f, 0.63f);
		SHADERMANAGER.SetSpecularPower(24.0f);
		SHADERMANAGER.SetGlobalSpecularLightPower(fSpec);

		// High: only require C0 SRV — don't gate on m_bDrawChrShadow flicker
		// (one-frame false zeroed opacity → flat lighting / missing shadows).
		const bool bReady =
			m_bDrawShadow &&
			(Frustum::Instance().shadowType >= 2
				? (m_lpShadowMapSRV[0] != nullptr)
				: (m_bDrawChrShadow && m_lpCharacterShadowMapTexture != nullptr));
		// Planar water/puddle reflection: skip CSM PCF receive — mirror is soft on water
		// and this was a full second terrain shadow sample for free GPU burn.
		const bool bReflectionPass = Frustum::Instance().bWaterReflectionPass
			|| Frustum::Instance().bPuddleReflectionPass;
		if (bReady && !bReflectionPass)
		{
			BindDx11CascadeShadows();
			float fOp = Frustum::Instance().shadowOpacity;
			if (Frustum::Instance().shadowType < 2)
			{
				fOp = max(fOp, 0.88f);
				SHADERMANAGER.SetClassicCookieShadow(true);
			}
			if (fOp < 0.05f)
				fOp = 0.05f;
			SHADERMANAGER.SetShadowOpacity(fOp * 120.0f);
		}
		else
		{
			SHADERMANAGER.SetClassicCookieShadow(false);
			SHADERMANAGER.SetShadowTextures(nullptr, nullptr);
			SHADERMANAGER.SetShadowMidFarTextures(nullptr, nullptr);
			SHADERMANAGER.SetShadowOpacity(0.0f);
		}
		// Encode water Z as negative so terrain kills seabed shadows (water receives them).
		// ONLY when water is near the player. Wide FOV / looking at mountains loads far
		// lake patches — a high distant water Z used as global kill wiped ALL ground
		// shadows + specular (looked like light died at that camera angle).
		{
			float zWater = 0.0f;
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
			float zNear = 0.0f;
			const float px = Frustum::Instance().characterPosition.x;
			const float py = Frustum::Instance().characterPosition.y;
			const float pz = Frustum::Instance().characterPosition.z;
			// Shore range only; reject lakes well above the player (valley under plateau lake).
			// The "below a plateau lake" reject (zNear >= pz+90) also fired when the
			// player walked INTO deep water (pz = seabed): the seabed spec/glow fade
			// switched off → the sand under the water changed look at that depth.
			// Water cell under the player's own XY → he is standing in that water.
			// (Asked only when the height test fails: CTerrain::GetWaterHeight traces on dry cells.)
			long lWaterHere = 0;
			if (FindNearestWaterSurfaceZ(px, py, zNear, 2200.0f) && zNear > 1.0f
				&& (zNear < (pz + 90.0f) || GetWaterHeight((int)px, (int)fabsf(py), &lWaterHere)))
			{
				zWater = zNear;
				Frustum::Instance().waterLevel = zWater;
			}
#endif
			SHADERMANAGER.SetWaterSurfaceShadowZ(zWater);
		}

		// Terrain quality from RENDER_PRESET only. Do not gate on graphicsLevel here â€”
		// GrannyState/intro used to zero Frustum.graphicsLevel and permanently kill Ultra.
		// Low classic cookie: quality < 0.9 → terrain_ps samples gray cookie (not PCF).
		float fQuality = 0.0f;
		const BYTE preset = CPythonSystem::Instance().GetRenderPreset();
		if (Frustum::Instance().shadowType < 2)
			fQuality = 0.75f; // classic cookie
		else if (preset == 2)
			fQuality = 2.0f; // High max
		else if (Frustum::Instance().graphicsLevel >= 2)
			fQuality = 2.0f;
		else if (Frustum::Instance().graphicsLevel <= 0)
			fQuality = 1.0f;
		else
			fQuality = 1.0f;
		SHADERMANAGER.SetGraphicsQuality(fQuality);

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
		UpdateGlowLightingReflection();
#endif

		const bool bNormal = CPythonSystem::Instance().GetTerrainNormalMapEnable();
		const float fNStr = CPythonSystem::Instance().GetTerrainNormalStrength();

		// Runtime shader debug (every ~2s) — proves preset/quality/shadow bind
#if AMERIA_DEBUG_FILES()
		{
			static DWORD s_dwLastShaderDbg = 0;
			const DWORD now = GetTickCount();
			if (now - s_dwLastShaderDbg > 2000)
			{
				s_dwLastShaderDbg = now;
				char absDir[MAX_PATH];
				char absPath[MAX_PATH];
				_snprintf(absDir, sizeof(absDir), "%s\\logs", ClientPath_GetClientRoot());
				absDir[MAX_PATH - 1] = 0;
				ClientPath_EnsureDir(absDir);
				_snprintf(absPath, sizeof(absPath), "%s\\shader_runtime_debug.txt", absDir);
				absPath[MAX_PATH - 1] = 0;
				FILE* fp = fopen(absPath, "at");
				if (!fp)
					fp = fopen("logs\\shader_runtime_debug.txt", "at");
				if (fp)
				{
					SYSTEMTIME st;
					GetLocalTime(&st);
					fprintf(fp,
						"[%02d:%02d:%02d] TERRAIN BeginTerrain | preset=%u gl=%d waterLvl=%d "
						"quality=%.1f normalsCfg=%d nStr=%.2f light=%.2f spec=%.2f specUpload=%.2f "
						"shadowMaps=%d shadowOpac=%.2f drawShadow=%d drawChrShadow=%d "
						"shadowType=%d treeShadow=%d shadowRender=%d range=%.1f\n",
						st.wHour, st.wMinute, st.wSecond,
						(unsigned)preset,
						Frustum::Instance().graphicsLevel,
						Frustum::Instance().graphicsWaterLevel,
						fQuality,
						bNormal ? 1 : 0,
						fNStr,
						fLightScale,
						fSpec,
						fSpec * (Frustum::Instance().IsSnowMap() ? 3.0f : 1.6f),
						bShadowMapsReady ? 1 : 0,
						Frustum::Instance().shadowOpacity,
						m_bDrawShadow ? 1 : 0,
						m_bDrawChrShadow ? 1 : 0,
						Frustum::Instance().shadowType,
						Frustum::Instance().treeShadow,
						Frustum::Instance().shadowRender,
						Frustum::Instance().increaseShadowRangeFrustum);
					fclose(fp);
				}
				// File-only debug (TraceError every 2s pegs CPU / floods syserr).
			}
		}
#endif

		// Sync Frustum from GameOptions so HTP bind path matches CB (toggle/slider live).
		Frustum::Instance().fTerrainNormalMapEnable = bNormal ? 1.0f : 0.0f;
		Frustum::Instance().fTerrainNormalStrength = fNStr;
		Frustum::Instance().fLightSpecularPower = fSpec;
		Frustum::Instance().userTerrainLightScale = fLightScale;

		// Specular Light Intensity — match DX9 TerrainBase c13:
		// enableSpecular = fLightSpecularPower * 1.6 (normal) / * 3.0 (snow map).
		// Shader applies sheen via LightIntensity (texture color unchanged).
		float fSpecUpload = fSpec * 1.6f;
		if (Frustum::Instance().IsSnowMap())
			fSpecUpload = fSpec * 3.0f;
		if (fSpecUpload < 0.0f)
			fSpecUpload = 0.0f;
		if (fSpecUpload > 6.0f)
			fSpecUpload = 6.0f;
		float fLightUpload = fLightScale;
		if (fLightUpload < 0.25f)
			fLightUpload = 0.25f;
		if (fLightUpload > 1.5f)
			fLightUpload = 1.5f;
		float fNStrUpload = fNStr;
		if (fNStrUpload < 0.50f)
			fNStrUpload = 0.50f;
		if (fNStrUpload > 1.50f)
			fNStrUpload = 1.50f;
		SHADERMANAGER.SetTerrainVisualParams(
			bNormal ? 1.0f : 0.0f,
			fNStrUpload,
			fLightUpload,
			fSpecUpload);
		// DX9 TerrainBase c18 textureSpecularPower (default 2*6=12)
		SHADERMANAGER.SetMaterial(12.0f);

		// Puddle params via unused terrain particle CB slots (no opacity floor —
		// forcing 0.85 made ON look like a full-map darken).
		float puddleOp = Frustum::Instance().fPuddleReflectOpacity;
		if (puddleOp < 0.0f)
			puddleOp = 0.0f;
		if (puddleOp > 1.0f)
			puddleOp = 1.0f;
		float fPuddleDraw = Frustum::Instance().fPuddleEnable;
		// 2 = puddles ON *and* raining → terrain_ps adds procedural drop ripples
		// (a few ALU on puddle pixels only; CPU splashes stay capped).
		if (fPuddleDraw >= 0.5f && Frustum::Instance().selectRainFrustun > 0
			&& !Frustum::Instance().IsSnowMap() && !Frustum::Instance().bSnowMode)
			fPuddleDraw = 2.0f;
		SHADERMANAGER.SetWaterVisualParams(
			fPuddleDraw,
			Frustum::Instance().puddleThreshold,
			puddleOp);
		// SetWaterVisualParams writes y,z,w of vParticleParams — matches terrain_ps puddle reads

		// Bind puddle reflection RT (t7). terrain_ps blurs + rejects dark splash discs.
		if (!Frustum::Instance().bPuddleReflectionPass
			&& GetPuddleReflectionSRV()
			&& fPuddleDraw >= 0.5f
			&& Frustum::Instance().puddleThreshold < 1.15f)
		{
			SHADERMANAGER.SetShaderResource(7, GetPuddleReflectionSRV());
			SHADERMANAGER.SetSamplerState(7, SAMPLER_MINFILTER, FILTER_LINEAR);
			SHADERMANAGER.SetSamplerState(7, SAMPLER_MAGFILTER, FILTER_LINEAR);
			SHADERMANAGER.SetSamplerState(7, SAMPLER_MIPFILTER, FILTER_LINEAR);
			SHADERMANAGER.SetSamplerState(7, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
			SHADERMANAGER.SetSamplerState(7, SAMPLER_ADDRESSV, ADDRESS_CLAMP);
			if (HasPuddleReflectVP())
				SHADERMANAGER.SetPuddleReflectMatrix(&GetPuddleReflectVP());
		}
		else
		{
			SHADERMANAGER.SetShaderResourceNullable(7, nullptr);
			SHADERMANAGER.SetPuddleReflectMatrix(nullptr);
		}

		if (Frustum::Instance().dynamicLight == 0)
		{
			SHADERMANAGER.EnableLight(0, false);
			SHADERMANAGER.SetSunDirection(0.0f, 0.0f, 0.0f, 0.0f);
			SHADERMANAGER.SetGlobalAmbient(0.72f, 0.72f, 0.74f, 1.0f);
		}
		else if (mc_pEnvironmentData && mc_pEnvironmentData->bDirLightsEnable[ENV_DIRLIGHT_BACKGROUND])
		{
			TLight envLight = mc_pEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND];
			// Env files sometimes store "toward the sun" (z>0). Lighting and CSM both need
			// D3D-style from-sun-into-scene (z<=0). Without the flip, flats stay black and
			// only mountain slopes catch the light.
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
			if (m_bShadowSunLatched)
			{
				envLight.Direction.x = -m_v3ShadowSunDir.x;
				envLight.Direction.y = -m_v3ShadowSunDir.y;
				envLight.Direction.z = -m_v3ShadowSunDir.z;
				const float fLen = sqrtf(
					envLight.Direction.x * envLight.Direction.x +
					envLight.Direction.y * envLight.Direction.y +
					envLight.Direction.z * envLight.Direction.z);
				if (fLen > 0.0001f)
				{
					envLight.Direction.x /= fLen;
					envLight.Direction.y /= fLen;
					envLight.Direction.z /= fLen;
				}
			}
			else
				envLight.Direction = GetStableEnvironmentSunDirection();
#else
			if (envLight.Direction.z > 0.0f)
			{
				envLight.Direction.x = -envLight.Direction.x;
				envLight.Direction.y = -envLight.Direction.y;
				envLight.Direction.z = -envLight.Direction.z;
			}
#endif
			SHADERMANAGER.EnableLight(0, true);
			SHADERMANAGER.SetLight(0, &envLight);

			const Vector3& sunDir = envLight.Direction;
			float sunI = max(0.55f, (envLight.Diffuse.r + envLight.Diffuse.g + envLight.Diffuse.b) / 3.0f);
			if (sunI > 1.25f)
				sunI = 1.25f;
			SHADERMANAGER.SetSunDirection(sunDir.x, sunDir.y, sunDir.z, sunI);

			const Color& ambient = envLight.Ambient;
			SHADERMANAGER.SetGlobalAmbient(
				ambient.r * 0.55f,
				ambient.g * 0.55f,
				ambient.b * 0.55f,
				1.0f);
		}
		else
		{
			SHADERMANAGER.SetSunDirection(0.35f, 0.25f, -0.90f, 0.85f);
		}

		// Final assert: mesh SetSpecularTune must not leave stale z/w — terrain owns vPBRParams.
		SHADERMANAGER.SetTerrainVisualParams(
			bNormal ? 1.0f : 0.0f,
			fNStrUpload,
			fLightUpload,
			fSpecUpload);
		SHADERMANAGER.SetMaterial(12.0f);

		// Force camera eye into CB — debug showed cam=(0,0,0) at BeginTerrain (breaks V/raza).
		{
			CCamera* pCam = CCameraManager::Instance().GetCurrentCamera();
			if (pCam)
			{
				Vector3 eye(pCam->GetEye());
				SHADERMANAGER.SetCameraPosition(&eye);
			}
		}

		SHADERMANAGER.CommitChanges();

		// Specular Light Intensity debug → client-test/logs/specular_light_debug.txt
		{
			static DWORD s_dwLastSpecDbg = 0;
			const DWORD nowSpec = GetTickCount();
			if (nowSpec - s_dwLastSpecDbg > 500)
			{
				s_dwLastSpecDbg = nowSpec;
				SHADERMANAGER.DebugLogSpecularLight("BeginTerrain+Commit", fSpec, fSpecUpload);
			}
		}
	}
}

void CMapOutdoor::EndTerrainShaderRender()
{
	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.SetShaderResourceNullable(7, nullptr);
		// Unbind terrain-only glow map; keep point lights 1..N for buildings/trees
		// (same skill light spilling onto nearby walls — physics-like proximity).
		SHADERMANAGER.SetGlowBlobTexture(nullptr);
		SHADERMANAGER.SetSkyTint(0xFFFFFFFF);
		// Terrain writes lightMultiply/specularEnable into vPBRParams.z/w which mesh
		// specular reuses as intensity/power — reset so GR2 armor/weapons keep specular.
		// Sticky mob ForceDiffuse refuses w>=0 clear (SetSpecularTune + emissive.w gate).
		SHADERMANAGER.SetSpecularTune(0.0f, 0.0f);
		SHADERMANAGER.SetSpecularColor(0.0f, 0.0f, 0.0f);
		SHADERMANAGER.CommitChanges();
		SHADERMANAGER.End();
	}
}

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
void CMapOutdoor::ClearGlowObjectLights()
{
	if (!SHADERMANAGER.IsInitialized())
		return;
	for (int i = 1; i <= 8; ++i)
		SHADERMANAGER.LightEnable((UINT)i, FALSE);
	SHADERMANAGER.CommitChanges();
}
#endif

void CMapOutdoor::SetTerrainShaderTextureTransforms(const void* pMatTex0, const void* pMatTex1)
{
	if (SHADERMANAGER.IsInitialized())
	{
		if (pMatTex0)
			SHADERMANAGER.SetTextureMatrix(0, reinterpret_cast<const Matrix*>(pMatTex0));
		if (pMatTex1)
			SHADERMANAGER.SetTextureMatrix(1, reinterpret_cast<const Matrix*>(pMatTex1));
		SHADERMANAGER.CommitChanges();
	}
}

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
static const UINT GLOW_BLOB_MAP_SIZE = 256;

void CMapOutdoor::CreateGlowLightingResources()
{
	if (m_pGlowBlobTex)
		return;
	if (!ms_pDevice)
		return;

	D3D11_TEXTURE2D_DESC desc = {};
	desc.Width = GLOW_BLOB_MAP_SIZE;
	desc.Height = GLOW_BLOB_MAP_SIZE;
	desc.MipLevels = 1;
	desc.ArraySize = 1;
	desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	desc.SampleDesc.Count = 1;
	desc.Usage = D3D11_USAGE_DYNAMIC;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

	if (FAILED(ms_pDevice->CreateTexture2D(&desc, nullptr, &m_pGlowBlobTex)) || !m_pGlowBlobTex)
	{
		TraceError("CreateGlowLightingResources: CreateTexture2D failed");
		return;
	}
	if (FAILED(ms_pDevice->CreateShaderResourceView(m_pGlowBlobTex, nullptr, &m_pGlowBlobSRV)))
	{
		SAFE_RELEASE(m_pGlowBlobTex);
		TraceError("CreateGlowLightingResources: CreateSRV failed");
		return;
	}
	m_GlowBlobCPU.assign(GLOW_BLOB_MAP_SIZE * GLOW_BLOB_MAP_SIZE * 4, 0);
}

void CMapOutdoor::DestroyGlowLightingResources()
{
	SAFE_RELEASE(m_pGlowBlobSRV);
	SAFE_RELEASE(m_pGlowBlobTex);
	m_GlowBlobCPU.clear();
}

void CMapOutdoor::UpdateGlowLightingReflection()
{
	if (!SHADERMANAGER.IsInitialized())
		return;

	// Render-scale < 100%: glow blob stamps (hit/death particles) become cyan
	// speckles after upscale. Keep glow only at native 100%.
	bool bUpscaleActive = false;

	// FLY_EXP/HP/SP: glow blob UV square = hard lit/dark diagonal (same look as CSM).
	const bool bFlyActive = (CFlyingManager::Instance().GetFlyingInstanceCount() > 0);
	if (bUpscaleActive || Frustum::Instance().fGlowLightingEnable < 0.5f || bFlyActive)
	{
		SHADERMANAGER.SetGlowLightingParams(0.0f, 0.0f, 1.0f, 0.0f);
		SHADERMANAGER.SetGlowBlobTexture(nullptr);
		for (int i = 1; i <= 8; ++i)
			SHADERMANAGER.LightEnable((UINT)i, FALSE);
		return;
	}

	CreateGlowLightingResources();
	if (!m_pGlowBlobTex || !m_pGlowBlobSRV)
	{
		SHADERMANAGER.SetGlowLightingParams(0.0f, 0.0f, 1.0f, 0.0f);
		for (int i = 1; i <= 8; ++i)
			SHADERMANAGER.LightEnable((UINT)i, FALSE);
		return;
	}

	CCamera* pCam = CCameraManager::Instance().GetCurrentCamera();
	float cx = 0.0f, cy = 0.0f;
	if (pCam)
	{
		const Vector3& t = pCam->GetTarget();
		// Quantize center so UV doesn't swim when camera micro-moves
		cx = floorf(t.x / 128.0f) * 128.0f;
		cy = floorf(t.y / 128.0f) * 128.0f;
	}
	m_fGlowCenterX = cx;
	m_fGlowCenterY = cy;
	m_fGlowHalf = 5000.0f;

	const float maxDist = m_fGlowHalf * 1.05f;
	CEffectManager::TGlowBlob blobs[128];
	const int nBlobs = CEffectManager::Instance().CollectGlowBlobs(
		blobs, 128, cx, cy, maxDist * maxDist);

	if (!m_GlowBlobCPU.empty())
		memset(&m_GlowBlobCPU[0], 0, m_GlowBlobCPU.size());

	const float mapScale = (float)(GLOW_BLOB_MAP_SIZE - 1) / (m_fGlowHalf * 2.0f);

	for (int iBlob = 0; iBlob < nBlobs; ++iBlob)
	{
		const CEffectManager::TGlowBlob& b = blobs[iBlob];
		const float u = (b.x - cx) / (m_fGlowHalf * 2.0f) + 0.5f;
		const float v = (b.y - cy) / (m_fGlowHalf * 2.0f) + 0.5f;
		if (u < -0.02f || u > 1.02f || v < -0.02f || v > 1.02f)
			continue;

		const float px = u * (float)(GLOW_BLOB_MAP_SIZE - 1);
		const float py = v * (float)(GLOW_BLOB_MAP_SIZE - 1);

		float dirX = b.dirX;
		float dirY = b.dirY;
		const float dlen = sqrtf(dirX * dirX + dirY * dirY);
		if (dlen > 1e-4f)
		{
			dirX /= dlen;
			dirY /= dlen;
		}
		else
		{
			dirX = 1.0f;
			dirY = 0.0f;
		}

		// Oriented ellipse: long along skill, thin across (billboard footprint)
		const float alongPx = max(b.halfAlong * mapScale, 2.0f);
		const float acrossPx = max(b.halfAcross * mapScale, 1.2f);
		const float pad = max(alongPx, acrossPx) + 1.0f;
		const int x0 = max(0, (int)(px - pad));
		const int y0 = max(0, (int)(py - pad));
		const int x1 = min((int)GLOW_BLOB_MAP_SIZE - 1, (int)(px + pad));
		const int y1 = min((int)GLOW_BLOB_MAP_SIZE - 1, (int)(py + pad));
		const float invAlong = 1.0f / alongPx;
		const float invAcross = 1.0f / acrossPx;

		for (int y = y0; y <= y1; ++y)
		{
			for (int x = x0; x <= x1; ++x)
			{
				const float ddx = (float)x - px;
				const float ddy = (float)y - py;
				const float along = ddx * dirX + ddy * dirY;
				const float across = -ddx * dirY + ddy * dirX;
				const float ea = along * invAlong;
				const float eb = across * invAcross;
				const float e2 = ea * ea + eb * eb;
				if (e2 >= 1.0f)
					continue;
				const float fall = 1.0f - e2;
				const float w = fall * fall * b.intensity * 1.15f;
				BYTE* p = &m_GlowBlobCPU[(y * GLOW_BLOB_MAP_SIZE + x) * 4];
				const int nr = min(255, (int)p[0] + (int)(b.r * w * 255.0f));
				const int ng = min(255, (int)p[1] + (int)(b.g * w * 255.0f));
				const int nb = min(255, (int)p[2] + (int)(b.b * w * 255.0f));
				// Alpha = intensity mask so black skills (RGB≈0) can still darken terrain
				const int na = min(255, (int)p[3] + (int)(w * 255.0f));
				p[0] = (BYTE)nr;
				p[1] = (BYTE)ng;
				p[2] = (BYTE)nb;
				p[3] = (BYTE)na;
			}
		}
	}

	D3D11_MAPPED_SUBRESOURCE mapped;
	if (SUCCEEDED(ms_pContext->Map(m_pGlowBlobTex, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
	{
		BYTE* dst = (BYTE*)mapped.pData;
		const UINT srcPitch = GLOW_BLOB_MAP_SIZE * 4;
		for (UINT row = 0; row < GLOW_BLOB_MAP_SIZE; ++row)
			memcpy(dst + row * mapped.RowPitch, &m_GlowBlobCPU[row * srcPitch], srcPitch);
		ms_pContext->Unmap(m_pGlowBlobTex, 0);
	}

	// Point lights for buildings / trees / characters (terrain uses blob map only).
	// Cluster nearby samples so we stay within a few dynamic lights.
	const int kMaxGlowLights = 4;
	float lx[4], ly[4], lz[4], lr[4], lg[4], lb[4], lw[4];
	int nGlowLights = 0;
	for (int i = 0; i < nBlobs; ++i)
	{
		const CEffectManager::TGlowBlob& b = blobs[i];
		int merge = -1;
		float bestD = 90.0f * 90.0f;
		for (int j = 0; j < nGlowLights; ++j)
		{
			const float ddx = b.x - lx[j];
			const float ddy = b.y - ly[j];
			const float d2 = ddx * ddx + ddy * ddy;
			if (d2 < bestD)
			{
				bestD = d2;
				merge = j;
			}
		}
		// Black skill RGB≈0 must not become additive point lights (was forced white in CalcLight)
		const float blobLum = b.r + b.g + b.b;
		if (blobLum < 0.02f)
			continue;
		const float w = max(b.intensity, 0.15f);
		if (merge >= 0)
		{
			const float tw = lw[merge] + w;
			lx[merge] = (lx[merge] * lw[merge] + b.x * w) / tw;
			ly[merge] = (ly[merge] * lw[merge] + b.y * w) / tw;
			lz[merge] = (lz[merge] * lw[merge] + b.z * w) / tw;
			lr[merge] = (lr[merge] * lw[merge] + b.r * w) / tw;
			lg[merge] = (lg[merge] * lw[merge] + b.g * w) / tw;
			lb[merge] = (lb[merge] * lw[merge] + b.b * w) / tw;
			lw[merge] = tw;
		}
		else if (nGlowLights < kMaxGlowLights)
		{
			lx[nGlowLights] = b.x;
			ly[nGlowLights] = b.y;
			lz[nGlowLights] = b.z;
			lr[nGlowLights] = b.r;
			lg[nGlowLights] = b.g;
			lb[nGlowLights] = b.b;
			lw[nGlowLights] = w;
			++nGlowLights;
		}
	}

	int nLightsSet = 0;
	for (int i = 0; i < nGlowLights; ++i)
	{
		const float lum = lr[i] + lg[i] + lb[i];
		if (lum < 0.02f)
			continue;
		DX11Light L;
		ZeroMemory(&L, sizeof(L));
		// Soft fill on walls — mid intensity (not washed, not invisible)
		const float inten = min(max(lw[i] * 0.95f, 0.50f), 1.25f);
		L.Position = XMFLOAT4(lx[i], ly[i], lz[i] + 25.0f, (float)LIGHT_POINT);
		L.Direction = XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f);
		L.Color = XMFLOAT4(lr[i] * inten, lg[i] * inten, lb[i] * inten, 1.0f);
		const float range = 500.0f;
		L.Attenuation = XMFLOAT4(1.0f, 0.0028f, 2.8f / (range * range), range);
		++nLightsSet;
		SHADERMANAGER.SetLight((UINT)nLightsSet, L);
		SHADERMANAGER.LightEnable((UINT)nLightsSet, TRUE);
	}
	for (int i = nLightsSet + 1; i <= 8; ++i)
		SHADERMANAGER.LightEnable((UINT)i, FALSE);

	SHADERMANAGER.SetGlowLightingParams(cx, cy, m_fGlowHalf, nBlobs > 0 ? 1.0f : 0.0f);
	SHADERMANAGER.SetGlowBlobTexture(nBlobs > 0 ? m_pGlowBlobSRV : nullptr);
	SHADERMANAGER.CommitChanges();
}
#endif

void CMapOutdoor::RefreshTextureQualityBindings()
{
	// Do not call CTextureSet::Reload(): that CResource::Reload() clears the
	// kept DDS bytes and reads the pack again. The images were just reuploaded.
	const unsigned long count = m_TextureSet.GetTextureCount();
	for (unsigned long i = 1; i < count; ++i)
	{
		TTerrainTexture& tex = m_TextureSet.GetTexture(i);
		CGraphicTexture* pAlbedo = tex.ImageInstance.GetTexturePointer();
		tex.pd3dTexture = (pAlbedo && !pAlbedo->IsEmpty()) ? pAlbedo->GetD3DTexture() : NULL;

		if (!tex.bNormalMapLookupDone)
			continue;
		tex.bNormalMapLookupDone = false;
		tex.pd3dNormalTexture = NULL;
		TerrainTextureNormal_EnsureLoaded(tex, (int)i);
	}

	for (int i = 0; i < AROUND_AREA_NUM; ++i)
	{
		if (m_pTerrain[i])
			m_pTerrain[i]->RebindCachedImageTextures();
	}
}
