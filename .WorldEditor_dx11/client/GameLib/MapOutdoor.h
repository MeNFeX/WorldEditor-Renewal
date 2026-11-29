#pragma once

#include "../eterLib/SkyBox.h"
#include "../eterLib/LensFlare.h"
#include "../eterLib/ScreenFilter.h"

#include "../PRTerrainLib/TerrainType.h"
#include "../PRTerrainLib/TextureSet.h"

#include "../eterLib/GrpStateEnum.h"
#include "../eterLib/GrpMathType.h"
#include "../AthVegetation/AthTreeForestDX11.h"
#include <d3d11.h>
#include <unordered_map>

#include "MapBase.h"
#include "Area.h"
#include "AreaTerrain.h"
#include "AreaLoaderThread.h"

#include "MonsterAreaInfo.h"
#include "../EterBase/ClientDebugFiles.h"
#include "../UserInterface/Locale_inc.h"


// Master switch for the character-shadow diagnostics (shadow_debug.txt state dump
// in MapOutdoorRenderHTP.cpp + shadow_map_dump.png render-target dump in
// MapOutdoorCharacterShadow.cpp). Set AMERIA_CLIENT_DEBUG_FILES to 1 to re-enable.
#ifndef HTP_CHAR_SHADOW_DEBUG
#	define HTP_CHAR_SHADOW_DEBUG AMERIA_CLIENT_DEBUG_FILES
#endif

#define LOAD_SIZE_WIDTH				1

#define AROUND_AREA_NUM				1+(LOAD_SIZE_WIDTH*2)*(LOAD_SIZE_WIDTH*2)*2
#define MAX_PREPARE_SIZE			9
#define MAX_MAPSIZE					256		// 0 ~ 255, cellsize 200 = 64km

#define TERRAINPATCH_LODMAX		3

typedef struct SOutdoorMapCoordinate
{
	short m_sTerrainCoordX;		// Terrain ��ǥ
	short m_sTerrainCoordY;
} TOutdoorMapCoordinate;

typedef std::map<const std::string, TOutdoorMapCoordinate> TOutdoorMapCoordinateMap;

class CTerrainPatchProxy;
class CTerrainQuadtreeNode;

#ifdef AET2_GRASS_GPU
// GPU-instanced ground grass (ported from Nidavelir). One crossed-billboard blade, drawn per-instance.
struct GrassVertex
{
	Vector3 Position;
	Vector2 TexCoord;
	GrassVertex() {}
	GrassVertex(Vector3 pos, Vector2 uv) : Position(pos), TexCoord(uv) {}
};
#endif

class CMapOutdoor : public CMapBase
{
	public:
		enum
		{
			VIEW_NONE = 0,
			VIEW_PART,
			VIEW_ALL,
		};

		enum EPart
		{
			PART_TERRAIN,
			PART_OBJECT,
			PART_CLOUD,
			PART_WATER,
			PART_TREE,
			PART_SKY,
			#ifdef HIDE_OBJECTS
			PART_SHOP,
			#endif
			PART_NUM,
		};

		enum ETerrainRenderSort
		{
			DISTANCE_SORT,
			TEXTURE_SORT,
		};

	public:
		CMapOutdoor();
		virtual ~CMapOutdoor();

		virtual void	OnBeginEnvironment();

#ifdef ENABLE_MAP_INSTANCE_CACHE
		void			ParkForCache();
		void			ResumeFromCache(float x, float y, float z);
		static int		GetAliveInstanceCount() { return ms_iAliveInstanceCount; }
#endif

	protected:
		bool			Initialize();
		void			InitializeFog();

		virtual bool	Destroy();
		virtual void	OnSetEnvironmentDataPtr();
		virtual void	OnResetEnvironmentDataPtr();

		virtual void	OnRender();

		virtual void	OnPreAssignTerrainPtr() {};

#ifdef ENABLE_MAP_INSTANCE_CACHE
		static int		ms_iAliveInstanceCount;
#endif

