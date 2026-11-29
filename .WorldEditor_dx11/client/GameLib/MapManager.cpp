#include "StdAfx.h"
#include "../eterLib/ShaderManager.h"
#include "../EterPack/EterPackManager.h"
#include "../eterLib/ShaderInit.h"
#include "../SphereLib/frustum.h"

#include "MapManager.h"
#include "../eterLib/VolumetricFog.h"
#include "MapOutdoor.h"

#include "PropertyLoader.h"
#include "../eterBase/StartupClientLog.h"
#include "../eterBase/ClientPath.h"
#include "../eterLib/ResourceManager.h"
#include "../UserInterface/Locale_inc.h"
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
#include "../PerformanceLib/PerfSystem.h"
#include "../PerformanceLib/PerfResourceWorkingSet.h"
#endif

//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////

bool CMapManager::IsMapOutdoor()
{
	if (m_pkMap)
		return true;

	return false;
}

CMapOutdoor& CMapManager::GetMapOutdoorRef()
{
	assert(NULL!=m_pkMap);
	return *m_pkMap;
}

CMapManager::CMapManager() : mc_pcurEnvironmentData(NULL)
{
	m_pkMap = NULL;
	m_isSoftwareTilingEnableReserved=false;
	m_bFogEnviroment = true;
	m_bSnowTerrainTexture = false;
#if defined(__BL_FOG_FIX__)
	m_isFogModeEnabled = false;
	m_bShaderFogOverride = false;
	m_fShaderFogNear = 10000.0f;
	m_fShaderFogFar = 20000.0f;
#endif
#ifdef ENABLE_MAP_INSTANCE_CACHE
	m_bLastLoadFromCache = false;
#endif

//	Initialize();
}

CMapManager::~CMapManager()
{
	Destroy();
}

bool CMapManager::IsSoftwareTilingEnable()
{
	return CTerrainPatch::SOFTWARE_TRANSFORM_PATCH_ENABLE;
}

void CMapManager::ReserveSoftwareTilingEnable(bool isEnable)
{
	m_isSoftwareTilingEnableReserved=isEnable;
}

void CMapManager::Initialize()
{
	mc_pcurEnvironmentData = NULL;
	__LoadMapInfoVector();
#ifdef AET2_CUSTOM_VEGETATION
	if (!m_Vegetation.IsInitialized())
		m_Vegetation.Initialize();
#endif
}

void CMapManager::Create()
{
	assert(NULL==m_pkMap && "CMapManager::Create");
	if (m_pkMap)
	{
		Clear();
		return;
	}

	CTerrainPatch::SOFTWARE_TRANSFORM_PATCH_ENABLE=m_isSoftwareTilingEnableReserved;

	m_pkMap = (CMapOutdoor*)AllocMap();

	assert(NULL!=m_pkMap && "CMapManager::Create MAP is NULL");
#ifdef AET2_CUSTOM_VEGETATION
	if (!m_Vegetation.IsInitialized())
		m_Vegetation.Initialize();
#endif
}

void CMapManager::Destroy()
{
	stl_wipe_second(m_EnvironmentDataMap);

#ifdef ENABLE_MAP_INSTANCE_CACHE
	ClearMapInstanceCache();
#endif

	if (m_pkMap)
	{
		m_pkMap->Clear();
		delete m_pkMap;
		m_pkMap = NULL;
	}
#ifdef AET2_CUSTOM_VEGETATION
	m_Vegetation.Clear();
#endif
}

void CMapManager::Clear()
{
	if (m_pkMap)
		m_pkMap->Clear();
}

CMapBase * CMapManager::AllocMap()
{
	return new CMapOutdoor;
}

//////////////////////////////////////////////////////////////////////////
// Map
//////////////////////////////////////////////////////////////////////////
void CMapManager::LoadProperty()
{
	CPropertyLoader PropertyLoader;
	PropertyLoader.Create("*.*", "Property");
}

