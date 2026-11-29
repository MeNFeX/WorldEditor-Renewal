#include "StdAfx.h"
#include "../eterBase/Random.h"
#include "../eterLib/ShaderManager.h"
#include "../eterLib/ShaderInit.h"
#include "../eterLib/GrpBase.h"
#include "../eterLib/GrpImage.h"
#include "../eterLib/GrpImageInstance.h"
#include "ParticleSystemData.h"
#include "ParticleSystemInstance.h"
#include "ParticleInstance.h"
#include "EffectInstance.h"
#include "EffectParticlePoolLock.h"
#include "GpuParticlePool.h"

#include <algorithm>

extern void BeginParticleShaderRender();
extern void EndParticleShaderRender();

// Sim-share followers read donor particle instances. Re-tint with THIS PSI's
// skill/effect color so a cyan donor cannot paint a magenta follower.
static DWORD __BakeParticleDrawColor(const CParticleInstance* pInstance, DWORD dwPsiSkillColor)
{
	if (!pInstance)
		return 0xFFFFFFFF;
	const DWORD baseDw = pInstance->GetBaseColorDw();
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	if (dwPsiSkillColor != 0 && dwPsiSkillColor != 99999999)
	{
		Color sk(dwPsiSkillColor);
		Color base(baseDw);
		sk.a = base.a;
		return (DWORD)sk;
	}
#endif
	return baseDw;
}

CDynamicPool<CParticleSystemInstance>	CParticleSystemInstance::ms_kPool;
std::vector<CParticleSystemInstance::ParticleBatchEntry> CParticleSystemInstance::ms_BatchBuffer;
std::vector<ParticleGPUInput> CParticleSystemInstance::ms_csInputBuffer;
thread_local CParticleSystemInstance::SBatchSink* CParticleSystemInstance::tls_pBatchSink = nullptr;

using namespace NEffectUpdateDecorator;

void CParticleSystemInstance::DestroySystem()
{
	ms_kPool.Destroy();
	ms_BatchBuffer.clear();
	ms_BatchBuffer.shrink_to_fit();
	ms_csInputBuffer.clear();
	ms_csInputBuffer.shrink_to_fit();

	// Shutdown GPU particle pool
	CGpuParticlePool::Instance().Shutdown();

	CParticleInstance::DestroySystem();
}

CParticleSystemInstance* CParticleSystemInstance::New()
{
	CEffectParticlePoolLock lock;
	return ms_kPool.Alloc();
}

void CParticleSystemInstance::Delete(CParticleSystemInstance* pkPSInst)
{
	pkPSInst->Destroy();
	CEffectParticlePoolLock lock;
	ms_kPool.Free(pkPSInst);
}

DWORD CParticleSystemInstance::GetEmissionCount()
{
	return m_dwCurrentEmissionCount;
}

int CParticleSystemInstance::CollectGlowGroundSamples(
	float* outXY, float* outZ, float* outRGB, float* outIntensity,
	float* outDir, float* outAlong, float* outAcross, int maxSamples,
	bool bRequireSkillMotion)
{
	if (!outXY || !outZ || !outRGB || !outIntensity || !outDir || !outAlong || !outAcross || maxSamples <= 0)
		return 0;
	if (!m_isActive || !m_pParticleProperty)
		return 0;

	const bool bAttach = (m_pParticleProperty->m_bAttachFlag != FALSE) && (mc_pmatLocal != NULL);

	// Default skill axis from attach matrix (billboard along skill bone / slash)
	float defDirX = 1.0f, defDirY = 0.0f;
	if (bAttach)
	{
		Vector3 axis(0.0f, 1.0f, 0.0f); // local forward
		Vec3TransformNormal(&axis, &axis, mc_pmatLocal);
		const float al = sqrtf(axis.x * axis.x + axis.y * axis.y);
		if (al > 1e-3f)
		{
			defDirX = axis.x / al;
			defDirY = axis.y / al;
		}
	}

	int n = 0;
	int visited = 0;
	int stride = 1;

	for (DWORD dwFrame = 0; dwFrame < m_ParticleInstanceListVector.size() && n < maxSamples; ++dwFrame)
	{
		TParticleInstanceList& lst = m_ParticleInstanceListVector[dwFrame];
		for (TParticleInstanceList::iterator it = lst.begin(); it != lst.end() && n < maxSamples; ++it)
		{
			CParticleInstance* p = *it;
			if (!p)
				continue;
			++visited;
			if (((visited - 1) % stride) != 0)
				continue;

			float pr = 1.0f, pg = 1.0f, pb = 1.0f, pa = 1.0f;
#ifdef ENABLE_SKILL_COLOR_SYSTEM
			if (m_dwSkillColor != 0 && m_dwSkillColor != 99999999)
			{
				Color sc(m_dwSkillColor);
				pr = sc.r; pg = sc.g; pb = sc.b;
			}
			if (p->m_dwSkillColor != 0 && p->m_dwSkillColor != 99999999)
			{
				Color sc(p->m_dwSkillColor);
				pr = sc.r; pg = sc.g; pb = sc.b;
			}
#endif
#ifdef WORLD_EDITOR
			pa = p->m_Color.a;
#ifdef ENABLE_SKILL_COLOR_SYSTEM
			if (m_dwSkillColor == 0 || m_dwSkillColor == 99999999)
#endif
			{
				pr = p->m_Color.r; pg = p->m_Color.g; pb = p->m_Color.b;
			}
#else
			{
				Color base(p->m_dcColor.m_dwColor);
				pa = base.a;
#ifdef ENABLE_SKILL_COLOR_SYSTEM
				if (m_dwSkillColor == 0 || m_dwSkillColor == 99999999)
				{
					if (p->m_dwSkillColor == 0 || p->m_dwSkillColor == 99999999)
					{
						pr = base.r; pg = base.g; pb = base.b;
					}
				}
#else
				pr = base.r; pg = base.g; pb = base.b;
#endif
			}
#endif
			if (pa < 0.10f)
				continue;

			// Skip idle sparks (armor/weapon glitter) — need real motion or bigger skill particle
			Vector3 world = p->m_v3Position;
			Vector3 last = p->m_v3LastPosition;
			if (bAttach)
			{
				Vec3TransformCoord(&world, &p->m_v3Position, mc_pmatLocal);
				Vec3TransformCoord(&last, &p->m_v3LastPosition, mc_pmatLocal);
			}

			float moveX = world.x - last.x;
			float moveY = world.y - last.y;
			float moveZ = world.z - last.z;
			const float moveLen = sqrtf(moveX * moveX + moveY * moveY + moveZ * moveZ);
			const float sizeX = p->m_v2HalfSize.x * p->m_v2Scale.x;
			const float sizeY = p->m_v2HalfSize.y * p->m_v2Scale.y;
			const float size = max(sizeX, sizeY);

			// Tiny static / slow particles = underfoot idle light — reject
			const float minMove = bRequireSkillMotion ? 14.0f : 6.0f;
			const float minSize = bRequireSkillMotion ? 28.0f : 35.0f;
			if (moveLen < minMove && size < minSize)
				continue;
			if (bRequireSkillMotion && moveLen < 8.0f)
				continue;
			// Near-white glitter without skill color on particle
#ifdef ENABLE_SKILL_COLOR_SYSTEM
			const bool partHasSkill = (p->m_dwSkillColor != 0 && p->m_dwSkillColor != 99999999)
				|| (m_dwSkillColor != 0 && m_dwSkillColor != 99999999);
#else
			const bool partHasSkill = false;
#endif
			if (!partHasSkill && pr > 0.82f && pg > 0.82f && pb > 0.82f)
				continue;

			// World lock on XY — NO sun/camera projection (fixes "walks with camera")
			const float gx = world.x;
			const float gy = world.y;

			// Billboard / orient along skill motion on ground
			float dirX = moveX;
			float dirY = moveY;
			float dlen = sqrtf(dirX * dirX + dirY * dirY);
			if (dlen < 2.0f)
			{
				dirX = defDirX;
				dirY = defDirY;
				dlen = 1.0f;
			}
			else
			{
				dirX /= dlen;
				dirY /= dlen;
			}

			// Thin skill footprint (not a fat underfoot disc)
			float halfAcross = size * 0.28f;
			if (halfAcross < 5.0f)
				halfAcross = 5.0f;
			else if (halfAcross > 22.0f)
				halfAcross = 22.0f;

			float halfAlong = size * 1.15f + dlen * 0.45f + fabsf(moveZ) * 0.25f;
			if (halfAlong < halfAcross * 2.4f)
				halfAlong = halfAcross * 2.4f;
			else if (halfAlong > 95.0f)
				halfAlong = 95.0f;

			float intens = 0.58f * pa;

			outXY[n * 2 + 0] = gx;
			outXY[n * 2 + 1] = gy;
			outZ[n] = world.z;
			outRGB[n * 3 + 0] = pr;
			outRGB[n * 3 + 1] = pg;
			outRGB[n * 3 + 2] = pb;
			outIntensity[n] = intens;
			outDir[n * 2 + 0] = dirX;
			outDir[n * 2 + 1] = dirY;
			outAlong[n] = halfAlong;
			outAcross[n] = halfAcross;
			++n;

			if (n == maxSamples / 2 && stride == 1 && visited > maxSamples)
				stride = 2;
		}
	}
	return n;
}

