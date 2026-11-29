#pragma once

#ifdef ENABLE_METIN_INSTANCED_FX

#include <unordered_set>

class CInstanceBase;

// DX11: batch metin stones via VTF deferred rigid path (replaces DX9 metin_instanced.fx).
class CMetinInstancedRenderer
{
public:
	static CMetinInstancedRenderer& Instance();

	bool IsActive() const;
	void ResetFrame();
	bool Collect(CInstanceBase* pkInst);
	void Flush();
	bool WasInstanced(DWORD dwVID) const;
	DWORD GetLastBatchCount() const { return m_dwLastBatchCount; }
	DWORD GetLastInstanceCount() const { return m_dwLastInstanceCount; }
	DWORD GetLastRejectCount() const { return m_dwLastRejectCount; }
	DWORD GetLastVtfDraws() const { return m_dwLastVtfDraws; }
	DWORD GetLastVtfBatchedInstances() const { return m_dwLastVtfBatchedInstances; }
	DWORD GetLastFallbackInstances() const { return m_dwLastFallbackInstances; }
	DWORD GetLastGroupCount() const { return m_dwLastGroupCount; }

	// Shadow-pass VTF batching (aggressive: cascade 2+ skip stones)
	void ResetShadowFrame();
	void NoteShadowPassEntered();
	void BeginShadowCascade();
	bool CollectShadow(CInstanceBase* pkInst);
	void FlushShadow();
	bool WasShadowInstanced(DWORD dwVID) const;
	DWORD GetLastShadowInstanceCount() const { return m_dwLastShadowInstanceCount; }
	DWORD GetLastShadowRejectCount() const { return m_dwLastShadowRejectCount; }
	DWORD GetLastShadowVtfDraws() const { return m_dwLastShadowVtfDraws; }
	DWORD GetLastShadowSkippedCascade() const { return m_dwLastShadowSkippedCascade; }
	DWORD GetLastShadowAttemptCount() const { return m_dwLastShadowAttemptCount; }
	DWORD GetLastShadowPassCount() const { return m_dwLastShadowPassCount; }

	static void SetShadowCascadeIndex(int cascade) { ms_iShadowCascade = cascade; }
	static int GetShadowCascadeIndex() { return ms_iShadowCascade; }

private:
	CMetinInstancedRenderer();
	~CMetinInstancedRenderer();

	std::unordered_set<DWORD> m_instancedVIDs;
	std::unordered_set<DWORD> m_shadowInstancedVIDs;
	DWORD m_dwLastBatchCount;
	DWORD m_dwLastInstanceCount;
	DWORD m_dwLastRejectCount;
	DWORD m_dwLastVtfDraws;
	DWORD m_dwLastVtfBatchedInstances;
	DWORD m_dwLastFallbackInstances;
	DWORD m_dwLastGroupCount;

	DWORD m_dwLastShadowInstanceCount;
	DWORD m_dwLastShadowRejectCount;
	DWORD m_dwLastShadowVtfDraws;
	DWORD m_dwLastShadowSkippedCascade;
	DWORD m_dwLastShadowAttemptCount;
	DWORD m_dwLastShadowPassCount;

	static int ms_iShadowCascade;
	static const float METIN_SHADOW_MAX_DISTANCE;
	static const int METIN_SHADOW_MAX_CASCADE; // inclusive; higher cascades skip stones
};

#endif // ENABLE_METIN_INSTANCED_FX