	public:
		void			SetInverseViewAndDynamicShaodwMatrices();
		Vector3			GetStableEnvironmentSunDirection() const;
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
		void			UpdateDynamicSunPosition();
		void			SkyUtil();
		void			UpdateLightShadowMatrices(const Vector3& v3Target);
		void			SnapShadowSpaceMatrix(Matrix& mat, float spaceSize);
		void			SetupObjectsShadowMapShaders();
		void			SetupClassicObjectsDrawShaders();
		void			BindObjectsShadowMapDrawShaders(bool bRequireDepthPipelineReady);
#if defined(__BL_FOG_FIX__)
		void			RefreshOutdoorFogForSpeedTree();
#endif
		bool			SetupTreeShadowMapShaders();
		void			RenderAreaShadow();
		bool			BeginRenderCharacterShadowToTexture3();
		void			EndRenderCharacterShadowToTexture3();
		bool			BeginRenderCharacterShadowToTexture4();
		void			EndRenderCharacterShadowToTexture4();
		void			UpdateGlowLightingReflection();
		void			CreateGlowLightingResources();
		void			DestroyGlowLightingResources();
		void			ClearGlowObjectLights();
		void			BindDynamicLightShaders();
		void			UpdateDynamicLightWorldMatrix();
		void			UnbindDynamicLightShaders();
		void			CreateShadowmapShaders();
		void			ReleaseShadowmapShaders();
		const Vector3& GetCurrentSunDirection() const { return m_current_v3SunPosition; }
		void RebindDepthCastShaders() {}
		const Matrix& GetMatLightViewProj() const { return m_MatLightViewProj; }
		const Matrix& GetMatDepthShadowViewProj() const { return m_matDepthShadowViewProj; }
		const Matrix& GetMatLightView() const { return *reinterpret_cast<const Matrix*>(&m_matLightView); }
		const Matrix& GetMatCharShadowForTerrain() const { return m_matCharShadowForTerrain; }
		const Matrix& GetMatLightViewProj2() const { return m_MatLightViewProj2; }
		ID3D11ShaderResourceView* GetDepthShadowMapTexture() const { return m_lpCharacterShadowMapTexture; }
		ID3D11ShaderResourceView* GetDepthShadowMapTexture4() const { return nullptr; }
		ID3D11ShaderResourceView* GetCharacterShadowCookieTexture() const { return m_lpCharacterShadowMapTexture; }
		const Vector3& GetCurrentSunPosition() const { return m_current_v3SunPosition; }
		bool AreDepthShadowMatricesReady() const { return m_bDepthShadowMatricesReady; }
		bool IsDepthShadowPassActive() const { return m_bDepthShadowPassActive; }
		bool IsDrawShadow() const { return m_bDrawShadow; }
		bool IsDrawChrShadow() const { return m_bDrawChrShadow; }
		bool IsCharShadowMatrixReady() const { return m_bCharShadowMatrixReady; }
		DWORD GetShadowFrameIndex() const { return m_dwShadowFrameIndex; }
		ID3D11ShaderResourceView* GetCharacterShadowMapTexture() const { return m_lpCharacterShadowMapTexture; }
		const Vector3& GetDebugPlayerPos() const { return m_v3Player; }
		void DepthShadowDebugResetLog() const;
		void DepthShadowDebugAppendf(const char* fmt, ...) const;
		void DepthShadowDebugSetTerrainStats(int iCookiePatches, int iDepthPatches, int iCharPatches, float fNearestPatchDist) const;
		void DepthShadowDebugSetObjectStats(int iOpaqueCount, int bObjectsShadowShader, int bDiamasShader) const;
		void DepthShadowDebugNotifyCookiePass(bool bOk) const;
		void DepthShadowDebugNotifyDepthPass(int iPassIndex, bool bOk) const;
		void DepthShadowDebugLogEvent(const char* fmt, ...) const;
		void DepthShadowDebugLogPipelineSnapshot() const;
		void DepthShadowDebugDumpTextures() const;
		void DepthShadowDebugTerrainFrameReset() const;
		void DepthShadowDebugTerrainPatchBegin() const;
		void DepthShadowDebugTerrainSkip(const char* szReason) const;
		void DepthShadowDebugTerrainDraw() const;
		void DepthShadowDebugTerrainFrameEnd(int iPatchQueue, int iPatchesDrawn, int iSplats) const;
		void EnsureTerrainHardwareVertexBuffers();
#endif
		void DepthShadowDebugValidateTerrainFx();
		WORD GetShadowMapSize() const { return m_wShadowMapSize; }
#if defined(AMERIA_DETAIL_SCENE_LOG) && AMERIA_DETAIL_SCENE_LOG
		unsigned GetPuddleRTWidth() const { return m_uPuddleRTWidth; }
		unsigned GetPuddleRTHeight() const { return m_uPuddleRTHeight; }
		int GetWaterReflectionTexWidth() const
		{
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
			return m_iWaterReflectionTexWidth;
#else
			return 0;
#endif
		}
		int GetWaterReflectionTexHeight() const
		{
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
			return m_iWaterReflectionTexHeight;
#else
			return 0;
#endif
		}
#endif
		WORD GetCascadeMapSize(int cascadeIndex) const
		{
			if (cascadeIndex < 0 || cascadeIndex >= CSM_NUM_CASCADES)
				return 0;
			// Do NOT fall back to m_wShadowMapSize — unused C3 was logged as 2048
			// and anything reading this for budgets looked like a 2048 far cascade.
			return m_wCascadeMapSize[cascadeIndex];
		}
		float GetCascadeBaseSize(int cascadeIndex) const
		{
			if (cascadeIndex < 0 || cascadeIndex >= CSM_NUM_CASCADES)
				return 0.0f;
			return m_fCascadeSize[cascadeIndex];
		}
		// Force a rebuild of one CSM cascade next frame (amortized cascades).
		void InvalidateShadowCascade(int cascadeIndex)
		{
			if (cascadeIndex >= 0 && cascadeIndex < CSM_NUM_CASCADES)
				m_bShadowCascadeValid[cascadeIndex] = false;
		}
		bool IsShadowCascadeValid(int cascadeIndex) const
		{
			if (cascadeIndex < 0 || cascadeIndex >= CSM_NUM_CASCADES)
				return false;
			return m_bShadowCascadeValid[cascadeIndex];
		}
		const Vector3& GetShadowSunDir() const { return m_v3ShadowSunDir; }
		const Vector3& GetShadowCascadeCenter(int cascadeIndex) const
		{
			static Vector3 s_zero(0.0f, 0.0f, 0.0f);
			if (cascadeIndex < 0 || cascadeIndex >= CSM_NUM_CASCADES)
				return s_zero;
			return m_v3ShadowCascadeCenter[cascadeIndex];
		}
		virtual bool	Load(float x, float y, float z, bool bSnowTerrainTexture = false);
		virtual float	GetHeight(float x, float y);
		virtual float	GetHeightForPosition(float x, float y, float fCurrentZ);
		virtual float	GetCacheHeight(float x, float y);

		virtual bool	Update(float fX, float fY, float fZ);
		virtual void	UpdateAroundAmbience(float fX, float fY, float fZ);

	public:
		void			Clear();

		void			SetVisiblePart(int ePart, bool isVisible);
		void			SetSplatLimit(int iSplatNum);
		std::vector<int> &	GetRenderedSplatNum(int * piPatch, int * piSplat, float * pfSplatRatio);
		CArea::TCRCWithNumberVector & GetRenderedGraphicThingInstanceNum(DWORD * pdwGraphicThingInstanceNum, DWORD * pdwCRCNum);

		bool			LoadSetting(const char* c_szFileName, bool bSnowTerrainTexture);

        void ApplyLight(DWORD dwVersion
, const TLight& c_rkLight
        );

		void			SetEnvironmentScreenFilter();
		void			SetEnvironmentSkyBox();
		void			SetEnvironmentLensFlare();

		void			CreateCharacterShadowTexture();
		void			ReleaseCharacterShadowTexture();
		void			EnsureDepthShadowFallbackTexture();
		void			SetShadowTextureSize(WORD size);
		void			SetShadowCascadeCount(int n);
		int				GetShadowCascadeCount() const
		{
			return (m_iShadowCascadeCount > 0) ? m_iShadowCascadeCount : CSM_NUM_CASCADES;
		}
		bool			HasCascadeShadowSrv0() const { return m_lpShadowMapSRV[0] != nullptr; }
		bool			HasClassicCookieShadow() const { return m_lpCharacterShadowMapTexture != nullptr; }

		void			InvalidateShadowSun();
		void			InvalidateTreeCookie();
		// Graphic-space character feet for CSM/cookie center (NOT camera from UpdateMap).
		bool			GetShadowAnchorGfx(Vector3& outGfx) const;
		bool			CreateShadowMap(WORD size, ID3D11Texture2D** ppTexture, ID3D11ShaderResourceView** ppSRV,
								ID3D11RenderTargetView** ppRTV, ID3D11DepthStencilView** ppDSV);
		bool			BeginRenderCharacterShadowToTexture(int cascadeIndex = 0);
		bool			BeginRenderCharacterCookieToTexture();
		void			EndRenderCharacterCookieToTexture();
		bool			BeginRenderTreeCookieToTexture();
		void			EndRenderTreeCookieToTexture();
		void			BindDx11CascadeShadows();
		void			RenderObjectShadowsToTexture(int cascadeIndex = 0);
		void			RenderTreeShadowsToTexture(int cascadeIndex = -1);
		void			EndRenderCharacterShadowToTexture();
		void			RenderWater();
		void			RenderWaterFixedFunction();
		void			RenderMarkedArea();
		void			RecurseRenderAttr(CTerrainQuadtreeNode *Node, bool bCullEnable=TRUE);
		void			DrawPatchAttr(long patchnum);
		void			ClearGuildArea();
		void			RegisterGuildArea(int isx, int isy, int iex, int iey);

