#include "StdAfx.h"
#include <float.h>
#include "../eterLib/ResourceManager.h"
#include "../eterLib/StateManager.h"
#include "../eterLib/ShaderManager.h"
#include "../eterLib/GrpScreen.h"
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
#include "WaterReflectionDebug.h"
#endif

#include "../UserInterface/Locale_inc.h"
#include "WeaponTrace.h"

CDynamicPool<CWeaponTrace> CWeaponTrace::ms_kPool;

#ifdef ENABLE_RAINBOW_WEAPON_TRACE
D3DCOLORVALUE CWeaponTrace::m_RainbowColor{1.0f, 0.0f, 0.0f, 1.0f};
uint32_t CWeaponTrace::m_RainbowStep = 0;
bool CWeaponTrace::ms_bRainbowMode = false;
#endif

void CWeaponTrace::DestroySystem()
{
	ms_kPool.Destroy();
}

void CWeaponTrace::Delete(CWeaponTrace* pkWTDel)
{
	assert(pkWTDel!=NULL && "CWeaponTrace::Delete");

	pkWTDel->Clear();
	ms_kPool.Free(pkWTDel);
}

CWeaponTrace* CWeaponTrace::New()
{
	return ms_kPool.Alloc();
}

void CWeaponTrace::Update(float fReachScale)
{
	const float now = CTimer::Instance().GetCurrentSecond();
	float fElapsedTime = now - m_fLastUpdate;
	m_fLastUpdate = now;

	if (!m_pInstance)
		return;
	{
		// �ܻ��� ����� �ð� ���� ���� ���鸸 �����մϴ�.
		TTimePointList::iterator it;
		for(it=m_ShortTimePointList.begin();it!=m_ShortTimePointList.end();++it)
		{
			it->first += fElapsedTime;
			if (it->first>m_fLifeTime)
			{
				it++;
				break;
			}
		}
		if (it!=m_ShortTimePointList.end())
		m_ShortTimePointList.erase(it,m_ShortTimePointList.end());
		for(it=m_LongTimePointList.begin();it!=m_LongTimePointList.end();++it)
		{
			it->first += fElapsedTime;
			if (it->first>m_fLifeTime)
			{
				it++;
				break;
			}
		}
		if (it!=m_LongTimePointList.end())
			m_LongTimePointList.erase(it, m_LongTimePointList.end());
	}

	// Allow z≈0: UI render-target previews sit at world origin; the old
	// m_fz>=0.0001f gate skipped all sampling so trails never appeared in RT.
	if (m_isPlaying)
	{
		if (m_ShortTimePointList.size() > 80)
			m_ShortTimePointList.resize(80);
		if (m_LongTimePointList.size() > 80)
			m_LongTimePointList.resize(80);
		Matrix * pMatrix;
		if (m_pInstance->GetCompositeBoneMatrix(m_dwModelInstanceIndex, m_iBoneIndex, &pMatrix))
		{
			Matrix * pBoneMat;
			m_pInstance->GetBoneMatrix(m_dwModelInstanceIndex, m_iBoneIndex, &pBoneMat);
			Matrix mat = *pMatrix;
			mat._41 = pBoneMat->_41;
			mat._42 = pBoneMat->_42;
			mat._43 = pBoneMat->_43;
			// ���� ��ġ�� �߰��մϴ�.
			Matrix matPoint;
			Matrix matTranslation;
			Matrix matRotation;

			//MatrixTranslation(&matTranslation, 0.0f, m_fLength, 0.0f);
			MatrixTranslation(&matTranslation, 0.0f, 0.0f, m_fLength*fReachScale);
			MatrixRotationZ(&matRotation, ToRadian(m_fRotation));


			matPoint = /**pMatrix*/mat * matRotation;
			/*TPDTVertex PDTVertex;
			PDTVertex.position.x = m_fx + matPoint._41;
			PDTVertex.position.y = m_fy + matPoint._42;
			PDTVertex.position.z = m_fz + matPoint._43;
			PDTVertex.diffuse = Color(1.0f, 1.0f, 1.0f, 0.1f);
			m_PDTVertexVector.push_back(PDTVertex);*/
			m_ShortTimePointList.push_front(
				TTimePoint(
					0.0f,
					Vector3(
						m_fx + matPoint._41,
						m_fy + matPoint._42,
						m_fz + matPoint._43
						)
					)
				);

			matPoint = matTranslation * matPoint;
			/*PDTVertex.position.x = m_fx + matPoint._41;
			PDTVertex.position.y = m_fy + matPoint._42;
			PDTVertex.position.z = m_fz + matPoint._43;
			PDTVertex.diffuse = Color(1.0f, 1.0f, 1.0f, 0.1f);
			m_PDTVertexVector.push_back(PDTVertex);*/
			m_LongTimePointList.push_front(
				TTimePoint(
					0.0f,
					Vector3(
						m_fx + matPoint._41,
						m_fy + matPoint._42,
						m_fz + matPoint._43
						)
					)
				);
		}
	}

	//if (!BuildVertex())
	//	return;
}