void CParticleSystemInstance::CreateParticles(float fElapsedTime)
{
	float fEmissionCount;
	m_pEmitterProperty->GetEmissionCountPerSecond(m_fLocalTime, &fEmissionCount);

	float fCreatingValue = fEmissionCount * (fElapsedTime / 1.0f) + m_fEmissionResidue;
	int iCreatingCount = int(fCreatingValue);
	m_fEmissionResidue = fCreatingValue - iCreatingCount;

	int icurEmissionCount = GetEmissionCount();
	int iMaxEmissionCount = int(m_pEmitterProperty->GetMaxEmissionCount());
	int iNextEmissionCount = int(icurEmissionCount + iCreatingCount);
	iCreatingCount -= max(0, iNextEmissionCount - iMaxEmissionCount);

	float fLifeTime = 0.0f;
	float fEmittingSize = 0.0f;
	Vector3 _v3TimePosition;
	Vector3 _v3Velocity;
	float fVelocity = 0.0f;
	Vector2 v2HalfSize;
	float fLieRotation = 0;
	if (iCreatingCount)
	{
		m_pEmitterProperty->GetParticleLifeTime(m_fLocalTime, &fLifeTime);
		if (fLifeTime==0.0f)
		{
			return;
		}

		m_pEmitterProperty->GetEmittingSize(m_fLocalTime, &fEmittingSize);

		m_pData->GetPosition(m_fLocalTime, _v3TimePosition);

		m_pEmitterProperty->GetEmittingDirectionX(m_fLocalTime, &_v3Velocity.x);
		m_pEmitterProperty->GetEmittingDirectionY(m_fLocalTime, &_v3Velocity.y);
		m_pEmitterProperty->GetEmittingDirectionZ(m_fLocalTime, &_v3Velocity.z);

		m_pEmitterProperty->GetEmittingVelocity(m_fLocalTime, &fVelocity);

		m_pEmitterProperty->GetParticleSizeX(m_fLocalTime, &v2HalfSize.x);
		m_pEmitterProperty->GetParticleSizeY(m_fLocalTime, &v2HalfSize.y);

		if (BILLBOARD_TYPE_LIE == m_pParticleProperty->m_byBillboardType && mc_pmatLocal)
		{
			float fsx = mc_pmatLocal->_32;
			float fcx = sqrtf(1.0f - fsx * fsx);

			if (fcx >= 0.00001f)
				fLieRotation = ToDegree(atan2f(-mc_pmatLocal->_12, mc_pmatLocal->_22));
		}

	}

	CParticleInstance * pFirstInstance = 0;

	for (int i = 0; i < iCreatingCount; ++i)
	{
		CParticleInstance * pInstance;

		pInstance = CParticleInstance::New();
		pInstance->m_pParticleProperty = m_pParticleProperty;
		pInstance->m_pEmitterProperty = m_pEmitterProperty;
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		pInstance->m_dwSkillColor = m_dwSkillColor;
#endif

		// LifeTime
		pInstance->m_fLifeTime = fLifeTime;
		pInstance->m_fLastLifeTime = fLifeTime;

		// Position
		switch (m_pEmitterProperty->GetEmitterShape())
		{
			case CEmitterProperty::EMITTER_SHAPE_POINT:
				pInstance->m_v3Position.x = 0.0f;
				pInstance->m_v3Position.y = 0.0f;
				pInstance->m_v3Position.z = 0.0f;
				break;

			case CEmitterProperty::EMITTER_SHAPE_ELLIPSE:
				pInstance->m_v3Position.x = frandom(-500.0f, 500.0f);
				pInstance->m_v3Position.y = frandom(-500.0f, 500.0f);
				pInstance->m_v3Position.z = 0.0f;
				Vec3Normalize(&pInstance->m_v3Position, &pInstance->m_v3Position);

				if (m_pEmitterProperty->isEmitFromEdge())
				{
					pInstance->m_v3Position *= (m_pEmitterProperty->m_fEmittingRadius + fEmittingSize);
				}
				else
				{
					pInstance->m_v3Position *= (frandom(0.0f, m_pEmitterProperty->m_fEmittingRadius) + fEmittingSize);
				}
				break;

			case CEmitterProperty::EMITTER_SHAPE_SQUARE:
				pInstance->m_v3Position.x = (frandom(-m_pEmitterProperty->m_v3EmittingSize.x/2.0f, m_pEmitterProperty->m_v3EmittingSize.x/2.0f) + fEmittingSize);
				pInstance->m_v3Position.y = (frandom(-m_pEmitterProperty->m_v3EmittingSize.y/2.0f, m_pEmitterProperty->m_v3EmittingSize.y/2.0f) + fEmittingSize);
				pInstance->m_v3Position.z = (frandom(-m_pEmitterProperty->m_v3EmittingSize.z/2.0f, m_pEmitterProperty->m_v3EmittingSize.z/2.0f) + fEmittingSize);
				break;

			case CEmitterProperty::EMITTER_SHAPE_SPHERE:
				pInstance->m_v3Position.x = frandom(-500.0f, 500.0f);
				pInstance->m_v3Position.y = frandom(-500.0f, 500.0f);
				pInstance->m_v3Position.z = frandom(-500.0f, 500.0f);
				Vec3Normalize(&pInstance->m_v3Position, &pInstance->m_v3Position);

				if (m_pEmitterProperty->isEmitFromEdge())
				{
					pInstance->m_v3Position *= (m_pEmitterProperty->m_fEmittingRadius + fEmittingSize);
				}
				else
				{
					pInstance->m_v3Position *= (frandom(0.0f, m_pEmitterProperty->m_fEmittingRadius) + fEmittingSize);
				}
				break;
		}

		// Position
		Vector3 v3TimePosition=_v3TimePosition;

		pInstance->m_v3Position += v3TimePosition;

		if (mc_pmatLocal && !m_pParticleProperty->m_bAttachFlag)
		{
			Vec3TransformCoord(&pInstance->m_v3Position,&pInstance->m_v3Position,mc_pmatLocal);
			Vec3TransformCoord(&v3TimePosition, &v3TimePosition, mc_pmatLocal);
		}
		pInstance->m_v3StartPosition = v3TimePosition;

		// Direction & Velocity
		pInstance->m_v3Velocity.x = 0.0f;
		pInstance->m_v3Velocity.y = 0.0f;
		pInstance->m_v3Velocity.z = 0.0f;

		if (CEmitterProperty::EMITTER_ADVANCED_TYPE_INNER == m_pEmitterProperty->GetEmitterAdvancedType())
		{
			auto val = (pInstance->m_v3Position-v3TimePosition);
			Vec3Normalize(&pInstance->m_v3Velocity, &val);
			pInstance->m_v3Velocity *= -100.0f;
		}
		else if (CEmitterProperty::EMITTER_ADVANCED_TYPE_OUTER == m_pEmitterProperty->GetEmitterAdvancedType())
		{
			if (m_pEmitterProperty->GetEmitterShape() == CEmitterProperty::EMITTER_SHAPE_POINT)
			{
				pInstance->m_v3Velocity.x = frandom(-100.0f, 100.0f);
				pInstance->m_v3Velocity.y = frandom(-100.0f, 100.0f);
				pInstance->m_v3Velocity.z = frandom(-100.0f, 100.0f);
			}
			else
			{
				auto val = (pInstance->m_v3Position-v3TimePosition);
				Vec3Normalize(&pInstance->m_v3Velocity, &val);
				pInstance->m_v3Velocity *= 100.0f;
			}
		}

		Vector3 v3Velocity = _v3Velocity;
		if (mc_pmatLocal && !m_pParticleProperty->m_bAttachFlag)
		{
			Vec3TransformNormal(&v3Velocity, &v3Velocity, mc_pmatLocal);
		}

		pInstance->m_v3Velocity += v3Velocity;
		if (m_pEmitterProperty->m_v3EmittingDirection.x > 0.0f)
			pInstance->m_v3Velocity.x += frandom(-m_pEmitterProperty->m_v3EmittingDirection.x/2.0f, m_pEmitterProperty->m_v3EmittingDirection.x/2.0f) * 1000.0f;
		if (m_pEmitterProperty->m_v3EmittingDirection.y > 0.0f)
			pInstance->m_v3Velocity.y += frandom(-m_pEmitterProperty->m_v3EmittingDirection.y/2.0f, m_pEmitterProperty->m_v3EmittingDirection.y/2.0f) * 1000.0f;
		if (m_pEmitterProperty->m_v3EmittingDirection.z > 0.0f)
			pInstance->m_v3Velocity.z += frandom(-m_pEmitterProperty->m_v3EmittingDirection.z/2.0f, m_pEmitterProperty->m_v3EmittingDirection.z/2.0f) * 1000.0f;

		pInstance->m_v3Velocity *= fVelocity;

		// Size
		pInstance->m_v2HalfSize = v2HalfSize;

		// Rotation
		pInstance->m_fRotation = m_pParticleProperty->m_wRotationRandomStartingBegin;
		pInstance->m_fRotation = frandom(m_pParticleProperty->m_wRotationRandomStartingBegin,m_pParticleProperty->m_wRotationRandomStartingEnd);
		if (BILLBOARD_TYPE_LIE == m_pParticleProperty->m_byBillboardType && mc_pmatLocal)
		{
			pInstance->m_fRotation += fLieRotation;
		}

		// Texture Animation
		pInstance->m_byFrameIndex = 0;
		pInstance->m_byTextureAnimationType = m_pParticleProperty->GetTextureAnimationType();

		if (m_pParticleProperty->GetTextureAnimationFrameCount() > 1)
		{
			if (CParticleProperty::TEXTURE_ANIMATION_TYPE_RANDOM_DIRECTION == m_pParticleProperty->GetTextureAnimationType())
			{
				if (random() & 1)
				{
					pInstance->m_byFrameIndex = 0;
					pInstance->m_byTextureAnimationType = CParticleProperty::TEXTURE_ANIMATION_TYPE_CW;
				}
				else
				{
					pInstance->m_byFrameIndex = m_pParticleProperty->GetTextureAnimationFrameCount() - 1;
					pInstance->m_byTextureAnimationType = CParticleProperty::TEXTURE_ANIMATION_TYPE_CCW;
				}
			}
			if (m_pParticleProperty->m_bTexAniRandomStartFrameFlag)
			{
				pInstance->m_byFrameIndex = random_range(0,m_pParticleProperty->GetTextureAnimationFrameCount()-1);
			}
		}

		// Simple Update
		{
			pInstance->m_v3LastPosition = pInstance->m_v3Position - (pInstance->m_v3Velocity * fElapsedTime);
			pInstance->m_v2Scale.x = m_pParticleProperty->m_TimeEventScaleX.front().m_Value;
			pInstance->m_v2Scale.y= m_pParticleProperty->m_TimeEventScaleY.front().m_Value;
#ifdef WORLD_EDITOR
			pInstance->m_Color.r = m_pParticleProperty->m_TimeEventColorRed.front().m_Value;
			pInstance->m_Color.g = m_pParticleProperty->m_TimeEventColorGreen.front().m_Value;
			pInstance->m_Color.b = m_pParticleProperty->m_TimeEventColorBlue.front().m_Value;
			pInstance->m_Color.a = m_pParticleProperty->m_TimeEventAlpha.front().m_Value;
#else
			pInstance->m_dcColor = m_pParticleProperty->m_TimeEventColor.front().m_Value;
#endif
		}

		if (!pFirstInstance)
		{
			m_pData->BuildDecorator(pInstance);
			pFirstInstance = pInstance;
		}
		else
		{
			pInstance->m_pDecorator = pFirstInstance->m_pDecorator->Clone(pFirstInstance,pInstance);
		}

		m_ParticleInstanceListVector[pInstance->m_byFrameIndex].push_back(pInstance);
		m_dwCurrentEmissionCount++;
	}
}

