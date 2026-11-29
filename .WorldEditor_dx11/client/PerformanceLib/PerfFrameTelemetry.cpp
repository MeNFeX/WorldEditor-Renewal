#include "StdAfx.h"
#include "PerfFrameTelemetry.h"

#if PERF_SYSTEM_ENABLED()

#include "../EterBase/ClientPath.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

CPerfFrameTelemetry::CPerfFrameTelemetry()
	: m_qpcFreq(0)
	, m_frameStart(0)
	, m_histCount(0)
	, m_histWrite(0)
	, m_lastHubLogMs(0)
{
	LARGE_INTEGER freq;
	QueryPerformanceFrequency(&freq);
	m_qpcFreq = freq.QuadPart;
	ZeroMemory(&m_cur, sizeof(m_cur));
	ZeroMemory(&m_last, sizeof(m_last));
	ZeroMemory(&m_history, sizeof(m_history));
	ZeroMemory(m_scopeStart, sizeof(m_scopeStart));
	ZeroMemory(m_scopeMs, sizeof(m_scopeMs));
	ZeroMemory(m_histFrameMs, sizeof(m_histFrameMs));
}

double CPerfFrameTelemetry::QpcToMs(int64_t delta, int64_t freq)
{
	if (freq <= 0)
		return 0.0;
	return (double)delta * 1000.0 / (double)freq;
}

void CPerfFrameTelemetry::BeginFrame()
{
	m_last = m_cur;
	ZeroMemory(&m_cur, sizeof(m_cur));
	ZeroMemory(m_scopeStart, sizeof(m_scopeStart));
	ZeroMemory(m_scopeMs, sizeof(m_scopeMs));

	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	m_frameStart = now.QuadPart;
}

void CPerfFrameTelemetry::RankBottleneck(SPerfFrameSnapshot& snap)
{
	struct Cand { const char* name; float ms; };
	Cand cands[] = {
		{ "Anim", snap.animUpdateMs },
		{ "Deform", snap.deformMs },
		{ "GpuSkin", snap.gpuSkinMs },
		{ "Particle", snap.particleMs },
		{ "Text", snap.textMs },
		{ "Shadow", snap.shadowPrepMs },
		{ "Load", snap.loadMs },
		{ "Upload", snap.resourceUploadMs },
		{ "GPU", snap.gpuFrameMs },
	};
	float best = 0.0f;
	const char* bestName = "none";
	for (const Cand& c : cands)
	{
		if (c.ms > best)
		{
			best = c.ms;
			bestName = c.name;
		}
	}
	snap.topBottleneckMs = best;
	strncpy_s(snap.topBottleneck, bestName, _TRUNCATE);
}

void CPerfFrameTelemetry::EndFrame(EPerfCrowdTier tier, float budgetUsedPct)
{
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	m_cur.cpuFrameMs = (float)QpcToMs(now.QuadPart - m_frameStart, m_qpcFreq);

	if (m_cur.animUpdateMs <= 0.0f) m_cur.animUpdateMs = m_scopeMs[SPerfScopeId::kAnimUpdate];
	if (m_cur.deformMs <= 0.0f) m_cur.deformMs = m_scopeMs[SPerfScopeId::kDeform];
	if (m_cur.gpuSkinMs <= 0.0f) m_cur.gpuSkinMs = m_scopeMs[SPerfScopeId::kGpuSkin];
	if (m_cur.particleMs <= 0.0f) m_cur.particleMs = m_scopeMs[SPerfScopeId::kParticle];
	if (m_cur.textMs <= 0.0f) m_cur.textMs = m_scopeMs[SPerfScopeId::kText];
	if (m_cur.shadowPrepMs <= 0.0f) m_cur.shadowPrepMs = m_scopeMs[SPerfScopeId::kShadowPrep];
	m_cur.loadMs += m_scopeMs[SPerfScopeId::kLoad];
	m_cur.crowdTier = tier;
	m_cur.budgetUsedPct = budgetUsedPct;

	RankBottleneck(m_cur);
	m_last = m_cur;
	UpdateHistory(m_last);
	FlushHubLogIfDue();
}

