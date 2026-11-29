#include "StdAfx.h"

#ifdef ENABLE_METIN_INSTANCED_FX
#include "MetinInstancedRenderer.h"
#include "InstanceBase.h"
#include "Locale_inc.h"
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
#include "../PerformanceLib/PerfSystem.h"
#endif

#include "../GameLib/ActorInstance.h"
#include "../EterGrnLib/ModelInstance.h"
#include "../EterGrnLib/Model.h"
#include "../EterGrnLib/LODController.h"
#include "../EterLib/VTFInstanceManager.h"
#include "../EterGrnLib/Material.h"
#include "../EterLib/ShaderManager.h"
#ifdef ENABLE_DEBUG_OVERLAY
#include "MetinTraceDebug.h"
#endif
#include "MetinVisDiag.h"

CMetinInstancedRenderer& CMetinInstancedRenderer::Instance()
{
	static CMetinInstancedRenderer inst;
	return inst;
}

int CMetinInstancedRenderer::ms_iShadowCascade = 0;
const float CMetinInstancedRenderer::METIN_SHADOW_MAX_DISTANCE = 5500.0f;
	// C0..C2: stones on bridges need Far contact when Local alone misses the deck.
	const int CMetinInstancedRenderer::METIN_SHADOW_MAX_CASCADE = 2;

CMetinInstancedRenderer::CMetinInstancedRenderer()
	: m_dwLastBatchCount(0)
	, m_dwLastInstanceCount(0)
	, m_dwLastRejectCount(0)
	, m_dwLastVtfDraws(0)
	, m_dwLastVtfBatchedInstances(0)
	, m_dwLastFallbackInstances(0)
	, m_dwLastGroupCount(0)
	, m_dwLastShadowInstanceCount(0)
	, m_dwLastShadowRejectCount(0)
	, m_dwLastShadowVtfDraws(0)
	, m_dwLastShadowSkippedCascade(0)
	, m_dwLastShadowAttemptCount(0)
	, m_dwLastShadowPassCount(0)
{
}

CMetinInstancedRenderer::~CMetinInstancedRenderer()
{
}

bool CMetinInstancedRenderer::IsActive() const
{
	return CVTFInstanceManager::Instance().IsInitialized();
}

void CMetinInstancedRenderer::ResetFrame()
{
	m_instancedVIDs.clear();
	if (m_instancedVIDs.bucket_count() < 4096)
		m_instancedVIDs.reserve(4096);
	m_dwLastBatchCount = 0;
	m_dwLastInstanceCount = 0;
	m_dwLastRejectCount = 0;
	m_dwLastVtfDraws = 0;
	m_dwLastVtfBatchedInstances = 0;
	m_dwLastFallbackInstances = 0;
	m_dwLastGroupCount = 0;
	if (CVTFInstanceManager::Instance().IsInitialized())
	{
		CVTFInstanceManager::Instance().ClearDeferredRigidBatches();
		CVTFInstanceManager::Instance().ResetFrameStats();
	}
}

bool CMetinInstancedRenderer::Collect(CInstanceBase* pkInst)
{
#ifdef ENABLE_DEBUG_OVERLAY
	CMetinTraceCostScope _mtCol(pkInst ? pkInst->GetVirtualID() : 0, CMetinTraceDebug::COST_CPU_COLLECT);
#endif
	auto reject = [&](const char* reason) -> bool
	{
		if (pkInst && pkInst->IsStone())
		{
			++m_dwLastRejectCount;
#ifdef ENABLE_DEBUG_OVERLAY
			if (CMetinTraceDebug::Instance().IsEnabled())
				CMetinTraceDebug::Instance().OnCollect(pkInst->GetVirtualID(), false, reason);
#endif
			METIN_VIS_LOG("VID=%u COLLECT REJECT: %s", pkInst->GetVirtualID(), reason ? reason : "?");
			MetinVisDiag::LogStoneSnapshot(pkInst->GetVirtualID(), "COLLECT_REJECT");
		}
		return false;
	};

	if (!IsActive())
		return reject("VTF manager not active");
	if (!pkInst)
		return reject("null instance");
	if (!pkInst->IsStone())
		return false;
	if (pkInst->IsDead())
		return reject("dead");
	if (!pkInst->IsEligibleForMetinInstancedRenderCached())
		return reject("not eligible (CanRender/LOD/model)");
	// Never reject stones for camera-behind — /m spawns must enter the VTF batch
	// even when the spawn facing puts them on the eye plane's back side.

	CActorInstance& rkActor = pkInst->GetGraphicThingInstanceRef();
	if (rkActor.GetLODControllerCount() == 0)
		return reject("LOD count 0");

	CGrannyLODController* pLod = rkActor.GetLODControllerPointer(0);
	if (!pLod)
		return reject("LOD0 null");

	CGrannyModelInstance* pModelInst = pLod->GetModelInstance();
	if (!pModelInst)
		return reject("modelInst null");
	if (pModelInst->IsEmpty())
		return reject("model empty");
	if (!pModelInst->HasRigidMeshes())
		return reject("no rigid meshes (skinned-only?)");
	// First frames: force static matrices so /mob stones enter VTF immediately
	// instead of waiting on a later InstanceBase::Deform that was skipped.
	if (!rkActor.IsDeformUpdated() || !pModelInst->GetMeshMatricesPtr())
	{
		rkActor.DeformNoSkinStatic();
		pModelInst = pLod->GetModelInstance();
		if (!pModelInst || !rkActor.IsDeformUpdated() || !pModelInst->GetMeshMatricesPtr())
			return reject("meshMatrices not ready");
	}

	CGrannyModel* pModel = pModelInst->GetModel();
	if (!pModel)
		return reject("GrannyModel null");

	const DWORD dwVID = pkInst->GetVirtualID();
	// NEVER DeferRigidModelInstanceByModel — Flush binds instances[0] palette for the
	// whole GR2 group, so Jeon-Un/Ma-An/Amarului all painted one DDS ("toate la fel").
	// Texture-keyed DeferRigidModelInstance keeps same-mesh stones with distinct skins.
	if (!CVTFInstanceManager::Instance().DeferRigidModelInstance(pModel, pModelInst, dwVID))
		return reject("DeferRigidModelInstance failed");

	// Do NOT mark WasInstanced here — only after Flush confirms a real draw.
	++m_dwLastInstanceCount;
#ifdef ENABLE_DEBUG_OVERLAY
	if (CMetinTraceDebug::Instance().IsEnabled())
		CMetinTraceDebug::Instance().OnCollect(dwVID, true, "DeferRigid OK → pending VTF");
#endif
	return true;
}

