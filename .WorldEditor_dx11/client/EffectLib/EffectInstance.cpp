#include "StdAfx.h"
#include <unordered_map>
#include "EffectInstance.h"
#include "EffectManager.h"
#include "ParticleSystemInstance.h"
#include "SimpleLightInstance.h"

#include "../eterBase/Stl.h"
#include "../eterLib/StateManager.h"
#include "../AudioLib/SoundManager.h"
#include "../GameLib/GameType.h"
#include "../eterBase/Timer.h"
#include "../eterLib/ShaderManager.h"
#ifdef USE_EFFECTS_LOD
#include "../EterLib/Camera.h"
#endif

CDynamicPool<CEffectInstance>	CEffectInstance::ms_kPool;
int CEffectInstance::ms_iRenderingEffectCount = 0;
bool CEffectInstance::ms_bBatchRenderState = false;

bool CEffectInstance::LessRenderOrder(CEffectInstance* pkEftInst)
{
	return (m_pkEftData<pkEftInst->m_pkEftData);
}

void CEffectInstance::ResetRenderingEffectCount()
{
	ms_iRenderingEffectCount = 0;
}

int CEffectInstance::GetRenderingEffectCount()
{
	return ms_iRenderingEffectCount;
}

CEffectInstance* CEffectInstance::New()
{
	CEffectInstance* pkEftInst=ms_kPool.Alloc();
	return pkEftInst;
}

void CEffectInstance::Delete(CEffectInstance* pkEftInst)
{
	pkEftInst->Clear();
	ms_kPool.Free(pkEftInst);
}

void CEffectInstance::DestroySystem()
{
	ms_kPool.Destroy();

	CParticleSystemInstance::DestroySystem();
	CEffectMeshInstance::DestroySystem();
	CLightInstance::DestroySystem();
}

struct FEffectUpdator
{
	BOOL isAlive;
	float fElapsedTime;
	FEffectUpdator(float fElapsedTime)
		: isAlive(FALSE), fElapsedTime(fElapsedTime)
	{
	}
	void operator () (CEffectElementBaseInstance * pInstance)
	{
		if (pInstance->Update(fElapsedTime))
			isAlive = TRUE;
	}
};

#ifdef USE_EFFECTS_LOD
// Keep full LOD for stone/metin smoke (hill visibility). Other attach FX use screen LOD.
static bool EffectPathKeepFullLod(const char* path)
{
	if (!path || !path[0] || path[0] == '(')
		return false;
	// v71: cached per file-name pointer (shared effect data string) — was a
	// lowercase copy + 3x strstr for every attached FX every frame (~1200 FX at 500
	// players). thread_local: safe if instance updates ever run on workers.
	thread_local std::unordered_map<const char*, bool> s_keepCache;
	{
		auto itC = s_keepCache.find(path);
		if (itC != s_keepCache.end())
			return itC->second;
	}
	if (s_keepCache.size() > 8192)
		s_keepCache.clear();
	bool& rKeep = s_keepCache[path];
	rKeep = false;
	char lower[512];
	size_t n = 0;
	for (; path[n] && n + 1 < sizeof(lower); ++n)
	{
		const char c = path[n];
		lower[n] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
	}
	lower[n] = 0;
	static const char* kKeep[] = { "metin", "ore_stone", "smoke", NULL };
	for (int i = 0; kKeep[i]; ++i)
		if (strstr(lower, kKeep[i]))
		{
			rKeep = true;
			return true;
		}
	return false;
}

void CEffectInstance::SetHiddenByLod()
{
    for (auto &particle : m_ParticleInstanceVector)
    {
        particle->SetHiddenByLod();
    }

    for (auto &mesh : m_MeshInstanceVector)
    {
        mesh->SetHiddenByLod();
    }

    for (auto &light : m_LightInstanceVector)
    {
        light->SetHiddenByLod();
    }
}

void CEffectInstance::SetLodShow()
{
    for (auto &particle : m_ParticleInstanceVector)
    {
        particle->SetShownByLod();
    }

    for (auto &mesh : m_MeshInstanceVector)
    {
        mesh->SetShownByLod();
    }

    for (auto &light : m_LightInstanceVector)
    {
        light->SetShownByLod();
    }
}

