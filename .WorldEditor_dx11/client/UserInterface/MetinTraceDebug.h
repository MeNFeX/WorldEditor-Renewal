#pragma once

#ifdef ENABLE_DEBUG_OVERLAY

#include "../EterBase/Singleton.h"

class CGraphicTextInstance;

// F8: overlay + logs/metin_trace.txt — full path for metin stones (spawn → mesh → name tablet).
class CMetinTraceDebug : public CSingleton<CMetinTraceDebug>
{
public:
	enum ECost
	{
		COST_CPU_UPDATE = 0,
		COST_CPU_DEFORM,
		COST_CPU_COLLECT,
		COST_CPU_TEXT_UPDATE,   // project / distance
		COST_CPU_TEXT_ARRANGE, // SetPosition + TextInstance::Update
		COST_CPU_TEXT_RENDER,  // submit name quads (CPU→GPU)
		COST_COUNT
	};

	CMetinTraceDebug();
	~CMetinTraceDebug();

	void Initialize();
	void Destroy();
	void Toggle();
	void Render();

	bool IsEnabled() const { return m_bEnabled; }
	bool IsVisible() const { return m_bEnabled; }
	DWORD GetFocusVID() const { return m_dwFocusVID; }

	void OnCreateBegin(DWORD dwVID, DWORD dwRace, BYTE bType);
	void OnCreateEnd(DWORD dwVID, DWORD dwRace, bool bOk, bool bIsStone, const char* szName);
	void OnSetRace(DWORD dwVID, DWORD dwRace, bool bOk, int eRaceType);
	void OnDelete(DWORD dwVID);

	void OnUpdate(DWORD dwVID, const char* szPath);
	void OnDeform(DWORD dwVID, const char* szPath);
	void OnCollect(DWORD dwVID, bool bOk, const char* szReason);
	void OnFlush(DWORD dwCollected, DWORD dwRejected, DWORD dwGroups,
		DWORD dwVtfDraws, DWORD dwVtfInst, DWORD dwFallback);
	void OnRender(DWORD dwVID, const char* szPath);
	void OnShadowCollect(DWORD dwVID, bool bOk, const char* szReason);

	void OnTextTailAttach(DWORD dwVID, float fAddHeight, const char* szDetail);
	void OnTextTailDetach(DWORD dwVID);
	void OnTextTailRegister(DWORD dwVID, float fHeight, bool bOutline, const char* szName);
	void OnTextTailUpdate(DWORD dwVID, float x, float y, float dist, bool bOnScreen);
	void OnTextTailArrange(DWORD dwVID, int iParts);
	void OnTextTailRender(DWORD dwVID, int iDrawParts, bool bSkipped);

	void AddCostMs(ECost cost, float ms);
	void AddGpuMeshProxy(DWORD draws, DWORD inst, DWORD fallback);
	void AddGpuTextProxy(DWORD draws);

	void Push(DWORD dwVID, const char* szStage, const char* szFmt, ...);

	void RefreshFocusedSnapshot();
	void EndFrameCosts();

private:
	enum { kRingSize = 96, kMaxTracked = 32, kDetailLen = 160, kStageLen = 24 };

	struct SEvent
	{
		DWORD dwTick;
		DWORD dwVID;
		char szStage[kStageLen];
		char szDetail[kDetailLen];
	};

	struct SStoneTrack
	{
		DWORD dwVID;
		DWORD dwRace;
		DWORD dwSpawnTick;
		bool bAlive;
		char szName[48];
		char szLastUpdate[48];
		char szLastDeform[48];
		char szLastCollect[72];
		char szLastRender[48];
		char szLastShadow[72];
		char szLastText[80];
		bool bLastCollectOk;
		bool bWasInstanced;
		bool bHasTextTail;
		bool bTextOnScreen;
		bool bTextOutline;
		float fTextHeight;
		float fTextDist;
		float fTextX, fTextY;
		int iTextParts;
		int iLodCount;
		bool bCanRender;
		bool bModelEmpty;
		bool bHasRigid;
		bool bEligible;
		DWORD dwLastFrameLogTick;
	};

	enum { kLogBufMax = 65536 };

	void WriteHeader();
	void WriteLine(const char* szLine);
	void FlushLogBuffer(bool bForce);
	void WriteCostSummary();
	void PushInternal(DWORD dwVID, const char* szStage, const char* szDetail);
	bool ShouldLogRepeating(DWORD dwVID, const char* szStage, const char* szDetail);
	SStoneTrack* FindTrack(DWORD dwVID);
	SStoneTrack* EnsureTrack(DWORD dwVID);
	void DrawQuad(float x1, float y1, float x2, float y2, DWORD color);
	void DrawBorder(float x1, float y1, float x2, float y2, DWORD color);
	static const char* CostLabel(ECost c);

	bool m_bEnabled;
	bool m_bInitialized;

	char m_szLogBuf[kLogBufMax];
	size_t m_nLogBuf;
	DWORD m_dwLastLogFlushTick;

	SEvent m_aRing[kRingSize];
	int m_iRingHead;
	int m_iRingCount;

	SStoneTrack m_aTracks[kMaxTracked];
	int m_iTrackCount;
	DWORD m_dwFocusVID;

	DWORD m_dwLastFlushCollected;
	DWORD m_dwLastFlushRejected;
	DWORD m_dwLastFlushGroups;
	DWORD m_dwLastFlushVtfDraws;
	DWORD m_dwLastFlushVtfInst;
	DWORD m_dwLastFlushFallback;
	DWORD m_dwLastSnapshotTick;
	DWORD m_dwLastCostLogTick;

	// Accumulated this frame (focus stone / proxies), swapped at EndFrameCosts
	float m_fCostAcc[COST_COUNT];
	float m_fCostDisp[COST_COUNT];
	DWORD m_dwGpuMeshDrawsAcc, m_dwGpuMeshInstAcc, m_dwGpuMeshFbAcc;
	DWORD m_dwGpuTextDrawsAcc;
	DWORD m_dwGpuMeshDrawsDisp, m_dwGpuMeshInstDisp, m_dwGpuMeshFbDisp;
	DWORD m_dwGpuTextDrawsDisp;

	float m_fPosX, m_fPosY;
	float m_fPanelWidth, m_fPanelHeight;

	CGraphicTextInstance* m_pFont;
	CGraphicTextInstance* m_pFontSmall;
};

// RAII timer for focus-stone CPU costs (no-op when F8 off / wrong VID).
class CMetinTraceCostScope
{
public:
	CMetinTraceCostScope(DWORD dwVID, CMetinTraceDebug::ECost cost);
	~CMetinTraceCostScope();

private:
	bool m_bActive;
	CMetinTraceDebug::ECost m_cost;
	unsigned long long m_ullStart;
	unsigned long long m_ullFreq;
};

#endif // ENABLE_DEBUG_OVERLAY