void CPerfFrameTelemetry::UpdateHistory(const SPerfFrameSnapshot& snap)
{
	m_histFrameMs[m_histWrite] = snap.cpuFrameMs;
	m_histWrite = (m_histWrite + 1) % kHistorySize;
	if (m_histCount < kHistorySize)
		++m_histCount;

	const float a = 0.12f;
	if (m_history.samples == 0)
	{
		m_history.emaFrameMs = snap.cpuFrameMs;
		m_history.emaDeformMs = snap.deformMs;
		m_history.emaAnimMs = snap.animUpdateMs;
		m_history.emaGpuFrameMs = snap.gpuFrameMs;
		m_history.worstFrameMs = snap.cpuFrameMs;
	}
	else
	{
		m_history.emaFrameMs = m_history.emaFrameMs * (1.0f - a) + snap.cpuFrameMs * a;
		m_history.emaDeformMs = m_history.emaDeformMs * (1.0f - a) + snap.deformMs * a;
		m_history.emaAnimMs = m_history.emaAnimMs * (1.0f - a) + snap.animUpdateMs * a;
		m_history.emaGpuFrameMs = m_history.emaGpuFrameMs * (1.0f - a) + snap.gpuFrameMs * a;
		if (snap.cpuFrameMs > m_history.worstFrameMs)
			m_history.worstFrameMs = snap.cpuFrameMs;
		// Decay worst slowly so a single hitch does not stick forever.
		else
			m_history.worstFrameMs = m_history.worstFrameMs * 0.995f + snap.cpuFrameMs * 0.005f;
	}
	++m_history.samples;

	if (m_histCount == 0)
		return;

	float sorted[kHistorySize];
	memcpy(sorted, m_histFrameMs, sizeof(float) * m_histCount);
	std::sort(sorted, sorted + m_histCount);

	m_history.p50FrameMs = sorted[m_histCount / 2];
	const uint32_t p95i = (m_histCount * 95) / 100;
	m_history.p95FrameMs = sorted[(p95i < m_histCount) ? p95i : (m_histCount - 1)];

	double sum = 0.0;
	for (uint32_t i = 0; i < m_histCount; ++i)
		sum += sorted[i];
	m_history.avgFrameMs = (float)(sum / (double)m_histCount);
	m_history.avgFps = (m_history.avgFrameMs > 0.0001f) ? (1000.0f / m_history.avgFrameMs) : 0.0f;

	// 1% low / 0.1% low: average of the slowest N% frames → convert to FPS.
	auto percentileLowFps = [&](float pct) -> float
	{
		uint32_t n = (uint32_t)((float)m_histCount * pct / 100.0f + 0.5f);
		if (n < 1) n = 1;
		if (n > m_histCount) n = m_histCount;
		double s = 0.0;
		for (uint32_t i = m_histCount - n; i < m_histCount; ++i)
			s += sorted[i];
		const float avgSlowMs = (float)(s / (double)n);
		return (avgSlowMs > 0.0001f) ? (1000.0f / avgSlowMs) : 0.0f;
	};
	m_history.onePercentLowFps = percentileLowFps(1.0f);
	m_history.pointOnePercentLowFps = percentileLowFps(0.1f);
}

void CPerfFrameTelemetry::FlushHubLogIfDue()
{
#if defined(ENABLE_ENGINE_PERF_HUB_LOG) && ENABLE_ENGINE_PERF_HUB_LOG
	const DWORD now = GetTickCount();
	if (m_lastHubLogMs != 0 && (now - m_lastHubLogMs) < 1000)
		return;
	m_lastHubLogMs = now;
	if (m_history.samples < 30)
		return;

	ClientPath_EnsureDir(CLIENT_LOGS_DIR);
	const char* root = ClientPath_GetClientRoot();
	char absPath[MAX_PATH];
	FILE* fp = NULL;
	if (root && root[0])
	{
		_snprintf(absPath, sizeof(absPath), "%s\\logs\\engine_perf_hub.txt", root);
		absPath[sizeof(absPath) - 1] = 0;
		fp = fopen(absPath, "a");
	}
	if (!fp)
		fp = fopen("logs\\engine_perf_hub.txt", "a");
	if (!fp)
		return;

	fprintf(fp,
		"hub avgFps=%.1f 1%%=%.1f 0.1%%=%.1f avgMs=%.2f worstMs=%.2f cpu=%.2f gpu=%.2f "
		"draw=%u tris=%u alive=%u vis=%u anim=%u fx=%u tier=%u bot=%s(%.2f) budget=%.0f%%\n",
		m_history.avgFps,
		m_history.onePercentLowFps,
		m_history.pointOnePercentLowFps,
		m_history.avgFrameMs,
		m_history.worstFrameMs,
		m_last.cpuFrameMs,
		m_last.gpuFrameMs,
		m_last.drawCalls,
		m_last.triangles,
		m_last.aliveEntities,
		m_last.visibleCharacters,
		m_last.animationCount,
		m_last.effectCount,
		(unsigned)m_last.crowdTier,
		m_last.topBottleneck[0] ? m_last.topBottleneck : "?",
		m_last.topBottleneckMs,
		m_last.budgetUsedPct);
	fclose(fp);
#endif
}