bool CMapManager::LoadMap(const std::string & c_rstrMapName, float x, float y, float z, bool /*bSnowTerrainTexture*/)
{
	STARTUP_LOG_METRICS("LoadMap BEGIN name=%s pos=(%.0f,%.0f,%.0f)", c_rstrMapName.c_str(), x, y, z);
	const DWORD t0 = GetTickCount();
#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
	char szMapListPath[MAX_PATH];
	{
		char szSafe[128];
		size_t j = 0;
		for (size_t i = 0; i < c_rstrMapName.size() && j + 1 < sizeof(szSafe); ++i)
		{
			const char c = c_rstrMapName[i];
			szSafe[j++] = (c == '/' || c == '\\' || c == ':' || c == ' ') ? '_' : c;
		}
		szSafe[j] = '\0';
		sprintf_s(szMapListPath, "%s\\%s.txt", CLIENT_MAP_CACHE_DIR, szSafe);
	}
#endif
#ifdef ENABLE_MAP_INSTANCE_CACHE
	m_bLastLoadFromCache = false;
	const bool bSnow = IsSnowTerrainTexture();

	// Cache hit: skip disk preload list — map/resources already warm in RAM.
	if (__TryRestoreCachedMap(c_rstrMapName, x, y, z, bSnow))
	{
		CMapOutdoor& rkMap = GetMapOutdoorRef();
		RegisterEnvironmentData(0, rkMap.GetEnvironmentDataName().c_str());
		SetEnvironmentData(0);
		m_bLastLoadFromCache = true;
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		if (CPerfSystem::Instance().ResourceWorkingSet())
		{
			CPerfSystem::Instance().ResourceWorkingSet()->BeginMapEpoch(c_rstrMapName.c_str());
			CPerfSystem::Instance().ResourceWorkingSet()->NoteCacheHit();
		}
#endif
		STARTUP_LOG_METRICS("LoadMap CACHE HIT name=%s (+%ums)", c_rstrMapName.c_str(), GetTickCount() - t0);
		return true;
	}

	__ParkActiveMap();
	if (!m_pkMap)
		Create();
#endif

#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
	// Cold load only — warm known resources before Outdoor.Load.
	CResourceManager::Instance().PreloadResourceListFile(
		szMapListPath, RESOURCE_PRELOAD_BUDGET_MS, RESOURCE_PRELOAD_MAX_LOADS);
	CResourceManager::Instance().BeginResourceListCapture();
#endif

	CMapOutdoor& rkMap = GetMapOutdoorRef();

	rkMap.Leave();
	rkMap.SetName(c_rstrMapName);
	Frustum::Instance().currentMapNameSave = c_rstrMapName;
	rkMap.LoadProperty();
	STARTUP_LOG("LoadMap LoadProperty (+%ums)", GetTickCount() - t0);

	int mapType = rkMap.GetType();

	if ( CMapBase::MAPTYPE_INDOOR == mapType)
	{
		TraceError("CMapManager::LoadMap() Indoor Map Load Failed");
#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
		CResourceManager::Instance().EndResourceListCaptureSave(NULL);
#endif
		return false;
	}
	else if (CMapBase::MAPTYPE_OUTDOOR == mapType)
	{
		const DWORD tLoad = GetTickCount();
		if (!rkMap.Load(x, y, z))
		{
			TraceError("CMapManager::LoadMap() Outdoor Map Load Failed");
#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
			CResourceManager::Instance().EndResourceListCaptureSave(NULL);
#endif
			return false;
		}
		STARTUP_LOG("LoadMap Outdoor.Load (+%ums)", GetTickCount() - tLoad);

		RegisterEnvironmentData(0, rkMap.GetEnvironmentDataName().c_str());
		SetEnvironmentData(0);
	}
	else
	{
		TraceError("CMapManager::LoadMap() Invalid Map Type");
#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
		CResourceManager::Instance().EndResourceListCaptureSave(NULL);
#endif
		return false;
	}

	rkMap.Enter();
#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
	CResourceManager::Instance().EndResourceListCaptureSave(szMapListPath);
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	if (CPerfSystem::Instance().ResourceWorkingSet())
	{
		CPerfSystem::Instance().ResourceWorkingSet()->BeginMapEpoch(c_rstrMapName.c_str());
		CPerfSystem::Instance().ResourceWorkingSet()->NoteCacheMiss();
		CPerfSystem::Instance().Telemetry().AddLoadMs((float)(GetTickCount() - t0));
	}
#endif
	STARTUP_LOG_METRICS("LoadMap END name=%s (+%ums)", c_rstrMapName.c_str(), GetTickCount() - t0);
	return true;
}