#ifdef ENABLE_RAINBOW_WEAPON_TRACE
void CWeaponTrace::ProcessRainbowColor()
{
	static constexpr uint8_t steps_per_stage = 75;
	static constexpr uint16_t total_steps = steps_per_stage * 6;

	m_RainbowStep = m_RainbowStep % total_steps;
	if (m_RainbowStep < 0)
		m_RainbowStep += total_steps;

	const uint8_t color_stage = m_RainbowStep / steps_per_stage;
	const uint8_t progress = m_RainbowStep % steps_per_stage;

	switch (color_stage)
	{
		case 0:
			m_RainbowColor.r = 1.0f;
			m_RainbowColor.g = progress / static_cast<float>(steps_per_stage);
			m_RainbowColor.b = 0.0f;
			break;
		case 1:
			m_RainbowColor.r = (steps_per_stage - progress) / static_cast<float>(steps_per_stage);
			m_RainbowColor.g = 1.0f;
			m_RainbowColor.b = 0.0f;
			break;
		case 2:
			m_RainbowColor.r = 0.0f;
			m_RainbowColor.g = 1.0f;
			m_RainbowColor.b = progress / static_cast<float>(steps_per_stage);
			break;
		case 3:
			m_RainbowColor.r = 0.0f;
			m_RainbowColor.g = (steps_per_stage - progress) / static_cast<float>(steps_per_stage);
			m_RainbowColor.b = 1.0f;
			break;
		case 4:
			m_RainbowColor.r = progress / static_cast<float>(steps_per_stage);
			m_RainbowColor.g = 0.0f;
			m_RainbowColor.b = 1.0f;
			break;
		case 5:
			m_RainbowColor.r = 1.0f;
			m_RainbowColor.g = 0.0f;
			m_RainbowColor.b = (steps_per_stage - progress) / static_cast<float>(steps_per_stage);
			break;
	}

	m_RainbowStep += static_cast<uint32_t>(5.0f * CTimer::Instance().GetElapsedSecond() * 60.0f);
}
#endif

