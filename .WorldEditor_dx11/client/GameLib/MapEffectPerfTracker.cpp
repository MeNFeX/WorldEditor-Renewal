#include "StdAfx.h"
#include "MapEffectPerfTracker.h"

#include "../eterLib/StateManager.h"
#include "../eterLib/ShaderManager.h"

CMapEffectPerfTracker gs_MapEffectPerfTracker;

CMapEffectPerfTracker::CMapEffectPerfTracker()
	: m_bEnabled(true)
	, m_bRenderActive(false)
	, m_bHasDisplay(false)
	, m_iUpdateBudgetLeft(MAP_FX_UPDATE_BUDGET)
	, m_iRenderBudgetLeft(MAP_FX_RENDER_CAP)
	, m_qpcFrequency(0)
	, m_renderStartTicks(0)
	, m_renderStartDraws(0)
	, m_renderStartTris(0)
{
	LARGE_INTEGER freq;
	if (QueryPerformanceFrequency(&freq))
		m_qpcFrequency = (unsigned long long)freq.QuadPart;
}

unsigned long long CMapEffectPerfTracker::QueryTicks() const
{
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	return (unsigned long long)now.QuadPart;
}

float CMapEffectPerfTracker::TicksToMs(unsigned long long ticks) const
{
	if (!m_qpcFrequency)
		return 0.0f;
	return (float)((double)ticks * 1000.0 / (double)m_qpcFrequency);
}

DWORD CMapEffectPerfTracker::SnapshotDraws() const
{
	return (DWORD)CShaderManager::GetSubsystemDrawCount();
}

DWORD CMapEffectPerfTracker::SnapshotTris() const
{
	return STATEMANAGER.GetTriangleCount();
}

void CMapEffectPerfTracker::BeginFrame()
{
	if (!m_bEnabled)
		return;
	m_accum.Reset();
	m_iUpdateBudgetLeft = MAP_FX_UPDATE_BUDGET;
}

bool CMapEffectPerfTracker::TryConsumeUpdate()
{
	if (m_iUpdateBudgetLeft <= 0)
		return false;
	--m_iUpdateBudgetLeft;
	return true;
}

void CMapEffectPerfTracker::ConsumeRenderSlots(int count)
{
	if (count <= 0)
		return;
	m_iRenderBudgetLeft -= count;
	if (m_iRenderBudgetLeft < 0)
		m_iRenderBudgetLeft = 0;
}

void CMapEffectPerfTracker::BeginRender()
{
	if (!m_bEnabled)
		return;

	m_iRenderBudgetLeft = MAP_FX_RENDER_CAP;
	m_bRenderActive = true;
	m_renderStartTicks = QueryTicks();
	m_renderStartDraws = SnapshotDraws();
	m_renderStartTris = SnapshotTris();
}

void CMapEffectPerfTracker::EndRender()
{
	if (!m_bEnabled || !m_bRenderActive)
		return;

	m_accum.msRender = TicksToMs(QueryTicks() - m_renderStartTicks);
	m_accum.msTotal = m_accum.msUpdate + m_accum.msRender;

	const DWORD endDraws = SnapshotDraws();
	const DWORD endTris = SnapshotTris();
	m_accum.gpuDraws = (endDraws >= m_renderStartDraws) ? (endDraws - m_renderStartDraws) : 0;
	m_accum.gpuTris = (endTris >= m_renderStartTris) ? (endTris - m_renderStartTris) : 0;

	if (SHADERMANAGER.IsInitialized())
	{
		const CShaderManager::ParticleBatchStats& fx = SHADERMANAGER.GetParticleBatchStats();
		m_accum.batchMeshElems = fx.meshElemsDrawn;
		m_accum.batchMeshDraws = fx.meshBatchDraws;
		m_accum.batchParticles = fx.particlesBatched;
		m_accum.batchPartDraws = fx.drawsIssued;
		m_accum.batchGroups = fx.batchGroups;
		m_accum.batchActive = (fx.meshBatchDraws > 0) || (fx.drawsIssued > 0) ||
			(fx.meshElemsDrawn > 0) || (fx.particlesBatched > 0);
	}

	m_display = m_accum;
	m_bHasDisplay = true;
	m_bRenderActive = false;
}

void CMapEffectPerfTracker::AddAreaCounts(DWORD loaded, DWORD shown, DWORD updated, DWORD rendered)
{
	if (!m_bEnabled)
		return;

	m_accum.instancesLoaded += loaded;
	m_accum.instancesShown += shown;
	m_accum.instancesHidden += (loaded > shown) ? (loaded - shown) : 0;
	m_accum.updatesThisFrame += updated;
	m_accum.renderedThisFrame += rendered;
}

void CMapEffectPerfTracker::AddUpdateMs(float ms)
{
	if (!m_bEnabled)
		return;
	m_accum.msUpdate += ms;
}