bool CParticleSystemInstance::OnUpdate(float fElapsedTime)
{
	// Sim-share follower: donor owns emission/physics; we only render with our bone matrix.
	if (m_pSimSource)
		return m_pSimSource->isActive();

	bool bMakeParticle = true;

	/////

	if (m_fLocalTime >= m_pEmitterProperty->GetCycleLength())
	{
		if (m_pEmitterProperty->isCycleLoop() && --m_iLoopCount!=0)
		{
			if (m_iLoopCount<0)
				m_iLoopCount = 0;
			m_fLocalTime = m_fLocalTime - m_pEmitterProperty->GetCycleLength();
		}
		else
		{
			bMakeParticle = false;
			m_iLoopCount=1;
			if (GetEmissionCount()==0)
				return false;
		}
	}

	/////

	int dwFrameIndex;
	int dwFrameCount = m_pParticleProperty->GetTextureAnimationFrameCount();

	float fAngularVelocity;
	m_pEmitterProperty->GetEmittingAngularVelocity(m_fLocalTime,&fAngularVelocity);

	if (fAngularVelocity && !m_pParticleProperty->m_bAttachFlag)
	{
		auto val = Vector3(0.0f,0.0f,1.0f);
		Vec3TransformNormal(&m_pParticleProperty->m_v3ZAxis,&val,mc_pmatLocal);
	}

	for (dwFrameIndex = 0; dwFrameIndex < dwFrameCount; dwFrameIndex++)
	{
		// Stable in-place compaction == the old list erase loop: survivors keep their
		// order, dead ones are freed, frame-changed ones move (in order) to the pending
		// list [dwFrameCount + newFrame]. The outer vector is never resized here, so
		// `lst` stays valid while pending lists are appended.
		TParticleInstanceList& lst = m_ParticleInstanceListVector[dwFrameIndex];
		size_t w = 0;
		const size_t n = lst.size();
		for (size_t r = 0; r < n; ++r)
		{
			CParticleInstance * pInstance = lst[r];

			if (!pInstance->Update(fElapsedTime,fAngularVelocity))
			{
				pInstance->DeleteThis();
				m_dwCurrentEmissionCount--;
			}
			else if (pInstance->m_byFrameIndex != dwFrameIndex)
			{
				m_ParticleInstanceListVector[dwFrameCount+pInstance->m_byFrameIndex].push_back(pInstance);
			}
			else
			{
				lst[w++] = pInstance;
			}
		}
		lst.resize(w);
	}
	if (isActive() && bMakeParticle)
		CreateParticles(fElapsedTime);

	for (dwFrameIndex = 0; dwFrameIndex < dwFrameCount; ++dwFrameIndex)
	{
		// == list::splice(end, pending): append moved particles after new ones.
		TParticleInstanceList& pending = m_ParticleInstanceListVector[dwFrameIndex+dwFrameCount];
		if (!pending.empty())
		{
			TParticleInstanceList& dst = m_ParticleInstanceListVector[dwFrameIndex];
			dst.insert(dst.end(), pending.begin(), pending.end());
			pending.clear();
		}
	}

	return true;
}

