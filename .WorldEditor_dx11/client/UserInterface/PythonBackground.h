// PythonBackground.h: interface for the CPythonBackground class.
//
//////////////////////////////////////////////////////////////////////

#if !defined(AFX_PYTHONBACKGROUND_H__A202CB18_9553_4CF3_8500_5D7062B55432__INCLUDED_)
#define AFX_PYTHONBACKGROUND_H__A202CB18_9553_4CF3_8500_5D7062B55432__INCLUDED_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000

#include "../gamelib/MapManager.h"
#include "../gamelib/TerrainDecal.h"
#include "../gamelib/SnowEnvironment.h"

class CInstanceBase;

class CPythonBackground : public CMapManager, public CSingleton<CPythonBackground>
{
public:
	enum
	{
		SHADOW_NONE,
		SHADOW_GROUND,
		SHADOW_GROUND_AND_SOLO,
		SHADOW_ALL,
		SHADOW_ALL_HIGH,
		SHADOW_ALL_MAX,
	};

	enum
	{
		DISTANCE0,
		DISTANCE1,
		DISTANCE2,
		DISTANCE3,
		DISTANCE4,
		NUM_DISTANCE_SET
	};

	enum
	{
		DAY_MODE_LIGHT,
		DAY_MODE_DARK,
	};

#ifdef AET2_BLOOD_EFFECT
	enum EBloodQuality
	{
		BLOOD_on,
		BLOOD_off,
	};
#endif

	typedef struct SVIEWDISTANCESET
	{
		float m_fFogStart;
		float m_fFogEnd;
		float m_fFarClip;
		Vector3 m_v3SkyBoxScale;
	} TVIEWDISTANCESET;

public:
	CPythonBackground();
	virtual ~CPythonBackground();

	void Initialize();

	void Destroy();
	void Create();

	void GlobalPositionToLocalPosition(long& rGlobalX, long& rGlobalY);
	void LocalPositionToGlobalPosition(long& rLocalX, long& rLocalY);

	void EnableTerrainOnlyForHeight();
	bool SetSplatLimit(int iSplatNum);
	bool SetVisiblePart(int ePart, bool isVisible);
	bool SetShadowLevel(int eLevel);
	void RefreshShadowLevel();
	void SelectViewDistanceNum(int eNum);
	void SetViewDistanceSet(int eNum, float fFarClip);
#if defined(__BL_FOG_FIX__)
	void ApplyFogDensityFromSlider(float fFogDist);
	void CacheFogBaseline();
	void RestoreFogBaseline();
#endif
	float GetFarClip();
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	float GetObjectDistance();
#endif
#if defined(__BL_BATTLE_ROYALE__)
	bool IsBattleRoyaleMap() const;
#endif


	DWORD GetRenderShadowTime();
	void GetDistanceSetInfo(int * peNum, float * pfStart, float * pfEnd, float * pfFarClip);

	bool GetPickingPoint(Vector3 * v3IntersectPt);
	bool GetPickingPointWithRay(const CRay & rRay, Vector3 * v3IntersectPt);
	bool GetPickingPointWithRayOnlyTerrain(const CRay & rRay, Vector3 * v3IntersectPt);
	BOOL GetLightDirection(Vector3 & rv3LightDirection);

	void Update(float fCenterX, float fCenterY, float fCenterZ);

	void CreateCharacterShadowTexture();
	void ReleaseCharacterShadowTexture();
	void Render();
	void RenderSnow();
#ifdef AET2_GRASS_GPU
	void renderGrass();
	void RenderGrassHelper();
	// Live dungeon check — do not rely on sticky Frustum::mapWithGrass alone.
	bool IsGrassMapAllowed() const;
	// Call from UpdateGame after preset sync so logout/relogin re-arms the carpet.
	void SyncGrassForCurrentMap();
#endif
	void RenderPCBlocker();
	void RenderCollision();
	void RenderCharacterShadowToTexture();
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
	void SkyUtilBackground();
#endif
	void RenderSky();
	void RenderSky(bool isReflection);
	void RenderPuddleReflection();   // planar reflection -> puddle RT (terrain wet / optional water fallback)
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
	void RenderWaterReflection();    // planar water reflection -> water RT (water_ps t5)
#endif
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_UNDERWATER_CAMERA)
	void GetUnderwaterCamera();
