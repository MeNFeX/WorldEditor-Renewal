#pragma once

#include "PythonBackground.h"

class CPythonMiniMap : public CScreen, public CSingleton<CPythonMiniMap>
{
	public:
		enum
		{
			EMPIRE_NUM = 4,

			MINI_WAYPOINT_IMAGE_COUNT = 12,
			WAYPOINT_IMAGE_COUNT = 15,
			TARGET_MARK_IMAGE_COUNT = 2,
		};
		enum
		{
			TYPE_OPC,
			TYPE_OPCPVP,
			TYPE_OPCPVPSELF,
			TYPE_NPC,
			TYPE_MONSTER,
			TYPE_WARP,
			TYPE_WAYPOINT,
			TYPE_PARTY,
			TYPE_EMPIRE,
			TYPE_EMPIRE_END = TYPE_EMPIRE + EMPIRE_NUM,
			TYPE_TARGET,
			TYPE_COUNT,
#ifdef USE_BOSS_MARK_ON_ATLAS
			TYPE_BOSS,
#endif
			TYPE_METIN,
		};

		// Atlas filter bits (masks for app.SetBit / IsSetBit — bit set = hide category)
		enum
		{
			ATLAS_FILTER_NPC		= (1 << 0),
			ATLAS_FILTER_WARP		= (1 << 1),
			ATLAS_FILTER_MARK		= (1 << 2),
			ATLAS_FILTER_SELF		= (1 << 3),
			ATLAS_FILTER_GUILD		= (1 << 4),
			ATLAS_FILTER_LEADER		= (1 << 5),
			ATLAS_FILTER_STONE		= (1 << 6),
			ATLAS_FILTER_ORE		= (1 << 7),
		};

	public:
		CPythonMiniMap();
		virtual ~CPythonMiniMap();

		void Destroy();
		bool Create();

		bool IsAtlas();
		bool CanShow();
		bool CanShowAtlas();

		void SetMiniMapSize(float fWidth, float fHeight);
		void SetScale(float fScale);
		void ScaleUp();
		void ScaleDown();

		void SetCenterPosition(float fCenterX, float fCenterY);

		void Update(float fCenterX, float fCenterY);
		void Render(float fScreenX, float fScreenY);

		void Show();
		void Hide();

		bool GetPickedInstanceInfo(float fScreenX, float fScreenY, std::string & rReturnName, float * pReturnPosX, float * pReturnPosY, DWORD * pdwTextColor);

		// Atlas
		bool LoadAtlas();
		void UpdateAtlas();
		void RenderAtlas(float fScreenX, float fScreenY);
		void ShowAtlas();
		void HideAtlas();
#ifdef ENABLE_PATH_FINDING
		void RenderAtlasPathGps();
#endif

#ifdef __AUTO_HUNT__
		void SetAutoHuntRange(bool bStatus) { m_bAutoHuntRageStatus = bStatus; }
		void ChangeAutoHuntRange(float fVal);
		float GetAutoHuntRadius() { return m_fAutoHuntImageRadius; }
#endif

#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
		bool GetAtlasInfo(float fScreenX, float fScreenY, std::string & rReturnString, float * pReturnPosX, float * pReturnPosY, DWORD * pdwTextColor, DWORD * pdwGuildID, DWORD * pdwRemaining, bool * isBoss, DWORD * pdwRegenInterval);
#else
		bool GetAtlasInfo(float fScreenX, float fScreenY, std::string & rReturnString, float * pReturnPosX, float * pReturnPosY, DWORD * pdwTextColor, DWORD * pdwGuildID);
#endif
		bool GetAtlasSize(float * pfSizeX, float * pfSizeY);

		void AddObserver(DWORD dwVID, float fSrcX, float fSrcY);
		void MoveObserver(DWORD dwVID, float fDstX, float fDstY);
		void RemoveObserver(DWORD dwVID);

		// WayPoint
		void AddWayPoint(BYTE byType, DWORD dwID, float fX, float fY, std::string strText, DWORD dwChrVID=0);
		void RemoveWayPoint(DWORD dwID);

		// SignalPoint
		void AddSignalPoint(float fX, float fY);
		void ClearAllSignalPoint();

		void RegisterAtlasWindow(PyObject* poHandler);
		void UnregisterAtlasWindow();
		void OpenAtlasWindow();
		void SetAtlasCenterPosition(int x, int y);

		// NPC List
		void ClearAtlasMarkInfo();
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
		void ClearAtlasBossMarkInfo();
#endif
#ifdef M2_USE_NPC_POSITION_PACKET
		void RegisterAtlasMark(BYTE byType, DWORD mobVnum, const char* c_szName, long lx, long ly, int regenInterval, int regenRemaining);
#ifdef ENABLE_ATLAS_BOSS_DEBUG
		const char* GetAtlasBossDebug() const;
#endif
#endif