bool CEffectInstance::IsHiddenByLod()
{
    bool anyActive = false;

    for (auto &particle : m_ParticleInstanceVector)
    {
        anyActive = particle->IsHiddenByLod();
    }

    for (auto &mesh : m_MeshInstanceVector)
    {
        anyActive = mesh->IsHiddenByLod();
    }

    for (auto &light : m_LightInstanceVector)
    {
        anyActive = light->IsHiddenByLod();
    }

    return anyActive;
}

void CEffectInstance::UpdateLODLevel()
{
    auto cameraInst = CCameraManager::Instance().GetCurrentCamera();
    if (!cameraInst)
    {
        TraceError("CEffectInstance::UpdateLODLevel - GetCurrentCamera() == NULL");
        return;
    }

    const Vector3& c_rv3Eye = cameraInst->GetEye();
    const Vector3& c_rv3Pos = Vector3(m_matGlobal._41, m_matGlobal._42, m_matGlobal._43);

    auto dist = (c_rv3Eye - c_rv3Pos);
    float fdist = Vec3Length(&dist);
    auto lod = std::abs((1.0f * fdist * tan (0.5f * GetFOV())) / (0.5f * (float)ms_iHeight));

#ifndef EFFECT_SCREEN_LOD_HIDE
#define EFFECT_SCREEN_LOD_HIDE 90.0f
#endif
#ifndef EFFECT_LOD_ALWAYS_SHOW_DIST
#define EFFECT_LOD_ALWAYS_SHOW_DIST 2200.0f
#endif
	// Near camera: never hide (old hide@25 screen units nuked mid-zoom FX).
	if (fdist <= EFFECT_LOD_ALWAYS_SHOW_DIST || lod < EFFECT_SCREEN_LOD_HIDE)
		SetLodShow();
	else
		SetHiddenByLod();
}
#endif

