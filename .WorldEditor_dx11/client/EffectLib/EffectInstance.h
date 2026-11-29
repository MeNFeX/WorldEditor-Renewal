#pragma once

#include "../eterlib/GrpObjectInstance.h"
#include "../eterlib/Pool.h"
#include "../AudioLib/Type.h"

#include "EffectElementBaseInstance.h"
#include "EffectData.h"
#include "EffectMeshInstance.h"
#include "ParticleSystemInstance.h"
#include "SimpleLightInstance.h"

#include "../UserInterface/Locale_inc.h"

class CEffectInstance : public CGraphicObjectInstance
{
	public:
 		typedef std::vector<CEffectElementBaseInstance*> TEffectElementInstanceVector;

		enum
		{
			ID = EFFECT_OBJECT
		};
		int GetType() const
		{
			return CEffectInstance::ID;
		}

		bool GetBoundingSphere(Vector3 & v3Center, float & fRadius);
		// Glow lighting reflection: tint from skill color (or default pink)
		bool GetGlowTint(float& r, float& g, float& b) const;
		const std::vector<CParticleSystemInstance*>& GetParticleSystems() const { return m_ParticleInstanceVector; }

		static void DestroySystem();

		static CEffectInstance* New();
		static void Delete(CEffectInstance* pkEftInst);

		static void ResetRenderingEffectCount();
		static int GetRenderingEffectCount();

		CEffectInstance();
		virtual ~CEffectInstance();

		bool LessRenderOrder(CEffectInstance* pkEftInst);

		// Parallel batched render (EffectManager::Render, ms_bBatchRenderState only).
		// Phase 1 (worker, sink bound): particle systems only. Returns isShow().
		// Phase 2 (main thread, list order): meshes + rendered-effect counter.
		bool RenderBatchedParticlesOnly();
		void FinishBatchedRender();

#ifdef ENABLE_SKILL_COLOR_SYSTEM
		void SetEffectDataPointer(CEffectData* pEffectData, DWORD* dwSkillColor = NULL, DWORD EffectID = 0, bool bEffectColorMask = false);
#else
		void SetEffectDataPointer(CEffectData* pEffectData);
#endif

		void Clear();
		BOOL isAlive();
		// Same MSE re-attached on the same bone by a motion event (mob hit/attack):
		// rewind one-shot emitters instead of stacking a new additive instance.
		void RestartOneShotEmitters();
		void SetActive();
		void SetDeactive();
		void SetGlobalMatrix(const Matrix & c_rmatGlobal);

#ifdef USE_EFFECTS_LOD
        bool IsHiddenByLod();
        void SetLodShow();
        void SetHiddenByLod();
        void UpdateLODLevel();
#endif

		void SetAttachedEffect(bool bAttached) { m_bAttachedEffect = bAttached; }
	bool IsAttachedEffect() const { return m_bAttachedEffect; }
		// Used by FX parallel update (light owners must update serially): always available.
		int GetLiveLightCount() const { return (int)m_LightInstanceVector.size(); }
#if defined(AMERIA_DETAIL_SCENE_LOG) && AMERIA_DETAIL_SCENE_LOG
		int GetLiveParticleCount() const { return (int)m_ParticleInstanceVector.size(); }
		int GetLiveMeshCount() const { return (int)m_MeshInstanceVector.size(); }
#endif

#if ENABLE_ATTACHED_FX_SIM_SHARE
		void SetEffectDataCRC(DWORD dwCRC) { m_dwEffectDataCRC = dwCRC; }
		DWORD GetEffectDataCRC() const { return m_dwEffectDataCRC; }
		DWORD BuildSimShareKey() const;
		// Share key cached per instance: BuildSimShareKey walks every PSI/mesh
		// tint each call (~3k attached FX/frame at 500 PCs = U.group 0.7-0.8 ms).
		// Refreshed every 32 sim frames, so a later skill-color change still
		// regroups the effect within ~0.5 s.
		DWORD GetSimShareKeyCached() const
		{
			if (m_dwSimShareKeyFrame == 0xFFFFFFFFu || (m_dwFrame - m_dwSimShareKeyFrame) >= 32u)
			{
				m_dwSimShareKeyCache = BuildSimShareKey();
				m_dwSimShareKeyFrame = m_dwFrame;
			}
			return m_dwSimShareKeyCache;
		}
		mutable DWORD m_dwSimShareKeyCache = 0;
		mutable DWORD m_dwSimShareKeyFrame = 0xFFFFFFFFu;
		bool CanShareAttachedSim() const;
		void SetSimDonor(CEffectInstance* pDonor);
		void ClearSimDonor();
		CEffectInstance* GetSimDonor() const { return m_pSimDonor; }
		// Followers currently pointing at this donor. Destroy only has to walk the
		// whole instance map to unlink followers when this is > 0.
		DWORD GetSimFollowerCount() const { return m_dwSimFollowers; }
		// Per-update "already simulated via share group" mark (replaces a per-frame
		// unordered_set of ~2000 pointers = 2000 heap nodes every frame).
		void SetShareStamp(DWORD dw) { m_dwShareStamp = dw; }
		DWORD GetShareStamp() const { return m_dwShareStamp; }
		void UpdateAsSimFollower();
		void UpdateAsTransformOnly();
		// True after a few full Updates — safe to join sim-share as follower.
		bool IsSimShareWarmedUp() const { return m_dwFrame >= 3; }
#endif

		// Static map/area property FX (.mse on map) — cheaper update/render path.
		void SetMapPropEffect(bool bMapProp) { m_bMapPropEffect = bMapProp; }
		bool IsMapPropEffect() const { return m_bMapPropEffect; }

