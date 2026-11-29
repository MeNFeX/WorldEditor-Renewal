// PythonBackground.cpp: implementation of the CPythonBackground class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "Locale_inc.h"
#include "../eterBase/RemoteryProfile.h"
#include "../eterlib/CullingManager.h"
#include "../eterlib/Camera.h"
#include "../eterPack/EterPackManager.h"
#include "../gamelib/MapOutDoor.h"
#include "../gamelib/PropertyLoader.h"

#include "PythonBackground.h"
#include "../eterlib/RenderProfiler.h"
#include "../SphereLib/frustum.h"
#include "../AthVegetation/AthTreeForestDX11.h"
#include "../GameLib/WaterReflectionDebug.h"
#include "../GameLib/WaterDebug.h"
#ifdef AET2_CUSTOM_VEGETATION
#include "../AthVegetation/VegetationManager.h"
#endif
#include "../eterlib/StateManager.h"
#include "../eterlib/GrpBase.h"
#include "../eterlib/ShaderManager.h"
#include "../eterlib/Dx11PassProfiler.h"
#include "../eterlib/GpuFrameTimer.h"
#include "../EterGrnLib/ModelInstance.h"
#include "../AthVegetation/AthTreeForestDX11.h"
#include "../eterBase/Timer.h"
#include "../eterBase/StartupClientLog.h"
#include "../EterPythonLib/PythonGraphic.h"   // CPythonGraphic::Instance().UpdateViewMatrix() for the reflection view
#include "PythonApplication.h"
#include "PythonCharacterManager.h"
#include "PythonNetworkStream.h"
#include "PythonMiniMap.h"
#ifdef ENABLE_METIN_INSTANCED_FX
#include "MetinInstancedRenderer.h"
#endif
#include "PythonPlayer.h"
#include "PythonSystem.h"
#include "InstanceBase.h"
#include "../AudioLib/SoundManager.h"
#include "../EffectLib/EffectManager.h"
#include "../GameLib/FlyingObjectManager.h"

#if defined(__BL_BATTLE_ROYALE__)
#include "PythonBattleRoyaleManager.h"
#endif

std::string g_strEffectName = "d:/ymir work/effect/etc/direction/direction_land.mse";
std::string g_strEffectNameShop = "d:/ymir work/effect/direction/direction_land2.mse";
#if defined(WJ_COMBAT_ZONE)
std::string g_strEffectTargetLeaving = "d:/ymir work/effect/etc/direction/direction_land_dragonroom.mse";
#endif
DWORD CPythonBackground::GetRenderShadowTime()
{
	return m_dwRenderShadowTime;
}

bool CPythonBackground::SetVisiblePart(int eMapOutDoorPart, bool isVisible)
{
	if (!m_pkMap)
		return false;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.SetVisiblePart(eMapOutDoorPart, isVisible);
	return true;
}

void CPythonBackground::EnableTerrainOnlyForHeight()
{
	if (!m_pkMap)
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.EnableTerrainOnlyForHeight(TRUE);
}

bool CPythonBackground::SetSplatLimit(int iSplatNum)
{
	if (!m_pkMap)
		return false;

	CMapOutdoor& rkMap = GetMapOutdoorRef();
	rkMap.SetSplatLimit(iSplatNum);
	return true;
}

void CPythonBackground::CreateCharacterShadowTexture()
{
	if (!m_pkMap)
		return;

	CMapOutdoor& rkMap = GetMapOutdoorRef();
	rkMap.CreateCharacterShadowTexture();
}

void CPythonBackground::ReleaseCharacterShadowTexture()
{
	if (!m_pkMap)
		return;

	CMapOutdoor& rkMap = GetMapOutdoorRef();
	rkMap.ReleaseCharacterShadowTexture();
}

void CPythonBackground::RefreshShadowLevel()
{
	if (!m_pkMap)
		return;

	// Always push the saved level onto the current outdoor map. After rewarp the
	// map instance is recreated with m_bDrawShadow=false; SetShadowLevel() skips
	// work when the level is unchanged, so shadows stayed off until options changed.
	m_eShadowLevel = CPythonSystem::Instance().GetShadowLevel();
	ApplyShadowLevelToMap();
}

bool CPythonBackground::SetShadowLevel(int eLevel)
{
	if (!m_pkMap)
		return false;

	// Always refresh - map reload/device reset may invalidate previous shadow state.
	m_eShadowLevel = eLevel;
	return ApplyShadowLevelToMap();
}

bool CPythonBackground::ApplyShadowLevelToMap()
{
	if (!m_pkMap)
		return false;

	auto& rkMap = GetMapOutdoorRef();

	switch (m_eShadowLevel)
	{
		case SHADOW_NONE:
			rkMap.SetDrawShadow(false);
			rkMap.SetDrawCharacterShadow(false);
			rkMap.SetShadowTextureSize(256);
			break;

		case SHADOW_GROUND:
			rkMap.SetDrawShadow(true);
			rkMap.SetDrawCharacterShadow(true);
			rkMap.SetShadowTextureSize(1024);
			break;

		case SHADOW_GROUND_AND_SOLO:
			rkMap.SetDrawShadow(true);
			rkMap.SetDrawCharacterShadow(true);
			// Low cookie: 2048 = 8000u char field / 16000u tree field, sharper than 1024.
			rkMap.SetShadowTextureSize(2048);
			break;

		case SHADOW_ALL:
		case SHADOW_ALL_HIGH:
		case SHADOW_ALL_MAX:
			rkMap.SetDrawShadow(true);
			rkMap.SetDrawCharacterShadow(true);
			if (Frustum::Instance().shadowType >= 2)
			{
				// Clean DX11 client: 4 cascades at 2048. Tight orthos keep the silhouette sharp.
				rkMap.SetShadowTextureSize(2048);
				rkMap.SetShadowCascadeCount(4);
			}
			else
			{
				rkMap.SetShadowTextureSize(1024);
				rkMap.SetShadowCascadeCount(1);
			}
			break;

		default:
			TraceError("Unknown shadow level: %d.", m_eShadowLevel);
			return false;
	}

	return true;
}

void CPythonBackground::SelectViewDistanceNum(int eNum)
{
	if (!m_pkMap)
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();

	if (!mc_pcurEnvironmentData)
	{
		TraceError("CPythonBackground::SelectViewDistanceNum(int eNum=%d) mc_pcurEnvironmentData is NULL", eNum);
		return;
	}

	m_eViewDistanceNum = eNum;

	TEnvironmentData * env = ((TEnvironmentData *) mc_pcurEnvironmentData);

	if (env->bReserve)
	{
#if !defined(__BL_FOG_FIX__)
		env->m_fFogNearDistance = m_ViewDistanceSet[m_eViewDistanceNum].m_fFogStart;
		env->m_fFogFarDistance = m_ViewDistanceSet[m_eViewDistanceNum].m_fFogEnd;
		env->v3SkyBoxScale = m_ViewDistanceSet[m_eViewDistanceNum].m_v3SkyBoxScale;
		rkMap.SetEnvironmentSkyBox();
#endif
	}
}

void CPythonBackground::SetViewDistanceSet(int eNum, float fFarClip)
{
	// Long fog ramp — objects dissolve gradually instead of popping at far clip.
	m_ViewDistanceSet[eNum].m_fFogStart		= fFarClip * 0.38f;
	m_ViewDistanceSet[eNum].m_fFogEnd		= fFarClip * 0.98f;

	float fSkyBoxScale						= fFarClip * 0.60f;
	m_ViewDistanceSet[eNum].m_v3SkyBoxScale	= Vector3(fSkyBoxScale, fSkyBoxScale, fSkyBoxScale);
	m_ViewDistanceSet[eNum].m_fFarClip		= fFarClip;

	if (!m_pkMap)
		return;

	if (eNum == m_eViewDistanceNum)
		SelectViewDistanceNum(eNum);
}

#if defined(__BL_FOG_FIX__)
void CPythonBackground::CacheFogBaseline()
{
	if (!mc_pcurEnvironmentData)
		return;

	m_fFogNearBase = mc_pcurEnvironmentData->GetFogNearDistance();
	m_fFogFarBase = mc_pcurEnvironmentData->GetFogFarDistance();
	m_bFogBaselineReady = true;
}

void CPythonBackground::RestoreFogBaseline()
{
	if (!mc_pcurEnvironmentData || !m_bFogBaselineReady)
		return;

	TEnvironmentData* env = (TEnvironmentData*)mc_pcurEnvironmentData;
	env->m_fFogNearDistance = m_fFogNearBase;
	env->m_fFogFarDistance = m_fFogFarBase;
}

void CPythonBackground::ApplyFogDensityFromSlider(const float fFogDist)
{
	float fClamped = fFogDist;
	if (fClamped < 0.0f)
		fClamped = 0.0f;
	if (fClamped > 25600.0f)
		fClamped = 25600.0f;

	if (!CPythonSystem::Instance().IsFogEnvironment())
	{
		if (SHADERMANAGER.IsInitialized())
		{
			SHADERMANAGER.DebugLogFog(
				"ApplyFogDensityFromSlider/SKIP_UI_OFF",
				0, fClamped,
				-1,
				mc_pcurEnvironmentData && mc_pcurEnvironmentData->bFogEnable ? 1 : 0,
				m_bFogBaselineReady ? m_fFogNearBase : -1.0f,
				m_bFogBaselineReady ? m_fFogFarBase : -1.0f,
				GetFarClip());
		}
		return;
	}

	if (!m_bFogBaselineReady)
		CacheFogBaseline();
	if (m_bFogBaselineReady && mc_pcurEnvironmentData)
		RestoreFogBaseline();

	// fogDist from UI: LOW = dense (near), HIGH = light (far) — matches radio Dense/Light.
	// Slider % is inverted in Python (0%=light/far, 100%=dense/near).
	float tLight = (fClamped - 5500.0f) / (25600.0f - 5500.0f);
	if (tLight < 0.0f)
		tLight = 0.0f;
	if (tLight > 1.0f)
		tLight = 1.0f;
	float fView = GetFarClip();
	if (fView < 1000.0f)
		fView = 25600.0f;
	// 100% ~1.5x denser/closer than previous max (user: still too far at 100%)
	// Dense still starts earlier, but keep a long ramp so nothing pops at one distance.
	const float fStartClose = fView * 0.28f; // dense
	const float fStartFar = fView * 0.48f;   // light
	float fStart = fStartClose + (fStartFar - fStartClose) * tLight;
	if (fStart < 4500.0f)
		fStart = 4500.0f;
	const float fEndClose = fView * 0.88f;
	const float fEndFar = fView * 1.02f;
	float fEnd = fEndClose + (fEndFar - fEndClose) * tLight;
	if (fEnd < fStart + fView * 0.35f)
		fEnd = fStart + fView * 0.35f;
	const float fDensity = 1.0f;

	SetShaderFogDistances(fStart, fEnd);

	if (SHADERMANAGER.IsInitialized())
	{
		DWORD dwFog = 0xFFAAAAAA;
		if (mc_pcurEnvironmentData)
			dwFog = mc_pcurEnvironmentData->FogColor;
		SHADERMANAGER.SetVolFogDensity(fDensity);
		SHADERMANAGER.SetVolFogStart(fStart);
		SHADERMANAGER.SetFog(true, fStart, fEnd, dwFog, true);
		SHADERMANAGER.SetFogEnabled(true);
		SHADERMANAGER.SetPerMaterialFogEnabled(true);
		SHADERMANAGER.DebugLogFog(
			"ApplyFogDensityFromSlider",
			CPythonSystem::Instance().IsFogEnvironment() ? 1 : 0,
			fClamped,
			-1,
			mc_pcurEnvironmentData && mc_pcurEnvironmentData->bFogEnable ? 1 : 0,
			m_bFogBaselineReady ? m_fFogNearBase : -1.0f,
			m_bFogBaselineReady ? m_fFogFarBase : -1.0f,
			fView,
			1,
			fStart, fEnd);
	}
}
#endif

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
float CPythonBackground::GetObjectDistance()
{
	return CPythonSystem::instance().GetObjectDistance();
}
#endif