void CEffectInstance::OnUpdate()
{
	// Wiki/shop RT Fit+Transform+Deform can call Update() several times in one
	// application frame. Simulate each effect at most once per logic frame.
	const DWORD dwUpdateFrame = CEffectManager::Instance().GetUpdateFrameId();
	const DWORD dwSimFrame = dwUpdateFrame != 0
		? dwUpdateFrame
		: CTimer::Instance().GetCurrentMillisecond();
	if (m_dwLastSimUpdateFrame == dwSimFrame)
	{
		if (!m_bMapPropEffect)
			Transform();
		return;
	}

	// Map props already have world matrix in m_matGlobal (particles point at it).
	// Transform() only rebuilds unused m_worldMatrix from actor position.
	if (!m_bMapPropEffect)
		Transform();

#ifdef USE_EFFECTS_LOD
	// Attached: full LOD only for metin/smoke; mob weapon/aura use screen LOD.
	// Map props: same screen LOD (was always full — village torches ate draws).
	if (IsAttachedEffect())
	{
		const char* path = GetEffectFileName();
		if (EffectPathKeepFullLod(path))
			SetLodShow();
		else
			UpdateLODLevel();
	}
	else
		UpdateLODLevel();
#endif

    float fElapsedTime = CEffectManager::Instance().GetFrameUpdateElapsed();
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
    if (IsAttachedEffect())
    {
        // Attached MSE/MDE effects use the original 60 Hz simulation clock.
        // Character-select can render above 60 FPS and call the render path
        // independently of the game update; using render delta here makes
        // refine emitters advance more than once per simulation tick.
        fElapsedTime = CEffectManager::Instance().GetAttachedEffectUpdateElapsed();
        // Stamp only after a real logic step — zero-dt early return used to mark
        // the frame "simulated" while particles never spawned (late buff/mount FX).
        if (fElapsedTime <= 0.0f)
            return;
    }
    else
#endif
    {
        if (fElapsedTime <= 0.0f)
            fElapsedTime = CTimer::Instance().GetElapsedSecond();
        // Do not invent 1/60 — at unlimited FPS that over-advances world FX.
        if (fElapsedTime <= 0.0f)
            return;

		const float fNow = CTimer::Instance().GetCurrentSecond();
		if (m_fLastTime > 0.0f)
		{
			const float fGap = fNow - m_fLastTime;
			if (fGap > fElapsedTime)
			{
				// Map props may update every 2–3 frames under density load.
				// v92: one-shot world FX (hit flares, death/skill bursts) age in real time even
				// when not simulated every frame (world budget / low FPS). A 3/60 s cap made a
				// 2 s flare live 20-40 s after a big farm (thousands piled up, frozen).
				const float fMaxStep = m_bMapPropEffect ? (4.0f / GAME_LOGIC_FPS)
					: (IsAttachedEffect() ? (3.0f / GAME_LOGIC_FPS) : 0.25f);
				fElapsedTime = (fGap < fMaxStep) ? fGap : fMaxStep;
			}
		}
    }
	m_dwLastSimUpdateFrame = dwSimFrame;
    FEffectUpdator f(fElapsedTime);

    f = std::for_each(m_ParticleInstanceVector.begin(), m_ParticleInstanceVector.end(),f);
    f = std::for_each(m_MeshInstanceVector.begin(), m_MeshInstanceVector.end(),f);
	if (!m_LightInstanceVector.empty())
		f = std::for_each(m_LightInstanceVector.begin(), m_LightInstanceVector.end(),f);
    m_isAlive = f.isAlive;

	// Map props rarely need positional sound every frame.
	// Dense attached FX / FX parallel Update: skip positional MSE sound
	// (SoundManager is not MT-safe under worker-thread sim).
	if (m_pSoundInstanceVector && (!m_bMapPropEffect || (m_dwFrame & 7) == 0))
    {
		const bool bDenseFx = CEffectManager::Instance().GetEffectInstanceMapSize() >= 256u;
#if defined(ENABLE_FX_PARALLEL_UPDATE) && ENABLE_FX_PARALLEL_UPDATE
		const bool bSkipSoundForMt = true;
#else
		const bool bSkipSoundForMt = false;
#endif
		if (!(bSkipSoundForMt || (bDenseFx && IsAttachedEffect())))
		{
			auto& sndMgr = CSoundManager::Instance();
			sndMgr.UpdateSoundInstance(m_matGlobal._41
										, m_matGlobal._42
										, m_matGlobal._43
										, m_dwFrame
										, m_pSoundInstanceVector);
		}
    }

    m_fLastTime = CTimer::Instance().GetCurrentSecond();
    ++m_dwFrame;
}

#if ENABLE_ATTACHED_FX_SIM_SHARE
DWORD CEffectInstance::BuildSimShareKey() const
{
	// CRC + quantized particle scale (0.01 steps). Same MSE+scale → same sim.
	// Skill/effect tint MUST be in the key: followers borrow donor particle lists,
	// so mixing cyan/magenta skill colors on the same aura made FX "change colors"
	// whenever members[0] (donor) shuffled.
	const DWORD scaleQ = (DWORD)(m_fParticleScale * 100.0f + 0.5f);
	DWORD key = m_dwEffectDataCRC ^ (scaleQ * 2654435761u);
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	DWORD tint = 0;
	const size_t nPsi = m_ParticleInstanceVector.size();
	for (size_t i = 0; i < nPsi && i < 8; ++i)
	{
		CParticleSystemInstance* pPsi = m_ParticleInstanceVector[i];
		if (!pPsi)
			continue;
		DWORD c = pPsi->m_dwSkillColor;
		if (c == 99999999)
			c = 0;
		tint ^= c + 0x9e3779b9u + (tint << 6) + (tint >> 2);
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
		if (pPsi->m_bEffectColorMask)
			tint ^= 0xA5A5A5A5u;
#endif
	}
	for (size_t i = 0; i < m_MeshInstanceVector.size() && i < 8; ++i)
	{
		CEffectMeshInstance* pMesh = m_MeshInstanceVector[i];
		if (!pMesh)
			continue;
		DWORD c = pMesh->GetSkillColor();
		if (c == 99999999)
			c = 0;
		tint ^= c + 0x9e3779b9u + (tint << 6) + (tint >> 2);
	}
	key ^= tint;
#endif
	return key;
}