//////////////////////////////////////////////////////////////////////////
// Batched Particle Rendering
//////////////////////////////////////////////////////////////////////////

void CParticleSystemInstance::RenderBatched(const Matrix* pAttachMatrix, int facesPerParticle, const float fRotations[])
{
	for (DWORD dwFrameIndex = 0; dwFrameIndex < m_kVct_pkImgInst.size(); dwFrameIndex++)
	{
		SHADERMANAGER.SetShaderResource(0, m_kVct_pkImgInst[dwFrameIndex]->GetTextureReference().GetD3DTexture());

		ms_BatchBuffer.clear();

		const TParticleInstanceListVector& lists =
			m_pSimSource ? m_pSimSource->m_ParticleInstanceListVector : m_ParticleInstanceListVector;
		if (dwFrameIndex >= lists.size())
			continue;

		TParticleInstanceList::const_iterator itor = lists[dwFrameIndex].begin();
		for (; itor != lists[dwFrameIndex].end(); ++itor)
		{
			CParticleInstance* pInstance = *itor;

#ifdef ENABLE_WIKI
			if (m_pParticleProperty->m_bEnableFrustum
				&& !UsesSharedWorldCloud()
				&& !InFrustum(pInstance) && !m_wikiIgnoreFrustum && !m_ignoreFrustum)
#else
			if (m_pParticleProperty->m_bEnableFrustum
				&& !UsesSharedWorldCloud()
				&& !InFrustum(pInstance) && !m_ignoreFrustum)
#endif
				continue;

			DWORD dwColor = __BakeParticleDrawColor(pInstance, m_dwSkillColor);

			for (int face = 0; face < facesPerParticle; face++)
			{
				if (fRotations[face] == 0.0f)
					pInstance->Transform(pAttachMatrix);
				else
					pInstance->Transform(pAttachMatrix, fRotations[face]);

				ParticleBatchEntry entry;
				memcpy(entry.verts, pInstance->GetParticleMeshPointer(), sizeof(TPTVertex) * 4);
				entry.dwColor = dwColor;
				ms_BatchBuffer.push_back(entry);
			}
		}

		FlushParticleBatch();
	}
}

void CParticleSystemInstance::FlushParticleBatch()
{
	if (ms_BatchBuffer.empty())
		return;

	static const UINT MAX_BATCH_QUADS = 512;

	std::stable_sort(ms_BatchBuffer.begin(), ms_BatchBuffer.end(),
		[](const ParticleBatchEntry& a, const ParticleBatchEntry& b) {
			return a.dwColor < b.dwColor;
		});

	size_t totalQuads = ms_BatchBuffer.size();
	size_t offset = 0;

	while (offset < totalQuads)
	{
		size_t chunkSize = totalQuads - offset;
		if (chunkSize > MAX_BATCH_QUADS)
			chunkSize = MAX_BATCH_QUADS;

		UINT dataBytes = (UINT)(chunkSize * 4 * sizeof(TPTVertex));

		// Map dynamic VB and copy all quad vertices contiguously
		CShaderManager::MappedDynamicVB mapped;
		if (!SHADERMANAGER.MapDynamicVB(dataBytes, mapped))
		{
			offset += chunkSize;
			continue;
		}

		TPTVertex* pDest = (TPTVertex*)mapped.pData;
		for (size_t i = 0; i < chunkSize; i++)
		{
			memcpy(pDest, ms_BatchBuffer[offset + i].verts, sizeof(TPTVertex) * 4);
			pDest += 4;
		}

		SHADERMANAGER.UnmapDynamicVB();
		SHADERMANAGER.AdvanceDynamicVBOffset(dataBytes);

		// Bind multi-rect index buffer
		CGraphicBase::SetDefaultIndexBuffer(CGraphicBase::DEFAULT_IB_FILL_RECT_MULTI);

		// Draw per color group
		UINT stride = sizeof(TPTVertex);
		UINT vbByteOffset = mapped.byteOffset;
		size_t groupStart = 0;
		DWORD currentColor = ms_BatchBuffer[offset].dwColor;

		for (size_t i = 1; i <= chunkSize; i++)
		{
			bool isEnd = (i == chunkSize);
			bool colorChanged = !isEnd && (ms_BatchBuffer[offset + i].dwColor != currentColor);

			if (isEnd || colorChanged)
			{
				UINT groupSize = (UINT)(i - groupStart);
				SHADERMANAGER.SetParticleColor(currentColor);
				SHADERMANAGER.DrawBatchedQuads(stride, vbByteOffset, (UINT)groupStart, groupSize);

				if (!isEnd)
				{
					groupStart = i;
					currentColor = ms_BatchBuffer[offset + i].dwColor;
				}
			}
		}

		offset += chunkSize;
	}
}