float CPythonBackground::GetFarClip()
{
	if (!m_pkMap)
		return 50000.0f;

	if (m_ViewDistanceSet[m_eViewDistanceNum].m_fFarClip==0.0f)
	{
		TraceError("CPythonBackground::GetFarClip m_eViewDistanceNum=%d", m_eViewDistanceNum);
		m_ViewDistanceSet[m_eViewDistanceNum].m_fFarClip=25600.0f;
	}

	return m_ViewDistanceSet[m_eViewDistanceNum].m_fFarClip;
}

void CPythonBackground::GetDistanceSetInfo(int * peNum, float * pfStart, float * pfEnd, float * pfFarClip)
{
	if (!m_pkMap)
	{
		*peNum = 4;
		*pfStart= 10000.0f;
		*pfEnd= 15000.0f;
		*pfFarClip = 50000.0f;
		return;
	}
	*peNum = m_eViewDistanceNum;
	*pfStart = m_ViewDistanceSet[m_eViewDistanceNum].m_fFogStart;
	*pfEnd= m_ViewDistanceSet[m_eViewDistanceNum].m_fFogEnd;
	*pfFarClip = m_ViewDistanceSet[m_eViewDistanceNum].m_fFarClip;
}

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CPythonBackground::CPythonBackground()
{
	m_dwRenderShadowTime=0;
	m_eViewDistanceNum=0;
	m_eViewDistanceNum=0;
	m_eViewDistanceNum=0;
	m_eShadowLevel=SHADOW_NONE;
	m_dwBaseX=0;
	m_dwBaseY=0;
	m_strMapName="";
	m_iDayMode = DAY_MODE_LIGHT;
	m_iXMasTreeGrade = 0;
	m_bVisibleGuildArea = FALSE;
#if defined(__BL_FOG_FIX__)
	m_fFogNearBase = 10000.0f;
	m_fFogFarBase = 20000.0f;
	m_bFogBaselineReady = false;
#endif

	SetViewDistanceSet(4, 25600.0f);
	SetViewDistanceSet(3, 25600.0f);
	SetViewDistanceSet(2, 25600.0f);
	SetViewDistanceSet(1, 25600.0f);
	SetViewDistanceSet(0, 25600.0f);
	Initialize();
}

CPythonBackground::~CPythonBackground()
{
	Tracen("CPythonBackground Clear");
}

void CPythonBackground::Initialize()
{
#ifdef ENABLE_ATLASINFO_FROM_ROOT
	std::string stAtlasInfoFileName("AtlasInfo.txt");
#else
	std::string stAtlasInfoFileName (LocaleService_GetLocalePath());
	stAtlasInfoFileName += "/AtlasInfo.txt";
#endif
	SetAtlasInfoFileName(stAtlasInfoFileName.c_str());
	CMapManager::Initialize();
}

void CPythonBackground::__CreateProperty()
{
	if (!m_PropertyManager.Initialize("property.xml"))
	{
		TraceError("Cannot initialize property.");
		abort();
	}
}

//////////////////////////////////////////////////////////////////////
// Normal Functions
//////////////////////////////////////////////////////////////////////

bool CPythonBackground::GetPickingPoint(Vector3 * v3IntersectPt)
{
	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.GetPickingPoint(v3IntersectPt);
}

bool CPythonBackground::GetPickingPointWithRay(const CRay & rRay, Vector3 * v3IntersectPt)
{
	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.GetPickingPointWithRay(rRay, v3IntersectPt);
}

bool CPythonBackground::GetPickingPointWithRayOnlyTerrain(const CRay & rRay, Vector3 * v3IntersectPt)
{
	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.GetPickingPointWithRayOnlyTerrain(rRay, v3IntersectPt);
}