bool CEffectInstance::CanShareAttachedSim() const
{
	if (!m_bAttachedEffect || m_bMapPropEffect)
		return false;
	// Gathering flies (FLY_EXP etc.) move independently — shared world clouds
	// parked them on the donor and hid the yellow orb.
	if (m_bIgnoreDepthTest)
		return false;
	if (m_ParticleInstanceVector.empty())
		return false;
	if (m_dwEffectDataCRC == 0)
		return false;
	// One non-looping PSI used to reject the whole aura — share every cycle-loop
	// attach particle; one-shots still sim on the follower path.
	for (size_t i = 0; i < m_ParticleInstanceVector.size(); ++i)
	{
		CParticleSystemInstance* pPsi = m_ParticleInstanceVector[i];
		if (pPsi && pPsi->CanShareAttachedSim())
			return true;
	}
	return false;
}

void CEffectInstance::UpdateAsTransformOnly()
{
	// Keep bone matrix + render stamp; skip particle physics (amortized unique FX).
	const DWORD dwUpdateFrame = CEffectManager::Instance().GetUpdateFrameId();
	const DWORD dwSimFrame = dwUpdateFrame != 0
		? dwUpdateFrame
		: CTimer::Instance().GetCurrentMillisecond();
	if (m_dwLastSimUpdateFrame == dwSimFrame)
	{
		if (!m_bMapPropEffect)
			Transform();
		return;
	}
	m_dwLastSimUpdateFrame = dwSimFrame;
	if (!m_bMapPropEffect)
		Transform();
	m_isAlive = TRUE;
	m_fLastTime = CTimer::Instance().GetCurrentSecond();
	++m_dwFrame;
}

void CEffectInstance::SetSimDonor(CEffectInstance* pDonor)
{
	if (!pDonor || pDonor == this)
	{
		ClearSimDonor();
		return;
	}
	if (m_ParticleInstanceVector.size() != pDonor->m_ParticleInstanceVector.size())
	{
		ClearSimDonor();
		return;
	}
	if (m_pSimDonor != pDonor)
	{
		if (m_pSimDonor && m_pSimDonor->m_dwSimFollowers > 0)
			--m_pSimDonor->m_dwSimFollowers;
		++pDonor->m_dwSimFollowers;
	}
	m_pSimDonor = pDonor;
	for (size_t i = 0; i < m_ParticleInstanceVector.size(); ++i)
	{
		CParticleSystemInstance* pSelf = m_ParticleInstanceVector[i];
		CParticleSystemInstance* pSrc = pDonor->m_ParticleInstanceVector[i];
		if (!pSelf || !pSrc)
			continue;
		if (pSelf->CanShareAttachedSim() && pSrc->CanShareAttachedSim())
			pSelf->BindSimSource(pSrc);
		else
			pSelf->UnbindSimSource();
	}
}

void CEffectInstance::ClearSimDonor()
{
	// Called every frame for every unique attached FX: nothing bound -> nothing to do
	// (BindSimSource is only ever set together with m_pSimDonor).
	if (!m_pSimDonor)
		return;
	if (m_pSimDonor->m_dwSimFollowers > 0)
		--m_pSimDonor->m_dwSimFollowers;
	m_pSimDonor = nullptr;
	for (size_t i = 0; i < m_ParticleInstanceVector.size(); ++i)
	{
		if (m_ParticleInstanceVector[i])
			m_ParticleInstanceVector[i]->UnbindSimSource();
	}
}

