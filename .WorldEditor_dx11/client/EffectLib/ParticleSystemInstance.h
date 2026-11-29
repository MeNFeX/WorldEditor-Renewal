#pragma once

#include "EffectElementBaseInstance.h"
#include "ParticleInstance.h"
#include "ParticleProperty.h"

#include "../eterlib/GrpScreen.h"
#include "../eterlib/StateManager.h"
#include "../eterLib/GrpImageInstance.h"
#include "../eterLib/ShaderManager.h"
#include "EmitterProperty.h"

class CParticleSystemInstance : public CEffectElementBaseInstance
{
	public:
		static void DestroySystem();

		static CParticleSystemInstance* New();
		static void Delete(CParticleSystemInstance* pkData);

		static CDynamicPool<CParticleSystemInstance>	ms_kPool;

	public:
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		DWORD m_dwSkillColor;
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
		bool m_bEffectColorMask; // use EFFECT_OVERRIDE (op 13) instead of SKILL_OVERRIDE
#endif
#endif
		template <typename T>
		inline void ForEachParticleRendering(T & FunObj)
		{
			DWORD dwFrameIndex;
			for(dwFrameIndex=0; dwFrameIndex<m_kVct_pkImgInst.size(); dwFrameIndex++)
			{
				STATEMANAGER.SetTexture(0, m_kVct_pkImgInst[dwFrameIndex]->GetTextureReference().GetD3DTexture());
				TParticleInstanceList::iterator itor = m_ParticleInstanceListVector[dwFrameIndex].begin();
				for (; itor != m_ParticleInstanceListVector[dwFrameIndex].end(); ++itor)
				{
#ifdef ENABLE_WIKI
					if (m_pParticleProperty->m_bEnableFrustum
						&& !InFrustum(*itor) && !m_wikiIgnoreFrustum && !m_ignoreFrustum)
#else
					if (m_pParticleProperty->m_bEnableFrustum
						&& !InFrustum(*itor) && !m_ignoreFrustum)
#endif
						continue;

					if (dwFrameIndex < m_pParticleProperty->m_ImageVectorScale.size())
					{
						const auto scale = m_pParticleProperty->m_ImageVectorScale[dwFrameIndex];
						CParticleInstance* particle = *itor;
						particle->SetScale(particle->m_v2Scale.x * scale.first, particle->m_v2Scale.y * scale.second);
					}

					FunObj(*itor);
				}
			}
		}

		CParticleSystemInstance();
		virtual ~CParticleSystemInstance();

		void OnSetDataPointer(CEffectElementBase * pElement);

		void CreateParticles(float fElapsedTime);

		inline bool InFrustum(CParticleInstance * pInstance)
		{
			if (m_pParticleProperty->m_bAttachFlag)
				return CScreen::GetFrustum().ViewVolumeTest(Vector3d(
					pInstance->m_v3Position.x + mc_pmatLocal->_41,
					pInstance->m_v3Position.y + mc_pmatLocal->_42,
					pInstance->m_v3Position.z + mc_pmatLocal->_43
					),pInstance->GetRadiusApproximation())!=VS_OUTSIDE;
			else
				return CScreen::GetFrustum().ViewVolumeTest(Vector3d(pInstance->m_v3Position.x,pInstance->m_v3Position.y,pInstance->m_v3Position.z),pInstance->GetRadiusApproximation())!=VS_OUTSIDE;
		}

		DWORD GetEmissionCount();

		// Live particle → ground samples. outDir[i*2]=dirXY, outAlong/Across[i], outZ[i]
		int CollectGlowGroundSamples(
			float* outXY, float* outZ, float* outRGB, float* outIntensity,
			float* outDir, float* outAlong, float* outAcross, int maxSamples,
			bool bRequireSkillMotion);

		struct ParticleBatchEntry
		{
			TPTVertex verts[4];
			DWORD dwColor;
		};
		static std::vector<ParticleBatchEntry> ms_BatchBuffer;
		static std::vector<ParticleGPUInput> ms_csInputBuffer;

		void RenderBatched(const Matrix* pAttachMatrix, int facesPerParticle, const float fRotations[]);
		void FlushParticleBatch();
		void ContributeToBatch();
		void ContributeToBatchCPU(); // fallback when GPU CS unavailable