BOOL CPythonBackground::GetLightDirection(Vector3 & rv3LightDirection)
{
	if (!mc_pcurEnvironmentData)
		return FALSE;

	rv3LightDirection.x = mc_pcurEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Direction.x;
	rv3LightDirection.y = mc_pcurEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Direction.y;
	rv3LightDirection.z = mc_pcurEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Direction.z;
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////
void CPythonBackground::Destroy()
{
#ifdef AET2_GRASS_GPU
	// Must ReleaseGrass BEFORE map teardown — otherwise texture-cache pointers
	// and GPU buffers go stale. Relogin then soft-fills into dead SRVs until the
	// user toggles Low→High (SetRenderPreset calls ReleaseGrass).
	if (IsMapReady())
		GetMapOutdoorRef().ReleaseGrass();
	else
		CMapOutdoor::RefreshGrassPlacement();
	Frustum::Instance().mapWithGrass = false;
	Frustum::Instance().grassMatrices.clear();
	Frustum::Instance().grassMatrixTypes.clear();
	Frustum::Instance().grassMatrixTextures.clear();
	Frustum::Instance().lastGrassPosition = Vector3(FLT_MAX, FLT_MAX, FLT_MAX);
	Frustum::Instance().grassTexturesInitialized = false;
#endif
	CMapManager::Destroy();
	m_SnowEnvironment.Destroy();
	m_bVisibleGuildArea = FALSE;
}

void CPythonBackground::Create()
{
	static int s_isCreateProperty=false;

	if (!s_isCreateProperty)
	{
		s_isCreateProperty=true;
		__CreateProperty();
	}

	CMapManager::Create();

	m_SnowEnvironment.Create();
}

struct FGetPortalID
{
	float m_fRequestX, m_fRequestY;
	std::set<int> m_kSet_iPortalID;
	FGetPortalID(float fRequestX, float fRequestY)
	{
		m_fRequestX=fRequestX;
		m_fRequestY=fRequestY;
	}
	void operator () (CGraphicObjectInstance * pObject)
	{
		for (int i = 0; i < PORTAL_ID_MAX_NUM; ++i)
		{
			int iID = pObject->GetPortal(i);
			if (0 == iID)
				break;

			m_kSet_iPortalID.insert(iID);
		}
	}
};

void CPythonBackground::Update(float fCenterX, float fCenterY, float fCenterZ)
{
	if (!IsMapReady())
		return;
#ifdef __PERFORMANCE_CHECKER__
	DWORD t1=ELTimer_GetMSec();
#endif
	UpdateMap(fCenterX, fCenterY, fCenterZ);
#ifdef __PERFORMANCE_CHECKER__
	DWORD t2=ELTimer_GetMSec();
#endif
	UpdateAroundAmbience(fCenterX, fCenterY, fCenterZ);
#ifdef __PERFORMANCE_CHECKER__
	DWORD t3=ELTimer_GetMSec();
#endif
	m_SnowEnvironment.Update(Vector3(fCenterX, -fCenterY, fCenterZ));
#if defined(WJ_COMBAT_ZONE)
	{
		std::map<DWORD, DWORD>::iterator itor = m_kMapCombatZone_dwTargetID_dwChrID.begin();
		for (; itor != m_kMapCombatZone_dwTargetID_dwChrID.end(); ++itor)
		{
			DWORD dwTargetID = itor->first;
			DWORD dwChrID = itor->second;

			CInstanceBase * pInstance = CPythonCharacterManager::Instance().GetInstancePtr(dwChrID);

			if (!pInstance)
				continue;

			TPixelPosition kPixelPosition;
			pInstance->NEW_GetPixelPosition(&kPixelPosition);

			CreateSpecialEffect(dwTargetID,
								+kPixelPosition.x,
								-kPixelPosition.y,
								+kPixelPosition.z,
								g_strEffectTargetLeaving.c_str());
		}
	}
#endif
#ifdef __PERFORMANCE_CHECKER__
	{
		static FILE* fp=fopen("perf_bg_update.txt", "w");
		if (t3-t1>5)
		{
			fprintf(fp, "BG.Total %d (Time %f)\n", t3-t1, ELTimer_GetMSec()/1000.0f);
			fprintf(fp, "BG.UpdateMap %d\n", t2-t1);
			fprintf(fp, "BG.UpdateAmb %d\n", t3-t2);
			fflush(fp);
		}
	}
#endif

	// Portal Process
	CMapOutdoor& rkMap=GetMapOutdoorRef();
	if (rkMap.IsEnablePortal())
	{
		CCullingManager & rkCullingMgr = CCullingManager::Instance();
		FGetPortalID kGetPortalID(fCenterX, -fCenterY);

		Vector3d aVector3d;
		aVector3d.Set(fCenterX, -fCenterY, fCenterZ);

		Vector3d toTop;
		toTop.Set(0, 0, 25000.0f);

		rkCullingMgr.ForInRay(aVector3d, toTop, &kGetPortalID);

		std::set<int>::iterator itor = kGetPortalID.m_kSet_iPortalID.begin();
		if (!__IsSame(kGetPortalID.m_kSet_iPortalID, m_kSet_iShowingPortalID))
		{
			ClearPortal();
			std::set<int>::iterator itor=kGetPortalID.m_kSet_iPortalID.begin();
			for (; itor!=kGetPortalID.m_kSet_iPortalID.end(); ++itor)
			{
				AddShowingPortalID(*itor);
			}
			RefreshPortal();

			m_kSet_iShowingPortalID = kGetPortalID.m_kSet_iPortalID;
		}
	}

	// Target Effect Process
	{
		std::map<DWORD, DWORD>::iterator itor = m_kMap_dwTargetID_dwChrID.begin();
		for (; itor != m_kMap_dwTargetID_dwChrID.end(); ++itor)
		{
			DWORD dwTargetID = itor->first;
			DWORD dwChrID = itor->second;

			CInstanceBase * pInstance = CPythonCharacterManager::Instance().GetInstancePtr(dwChrID);

			if (!pInstance)
				continue;

			TPixelPosition kPixelPosition;
			pInstance->NEW_GetPixelPosition(&kPixelPosition);

			CreateSpecialEffect(dwTargetID,
								+kPixelPosition.x,
								-kPixelPosition.y,
								+kPixelPosition.z,
								g_strEffectName.c_str());
		}
	}

	// Reserve Target Effect
	{
		std::map<DWORD, SReserveTargetEffect>::iterator itor = m_kMap_dwID_kReserveTargetEffect.begin();
		for (; itor != m_kMap_dwID_kReserveTargetEffect.end();)
		{
			DWORD dwID = itor->first;
			SReserveTargetEffect & rReserveTargetEffect = itor->second;

			float ilx = float(rReserveTargetEffect.ilx);
			float ily = float(rReserveTargetEffect.ily);

			float fHeight = rkMap.GetHeight(ilx, ily);
			if (0.0f == fHeight)
			{
				++itor;
				continue;
			}

			CreateSpecialEffect(dwID, ilx, ily, fHeight, g_strEffectName.c_str());

			itor = m_kMap_dwID_kReserveTargetEffect.erase(itor);
		}
	}
	// shearh offline
	{
		std::map<DWORD, DWORD>::iterator itor = m_kMap_dwTargetID_dwChrID2.begin();
		for (; itor != m_kMap_dwTargetID_dwChrID2.end(); ++itor)
		{
			DWORD dwTargetID = itor->first;
			DWORD dwChrID = itor->second;

			CInstanceBase * pInstance = CPythonCharacterManager::Instance().GetInstancePtr(dwChrID);

			if (!pInstance)
				continue;

			TPixelPosition kPixelPosition;
			pInstance->NEW_GetPixelPosition(&kPixelPosition);

			CreateSpecialEffect(dwTargetID,
				+kPixelPosition.x,
				-kPixelPosition.y,
				+kPixelPosition.z,
				g_strEffectNameShop.c_str());
		}
	}
	// search offline end
}

bool CPythonBackground::__IsSame(std::set<int> & rleft, std::set<int> & rright)
{
	std::set<int>::iterator itor_l;
	std::set<int>::iterator itor_r;

	for (itor_l=rleft.begin(); itor_l!=rleft.end(); ++itor_l)
	{
		if (rright.end() == rright.find(*itor_l))
			return false;
	}

	for (itor_r=rright.begin(); itor_r!=rright.end(); ++itor_r)
	{
		if (rleft.end() == rleft.find(*itor_r))
			return false;
	}

	return true;
}

void CPythonBackground::Render()
{
	if (!IsMapReady())
		return;

	m_SnowEnvironment.Deform();

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.Render();
	if (m_bVisibleGuildArea)
		rkMap.RenderMarkedArea();
}

void CPythonBackground::RenderSnow()
{
	m_SnowEnvironment.Render();
}

#ifdef AET2_GRASS_GPU
void CPythonBackground::renderGrass()
{
	if (!IsMapReady())
		return;

	GetMapOutdoorRef().RenderGrass();
}

bool CPythonBackground::IsGrassMapAllowed() const
{
	std::string strMap = Frustum::Instance().currentMapNameSave;
	if (strMap.empty())
		strMap = m_strMapName;
	if (strMap.empty())
		return false;
	return m_kSet_strDungeonMapName.find(strMap) == m_kSet_strDungeonMapName.end();
}

// Re-arm GPU grass after Warp / LIGHT warp / cache resume / relogin.
void CPythonBackground::RenderGrassHelper()
{
	std::string strMap = Frustum::Instance().currentMapNameSave;
	if (strMap.empty() && !m_strMapName.empty())
	{
		strMap = m_strMapName;
		Frustum::Instance().currentMapNameSave = strMap;
	}
	if (!IsGrassMapAllowed())
	{
		Frustum::Instance().mapWithGrass = false;
		return;
	}
	Frustum::Instance().mapWithGrass = true;
	// Same end-state as Low→High: wipe GPU/cache then arm soft-fill. Refresh alone
	// left stale instance SRVs after logout (carpet never drew until preset toggle).
	if (IsMapReady() && Frustum::Instance().renderGrass == 1)
		GetMapOutdoorRef().ReleaseGrass();
	CMapOutdoor::RefreshGrassPlacement();
}

void CPythonBackground::SyncGrassForCurrentMap()
{
	if (!IsMapReady())
	{
		Frustum::Instance().mapWithGrass = false;
		return;
	}
	if (!IsGrassMapAllowed())
	{
		Frustum::Instance().mapWithGrass = false;
		return;
	}

	Frustum& F = Frustum::Instance();
	const bool bWasOff = !F.mapWithGrass;
	F.mapWithGrass = true;

	if (F.renderGrass != 1)
		return;

	// Soft-fill in progress — never Refresh/Release (aborts plant → empty forever).
	if (CMapOutdoor::IsGrassBuildInProgress())
		return;

	// (1) First frame after logout/mapWithGrass=false → full wipe like Low→High.
	// (2) Stuck empty: Refresh ONLY. ReleaseGrass every N ms wiped the texture
	// cache mid-bootstrap so the carpet never finished planting after relogin.
	const bool bStuckEmpty = F.grassMatrices.empty();
	if (!bWasOff && !bStuckEmpty)
		return;

	static DWORD s_dwLastStuckRearm = 0;
	const DWORD dwNow = ELTimer_GetMSec();
	if (!bWasOff && bStuckEmpty)
	{
		if (dwNow - s_dwLastStuckRearm < 2000)
			return;
		s_dwLastStuckRearm = dwNow;
		CMapOutdoor::RefreshGrassPlacement();
		return;
	}

	GetMapOutdoorRef().ReleaseGrass();
	CMapOutdoor::RefreshGrassPlacement();
}
#endif

void CPythonBackground::RenderPCBlocker()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.RenderPCBlocker();
}

void CPythonBackground::RenderCollision()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.RenderCollision();
}

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
void CPythonBackground::SkyUtilBackground()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap = GetMapOutdoorRef();
	rkMap.SkyUtil();
}
#endif

void CPythonBackground::RenderCharacterShadowToTexture()
{
#if !defined(ENABLE_DX11_SHADOW_RENDER)
	if (IsMapReady())
	{
		CMapOutdoor& rkMap = GetMapOutdoorRef();
		rkMap.SetDrawShadow(false);
		rkMap.SetDrawCharacterShadow(false);
	}
	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.SetShadowOpacity(0.0f);
		SHADERMANAGER.SetShadowTextures(nullptr, nullptr);
		SHADERMANAGER.SetShadowMidFarTextures(nullptr, nullptr);
	}
	return;