		void			VisibleMarkedArea();
		void			DisableMarkedArea();
	protected:
		DWORD			m_dwMarkedPatchDrawCount;
	public:

		void			UpdateSky();
		void			RenderCollision();
		void			RenderSky(bool isReflection = false);
		void			RefreshSkyReflectionCapture(const Vector3& v3MainEye, float fPlaneZ)
		{
			m_SkyBox.PrepareReflectionCapture(v3MainEye, fPlaneZ);
		}
		void			RenderCloud();
		void			RenderBeforeLensFlare();
		void			RenderAfterLensFlare();
		void			RenderScreenFiltering();
		void			RenderCelestialBody();
		void			SetGodRaysEnabled(bool bEnabled) { m_bGodRaysEnabled = bEnabled; }
		bool			IsGodRaysEnabled() const { return m_bGodRaysEnabled; }
		void			SetGodRaysIntensity(float fIntensity) { m_fGodRaysIntensity = fIntensity; }
		void			SetGodRaysParams(float fDensity, float fDecay, float fExposure);
		void			RenderGodRays();
		bool			m_bGodRaysEnabled;
		float			m_fGodRaysDensity;
		float			m_fGodRaysDecay;
		float			m_fGodRaysExposure;
		float			m_fGodRaysIntensity;
		void			UpdatePuddleReflection();   // PuddleHelper: advance puddleThreshold/snowThreshold per frame
		void			SetPuddleReflectionRenderTarget();      // push RT -> puddle reflection texture + depth
		void			RestorePuddleReflectionRenderTarget();  // pop RT back to the saved backbuffer/depth
		ID3D11ShaderResourceView* GetPuddleReflectionSRV() const { return m_pPuddleSRV; }
		void			SetPuddleReflectVP(const Matrix& matVP) { m_matPuddleReflectVP = matVP; m_bHasPuddleReflectVP = true; }
		void			ClearPuddleReflectVP() { m_bHasPuddleReflectVP = false; }
		bool			HasPuddleReflectVP() const { return m_bHasPuddleReflectVP; }
		const Matrix&	GetPuddleReflectVP() const { return m_matPuddleReflectVP; }
		void			BindMainColorTargetAndViewport();
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
		void			SetWaterReflectionRenderTarget();
		void			RestoreWaterReflectionRenderTarget();
		bool			IsWaterVisible();
		bool			HasActiveWaterPatches();
		// fMaxXYDist: ignore lakes farther than this (wide FOV loads far patches;
		// a high distant water Z used to wipe ALL terrain shadows/specular).
		bool			FindNearestWaterSurfaceZ(float fRefX, float fRefY, float& outSurfaceZ, float fMaxXYDist = 2500.0f);
		void			RebuildWaterSurfacePoints();
		ID3D11ShaderResourceView* GetWaterReflectionSRV() const { return m_pWaterReflSRV; }
		ID3D11ShaderResourceView* GetWaterReflectionDepthSurfaceForDebug() const { return nullptr; }
		void			SetWaterReflectVP(const Matrix& matVP) { m_matWaterReflectVP = matVP; m_bHasWaterReflectVP = true; }
		void			ClearWaterReflectVP() { m_bHasWaterReflectVP = false; }
		bool			HasWaterReflectVP() const { return m_bHasWaterReflectVP; }
		const Matrix&	GetWaterReflectVP() const { return m_matWaterReflectVP; }
#endif

		void			SetWireframe(bool bWireFrame);
		bool			IsWireframe();

		bool			GetPickingPointWithRay(const CRay & rRay, Vector3 * v3IntersectPt);
		bool			GetPickingPointWithRayOnlyTerrain(const CRay & rRay, Vector3 * v3IntersectPt);
		bool			GetPickingPoint(Vector3 * v3IntersectPt);
		void			GetTerrainCount(short * psTerrainCountX, short * psTerrainCountY)
		{
			*psTerrainCountX = m_sTerrainCountX;
			*psTerrainCountY = m_sTerrainCountY;
		}

		bool			SetTerrainCount(short sTerrainCountX, short sTerrainCountY);

		// Shadow
		void			SetDrawShadow(bool bDrawShadow);
		void			SetDrawCharacterShadow(bool bDrawChrShadow);

		DWORD			GetShadowMapColor(float fx, float fy);

	protected:
		bool			__PickTerrainHeight(float& fPos, const Vector3& v3Start, const Vector3& v3End, float fStep, float fRayRange, float fLimitRange, Vector3* pv3Pick);

#ifndef ENABLE_MAP_PERFORMANCE
#ifdef AET2_FIX_MEMORY_SPEEDTREE
		virtual void __ClearGarbage();
		virtual void __UpdateGarbage(DWORD dwEraseInterval = 0);
#else
		virtual void	__ClearGarvage();
		virtual void	__UpdateGarvage();
#endif
#endif

#ifdef ENABLE_MAP_PERFORMANCE
		virtual bool	LoadTerrain(WORD wTerrainCoordX, WORD wTerrainCoordY);
		virtual bool	LoadArea(WORD wAreaCoordX, WORD wAreaCoordY);
#else
		virtual bool	LoadTerrain(WORD wTerrainCoordX, WORD wTerrainCoordY, WORD wCellCoordX, WORD wCellCoordY);
		virtual bool	LoadArea(WORD wAreaCoordX, WORD wAreaCoordY, WORD wCellCoordX, WORD wCellCoordY);
		virtual void	UpdateAreaList(long lCenterX, long lCenterY);
#endif
		bool			isTerrainLoaded(WORD wX, WORD wY);
		bool			isAreaLoaded(WORD wX, WORD wY);

		void			AssignTerrainPtr();				// ���� ��ǥ���� ����(ex. 3x3)�� �ִ� �͵��� �����͸� �����Ѵ�. (������Ʈ �� �ҷ���)

		void			SaveAlphaFogOperation();
		void			RestoreAlphaFogOperation();

		//////////////////////////////////////////////////////////////////////////
		// New
		//////////////////////////////////////////////////////////////////////////
		// �������� �ʵ��� ��´�.
		void			GetHeightMap(const BYTE & c_rucTerrainNum, WORD ** pwHeightMap);
		void			GetNormalMap(const BYTE & c_rucTerrainNum, char ** pucNormalMap);

		// Water
		void			GetWaterMap(const BYTE & c_rucTerrainNum, BYTE ** pucWaterMap);
		void			GetWaterHeight(BYTE byTerrainNum, BYTE byWaterNum, long * plWaterHeight);


	//////////////////////////////////////////////////////////////////////////
	// Terrain
	//////////////////////////////////////////////////////////////////////////
	protected:
		// ������
		CTerrain *					m_pTerrain[AROUND_AREA_NUM];	// Terrain
		CTerrainPatchProxy *		m_pTerrainPatchProxyList;			// CTerrain�� ������ �Ҷ� ������ �������ϴ� ������ ��ġ��... Seamless Map �� ���� CTerrain���κ��� ����...