		// Guild
		void ClearGuildArea();
		void RegisterGuildArea(DWORD dwID, DWORD dwGuildID, long x, long y, long width, long height);
		DWORD GetGuildAreaID(DWORD x, DWORD y);
		void GetGuildAreaRects(DWORD dwGuildID, std::vector<RECT> & rkVec_kRect);

		// Target
		void CreateTarget(int iID, const char * c_szName);
		void CreateTarget(int iID, const char * c_szName, DWORD dwVID);
		void UpdateTarget(int iID, int ix, int iy);
		void DeleteTarget(int iID);

#ifdef ENABLE_ATLAS_SCALE
		void SetAtlasScale(float fx, float fy);
		void GetAtlasScale(float* pfx, float* pfy);
		void GetAtlasOriginalSize(float* pfx, float* pfy);
		void ResetAtlasScale();
		void UpdateAtlasMarkerPositions();
#endif

		// Tile-based atlas support
		void SetAtlasImageVisible(bool bVisible);
		void SetAtlasPixelSize(float fWidth, float fHeight);
		void GetTerrainCount(short* psCountX, short* psCountY);

		// GM Atlas Functions
		void ShowAtlasMetinStones();
		void HideAtlasMetinStones();
		bool IsShowAtlasMetinStones();
		void ShowAtlasPlayers();
		void HideAtlasPlayers();
		bool IsShowAtlasPlayers();

		void SetAtlasFilter(DWORD dwFilter);
		DWORD GetAtlasFilter() const;
		bool IsAtlasFilterHidden(DWORD dwFilterBit) const;

#if defined(__BL_BATTLE_ROYALE__)
		void CreateBattleRoyaleElectricField();
		void UpdateBattleRoyaleElectricField();
		void RenderBattleRoyaleElectricField();
#endif

	protected:
		void __Initialize();
		void __SetPosition();
		void __LoadAtlasMarkInfo();

		void __RenderWayPointMark(int ixCenter, int iyCenter);
		void __RenderMiniWayPointMark(int ixCenter, int iyCenter);
		void __RenderTargetMark(int ixCenter, int iyCenter);

		void __GlobalPositionToAtlasPosition(long lx, long ly, float * pfx, float * pfy);

	protected:
		// Atlas
		typedef struct
		{
			BYTE m_byType;
			DWORD m_dwID; // For WayPoint
			float m_fX;
			float m_fY;
			float m_fScreenX;
			float m_fScreenY;
			float m_fMiniMapX;
			float m_fMiniMapY;
			DWORD m_dwChrVID;
			std::string m_strText;
			DWORD mobVnum;
			int regenTime;
			int regenInterval;
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
			DWORD dwRegenEndTime;
#endif
		} TAtlasMarkInfo;

		// GuildArea
		typedef struct
		{
			DWORD dwGuildID;
			long lx, ly;
			long lwidth, lheight;

			float fsxRender, fsyRender;
			float fexRender, feyRender;
		} TGuildAreaInfo;

		struct SObserver
		{
			float fCurX;
			float fCurY;
			float fSrcX;
			float fSrcY;
			float fDstX;
			float fDstY;

			DWORD dwSrcTime;
			DWORD dwDstTime;
		};

		// ĳ���� ����Ʈ
		typedef struct
		{
			float	m_fX;
			float	m_fY;
			UINT	m_eNameColor;
		} TMarkPosition;

		typedef std::vector<TMarkPosition>				TInstanceMarkPositionVector;
		typedef TInstanceMarkPositionVector::iterator	TInstancePositionVectorIterator;

	protected:
		bool __GetWayPoint(DWORD dwID, TAtlasMarkInfo ** ppkInfo);
		void __UpdateWayPoint(TAtlasMarkInfo * pkInfo, int ix, int iy);

	protected:
		float							m_fWidth;
		float							m_fHeight;

		float							m_fScale;

		float							m_fCenterX;
		float							m_fCenterY;

		float							m_fCenterCellX;
		float							m_fCenterCellY;

		float							m_fScreenX;
		float							m_fScreenY;

		float							m_fMiniMapRadius;

		// �� �׸�...
		ID3D11ShaderResourceView* m_lpMiniMapTexture[AROUND_AREA_NUM];

		// �̴ϸ� Ŀ��
		CGraphicImageInstance			m_MiniMapFilterGraphicImageInstance;
		CGraphicExpandedImageInstance	m_MiniMapCameraraphicImageInstance;

#ifdef __AUTO_HUNT__
		float							m_fAutoHuntImageRadius;
		bool							m_bAutoHuntRageStatus;
		CGraphicExpandedImageInstance	m_MiniMapAutoHuntRange;
		CGraphicExpandedImageInstance	m_MiniMapAutoHuntStartPoint;
#endif

#if defined(__BL_BATTLE_ROYALE__)
		CGraphicImageInstance			m_AtlasRedCircleImageInstance;
		CGraphicImageInstance			m_AtlasWhiteCircleImageInstance;
#endif