bool CMapManager::IsMapReady()
{
	if (!m_pkMap)
		return false;

	return m_pkMap->IsReady();
}

bool CMapManager::UnloadMap(const std::string c_strMapName)
{
	CMapOutdoor& rkMap=GetMapOutdoorRef();
	if (c_strMapName != rkMap.GetName() && "" != rkMap.GetName())
	{
		LogBoxf("%s: Unload Map Failed", c_strMapName.c_str());
		return false;
	}

	Clear();
	return true;
}

bool CMapManager::UpdateMap(float fx, float fy, float fz)
{
	if (!m_pkMap)
		return false;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.Update(fx, -fy, fz);
}

void CMapManager::UpdateAroundAmbience(float fx, float fy, float fz)
{
	if (!m_pkMap)
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.UpdateAroundAmbience(fx, -fy, fz);
}

float CMapManager::GetHeight(float fx, float fy)
{
	if (!m_pkMap)
	{
		// Normal during cross-map Warp: Destroy() clears m_pkMap before LoadMap,
		// while actors/items/effects still query height for one frame. Not a fault.
		return 0.0f;
	}
	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.GetHeight(fx, fy);
}

float CMapManager::GetTerrainHeight(float fx, float fy)
{
	if (!m_pkMap)
		return 0.0f;
	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.GetTerrainHeight(fx, fy);
}

bool CMapManager::GetWaterHeight(int iX, int iY, long * plWaterHeight)
{
	if (!m_pkMap)
		return false;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.GetWaterHeight(iX, iY, plWaterHeight);
}

//////////////////////////////////////////////////////////////////////////
// Environment
//////////////////////////////////////////////////////////////////////////
static void ScaleFogForGraphicsQuality(float& fFogNear, float& fFogFar, float& fVolDensity, float fViewDist)
{
	// Long soft fade into fog — short fog bands made terrain/trees/mobs vanish abruptly.
	if (fViewDist < 1000.0f)
		fViewDist = 25600.0f;
	if (fFogNear >= fFogFar)
		fFogNear = fFogFar * 0.55f;
	// Start mid-field so the dissolve spans most of the horizon.
	float fMinHwFogNear = fViewDist * 0.32f;
	if (fMinHwFogNear < 4500.0f)
		fMinHwFogNear = 4500.0f;
	if (fFogNear < fMinHwFogNear)
		fFogNear = fMinHwFogNear;
	// Never let fog start too late (that = pop at the far edge).
	if (fFogNear > fViewDist * 0.48f)
		fFogNear = fViewDist * 0.48f;
	if (fFogFar <= fFogNear)
		fFogFar = fFogNear + (fViewDist * 0.40f);
	// Fog must reach near the far clip so hard culls behind it are invisible.
	if (fFogFar < fViewDist * 0.96f)
		fFogFar = fViewDist * 0.96f;
	(void)fVolDensity;
}