void CParticleSystemInstance::ContributeToBatch()
{
	SBatchSink* const pSink = tls_pBatchSink;
	if (pSink)
	{
		// Worker thread: never touch device / texture streaming here. A PSI whose
		// live frames are not uploaded yet goes back to the main thread intact.
		const TParticleInstanceListVector& preLists =
			m_pSimSource ? m_pSimSource->m_ParticleInstanceListVector : m_ParticleInstanceListVector;
		for (DWORD i = 0; i < m_kVct_pkImgInst.size(); ++i)
		{
			if (i >= preLists.size() || preLists[i].empty())
				continue;
			CGraphicImageInstance* pImgI = m_kVct_pkImgInst[i];
			CGraphicImage* pImg = pImgI ? pImgI->GetGraphicImagePointer() : nullptr;
			if (pImg && !pImg->GetTextureReference().GetD3DTexture())
			{
				pSink->deferred.push_back(this);
				return;
			}
		}
		++pSink->psis;
	}
	else
		SHADERMANAGER.StatsNotePSIContribution();

	// Determine face count + rotations like OnRender would
	int facesPerParticle = 1;
	float rotations[3] = { 0.0f, 0.0f, 0.0f };
	if (m_pParticleProperty->m_byBillboardType == BILLBOARD_TYPE_2FACE)
	{
		facesPerParticle = 2;
		rotations[0] = ToRadian(-30.0f);
		rotations[1] = ToRadian(30.0f);
	}
	else if (m_pParticleProperty->m_byBillboardType == BILLBOARD_TYPE_3FACE)
	{
		facesPerParticle = 3;
		rotations[0] = 0.0f;
		rotations[1] = ToRadian(-60.0f);
		rotations[2] = ToRadian(60.0f);
	}

	// World-space batch: no attach matrix in CS (0x20). Bake attach transform below.
	const UINT psiFlags = (UINT)m_pParticleProperty->m_byBillboardType
		| (m_pParticleProperty->m_bStretchFlag ? 0x10 : 0);
	const bool bAttach = m_pParticleProperty->m_bAttachFlag && mc_pmatLocal;
	// Sim-share + world-baked particles: remap donor cloud onto this bone/world matrix.
	Matrix matSimRemap;
	const Matrix* pSimRemap = nullptr;
	if (!bAttach && m_pSimSource && m_pSimSource->mc_pmatLocal && mc_pmatLocal)
	{
		Matrix invDonor;
		if (MatrixInverse(&invDonor, nullptr, m_pSimSource->mc_pmatLocal))
		{
			MatrixMultiply(&matSimRemap, mc_pmatLocal, &invDonor);
			pSimRemap = &matSimRemap;
		}
	}

	BYTE bySrcBlend = m_pParticleProperty->m_bySrcBlendType;
	BYTE byDestBlend = m_pParticleProperty->m_byDestBlendType;
	if (bySrcBlend == 12)
		bySrcBlend = BLEND_SRCALPHA;
	else if (bySrcBlend == 13)
		bySrcBlend = BLEND_INVSRCALPHA;
	else if (bySrcBlend < 1 || bySrcBlend > 11)
		bySrcBlend = BLEND_SRCALPHA;
	if (byDestBlend == 12)
		byDestBlend = BLEND_INVSRCALPHA;
	else if (byDestBlend == 13)
		byDestBlend = BLEND_SRCALPHA;
	else if (byDestBlend < 1 || byDestBlend > 11)
		byDestBlend = BLEND_ONE;

	BYTE byColorOp = m_pParticleProperty->m_byColorOperationType;
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	const bool bSkillOverride = IsSkillColorActive(m_dwSkillColor);
	if (bSkillOverride)
	{
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
		if (m_bEffectColorMask)
			byColorOp = PARTICLE_COLOROP_EFFECT_OVERRIDE;
		else
#endif
		if (SkillColorNeedsAlphaBlend(m_dwSkillColor))
			byColorOp = PARTICLE_COLOROP_SKILL_OVERRIDE;
		else
			byColorOp = PARTICLE_COLOROP_MODULATE;
	}
	// Only near-black needs alpha blend; forcing it on all colors kills additive glow.
	if (SkillColorNeedsAlphaBlend(m_dwSkillColor))
	{
		bySrcBlend = BLEND_SRCALPHA;
		byDestBlend = BLEND_INVSRCALPHA;
	}
#endif

	const TParticleInstanceListVector& lists =
		m_pSimSource ? m_pSimSource->m_ParticleInstanceListVector : m_ParticleInstanceListVector;
#ifdef ENABLE_WIKI
	const bool bFrustumTest = m_pParticleProperty->m_bEnableFrustum
		&& !UsesSharedWorldCloud() && !m_wikiIgnoreFrustum && !m_ignoreFrustum;
#else
	const bool bFrustumTest = m_pParticleProperty->m_bEnableFrustum
		&& !UsesSharedWorldCloud() && !m_ignoreFrustum;
#endif
	const BYTE byDepthTest = SHADERMANAGER.GetWorldParticleDepthTest() ? 1 : 0;

	for (DWORD dwFrameIndex = 0; dwFrameIndex < m_kVct_pkImgInst.size(); ++dwFrameIndex)
	{
		// Most texture-animation frames hold no live particles — skip before any
		// texture / batch-key work (was EnsureTextureReady + key build per frame).
		if (dwFrameIndex >= lists.size() || lists[dwFrameIndex].empty())
			continue;
		CGraphicImageInstance* pImgInst = m_kVct_pkImgInst[dwFrameIndex];
		if (!pImgInst)
			continue;
		if (!pSink)
		{
			CGraphicImage* pImage = pImgInst->GetGraphicImagePointer();
			if (pImage && !pImage->EnsureTextureReady())
				continue;
		}
		ID3D11ShaderResourceView* pTex = pImgInst->GetTextureReference().GetD3DTexture();
		if (!pTex)
			continue;

		CShaderManager::ParticleBatchKey key = {};
		key.pTexture = pTex;
		key.srcBlend = bySrcBlend;
		key.destBlend = byDestBlend;
		key.colorOp = byColorOp;
		key.facesPerParticle = (BYTE)facesPerParticle;
		key.stretchFlag = m_pParticleProperty->m_bStretchFlag ? 1 : 0;
		// Capture at enqueue — EffectInstance resets WorldParticleDepthTest(true)
		// before FlushParticleBatches, which used to force Z on FLY_EXP orbs.
		key.depthTest = byDepthTest;
		key.rot0 = rotations[0];
		key.rot1 = rotations[1];
		key.rot2 = rotations[2];

		std::vector<ParticleGPUInput>& bucket = pSink ? pSink->Bucket(key) : SHADERMANAGER.GetParticleBatchBucket(key);
		const size_t before = bucket.size();
		bucket.reserve(before + lists[dwFrameIndex].size());

		for (TParticleInstanceList::const_iterator itor = lists[dwFrameIndex].begin();
			itor != lists[dwFrameIndex].end(); ++itor)
		{
			CParticleInstance* pInstance = *itor;
			if (bFrustumTest && !InFrustum(pInstance))
				continue;

			ParticleGPUInput input = {};
			Vector3 vPos(pInstance->m_v3Position.x, pInstance->m_v3Position.y, pInstance->m_v3Position.z);
			Vector3 vLast(pInstance->m_v3LastPosition.x, pInstance->m_v3LastPosition.y, pInstance->m_v3LastPosition.z);
			if (bAttach)
			{
				Vec3TransformCoord(&vPos, &vPos, mc_pmatLocal);
				Vec3TransformCoord(&vLast, &vLast, mc_pmatLocal);
			}
			else if (pSimRemap)
			{
				Vec3TransformCoord(&vPos, &vPos, pSimRemap);
				Vec3TransformCoord(&vLast, &vLast, pSimRemap);
			}
			input.posX = vPos.x;
			input.posY = vPos.y;
			input.posZ = vPos.z;
			input.lastPosX = vLast.x;
			input.lastPosY = vLast.y;
			input.lastPosZ = vLast.z;
			input.halfW = pInstance->m_v2HalfSize.x;
			input.halfH = pInstance->m_v2HalfSize.y;
			input.scaleX = pInstance->m_v2Scale.x;
			input.scaleY = pInstance->m_v2Scale.y;
			input.rotation = ToRadian(pInstance->m_fRotation);
			input.color = __BakeParticleDrawColor(pInstance, m_dwSkillColor);
			input.flags = psiFlags;
			bucket.push_back(input);
		}
		if (pSink)
			pSink->particles += (UINT)(bucket.size() - before);
		else
			SHADERMANAGER.NoteParticlesBatched((UINT)(bucket.size() - before));
	}
}