#endif
	extern bool GRAPHICS_CAPS_CAN_NOT_DRAW_SHADOW;
	if (GRAPHICS_CAPS_CAN_NOT_DRAW_SHADOW)
		return;

	if (!IsMapReady())
		return;

	DX11PASS_SCOPE(DX11PASS_SHADOW_TOTAL);

	CMapOutdoor& rkMap = GetMapOutdoorRef();
	DWORD t1 = ELTimer_GetMSec();

	// Resync from config every frame — m_eShadowLevel can go stale after warp/reload.
	m_eShadowLevel = CPythonSystem::Instance().GetShadowLevel();

	// Frustum.shadowRender==0 must kill the whole pass (was ignored → cookie still ran).
	if (Frustum::Instance().shadowRender <= 0 || m_eShadowLevel <= SHADOW_NONE)
		return;

	// Any level that casts character/object shadows (not OFF)
	if (m_eShadowLevel >= SHADOW_GROUND)
	{
		Matrix matWorld;
		SHADERMANAGER.GetMatrix(MATRIX_WORLD, &matWorld);
		CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();

		const int treeShadow = Frustum::Instance().treeShadow;
		const int shadowType = Frustum::Instance().shadowType;

		CDx11PassProfiler::Instance().SetPassRTSize(DX11PASS_SHADOW_TOTAL,
			rkMap.GetShadowMapSize(), rkMap.GetShadowMapSize());

		// Low: char/NPC = small classic blob; trees = large cookie (separate RT).
		if (shadowType < 2)
		{
			DX11PASS_SCOPE(DX11PASS_SHADOW_COOKIE);
#ifdef ENABLE_METIN_INSTANCED_FX
			CMetinInstancedRenderer::Instance().ResetShadowFrame();
			CMetinInstancedRenderer::SetShadowCascadeIndex(0);
#endif
			// Classic cookie: SOLO/GROUND = player only (cheap). SHADOW_ALL+ = everyone.
			{
				CGrannyModelInstance::ms_bShadowSkipRigid = false;
				if (rkMap.BeginRenderCharacterCookieToTexture())
				{
					// Low: player + the nearest characters (distance-sorted, capped,
					// only inside the cookie) — was the player alone.
					if (m_eShadowLevel <= SHADOW_GROUND)
						rkChrMgr.RenderShadowMainInstance();
					else
						rkChrMgr.RenderShadowAllInstances();
				}
				rkMap.EndRenderCharacterCookieToTexture();
				CGrannyModelInstance::ms_bShadowSkipRigid = false;
			}

			// treeShadow>=2 props, >=3 trees — always when enabled (not half-rate).
			if (treeShadow >= 2)
			{
				if (rkMap.BeginRenderTreeCookieToTexture())
				{
					rkMap.RenderObjectShadowsToTexture();
					if (treeShadow >= 3)
						rkMap.RenderTreeShadowsToTexture();
				}
				rkMap.EndRenderTreeCookieToTexture();
			}
		}
		else
		{
			// High and above: 4 depth cascades, same layout as the clean DX11 client.
			const int numCascades = rkMap.GetShadowCascadeCount();
			// Stones now also cast into Mid (receivers skip Far/Big where Mid covers).
			// Mid is amortized (rebuilds on feet move / wind) — a stone that spawns or
			// dies while the player stands still must refresh Mid, or its shadow
			// would linger / be missing in the Mid ring.
			{
				static DWORD s_dwStoneShadowSig = 0;
				const DWORD dwSig = rkChrMgr.GetStoneShadowSignature();
				if (dwSig != s_dwStoneShadowSig)
				{
					s_dwStoneShadowSig = dwSig;
					rkMap.InvalidateShadowCascade(1);
					rkMap.InvalidateShadowCascade(2);
					rkMap.InvalidateShadowCascade(3);
				}
			}
#ifdef ENABLE_METIN_INSTANCED_FX
			CMetinInstancedRenderer::Instance().ResetShadowFrame();
#endif
			// v134b perf_bench: shd0c / shd0p / shd1..shd3 (what came before -> shd).
			GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_SHADOW);
			for (int cascade = 0; cascade < numCascades; ++cascade)
			{
				const bool bCascadeMode = (Frustum::Instance().shadowType >= 2);

#ifdef ENABLE_METIN_INSTANCED_FX
				CMetinInstancedRenderer::SetShadowCascadeIndex(cascade);
#endif
				EDx11Pass cascadePass = DX11PASS_SHADOW_C0;
				if (cascade == 1) cascadePass = DX11PASS_SHADOW_C1;
				else if (cascade == 2) cascadePass = DX11PASS_SHADOW_C2;
				else if (cascade == 3) cascadePass = DX11PASS_SHADOW_C3;
				DX11PASS_SCOPE(cascadePass);
				{
					const WORD csz = rkMap.GetCascadeMapSize(cascade);
					CDx11PassProfiler::Instance().SetPassRTSize(cascadePass, csz, csz);
				}

				if (rkMap.BeginRenderCharacterShadowToTexture(cascade))
				{
					CGrannyModelInstance::ms_bShadowSkipRigid = false;
					// Opaque character SM — grass/leaf passes leave alpha-test sticky;
					// sash red cloth then discards from unbound t0 → ground flame.
					SHADERMANAGER.SetAlphaTest(false, 0.0f);
					SHADERMANAGER.SetAlphaTestEnabled(false);
					// Two-sided sash/hair + thin horse legs — CULL_BACK cut half the SM.
					SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);

					if (bCascadeMode)
					{
						// Local (C0) = animated chars/mobs EVERY frame.
						// Mid used to own them + amortize → frozen silhouettes while idle/walk.
						// Mid/Far keep trees/props only (still amortizable).
						// Hard lit/dark C0 rim is fixed by larger C0 ortho + soft Local fade.
						if (cascade == 0)
						{
							if (m_eShadowLevel == SHADOW_GROUND_AND_SOLO)
								rkChrMgr.RenderShadowMainInstance();
							else
								rkChrMgr.RenderShadowAllInstances();
							GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_SHD0C);
							// Near GR2 buildings into Local — Mid-only receive went
							// fully lit on approach (coarse Mid texel + huge normal bias).
							rkMap.RenderObjectShadowsToTexture(0);
						}
						else
						{
							// C1..C3 hold the full static set (stones, props, trees) so
							// receivers can read ONE env cascade per pixel (lazy select).
							rkChrMgr.RenderShadowStoneInstances();
						}
						if (cascade >= 1)
						{
							rkMap.RenderObjectShadowsToTexture(cascade);
							if (cascade == 1)
								GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_SHD1P);
							// C1 = live wind; C2/C3 = static bake read only outside C1.
							if (treeShadow >= 2)
								rkMap.RenderTreeShadowsToTexture(cascade);
						}
					}
					else
					{
						if (treeShadow >= 2 && cascade < 1)
							rkMap.RenderObjectShadowsToTexture(0);
						if (treeShadow >= 3 && cascade < 1)
							rkMap.RenderTreeShadowsToTexture(-1);
					}
				}
				rkMap.EndRenderCharacterShadowToTexture();
				if (cascade >= 0 && cascade <= 3)
					GpuFrameTimer_Mark(CGraphicBase::GetContext(), cascade == 0 ? GPU_SEG_SHD0P : (GPU_SEG_SHD1 + cascade - 1));
			}
#ifdef ENABLE_METIN_INSTANCED_FX
			CMetinInstancedRenderer::SetShadowCascadeIndex(0);
#endif
		}
		SHADERMANAGER.SetMatrix(MATRIX_WORLD, &matWorld);
	}

	DWORD t2 = ELTimer_GetMSec();

	m_dwRenderShadowTime = t2 - t1;
}


inline float Interpolate(float fStart, float fEnd, float fPercent)
{
	return fStart + (fEnd - fStart) * fPercent;
}
struct CollisionChecker
{
	bool isBlocked;
	CInstanceBase* pInstance;
	CollisionChecker(CInstanceBase* pInstance) : pInstance(pInstance), isBlocked(false) {}
	void operator () (CGraphicObjectInstance* pOpponent)
	{
		if (isBlocked)
			return;

		if (!pOpponent)
			return;

		if (pInstance->IsBlockObject(*pOpponent))
			isBlocked=true;
	}
};

struct CollisionAdjustChecker
{
	bool isBlocked;
	CInstanceBase* pInstance;
	CollisionAdjustChecker(CInstanceBase* pInstance) : pInstance(pInstance), isBlocked(false) {}
	void operator () (CGraphicObjectInstance* pOpponent)
	{
		if (!pOpponent)
			return;

		if (pInstance->AvoidObject(*pOpponent))
			isBlocked=true;
	}
};

bool CPythonBackground::CheckAdvancing(CInstanceBase * pInstance)
{
	if (!IsMapReady())
		return true;

	Vector3d center;
	float radius;
	pInstance->GetGraphicThingInstanceRef().GetBoundingSphere(center,radius);

	CCullingManager & rkCullingMgr = CCullingManager::Instance();

	CollisionAdjustChecker kCollisionAdjustChecker(pInstance);
	rkCullingMgr.ForInRange(center, radius, &kCollisionAdjustChecker);
	if (kCollisionAdjustChecker.isBlocked)
	{
		CollisionChecker kCollisionChecker(pInstance);
		rkCullingMgr.ForInRange(center, radius, &kCollisionChecker);
		if (kCollisionChecker.isBlocked)
		{
			pInstance->BlockMovement();
			return true;
		}
		else
		{
			pInstance->NEW_MoveToDestPixelPositionDirection(pInstance->NEW_GetDstPixelPositionRef());
		}
		return false;
	}
	return false;
}

void CPythonBackground::RenderSky()
{
	RenderSky(false);
}

void CPythonBackground::RenderSky(bool isReflection)
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap = GetMapOutdoorRef();
	rkMap.RenderSky(isReflection);
}

// Planar puddle reflection -> 1024 RT (TerrainBase-style screen-space sample on terrain).
void CPythonBackground::RenderPuddleReflection()
{
#if !defined(AETHERUM2_SYSTEM_GRAFIC) && !defined(AET2_WATER_REFLECTION)
	return;
#else
	DX11PASS_SCOPE(DX11PASS_PUDDLE_REFLECT);
	if (!m_pkMap)
		return;

	CMapOutdoor& rkMap = GetMapOutdoorRef();
	if (Frustum::Instance().fPuddleEnable < 0.5f)
		return;
	if (Frustum::Instance().puddleThreshold >= 1.15f && !Frustum::Instance().icyDungeonReflection)
		return;

	// Puddle mirror is heavy (sky+veg+area). Reuse last RT when camera is idle.
	{
		CCamera* camGate = CCameraManager::Instance().GetCurrentCamera();
		if (camGate && rkMap.GetPuddleReflectionSRV())
		{
			static Vector3 s_prevEye(0, 0, 0);
			static Vector3 s_prevTarget(0, 0, 0);
			static bool s_havePrev = false;
			static DWORD s_forceRefresh = 0;
			static float s_prevPuddleLevel = -1e9f;
			const Vector3 eye = camGate->GetEye();
			const Vector3 tgt = camGate->GetTarget();
			const float de = Vec3LengthSq(&(eye - s_prevEye));
			const float dt = Vec3LengthSq(&(tgt - s_prevTarget));
			++s_forceRefresh;
			const float puddleZ = Frustum::Instance().puddleLevel;
			const bool bLevelChanged = fabsf(puddleZ - s_prevPuddleLevel) > 8.0f;
			const bool bMoved = !s_havePrev || de > (2.5f * 2.5f) || dt > (2.5f * 2.5f) || bLevelChanged;
			if (!bMoved && (s_forceRefresh % 3) != 0)
				return;
			s_prevEye = eye;
			s_prevTarget = tgt;
			s_prevPuddleLevel = puddleZ;
			s_havePrev = true;
		}
	}

	rkMap.SetPuddleReflectionRenderTarget();

	CCamera* camera = CCameraManager::Instance().GetCurrentCamera();
	if (!camera)
	{
		rkMap.RestorePuddleReflectionRenderTarget();
		return;
	}

	const Vector3 cameraEye = camera->GetEye();
	const Vector3 cameraTarget = camera->GetTarget();
	const Vector3 cameraUp = camera->GetUp();

	if (!Frustum::Instance().icyDungeonReflection)
		Frustum::Instance().puddleLevel = Frustum::Instance().characterPosition.z;
	else
	{
		if (std::strcmp(Frustum::Instance().currentMapNameSave.c_str(), "metin2_map_skipia_dungeon_boss") == 0)
			Frustum::Instance().puddleLevel = 16683.0f;
		else if (std::strcmp(Frustum::Instance().currentMapNameSave.c_str(), "metin2_map_skipia_dungeon_01") == 0)
			Frustum::Instance().puddleLevel = 16471.0f;
		else if (std::strcmp(Frustum::Instance().currentMapNameSave.c_str(), "metin2_map_skipia_dungeon_02") == 0)
			Frustum::Instance().puddleLevel = 17056.0f;
		else
			Frustum::Instance().puddleLevel = Frustum::Instance().characterPosition.z;
	}

	const Vector3 reflectionEye(
		cameraEye.x, cameraEye.y, Frustum::Instance().puddleLevel * 2.0f - cameraEye.z);
	const Vector3 reflectionTarget(
		cameraTarget.x, cameraTarget.y, Frustum::Instance().puddleLevel * 2.0f - cameraTarget.z);
	// Match TerrainBase / legacy puddle: flip up.z for screen-space UV formula.
	const Vector3 reflectionUp(cameraUp.x, cameraUp.y, -cameraUp.z);

	{
		Vector3 vDir = cameraTarget - cameraEye;
		if (Vec3LengthSq(&vDir) < 0.0001f)
			vDir = camera->GetView();
		Vec3Normalize(&vDir, &vDir);
		Frustum::Instance().vLeafBillboardEye = cameraEye;
		Frustum::Instance().vLeafBillboardDir = vDir;
		Frustum::Instance().bLeafBillboardCamValid = true;
	}

	const bool bCameraWasLocked = camera->IsLock();
	camera->Unlock();
	const float fFovSave = CPythonGraphic::Instance().GetFOV();
	const float fAspectSave = CPythonGraphic::Instance().GetAspect();
	const float fNearSave = CPythonGraphic::Instance().GetNear();
	const float fFarSave = CPythonGraphic::Instance().GetFar();
	// Keep MAIN aspect (was 1:1 square → ScreenPos UV missed the mirror).
	CPythonGraphic::Instance().SetPerspective(fFovSave, fAspectSave, fNearSave, (fFarSave < 12000.0f) ? 12000.0f : fFarSave);

	camera->SetViewParams(reflectionEye, reflectionTarget, reflectionUp);
	CPythonGraphic::Instance().UpdateViewMatrix();

	Matrix matProj = CGraphicBase::GetProjectionMatrix();
	Matrix matView = camera->GetViewMatrix();
	Matrix matVP;
	MatrixMultiply(&matVP, &matView, &matProj);
	rkMap.SetPuddleReflectVP(matVP);


	Frustum::Instance().bPuddleReflectionPass = true;
	{
		STATEMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
		rkMap.SetInverseViewAndDynamicShaodwMatrices();
		RenderSky(true);
#ifdef AET2_CUSTOM_VEGETATION
		if (CVegetationManager::InstancePtr() && CVegetationManager::Instance().IsInitialized())
			CVegetationManager::Instance().Render(VEG_PASS_REFLECTION);
#endif

		rkMap.RenderArea();
		// Skip characters/effects on puddles — Area+trees give wet mirrors.
		// Never Forest_RenderBillboards here: mirrored camera makes impostors
		// draw as inverted "roots" growing up from the waterline.
		STATEMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_FRONT);
	}
	Frustum::Instance().bPuddleReflectionPass = false;
	Frustum::Instance().bLeafBillboardCamValid = false;

	rkMap.RestorePuddleReflectionRenderTarget();

	camera->SetViewParams(cameraEye, cameraTarget, cameraUp);
	STATEMANAGER.DisableClipPlane(0);

	CPythonGraphic::Instance().SetPerspective(fFovSave, fAspectSave, fNearSave, fFarSave);
	CPythonGraphic::Instance().UpdateViewMatrix();
	CPythonGraphic::Instance().BuildViewFrustum();
	if (bCameraWasLocked)
		camera->Lock();
	rkMap.UpdateSky();
	rkMap.BindMainColorTargetAndViewport();
	STATEMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_FRONT);
	rkMap.SetInverseViewAndDynamicShaodwMatrices();