void CMapManager::BeginEnvironment()
{
	if (!m_pkMap)
		return;

	if (!mc_pcurEnvironmentData)
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();

	// Light always on
	bool bSavedLighting = SHADERMANAGER.GetLightingEnabled();
	SHADERMANAGER.SetLightingEnabled(true);

	// Fog — same gate as DX9: env flag AND user checkbox.
	bool bSavedFog = SHADERMANAGER.GetFogEnabled();
	const bool bFogOn = (m_bFogEnviroment && mc_pcurEnvironmentData->bFogEnable) != 0;


	if (bFogOn)
	{
		DWORD dwFogColor = (DWORD)mc_pcurEnvironmentData->FogColor;

		float fFogNear = mc_pcurEnvironmentData->GetFogNearDistance();
		float fFogFar = mc_pcurEnvironmentData->GetFogFarDistance();
#if defined(__BL_FOG_FIX__)
		// UI slider/radio override — shader only; env stays baseline for HTP terrain culling.
		if (m_bShaderFogOverride)
		{
			fFogNear = m_fShaderFogNear;
			fFogFar = m_fShaderFogFar;
		}
#endif
		float fVolDensity = 1.0f;

		float fViewDist = (float)(CTerrainImpl::CELLSCALE * rkMap.GetViewRadius());
		ScaleFogForGraphicsQuality(fFogNear, fFogFar, fVolDensity, fViewDist);

		// Dial only if it is a real world distance inside the view (not a stale leftover).
		float fStartDial = SHADERMANAGER.GetVolFogStart();
		if (fStartDial >= 1000.0f && fStartDial < fViewDist * 0.55f)
			fFogNear = fStartDial;
		// Re-apply long soft ramp (do not re-widen near / shorten far — that caused hard pops).
		float fMinHwFogNear = fViewDist * 0.32f;
		if (fMinHwFogNear < 4500.0f)
			fMinHwFogNear = 4500.0f;
		if (fFogNear < fMinHwFogNear)
			fFogNear = fMinHwFogNear;
		if (fFogNear > fViewDist * 0.48f)
			fFogNear = fViewDist * 0.48f;
		if (fFogFar <= fFogNear)
			fFogFar = fFogNear + fViewDist * 0.40f;
		if (fFogFar < fViewDist * 0.96f)
			fFogFar = fViewDist * 0.96f;

		// IMPORTANT: set distances BEFORE enabling fog (avoids one frame of start=0 milk).
		SHADERMANAGER.SetVolFogStart(fFogNear);
		SHADERMANAGER.SetVolFogDensity(1.0f);
		Color fogColor(dwFogColor);
		UpdateShaderFogConstants(true, fFogNear, fFogFar, 1.0f, fogColor, true);
		SHADERMANAGER.SetFogEnabled(true);
		SHADERMANAGER.SetPerMaterialFogEnabled(true);


		{
			static DWORD s_dwLastFogDbg = 0;
			const DWORD now = GetTickCount();
			if (now - s_dwLastFogDbg > 1000)
			{
				s_dwLastFogDbg = now;
				const float envN = mc_pcurEnvironmentData->GetFogNearDistance();
				const float envF = mc_pcurEnvironmentData->GetFogFarDistance();
#if defined(__BL_FOG_FIX__)
				SHADERMANAGER.DebugLogFog(
					"MapManager.BeginEnvironment/ON",
					-1, -1.0f,
					m_bFogEnviroment ? 1 : 0,
					mc_pcurEnvironmentData->bFogEnable ? 1 : 0,
					envN, envF,
					fViewDist,
					m_bShaderFogOverride ? 1 : 0,
					m_fShaderFogNear, m_fShaderFogFar);
#else
				SHADERMANAGER.DebugLogFog(
					"MapManager.BeginEnvironment/ON",
					-1, -1.0f,
					m_bFogEnviroment ? 1 : 0,
					mc_pcurEnvironmentData->bFogEnable ? 1 : 0,
					envN, envF,
					fViewDist);
#endif
			}
		}
	}
	else
	{
		UpdateShaderFogConstants(false, 999999.0f, 1000000.0f, 0.0f, Color(1, 1, 1, 1), true);
		SHADERMANAGER.SetFogEnabled(false);

		{
			static DWORD s_dwLastFogDbgOff = 0;
			const DWORD nowOff = GetTickCount();
			if (nowOff - s_dwLastFogDbgOff > 1000)
			{
				s_dwLastFogDbgOff = nowOff;
				float fViewDistOff = (float)(CTerrainImpl::CELLSCALE * rkMap.GetViewRadius());
				SHADERMANAGER.DebugLogFog(
					"MapManager.BeginEnvironment/OFF",
					-1, -1.0f,
					m_bFogEnviroment ? 1 : 0,
					mc_pcurEnvironmentData->bFogEnable ? 1 : 0,
					mc_pcurEnvironmentData->GetFogNearDistance(),
					mc_pcurEnvironmentData->GetFogFarDistance(),
					fViewDistOff);
			}
		}
	}

	rkMap.OnBeginEnvironment();
}

#if defined(__BL_FOG_FIX__)
void CMapManager::SetFogMode(bool bEnable)
{
	m_isFogModeEnabled = bEnable;
}

bool CMapManager::GetFogMode() const
{
	return m_isFogModeEnabled;
}

void CMapManager::SetShaderFogDistances(float fNear, float fFar)
{
	m_fShaderFogNear = fNear;
	m_fShaderFogFar = fFar;
	m_bShaderFogOverride = true;
}

void CMapManager::ClearShaderFogOverride()
{
	m_bShaderFogOverride = false;
}
#endif

void CMapManager::EndEnvironment()
{
	if (!mc_pcurEnvironmentData)
		return;

	// States will be restored by next BeginEnvironment call
}