void CParticleSystemInstance::ContributeToBatchCPU()
{
	// Same cross-PSI grouping as GPU path, but billboards are built with CPU Transform()
	// and pushed as world-space triangle lists into the effect-mesh batcher.
	SHADERMANAGER.StatsNotePSIContribution();

	int facesPerParticle = 1;
	float rotations[3] = { 0.0f, 0.0f, 0.0f };
	if (m_pParticleProperty->m_byBillboardType == BILLBOARD_TYPE_2FACE)
	{
		facesPerParticle = 2;
		rotations[0] = ToRadian(-30.0f);
		rotations[1] = ToRadian(30.0f);
	}
	else if (m_pParticleProperty->m_byBillboardType == BILLBOARD_TYPE_3FACE)
	{
		facesPerParticle = 3;
		rotations[0] = 0.0f;
		rotations[1] = ToRadian(-60.0f);
		rotations[2] = ToRadian(60.0f);
	}

	Matrix matSimRemapCpu;
	const Matrix* pAttachMatrix = m_pParticleProperty->m_bAttachFlag
		? reinterpret_cast<const Matrix*>(mc_pmatLocal) : NULL;
	if (!pAttachMatrix && m_pSimSource && m_pSimSource->mc_pmatLocal && mc_pmatLocal)
	{
		Matrix invDonor;
		if (MatrixInverse(&invDonor, nullptr, m_pSimSource->mc_pmatLocal))
		{
			MatrixMultiply(&matSimRemapCpu, mc_pmatLocal, &invDonor);
			pAttachMatrix = &matSimRemapCpu;
		}
	}

	BYTE bySrcBlend = m_pParticleProperty->m_bySrcBlendType;
	BYTE byDestBlend = m_pParticleProperty->m_byDestBlendType;
	if (bySrcBlend == 12)
		bySrcBlend = BLEND_SRCALPHA;
	else if (bySrcBlend == 13)
		bySrcBlend = BLEND_INVSRCALPHA;
	else if (bySrcBlend < 1 || bySrcBlend > 11)
		bySrcBlend = BLEND_SRCALPHA;
	if (byDestBlend == 12)
		byDestBlend = BLEND_INVSRCALPHA;
	else if (byDestBlend == 13)
		byDestBlend = BLEND_SRCALPHA;
	else if (byDestBlend < 1 || byDestBlend > 11)
		byDestBlend = BLEND_ONE;

	BYTE byColorOp = m_pParticleProperty->m_byColorOperationType;
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	const bool bSkillOverride = IsSkillColorActive(m_dwSkillColor);
	if (bSkillOverride)
	{
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
		if (m_bEffectColorMask)
			byColorOp = PARTICLE_COLOROP_EFFECT_OVERRIDE;
		else
#endif
		if (SkillColorNeedsAlphaBlend(m_dwSkillColor))
			byColorOp = PARTICLE_COLOROP_SKILL_OVERRIDE;
		else
			byColorOp = PARTICLE_COLOROP_MODULATE;
	}
	if (SkillColorNeedsAlphaBlend(m_dwSkillColor))
	{
		bySrcBlend = BLEND_SRCALPHA;
		byDestBlend = BLEND_INVSRCALPHA;
	}
#endif
	if (byColorOp == PARTICLE_COLOROP_SELECTARG2 || byColorOp == PARTICLE_COLOROP_DISABLE)
		byColorOp = PARTICLE_COLOROP_MODULATE;

	static std::vector<TPDTVertex> s_tris;
	UINT particleCount = 0;

	for (DWORD dwFrameIndex = 0; dwFrameIndex < m_kVct_pkImgInst.size(); ++dwFrameIndex)
	{
		CGraphicImageInstance* pImgInst = m_kVct_pkImgInst[dwFrameIndex];
		if (!pImgInst)
			continue;
		CGraphicImage* pImage = pImgInst->GetGraphicImagePointer();
		if (pImage && !pImage->EnsureTextureReady())
			continue;
		ID3D11ShaderResourceView* pTex = pImgInst->GetTextureReference().GetD3DTexture();
		if (!pTex)
			continue;

		CShaderManager::EffectMeshBatchKey key = {};
		key.effectKind = 0;
		key.pTexture = pTex;
		key.srcBlend = bySrcBlend;
		key.destBlend = byDestBlend;
		key.colorOp = byColorOp;
		key.depthTest = SHADERMANAGER.GetWorldParticleDepthTest() ? 1 : 0;

		s_tris.clear();
		const TParticleInstanceListVector& lists =
			m_pSimSource ? m_pSimSource->m_ParticleInstanceListVector : m_ParticleInstanceListVector;
		if (dwFrameIndex >= lists.size())
			continue;

		for (TParticleInstanceList::const_iterator itor = lists[dwFrameIndex].begin();
			itor != lists[dwFrameIndex].end(); ++itor)
		{
			CParticleInstance* pInstance = *itor;
#ifdef ENABLE_WIKI
			if (m_pParticleProperty->m_bEnableFrustum
				&& !UsesSharedWorldCloud()
				&& !InFrustum(pInstance) && !m_wikiIgnoreFrustum && !m_ignoreFrustum)
#else
			if (m_pParticleProperty->m_bEnableFrustum
				&& !UsesSharedWorldCloud()
				&& !InFrustum(pInstance) && !m_ignoreFrustum)
#endif
				continue;

			DWORD dwColor = __BakeParticleDrawColor(pInstance, m_dwSkillColor);
			for (int face = 0; face < facesPerParticle; ++face)
			{
				if (rotations[face] == 0.0f)
					pInstance->Transform(pAttachMatrix);
				else
					pInstance->Transform(pAttachMatrix, rotations[face]);

				const TPTVertex* q = pInstance->GetParticleMeshPointer();
				// Quad → 2 triangles (same winding as DEFAULT_IB_FILL_RECT_MULTI)
				const int idx[6] = { 0, 2, 1, 2, 3, 1 };
				for (int t = 0; t < 6; ++t)
				{
					TPDTVertex v;
					v.position = q[idx[t]].position;
					v.diffuse = dwColor;
					v.texCoord = q[idx[t]].texCoord;
					s_tris.push_back(v);
				}
			}
			++particleCount;
		}

		if (!s_tris.empty())
			SHADERMANAGER.AddEffectMeshToBatch(key, s_tris.data(), (UINT)s_tris.size());
	}
	if (particleCount)
		SHADERMANAGER.StatsNoteParticlesBatched(particleCount);
}