		// Parallel batch collection (EffectManager::Render). While a worker thread
		// has a sink bound, ContributeToBatch writes into it instead of the shared
		// CShaderManager buckets. The main thread merges sinks in list order, so
		// particle order inside every bucket equals the old serial order.
		struct SBatchSink
		{
			std::unordered_map<CShaderManager::ParticleBatchKey, std::vector<ParticleGPUInput>, CShaderManager::ParticleBatchKeyHash> buckets;
			std::vector<CShaderManager::ParticleBatchKey> keyOrder;
			std::vector<CParticleSystemInstance*> deferred; // texture not uploaded yet → main thread
			UINT psis = 0;
			UINT particles = 0;

			std::vector<ParticleGPUInput>& Bucket(const CShaderManager::ParticleBatchKey& key)
			{
				std::vector<ParticleGPUInput>& b = buckets[key];
				if (b.empty())
					keyOrder.push_back(key); // duplicates are harmless: merge clears the source
				return b;
			}
			void Reset()
			{
				// Merge already emptied every touched bucket; only walk the
				// touched keys and drop the map once stale keys pile up.
				if (buckets.size() > 192)
					buckets.clear();
				else
					for (const CShaderManager::ParticleBatchKey& k : keyOrder)
					{
						auto it = buckets.find(k);
						if (it != buckets.end())
							it->second.clear();
					}
				keyOrder.clear();
				deferred.clear();
				psis = 0;
				particles = 0;
			}
		};
		static thread_local SBatchSink* tls_pBatchSink;
		void RenderBatchedCS(const Matrix* pAttachMatrix, int facesPerParticle, const float fRotations[]);

		// Attached FX sim-share: borrow donor particle lists (render with THIS attach matrix).
		void BindSimSource(CParticleSystemInstance* pSource) { m_pSimSource = pSource; }
		void UnbindSimSource() { m_pSimSource = nullptr; }
		CParticleSystemInstance* GetSimSource() const { return m_pSimSource; }
		bool IsSimFollower() const { return m_pSimSource != nullptr; }
		// World-baked shared clouds use the donor's positions. Frustum on those
		// positions would hide every follower that is not standing on the donor.
		bool UsesSharedWorldCloud() const
		{
			return m_pSimSource && m_pParticleProperty && !m_pParticleProperty->m_bAttachFlag;
		}
		// Only bone-attached looping particles may share a donor sim.
		// World-baked (non-attach) particles keep the path the DONOR walked: the
		// render remap (follower * inv(donor)) pasted that trail onto every follower,
		// so standing mobs showed streaks / fire blobs that followed someone else.
		// Motion-event re-trigger of a one-shot emitter: rewind the emission cycle
		// in place. Live particles keep aging; MaxEmissionCount still caps them, so a
		// re-hit mob shows ONE flame body instead of N additive copies.
		void RestartOneShotCycle()
		{
			if (m_pSimSource || !m_pEmitterProperty || m_pEmitterProperty->isCycleLoop())
				return;
			if (!m_bStart)
				return; // still in its start delay: nothing emitted yet
			m_fLocalTime = 0.0f;
			m_iLoopCount = m_pEmitterProperty->GetLoopCount();
		}
		bool CanShareAttachedSim() const
		{
			if (!m_pParticleProperty || !m_pEmitterProperty || !m_pEmitterProperty->isCycleLoop())
				return false;
			return m_pParticleProperty->m_bAttachFlag != FALSE;
		}

	protected:
		void OnInitialize();
		void OnDestroy();

		bool OnUpdate(float fElapsedTime);
		void OnRender();

	protected:
		float m_fEmissionResidue;

		DWORD m_dwCurrentEmissionCount;
		int	m_iLoopCount;

		// ATH64 v100: vector instead of std::list — no heap node per particle (malloc/free
		// per emit/death) and one pointer chase less per particle in Update/Contribute.
		// Order is preserved exactly (see OnUpdate: stable in-place compaction).
		typedef std::vector<CParticleInstance*> TParticleInstanceList;
		typedef std::vector<TParticleInstanceList> TParticleInstanceListVector;
		TParticleInstanceListVector m_ParticleInstanceListVector;

		typedef std::vector<CGraphicImageInstance*> TImageInstanceVector;
		TImageInstanceVector m_kVct_pkImgInst;

		CParticleSystemData * m_pData;

		CParticleProperty * m_pParticleProperty;
		CEmitterProperty * m_pEmitterProperty;

		CParticleSystemInstance* m_pSimSource;
};
