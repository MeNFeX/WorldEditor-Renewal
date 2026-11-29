#include "stdafx.h"
#include "../eterLib/StateManager.h"
#include "../eterLib/Camera.h"
#include "../eterLib/ShaderManager.h"
#include "../eterLib/GrpScreen.h"
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
#include "WaterReflectionDebug.h"
#endif
#include <float.h>

#include "FlyingData.h"
#include "FlyTrace.h"
CDynamicPool<CFlyTrace>		CFlyTrace::ms_kPool;

void CFlyTrace::DestroySystem()
{
	ms_kPool.Destroy();
}

CFlyTrace* CFlyTrace::New()
{
	return ms_kPool.Alloc();
}

void CFlyTrace::Delete(CFlyTrace* pkInst)
{
	pkInst->Destroy();
	ms_kPool.Free(pkInst);
}

CFlyTrace::CFlyTrace()
{
	__Initialize();
}

CFlyTrace::~CFlyTrace()
{
	Destroy();
}


void CFlyTrace::__Initialize()
{
	m_bRectShape=false;
	m_dwColor=0;
	m_fSize=0.0f;
	m_fTailLength=0.0f;
}

void CFlyTrace::Destroy()
{
	m_TimePositionDeque.clear();

	__Initialize();
}

void CFlyTrace::UpdateNewPosition(const Vector3 & v3Position)
{
	m_TimePositionDeque.push_front(TTimePosition(CTimer::Instance().GetCurrentSecond(),v3Position));
	while(!m_TimePositionDeque.empty() && m_TimePositionDeque.back().first+m_fTailLength<CTimer::Instance().GetCurrentSecond())
	{
		m_TimePositionDeque.pop_back();
	}
}

void CFlyTrace::Create(const CFlyingData::TFlyingAttachData & rFlyingAttachData)
{
	m_dwColor = rFlyingAttachData.dwTailColor;
	m_fTailLength = rFlyingAttachData.fTailLength;
	m_fSize = rFlyingAttachData.fTailSize;
	m_bRectShape = rFlyingAttachData.bRectShape;
}


void CFlyTrace::Update()
{

}

struct TFlyVertex
{
	Vector3 p;
	DWORD c;
	Vector2 t;
	TFlyVertex(){};
	TFlyVertex(const Vector3& p, DWORD c, const Vector2 & t):p(p),c(c),t(t){}
};

struct TFlyVertexSet
{
	TFlyVertex v[6];
	TFlyVertexSet(TFlyVertex * pv)
	{
		memcpy(v,pv,sizeof(v));
	}
	bool operator < (const TFlyVertexSet& ) const
	{
		return false;
	}
	TFlyVertexSet & operator = ( const TFlyVertexSet& rhs )
	{
		memcpy(v,rhs.v,sizeof(v));
		return *this;
	}
};

typedef std::vector<std::pair<float, TFlyVertexSet> > TFlyVertexSetVector;

static std::vector<FlyTraceSegmentInput> s_flyTraceCSSegs;