void CParticleSystemInstance::RenderBatchedCS(const Matrix* pAttachMatrix, int facesPerParticle, const float fRotations[])
{
	for (DWORD dwFrameIndex = 0; dwFrameIndex < m_kVct_pkImgInst.size(); dwFrameIndex++)
	{
		CGraphicImageInstance* pImgInst = m_kVct_pkImgInst[dwFrameIndex];
		if (!pImgInst)
			continue;
		CGraphicImage* pImage = pImgInst->GetGraphicImagePointer();
		if (pImage && !pImage->EnsureTextureReady())
			continue;
		ID3D11ShaderResourceView* pTex = pImgInst->GetTextureReference().GetD3DTexture();
		if (!pTex)
			continue;
		SHADERMANAGER.SetShaderResource(0, pTex);

		ms_csInputBuffer.clear();

		const TParticleInstanceListVector& lists =
			m_pSimSource ? m_pSimSource->m_ParticleInstanceListVector : m_ParticleInstanceListVector;
		if (dwFrameIndex >= lists.size())
			continue;

		for (TParticleInstanceList::const_iterator itor = lists[dwFrameIndex].begin();
			itor != lists[dwFrameIndex].end(); ++itor)
		{
			CParticleInstance* pInstance = *itor;

#ifdef ENABLE_WIKI
			if (m_pParticleProperty->m_bEnableFrustum
				&& !UsesSharedWorldCloud()
				&& !InFrustum(pInstance) && !m_wikiIgnoreFrustum && !m_ignoreFrustum)
#else
			if (m_pParticleProperty->m_bEnableFrustum
				&& !UsesSharedWorldCloud()
				&& !InFrustum(pInstance) && !m_ignoreFrustum)
#endif
				continue;

			ParticleGPUInput input = {};
			input.posX = pInstance->m_v3Position.x;
			input.posY = pInstance->m_v3Position.y;
			input.posZ = pInstance->m_v3Position.z;
			input.lastPosX = pInstance->m_v3LastPosition.x;
			input.lastPosY = pInstance->m_v3LastPosition.y;
			input.lastPosZ = pInstance->m_v3LastPosition.z;
			input.halfW = pInstance->m_v2HalfSize.x;
			input.halfH = pInstance->m_v2HalfSize.y;
			input.scaleX = pInstance->m_v2Scale.x;
			input.scaleY = pInstance->m_v2Scale.y;
			input.rotation = ToRadian(pInstance->m_fRotation);
			input.color = __BakeParticleDrawColor(pInstance, m_dwSkillColor);
			input.flags = (UINT)m_pParticleProperty->m_byBillboardType
				| (m_pParticleProperty->m_bStretchFlag ? 0x10 : 0)
				| (m_pParticleProperty->m_bAttachFlag ? 0x20 : 0);
			ms_csInputBuffer.push_back(input);
		}

		if (ms_csInputBuffer.empty())
			continue;

		UINT totalParticles = (UINT)ms_csInputBuffer.size();
		float fRots[3] = { fRotations[0],
			facesPerParticle > 1 ? fRotations[1] : 0.0f,
			facesPerParticle > 2 ? fRotations[2] : 0.0f };

		UINT offset = 0;
		while (offset < totalParticles)
		{
			UINT chunkSize = min(totalParticles - offset, CShaderManager::MAX_CS_PARTICLES);

			if (!SHADERMANAGER.DispatchParticleBillboardCS(
					ms_csInputBuffer.data() + offset, chunkSize,
					(UINT)facesPerParticle, fRots, pAttachMatrix))
				break;

			UINT quadCount = chunkSize * (UINT)facesPerParticle;
			SHADERMANAGER.DrawParticleCSOutput(quadCount, true);
			offset += chunkSize;
		}
	}
}