void CEffectInstance::UpdateAsSimFollower()
{
	const DWORD dwUpdateFrame = CEffectManager::Instance().GetUpdateFrameId();
	const DWORD dwSimFrame = dwUpdateFrame != 0
		? dwUpdateFrame
		: CTimer::Instance().GetCurrentMillisecond();
	if (m_dwLastSimUpdateFrame == dwSimFrame)
	{
		if (!m_bMapPropEffect)
			Transform();
		return;
	}

	if (!m_bMapPropEffect)
		Transform();

	// Particles borrow donor lists — skip their sim. Keep mesh/light alive.
	float fElapsedTime = CEffectManager::Instance().GetFrameUpdateElapsed();
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
	if (IsAttachedEffect())
	{
		fElapsedTime = CEffectManager::Instance().GetAttachedEffectUpdateElapsed();
		// Do NOT stamp sim-frame on zero-dt — new buffs/mounts would look "stuck"
		// until a logic tick finally lands.
		if (fElapsedTime <= 0.0f)
		{
			if (m_pSimDonor && m_pSimDonor->isAlive())
				m_isAlive = TRUE;
			return;
		}
	}
	else
#endif
	{
		if (fElapsedTime <= 0.0f)
			fElapsedTime = CTimer::Instance().GetElapsedSecond();
		if (fElapsedTime <= 0.0f)
		{
			if (m_pSimDonor && m_pSimDonor->isAlive())
				m_isAlive = TRUE;
			return;
		}
	}

	m_dwLastSimUpdateFrame = dwSimFrame;

	// Particles already BindSimSource → OnUpdate is a no-op; skip the for_each thrash.
	FEffectUpdator f(fElapsedTime);
	bool bAllParticleFollowers = !m_ParticleInstanceVector.empty();
	for (size_t i = 0; i < m_ParticleInstanceVector.size(); ++i)
	{
		CParticleSystemInstance* psi = m_ParticleInstanceVector[i];
		if (!psi || !psi->IsSimFollower())
		{
			bAllParticleFollowers = false;
			break;
		}
	}
	if (!bAllParticleFollowers)
		f = std::for_each(m_ParticleInstanceVector.begin(), m_ParticleInstanceVector.end(), f);
	if (!m_MeshInstanceVector.empty())
		f = std::for_each(m_MeshInstanceVector.begin(), m_MeshInstanceVector.end(), f);
	if (!m_LightInstanceVector.empty())
		f = std::for_each(m_LightInstanceVector.begin(), m_LightInstanceVector.end(), f);

	if (m_pSimDonor && m_pSimDonor->isAlive())
		m_isAlive = TRUE;
	else
		m_isAlive = f.isAlive;

	m_fLastTime = CTimer::Instance().GetCurrentSecond();
	++m_dwFrame;
}
#endif

bool CEffectInstance::RenderBatchedParticlesOnly()
{
	if (!isShow())
		return false;
	for (auto& particle : m_ParticleInstanceVector)
		particle->Render();
	return true;
}

void CEffectInstance::FinishBatchedRender()
{
	for (auto& mesh : m_MeshInstanceVector)
		mesh->Render();
	++ms_iRenderingEffectCount;
}