void CPerfFrameTelemetry::BeginScope(SPerfScopeId::Type scope)
{
#if PERF_TELEMETRY()
	if (scope >= SPerfScopeId::kCount)
		return;
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	m_scopeStart[scope] = now.QuadPart;
#else
	(void)scope;
#endif
}

void CPerfFrameTelemetry::EndScope(SPerfScopeId::Type scope)
{
#if PERF_TELEMETRY()
	if (scope >= SPerfScopeId::kCount || m_scopeStart[scope] == 0)
		return;
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	const float ms = (float)QpcToMs(now.QuadPart - m_scopeStart[scope], m_qpcFreq);
	m_scopeMs[scope] += ms;
	m_scopeStart[scope] = 0;
	switch (scope)
	{
	case SPerfScopeId::kAnimUpdate: m_cur.animUpdateMs += ms; break;
	case SPerfScopeId::kDeform:     m_cur.deformMs += ms; break;
	case SPerfScopeId::kGpuSkin:    m_cur.gpuSkinMs += ms; break;
	case SPerfScopeId::kParticle:   m_cur.particleMs += ms; break;
	case SPerfScopeId::kText:       m_cur.textMs += ms; break;
	case SPerfScopeId::kShadowPrep: m_cur.shadowPrepMs += ms; break;
	case SPerfScopeId::kLoad:       m_cur.loadMs += ms; break;
	default: break;
	}
#else
	(void)scope;
#endif
}

float CPerfFrameTelemetry::GetScopeMs(SPerfScopeId::Type scope) const
{
	if (scope >= SPerfScopeId::kCount)
		return 0.0f;
	return m_scopeMs[scope];
}

void CPerfFrameTelemetry::AddDrawCalls(uint32_t n)
{
#if PERF_TELEMETRY()
	m_cur.drawCalls += n;
#else
	(void)n;
#endif
}

void CPerfFrameTelemetry::AddTriangles(uint32_t n)
{
#if PERF_TELEMETRY()
	m_cur.triangles += n;
#else
	(void)n;
#endif
}

void CPerfFrameTelemetry::AddComputeDispatches(uint32_t n)
{
#if PERF_TELEMETRY()
	m_cur.computeDispatches += n;
#else
	(void)n;
#endif
}

void CPerfFrameTelemetry::SetMeshDeformStats(uint32_t batch, uint32_t single, uint32_t skippedClean)
{
#if PERF_TELEMETRY()
	m_cur.meshDeformBatchDispatches = batch;
	m_cur.meshDeformSingleDispatches = single;
	m_cur.meshDeformSkippedClean = skippedClean;
#else
	(void)batch; (void)single; (void)skippedClean;
#endif
}

void CPerfFrameTelemetry::SetVisibleCharacters(uint32_t n)
{
#if PERF_TELEMETRY()
	m_cur.visibleCharacters = n;
#else
	(void)n;
#endif
}

void CPerfFrameTelemetry::SetAliveEntities(uint32_t n)
{
#if PERF_TELEMETRY()
	m_cur.aliveEntities = n;
#else
	(void)n;
#endif
}

void CPerfFrameTelemetry::SetAnimationCount(uint32_t n)
{
#if PERF_TELEMETRY()
	m_cur.animationCount = n;
#else
	(void)n;
#endif
}