void CMetinInstancedRenderer::Flush()
{
	if (!IsActive())
		return;

	CVTFInstanceManager& vtf = CVTFInstanceManager::Instance();
	if (!vtf.HasDeferredRigidBatches())
	{
#ifdef ENABLE_DEBUG_OVERLAY
		if (CMetinTraceDebug::Instance().IsEnabled() &&
			(m_dwLastInstanceCount > 0 || m_dwLastRejectCount > 0))
		{
			CMetinTraceDebug::Instance().OnFlush(
				m_dwLastInstanceCount, m_dwLastRejectCount, 0, 0, 0, 0);
		}
#endif
		return;
	}

	// Force diffuse for the whole rigid flush — specular_table + scroll on
	// metin GR2 shimmered like sash chrome (ApplyRenderState per tri-group).
	const bool bKeepMatForce = CGrannyMaterial::IsForceDiffuseOnly();
	const bool bKeepShaderForce = SHADERMANAGER.IsMobForceDiffuseOnly();
	CGrannyMaterial::SetForceDiffuseOnly(true);
	SHADERMANAGER.SetMobForceDiffuseOnly(true);
	SHADERMANAGER.SetShaderResource(6, NULL);
	SHADERMANAGER.SetSpecularColor(0.0f, 0.0f, 0.0f);
	SHADERMANAGER.SetSpecularTune(0.0f, -1.0f);
	SHADERMANAGER.SetSpecularScrollOffset(0.0f, 0.0f);
	SHADERMANAGER.SetSpecularPower(0.0f);
	SHADERMANAGER.CommitChanges();

	vtf.FlushDeferredRigidBatches();

	CGrannyMaterial::SetForceDiffuseOnly(bKeepMatForce);
	SHADERMANAGER.SetMobForceDiffuseOnly(bKeepShaderForce);

	// WasInstanced = actually drawn (VTF or fallback), not merely Collect'd.
	// v85: take the set instead of copying it (one heap node per stone per frame).
	// The metin Flush is the first rigid flush after ResetFrame cleared the VTF
	// set, so it holds exactly the stones drawn here — same snapshot as the copy.
	// The VTF set is not read by anyone else and is cleared again next ResetFrame.
	m_instancedVIDs.clear();
	m_instancedVIDs.swap(const_cast<std::unordered_set<DWORD>&>(vtf.GetDrawnRigidVIDs()));

	const CVTFInstanceManager::RigidBatchStats& st = vtf.GetFrameStats();
	m_dwLastGroupCount = st.groups;
	m_dwLastVtfDraws = st.vtfDraws;
	m_dwLastVtfBatchedInstances = st.vtfBatchedInstances;
	m_dwLastFallbackInstances = st.fallbackInstances;
	m_dwLastBatchCount = st.vtfDraws;

	{
		static DWORD s_dwLastVisFlush = 0;
		const DWORD now = GetTickCount();
		if (now - s_dwLastVisFlush >= 1000)
		{
			s_dwLastVisFlush = now;
			METIN_VIS_LOG("FLUSH coll=%u rej=%u grp=%u draws=%u inst=%u fb=%u",
				m_dwLastInstanceCount, m_dwLastRejectCount, m_dwLastGroupCount,
				m_dwLastVtfDraws, m_dwLastVtfBatchedInstances, m_dwLastFallbackInstances);
		}
	}

#ifdef ENABLE_DEBUG_OVERLAY
	if (CMetinTraceDebug::Instance().IsEnabled())
	{
		CMetinTraceDebug::Instance().OnFlush(
			m_dwLastInstanceCount, m_dwLastRejectCount, m_dwLastGroupCount,
			m_dwLastVtfDraws, m_dwLastVtfBatchedInstances, m_dwLastFallbackInstances);
	}
#endif
}

