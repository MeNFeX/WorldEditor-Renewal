#pragma once

#ifdef ENABLE_DEBUG_OVERLAY

#include "../EterBase/Singleton.h"

class CGraphicTextInstance;

// F8: PLAYER TRACE — PC/bot crowd + VS_INST same-GR2 batching.
// Shift+F8 = MOB TRACE. Log: logs/player_trace.txt
class CPlayerTraceDebug : public CSingleton<CPlayerTraceDebug>
{
public:
	enum ECost
	{
		COST_CPU_UPDATE = 0,
		COST_CPU_DEFORM,
		COST_CPU_TEXT_UPDATE,
		COST_CPU_TEXT_RENDER,
		COST_COUNT
	};

	CPlayerTraceDebug();
	~CPlayerTraceDebug();

	void Initialize();
	void Destroy();
	void Toggle();
	void Render();

	bool IsEnabled() const { return m_bEnabled; }

	void OnFrameStats(unsigned pcAlive, unsigned modelParts, unsigned nameActive, unsigned nameCulled,
		unsigned deformSingle, unsigned deformBatch, unsigned partsInstanced, unsigned partsSingle,
		unsigned pcMounted = 0, unsigned pcOnFoot = 0);
	void SetNameCullStats(unsigned nameActive, unsigned nameCulled);
	void RefreshLiveStats();
	void AddCostMs(ECost cost, float ms);
	void Push(const char* szStage, const char* szFmt, ...);
	void EndFrameCosts();

private:
	enum { kRingSize = 48, kDetailLen = 320, kStageLen = 24 };

	struct SEvent
	{
		DWORD dwTick;
		char szStage[kStageLen];
		char szDetail[kDetailLen];
	};

	void WriteHeader();
	void FlushLogBuffer(bool bForce);
	void WriteLine(const char* szLine);
	void PushInternal(const char* szStage, const char* szDetail);
	void DrawQuad(float x1, float y1, float x2, float y2, DWORD color);
	void DrawBorder(float x1, float y1, float x2, float y2, DWORD color);
	static const char* CostLabel(ECost c);

	bool m_bInitialized;
	bool m_bEnabled;
	int m_iRingHead;
	int m_iRingCount;
	SEvent m_aRing[kRingSize];

	unsigned m_uPcAlive;
	unsigned m_uPcMounted;
	unsigned m_uPcOnFoot;
	unsigned m_uModelParts;
	unsigned m_uNameActive;
	unsigned m_uNameCulled;
	unsigned m_uDeformSingle;
	unsigned m_uDeformBatch;
	unsigned m_uGearSkip;
	unsigned m_uPartsRendered;

	float m_fCostAcc[COST_COUNT];
	float m_fCostDisp[COST_COUNT];

	char m_szLogBuf[4096];
	int m_nLogBuf;
	DWORD m_dwLastLogFlushTick;

	float m_fPosX, m_fPosY;
	float m_fPanelWidth, m_fPanelHeight;
	CGraphicTextInstance* m_pFont;
	CGraphicTextInstance* m_pFontSmall;
};

class CPlayerTraceCostScope
{
public:
	CPlayerTraceCostScope(bool bPC, CPlayerTraceDebug::ECost cost);
	~CPlayerTraceCostScope();
private:
	bool m_bActive;
	CPlayerTraceDebug::ECost m_cost;
	LARGE_INTEGER m_t0;
};

#endif