		long						m_lViewRadius;				// �þ� �Ÿ�.. ��������..
		float						m_fHeightScale;				// ���� ������... 1.0�϶� 0~655.35���ͱ��� ǥ�� ����.

		short						m_sTerrainCountX, m_sTerrainCountY;		// seamless map �ȿ� ���� Terrain����

		TOutdoorMapCoordinate		m_CurCoordinate;		// ������ ��ǥ

		long						m_lCurCoordStartX, m_lCurCoordStartY;
		TOutdoorMapCoordinate		m_PrevCoordinate;		// ������ ��ǥ
		TOutdoorMapCoordinateMap	m_EntryPointMap;

		WORD						m_wPatchCount;

		//////////////////////////////////////////////////////////////////////////
		// Index Buffer
#ifdef	WORLD_EDITOR
		WORD *						m_pwIndices;		/* temp Index buffer */

		CGraphicIndexBuffer			m_IndexBuffer;
		WORD						m_wNumIndices;
#else
		WORD *						m_pwaIndices[TERRAINPATCH_LODMAX];

		CGraphicIndexBuffer			m_IndexBuffer[TERRAINPATCH_LODMAX];
		WORD						m_wNumIndices[TERRAINPATCH_LODMAX];
#endif
		// LOD0 is a strip converted to a list. LOD1/2 are already lists.
		// Used to draw several patches that share a texture in one call.
		std::vector<WORD>			m_terrainBatchTris[TERRAINPATCH_LODMAX];
		virtual void	DestroyTerrain();

		void			CreateTerrainPatchProxyList();
		void			DestroyTerrainPatchProxyList();

		void			UpdateTerrain(float fX, float fY);

		void			ConvertTerrainToTnL(long lx, long ly);

		void			AssignPatch(long lPatchNum, long lx0, long ly0, long lx1, long ly1);

		//////////////////////////////////////////////////////////////////////////
		// Index Buffer
		void			ADDLvl1TL(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount, const BYTE & c_rucNumLineWarp);
		void			ADDLvl1T(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount,  const BYTE & c_rucNumLineWarp);
		void			ADDLvl1TR(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount, const BYTE & c_rucNumLineWarp);
		void			ADDLvl1L(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount, const BYTE & c_rucNumLineWarp);
		void			ADDLvl1R(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount, const BYTE & c_rucNumLineWarp);
		void			ADDLvl1BL(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount, const BYTE & c_rucNumLineWarp);
		void			ADDLvl1B(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount, const BYTE & c_rucNumLineWarp);
		void			ADDLvl1BR(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount, const BYTE & c_rucNumLineWarp);
		void			ADDLvl1M(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount, const BYTE & c_rucNumLineWarp);
		void			ADDLvl2TL(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount, const BYTE & c_rucNumLineWarp);
		void			ADDLvl2T(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount, const BYTE & c_rucNumLineWarp);
		void			ADDLvl2TR(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount, const BYTE & c_rucNumLineWarp);
		void			ADDLvl2L(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount, const BYTE & c_rucNumLineWarp);
		void			ADDLvl2R(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount, const BYTE & c_rucNumLineWarp);
		void			ADDLvl2BL(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount, const BYTE & c_rucNumLineWarp);
		void			ADDLvl2B(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount, const BYTE & c_rucNumLineWarp);
		void			ADDLvl2BR(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount, const BYTE & c_rucNumLineWarp);
		void			ADDLvl2M(WORD * pIndices, WORD & rwCount, const WORD & c_rwCurCount, const BYTE & c_rucNumLineWarp);

	public:
		BOOL			GetTerrainPointer(BYTE c_ucTerrainNum, CTerrain ** ppTerrain);
		float			GetTerrainHeight(float fx, float fy);
		bool			GetWaterHeight(int iX, int iY, long * plWaterHeight);
		bool			GetNormal(int ix, int iy, Vector3 * pv3Normal);

		void			RenderTerrain();
		void			RefreshTextureQualityBindings();

		const long		GetViewRadius()			{ return m_lViewRadius;		}
		const float		GetHeightScale()		{ return m_fHeightScale;	}

		const TOutdoorMapCoordinate & GetEntryPoint(const std::string & c_rstrEntryPointName) const;
		void SetEntryPoint(const std::string & c_rstrEntryPointName, const TOutdoorMapCoordinate & c_rOutdoorMapCoordinate);
		const TOutdoorMapCoordinate & GetCurCoordinate() { return m_CurCoordinate; }
		const TOutdoorMapCoordinate & GetPrevCoordinate() { return m_PrevCoordinate; }

	//////////////////////////////////////////////////////////////////////////
	// Area
	//////////////////////////////////////////////////////////////////////////
	protected:
		CArea *			m_pArea[AROUND_AREA_NUM];		// Data
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
		int				m_iPreloadAreaIndex;
		DWORD			m_dwPreloadObjectIndex;
		bool			m_bPreloadObjectsActive;
#endif

		virtual void	DestroyArea();

		void			__UpdateArea(Vector3& v3Player);
#ifdef WORLD_EDITOR
		void			__NEW_WorldEditor_UpdateArea();
#endif
		void			__Game_UpdateArea(Vector3& v3Player);

		void			__BuildDynamicSphereInstanceVector();

		void			__CollectShadowReceiver(Vector3& v3Target, Vector3& v3Light);
		void			__CollectCollisionPCBlocker(Vector3& v3Eye, Vector3& v3Target, float fDistance);
		void			__CollectCollisionShadowReceiver(Vector3& v3Target, Vector3& v3Light);
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
		void			__UpdateAroundAreaList(Vector3& v3Player);
#else
		void			__UpdateAroundAreaList();
#endif
		bool			__IsInShadowReceiverList(CGraphicObjectInstance* pkObjInstTest);
		bool			__IsInPCBlockerList(CGraphicObjectInstance* pkObjInstTest);

		void			ConvertToMapCoords(float fx, float fy, int *iCellX, int *iCellY, BYTE * pucSubCellX, BYTE * pucSubCellY, WORD * pwTerrainNumX, WORD * pwTerrainNumY);

	public:
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
		void			PreloadAllObjects(float fX, float fY);  // Preload all map objects without throttle
		// Multi-frame: returns true when all around areas are done. Call Reset before a new session.
		void			ResetPreloadAllObjectsProgress();
		bool			PreloadAllObjectsStep(float fX, float fY, DWORD dwBudgetMs);
#endif
		BOOL			GetAreaPointer(const BYTE c_ucAreaNum, CArea ** ppArea);
		void			RenderArea(bool bRenderAmbience = true);
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
		bool			UseDepthShadowPipeline() const;
#endif
		void			RenderBlendArea();
		void			RenderDungeon();
		void			RenderEffect();
		void			RenderPCBlocker();
		void			RenderTree();