void CMapManager::SetEnvironmentData(int nEnvDataIndex)
{
	const TEnvironmentData * c_pEnvironmenData;

	if (GetEnvironmentData(nEnvDataIndex, &c_pEnvironmenData))
		SetEnvironmentDataPtr(c_pEnvironmenData);
}

void CMapManager::SetEnvironmentDataPtr(const TEnvironmentData * c_pEnvironmentData)
{
	if (!m_pkMap)
		return;

	if (!c_pEnvironmentData)
	{
		assert(!"null environment data");
		TraceError("null environment data");
		return;
	}

	CMapOutdoor& rkMap=GetMapOutdoorRef();

	mc_pcurEnvironmentData = c_pEnvironmentData;

	rkMap.SetEnvironmentDataPtr(mc_pcurEnvironmentData);
}

void CMapManager::ResetEnvironmentDataPtr(const TEnvironmentData * c_pEnvironmentData)
{
	if (!m_pkMap)
		return;

	if (!c_pEnvironmentData)
	{
		assert(!"null environment data");
		TraceError("null environment data");
		return;
	}

	CMapOutdoor& rkMap=GetMapOutdoorRef();

	mc_pcurEnvironmentData = c_pEnvironmentData;
	rkMap.ResetEnvironmentDataPtr(mc_pcurEnvironmentData);
}

void CMapManager::BlendEnvironmentData(const TEnvironmentData * c_pEnvironmentData, int iTransitionTime)
{
}

bool CMapManager::RegisterEnvironmentData(DWORD dwIndex, const char * c_szFileName)
{
	TEnvironmentData * pEnvironmentData = AllocEnvironmentData();

	if (!LoadEnvironmentData(c_szFileName, pEnvironmentData))
	{
		DeleteEnvironmentData(pEnvironmentData);
		return false;
	}

	TEnvironmentDataMap::iterator f=m_EnvironmentDataMap.find(dwIndex);
	if (m_EnvironmentDataMap.end()==f)
	{
		m_EnvironmentDataMap.insert(TEnvironmentDataMap::value_type(dwIndex, pEnvironmentData));
	}
	else
	{
		delete f->second;
		f->second=pEnvironmentData;
	}
	return true;
}

void CMapManager::GetCurrentEnvironmentData(const TEnvironmentData ** c_ppEnvironmentData)
{
	*c_ppEnvironmentData = mc_pcurEnvironmentData;
}

bool CMapManager::GetEnvironmentData(DWORD dwIndex, const TEnvironmentData ** c_ppEnvironmentData)
{
	TEnvironmentDataMap::iterator itor = m_EnvironmentDataMap.find(dwIndex);

	if (m_EnvironmentDataMap.end() == itor)
	{
		*c_ppEnvironmentData = NULL;
		return false;
	}

	*c_ppEnvironmentData = itor->second;
	return true;
}

void CMapManager::RefreshPortal()
{
	if (!IsMapReady())
		return;

	CMapOutdoor & rMap = GetMapOutdoorRef();
	for (BYTE i = 0; i < AROUND_AREA_NUM; ++i)
	{
		CArea * pArea;
		if (!rMap.GetAreaPointer(i, &pArea))
			continue;

		pArea->RefreshPortal();
	}
}

void CMapManager::ClearPortal()
{
	if (!IsMapReady())
		return;

	CMapOutdoor & rMap = GetMapOutdoorRef();
	for (BYTE i = 0; i < AROUND_AREA_NUM; ++i)
	{
		CArea * pArea;
		if (!rMap.GetAreaPointer(i, &pArea))
			continue;

		pArea->ClearPortal();
	}
}

void CMapManager::AddShowingPortalID(int iID)
{
	if (!IsMapReady())
		return;

	CMapOutdoor & rMap = GetMapOutdoorRef();
	for (BYTE i = 0; i < AROUND_AREA_NUM; ++i)
	{
		CArea * pArea;
		if (!rMap.GetAreaPointer(i, &pArea))
			continue;

		pArea->AddShowingPortalID(iID);
	}
}

TEnvironmentData * CMapManager::AllocEnvironmentData()
{
	TEnvironmentData * pEnvironmentData = new TEnvironmentData;
	Environment_Init(*pEnvironmentData);
	return pEnvironmentData;
}