bool CWeaponTrace::BuildVertex()
{
	const int max_size = 300;
	// calculate speed
	float h[max_size];
	float stk[max_size];
	int sp=0;
	Vector3 r[max_size];

	if (m_LongTimePointList.size()<=1)
		return false;


	//Tracef("## %f %f %f\n", m_LongTimePointList[0].second.x, m_LongTimePointList[0].second.y, m_LongTimePointList[0].second.z);

	/*m_LongTimePointList.clear();
	m_LongTimePointList.push_back(TTimePoint(0.00,Vector3(0,0,0)));
	m_LongTimePointList.push_back(TTimePoint(0.01,Vector3(0,1,0)));
	m_LongTimePointList.push_back(TTimePoint(0.04,Vector3(0,1,0)));
	m_LongTimePointList.push_back(TTimePoint(0.05,Vector3(0,0,0)));
	m_ShortTimePointList = m_LongTimePointList;

  */
	std::vector<TPDTVertex> m_ShortVertexVector, m_LongVertexVector;

	float length = min(m_fLifeTime, m_LongTimePointList.back().first);

	int n = (int)m_LongTimePointList.size()-1;
	if (n < 1)
		return false;
	if (n >= max_size - 1)
		n = max_size - 2;
	if ((int)m_ShortTimePointList.size() < n + 1)
		return false;

	float dt = m_fSamplingTime;
	if (dt < 0.0005f)
		dt = 0.0005f;
	const int kMaxSamples = 512;

	// cubic spline

	for(int loop = 0; loop<=1; ++loop)
	{
		TTimePointList & Input = (loop) ? m_LongTimePointList : m_ShortTimePointList;
		std::vector<TPDTVertex> & Output = (loop) ? m_LongVertexVector : m_ShortVertexVector;
		TTimePointList::iterator it;
		int i;

		for(i=0;i<n;++i)
		{
			h[i] = Input[i+1].first - Input[i].first;
			if (h[i] < 0.0001f)
				h[i] = 0.0001f;
			r[i] = (Input[i+1].second - Input[i].second)*(3.0f/h[i]);
		}
		r[n] = Vector3(0.0f,0.0f,0.0f);
		for(i=n;i>0;i--)
		{
			r[i]+=r[i-1];
		}

		float rate = 0.5f;
		r[0] *= 0.5f;
		stk[sp++] = rate;
		for(i=1;i<n;i++)
		{
			r[i]-=r[i-1];
			rate = 1/(4-rate);
			r[i] *= rate;
			stk[sp++]=rate;
		}
		r[n]-=r[n-1];
		rate = 1/(2-rate);
		r[n]*=rate;

		for(i=n-1;i>=0;i--)
		{
			r[i] -= stk[--sp] * r[i+1];
		}

		int base = 0;
		Vector3 a,b,c,d;
		Vector3 v3Tmp = Input[base+1].second-Input[base].second;
		float timebase=0,timenext=h[base];
		a = Input[base].second;
		b = r[base];
		c = ( 3*v3Tmp - r[base+1]*h[base] - (2*h[base])*r[base] )
			* (1/(h[base]*h[base]));
		d = ( -2*v3Tmp + (r[base+1]+r[base])*h[base])
			* (1/(h[base]*h[base]*h[base]));

		int sampleCount = 0;
		for(float t = 0; t<=length; t+=dt)
		{
			if (++sampleCount > kMaxSamples)
				break;
			while (t>timenext)
			{
				timebase = timenext;
				base++;
				if (base>=n) break;
				Vector3 v3Tmp = Input[base+1].second-Input[base].second;
				a = Input[base].second;
				b = r[base];
				c = ( 3*v3Tmp - r[base+1]*h[base] - (2*h[base])*r[base] )
					* (1/(h[base]*h[base]));
				d = ( -2*v3Tmp + (r[base+1]+r[base])*h[base])
					* (1/(h[base]*h[base]*h[base]));

				timenext+=h[base];
				if (loop)
				{
					//Tracef("%f:%f %f %f\n",Input[base].first,Input[base].second.x,Input[base].second.y,Input[base].second.z);
				}
			}
			if (base>n) break;
			float cc = t - timebase;

			TPDTVertex v;
			//v.diffuse = Color(0.3f,0.8f,1.0f, (loop)?max(1.0f-(t/m_fLifeTime),0.0f)/2:0.0f );
			float ttt = min(max((t+Input[0].first)/m_fLifeTime,0.0f),1.0f);
			float fAlpha = (loop)?min(max((1.0f-ttt)*(1.0f-ttt)/2.5f-0.1f,0.0f),1.0f):0.0f;
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
			if (m_dwCustomColor != 0)
			{
				const float fR = float((m_dwCustomColor >> 16) & 0xFF) / 255.0f;
				const float fG = float((m_dwCustomColor >> 8) & 0xFF) / 255.0f;
				const float fB = float(m_dwCustomColor & 0xFF) / 255.0f;
				v.diffuse = Color(fR, fG, fB, fAlpha);
			}
			else
#endif
#ifdef ENABLE_RAINBOW_WEAPON_TRACE
			if (IsRainbowMode())
			{
				m_RainbowColor.a = fAlpha;
				v.diffuse = Color(m_RainbowColor.r, m_RainbowColor.g, m_RainbowColor.b, m_RainbowColor.a);
			}
			else
			{
				v.diffuse = Color(0.3f, 0.8f, 1.0f, fAlpha);
			}
#else
			{
				v.diffuse = Color(0.3f, 0.8f, 1.0f, fAlpha);
			}
#endif
			//v.diffuse = Color(0.0f,0.0f,0.0f, (loop)?min(max((1.0f-ttt)*(1.0f-ttt)-0.1f,0.0f),1.0f):0.0f );
			//v.diffuse =	0xffffffff;
			v.position = a+cc*(b+cc*(c+cc*d));	// next position
			if (!_finite(v.position.x) || !_finite(v.position.y) || !_finite(v.position.z)
				|| fabsf(v.position.x) > 1.0e7f || fabsf(v.position.y) > 1.0e7f || fabsf(v.position.z) > 1.0e7f)
				v.position = Input[base].second;
			v.texCoord.x = t/m_fLifeTime;
			v.texCoord.y = loop ? 0 : 1;
			Output.push_back(v);
			if (loop)
			{
			//	Tracef("%f %f %f\n", timebase,t,timenext);
				//Tracef("a:%f %f %f\nb:%f %f %f \nc:%f %f %f \nd:%f %f %f, \n",,a.x,a.y,a.z,b.x,b.y,b.z,c.x,c.y,c.z,d.x,d.y,d.z);

				//Tracef("%f %f %f\n",v.position.x,v.position.y,v.position.z);
				/*Matrix * pBoneMat;
				m_pInstance->GetBoneMatrix(m_dwModelInstanceIndex, 55, &pBoneMat);
				Vector3 vbone(m_fx+pBoneMat->_41,m_fy+pBoneMat->_42,m_fz+pBoneMat->_43);
				float len = Vec3Length(&(v.position-vbone));*/
			}
		}
	}

	// build vertex

	m_PDTVertexVector.clear();

	/*
	TTimePointList::iterator lit1,lit2, sit1,sit2;

	lit2 = lit1 = m_LongTimePointList.begin();
	++lit2;

	sit2 = sit1 = m_ShortTimePointList.begin();
	++sit2;
	*/
	std::vector<TPDTVertex>::iterator lit,sit;
	for(lit = m_LongVertexVector.begin(), sit = m_ShortVertexVector.begin();
		lit != m_LongVertexVector.end() && sit != m_ShortVertexVector.end();
		++lit,++sit)
		{
			m_PDTVertexVector.push_back(*lit);
			m_PDTVertexVector.push_back(*sit);
			/*float len = Vec3Length(&(lit->position - sit->position));
			if (len>160)
				Tracef("dist:%f\n",len);*/
		}

	return true;
}