	public:
		//////////////////////////////////////////////////////////////////////////
		// For Grass
		//////////////////////////////////////////////////////////////////////////
		float		GetHeight(float* pPos);
		bool		GetBrushColor(float fX, float fY, float* pLowColor, float* pHighColor);
#ifdef AET2_GRASS_GPU
		void				RenderGrass();
		void				ReleaseGrass();
		bool				GetTerrainTextureNameAt(float fX, float fY, std::string& strOut);
		static bool			IsGrassMapConfigured(const std::string& strMapName);
		static void			RefreshGrassPlacement();
		// True while soft-fill is planting — ApplyGrassSettings must not Refresh (abort).
		static bool			IsGrassBuildInProgress();
#endif
		bool		isAttrOn(float fX, float fY, BYTE byAttr);
		bool		GetAttr(float fX, float fY, BYTE * pbyAttr);
		bool		isAttrOn(int iX, int iY, BYTE byAttr);
		bool		GetAttr(int iX, int iY, BYTE * pbyAttr);

		// Full-map walkability for pathfinding (uses all loaded terrains + optional AreaData objects)
		// Grid cell = HALF_CELLSCALE (100). 0 = blocked, 1 = walkable.
		bool		BuildPathFindingWalkGrid(std::vector<BYTE> & rGrid, int & riWidth, int & riHeight, bool bStampObjects = true);

		void		SetMaterialDiffuse(float fr, float fg, float fb);
		void		SetMaterialAmbient(float fr, float fg, float fb);
		void		SetTerrainMaterial(const PR_MATERIAL * pMaterial);

		bool		GetTerrainNum(float fx, float fy, BYTE * pbyTerrainNum);
		bool		GetTerrainNumFromCoord(WORD wCoordX, WORD wCoordY, BYTE * pbyTerrainNum);

	protected:
		//////////////////////////////////////////////////////////////////////////
		// New
		//////////////////////////////////////////////////////////////////////////
		long					m_lCenterX, m_lCenterY;		// Terrain ��ǥ ���� �� ��ǥ...
		long					m_lOldReadX, m_lOldReadY;	/* Last center */

		//////////////////////////////////////////////////////////////////////////
		// Octree
		//////////////////////////////////////////////////////////////////////////
		CTerrainQuadtreeNode * 	m_pRootNode;

		void					BuildQuadTree();
		CTerrainQuadtreeNode *	AllocQuadTreeNode(long x0, long y0, long x1, long y1);
		void					SubDivideNode(CTerrainQuadtreeNode * Node);
		void					UpdateQuadTreeHeights(CTerrainQuadtreeNode *Node);


		void					FreeQuadTree();

		struct TPatchDrawStruct
		{
			float fDistance;
			BYTE byTerrainNum;
			long lPatchNum;
			CTerrainPatchProxy * pTerrainPatchProxy;

			bool operator<( const TPatchDrawStruct & rhs) const
			{
				return fDistance < rhs.fDistance;
			}
		};

	public:
		typedef std::vector<BYTE> TTerrainNumVector;
		struct FSortPatchDrawStructWithTerrainNum
		{
			static TTerrainNumVector m_TerrainNumVector;
			FSortPatchDrawStructWithTerrainNum()
			{
				m_TerrainNumVector.clear();
			}

			bool operator () (const TPatchDrawStruct & lhs, const TPatchDrawStruct & rhs)
			{
				DWORD lhsTerrainNumOrder = 0, rhsTerrainNumOrder = 0;
				bool blhsOrderFound = false;
				bool brhsOrderFound = false;

				TTerrainNumVector::iterator lhsIterator = std::find(m_TerrainNumVector.begin(), m_TerrainNumVector.end(), lhs.byTerrainNum);
				TTerrainNumVector::iterator rhsIterator = std::find(m_TerrainNumVector.begin(), m_TerrainNumVector.end(), rhs.byTerrainNum);

				if (lhsIterator != m_TerrainNumVector.end())
				{
					blhsOrderFound = true;
					lhsTerrainNumOrder = lhsIterator - m_TerrainNumVector.begin();
				}
				if (rhsIterator != m_TerrainNumVector.end())
				{
					brhsOrderFound = true;
					rhsTerrainNumOrder = rhsIterator - m_TerrainNumVector.begin();
				}
				if (!brhsOrderFound)
				{
					m_TerrainNumVector.push_back(rhs.byTerrainNum);
					rhsTerrainNumOrder = m_TerrainNumVector.size() -1;
				}
				if (!blhsOrderFound)
				{
					lhsIterator = std::find(m_TerrainNumVector.begin(), m_TerrainNumVector.end(), lhs.byTerrainNum);
					if (lhsIterator != m_TerrainNumVector.end())
					{
						blhsOrderFound = true;
						lhsTerrainNumOrder = lhsIterator - m_TerrainNumVector.begin();
					}
					if (!blhsOrderFound)
					{
						m_TerrainNumVector.push_back(lhs.byTerrainNum);
						lhsTerrainNumOrder = m_TerrainNumVector.size() -1;
					}
				}

				return lhsTerrainNumOrder < rhsTerrainNumOrder;
			}
		};

	protected:

		std::vector<std::pair<float, long> > m_PatchVector;
		std::vector<TPatchDrawStruct> m_PatchDrawStructVector;

		void					SetPatchDrawVector();

		void					NEW_DrawWireFrame(CTerrainPatchProxy * pTerrainPatchProxy, WORD wPrimitiveCount,
			EPrimitiveTopology ePrimitiveType);

		void					DrawWireFrame(long patchnum, WORD wPrimitiveCount,
			EPrimitiveTopology ePrimitiveType);
		void					DrawWater(long patchnum);

		bool					m_bDrawWireFrame;
		bool					m_bDrawShadow;
		bool					m_bDrawChrShadow;

		//////////////////////////////////////////////////////////////////////////
		// Water
		Matrix				m_matBump;
		void					LoadWaterTexture();
		void					UnloadWaterTexture();
		static void ReleaseWaterRenderResources();
		//Water
		//////////////////////////////////////////////////////////////////////////

		//////////////////////////////////////////////////////////////////////////
		// Alpha Fog
		CGraphicImageInstance	m_AlphaFogImageInstance;
		Matrix				m_matAlphaFogTexture;
		// Alpha Fog
		//////////////////////////////////////////////////////////////////////////