#endif
	void RenderCloud();
	void RenderWater();
	void RenderEffect();
	void RenderBeforeLensFlare();
	void RenderAfterLensFlare();

	bool CheckAdvancing(CInstanceBase * pInstance);

	void SetCharacterDirLight();
	void SetBackgroundDirLight();
#if defined(WJ_COMBAT_ZONE)
	void CreateCombatZoneTargetsLeaving(DWORD dwID, DWORD dwChrVID);
	void CreateCombatZoneTargetsLeaving(DWORD dwID, long lx, long ly);
#endif
	void ChangeToDay();
	void ChangeToNight();
	void EnableSnowEnvironment();
	void DisableSnowEnvironment();
	void SetRainLevel(int eLevel);   // 0=clear 1=drizzle 2=rain 3=storm (weather buttons)
#ifdef AET2_BLOOD_EFFECT
	bool SetBloodLevel(int eLevel);
#endif
	void SetXMaxTree(int iGrade);

	void ClearGuildArea();
	void RegisterGuildArea(int isx, int isy, int iex, int iey);

	void CreateTargetEffect(DWORD dwID, DWORD dwChrVID);
	void CreateTargetEffect(DWORD dwID, long lx, long ly);
	void DeleteTargetEffect(DWORD dwID);

	// seach offline
	void CreateTargetEffectShop(DWORD dwID, DWORD dwChrVID);
	void CreateTargetEffectShop(DWORD dwID, long lx, long ly);
	// search offline end

	void CreateSpecialEffect(DWORD dwID, float fx, float fy, float fz, const char * c_szFileName);
	void DeleteSpecialEffect(DWORD dwID);

	void Warp(DWORD dwX, DWORD dwY);

	void VisibleGuildArea();
	void DisableGuildArea();
	BOOL IsVisibleGuildArea() const { return m_bVisibleGuildArea; }

	void RegisterDungeonMapName(const char * c_szMapName);
	TMapInfo* GlobalPositionToMapInfo(DWORD dwGlobalX, DWORD dwGlobalY);
	const char* GetWarpMapName();

protected:
	void __CreateProperty();
	bool __IsSame(std::set<int> & rleft, std::set<int> & rright);

protected:
	std::string m_strMapName;

private:
	CSnowEnvironment m_SnowEnvironment;

	int m_iDayMode;
	int m_iXMasTreeGrade;

	int m_eShadowLevel;
#ifdef AET2_BLOOD_EFFECT
	int m_eBloodLevel;
#endif
	int m_eViewDistanceNum;

	bool ApplyShadowLevelToMap();

	BOOL m_bVisibleGuildArea;

	DWORD m_dwRenderShadowTime;

	DWORD m_dwBaseX;
	DWORD m_dwBaseY;

	TVIEWDISTANCESET m_ViewDistanceSet[NUM_DISTANCE_SET];
#if defined(__BL_FOG_FIX__)
	float m_fFogNearBase;
	float m_fFogFarBase;
	bool m_bFogBaselineReady;
#endif
#if defined(WJ_COMBAT_ZONE)
	std::map<DWORD, DWORD> m_kMapCombatZone_dwTargetID_dwChrID;
#endif
	std::set<int> m_kSet_iShowingPortalID;
	std::set<std::string> m_kSet_strDungeonMapName;
	std::map<DWORD, DWORD> m_kMap_dwTargetID_dwChrID;
	//search offline
	std::map<DWORD, DWORD> m_kMap_dwTargetID_dwChrID2;
	//search offline end

	struct SReserveTargetEffect
	{
		int ilx;
		int ily;
	};
	std::map<DWORD, SReserveTargetEffect> m_kMap_dwID_kReserveTargetEffect;

	struct FFindWarpMapName
	{
		DWORD m_dwX, m_dwY;
		FFindWarpMapName(DWORD dwX, DWORD dwY)
		{
			m_dwX = dwX;
			m_dwY = dwY;
		}
		bool operator() (TMapInfo& rMapInfo) const
		{
			if (m_dwX < rMapInfo.m_dwBaseX || m_dwX >= rMapInfo.m_dwEndX || m_dwY < rMapInfo.m_dwBaseY || m_dwY >= rMapInfo.m_dwEndY)
				return false;
			return true;
		}
	};
};

#endif // !defined(AFX_PYTHONBACKGROUND_H__A202CB18_9553_4CF3_8500_5D7062B55432__INCLUDED_)