bool CWeaponTrace::BuildSplineCoefficients(std::vector<WeaponTraceSplineSegment>& outSegments, int& outNumSamples)
{
	const int max_size = 300;
	float h[max_size];
	float stk[max_size];
	int sp = 0;
	Vector3 r[max_size];

	if (m_LongTimePointList.size() <= 1)
		return false;

	int n = (int)m_LongTimePointList.size() - 1;
	if (n < 1)
		return false;
	if (n >= max_size - 1)
		n = max_size - 2;
	if ((int)m_ShortTimePointList.size() < n + 1)
		return false;

	float samplingTime = m_fSamplingTime;
	if (samplingTime < 0.0005f)
		samplingTime = 0.0005f;

	float length = min(m_fLifeTime, m_LongTimePointList.back().first);
	outNumSamples = (int)(length / samplingTime) + 1;
	if (outNumSamples < 2)
		return false;
	if (outNumSamples > 512)
		outNumSamples = 512;

	outSegments.resize(n * 2);

	for (int loop = 0; loop <= 1; ++loop)
	{
		TTimePointList& Input = (loop) ? m_LongTimePointList : m_ShortTimePointList;
		WeaponTraceSplineSegment* pOut = &outSegments[loop * n];
		int i;
		sp = 0;

		for (i = 0; i < n; ++i)
		{
			h[i] = Input[i + 1].first - Input[i].first;
			if (h[i] < 0.0001f)
				h[i] = 0.0001f;
			r[i] = (Input[i + 1].second - Input[i].second) * (3.0f / h[i]);
		}
		r[n] = Vector3(0.0f, 0.0f, 0.0f);
		for (i = n; i > 0; i--)
		{
			r[i] += r[i - 1];
		}

		float rate = 0.5f;
		r[0] *= 0.5f;
		stk[sp++] = rate;
		for (i = 1; i < n; i++)
		{
			r[i] -= r[i - 1];
			rate = 1 / (4 - rate);
			r[i] *= rate;
			stk[sp++] = rate;
		}
		r[n] -= r[n - 1];
		rate = 1 / (2 - rate);
		r[n] *= rate;

		for (i = n - 1; i >= 0; i--)
		{
			r[i] -= stk[--sp] * r[i + 1];
		}

		float timebase = 0.0f;
		for (i = 0; i < n; ++i)
		{
			Vector3 v3Tmp = Input[i + 1].second - Input[i].second;
			Vector3 a = Input[i].second;
			Vector3 b = r[i];
			Vector3 c = (3 * v3Tmp - r[i + 1] * h[i] - (2 * h[i]) * r[i])
				* (1 / (h[i] * h[i]));
			Vector3 d = (-2 * v3Tmp + (r[i + 1] + r[i]) * h[i])
				* (1 / (h[i] * h[i] * h[i]));

			pOut[i].a = XMFLOAT3(a.x, a.y, a.z);
			pOut[i].timeStart = timebase;
			pOut[i].b = XMFLOAT3(b.x, b.y, b.z);
			pOut[i].timeEnd = timebase + h[i];
			pOut[i].c = XMFLOAT3(c.x, c.y, c.z);
			pOut[i]._pad0 = 0.0f;
			pOut[i].d = XMFLOAT3(d.x, d.y, d.z);
			pOut[i]._pad1 = 0.0f;

			timebase += h[i];
		}
	}

	return true;
}