		//////////////////////////////////////////////////////////////////////////
		// Character Shadow
		static const int			CSM_NUM_CASCADES = 4;
		ID3D11Texture2D*			m_lpShadowMapTexture[4];
		ID3D11ShaderResourceView*	m_lpShadowMapSRV[4];
		ID3D11RenderTargetView*		m_lpShadowMapRTV[4];
		ID3D11DepthStencilView*		m_lpShadowMapDSV[4];
		ID3D11ShaderResourceView*	m_lpCharacterShadowMapTexture;
		ID3D11RenderTargetView*		m_lpCharacterShadowMapRenderTargetSurface;
		ID3D11DepthStencilView*		m_lpCharacterShadowMapDepthSurface;
		// Low: separate large cookie for trees only (chars stay on small classic cookie)
		ID3D11ShaderResourceView*	m_lpTreeCookieSRV;
		ID3D11RenderTargetView*		m_lpTreeCookieRTV;
		Matrix					m_matTreeShadowForTerrain;
		Vector3						m_v3CharCookieSnap;
		Vector3						m_v3TreeCookieSnap;
		bool						m_bCharCookieValid;
		bool						m_bTreeCookieValid;
		D3D11_VIEWPORT				m_ShadowMapViewport;
		WORD						m_wCascadeMapSize[4]; // C0=full, C1-C3 capped (VRAM/fill)
		int							m_iShadowCascadeCount; // 3=High, 4=Max; Create/render use this
		Matrix						m_matLightView;
		Matrix						m_matShadowCascade[4];
		float						m_fCascadeSize[4];
		DWORD						m_dwShadowFrameIndex;
		bool						m_bShadowSunLatched;
		bool						m_bShadowSunStepped; // true this frame while crawl moves sun
		float						m_fShadowSunBlendBoost; // seconds of fast smooth blend after skybox/ENV
		Vector3						m_v3ShadowSunDir;
		Vector3						m_v3ShadowCascadeCenter[4];
		bool						m_bShadowCascadeValid[4];
		Matrix						m_matShadowBigScale;
		Matrix						m_matShadowLocalScale;
		float						m_fShadowOpacity;
		ID3D11RenderTargetView*		m_lpBackupRenderTargetSurface;
		ID3D11DepthStencilView*		m_lpBackupDepthSurface;
		D3D11_VIEWPORT				m_BackupViewport;
		ID3D11Texture2D*			m_pGlowBlobTex;
		ID3D11ShaderResourceView*	m_pGlowBlobSRV;
		std::vector<BYTE>			m_GlowBlobCPU;
		float						m_fGlowCenterX;
		float						m_fGlowCenterY;
		float						m_fGlowHalf;
		ID3D11Texture2D*			m_pPuddleColorTex;
		ID3D11RenderTargetView*		m_pPuddleRTV;
		ID3D11ShaderResourceView*	m_pPuddleSRV;
		ID3D11Texture2D*			m_pPuddleDepthTex;
		ID3D11DepthStencilView*		m_pPuddleDSV;
		ID3D11RenderTargetView*		m_lpBackupPuddleRTV;
		ID3D11DepthStencilView*		m_lpBackupPuddleDSV;
		D3D11_VIEWPORT				m_BackupPuddleViewport;
		UINT						m_nBackupPuddleViewports;
		Matrix						m_matPuddleReflectVP;
		bool						m_bHasPuddleReflectVP;
		UINT						m_uPuddleRTWidth;
		UINT						m_uPuddleRTHeight;
		D3D11_VIEWPORT				m_WaterReflectionSavedViewport;
		bool						m_bWaterReflectionSavedViewport;
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
		ID3D11Texture2D*			m_pWaterReflColorTex;
		ID3D11RenderTargetView*		m_pWaterReflRTV;
		ID3D11ShaderResourceView*	m_pWaterReflSRV;
		ID3D11Texture2D*			m_pWaterReflDepthTex;
		ID3D11DepthStencilView*		m_pWaterReflDSV;
		Matrix						m_matWaterReflectVP;
		bool						m_bHasWaterReflectVP;
		int							m_iWaterReflectionTexWidth;
		int							m_iWaterReflectionTexHeight;
#endif
		bool						m_bShadowRenderActive;
		WORD						m_wShadowMapSize;

		// Character Shadow
		//////////////////////////////////////////////////////////////////////////

		// View Frustum Culling
		Plane					m_plane[6];

		void BuildViewFrustum(Matrix & mat);

		CTextureSet					m_TextureSet;

	protected:
		CSkyBox						m_SkyBox;
		CLensFlare					m_LensFlare;
		CScreenFilter				m_ScreenFilter;

	protected:
		void SetIndexBuffer();
		void SelectIndexBuffer(BYTE byLODLevel, WORD * pwPrimitiveCount, EPrimitiveTopology * pePrimitiveType);

		Matrix m_matWorldForCommonUse;
		Matrix m_matViewInverse;

		Matrix m_matSplatAlpha;
		Matrix m_matStaticShadow;
		Matrix m_matDynamicShadow;
		Matrix m_matDynamicShadowScale;
		Matrix m_matCharShadowForTerrain;
		bool m_bCharShadowMatrixReady;
		Vector3 m_current_v3SunPosition;
		Matrix m_matLightProj;
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
		Matrix m_MatLightViewProj;
		Matrix m_matDepthShadowViewProj; // pass-3 View*Proj, non-transposed (terrain.fx SetMatrix)
		Matrix m_matDepthShadowViewProjLocal; // pass-4 local View*Proj for terrain blend
		Matrix m_matCharShadowUV;
#ifdef AET2_GRASS_GPU
		ID3D11Buffer*					m_pGrassVertexBuffer = nullptr;
		ID3D11Buffer*					m_pGrassIndexBuffer = nullptr;
		ID3D11Buffer*					m_pGrassInstanceBuffer = nullptr;
		ID3D11ShaderResourceView*		m_pGrassInstanceSRV = nullptr;
		UINT							m_uGrassInstanceCapacity = 0;
#endif
		Matrix m_MatLightViewProj2;
		Vector3 m_v3DepthShadowEye;
		bool m_bCharacterShadowPassActive;
		bool m_bDepthShadowPassActive;
		bool m_bDepthShadowMatricesReady;
#endif

		float m_fTerrainTexCoordBase;
		float m_fWaterTexCoordBase;

		float m_fXforDistanceCaculation, m_fYforDistanceCaculation;

	protected:
		typedef std::vector<CTerrain *>		TTerrainPtrVector;
		typedef TTerrainPtrVector::iterator TTerrainPtrVectorIterator;
		typedef std::vector<CArea *>		TAreaPtrVector;
		typedef TAreaPtrVector::iterator	TAreaPtrVectorIterator;

		TTerrainPtrVector			m_TerrainVector;
#ifndef ENABLE_MAP_PERFORMANCE
		TTerrainPtrVector			m_TerrainDeleteVector;
		TTerrainPtrVector			m_TerrainLoadRequestVector;
		TTerrainPtrVector			m_TerrainLoadWaitVector;
		TTerrainPtrVectorIterator	m_TerrainPtrVectorIterator;
#endif

		TAreaPtrVector				m_AreaVector;
#ifndef ENABLE_MAP_PERFORMANCE
		TAreaPtrVector				m_AreaDeleteVector;
		TAreaPtrVector				m_AreaLoadRequestVector;
		TAreaPtrVector				m_AreaLoadWaitVector;
		TAreaPtrVectorIterator		m_AreaPtrVectorIterator;
#endif

#ifndef ENABLE_MAP_PERFORMANCE
		struct FPushToDeleteVector
		{
			enum EDeleteDir
			{
				DELETE_LEFT,
				DELETE_RIGHT,
				DELETE_TOP,
				DELETE_BOTTOM,
			};