void CEffectInstance::OnRender()
{
	// Parent pass already set blend/depth once; per-instance Save/Restore was ~half of map FX CPU.
	if (ms_bBatchRenderState)
	{
		for (auto &particle : m_ParticleInstanceVector)
			particle->Render();
		for (auto &mesh : m_MeshInstanceVector)
			mesh->Render();
		++ms_iRenderingEffectCount;
		return;
	}

	STATEMANAGER.SavePipelineState(PSTATE_BLENDENABLE, TRUE);
	STATEMANAGER.SavePipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	STATEMANAGER.SavePipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	STATEMANAGER.SetAlphaTestEnabled(false);
	STATEMANAGER.SavePipelineState(PSTATE_CULLMODE, CULL_NONE);
	STATEMANAGER.SavePipelineState(PSTATE_DEPTHENABLE, m_bIgnoreDepthTest ? FALSE : TRUE);
	STATEMANAGER.SavePipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	STATEMANAGER.SetFogEnabled(false);
	STATEMANAGER.SavePipelineState(PSTATE_RTWRITEMASK, D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN | D3D11_COLOR_WRITE_ENABLE_BLUE);
	// Aura: depth ON. Gathering flies (IgnoreDepthTest): depth OFF so EXP bubble shows.
	if (SHADERMANAGER.IsInitialized())
	{
		const bool bDepth = !m_bIgnoreDepthTest;
		SHADERMANAGER.SetWorldParticleDepthTest(bDepth);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, bDepth ? TRUE : FALSE);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	}

	for (auto &particle : m_ParticleInstanceVector)
		particle->Render();

	for (auto &mesh : m_MeshInstanceVector)
		mesh->Render();

	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.SetWorldParticleDepthTest(true);

	// Restore states
	STATEMANAGER.RestorePipelineState(PSTATE_BLENDENABLE);
	STATEMANAGER.RestorePipelineState(PSTATE_SRCBLEND);
	STATEMANAGER.RestorePipelineState(PSTATE_DESTBLEND);
	STATEMANAGER.RestorePipelineState(PSTATE_CULLMODE);
	STATEMANAGER.RestorePipelineState(PSTATE_DEPTHENABLE);
	STATEMANAGER.RestorePipelineState(PSTATE_DEPTHWRITEMASK);
	STATEMANAGER.RestorePipelineState(PSTATE_RTWRITEMASK);

	++ms_iRenderingEffectCount;
}

void CEffectInstance::SetGlobalMatrix(const Matrix & c_rmatGlobal)
{
	m_matGlobal = c_rmatGlobal;
}

void CEffectInstance::RestartOneShotEmitters()
{
	for (size_t i = 0; i < m_ParticleInstanceVector.size(); ++i)
	{
		if (m_ParticleInstanceVector[i])
			m_ParticleInstanceVector[i]->RestartOneShotCycle();
	}
	m_isAlive = TRUE;
}

BOOL CEffectInstance::isAlive()
{
	return m_isAlive;
}

void CEffectInstance::SetActive()
{
	std::for_each(
		m_ParticleInstanceVector.begin(),
		m_ParticleInstanceVector.end(),
		std::mem_fn(&CEffectElementBaseInstance::SetActive));
	std::for_each(
		m_MeshInstanceVector.begin(),
		m_MeshInstanceVector.end(),
		std::mem_fn(&CEffectElementBaseInstance::SetActive));
	std::for_each(
		m_LightInstanceVector.begin(),
		m_LightInstanceVector.end(),
		std::mem_fn(&CEffectElementBaseInstance::SetActive));
}

void CEffectInstance::SetDeactive()
{
	std::for_each(
		m_ParticleInstanceVector.begin(),
		m_ParticleInstanceVector.end(),
		std::mem_fn(&CEffectElementBaseInstance::SetDeactive));
	std::for_each(
		m_MeshInstanceVector.begin(),
		m_MeshInstanceVector.end(),
		std::mem_fn(&CEffectElementBaseInstance::SetDeactive));
	std::for_each(
		m_LightInstanceVector.begin(),
		m_LightInstanceVector.end(),
		std::mem_fn(&CEffectElementBaseInstance::SetDeactive));
}

#ifdef ENABLE_SKILL_COLOR_SYSTEM
void CEffectInstance::__SetParticleData(CParticleSystemData * pData, DWORD dwSkillColor, bool bEffectColorMask)
#else
void CEffectInstance::__SetParticleData(CParticleSystemData * pData)
#endif
{
	CParticleSystemInstance * pInstance = CParticleSystemInstance::New();
	pInstance->SetDataPointer(pData);
	pInstance->SetLocalMatrixPointer(&m_matGlobal);
	pInstance->SetParticleScale(GetParticleScale());
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	pInstance->m_dwSkillColor = dwSkillColor;
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	pInstance->m_bEffectColorMask = bEffectColorMask;
#endif
#endif

	m_ParticleInstanceVector.push_back(pInstance);
}
void CEffectInstance::__SetMeshData(CEffectMeshScript * pMesh, DWORD dwSkillColor, bool bEffectColorMask)
{
	CEffectMeshInstance * pMeshInstance = CEffectMeshInstance::New();
	pMeshInstance->SetDataPointer(pMesh);
	pMeshInstance->SetLocalMatrixPointer(&m_matGlobal);
#if defined(__BL_BATTLE_ROYALE__)
	pMeshInstance->SetScale(GetMeshScale());
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	pMeshInstance->SetSkillColor(dwSkillColor);
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	pMeshInstance->SetEffectColorMask(bEffectColorMask);
#endif
#endif

	m_MeshInstanceVector.push_back(pMeshInstance);
}