void CMapManager::DeleteEnvironmentData(TEnvironmentData * pEnvironmentData)
{
	delete pEnvironmentData;
	pEnvironmentData = NULL;
}

BOOL CMapManager::LoadEnvironmentData(const char * c_szFileName, TEnvironmentData * pEnvironmentData)
{
	if (!pEnvironmentData)
		return FALSE;

	return (BOOL)Environment_Load(*pEnvironmentData, c_szFileName);
}

DWORD CMapManager::GetShadowMapColor(float fx, float fy)
{
	if (!IsMapReady())
		return 0xFFFFFFFF;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.GetShadowMapColor(fx, fy);
}

std::vector<int> & CMapManager::GetRenderedSplatNum(int * piPatch, int * piSplat, float * pfSplatRatio)
{
	if (!m_pkMap)
	{
		static std::vector<int> s_emptyVector;
		*piPatch = 0;
		*piSplat = 0;
		return s_emptyVector;
	}

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.GetRenderedSplatNum(piPatch, piSplat, pfSplatRatio);
}

CArea::TCRCWithNumberVector & CMapManager::GetRenderedGraphicThingInstanceNum(DWORD * pdwGraphicThingInstanceNum, DWORD * pdwCRCNum)
{
	if (!m_pkMap)
	{
		static CArea::TCRCWithNumberVector s_emptyVector;
		*pdwGraphicThingInstanceNum = 0;
		*pdwCRCNum = 0;
		return s_emptyVector;
	}

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.GetRenderedGraphicThingInstanceNum(pdwGraphicThingInstanceNum, pdwCRCNum);
}

bool CMapManager::GetNormal(int ix, int iy, Vector3 * pv3Normal)
{
	if (!IsMapReady())
		return false;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.GetNormal(ix, iy, pv3Normal);
}

bool CMapManager::isPhysicalCollision(const Vector3 & c_rvCheckPosition)
{
	if (!IsMapReady())
		return false;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.isAttrOn(c_rvCheckPosition.x, -c_rvCheckPosition.y, CTerrainImpl::ATTRIBUTE_BLOCK);
}

bool CMapManager::isAttrOn(float fX, float fY, BYTE byAttr)
{
	if (!IsMapReady())
		return false;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.isAttrOn(fX, fY, byAttr);
}

bool CMapManager::GetAttr(float fX, float fY, BYTE * pbyAttr)
{
	if (!IsMapReady())
		return false;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.GetAttr(fX, fY, pbyAttr);
}

bool CMapManager::isAttrOn(int iX, int iY, BYTE byAttr)
{
	if (!IsMapReady())
		return false;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.isAttrOn(iX, iY, byAttr);
}

bool CMapManager::GetAttr(int iX, int iY, BYTE * pbyAttr)
{
	if (!IsMapReady())
		return false;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.GetAttr(iX, iY, pbyAttr);
}

// 2004.10.14.myevan.TEMP_CAreaLoaderThread
/*
bool CMapManager::BGLoadingEnable()
{
	if (!IsMapReady())
		return false;
	return ((CMapOutdoor*)m_pMap)->BGLoadingEnable();
}

void CMapManager::BGLoadingEnable(bool bBGLoadingEnable)
{
	if (!IsMapReady())
		return;
	((CMapOutdoor*)m_pMap)->BGLoadingEnable(bBGLoadingEnable);
}
*/

void CMapManager::SetTerrainRenderSort(CMapOutdoor::ETerrainRenderSort eTerrainRenderSort)
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.SetTerrainRenderSort(eTerrainRenderSort);
}

void CMapManager::SetTransparentTree(bool bTransparenTree)
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.SetTransparentTree(bTransparenTree);
}

CMapOutdoor::ETerrainRenderSort CMapManager::GetTerrainRenderSort()
{
	if (!IsMapReady())
		return CMapOutdoor::DISTANCE_SORT;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.GetTerrainRenderSort();
}

void CMapManager::GetBaseXY(DWORD * pdwBaseX, DWORD * pdwBaseY)
{
	if (!IsMapReady())
	{
		*pdwBaseX = 0;
		*pdwBaseY = 0;
	}

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.GetBaseXY(pdwBaseX, pdwBaseY);
}