			EDeleteDir m_eLRDeleteDir;
			EDeleteDir m_eTBDeleteDir;
			TOutdoorMapCoordinate m_CurCoordinate;

			FPushToDeleteVector(EDeleteDir eLRDeleteDir, EDeleteDir eTBDeleteDir, TOutdoorMapCoordinate CurCoord)
			{
				m_eLRDeleteDir = eLRDeleteDir;
				m_eTBDeleteDir = eTBDeleteDir;
				m_CurCoordinate = CurCoord;
			}
		};

		struct FPushTerrainToDeleteVector : public FPushToDeleteVector
		{
			TTerrainPtrVector	m_ReturnTerrainVector;

			FPushTerrainToDeleteVector(EDeleteDir eLRDeleteDir, EDeleteDir eTBDeleteDir, TOutdoorMapCoordinate CurCoord)
				: FPushToDeleteVector(eLRDeleteDir, eTBDeleteDir, CurCoord)
			{
				m_ReturnTerrainVector.clear();
			}

			void operator() (CTerrain * pTerrain);
		};

		struct FPushAreaToDeleteVector : public FPushToDeleteVector
		{
			TAreaPtrVector		m_ReturnAreaVector;

			FPushAreaToDeleteVector(EDeleteDir eLRDeleteDir, EDeleteDir eTBDeleteDir, TOutdoorMapCoordinate CurCoord)
				: FPushToDeleteVector(eLRDeleteDir, eTBDeleteDir, CurCoord)
			{
				m_ReturnAreaVector.clear();
			}

			void operator() (CArea * pArea);
		};
#endif

	protected:
		void InitializeVisibleParts();
		
		float __GetNoFogDistance();
		float __GetFogDistance();
		bool __IsValidPatchIndex(long patchnum) const;

	public:
		bool IsVisiblePart(int ePart);


	protected:
		DWORD m_dwVisiblePartFlags;

		int m_iRenderedSplatNumSqSum;
		int m_iRenderedSplatNum;
		int m_iRenderedPatchNum;
		std::vector<int> m_RenderedTextureNumVector;
		int m_iSplatLimit;

	protected:
		int m_iPatchTerrainVertexCount;
		int m_iPatchWaterVertexCount;

		int m_iPatchTerrainVertexSize;
		int m_iPatchWaterVertexSize;

		DWORD m_dwRenderedCRCNum;
		DWORD m_dwRenderedGraphicThingInstanceNum;

		std::list<RECT> m_rkList_kGuildArea;

	protected:
		void __RenderTerrain_RecurseRenderQuadTree(CTerrainQuadtreeNode *Node, float fMaxDist, bool bCullCheckNeed);
		int	 __RenderTerrain_RecurseRenderQuadTree_CheckBoundingCircle(const Vector3 & c_v3Center, const float & c_fRadius);
		void __RenderTerrain_AppendPatch(const Vector3& c_rv3Center, float fDistance, long lPatchNum, float fMaxDist);

		void __RenderTerrain_RenderSoftwareTransformPatch();
		void __RenderTerrain_RenderHardwareTransformPatch();
		void BeginTerrainShaderRender();
		void EndTerrainShaderRender();
		void SetTerrainShaderTextureTransforms(const void* pMatTex0, const void* pMatTex1);

	protected:
		void __HardwareTransformPatch_RenderPatchSplat(long patchnum, WORD wPrimitiveCount, EPrimitiveTopology ePrimitiveType);
		void __HardwareTransformPatch_RenderPatchNone(long patchnum, WORD wPrimitiveCount, EPrimitiveTopology ePrimitiveType);
		struct SPatchRenderInfo
		{
			long  patchNum;
			BYTE  byLODLevel;
			bool  bFogEnabled;
		};
		void __HardwareTransformPatch_RenderBatchedByTexture(const std::vector<SPatchRenderInfo>& patches);
		void __RenderTerrainShadowPass(long patchnum, WORD wPrimitiveCount, EPrimitiveTopology ePrimitiveType);

	public:
		void __RenderTerrain_RenderHardwareTransformPatch2();
		void UpdateCharacterMovement();
		void __HardwareTransformPatch_RenderPatchSplat2(long patchnum, WORD wPrimitiveCount, EPrimitiveTopology ePrimitiveType);
		void __RenderTerrain_RenderHardwareTransformPatchOriginal();
		void __HardwareTransformPatch_RenderPatchSplatOriginal(long patchnum, WORD wPrimitiveCount, EPrimitiveTopology ePrimitiveType);


	protected:
		struct SoftwareTransformPatch_SData
		{
			enum
			{
				SPLAT_VB_NUM = 8,
				NONE_VB_NUM = 8,
			};

            ID3D11Buffer* m_pkVBSplat[SPLAT_VB_NUM];
            ID3D11Buffer* m_pkVBNone[NONE_VB_NUM];

			DWORD m_dwSplatPos;
			DWORD m_dwNonePos;
			DWORD m_dwLightVersion;
		} m_kSTPD;

		struct SoftwareTransformPatch_SRenderState {
			Matrix m_m4Proj;
			Matrix m_m4Frustum;
			Matrix m_m4DynamicShadow;
			TLight m_kLight;
			TMaterial m_kMtrl;
			Vector3 m_v3Player;
			DWORD m_dwFogColor;
			float m_fScreenHalfWidth;
			float m_fScreenHalfHeight;

			float m_fFogNearDistance;
			float m_fFogFarDistance;
			float m_fFogNearTransZ;
			float m_fFogFarTransZ;
			float m_fFogLenInv;
		};

		struct SoftwareTransformPatch_STVertex
		{
			Vector4 kPosition;
		};

		struct SoftwareTransformPatch_STLVertex
		{
			Vector4 kPosition;
			DWORD dwDiffuse;
			DWORD dwFog;
			Vector2 kTexTile;
			Vector2 kTexAlpha;
			Vector2 kTexStaticShadow;
			Vector2 kTexDynamicShadow;
		};


		void __SoftwareTransformPatch_ApplyRenderState();
		void __SoftwareTransformPatch_RestoreRenderState(bool bFogEnable);

		void __SoftwareTransformPatch_Initialize();
		bool __SoftwareTransformPatch_Create();
		void __SoftwareTransformPatch_Destroy();
		void __SoftwareTransformPatch_BuildPipeline(SoftwareTransformPatch_SRenderState& rkTPRS);
		void __SoftwareTransformPatch_BuildPipeline_BuildFogFuncTable(SoftwareTransformPatch_SRenderState& rkTPRS);
		bool __SoftwareTransformPatch_SetTransform(SoftwareTransformPatch_SRenderState& rkTPRS, SoftwareTransformPatch_STLVertex* akTransVertex, CTerrainPatchProxy& rkTerrainPatchProxy, UINT uTerrainX, UINT uTerrainY, bool isFogEnable, bool isDynamicShadow);