#endif
}
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
// Port 1:1 Nidavelir RenderWaterReflection (DX11)
void CPythonBackground::RenderWaterReflection()
{
	DX11PASS_SCOPE(DX11PASS_WATER_REFLECT);
	if (!m_pkMap)
	{
		WaterReflectionDebugLogEvent("SKIP: no map");
		return;
	}

	CMapOutdoor& rkMap = GetMapOutdoorRef();

	// Always rebuild planar water RT each frame.
	// Old every-4th (move) / every-5th (idle) amortize froze the mirror between
	// updates → chars/trees in the reflection stuttered at ~12–20 FPS.

	rkMap.RebuildWaterSurfacePoints();

	if (!rkMap.IsWaterVisible())
	{
		WaterReflectionDebugLogEvent("SKIP: IsWaterVisible=false waterPoints=%u",
			(unsigned)Frustum::Instance().waterPoints.size());
		rkMap.ClearWaterReflectVP();
		return;
	}

	// No water pixel on screen in the last frames (occlusion query in
	// RenderWater): the mirror is never sampled — skip the whole pass.
	{
		extern bool MapOutdoorWater_WasVisibleRecently();
		if (!MapOutdoorWater_WasVisibleRecently() && rkMap.HasWaterReflectVP())
		{
			SHADERMANAGER.SetWaterSurfaceShadowZ(Frustum::Instance().waterLevel);
			return;
		}
	}

	// Mirror holds sky + terrain + buildings (characters/trees on screen come
	// from SSR in water_ps). Idle camera → every 4th frame; moving camera at
	// > 70 FPS → every 2nd frame (mirror is wave-distorted, 35+ Hz is enough).
	// Checked BEFORE binding the RT so a skipped frame keeps last frame's image.
	{
		CCamera* camGate = CCameraManager::Instance().GetCurrentCamera();
		static Vector3 s_wPrevEye(0, 0, 0);
		static Vector3 s_wPrevTgt(0, 0, 0);
		static float s_wPrevLevel = -1e9f;
		static bool s_wHave = false;
		static DWORD s_wTick = 0;
		++s_wTick;
		if (camGate)
		{
			const Vector3 eye = camGate->GetEye();
			const Vector3 tgt = camGate->GetTarget();
			const float de = Vec3LengthSq(&(eye - s_wPrevEye));
			const float dt = Vec3LengthSq(&(tgt - s_wPrevTgt));
			const float lvl = Frustum::Instance().waterLevel;
			const bool bMoved = !s_wHave || !rkMap.HasWaterReflectVP()
				|| de > (2.5f * 2.5f) || dt > (2.5f * 2.5f)
				|| fabsf(lvl - s_wPrevLevel) > 8.0f;
			static DWORD s_wLastMs = 0;
			const DWORD wNowMs = ELTimer_GetMSec();
			const DWORD wDtMs = wNowMs - s_wLastMs;
			s_wLastMs = wNowMs;
			const bool bFast = (wDtMs > 0 && wDtMs < 14);
			const bool bLevelJump = fabsf(lvl - s_wPrevLevel) > 8.0f || !rkMap.HasWaterReflectVP();
			if ((!bMoved && (s_wTick % 4) != 0) || (bMoved && bFast && !bLevelJump && (s_wTick % 2) != 0))
			{
				SHADERMANAGER.SetWaterSurfaceShadowZ(Frustum::Instance().waterLevel);
				return;
			}
			s_wPrevEye = eye;
			s_wPrevTgt = tgt;
			s_wPrevLevel = lvl;
			s_wHave = true;
		}
	}

	rkMap.SetWaterReflectionRenderTarget();
	{
		const D3D11_VIEWPORT& vp = CGraphicBase::GetViewport();
		UINT texW = 640, texH = 360;
		if (vp.Width >= 2.0f && vp.Height >= 2.0f)
		{
			const float aspect = vp.Width / vp.Height;
			if (aspect >= 1.0f) { texW = 640; texH = (UINT)(640.0f / aspect + 0.5f); }
			else { texH = 640; texW = (UINT)(640.0f * aspect + 0.5f); }
			if (texW < 360) texW = 360;
			if (texH < 360) texH = 360;
		}
		CDx11PassProfiler::Instance().SetPassRTSize(DX11PASS_WATER_REFLECT, texW, texH);
	}
	WaterReflectionDebugLogDeviceState("after SetRT");
	WaterReflectionDebugLogStep("SetRT");

	CCamera* camera = CCameraManager::Instance().GetCurrentCamera();
	if (!camera)
	{
		WaterReflectionDebugLogEvent("SKIP: no camera");
		rkMap.RestoreWaterReflectionRenderTarget();
		rkMap.ClearWaterReflectVP();
		STATEMANAGER.DisableClipPlane(0);
		return;
	}

	const Vector3 cameraEye = camera->GetEye();
	const Vector3 cameraTarget = camera->GetTarget();
	const Vector3 cameraUp = camera->GetUp();

	float closestWaterHeight = Frustum::Instance().waterLevel;
	float minDistance = 1e10f;

	const float playerX = Frustum::Instance().characterPosition.x;
	const float playerY = Frustum::Instance().characterPosition.y;
	const float playerZ = Frustum::Instance().characterPosition.z;

	for (const auto& point : Frustum::Instance().waterPoints)
	{
		float waterX, waterY, waterZ;
		std::tie(waterX, waterY, waterZ) = point;
		const float distance = sqrtf(
			(waterX - playerX) * (waterX - playerX) +
			(waterY - playerY) * (waterY - playerY) +
			(waterZ - playerZ) * (waterZ - playerZ));
		if (distance < minDistance)
		{
			minDistance = distance;
			closestWaterHeight = waterZ;
		}
	}

	if (minDistance >= 1e9f)
	{
		float zNear = 0.0f;
		// Same shore cap as terrain shadow kill — never latch a far mountain lake
		// into waterLevel (that wiped shadows/specular for the whole frame).
		if (rkMap.FindNearestWaterSurfaceZ(playerX, playerY, zNear, 2200.0f) && zNear > 1.0f)
		{
			closestWaterHeight = zNear;
			minDistance = 0.0f;
		}
		else
		{
			WaterReflectionDebugLogEvent("SKIP: no water surface Z");
			rkMap.RestoreWaterReflectionRenderTarget();
			rkMap.ClearWaterReflectVP();
			STATEMANAGER.DisableClipPlane(0);
			SHADERMANAGER.SetWaterSurfaceShadowZ(0.0f);
			return;
		}
	}

	// Far from any water: skip planar RT (near lakes keep full sky+terrain mirror).
	if (minDistance < 1e9f && minDistance > 14000.0f)
	{
		WaterReflectionDebugLogEvent("SKIP: water too far minDist=%.0f", minDistance);
		rkMap.RestoreWaterReflectionRenderTarget();
		rkMap.ClearWaterReflectVP();
		STATEMANAGER.DisableClipPlane(0);
		SHADERMANAGER.SetWaterSurfaceShadowZ(0.0f);
		return;
	}

	Frustum::Instance().waterLevel = closestWaterHeight;

	// Save GAME camera for leaf billboard tables before flipping into mirror eye.
	{
		Vector3 vDir = cameraTarget - cameraEye;
		if (Vec3LengthSq(&vDir) < 0.0001f)
			vDir = camera->GetView();
		Vec3Normalize(&vDir, &vDir);
		Frustum::Instance().vLeafBillboardEye = cameraEye;
		Frustum::Instance().vLeafBillboardDir = vDir;
		Frustum::Instance().bLeafBillboardCamValid = true;
	}

	const Vector3 reflectionEye(
		cameraEye.x, cameraEye.y, Frustum::Instance().waterLevel * 2.0f - cameraEye.z);
	const Vector3 reflectionTarget(
		cameraTarget.x, cameraTarget.y, Frustum::Instance().waterLevel * 2.0f - cameraTarget.z);
	// WaterShadowMap / Nidavelir: flip up.z so SCREEN-SPACE UV on water_ps matches mirror RT.
	// (World-up + ReflectVP was the wrong pair and looked like a broken billboard/mirror.)
	const Vector3 reflectionUp(cameraUp.x, cameraUp.y, -cameraUp.z);

	WaterReflectionDebugLogEvent(
		"RenderWaterReflection RUN gfx=%d waterPoints=%u waterLevel=%.1f reflSRV=%p minDist=%.1f "
		"cam=(%.0f,%.0f,%.0f) player=(%.0f,%.0f,%.0f)",
		Frustum::Instance().graphicsLevel, (unsigned)Frustum::Instance().waterPoints.size(),
		Frustum::Instance().waterLevel, rkMap.GetWaterReflectionSRV(), minDistance,
		cameraEye.x, cameraEye.y, cameraEye.z, playerX, playerY, playerZ);
	WaterReflectionDebugLogEvent("mirror eye=(%.0f,%.0f,%.0f) target=(%.0f,%.0f,%.0f) waterLevel=%.1f",
		reflectionEye.x, reflectionEye.y, reflectionEye.z,
		reflectionTarget.x, reflectionTarget.y, reflectionTarget.z,
		Frustum::Instance().waterLevel);

	const bool bCameraWasLocked = camera->IsLock();
	camera->Unlock();
	const float fFovSave = CPythonGraphic::Instance().GetFOV();
	const float fAspectSave = CPythonGraphic::Instance().GetAspect();
	const float fNearSave = CPythonGraphic::Instance().GetNear();
	const float fFarSave = CPythonGraphic::Instance().GetFar();
	// Keep reflections useful across the lake — not only the nearest shore patch.
	float fReflectFar = 8000.0f;
	if (fFarSave > 0.0f && fFarSave < fReflectFar)
		fReflectFar = fFarSave;
	if (fReflectFar < 5000.0f)
		fReflectFar = 5000.0f;
	CPythonGraphic::Instance().SetPerspective(fFovSave, fAspectSave, fNearSave, fReflectFar);

	camera->SetViewParams(reflectionEye, reflectionTarget, reflectionUp);
	CPythonGraphic::Instance().UpdateViewMatrix();

	// Use the LIVE game projection (ms_matProj), not STATEMANAGER D3DTS — on DX11 that
	// slot can be stale and projective water UVs then fall back to screen-space (swim).
	Matrix matProj = CGraphicBase::GetProjectionMatrix();
	Matrix matView = camera->GetViewMatrix();


	{
		Matrix matVP;
		MatrixMultiply(&matVP, &matView, &matProj);
		rkMap.SetWaterReflectVP(matVP);
	}

	WaterReflectionDebugLogMatrices("MIRROR", reflectionEye, reflectionTarget,
		matView, matProj, Frustum::Instance().waterLevel);
	WaterReflectionDebugLogDeviceState("after mirror");

	WaterReflectionDebugSetReflectionPassActive(true);
	Frustum::Instance().bWaterReflectionPass = true;
	{
		// Mirrored view flips winding — CW cull hides pier undersides / "legs up".
		// NONE drew both faces and looked like inverted roots/posts.
		STATEMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_FRONT);
		rkMap.SetInverseViewAndDynamicShaodwMatrices();
		// Clip below water — pier undersides caused "legs reflecting up".
		// Fixed world leaf cards via shadow VB; CharacterShadowPass must stay OFF
		// (ON writes depth-as-RGB → mauve blotches in the lake).
		SHADERMANAGER.SetCharacterShadowPass(false);
		SHADERMANAGER.SetReflectionClipZ(Frustum::Instance().waterLevel);
		SHADERMANAGER.CommitChanges();

		// Skybox at mirrored eye — without this, distant water shows no sky in the RT.
		rkMap.RefreshSkyReflectionCapture(cameraEye, Frustum::Instance().waterLevel);
		RenderSky(true);
		WaterReflectionDebugLogStep("Sky");
		// Terrain FIRST — cliffs occlude distant buildings (skip = ghost pagodas on lake).
		// Clip Z discards underwater patches so ground does not "slide" on the mirror.
		rkMap.RenderTerrain();
		WaterReflectionDebugLogStep("Terrain");
		SHADERMANAGER.SetReflectionClipZ(Frustum::Instance().waterLevel);
		SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE); // leaf cards are single-sided
		// Force mirror VP into CB — terrain/area may leave game matrices sticky.
		SHADERMANAGER.SetMatrix(MATRIX_VIEW, &matView);
		SHADERMANAGER.SetMatrix(MATRIX_PROJECTION, &matProj);
		{
			Vector3 eye(reflectionEye.x, reflectionEye.y, reflectionEye.z);
			SHADERMANAGER.SetCameraPosition(&eye);
		}
		SHADERMANAGER.CommitChanges();
		// Buildings/bridges/props in the mirror. Trees were ~1 ms GPU here; the
		// on-screen trees/characters are reflected by SSR in water_ps instead.
		WaterReflectionDebugLogStep("Trees");
		SHADERMANAGER.SetReflectionClipZ(Frustum::Instance().waterLevel);
		SHADERMANAGER.SetMatrix(MATRIX_VIEW, &matView);
		SHADERMANAGER.SetMatrix(MATRIX_PROJECTION, &matProj);
		SHADERMANAGER.CommitChanges();
		rkMap.RenderArea();
		WaterReflectionDebugLogStep("Area");
		SHADERMANAGER.SetReflectionClipZ(Frustum::Instance().waterLevel);

		STATEMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_FRONT);
		WaterReflectionDebugLogDeviceState("after draw");
		SHADERMANAGER.SetReflectionClipZ(0.0f);
		SHADERMANAGER.SetWaterSurfaceShadowZ(Frustum::Instance().waterLevel);
		// Sticky shadow-pass flag from tree/leaf paths kills main-scene lighting
		// when looking away from water (vRenderFlags.x shared with sky modes).
		SHADERMANAGER.SetCharacterShadowPass(false);
		SHADERMANAGER.CommitChanges();
	}
	Frustum::Instance().bWaterReflectionPass = false;
	Frustum::Instance().bLeafBillboardCamValid = false;
	WaterReflectionDebugSetReflectionPassActive(false);

	rkMap.RestoreWaterReflectionRenderTarget();
	WaterReflectionDebugLogStep("PopRT");
	WaterReflectionDebugLogDeviceState("after PopRT");
	WaterReflectionDebugDumpTextureOnce();

	camera->SetViewParams(cameraEye, cameraTarget, cameraUp);
	STATEMANAGER.DisableClipPlane(0);

	CPythonGraphic::Instance().SetPerspective(fFovSave, fAspectSave, fNearSave, fFarSave);
	CPythonGraphic::Instance().UpdateViewMatrix();
	CPythonGraphic::Instance().BuildViewFrustum();
	if (bCameraWasLocked)
		camera->Lock();

	// Re-anchor skybox to the real camera after the mirror view.
	rkMap.UpdateSky();

	// Do NOT SHADERMANAGER.End() here: it unbinds VS/PS and historically left
	// the main scene drawing with no shader / skipped SRV rebinds → black world.
	rkMap.BindMainColorTargetAndViewport();
	STATEMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_FRONT);
	rkMap.SetInverseViewAndDynamicShaodwMatrices();

	{
		float gpuW = 0.0f, gpuH = 0.0f;
		int bMainRT = 0;
		ID3D11DeviceContext* pCtx = CGraphicBase::GetActiveContext();
		if (pCtx)
		{
			ID3D11RenderTargetView* pCurRTV = NULL;
			ID3D11DepthStencilView* pCurDSV = NULL;
			pCtx->OMGetRenderTargets(1, &pCurRTV, &pCurDSV);
			UINT nVP = 1;
			D3D11_VIEWPORT gpuVp = {};
			pCtx->RSGetViewports(&nVP, &gpuVp);
			gpuW = gpuVp.Width;
			gpuH = gpuVp.Height;
			bMainRT = (pCurRTV && pCurRTV == CGraphicBase::GetRenderTargetView()) ? 1 : 0;
			if (pCurRTV)
				pCurRTV->Release();
			if (pCurDSV)
				pCurDSV->Release();
		}
		static DWORD s_dwLastRestoreLog = 0;
		const DWORD dwNow = ELTimer_GetMSec();
		if (dwNow - s_dwLastRestoreLog >= 2000)
		{
			s_dwLastRestoreLog = dwNow;
			WaterDebugNote("reflect restore gpuVP=%.0fx%.0f mainRT=%d camLock=%d waterZ=%.1f",
				gpuW, gpuH, bMainRT, bCameraWasLocked ? 1 : 0, Frustum::Instance().waterLevel);
		}
	}
}
#endif