void CWeaponTrace::Render()
{
	if (m_LongTimePointList.size() <= 1)
		return;

	SHADERMANAGER.PushState();

	Matrix matWorld;
	MatrixIdentity(&matWorld);

	// Do NOT SetInputLayout(PDT) — BindForInputLayout→BeginUI swaps in HUD ortho.
	SHADERMANAGER.BeginParticlePCT();
	{
		CScreen sCam;
		sCam.UpdateViewMatrix();
		SHADERMANAGER.SetMatrix(MATRIX_PROJECTION, &CGraphicBase::GetProjectionMatrix());
	}
	SHADERMANAGER.SetMatrix(MATRIX_WORLD, &matWorld);
	SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SHADERMANAGER.SetAlphaTestEnabled(false);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SHADERMANAGER.SetLightingEnabled(false);
	// White default tex — null SRV made particle_ps discard (alpha = tex.a * factor.a == 0).
	SHADERMANAGER.SetDefaultTexture(0);
	SHADERMANAGER.SetShaderResource(1, nullptr);
	SHADERMANAGER.SetParticleColorOp(PARTICLE_COLOROP_SELECTARG2);
	SHADERMANAGER.SetParticleDestBlend(BLEND_INVSRCALPHA);
	SHADERMANAGER.SetParticleColor(0xFFFFFFFF);

	if (SHADERMANAGER.IsWeaponTraceCSAvailable())
	{
		static std::vector<WeaponTraceSplineSegment> s_csSegments;
		int numSamples = 0;

		if (BuildSplineCoefficients(s_csSegments, numSamples) && numSamples >= 2)
		{
			int n = (int)(s_csSegments.size() / 2);

			float lifetime = m_fLifeTime;
			if (lifetime < 0.001f)
				lifetime = 0.001f;
			float samplingTime = m_fSamplingTime;
			if (samplingTime < 0.0005f)
				samplingTime = 0.0005f;
			float totalLength = min(lifetime, m_LongTimePointList.back().first);
			if (totalLength < 0.001f)
				totalLength = 0.001f;

			CBWeaponTraceCS params;
			params.numSegments = (UINT)n;
			params.numSamples = (UINT)numSamples;
			params.lifetime = lifetime;
			params.samplingTime = samplingTime;
			params.firstPointTime = m_LongTimePointList[0].first;
			params.totalLength = totalLength;
			params._pad[0] = 0;
			params._pad[1] = 0;

			SHADERMANAGER.SetDefaultTexture(0);
			SHADERMANAGER.SetParticleColorOp(PARTICLE_COLOROP_SELECTARG2);
			SHADERMANAGER.SetParticleDestBlend(BLEND_INVSRCALPHA);
			SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);

			if (SHADERMANAGER.DispatchWeaponTraceCS(s_csSegments.data(), (UINT)n, params))
				SHADERMANAGER.DrawWeaponTraceCSOutput((UINT)numSamples);
		}
	}
	else if (BuildVertex() && m_PDTVertexVector.size() >= 4)
	{
		SHADERMANAGER.BeginParticlePCT();
		SHADERMANAGER.SetDefaultTexture(0);
		SHADERMANAGER.SetParticleColorOp(PARTICLE_COLOROP_SELECTARG2);
		SHADERMANAGER.SetMatrix(MATRIX_WORLD, &matWorld);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
		SHADERMANAGER.DrawDynamic(TOPOLOGY_TRIANGLESTRIP, int(m_PDTVertexVector.size() - 2),
			m_PDTVertexVector.data(), sizeof(TPDTVertex));
	}

	// Leave particle path in a safe state for horse dust / smoke that follows.
	SHADERMANAGER.SetParticleColorOp(PARTICLE_COLOROP_MODULATE);
	SHADERMANAGER.SetParticleColor(0xFFFFFFFF);
	SHADERMANAGER.PopState();
	return;
}