		bool __SoftwareTransformPatch_SetSplatStream(SoftwareTransformPatch_STLVertex* akTransVertex);
		bool __SoftwareTransformPatch_SetShadowStream(SoftwareTransformPatch_STLVertex* akTransVertex);

		void __SoftwareTransformPatch_ApplyStaticShadowRenderState();
		void __SoftwareTransformPatch_RestoreStaticShadowRenderState();

		void __SoftwareTransformPatch_ApplyFogShadowRenderState();
		void __SoftwareTransformPatch_RestoreFogShadowRenderState();
		void __SoftwareTransformPatch_ApplyDynamicShadowRenderState();
		void __SoftwareTransformPatch_RestoreDynamicShadowRenderState();
		void __SoftwareTransformPatch_RenderPatchSplat(SoftwareTransformPatch_SRenderState& rkTPRS, long patchnum, WORD wPrimitiveCount, EPrimitiveTopology ePrimitiveType, bool isFogEnable);
		void __SoftwareTransformPatch_RenderPatchNone(SoftwareTransformPatch_SRenderState& rkTPRS, long patchnum, WORD wPrimitiveCount, EPrimitiveTopology ePrimitiveType);


	protected:
		std::vector<CGraphicObjectInstance *> m_ShadowReceiverVector;
		std::vector<CGraphicObjectInstance *> m_PCBlockerVector;

	protected:
		float	m_fOpaqueWaterDepth;
		CGraphicImageInstance m_WaterInstances[30];
		CGraphicImageInstance m_WaterFoamInstance;
		CGraphicImageInstance m_WaterShoreFoamInstance;
		CGraphicImageInstance m_WaterNormalInstance;     // water_normal.dds
		CGraphicImageInstance m_WaterWaveNormalInstance; // wave_normal.dds

	public:
		float	GetOpaqueWaterDepth() { return m_fOpaqueWaterDepth;	}
		void	SetOpaqueWaterDepth(float fOpaqueWaterDepth) { m_fOpaqueWaterDepth = fOpaqueWaterDepth; }
		void	SetTerrainRenderSort(ETerrainRenderSort eTerrainRenderSort) { m_eTerrainRenderSort = eTerrainRenderSort;}
		ETerrainRenderSort	GetTerrainRenderSort() { return m_eTerrainRenderSort; }

	protected:
		ETerrainRenderSort m_eTerrainRenderSort;

	protected:
		CGraphicImageInstance	m_attrImageInstance;
		CGraphicImageInstance	m_BuildingTransparentImageInstance;
		Matrix				m_matBuildingTransparent;

	protected:
		CDynamicPool<CMonsterAreaInfo>		m_kPool_kMonsterAreaInfo;
		TMonsterAreaInfoPtrVector			m_MonsterAreaInfoPtrVector;
		TMonsterAreaInfoPtrVectorIterator	m_MonsterAreaInfoPtrVectorIterator;

	public:
		bool LoadMonsterAreaInfo();

		CMonsterAreaInfo * AddMonsterAreaInfo(long lOriginX, long lOriginY, long lSizeX, long lSizeY);
		void RemoveAllMonsterAreaInfo();

		DWORD GetMonsterAreaInfoCount() { return m_MonsterAreaInfoPtrVector.size();	}
		bool GetMonsterAreaInfoFromVectorIndex(DWORD dwMonsterAreaInfoVectorIndex, CMonsterAreaInfo ** ppMonsterAreaInfo);

		CMonsterAreaInfo * AddNewMonsterAreaInfo(long lOriginX, long lOriginY, long lSizeX, long lSizeY,
			CMonsterAreaInfo::EMonsterAreaInfoType eMonsterAreaInfoType,
			DWORD dwVID, DWORD dwCount, CMonsterAreaInfo::EMonsterDir eMonsterDir);

	public:
		void GetBaseXY(DWORD * pdwBaseX, DWORD * pdwBaseY);
		void SetBaseXY(DWORD dwBaseX, DWORD dwBaseY);

		void SetTransparentTree(bool bTransparentTree) { m_bTransparentTree = bTransparentTree;}
		void EnableTerrainOnlyForHeight(bool bFlag) { m_bEnableTerrainOnlyForHeight = bFlag; }
		void EnablePortal(bool bFlag);
		bool IsEnablePortal() { return m_bEnablePortal; }

	protected:
		DWORD			m_dwBaseX;
		DWORD			m_dwBaseY;

		Vector3		m_v3Player;

		bool			m_bShowEntirePatchTextureCount;
		bool			m_bTransparentTree;
		bool			m_bEnableTerrainOnlyForHeight;

		// Object-height cell cache: GetHeight() walked the whole culling tree
		// (buildings + every mob/stone sphere) per call — ~1.4us x 2000 mobs/frame.
		// A 128x128 cell remembers whether ANY height-attribute object overlaps it;
		// cells without one return terrain height directly (identical result).
		struct SObjHeightCell
		{
			long	lEpoch;
			DWORD	dwTime;
			bool	bHasObj;
		};
		std::unordered_map<unsigned long long, SObjHeightCell> m_kObjHeightCells;
		DWORD			m_dwObjHeightCacheThread = 0;
		bool			__CellMayHaveObjectHeight(float fx, float fyCull);
	public:
		void			ClearObjectHeightCellCache() { m_kObjHeightCells.clear(); }
	protected:
		bool			m_bEnablePortal;

	// XMas
	private:
		struct SXMasTree
		{
#ifdef AET2_FIX_MEMORY_SPEEDTREE
			AthTreeWrapperPtr m_pkTree;
#else
			CAthTreeWrapper* m_pkTree;
#endif
			int m_iEffectID;
		} m_kXMas;

		void __XMasTree_Initialize();
		void __XMasTree_Create(float x, float y, float z, const char* c_szTreeName, const char* c_szEffName);

	public:
		void XMasTree_Destroy();
		void XMasTree_Set(float x, float y, float z, const char* c_szTreeName, const char* c_szEffName);

	// Special Effect
	private:
		typedef std::map<DWORD, int> TSpecialEffectMap;
		TSpecialEffectMap m_kMap_dwID_iEffectID;

	public:
		void SpecialEffect_Create(DWORD dwID, float x, float y, float z, const char* c_szEffName);
		void SpecialEffect_Delete(DWORD dwID);
		void SpecialEffect_Destroy();

	private:
		struct SHeightCache
		{
			struct SItem
			{
				DWORD	m_dwKey;
				float	m_fHeight;
			};

			enum
			{
				HASH_SIZE = 100,
			};

			std::vector<SItem> m_akVct_kItem[HASH_SIZE];

			bool m_isUpdated;
		} m_kHeightCache;

		void __HeightCache_Init();
		void __HeightCache_Update();

	public:
		void SetEnvironmentDataName(const std::string& strEnvironmentDataName);
		std::string& GetEnvironmentDataName();

	protected:
		std::string		m_settings_envDataName;
		std::string		m_envDataName;

	private:
		bool m_bSettingTerrainVisible;
};
