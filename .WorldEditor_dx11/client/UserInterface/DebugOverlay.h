#pragma once

#include "../EterLib/GrpBase.h"
#include "../EterBase/Singleton.h"

class CGraphicTextInstance;

class CDebugOverlay : public CSingleton<CDebugOverlay>
{
public:
	CDebugOverlay();
	~CDebugOverlay();

	void Initialize();
	void Destroy();
	void Toggle();
	void ToggleBreakdown();
	void ToggleGfxPerf();
	void Render();

	bool OnMouseDown(int x, int y);
	bool OnMouseUp();
	bool OnMouseMove(int x, int y);

	bool IsVisible() const { return m_bVisible; }
	bool IsBreakdownVisible() const { return m_bShowBreakdown; }
	bool IsGfxPerfVisible() const { return m_bShowGfxPerf; }

	void SetDrawCallCount(DWORD count) { m_dwDrawCalls = count; }
	void SetTriangleCount(DWORD count) { m_dwTriangles = count; }
	void SetUIDrawCalls(DWORD count) { m_dwUIDrawCalls = count; }

private:
	void DrawQuad(float x1, float y1, float x2, float y2, DWORD color);
	void DrawBorder(float x1, float y1, float x2, float y2, DWORD color);
	void RenderBackground();
	void RenderText();
	void RenderBreakdown();
	void RenderGpuUsagePanel();
	void RenderGfxPerf();
	void RenderFrameGraph(float gx, float gy, float gw, float gh);
	void UpdateCachedInfo();
	void QueryGPUName();
	void QueryCPUName();

	void ToggleVSync();
	void CycleTexFilter();
	void CycleShadowLevel();
	void WritePipelineDebugLog();

	bool m_bVisible;
	bool m_bShowBreakdown;
	bool m_bShowGfxPerf;
	bool m_bInitialized;
	bool m_bDragging;
	int m_iDragOffsetX, m_iDragOffsetY;
	float m_fPosX, m_fPosY;

	CGraphicTextInstance* m_pFont;
	CGraphicTextInstance* m_pFontSmall;

	DWORD m_dwLastCacheUpdate;
	DWORD m_dwLastPipelineLog;
	char m_szGPUName[256];
	char m_szCPUName[128];
	DWORD m_dwVRAMAvailable;
	DWORD m_dwVRAMTotal;
	DWORD m_dwVRAMUsed;
	DWORD m_dwVRAMSharedUsed;
	DWORD m_dwVRAMSharedBudget;
	DWORD m_dwPrivateMB;

	DWORD m_dwDrawCalls;
	DWORD m_dwTriangles;
	DWORD m_dwUIDrawCalls;

	DWORD m_dwFrameCount;
	DWORD m_dwLastFPSTime;
	DWORD m_dwRealFPS;
	float m_fRenderTimeMs;
	float m_fOverlayDrawMs;

	float m_fAvgFrameTime;
	DWORD m_dwFPS1PctLow;
	DWORD m_dwWorkingSetMB;
	float m_aFrameTimes[128];
	int m_iFrameTimeIdx;
	int m_iFrameTimeFilled;

	float m_fCpuUsage;
	ULONGLONG m_ullLastCpuTime;
	ULONGLONG m_ullLastSysTime;

	LARGE_INTEGER m_liLastFrameTime;
	LARGE_INTEGER m_liFrequency;

	int m_iTexFilterMode;
	bool m_bVSync;

	DWORD m_dwGR2FileCount;
	DWORD m_dwGR2ActiveInstances;
	DWORD m_dwGR2DeformVerts;
	DWORD m_dwTotalResources;

	DWORD m_dwMetinCollected;
	DWORD m_dwMetinRejected;
	DWORD m_dwMetinGroups;
	DWORD m_dwMetinVtfDraws;
	DWORD m_dwMetinVtfInst;
	DWORD m_dwMetinFallback;
	DWORD m_dwMetinShadowInst;
	DWORD m_dwMetinShadowDraws;
	DWORD m_dwMetinShadowReject;
	DWORD m_dwMetinShadowSkipCascade;
	DWORD m_dwMetinShadowAttempts;
	DWORD m_dwMetinShadowPass;

	DWORD m_dwAreaVtfGroups;
	DWORD m_dwAreaVtfDraws;
	DWORD m_dwAreaVtfInst;
	DWORD m_dwAreaVtfFallback;
	DWORD m_dwAreaVtfDeferred;
	DWORD m_dwAreaVtfMaxGroup;
	DWORD m_dwAreaDeformCalls;
	DWORD m_dwAreaDeformSkipped;
	DWORD m_dwAreaFrustumCulled;
	float m_fAreaDeformMs;

	// Map/area property effects tracker
	DWORD m_dwMapFxLoaded;
	DWORD m_dwMapFxShown;
	DWORD m_dwMapFxHidden;
	DWORD m_dwMapFxUpdated;
	DWORD m_dwMapFxRendered;
	float m_fMapFxUpdateMs;
	float m_fMapFxRenderMs;
	float m_fMapFxTotalMs;
	DWORD m_dwMapFxGpuDraws;
	DWORD m_dwMapFxBatchMeshElems;
	DWORD m_dwMapFxBatchMeshDraws;
	DWORD m_dwMapFxBatchParticles;
	DWORD m_dwMapFxBatchPartDraws;
	bool m_bMapFxBatchActive;

	// SpeedTree perf tracker (last frame)
	float m_fTreeColorMs;
	float m_fTreeShadowMs;
	float m_fTreeTotalMs;
	float m_fTreeAdvanceMs;
	float m_fTreeBranchMs;
	float m_fTreeFrondMs;
	float m_fTreeLeafMs;
	float m_fTreeBillboardMs;
	DWORD m_dwTreeTypes;
	DWORD m_dwTreeInstTotal;
	DWORD m_dwTreeInstVisible;
	DWORD m_dwTreeInstCulled;
	DWORD m_dwTreeDrawsColor;
	DWORD m_dwTreeDrawsShadow;
	DWORD m_dwTreeDrawsBranch;
	DWORD m_dwTreeDrawsFrond;
	DWORD m_dwTreeDrawsLeaf;
	DWORD m_dwTreeDrawsBillboard;
	DWORD m_dwTreeTrisColor;
	DWORD m_dwTreeTrisShadow;

	DWORD m_dwCharRenderList;
	DWORD m_dwCharRenderIndividual;
	DWORD m_dwCharRenderMetinVtfSkip;
	DWORD m_dwCharRenderSkinnedInstSkip;
	DWORD m_dwCharRenderHybridLeftover;

	DWORD m_dwNameActive;
	DWORD m_dwNameCulled;
	DWORD m_dwNameRendered;
	DWORD m_dwNameRenderSkipped;
	DWORD m_dwNameCharTails;
	DWORD m_dwNameItemTails;
	DWORD m_dwNameChatTails;

	enum { BTN_VSYNC = 0, BTN_TEXFILTER, BTN_SHADOW, BTN_BREAKDOWN, BTN_COUNT };
	RECT m_btnRect[BTN_COUNT];

	float m_fPanelWidth;
	float m_fPanelHeight;
};
