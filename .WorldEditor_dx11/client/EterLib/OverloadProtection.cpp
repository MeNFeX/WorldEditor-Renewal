#include "StdAfx.h"
#include "OverloadProtection.h"

#ifdef ENABLE_OVERLOAD_PROTECTION

#include "RenderProfiler.h"
#include "../UserInterface/Locale_inc.h"

bool COverloadProtection::IsProtectionEnabled() const
{
#ifdef ENABLE_RENDER_PROFILE_RAW
	if (RenderProfileBypassGameOptimizations())
		return false;
#endif
	return true;
}

COverloadProtection::COverloadProtection()
	: m_level(0)
	, m_aliveEntityCount(0)
	, m_visibleEntities(0)
	, m_skippedDeform(0)
	, m_skippedRender(0)
	, m_skippedShadows(0)
	, m_skippedTextTails(0)
	, m_skippedEffects(0)
	, m_animLodEntities(0)
	, m_drawCallsSaved(0)
	, m_drawCallsUsed(0)
{
	ApplyLevel(0);
}

void COverloadProtection::ApplyLevel(int level)
{
	// No hide escalation. Shadows may soft-distance; meshes/FX/texttails stay.
	(void)level;
	m_level = 0;
	// shadowMaxDistance 2800 — soft cast budget only (meshes still draw).
	m_limits = { 50000.0f, 50000.0f, 2800.0f, 12000.0f, 0x7fffffff, 0x7fffffff, 64, 0x7fffffffu };
}

void COverloadProtection::BeginFrame(unsigned aliveEntityCount)
{
	m_aliveEntityCount = aliveEntityCount;
	m_visibleEntities = 0;
	m_skippedDeform = 0;
	m_skippedRender = 0;
	m_skippedShadows = 0;
	m_skippedTextTails = 0;
	m_skippedEffects = 0;
	m_animLodEntities = 0;
	m_drawCallsSaved = 0;
	m_drawCallsUsed = 0;

	if (!IsProtectionEnabled())
	{
		ApplyLevel(0);
		return;
	}

	// Never escalate to mesh/FX cull levels — fix cost in deform/ani, not by hiding.
	ApplyLevel(0);
}

void COverloadProtection::EndFrame()
{
	ExportToProfiler();
}

bool COverloadProtection::AllowDeform(float distanceFromMain, bool isMain, bool isPC, bool isEnemy, bool isStone, bool inViewFrustum) const
{
	(void)distanceFromMain;
	(void)isPC;
	(void)isEnemy;
	(void)isStone;
	(void)inViewFrustum;
	if (!IsProtectionEnabled())
		return true;
	if (isMain)
		return true;
	// Always allow — frustum/visibility handled elsewhere; never freeze bodies by distance.
	return true;
}

bool COverloadProtection::AllowRender(float distanceFromMain, bool isMain, bool isPC, bool isEnemy, bool isStone, bool inViewFrustum) const
{
	(void)distanceFromMain;
	(void)isMain;
	(void)isPC;
	(void)isEnemy;
	(void)isStone;
	(void)inViewFrustum;
	return true;
}

bool COverloadProtection::AllowShadow(float distanceFromMain, bool isMain, bool isPC) const
{
	if (!IsProtectionEnabled())
		return true;
	if (isMain)
		return true;
	// Soft shadow distance only — character mesh still draws.
	(void)isPC;
	return distanceFromMain <= m_limits.shadowMaxDistance;
}

bool COverloadProtection::AllowAnimFullUpdate(float distanceFromMain, bool isMain, bool isEnemy, bool isStone) const
{
	if (!IsProtectionEnabled())
		return true;
	if (isMain)
		return true;
	(void)isEnemy;
	(void)isStone;
	(void)distanceFromMain;
	// AniFPS / MotionProcess LOD is handled by Granny distance LOD — do not hard-skip here.
	return true;
}

bool COverloadProtection::TryConsumeDrawCalls(unsigned count)
{
	m_drawCallsUsed += count;
	return true;
}

void COverloadProtection::OnVisibleEntity() { if (IsProtectionEnabled()) ++m_visibleEntities; }
void COverloadProtection::OnSkippedDeform() { if (IsProtectionEnabled()) ++m_skippedDeform; }
void COverloadProtection::OnSkippedRender() { if (IsProtectionEnabled()) ++m_skippedRender; }
void COverloadProtection::OnSkippedShadow() { if (IsProtectionEnabled()) ++m_skippedShadows; }
void COverloadProtection::OnSkippedTextTail(unsigned count) { if (IsProtectionEnabled()) m_skippedTextTails += count; }
void COverloadProtection::OnSkippedEffect(unsigned count) { if (IsProtectionEnabled()) m_skippedEffects += count; }
void COverloadProtection::OnAnimLodEntity() { if (IsProtectionEnabled()) ++m_animLodEntities; }
void COverloadProtection::OnDrawCallsSaved(unsigned count) { if (IsProtectionEnabled()) m_drawCallsSaved += count; }

int COverloadProtection::GetMaxTextTails() const
{
	return 0x7fffffff;
}

int COverloadProtection::GetMaxEffects() const
{
	return 0x7fffffff;
}

int COverloadProtection::GetMaxShadowCasters() const
{
	if (!IsProtectionEnabled())
		return 0x7fffffff;
	return m_limits.maxShadowCasters;
}

void COverloadProtection::ExportToProfiler() const
{
#ifdef ENABLE_RENDER_PROFILE
	if (!CRenderProfiler::InstancePtr() || !CRenderProfiler::Instance().IsRunning())
		return;
	if (!IsProtectionEnabled())
		return;

	PROFILE_COUNTER_SET(PROF_COUNTER_OVERLOAD_LEVEL, static_cast<unsigned long long>(m_level));
	PROFILE_COUNTER_SET(PROF_COUNTER_OVERLOAD_VISIBLE_ENTITIES, m_visibleEntities);
	PROFILE_COUNTER_SET(PROF_COUNTER_OVERLOAD_SKIPPED_DEFORM, m_skippedDeform);
	PROFILE_COUNTER_SET(PROF_COUNTER_OVERLOAD_SKIPPED_RENDER, m_skippedRender);
	PROFILE_COUNTER_SET(PROF_COUNTER_OVERLOAD_SKIPPED_SHADOWS, m_skippedShadows);
	PROFILE_COUNTER_SET(PROF_COUNTER_OVERLOAD_SKIPPED_TEXTTAILS, m_skippedTextTails);
	PROFILE_COUNTER_SET(PROF_COUNTER_OVERLOAD_SKIPPED_EFFECTS, m_skippedEffects);
	PROFILE_COUNTER_SET(PROF_COUNTER_OVERLOAD_ANIM_LOD, m_animLodEntities);
	PROFILE_COUNTER_SET(PROF_COUNTER_OVERLOAD_DRAW_CALLS_SAVED, m_drawCallsSaved);
#endif
}

COverloadProtection gs_OverloadProtection;

#endif