void CEffectInstance::__SetLightData(CLightData* pData)
{
	CLightInstance * pInstance = CLightInstance::New();
	pInstance->SetDataPointer(pData);
	pInstance->SetLocalMatrixPointer(&m_matGlobal);

	m_LightInstanceVector.push_back(pInstance);
}

#ifdef ENABLE_SKILL_COLOR_SYSTEM
void CEffectInstance::SetEffectDataPointer(CEffectData* pEffectData, DWORD* dwSkillColor, DWORD EffectID, bool bEffectColorMask)
#else
void CEffectInstance::SetEffectDataPointer(CEffectData* pEffectData)
#endif
{
	m_isAlive=true;

	m_pkEftData=pEffectData;

	m_fLastTime = CTimer::Instance().GetCurrentSecond();
	m_fBoundingSphereRadius = pEffectData->GetBoundingSphereRadius();
	m_v3BoundingSpherePosition = pEffectData->GetBoundingSpherePosition();

	if (m_fBoundingSphereRadius > 0.0f)
		CGraphicObjectInstance::RegisterBoundingSphere();

	DWORD i;

	for (i = 0; i < pEffectData->GetParticleCount(); ++i)
	{
		CParticleSystemData * pParticle = pEffectData->GetParticlePointer(i);

#ifdef ENABLE_SKILL_COLOR_SYSTEM
		DWORD skill = 0;
		if (dwSkillColor != NULL)
		{
			if (i >= 5)
				skill = dwSkillColor[4];
			else
				skill = dwSkillColor[i];
		}
		__SetParticleData(pParticle, skill, bEffectColorMask);
#else
		__SetParticleData(pParticle);
#endif
	}

	for (i = 0; i < pEffectData->GetMeshCount(); ++i)
	{
		CEffectMeshScript * pMesh = pEffectData->GetMeshPointer(i);

#ifdef ENABLE_SKILL_COLOR_SYSTEM
		DWORD meshSkill = 0;
		if (dwSkillColor != NULL)
		{
			if (i >= 5)
				meshSkill = dwSkillColor[4];
			else
				meshSkill = dwSkillColor[i];
		}
		__SetMeshData(pMesh, meshSkill, bEffectColorMask);
#else
		__SetMeshData(pMesh);
#endif
	}

	for (i = 0; i < pEffectData->GetLightCount(); ++i)
	{
		CLightData * pLight = pEffectData->GetLightPointer(i);

		__SetLightData(pLight);
	}

	m_pSoundInstanceVector = pEffectData->GetSoundInstanceVector();
}

bool CEffectInstance::GetBoundingSphere(Vector3 & v3Center, float & fRadius)
{
	v3Center.x = m_matGlobal._41 + m_v3BoundingSpherePosition.x;
	v3Center.y = m_matGlobal._42 + m_v3BoundingSpherePosition.y;
	v3Center.z = m_matGlobal._43 + m_v3BoundingSpherePosition.z;
	fRadius = m_fBoundingSphereRadius;
	return true;
}

bool CEffectInstance::GetGlowTint(float& r, float& g, float& b) const
{
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	for (size_t i = 0; i < m_ParticleInstanceVector.size(); ++i)
	{
		CParticleSystemInstance* pPS = m_ParticleInstanceVector[i];
		if (!pPS)
			continue;
		if (pPS->m_dwSkillColor != 0 && pPS->m_dwSkillColor != 99999999)
		{
			Color c(pPS->m_dwSkillColor);
			r = c.r;
			g = c.g;
			b = c.b;
			return true;
		}
	}
	for (size_t i = 0; i < m_MeshInstanceVector.size(); ++i)
	{
		CEffectMeshInstance* pMesh = m_MeshInstanceVector[i];
		if (!pMesh)
			continue;
		const DWORD dw = pMesh->GetSkillColor();
		if (dw != 0 && dw != 99999999)
		{
			Color c(dw);
			r = c.r;
			g = c.g;
			b = c.b;
			return true;
		}
	}
#endif
	r = 0.95f;
	g = 0.55f;
	b = 0.85f;
	return false;
}