void CParticleSystemInstance::OnRender()
{
	// Cross-PSI batch window (EffectManager::Render): prefer GPU CS billboards;
	// if CS is unavailable, bake quads on CPU into the shared mesh batcher.
	if (CEffectInstance::ms_bBatchRenderState
		&& SHADERMANAGER.IsParticleBatchingActive())
	{
		if (SHADERMANAGER.IsComputeParticlesAvailable())
		{
			// Batched particles are world-baked; FlushParticleBatches sets world=I.
			// Worker threads must not touch the shared matrix stack.
			if (!tls_pBatchSink)
				CScreen::Identity();
			ContributeToBatch();
		}
		else
		{
			CScreen::Identity();
			ContributeToBatchCPU();
		}
		return;
	}

	CScreen::Identity();

	if (!CEffectInstance::ms_bBatchRenderState)
		BeginParticleShaderRender();
	else
		SHADERMANAGER.BeginEffectParticle();

	BYTE byColorOp = m_pParticleProperty->m_byColorOperationType;
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	const bool bSkillOverride = IsSkillColorActive(m_dwSkillColor);
	if (bSkillOverride)
	{
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
		if (m_bEffectColorMask)
			byColorOp = PARTICLE_COLOROP_EFFECT_OVERRIDE;
		else
#endif
		if (SkillColorNeedsAlphaBlend(m_dwSkillColor))
			byColorOp = PARTICLE_COLOROP_SKILL_OVERRIDE;
		else
			byColorOp = PARTICLE_COLOROP_MODULATE;
	}
#endif
	SHADERMANAGER.SetParticleColorOp(byColorOp);

	const Matrix* pAttachMatrix = m_pParticleProperty->m_bAttachFlag ? reinterpret_cast<const Matrix*>(mc_pmatLocal) : NULL;
	bool bUseCS = SHADERMANAGER.IsComputeParticlesAvailable();
	if (bUseCS)
	{
		SHADERMANAGER.BeginEffectParticlePCT();
		const BOOL bDepth = SHADERMANAGER.GetWorldParticleDepthTest() ? TRUE : FALSE;
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, bDepth);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	}

	BYTE bySrcBlend = m_pParticleProperty->m_bySrcBlendType;
	BYTE byDestBlend = m_pParticleProperty->m_byDestBlendType;
	if (bySrcBlend == 12)
		bySrcBlend = BLEND_SRCALPHA;
	else if (bySrcBlend == 13)
		bySrcBlend = BLEND_INVSRCALPHA;
	else if (bySrcBlend < 1 || bySrcBlend > 11)
		bySrcBlend = BLEND_SRCALPHA;
	if (byDestBlend == 12)
		byDestBlend = BLEND_INVSRCALPHA;
	else if (byDestBlend == 13)
		byDestBlend = BLEND_SRCALPHA;
	else if (byDestBlend < 1 || byDestBlend > 11)
		byDestBlend = BLEND_ONE;
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	if (SkillColorNeedsAlphaBlend(m_dwSkillColor))
	{
		bySrcBlend = BLEND_SRCALPHA;
		byDestBlend = BLEND_INVSRCALPHA;
	}
#endif
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, bySrcBlend);
	SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, byDestBlend);
	SHADERMANAGER.SetParticleDestBlend(byDestBlend);
	// Soft ground FX (dust): SRCALPHA/INVSRCALPHA billboards at feet get Z-clipped on DX11 terrain.
	// Mild pull toward camera — keep dust visible without a large opaque blob.
	const bool bSoftAlphaDust = (bySrcBlend == BLEND_SRCALPHA && byDestBlend == BLEND_INVSRCALPHA);
	if (bSoftAlphaDust)
	{
		const int bias = -1800;
		float slope = -0.22f;
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHBIAS, (DWORD)bias);
		SHADERMANAGER.SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, *(DWORD*)&slope);
	}

	if (m_pParticleProperty->m_byBillboardType < BILLBOARD_TYPE_2FACE)
	{
		float rotations[] = { 0.0f };
		if (bUseCS)
			RenderBatchedCS(pAttachMatrix, 1, rotations);
		else
			RenderBatched(pAttachMatrix, 1, rotations);
	}
	else if (m_pParticleProperty->m_byBillboardType == BILLBOARD_TYPE_2FACE)
	{
		float rotations[] = { ToRadian(-30.0f), ToRadian(30.0f) };
		if (bUseCS)
			RenderBatchedCS(pAttachMatrix, 2, rotations);
		else
			RenderBatched(pAttachMatrix, 2, rotations);
	}
	else if (m_pParticleProperty->m_byBillboardType == BILLBOARD_TYPE_3FACE)
	{
		float rotations[] = { 0.0f, ToRadian(-60.0f), ToRadian(60.0f) };
		if (bUseCS)
			RenderBatchedCS(pAttachMatrix, 3, rotations);
		else
			RenderBatched(pAttachMatrix, 3, rotations);
	}

	if (bSoftAlphaDust)
	{
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHBIAS, 0);
		float slope0 = 0.0f;
		SHADERMANAGER.SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, *(DWORD*)&slope0);
	}
	if (!CEffectInstance::ms_bBatchRenderState)
		EndParticleShaderRender();
}

void CParticleSystemInstance::OnSetDataPointer(CEffectElementBase * pElement)
{
	m_pData = (CParticleSystemData *)pElement;

	m_dwCurrentEmissionCount = 0;
	m_pParticleProperty = m_pData->GetParticlePropertyPointer();
	m_pEmitterProperty = m_pData->GetEmitterPropertyPointer();
	m_iLoopCount = m_pEmitterProperty->GetLoopCount();
	m_ParticleInstanceListVector.resize(m_pParticleProperty->GetTextureAnimationFrameCount()*2+2);

	/////

	assert(m_kVct_pkImgInst.empty());
	m_kVct_pkImgInst.reserve(m_pParticleProperty->m_ImageVector.size());
	for (DWORD i = 0; i < m_pParticleProperty->m_ImageVector.size(); ++i)
	{
		CGraphicImage * pImage = m_pParticleProperty->m_ImageVector[i];

		CGraphicImageInstance* pkImgInstNew = CGraphicImageInstance::New();
		pkImgInstNew->SetImagePointer(pImage);
		m_kVct_pkImgInst.push_back(pkImgInstNew);
	}
}

void CParticleSystemInstance::OnInitialize()
{
	m_pSimSource = nullptr;
	m_dwCurrentEmissionCount = 0;
	m_iLoopCount = 0;
	m_fEmissionResidue = 0.0f;
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	m_dwSkillColor = 0;
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	m_bEffectColorMask = false;
#endif
#endif
}

void CParticleSystemInstance::OnDestroy()
{
	m_pSimSource = nullptr;
	TParticleInstanceListVector::iterator i;
	for(i = m_ParticleInstanceListVector.begin(); i!=m_ParticleInstanceListVector.end(); ++i)
	{
		TParticleInstanceList& rkLst_kParticleInst=*i;

		TParticleInstanceList::iterator j;
		for(j = rkLst_kParticleInst.begin(); j!=rkLst_kParticleInst.end(); ++j)
		{
			CParticleInstance* pkParticleInst=*j;
			pkParticleInst->DeleteThis();
		}

		rkLst_kParticleInst.clear();
	}
	m_ParticleInstanceListVector.clear();

	std::for_each(m_kVct_pkImgInst.begin(), m_kVct_pkImgInst.end(), CGraphicImageInstance::Delete);
	m_kVct_pkImgInst.clear();
}

CParticleSystemInstance::CParticleSystemInstance()
{
	Initialize();
}

CParticleSystemInstance::~CParticleSystemInstance()
{
	assert(m_ParticleInstanceListVector.empty());
	assert(m_kVct_pkImgInst.empty());
}