void CFlyTrace::Render()
{
	if (m_TimePositionDeque.size()<=1)
		return;

	CCamera * pCurrentCamera = CCameraManager::Instance().GetCurrentCamera();
	if (!pCurrentCamera)
		return;

	// Same recipe as working WeaponTrace: BeginParticlePCT first (never SetInputLayout(PDT)
	// — that calls BeginUI and replaces View/Proj with HUD ortho).
	SHADERMANAGER.PushState();

	SHADERMANAGER.BeginParticlePCT();
	// Sticky CharacterShadowPass makes particle_ps write depth-as-color (invisible trail).
	SHADERMANAGER.SetCharacterShadowPass(false);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESS);
	SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_ONE);
	SHADERMANAGER.SetParticleDestBlend(BLEND_ONE);
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDOP, BLENDOP_ADD);
	SHADERMANAGER.SetAlphaTestEnabled(false);
	SHADERMANAGER.SetLightingEnabled(false);
	SHADERMANAGER.SetDefaultTexture(0);
	SHADERMANAGER.SetShaderResource(1, nullptr);
	SHADERMANAGER.SetParticleColorOp(PARTICLE_COLOROP_SELECTARG2);
	SHADERMANAGER.SetParticleColor(0xFFFFFFFF);

	// Force game camera into BOTH managers (WeaponTrace-proven).
	CScreen sCam;
	sCam.UpdateViewMatrix();
	sCam.BuildViewFrustum();
	SHADERMANAGER.SetMatrix(MATRIX_PROJECTION, &CGraphicBase::GetProjectionMatrix());
	{
		Matrix matWorld;
		MatrixIdentity(&matWorld);
		SHADERMANAGER.SetMatrix(MATRIX_WORLD, &matWorld);
		STATEMANAGER.SetMatrix(MATRIX_WORLD, &matWorld);
	}
	STATEMANAGER.SetMatrix(MATRIX_VIEW, &CGraphicBase::GetViewMatrix());
	STATEMANAGER.SetMatrix(MATRIX_PROJECTION, &CGraphicBase::GetProjectionMatrix());

	// Full alpha so trail stays visible (MSF TailColor often has low A).
	const DWORD dwDrawColor = m_dwColor | 0xFF000000;

	Vector3 F(pCurrentCamera->GetView());
	Matrix mBillboard;
	MatrixIdentity(&mBillboard);
	mBillboard._31 = F.x;
	mBillboard._32 = F.y;
	mBillboard._33 = F.z;

	unsigned uSegDrawn = 0;

	if (SHADERMANAGER.IsFlyTraceCSAvailable())
	{
		s_flyTraceCSSegs.clear();

		TTimePositionDeque::iterator it1, it2;
		it2 = it1 = m_TimePositionDeque.begin();
		++it2;
		for (; it2 != m_TimePositionDeque.end(); ++it2, ++it1)
		{
			const Vector3& rkOld = it1->second;
			const Vector3& rkNew = it2->second;
			Vector3 B = rkNew - rkOld;
			if (!_finite(B.x) || !_finite(B.y) || !_finite(B.z))
				continue;

			float rate1 = (1 - (CTimer::Instance().GetCurrentSecond() - it1->first) / m_fTailLength);
			float rate2 = (1 - (CTimer::Instance().GetCurrentSecond() - it2->first) / m_fTailLength);
			float size1 = m_fSize;
			float size2 = m_fSize;
			if (!m_bRectShape)
			{
				size1 *= rate1;
				size2 *= rate2;
			}
			if (size1 < 0.5f) size1 = 0.5f;
			if (size2 < 0.5f) size2 = 0.5f;

			FlyTraceSegmentInput seg;
			seg.pos1X = rkOld.x; seg.pos1Y = rkOld.y; seg.pos1Z = rkOld.z;
			seg.size1 = size1;
			seg.pos2X = rkNew.x; seg.pos2Y = rkNew.y; seg.pos2Z = rkNew.z;
			seg.size2 = size2;
			seg.color = dwDrawColor;
			seg._pad[0] = seg._pad[1] = seg._pad[2] = 0;
			s_flyTraceCSSegs.push_back(seg);
		}

		if (!s_flyTraceCSSegs.empty())
		{
			UINT segCount = (UINT)s_flyTraceCSSegs.size();
			uSegDrawn = segCount;
			if (SHADERMANAGER.DispatchFlyTraceCS(s_flyTraceCSSegs.data(), segCount))
				SHADERMANAGER.DrawFlyTraceCSOutput(segCount);
		}
	}
	else
	{
		TFlyVertexSetVector VSVector;

		TTimePositionDeque::iterator it1, it2;
		it2 = it1 = m_TimePositionDeque.begin();
		++it2;
		for (; it2 != m_TimePositionDeque.end(); ++it2, ++it1)
		{
			const Vector3& rkOld = it1->second;
			const Vector3& rkNew = it2->second;
			Vector3 B = rkNew - rkOld;
			// Do NOT skip tiny B — early frames of FLY_EXP have near-zero deltas
			// and frustum cull previously wiped the whole trail.
			if (!_finite(B.x) || !_finite(B.y) || !_finite(B.z))
				continue;
			if ((B.x * B.x + B.y * B.y + B.z * B.z) < 1.0e-10f)
			{
				B.x = F.x * 0.01f;
				B.y = F.y * 0.01f;
				B.z = F.z * 0.01f;
			}

			float rate1 = (1 - (CTimer::Instance().GetCurrentSecond() - it1->first) / m_fTailLength);
			float rate2 = (1 - (CTimer::Instance().GetCurrentSecond() - it2->first) / m_fTailLength);
			float size1 = m_fSize;
			float size2 = m_fSize;
			if (!m_bRectShape)
			{
				size1 *= rate1;
				size2 *= rate2;
			}
			if (size1 < 0.5f) size1 = 0.5f;
			if (size2 < 0.5f) size2 = 0.5f;

			TFlyVertex v[6] =
			{
				TFlyVertex(Vector3(0.0f, size1, 0.0f), dwDrawColor, Vector2(0.0f, 0.0f)),
				TFlyVertex(Vector3(-size1, 0.0f, 0.0f), dwDrawColor, Vector2(0.0f, 0.5f)),
				TFlyVertex(Vector3(size1, 0.0f, 0.0f), dwDrawColor, Vector2(0.5f, 0.0f)),
				TFlyVertex(Vector3(-size2, 0.0f, 0.0f), dwDrawColor, Vector2(0.5f, 1.0f)),
				TFlyVertex(Vector3(size2, 0.0f, 0.0f), dwDrawColor, Vector2(1.0f, 0.5f)),
				TFlyVertex(Vector3(0.0f, -size2, 0.0f), dwDrawColor, Vector2(1.0f, 1.0f)),
			};

			Vector3 E = pCurrentCamera->GetEye();
			E -= it1->second;

			Vector3 P;
			Vec3Cross(&P, &B, &E);
			if ((P.x * P.x + P.y * P.y + P.z * P.z) < 1.0e-12f)
				continue;

			Vector3 U;
			Vec3Cross(&U, &F, &P);
			if ((U.x * U.x + U.y * U.y + U.z * U.z) < 1.0e-12f)
				continue;
			Vec3Normalize(&U, &U);
			if (!_finite(U.x) || !_finite(U.y) || !_finite(U.z))
				continue;

			Vector3 R;
			Vec3Cross(&R, &F, &U);
			mBillboard._21 = U.x; mBillboard._22 = U.y; mBillboard._23 = U.z;
			mBillboard._11 = R.x; mBillboard._12 = R.y; mBillboard._13 = R.z;

			bool bBad = false;
			int i;
			for (i = 0; i < 6; i++)
				Vec3TransformNormal(&v[i].p, &v[i].p, &mBillboard);
			for (i = 0; i < 3; i++)
				v[i].p += it1->second;
			for (; i < 6; i++)
				v[i].p += it2->second;
			for (i = 0; i < 6; i++)
			{
				if (!_finite(v[i].p.x) || !_finite(v[i].p.y) || !_finite(v[i].p.z)
					|| fabsf(v[i].p.x) > 1.0e7f || fabsf(v[i].p.y) > 1.0e7f || fabsf(v[i].p.z) > 1.0e7f)
				{
					bBad = true;
					break;
				}
			}
			if (bBad)
				continue;

			VSVector.push_back(std::make_pair(-Vec3Dot(&E, &pCurrentCamera->GetView()), TFlyVertexSet(v)));
		}

		std::sort(VSVector.begin(), VSVector.end());

		// Re-bind right before draw (same as WeaponTrace).
		SHADERMANAGER.BeginParticlePCT();
		SHADERMANAGER.SetDefaultTexture(0);
		SHADERMANAGER.SetParticleColorOp(PARTICLE_COLOROP_SELECTARG2);
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_ONE);
		SHADERMANAGER.SetParticleDestBlend(BLEND_ONE);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
		{
			Matrix matWorld;
			MatrixIdentity(&matWorld);
			sCam.UpdateViewMatrix();
			SHADERMANAGER.SetMatrix(MATRIX_PROJECTION, &CGraphicBase::GetProjectionMatrix());
			SHADERMANAGER.SetMatrix(MATRIX_WORLD, &matWorld);
		}

		for (TFlyVertexSetVector::iterator it = VSVector.begin(); it != VSVector.end(); ++it)
		{
			SHADERMANAGER.DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 4, it->second.v, sizeof(TFlyVertex));
			++uSegDrawn;
		}
	}

	{
		char tag[64];
		_snprintf(tag, sizeof(tag), "FLYTRACE_DRAW segs=%u pts=%u", uSegDrawn, (unsigned)m_TimePositionDeque.size());
		SHADERMANAGER.FlyUiPoisonLog(tag);
	}

	SHADERMANAGER.SetParticleColorOp(PARTICLE_COLOROP_MODULATE);
	SHADERMANAGER.SetParticleColor(0xFFFFFFFF);
	SHADERMANAGER.PopState();
	// FlyTrace sets LightingEnabled(false) + DESTBLEND_ONE + PARTICLE_PCT.
	// PopState alone left EnableLight(0) off and/or s2 linear → next frame
	// terrain SampleCmp painted the cascade lit/dark diagonal until FLY_EXP died.
	SHADERMANAGER.SetLightingEnabled(true);
	SHADERMANAGER.SetCharacterShadowPass(false);
	SHADERMANAGER.UnbindPixelShaderResources();
	SHADERMANAGER.RestoreShadowComparisonSampler();
	SHADERMANAGER.SetParticleDestBlend(BLEND_INVSRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SHADERMANAGER.End();
	return;
}