void CMapManager::__LoadMapInfoVector()
{
	CMappedFile kFile;
	LPCVOID pData;
	if (!CEterPackManager::Instance().Get(kFile, m_stAtlasInfoFileName.c_str(), &pData))
		if (!CEterPackManager::Instance().Get(kFile, "AtlasInfo.txt", &pData))
			return;

	CMemoryTextFileLoader textFileLoader;
	textFileLoader.Bind(kFile.Size(), pData);

	char szMapName[256];
	int x, y;
	int width, height;
	for (UINT uLineIndex=0; uLineIndex<textFileLoader.GetLineCount(); ++uLineIndex)
	{
		const std::string& c_rstLine=textFileLoader.GetLineString(uLineIndex);
		const char* p = c_rstLine.c_str();
		while (*p == ' ' || *p == '\t' || *p == '\r')
			++p;
		// Section titles in atlasinfo.txt (#Kingdoom_Maps, #Dungeons, ...).
		if (*p == '\0' || *p == '#')
			continue;

		szMapName[0] = '\0';
		if (5 != sscanf(p, "%255s %d %d %d %d",
			szMapName,
			&x, &y, &width, &height))
			continue;

		if ('\0'==szMapName[0] || szMapName[0] == '#')
			continue;

		TMapInfo kMapInfo;
		kMapInfo.m_strName = szMapName;
		kMapInfo.m_dwBaseX = x;
		kMapInfo.m_dwBaseY = y;

		kMapInfo.m_dwSizeX = width;
		kMapInfo.m_dwSizeY = height;

		kMapInfo.m_dwEndX = kMapInfo.m_dwBaseX + kMapInfo.m_dwSizeX * CTerrainImpl::TERRAIN_XSIZE;
		kMapInfo.m_dwEndY = kMapInfo.m_dwBaseY + kMapInfo.m_dwSizeY * CTerrainImpl::TERRAIN_YSIZE;

		m_kVct_kMapInfo.push_back(kMapInfo);
	}

	return;
}

void CMapManager::PreloadAllObjects(float fx, float fy)
{
	if (!m_pkMap)
		return;

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	CMapOutdoor& rkMap = GetMapOutdoorRef();
	rkMap.PreloadAllObjects(fx, fy);
#endif
}

void CMapManager::ResetPreloadAllObjectsProgress()
{
	if (!m_pkMap)
		return;
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	GetMapOutdoorRef().ResetPreloadAllObjectsProgress();
#endif
}

bool CMapManager::PreloadAllObjectsStep(float fx, float fy, DWORD dwBudgetMs)
{
	if (!m_pkMap)
		return true;
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	return GetMapOutdoorRef().PreloadAllObjectsStep(fx, fy, dwBudgetMs);
#else
	(void)fx; (void)fy; (void)dwBudgetMs;
	return true;
#endif
}

#ifdef ENABLE_MAP_INSTANCE_CACHE
void CMapManager::__EvictOldestCachedMap()
{
	if (m_vecCachedMaps.empty())
		return;

	size_t iOldest = 0;
	for (size_t i = 1; i < m_vecCachedMaps.size(); ++i)
	{
		if (m_vecCachedMaps[i].dwLastUsed < m_vecCachedMaps[iOldest].dwLastUsed)
			iOldest = i;
	}

	TCachedMapInstance& rk = m_vecCachedMaps[iOldest];
	STARTUP_LOG("MapCache EVICT name=%s", rk.strName.c_str());
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	if (CPerfSystem::Instance().ResourceWorkingSet())
	{
		std::vector<std::string> trimPaths;
		CPerfSystem::Instance().ResourceWorkingSet()->OnMapEvicted(rk.strName.c_str(), trimPaths);
		(void)trimPaths; // paths available for future ResourceManager trim
	}
#endif
	if (rk.pkMap)
	{
		rk.pkMap->Clear();
		delete rk.pkMap;
		rk.pkMap = NULL;
	}
	m_vecCachedMaps.erase(m_vecCachedMaps.begin() + (std::ptrdiff_t)iOldest);
}