		// ĳ���� ��ũ
		CGraphicExpandedImageInstance	m_PlayerMark;
		CGraphicImageInstance			m_WhiteMark;
		CGraphicImageInstance			m_BossMark;
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
		CGraphicImageInstance			m_DungeonMark;
#endif

		TInstanceMarkPositionVector		m_PartyPCPositionVector;
		TInstanceMarkPositionVector		m_OtherPCPositionVector;
		TInstanceMarkPositionVector		m_NPCPositionVector;
#if defined(NAMECOLOR_BOSS_CLIENT) || defined(ENABLE_DUNGEON_BOSS_ICON_IN_MAP)
		TInstanceMarkPositionVector		m_BossPositionVector;
#endif
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
		TInstanceMarkPositionVector		m_DungeonPositionVector;
#endif
#ifdef ENABLE_STONEMINIMAP
		TInstanceMarkPositionVector		m_MetinPositionVector;
#endif
		TInstanceMarkPositionVector		m_MonsterPositionVector;
		TInstanceMarkPositionVector		m_WarpPositionVector;

		std::map<DWORD, SObserver>		m_kMap_dwVID_kObserver;

		bool							m_bAtlas;
		bool							m_bShow;

		CGraphicVertexBuffer			m_VertexBuffer;
		CGraphicIndexBuffer				m_IndexBuffer;

		Matrix						m_matIdentity;
		Matrix						m_matWorld;
		Matrix						m_matMiniMapCover;

		bool							m_bShowAtlas;
		bool							m_bRenderAtlasImage;
		bool							m_bShowAtlasMetinStones;
		bool							m_bShowAtlasPlayers;
		DWORD							m_dwAtlasFilter;
		CGraphicImageInstance			m_AtlasImageInstance;
		Matrix						m_matWorldAtlas;
		CGraphicExpandedImageInstance	m_AtlasPlayerMark;

		float							m_fAtlasScreenX;
		float							m_fAtlasScreenY;

		DWORD							m_dwAtlasBaseX;
		DWORD							m_dwAtlasBaseY;

		float							m_fAtlasMaxX;
		float							m_fAtlasMaxY;

		float							m_fAtlasImageSizeX;
		float							m_fAtlasImageSizeY;
#ifdef ENABLE_ATLAS_SCALE
		float								m_fAtlasScaleX;
		float								m_fAtlasScaleY;
		float								m_fAtlasOriginalSizeX;
		float								m_fAtlasOriginalSizeY;
#endif
		typedef std::vector<TAtlasMarkInfo>		TAtlasMarkInfoVector;
		typedef TAtlasMarkInfoVector::iterator	TAtlasMarkInfoVectorIterator;
		typedef std::vector<TGuildAreaInfo>		TGuildAreaInfoVector;
		typedef TGuildAreaInfoVector::iterator	TGuildAreaInfoVectorIterator;
		TAtlasMarkInfoVectorIterator			m_AtlasMarkInfoVectorIterator;
		TAtlasMarkInfoVector					m_AtlasNPCInfoVector;
		TAtlasMarkInfoVector					m_AtlasMetinInfoVector;
#ifdef USE_BOSS_MARK_ON_ATLAS
		TAtlasMarkInfoVector					m_AtlasBossInfoVector;
#endif
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
		TAtlasMarkInfoVector					m_AtlasDungeonInfoVector;
#endif
#ifdef ENABLE_ATLAS_BOSS_DEBUG
		std::string								m_strAtlasBossDebug;
#endif
		TAtlasMarkInfoVector					m_AtlasWarpInfoVector;

		// WayPoint
		CGraphicExpandedImageInstance			m_MiniWayPointGraphicImageInstances[MINI_WAYPOINT_IMAGE_COUNT];
		CGraphicExpandedImageInstance			m_WayPointGraphicImageInstances[WAYPOINT_IMAGE_COUNT];
		CGraphicExpandedImageInstance			m_TargetMarkGraphicImageInstances[TARGET_MARK_IMAGE_COUNT];
		CGraphicImageInstance					m_GuildAreaFlagImageInstance;
		TAtlasMarkInfoVector					m_AtlasWayPointInfoVector;
		TGuildAreaInfoVector					m_GuildAreaInfoVector;

		// SignalPoint
		struct TSignalPoint
		{
			Vector2 v2Pos;
			unsigned int id;
		};

		std::vector<TSignalPoint>				m_SignalPointVector;

		PyObject*							m_poHandler;

#if defined(__BL_MINIMAP_SMOOTH_ZOOM__)
	private:
		void __StartZoomProcess();
		bool __IsZoomProcess() const;

	private:
		float m_fTargetZoom;
		DWORD m_dwZoomBeginTime;
		DWORD m_dwZoomEndTime;
#endif
};