void CWeaponTrace::UseAlpha()
{
	m_bUseTexture = false;
}

void CWeaponTrace::UseTexture()
{
	m_bUseTexture = true;
}

void CWeaponTrace::SetTexture(const char * c_szFileName)
{
	CGraphicImage * pImage = (CGraphicImage *)CResourceManager::Instance().GetResourcePointer("lot_ade10-2.tga");
	m_ImageInstance.SetImagePointer(pImage);

	//CGraphicTexture * pTexture = m_ImageInstance.GetTexturePointer();
	//m_lpTexture = pTexture->GetD3DTexture();
}

bool CWeaponTrace::SetWeaponInstance(CGraphicThingInstance* pInstance, DWORD dwModelIndex, const char* c_szBoneName)
{
	pInstance->Update();
	pInstance->DeformNoSkin();

	Vector3 v3Min;
	Vector3 v3Max;
	if (!pInstance->GetBoundBox(dwModelIndex, &v3Min, &v3Max))
		return false;

	m_iBoneIndex = 0;
	m_dwModelInstanceIndex = dwModelIndex;

	m_pInstance = pInstance;
	Matrix* pmat;
	pInstance->GetBoneMatrix(dwModelIndex, 0, &pmat);
	Vector3 v3Bone(pmat->_41, pmat->_42, pmat->_43);

	const auto vv1 = (v3Bone - v3Min);
	const auto vv2 = (v3Bone - v3Max);
	m_fLength =
		sqrtf(
			fMAX(
				Vec3LengthSq(&vv1),
				Vec3LengthSq(&vv2)
			)
		);
	if (!_finite(m_fLength) || m_fLength < 1.0f)
		m_fLength = 80.0f;
	else if (m_fLength > 220.0f)
		m_fLength = 220.0f;

	return true;
}

void CWeaponTrace::SetPosition(float fx, float fy, float fz)
{
	m_fx = fx;
	m_fy = fy;
	m_fz = fz;
}

void CWeaponTrace::SetRotation(float fRotation)
{
	m_fRotation = fRotation;
}

void CWeaponTrace::SetLifeTime(float fLifeTime)
{
	m_fLifeTime = fLifeTime;
}

void CWeaponTrace::SetSamplingTime(float fSamplingTime)
{
	m_fSamplingTime = fSamplingTime;
	if (m_fSamplingTime < 0.0005f)
		m_fSamplingTime = 0.0005f;
}

void CWeaponTrace::TurnOn()
{
	m_isPlaying = TRUE;
}
void CWeaponTrace::TurnOff()
{
	m_isPlaying = FALSE;
	//Clear();
}

void CWeaponTrace::Clear()
{
	//m_PDTVertexVector.clear();
	//m_CurvingTraceVector.clear();

	m_ShortTimePointList.clear();
	m_LongTimePointList.clear();
	Initialize();
}

void CWeaponTrace::Initialize()
{
	m_pInstance = NULL;
	m_dwModelInstanceIndex = 0;

	m_fx = 0.0f;
	m_fy = 0.0f;
	m_fz = 0.0f;
	m_fRotation = 0.0f;

	m_fLifeTime = 0.18f;
	//m_fLifeTime = 3.0f;
	m_fSamplingTime = 0.003f;
	//m_fLifeTime = 3.0f;
	//m_fSamplingTime = 0.003f;

	m_isPlaying = FALSE;

	m_bUseTexture = false;

	m_iBoneIndex = 0;

#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
	m_dwCustomColor = 0;
#endif

	m_fLastUpdate = CTimer::Instance().GetCurrentSecond();
	///////////////////////////////////////////////////////////////////////

	//const int c_iSplineCount = 8;
	//m_SplineValueVector.clear();
	//m_SplineValueVector.resize(c_iSplineCount);

	//for (int i = 0; i < c_iSplineCount; ++i)
	//{
	//	float fValue = float(i) / float(c_iSplineCount);
	//	m_SplineValueVector[i].fValue1 = fValue;
	//	m_SplineValueVector[i].fValue2 = fValue * fValue;
	//	m_SplineValueVector[i].fValue3 = fValue * fValue * fValue;
	//}

}

CWeaponTrace::CWeaponTrace()
{
	Initialize();
}
CWeaponTrace::~CWeaponTrace()
{
}

#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
void CWeaponTrace::SetCustomColor(DWORD dwColor)
{
	m_dwCustomColor = dwColor;
}
#endif