		// Gathering flies (FLY_EXP etc.): must draw over mob mesh — Z-test hides yellow bubble.
		void SetIgnoreDepthTest(bool bIgnore) { m_bIgnoreDepthTest = bIgnore; }
		bool IsIgnoreDepthTest() const { return m_bIgnoreDepthTest; }

		void OnUpdate();
		void OnRender();
		void OnBlendRender() {} // Not used
		void OnRenderToShadowMap() {} // Not used
		void OnRenderShadow() {} // Not used
		void OnRenderPCBlocker() {} // Not used
	protected:
		float m_fParticleScale;

	public:
		void SetParticleScale(float fParticleScale) { m_fParticleScale = fParticleScale; }
		float GetParticleScale() { return m_fParticleScale; }

	protected:
		void					__Initialize();

#ifdef ENABLE_SKILL_COLOR_SYSTEM
		void					__SetParticleData(CParticleSystemData * pData, DWORD dwSkillColor = 0, bool bEffectColorMask = false);
		void					__SetMeshData(CEffectMeshScript * pMesh, DWORD dwSkillColor = 0, bool bEffectColorMask = false);
#else
		void					__SetParticleData(CParticleSystemData * pData);
		void					__SetMeshData(CEffectMeshScript * pMesh);
#endif
		void					__SetLightData(CLightData * pData);

		virtual void			OnUpdateCollisionData(const CStaticCollisionDataVector * pscdVector) {} // Not used
		virtual void			OnUpdateHeighInstance(CAttributeInstance * pAttributeInstance) {}
		virtual bool			OnGetObjectHeight(float fX, float fY, float * pfHeight) { return false; }

	protected:
		BOOL					m_isAlive;
		DWORD					m_dwFrame;
		Matrix				m_matGlobal;

		CEffectData * m_pkEftData;

 		std::vector<CParticleSystemInstance*>	m_ParticleInstanceVector;
		std::vector<CEffectMeshInstance*>		m_MeshInstanceVector;
		std::vector<CLightInstance*>			m_LightInstanceVector;

		NSound::TSoundInstanceVector *	m_pSoundInstanceVector;

		float m_fBoundingSphereRadius;
		Vector3 m_v3BoundingSpherePosition;

		float m_fLastTime;
		DWORD m_dwLastSimUpdateFrame;
		bool m_bAttachedEffect;
		bool m_bIgnoreDepthTest;
		bool m_bMapPropEffect;
#if ENABLE_ATTACHED_FX_SIM_SHARE
		DWORD m_dwEffectDataCRC;
		CEffectInstance* m_pSimDonor;
		DWORD m_dwSimFollowers;
		DWORD m_dwShareStamp;
#endif

	public:
		static CDynamicPool<CEffectInstance>	ms_kPool;
		static int ms_iRenderingEffectCount;
		static bool ms_bBatchRenderState;

#if defined(__BL_BATTLE_ROYALE__)
	public:
		const Matrix& GetGlobalMatrix() const;
		const Vector3& GetMeshScale() const;
		void SetMeshScale(const Vector3& c_pv3MeshScale);

	protected:
		Vector3 m_v3MeshScale;
#endif

	protected:
		bool m_ignoreFrustum;

		struct FEffectFrustum
		{
			bool ignoreFrustum;
			FEffectFrustum(bool igno)
				: ignoreFrustum(igno)
			{
			}
			void operator () (CEffectElementBaseInstance * pInstance)
			{
				pInstance->SetIgnoreFrustum(ignoreFrustum);
			}
		};

	public:
		bool IsIgnoreFrustum() const { return m_ignoreFrustum; }

		void SetIgnoreFrustum(bool frustum)
		{
			m_ignoreFrustum = frustum;
			FEffectFrustum f2(m_ignoreFrustum);
			std::for_each(m_ParticleInstanceVector.begin(), m_ParticleInstanceVector.end(), f2);
			std::for_each(m_MeshInstanceVector.begin(), m_MeshInstanceVector.end(), f2);
			std::for_each(m_LightInstanceVector.begin(), m_LightInstanceVector.end(), f2);
		}

		CEffectData* GetEffectData() const { return m_pkEftData; }
		const char* GetEffectFileName() const
		{
			return (m_pkEftData && m_pkEftData->GetFileName()) ? m_pkEftData->GetFileName() : "(null)";
		}
		// Used by EffectManager to cull attached FX starved of Update (frozen hit flares).
		float GetLastUpdateSecond() const { return m_fLastTime; }
		// True if EffectManager::Update selected this instance for sim this frame.
		bool IsSimulatedThisUpdateFrame() const;
#ifdef ENABLE_WIKI
public:
	bool IsWikiIgnoreFrustum() const { return m_wikiIgnoreFrustum; }

	void SetWikiIgnoreFrustum(bool flag)
	{
		m_wikiIgnoreFrustum = flag;

		FWikiEffectFrustum f2(m_wikiIgnoreFrustum);
		std::for_each(m_ParticleInstanceVector.begin(), m_ParticleInstanceVector.end(), f2);
		std::for_each(m_MeshInstanceVector.begin(), m_MeshInstanceVector.end(), f2);
		std::for_each(m_LightInstanceVector.begin(), m_LightInstanceVector.end(), f2);
	}

protected:
	struct FWikiEffectFrustum
	{
		FWikiEffectFrustum(bool igno) : wikiIgnoreFrustum(igno) {}

		void operator () (CEffectElementBaseInstance* pInstance)
		{
			pInstance->SetWikiIgnoreFrustum(wikiIgnoreFrustum);
		}

		bool wikiIgnoreFrustum;
	};

	bool m_wikiIgnoreFrustum;
#endif
};
