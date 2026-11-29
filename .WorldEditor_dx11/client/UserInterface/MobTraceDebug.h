#pragma once

#ifdef ENABLE_DEBUG_OVERLAY

#include "../EterBase/Singleton.h"

class CGraphicTextInstance;

// Shift+F8: overlay + logs/mob_trace.txt — mesh_deform batch CS path for combat mobs.
// F8 = PLAYER TRACE (PC/bots).
class CMobTraceDebug : public CSingleton<CMobTraceDebug>
{
public:
	enum ECost
	{
		COST_CPU_UPDATE = 0,
		COST_CPU_DEFORM,
		COST_CPU_TEXT_UPDATE,
		COST_CPU_TEXT_ARRANGE,
		COST_CPU_TEXT_RENDER,
		COST_COUNT
	};

	CMobTraceDebug();
	~CMobTraceDebug();

	void Initialize();
	void Destroy();
	void Toggle();
	void Render();

	bool IsEnabled() const { return m_bEnabled; }
	bool IsVisible() const { return m_bEnabled; }
	DWORD GetFocusVID() const { return m_dwFocusVID; }

	void OnCreateEnd(DWORD dwVID, DWORD dwRace, bool bOk, bool bIsEnemy, const char* szName);
	void OnDelete(DWORD dwVID);
	void OnDeform(DWORD dwVID, const char* szPath);
	void OnBatchFrame(UINT enq, UINT disp, UINT groups, UINT ents, UINT singleDisp, UINT singleEnts);

	void AddCostMs(ECost cost, float ms);
	void Push(DWORD dwVID, const char* szStage, const char* szFmt, ...);
	void EndFrameCosts();

private:
	enum { kRingSize = 64, kMaxTracked = 24, kDetailLen = 160, kStageLen = 24 };

	struct SEvent
	{
		DWORD dwTick;
		DWORD dwVID;
		char szStage[kStageLen];
		char szDetail[kDetailLen];
	};

	struct SMobTrack
	{
		DWORD dwVID;
		DWORD dwRace;
		bool bAlive;
		bool bIsEnemy;
		char szName[48];
		char szLastDeform[96];
	};

	void WriteHeader();
	void FlushLogBuffer(bool bForce);
	void WriteLine(const char* szLine);
	void PushInternal(DWORD dwVID, const char* szStage, const char* szDetail);
	SMobTrack* FindTrack(DWORD dwVID);
	SMobTrack* EnsureTrack(DWORD dwVID);
	void RefreshFocusedSnapshot();
	void DrawQuad(float x1, float y1, float x2, float y2, DWORD color);
	void DrawBorder(float x1, float y1, float x2, float y2, DWORD color);
	static const char* CostLabel(ECost c);

	bool m_bInitialized;
	bool m_bEnabled;
	DWORD m_dwFocusVID;

	SEvent m_aRing[kRingSize];
	int m_iRingHead;
	int m_iRingCount;

	SMobTrack m_aTracks[kMaxTracked];
	int m_iTrackCount;

	float m_fCostAcc[COST_COUNT];
	float m_fCostDisp[COST_COUNT];

	UINT m_uLastEnq, m_uLastDisp, m_uLastGroups, m_uLastEnts;
	UINT m_uLastSingleDisp, m_uLastSingleEnts;
	DWORD m_dwEnemyAlive;

	char m_szLogBuf[1 << 16];
	size_t m_nLogBuf;
	DWORD m_dwLastLogFlushTick;

	float m_fPosX, m_fPosY, m_fPanelWidth, m_fPanelHeight;

	CGraphicTextInstance* m_pFont;
	CGraphicTextInstance* m_pFontSmall;
};

class CMobTraceCostScope
{
public:
	CMobTraceCostScope(DWORD dwVID, CMobTraceDebug::ECost cost);
	~CMobTraceCostScope();
private:
	DWORD m_dwVID;
	CMobTraceDebug::ECost m_cost;
	LARGE_INTEGER m_t0;
	bool m_bActive;
};

#endif // ENABLE_DEBUG_OVERLAY