void CEffectInstance::Clear()
{
#if ENABLE_ATTACHED_FX_SIM_SHARE
	ClearSimDonor();
#endif
	if (!m_ParticleInstanceVector.empty())
	{
		std::for_each(m_ParticleInstanceVector.begin(), m_ParticleInstanceVector.end(), CParticleSystemInstance::Delete);
		m_ParticleInstanceVector.clear();
	}

	if (!m_MeshInstanceVector.empty())
	{
		std::for_each(m_MeshInstanceVector.begin(), m_MeshInstanceVector.end(), CEffectMeshInstance::Delete);
		m_MeshInstanceVector.clear();
	}

	if (!m_LightInstanceVector.empty())
	{
		std::for_each(m_LightInstanceVector.begin(), m_LightInstanceVector.end(), CLightInstance::Delete);
		m_LightInstanceVector.clear();
	}

	__Initialize();
}

bool CEffectInstance::IsSimulatedThisUpdateFrame() const
{
	const DWORD frameId = CEffectManager::Instance().GetUpdateFrameId();
	return frameId != 0 && m_dwLastSimUpdateFrame == frameId;
}

void CEffectInstance::__Initialize()
{
	m_isAlive = FALSE;
	m_dwFrame = 0;
#if ENABLE_ATTACHED_FX_SIM_SHARE
	m_dwSimShareKeyFrame = 0xFFFFFFFFu;
#endif
#ifdef ENABLE_WIKI
	m_wikiIgnoreFrustum = false;
#endif
	m_ignoreFrustum = false;
	m_pSoundInstanceVector = NULL;
	m_fBoundingSphereRadius = 0.0f;
	m_v3BoundingSpherePosition.x = m_v3BoundingSpherePosition.y = m_v3BoundingSpherePosition.z = 0.0f;

	m_pkEftData=NULL;
#ifdef __ENABLE_STEALTH_FIX__
	m_isAlwaysHidden = false;
#endif
	m_fParticleScale = 1.0f;
	m_fLastTime = 0.0f;
	m_dwLastSimUpdateFrame = 0;
	m_bAttachedEffect = false;
	m_bIgnoreDepthTest = false;
	m_bMapPropEffect = false;
#if ENABLE_ATTACHED_FX_SIM_SHARE
	m_dwEffectDataCRC = 0;
	m_pSimDonor = nullptr;
	m_dwSimFollowers = 0;
	m_dwShareStamp = 0;
#endif
#if defined(__BL_BATTLE_ROYALE__)
	m_v3MeshScale.x = m_v3MeshScale.y = m_v3MeshScale.z = 1.0f;
#endif

	MatrixIdentity(&m_matGlobal);
}

CEffectInstance::CEffectInstance()
{
	__Initialize();
}
CEffectInstance::~CEffectInstance()
{
	assert(m_ParticleInstanceVector.empty());
	assert(m_MeshInstanceVector.empty());
	assert(m_LightInstanceVector.empty());
}

#if defined(__BL_BATTLE_ROYALE__)
const Matrix& CEffectInstance::GetGlobalMatrix() const
{
	return m_matGlobal;
}

const Vector3& CEffectInstance::GetMeshScale() const
{
	return m_v3MeshScale;
}

void CEffectInstance::SetMeshScale(const Vector3& c_pv3MeshScale)
{
	m_v3MeshScale = c_pv3MeshScale;

	for (CEffectMeshInstance* meshInstance : m_MeshInstanceVector)
		meshInstance->SetScale(c_pv3MeshScale);
}
#endif