void CMapManager::__ParkActiveMap()
{
	if (!m_pkMap)
		return;

	// Fresh Create() shell (not yet Load'd) — keep for Load path.
	if (!m_pkMap->IsReady() || m_pkMap->GetName().empty())
		return;

	while (m_vecCachedMaps.size() >= (size_t)MAP_INSTANCE_CACHE_MAX)
		__EvictOldestCachedMap();

	// Drop older entry for same name if present.
	for (size_t i = 0; i < m_vecCachedMaps.size(); ++i)
	{
		if (0 == stricmp(m_vecCachedMaps[i].strName.c_str(), m_pkMap->GetName().c_str()))
		{
			if (m_vecCachedMaps[i].pkMap)
			{
				m_vecCachedMaps[i].pkMap->Clear();
				delete m_vecCachedMaps[i].pkMap;
			}
			m_vecCachedMaps.erase(m_vecCachedMaps.begin() + (std::ptrdiff_t)i);
			break;
		}
	}

	TCachedMapInstance kEntry;
	kEntry.strName = m_pkMap->GetName();
	kEntry.pkMap = m_pkMap;
	kEntry.bSnowTerrainTexture = m_bSnowTerrainTexture;
	kEntry.dwLastUsed = GetTickCount();
	m_pkMap->ParkForCache();
	m_vecCachedMaps.push_back(kEntry);
	STARTUP_LOG_METRICS("MapCache PARK name=%s cached=%u", kEntry.strName.c_str(), (unsigned)m_vecCachedMaps.size());
	m_pkMap = NULL;
}

bool CMapManager::__TryRestoreCachedMap(const std::string & c_rstrMapName, float x, float y, float z, bool bSnowTerrainTexture)
{
	// Detach the restore candidate BEFORE parking the active map. With
	// MAP_INSTANCE_CACHE_MAX==1, parking would otherwise evict this entry and
	// leave a dangling reference (UAF / blocked warps after leave-and-return).
	size_t iFound = (size_t)-1;
	for (size_t i = 0; i < m_vecCachedMaps.size(); ++i)
	{
		if (0 == stricmp(m_vecCachedMaps[i].strName.c_str(), c_rstrMapName.c_str()))
		{
			iFound = i;
			break;
		}
	}
	if (iFound == (size_t)-1)
		return false;

	TCachedMapInstance kRestore = m_vecCachedMaps[iFound];
	m_vecCachedMaps.erase(m_vecCachedMaps.begin() + (std::ptrdiff_t)iFound);

	if (kRestore.bSnowTerrainTexture != bSnowTerrainTexture || !kRestore.pkMap)
	{
		STARTUP_LOG("MapCache MISS stale name=%s snow=%d/%d", c_rstrMapName.c_str(),
			kRestore.bSnowTerrainTexture ? 1 : 0, bSnowTerrainTexture ? 1 : 0);
		if (kRestore.pkMap)
		{
			kRestore.pkMap->Clear();
			delete kRestore.pkMap;
			kRestore.pkMap = NULL;
		}
		return false;
	}

	if (m_pkMap)
		__ParkActiveMap();

	m_pkMap = kRestore.pkMap;
	kRestore.pkMap = NULL;

	Frustum::Instance().currentMapNameSave = c_rstrMapName;
	m_pkMap->ResumeFromCache(x, y, z);
	STARTUP_LOG_METRICS("MapCache RESTORE name=%s", c_rstrMapName.c_str());
	return true;
}

void CMapManager::ClearMapInstanceCache()
{
	for (size_t i = 0; i < m_vecCachedMaps.size(); ++i)
	{
		if (m_vecCachedMaps[i].pkMap)
		{
			m_vecCachedMaps[i].pkMap->Clear();
			delete m_vecCachedMaps[i].pkMap;
			m_vecCachedMaps[i].pkMap = NULL;
		}
	}
	m_vecCachedMaps.clear();
	m_bLastLoadFromCache = false;
}
#endif

void CMapManager::SetFogEnvironment(const bool bFlag)
{
	m_bFogEnviroment = bFlag;
#if defined(__BL_FOG_FIX__)
	m_isFogModeEnabled = bFlag;
	if (!bFlag)
		ClearShaderFogOverride();
#endif
}

bool CMapManager::IsFogEnvironment() const
{
	return m_bFogEnviroment;
}

void CMapManager::SetSnowTerrainTexture(const bool bFlag)
{
	m_bSnowTerrainTexture = bFlag;

	if (m_pkMap)
		m_pkMap->LoadSetting(nullptr, bFlag);
}

bool CMapManager::IsSnowTerrainTexture() const
{
	return m_bSnowTerrainTexture;
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
