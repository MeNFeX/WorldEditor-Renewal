#pragma once

#include "../EterBase/Singleton.h"

#ifdef ENABLE_OVERLOAD_PROTECTION

struct SOverloadLimits
{
	float deformMaxDistance;
	float renderMaxDistance;
	float shadowMaxDistance;
	float animLodDistance;
	int maxTextTails;
	int maxEffects;
	int maxShadowCasters;
	unsigned drawCallBudget;
};

class COverloadProtection : public CSingleton<COverloadProtection>
{
public:
	COverloadProtection();

	void BeginFrame(unsigned aliveEntityCount);
	void EndFrame();

	int GetLevel() const { return m_level; }
	const SOverloadLimits& GetLimits() const { return m_limits; }

	bool IsProtectionEnabled() const;
	bool IsActive() const { return IsProtectionEnabled() && m_level > 0; }

	bool AllowDeform(float distanceFromMain, bool isMain, bool isPC, bool isEnemy, bool isStone, bool inViewFrustum) const;
	bool AllowRender(float distanceFromMain, bool isMain, bool isPC, bool isEnemy, bool isStone, bool inViewFrustum) const;
	bool AllowShadow(float distanceFromMain, bool isMain, bool isPC) const;
	bool AllowAnimFullUpdate(float distanceFromMain, bool isMain, bool isEnemy, bool isStone) const;

	int GetMaxTextTails() const;
	int GetMaxEffects() const;
	int GetMaxShadowCasters() const;

	bool TryConsumeDrawCalls(unsigned count = 1);
	unsigned GetDrawCallsUsed() const { return m_drawCallsUsed; }

	void OnVisibleEntity();
	void OnSkippedDeform();
	void OnSkippedRender();
	void OnSkippedShadow();
	void OnSkippedTextTail(unsigned count = 1);
	void OnSkippedEffect(unsigned count = 1);
	void OnAnimLodEntity();
	void OnDrawCallsSaved(unsigned count = 1);

	unsigned GetFrameVisibleEntities() const { return m_visibleEntities; }
	unsigned GetFrameSkippedDeform() const { return m_skippedDeform; }
	unsigned GetFrameSkippedRender() const { return m_skippedRender; }
	unsigned GetFrameSkippedShadows() const { return m_skippedShadows; }
	unsigned GetFrameSkippedTextTails() const { return m_skippedTextTails; }
	unsigned GetFrameSkippedEffects() const { return m_skippedEffects; }
	unsigned GetFrameAnimLodEntities() const { return m_animLodEntities; }
	unsigned GetFrameDrawCallsSaved() const { return m_drawCallsSaved; }

	void ExportToProfiler() const;

private:
	void ApplyLevel(int level);

	int m_level;
	unsigned m_aliveEntityCount;
	SOverloadLimits m_limits;

	unsigned m_visibleEntities;
	unsigned m_skippedDeform;
	unsigned m_skippedRender;
	unsigned m_skippedShadows;
	unsigned m_skippedTextTails;
	unsigned m_skippedEffects;
	unsigned m_animLodEntities;
	unsigned m_drawCallsSaved;
	unsigned m_drawCallsUsed;
};

#define OVERLOAD_PROTECT COverloadProtection::Instance()

#endif