bool CMetinInstancedRenderer::WasInstanced(DWORD dwVID) const
{
	return m_instancedVIDs.find(dwVID) != m_instancedVIDs.end();
}

void CMetinInstancedRenderer::NoteShadowPassEntered()
{
	++m_dwLastShadowPassCount;
}

void CMetinInstancedRenderer::ResetShadowFrame()
{
	m_shadowInstancedVIDs.clear();
	if (m_shadowInstancedVIDs.bucket_count() < 4096)
		m_shadowInstancedVIDs.reserve(4096);
	m_dwLastShadowInstanceCount = 0;
	m_dwLastShadowRejectCount = 0;
	m_dwLastShadowVtfDraws = 0;
	m_dwLastShadowSkippedCascade = 0;
	m_dwLastShadowAttemptCount = 0;
	m_dwLastShadowPassCount = 0;
	if (CVTFInstanceManager::Instance().IsInitialized())
	{
		CVTFInstanceManager::Instance().ClearDeferredShadowBatches();
		CVTFInstanceManager::Instance().ResetShadowFrameStats();
	}
}

void CMetinInstancedRenderer::BeginShadowCascade()
{
	m_shadowInstancedVIDs.clear();
	if (CVTFInstanceManager::Instance().IsInitialized())
		CVTFInstanceManager::Instance().ClearDeferredShadowBatches();
}

bool CMetinInstancedRenderer::CollectShadow(CInstanceBase* pkInst)
{
	++m_dwLastShadowAttemptCount;

	auto reject = [&](const char* reason) -> bool
	{
		if (pkInst && pkInst->IsStone())
		{
			++m_dwLastShadowRejectCount;
#ifdef ENABLE_DEBUG_OVERLAY
			if (CMetinTraceDebug::Instance().IsEnabled())
				CMetinTraceDebug::Instance().OnShadowCollect(pkInst->GetVirtualID(), false, reason);
#endif
		}
		return false;
	};

	if (!IsActive() || !pkInst || !pkInst->IsStone() || pkInst->IsDead())
		return reject(!IsActive() ? "VTF off" : (!pkInst ? "null" : "dead/not stone"));
	if (pkInst->IsWellBehindCamera())
		return reject("behind camera");

	// Far cascades: skip all metin shadows (biggest CSM win)
	if (ms_iShadowCascade > METIN_SHADOW_MAX_CASCADE)
	{
		++m_dwLastShadowSkippedCascade;
#ifdef ENABLE_DEBUG_OVERLAY
		if (CMetinTraceDebug::Instance().IsEnabled())
			CMetinTraceDebug::Instance().OnShadowCollect(pkInst->GetVirtualID(), false, "skip far cascade");
#endif
		return false;
	}

	CActorInstance& rkActor = pkInst->GetGraphicThingInstanceRef();
	if (rkActor.GetLODControllerCount() == 0)
		return reject("LOD count 0");

	CGrannyLODController* pLod = rkActor.GetLODControllerPointer(0);
	if (!pLod)
		return reject("LOD0 null");

	CGrannyModelInstance* pModelInst = pLod->GetModelInstance();
	if (!pModelInst || pModelInst->IsEmpty() || !pModelInst->HasRigidMeshes())
		return reject("empty/no rigid");

	CGrannyModel* pModel = pModelInst->GetModel();
	if (!pModel)
		return reject("model null");

	if (!CVTFInstanceManager::Instance().DeferRigidModelInstanceForShadow(pModel, pModelInst))
		return reject("DeferShadow failed");

	m_shadowInstancedVIDs.insert(pkInst->GetVirtualID());
	++m_dwLastShadowInstanceCount;
#ifdef ENABLE_DEBUG_OVERLAY
	if (CMetinTraceDebug::Instance().IsEnabled())
		CMetinTraceDebug::Instance().OnShadowCollect(pkInst->GetVirtualID(), true, "shadow VTF OK");
#endif
	return true;
}

void CMetinInstancedRenderer::FlushShadow()
{
	if (!IsActive())
		return;

	CVTFInstanceManager& vtf = CVTFInstanceManager::Instance();
	if (!vtf.HasDeferredShadowBatches())
		return;

	const DWORD drawsBefore = vtf.GetShadowFrameStats().vtfDraws;
	vtf.FlushDeferredShadowBatches();
	m_dwLastShadowVtfDraws += vtf.GetShadowFrameStats().vtfDraws - drawsBefore;
}

bool CMetinInstancedRenderer::WasShadowInstanced(DWORD dwVID) const
{
	return m_shadowInstancedVIDs.find(dwVID) != m_shadowInstancedVIDs.end();
}

#endif