void CPythonBackground::RenderCloud()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.RenderCloud();
}

void CPythonBackground::RenderWater()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.RenderWater();
}

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_UNDERWATER_CAMERA)
void CPythonBackground::GetUnderwaterCamera()
{
	// Nidavelir: removed — nu modifica waterLevel / camera aici
}
#endif

void CPythonBackground::RenderEffect()
{
	if (!IsMapReady())
		return;

	if (!CPythonApplication::Instance().IsActive())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.RenderEffect();
}

void CPythonBackground::RenderBeforeLensFlare()
{
	if (!IsMapReady())
		return;
#ifdef AETHERUM2_SYSTEM_GRAFIC
	// LOW: no lens flare
	if (CPythonSystem::Instance().GetRenderPreset() == 1)
		return;
#endif

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.RenderBeforeLensFlare();
}

void CPythonBackground::RenderAfterLensFlare()
{
	if (!IsMapReady())
		return;
#ifdef AETHERUM2_SYSTEM_GRAFIC
	if (CPythonSystem::Instance().GetRenderPreset() == 1)
		return;
#endif

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.RenderAfterLensFlare();
}

void CPythonBackground::ClearGuildArea()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.ClearGuildArea();
}

void CPythonBackground::RegisterGuildArea(int isx, int isy, int iex, int iey)
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.RegisterGuildArea(isx, isy, iex, iey);
}