void CPerfFrameTelemetry::SetEffectCount(uint32_t n)
{
#if PERF_TELEMETRY()
	m_cur.effectCount = n;
#else
	(void)n;
#endif
}

void CPerfFrameTelemetry::SetGpuFrameMs(float ms)
{
#if PERF_TELEMETRY()
	m_cur.gpuFrameMs = ms;
#else
	(void)ms;
#endif
}

void CPerfFrameTelemetry::SetResourceUploadMs(float ms)
{
#if PERF_TELEMETRY()
	m_cur.resourceUploadMs = ms;
#else
	(void)ms;
#endif
}

void CPerfFrameTelemetry::SetGpuMemoryBytesApprox(uint64_t bytes)
{
#if PERF_TELEMETRY()
	m_cur.gpuMemoryBytesApprox = bytes;
#else
	(void)bytes;
#endif
}

void CPerfFrameTelemetry::NoteCacheHit()
{
#if PERF_TELEMETRY()
	++m_cur.cacheHits;
#endif
}

void CPerfFrameTelemetry::NoteCacheMiss()
{
#if PERF_TELEMETRY()
	++m_cur.cacheMisses;
#endif
}

void CPerfFrameTelemetry::SetMemoryBytesApprox(uint64_t bytes)
{
#if PERF_TELEMETRY()
	m_cur.memoryBytesApprox = bytes;
#else
	(void)bytes;
#endif
}

void CPerfFrameTelemetry::AddSceneJobsRan(uint32_t n)
{
#if PERF_TELEMETRY()
	m_cur.sceneJobsRan += n;
#else
	(void)n;
#endif
}

void CPerfFrameTelemetry::NoteShadowCasterCacheHit()
{
#if PERF_TELEMETRY()
	++m_cur.shadowCasterCacheHits;
#endif
}

void CPerfFrameTelemetry::NoteShadowCasterCacheMiss()
{
#if PERF_TELEMETRY()
	++m_cur.shadowCasterCacheMisses;
#endif
}

void CPerfFrameTelemetry::AddLoadMs(float ms)
{
#if PERF_TELEMETRY()
	m_cur.loadMs += ms;
#else
	(void)ms;
#endif
}

void CPerfFrameTelemetry::SetDeformMonitor(uint32_t verts, uint32_t fullCount, uint32_t skipShared, float pressure)
{
#if PERF_TELEMETRY()
	m_cur.deformVerts = verts;
	m_cur.deformFullCount = fullCount;
	m_cur.deformSkipShared = skipShared;
	m_cur.deformPressure = pressure;
#else
	(void)verts; (void)fullCount; (void)skipShared; (void)pressure;
#endif
}

void CPerfFrameTelemetry::SetIdlePcStrideMul(uint32_t mul)
{
#if PERF_TELEMETRY()
	m_cur.idlePcStrideMul = mul;
#else
	(void)mul;
#endif
}

void CPerfFrameTelemetry::SetFxShareStats(uint32_t donors, uint32_t followers, uint32_t fullSims, uint32_t amortizedSkips)
{
#if PERF_TELEMETRY()
	m_cur.fxShareDonors = donors;
	m_cur.fxShareFollowers = followers;
	m_cur.fxShareFullSims = fullSims;
	m_cur.fxShareAmortizedSkips = amortizedSkips;
#else
	(void)donors; (void)followers; (void)fullSims; (void)amortizedSkips;
#endif
}

void CPerfFrameTelemetry::SetAtlasCrowdStats(uint32_t atlasHits, uint32_t atlasMisses, uint32_t atlasApplies,
	uint32_t coldUpdates, uint32_t warmSkips, uint32_t boneCacheHits)
{
#if PERF_TELEMETRY()
	m_cur.atlasHits = atlasHits;
	m_cur.atlasMisses = atlasMisses;
	m_cur.atlasApplies = atlasApplies;
	m_cur.coldUpdates = coldUpdates;
	m_cur.warmSkips = warmSkips;
	m_cur.boneCacheHits = boneCacheHits;
#else
	(void)atlasHits; (void)atlasMisses; (void)atlasApplies;
	(void)coldUpdates; (void)warmSkips; (void)boneCacheHits;
#endif
}

#endif