void CPythonBackground::SetCharacterDirLight()
{
	if (!IsMapReady())
		return;

	if (!mc_pcurEnvironmentData)
		return;

	const TLight& c_rkLight = mc_pcurEnvironmentData->DirLights[ENV_DIRLIGHT_CHARACTER];
	STATEMANAGER.SetLight(0, &c_rkLight);

	// DX11 skinned PS samples CBLighting + vSunDirection. SetLight alone left sun/ambient
	// on BACKGROUND values from terrain bind — chars/mounts ignored ENV character light.
	if (SHADERMANAGER.IsInitialized() && Frustum::Instance().dynamicLight != 0
		&& mc_pcurEnvironmentData->bDirLightsEnable[ENV_DIRLIGHT_CHARACTER])
	{
		SHADERMANAGER.EnableLight(0, true);
		Vector3 sunDir = c_rkLight.Direction;
		if (sunDir.z > 0.0f)
		{
			sunDir.x = -sunDir.x;
			sunDir.y = -sunDir.y;
			sunDir.z = -sunDir.z;
		}
		float sunI = max(0.55f, (c_rkLight.Diffuse.r + c_rkLight.Diffuse.g + c_rkLight.Diffuse.b) / 3.0f);
		if (sunI > 1.25f)
			sunI = 1.25f;
		SHADERMANAGER.SetSunDirection(sunDir.x, sunDir.y, sunDir.z, sunI);
		SHADERMANAGER.SetGlobalAmbient(
			c_rkLight.Ambient.r * 0.55f,
			c_rkLight.Ambient.g * 0.55f,
			c_rkLight.Ambient.b * 0.55f,
			1.0f);
		SHADERMANAGER.CommitChanges();
	}
}

void CPythonBackground::SetBackgroundDirLight()
{
	if (!IsMapReady())
		return;
	if (!mc_pcurEnvironmentData)
		return;

	const TLight& c_rkLight = mc_pcurEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND];
	STATEMANAGER.SetLight(0, &c_rkLight);

	if (SHADERMANAGER.IsInitialized() && Frustum::Instance().dynamicLight != 0
		&& mc_pcurEnvironmentData->bDirLightsEnable[ENV_DIRLIGHT_BACKGROUND])
	{
		SHADERMANAGER.EnableLight(0, true);
		Vector3 sunDir = c_rkLight.Direction;
		if (sunDir.z > 0.0f)
		{
			sunDir.x = -sunDir.x;
			sunDir.y = -sunDir.y;
			sunDir.z = -sunDir.z;
		}
		float sunI = max(0.55f, (c_rkLight.Diffuse.r + c_rkLight.Diffuse.g + c_rkLight.Diffuse.b) / 3.0f);
		if (sunI > 1.25f)
			sunI = 1.25f;
		SHADERMANAGER.SetSunDirection(sunDir.x, sunDir.y, sunDir.z, sunI);
		SHADERMANAGER.SetGlobalAmbient(
			c_rkLight.Ambient.r * 0.55f,
			c_rkLight.Ambient.g * 0.55f,
			c_rkLight.Ambient.b * 0.55f,
			1.0f);
		SHADERMANAGER.CommitChanges();
	}
}

void CPythonBackground::GlobalPositionToLocalPosition(long& rGlobalX, long& rGlobalY)
{
	rGlobalX-=m_dwBaseX;
	rGlobalY-=m_dwBaseY;
}

void CPythonBackground::LocalPositionToGlobalPosition(long& rLocalX, long& rLocalY)
{
	rLocalX+=m_dwBaseX;
	rLocalY+=m_dwBaseY;
}

void CPythonBackground::RegisterDungeonMapName(const char * c_szMapName)
{
	m_kSet_strDungeonMapName.insert(c_szMapName);
}

CPythonBackground::TMapInfo* CPythonBackground::GlobalPositionToMapInfo(DWORD dwGlobalX, DWORD dwGlobalY)
{
	TMapInfoVector::iterator f = std::find_if(m_kVct_kMapInfo.begin(), m_kVct_kMapInfo.end(), FFindWarpMapName(dwGlobalX, dwGlobalY));
	if (f == m_kVct_kMapInfo.end())
		return NULL;

	return &(*f);
}

void CPythonBackground::Warp(DWORD dwX, DWORD dwY)
{
	STARTUP_LOG_METRICS("Warp BEGIN global=(%u,%u)", dwX, dwY);
	const DWORD tWarp = GetTickCount();
	TMapInfo* pkMapInfo = GlobalPositionToMapInfo(dwX, dwY);
	if (!pkMapInfo)
	{
		TraceError("NOT_FOUND_GLOBAL_POSITION(%d, %d)", dwX, dwY);
		STARTUP_LOG("Warp FAIL not_found_map (%u,%u)", dwX, dwY);
		return;
	}
	
#if defined(__BL_BATTLE_ROYALE__)
	if (IsBattleRoyaleMap() || pkMapInfo->m_strName == "metin2_map_battleroyale")
		PythonBattleRoyaleManager::Instance().BATTLE_ROYALE_Unknown_1();
#endif

	CPythonSystem::Instance().ApplyWindStrength();
	TMapInfo & rMapInfo = *pkMapInfo;
	assert( (dwX >= rMapInfo.m_dwBaseX) && (dwY >= rMapInfo.m_dwBaseY) );

	RefreshShadowLevel();

#ifdef AET2_UNDERWATER_CAMERA
	// Nidavelir clears before LoadMap so BuildWaterVertexBuffer can repopulate waterPoints during terrain load.
	Frustum::Instance().waterPoints.clear();
	Frustum::Instance().isUnderwater = 0.0f;
	Frustum::Instance().waterLevel = 0.0f;
	Frustum::Instance().checkUnderwaterPosition = 0.0f;
	Frustum::Instance().isPlayingUnderwaterSound = false;
	Frustum::Instance().isPlayingSurfaceSound = false;
#endif
	// Always reset reflection/puddle flags on warp — leftover clip/camera from the
	// previous map caused "in aer" / buildings-behind after teleport.
	Frustum::Instance().bPuddleReflectionPass = false;
	Frustum::Instance().puddleLevel = 0.0f;
	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.SetReflectionClipZ(0.0f);
		SHADERMANAGER.SetCharacterShadowPass(false);
		{
			const float fZero = 0.0f;
			DWORD dwZero = 0;
			memcpy(&dwZero, &fZero, sizeof(DWORD));
			SHADERMANAGER.SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, dwZero);
			SHADERMANAGER.SetPipelineState(PSTATE_DEPTHBIAS, 0);
			SHADERMANAGER.CommitRenderState();
		}
	}

	STARTUP_LOG("Warp LoadMap map=%s", rMapInfo.m_strName.c_str());
	if (!LoadMap(rMapInfo.m_strName, float(dwX - rMapInfo.m_dwBaseX), float(dwY - rMapInfo.m_dwBaseY), 0, CPythonSystem::Instance().IsSnowTerrainTexture()))
	{
		// LOAD_MAP_ERROR_HANDLING
		STARTUP_LOG("Warp LoadMap FAILED map=%s", rMapInfo.m_strName.c_str());
		PostQuitMessage(0);
		// END_OF_LOAD_MAP_ERROR_HANDLING
		return;
	}

	// LoadMap creates shadow RTs before preset size/type is reapplied — force rebuild
	// so High always gets cascades (otherwise opacity stays 0 → flat lighting).
	RefreshShadowLevel();
	CreateCharacterShadowTexture();

	CPythonSystem::Instance().ApplyRuntimeGraphicsSettings();

#ifdef ENABLE_MAP_INSTANCE_CACHE
	// Cache resume can leave puddle/aspect stuck → fisheye. Hard-reset perspective.
	{
		CPythonGraphic& rkGfx = CPythonGraphic::Instance();
		const float fAspect = rkGfx.GetAspect();
		const float fFarClip = GetFarClip();
		const float fFOV = CPythonSystem::Instance().GetFOVLevel();
		rkGfx.SetPerspective(fFOV, fAspect, 100.0f, fFarClip);
		rkGfx.UpdateViewMatrix();
		rkGfx.BuildViewFrustum();
	}
#endif

	m_dwBaseX=rMapInfo.m_dwBaseX;
	m_dwBaseY=rMapInfo.m_dwBaseY;
	// Set before grass rebuild so IsGrassMapAllowed sees the new map name.
	m_strMapName = rMapInfo.m_strName;

#ifdef AET2_GRASS_GPU
	// Same path as Options Low→High / first-view stagger (not Refresh-only).
	CPythonSystem::Instance().ForceGrassRebuildOnEnter();
#endif

	CPythonMiniMap::Instance().LoadAtlas();

	SetXMaxTree(m_iXMasTreeGrade);

	if (m_kSet_strDungeonMapName.end() != m_kSet_strDungeonMapName.find(m_strMapName))
	{
		EnableTerrainOnlyForHeight();

		CMapOutdoor& rkMap=GetMapOutdoorRef();
		rkMap.EnablePortal(TRUE);
	}

	if (!m_strMapName.compare("metin2_map_defensewave"))
	{
		SetFogEnvironment(true);
	}
	else
	{
		SetFogEnvironment(CPythonSystem::Instance().IsFogEnvironment());
	}

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	{
		float fDist = CPythonSystem::Instance().GetObjectDistance();
		if (fDist < MAP_OBJECT_DIST_MIN)
			fDist = MAP_OBJECT_DIST_MIN;
		SetViewDistanceSet(m_eViewDistanceNum, fDist);
	}
#else
	SelectViewDistanceNum(m_eViewDistanceNum);
#endif

#if defined(__BL_FOG_FIX__)
	m_bFogBaselineReady = false;
	CacheFogBaseline();
	if (CPythonSystem::Instance().IsFogEnvironment())
		ApplyFogDensityFromSlider(CPythonSystem::Instance().GetFogDistance());
#endif

	m_kSet_iShowingPortalID.clear();
	m_kMap_dwTargetID_dwChrID.clear();
	m_kMap_dwTargetID_dwChrID2.clear();
#if defined(WJ_COMBAT_ZONE)
	m_kMapCombatZone_dwTargetID_dwChrID.clear();
#endif
	m_kMap_dwID_kReserveTargetEffect.clear();
	STARTUP_LOG_METRICS("Warp END map=%s (+%ums)", m_strMapName.c_str(), GetTickCount() - tWarp);
}

void CPythonBackground::VisibleGuildArea()
{
	if (!IsMapReady())
	{
		//TraceError("[GUILD_BUILD] CPythonBackground::VisibleGuildArea - map not ready, aborting");
		return;
	}

	CMapOutdoor& rkMap=GetMapOutdoorRef();

	// Rebuild the marked rects from the minimap data so a parcel bought after the
	// initial land list (or before the main actor existed) is still highlighted.
	CInstanceBase* pMainInstance = CPythonPlayer::Instance().NEW_GetMainActorPtr();
	if (!pMainInstance)
		//TraceError("[GUILD_BUILD] CPythonBackground::VisibleGuildArea - no main actor, using previously registered areas");
	if (pMainInstance)
	{
		std::vector<RECT> kVec_kRect;
		CPythonMiniMap::Instance().GetGuildAreaRects(pMainInstance->GetGuildID(), kVec_kRect);

		rkMap.ClearGuildArea();

		std::vector<RECT>::const_iterator itor = kVec_kRect.begin();
		for (; itor != kVec_kRect.end(); ++itor)
			rkMap.RegisterGuildArea(itor->left, itor->top, itor->right, itor->bottom);

		//TraceError("[GUILD_BUILD] CPythonBackground::VisibleGuildArea - guild %u, %d parcel(s)\n",
			//pMainInstance->GetGuildID(), (int)kVec_kRect.size());
	}

	rkMap.VisibleMarkedArea();

	m_bVisibleGuildArea = TRUE;
}

void CPythonBackground::DisableGuildArea()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.DisableMarkedArea();

	m_bVisibleGuildArea = FALSE;
}

const char * CPythonBackground::GetWarpMapName()
{
	return m_strMapName.c_str();
}

void CPythonBackground::ChangeToDay()
{
	m_iDayMode = DAY_MODE_LIGHT;
}

void CPythonBackground::ChangeToNight()
{
	m_iDayMode = DAY_MODE_DARK;
}

void CPythonBackground::EnableSnowEnvironment()
{
	m_SnowEnvironment.Enable();
}

void CPythonBackground::DisableSnowEnvironment()
{
	m_SnowEnvironment.Disable();
}

// Weather levels (Senin/Burnita/Ploaie/Furtuna) — ported from Nidavelir. selectRainFrustun drives the
// SnowParticle rain intensity (0/8/16/25); the snow-environment overlay + tree wind scale with it.
void CPythonBackground::SetRainLevel(int eLevel)
{
	// Weather buttons = RAIN, not snow. Clear snow mode and force a re-create (Disable first) so the
	// particle texture is re-picked as rain.dds even if we were previously in snow mode.
	Frustum::Instance().bSnowMode = false;
	DisableSnowEnvironment();
	switch (eLevel)
	{
	case 0:	// Senin / Clear
		DisableSnowEnvironment();
		Frustum::Instance().selectRainFrustun = 0;
		Frustum::Instance().puddleThreshold = 1.5f; // dry out when weather cleared
		CAthTreeForestDX11::Instance().SetWindStrength(0.5f);
		break;
	case 1:	// Burnita / Drizzle
		EnableSnowEnvironment();
		CAthTreeForestDX11::Instance().SetWindStrength(0.6f);
		Frustum::Instance().selectRainFrustun = 8;
		if (Frustum::Instance().fPuddleEnable >= 0.5f)
			Frustum::Instance().puddleThreshold = 0.42f;
		break;
	case 2:	// Ploaie / Rain
		EnableSnowEnvironment();
		CAthTreeForestDX11::Instance().SetWindStrength(0.7f);
		Frustum::Instance().selectRainFrustun = 16;
		if (Frustum::Instance().fPuddleEnable >= 0.5f)
			Frustum::Instance().puddleThreshold = 0.22f;
		break;
	case 3:	// Furtuna / Storm
		EnableSnowEnvironment();
		CAthTreeForestDX11::Instance().SetWindStrength(0.8f);
		Frustum::Instance().selectRainFrustun = 25;
		if (Frustum::Instance().fPuddleEnable >= 0.5f)
			Frustum::Instance().puddleThreshold = 0.08f;
		break;
	}
}

#ifdef AET2_BLOOD_EFFECT
bool CPythonBackground::SetBloodLevel(int eLevel)
{
	m_eBloodLevel = eLevel;

	switch (m_eBloodLevel)
	{
	case BLOOD_off:
		Frustum::Instance().bloodLevel = 0;
		break;

	case BLOOD_on:
		Frustum::Instance().bloodLevel = 1;
		break;
	}

	return true;
}
#endif

const Vector3 c_v3TreePos = Vector3(76500.0f, -60900.0f, 20215.0f);

void CPythonBackground::SetXMaxTree(int iGrade)
{
	if (!m_pkMap)
		return;

	assert(iGrade >= 0 && iGrade <= 3);
	m_iXMasTreeGrade = iGrade;

	CMapOutdoor& rkMap=GetMapOutdoorRef();

	if ("map_n_snowm_01" != m_strMapName)
	{
		rkMap.XMasTree_Destroy();
		return;
	}

	if (0 == iGrade)
	{
		rkMap.XMasTree_Destroy();
		return;
	}

	//////////////////////////////////////////////////////////////////////

	iGrade -= 1;
	iGrade = max(iGrade, 0);
	iGrade = min(iGrade, 2);

	static std::string s_strTreeName[3] = {
		"d:/ymir work/tree/christmastree1.gr2",
		"d:/ymir work/tree/christmastree2.gr2",
		"d:/ymir work/tree/christmastree3.gr2"
	};
	static std::string s_strEffectName[3] = {
		"d:/ymir work/effect/etc/christmas_tree/tree_1s.mse",
		"d:/ymir work/effect/etc/christmas_tree/tree_2s.mse",
		"d:/ymir work/effect/etc/christmas_tree/tree_3s.mse",
	};
	rkMap.XMasTree_Set(c_v3TreePos.x, c_v3TreePos.y, c_v3TreePos.z, s_strTreeName[iGrade].c_str(), s_strEffectName[iGrade].c_str());
}

void CPythonBackground::CreateTargetEffect(DWORD dwID, DWORD dwChrVID)
{
	m_kMap_dwTargetID_dwChrID.insert(std::make_pair(dwID, dwChrVID));
}
#if defined(WJ_COMBAT_ZONE)
void CPythonBackground::CreateCombatZoneTargetsLeaving(DWORD dwID, DWORD dwChrVID)
{
	m_kMapCombatZone_dwTargetID_dwChrID.insert(std::make_pair(dwID, dwChrVID));
}

void CPythonBackground::CreateCombatZoneTargetsLeaving(DWORD dwID, long lx, long ly)
{
	if (m_kMapCombatZone_dwTargetID_dwChrID.end() != m_kMapCombatZone_dwTargetID_dwChrID.find(dwID))
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();

	DWORD dwBaseX;
	DWORD dwBaseY;
	rkMap.GetBaseXY(&dwBaseX, &dwBaseY);

	int ilx = +(lx-int(dwBaseX));
	int ily = -(ly-int(dwBaseY));

	float fHeight = rkMap.GetHeight(float(ilx), float(ily));
	CreateSpecialEffect(dwID, ilx, ily, fHeight, g_strEffectTargetLeaving.c_str());
}
#endif
void CPythonBackground::CreateTargetEffect(DWORD dwID, long lx, long ly)
{
	if (m_kMap_dwTargetID_dwChrID.end() != m_kMap_dwTargetID_dwChrID.find(dwID))
		return;
#if defined(WJ_COMBAT_ZONE)
	if (m_kMapCombatZone_dwTargetID_dwChrID.end() != m_kMapCombatZone_dwTargetID_dwChrID.find(dwID))
	{
		m_kMapCombatZone_dwTargetID_dwChrID.erase(dwID);
	}
#endif
	CMapOutdoor& rkMap=GetMapOutdoorRef();

	DWORD dwBaseX;
	DWORD dwBaseY;
	rkMap.GetBaseXY(&dwBaseX, &dwBaseY);

	int ilx = +(lx-int(dwBaseX));
	int ily = -(ly-int(dwBaseY));

	float fHeight = rkMap.GetHeight(float(ilx), float(ily));

	if (0.0f == fHeight)
	{
		SReserveTargetEffect ReserveTargetEffect;
		ReserveTargetEffect.ilx = ilx;
		ReserveTargetEffect.ily = ily;
		m_kMap_dwID_kReserveTargetEffect.insert(std::make_pair(dwID, ReserveTargetEffect));
		return;
	}

	CreateSpecialEffect(dwID, ilx, ily, fHeight, g_strEffectName.c_str());
}

void CPythonBackground::DeleteTargetEffect(DWORD dwID)
{
	if (m_kMap_dwID_kReserveTargetEffect.end() != m_kMap_dwID_kReserveTargetEffect.find(dwID))
	{
		m_kMap_dwID_kReserveTargetEffect.erase(dwID);
	}
	if (m_kMap_dwTargetID_dwChrID.end() != m_kMap_dwTargetID_dwChrID.find(dwID))
	{
		m_kMap_dwTargetID_dwChrID.erase(dwID);
	}
#if defined(WJ_COMBAT_ZONE)
	if (m_kMapCombatZone_dwTargetID_dwChrID.end() != m_kMapCombatZone_dwTargetID_dwChrID.find(dwID))
	{
		m_kMapCombatZone_dwTargetID_dwChrID.erase(dwID);
	}
#endif
	//search offline
	if (m_kMap_dwTargetID_dwChrID2.end() != m_kMap_dwTargetID_dwChrID2.find(dwID))
	{
		m_kMap_dwTargetID_dwChrID2.erase(dwID);
	}
	//search offline end
	DeleteSpecialEffect(dwID);
}

void CPythonBackground::CreateSpecialEffect(DWORD dwID, float fx, float fy, float fz, const char * c_szFileName)
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.SpecialEffect_Create(dwID, fx, fy, fz, c_szFileName);
}

void CPythonBackground::DeleteSpecialEffect(DWORD dwID)
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.SpecialEffect_Delete(dwID);
}

// search offline
void CPythonBackground::CreateTargetEffectShop(DWORD dwID, DWORD dwChrVID)
{
	m_kMap_dwTargetID_dwChrID2.insert(std::make_pair(dwID, dwChrVID));
}

void CPythonBackground::CreateTargetEffectShop(DWORD dwID, long lx, long ly)
{
	if (m_kMap_dwTargetID_dwChrID2.end() != m_kMap_dwTargetID_dwChrID2.find(dwID))
		return;

	CMapOutdoor& rkMap = GetMapOutdoorRef();

	DWORD dwBaseX;
	DWORD dwBaseY;
	rkMap.GetBaseXY(&dwBaseX, &dwBaseY);

	int ilx = +(lx - int(dwBaseX));
	int ily = -(ly - int(dwBaseY));

	float fHeight = rkMap.GetHeight(float(ilx), float(ily));

	if (0.0f == fHeight)
	{
		SReserveTargetEffect ReserveTargetEffect;
		ReserveTargetEffect.ilx = ilx;
		ReserveTargetEffect.ily = ily;
		m_kMap_dwID_kReserveTargetEffect.insert(std::make_pair(dwID, ReserveTargetEffect));
		return;
	}

	CreateSpecialEffect(dwID, ilx, ily, fHeight, g_strEffectNameShop.c_str());
}
// search offline end

#if defined(__BL_BATTLE_ROYALE__)
bool CPythonBackground::IsBattleRoyaleMap() const
{
	return m_strMapName == "metin2_map_battleroyale";
}
#endif
