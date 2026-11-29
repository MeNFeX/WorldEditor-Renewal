#include "StdAfx.h"
#include "ParticleInstance.h"
#include "ParticleProperty.h"
#include "EffectParticlePoolLock.h"

#include "../eterBase/Random.h"
#include "../eterLib/Camera.h"
#include "../eterLib/StateManager.h"
#include <float.h>

CDynamicPool<CParticleInstance> CParticleInstance::ms_kPool;

using namespace NEffectUpdateDecorator;

static bool EffectVec3IsFinite(const Vector3& v)
{
	return _finite(v.x) && _finite(v.y) && _finite(v.z);
}

static void EffectSafeNormalize(Vector3* pOut, const Vector3& v)
{
	float lenSq = Vec3LengthSq(&v);
	if (!_finite(lenSq) || lenSq < 1.0e-12f)
	{
		pOut->x = 0.0f;
		pOut->y = 0.0f;
		pOut->z = 1.0f;
		return;
	}
	Vec3Normalize(pOut, &v);
	if (!EffectVec3IsFinite(*pOut))
	{
		pOut->x = 0.0f;
		pOut->y = 0.0f;
		pOut->z = 1.0f;
	}
}

void CParticleInstance::DestroySystem()
{
#if defined(ATH64_FX_TLS_POOL) && ATH64_FX_TLS_POOL
	// Per-thread free lists hold objects of this pool: invalidate them first.
	FxTlsPoolGen().fetch_add(1u, std::memory_order_acq_rel);
#endif
	ms_kPool.Destroy();
}

CParticleInstance* CParticleInstance::New()
{
#if defined(ATH64_FX_TLS_POOL) && ATH64_FX_TLS_POOL
	return static_cast<CParticleInstance*>(
		FxTlsAlloc<CParticleInstance>([]() -> void* { return ms_kPool.Alloc(); }));
#else
	CEffectParticlePoolLock lock;
	return ms_kPool.Alloc();
#endif
}

void CParticleInstance::DeleteThis()
{
	Destroy();

#if defined(ATH64_FX_TLS_POOL) && ATH64_FX_TLS_POOL
	FxTlsFree<CParticleInstance>(this, [](void* q) { ms_kPool.Free(static_cast<CParticleInstance*>(q)); });
#else
	CEffectParticlePoolLock lock;
	ms_kPool.Free(this);
#endif
}

/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//CDynamicPool<CRayParticleInstance> CRayParticleInstance::ms_kPool;

/*void CRayParticleInstance::DestroySystem()
{
	ms_kPool.Destroy();
}

CRayParticleInstance* CRayParticleInstance::New()
{
	return ms_kPool.Alloc();
}

void CRayParticleInstance::DeleteThis()
{
#ifdef RAY_TO_AFTERIMAGE
	m_PositionList.clear();
#else
	m_bStart = false;
#endif
	ms_kPool.Free(this);
}
*/
/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

float CParticleInstance::GetRadiusApproximation()
{
	return m_v2HalfSize.y*m_v2Scale.y + m_v2HalfSize.x*m_v2Scale.x;
}
/*
Vector3 CBaseParticleInstance::GetCenterApproximation()
{
	return Vector3(
		m_v3Position.x + mc_pmatLocal._41,
		m_v3Position.y + mc_pmatLocal._42,
		m_v3Position.z + mc_pmatLocal._43
		);
}*/


BOOL CParticleInstance::Update(float fElapsedTime, float fAngle)
{
	m_fLastLifeTime -= fElapsedTime;
	if (m_fLastLifeTime < 0.0f)
		return FALSE;

	float fLifePercentage = (m_fLifeTime - m_fLastLifeTime) / m_fLifeTime;

	m_pDecorator->Excute(CDecoratorData(fLifePercentage,fElapsedTime,this));

	m_v3LastPosition = m_v3Position;
	m_v3Position += m_v3Velocity * fElapsedTime;

	if (fAngle)
	{
		if (m_pParticleProperty->m_bAttachFlag)
		{
			float fCos, fSin;
			fAngle = ToRadian(fAngle);
			fCos = cos(fAngle);
			fSin = sin(fAngle);

			float rx = m_v3Position.x - m_v3StartPosition.x;
			float ry = m_v3Position.y - m_v3StartPosition.y;

			m_v3Position.x =   fCos * rx + fSin * ry + m_v3StartPosition.x;
			m_v3Position.y = - fSin * rx + fCos * ry + m_v3StartPosition.y;
		}
		else
		{
			Quaternion q,qc;
			QuaternionRotationAxis(&q,&m_pParticleProperty->m_v3ZAxis,ToRadian(fAngle));
			QuaternionConjugate(&qc,&q);

			Quaternion qr(
				m_v3Position.x-m_v3StartPosition.x,
				m_v3Position.y-m_v3StartPosition.y,
				m_v3Position.z-m_v3StartPosition.z,
				0.0f);
			QuaternionMultiply(&qr,&q,&qr);
			QuaternionMultiply(&qr,&qr,&qc);

			m_v3Position.x = qr.x;
			m_v3Position.y = qr.y;
			m_v3Position.z = qr.z;

			m_v3Position += m_v3StartPosition;
		}
	}

	return TRUE;
}

void CParticleInstance::Transform(const Matrix * c_matLocal)
{
#ifdef WORLD_EDITOR
	STATEMANAGER.SetParticleColor(m_Color);
#else
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	DWORD dcColor = (DWORD)m_dcColor;
	if (m_dwSkillColor != 0 && m_dwSkillColor != 99999999)
	{
		Color c = Color(m_dwSkillColor);
		Color d = Color(dcColor);
		c.a = d.a;
		dcColor = (DWORD)c;
	}
	STATEMANAGER.SetParticleColor(dcColor);
#else
	STATEMANAGER.SetParticleColor(m_dcColor);
#endif
#endif

	/////

	Vector3 v3Up;
	Vector3 v3Cross;

	if (!m_pParticleProperty->m_bStretchFlag)
	{
		CCamera * pCurrentCamera = CCameraManager::Instance().GetCurrentCamera();
		const Vector3 & c_rv3Up = pCurrentCamera->GetUp();
		const Vector3 & c_rv3Cross = pCurrentCamera->GetCross();

		Vector3 v3Rotation;

		switch(m_pParticleProperty->m_byBillboardType) {
		case BILLBOARD_TYPE_LIE:
			{
				float fCos = cosf(ToRadian(m_fRotation)), fSin = sinf(ToRadian(m_fRotation));
				v3Up.x = fCos;
				v3Up.y = -fSin;
				v3Up.z = 0;
				v3Cross.x = fSin;
				v3Cross.y = fCos;
				v3Cross.z = 0;
			}
			break;
		case BILLBOARD_TYPE_2FACE:
		case BILLBOARD_TYPE_3FACE:
			// using setting with y, and local rotation at render
		case BILLBOARD_TYPE_Y:
		{
			v3Up = Vector3(0.0f, 0.0f, 1.0f);
			//v3Up = Vector3(cosf(ToRadian(m_fRotation)),0.0f,-sinf(ToRadian(m_fRotation)));
			const Vector3& c_rv3View = pCurrentCamera->GetView();
			if (v3Up.x * c_rv3View.y - v3Up.y * c_rv3View.x < 0)
				v3Up *= -1;
			auto d3dd = Vector3(c_rv3View.x, c_rv3View.y, 0);
			Vec3Cross(&v3Cross, &v3Up, &d3dd);
			EffectSafeNormalize(&v3Cross, v3Cross);

			if (m_fRotation)
			{
				float fCos = -sinf(ToRadian(m_fRotation)); // + 90
				float fSin = cosf(ToRadian(m_fRotation));

				Vector3 v3Temp = v3Up * fCos - v3Cross * fSin;
				v3Cross = v3Cross * fCos + v3Up * fSin;
				v3Up = v3Temp;
			}

			//Vector3 v3Rotation;
			//Vec3Cross(&v3Rotation, &v3Up, &v3Cross);

		}
		break;
		case BILLBOARD_TYPE_ALL:
		default:
			{
				// NOTE : Rotation Routine. Camera Up Vector Cross Vector ü View Vector
				//        Rotation Ų.
				// FIXME : ݵ ȭ  !
				if (m_fRotation==0.0f)
				{
					v3Up = -c_rv3Cross;
					v3Cross = c_rv3Up;
				}
				else
				{
					const Vector3 & c_rv3View = pCurrentCamera->GetView();
					Quaternion q,qc;
					QuaternionRotationAxis(&q, &c_rv3View, ToRadian(m_fRotation));
					QuaternionConjugate(&qc, &q);

					{
						Quaternion qr(-c_rv3Cross.x, -c_rv3Cross.y, -c_rv3Cross.z, 0);
						QuaternionMultiply(&qr,&qc,&qr);
						QuaternionMultiply(&qr,&qr,&q);
						v3Up.x = qr.x;
						v3Up.y = qr.y;
						v3Up.z = qr.z;
					}
					{
						Quaternion qr(c_rv3Up.x, c_rv3Up.y, c_rv3Up.z, 0);
						QuaternionMultiply(&qr,&qc,&qr);
						QuaternionMultiply(&qr,&qr,&q);
						v3Cross.x = qr.x;
						v3Cross.y = qr.y;
						v3Cross.z = qr.z;
					}

				}
				//Matrix matRotation;

				//MatrixRotationAxis(&matRotation, &c_rv3View, ToRadian(m_fRotation));

				//Vec3TransformCoord(&v3Up, &(-c_rv3Cross), &matRotation);
				//Vec3TransformCoord(&v3Cross, &c_rv3Up, &matRotation);
			}
			break;
		}

	}
	else
	{
		v3Up = m_v3Position - m_v3LastPosition;

		if (c_matLocal)
		{
			//if (!m_pParticleProperty->m_bAttachFlag)
				Vec3TransformNormal(&v3Up, &v3Up, c_matLocal);
		}

		// NOTE: ӵ ̿ ִ : log(velocity)ŭþ.
		float length = Vec3Length(&v3Up);
		if (!_finite(length) || length < 1.0e-6f)
		{
			v3Up = Vector3(0.0f,0.0f,1.0f);
		}
		else
			v3Up *=(1+log(1+length))/length;

		CCamera * pCurrentCamera = CCameraManager::Instance().GetCurrentCamera();
		const Vector3 & c_rv3View = pCurrentCamera->GetView();
		Vec3Cross(&v3Cross, &v3Up, &c_rv3View);
		EffectSafeNormalize(&v3Cross, v3Cross);

	}

	v3Cross = -(m_v2HalfSize.x*m_v2Scale.x) * v3Cross;
	v3Up = (m_v2HalfSize.y*m_v2Scale.y) * v3Up;

	if (c_matLocal && m_pParticleProperty->m_bAttachFlag)
	{
		Vector3 v3Position;
		Vec3TransformCoord(&v3Position, &m_v3Position, c_matLocal);
		m_ParticleMesh[0].position = v3Position - v3Up + v3Cross;
		m_ParticleMesh[1].position = v3Position - v3Up - v3Cross;
		m_ParticleMesh[2].position = v3Position + v3Up + v3Cross;
		m_ParticleMesh[3].position = v3Position + v3Up - v3Cross;
	}
	else
	{
		m_ParticleMesh[0].position = m_v3Position - v3Up + v3Cross;
		m_ParticleMesh[1].position = m_v3Position - v3Up - v3Cross;
		m_ParticleMesh[2].position = m_v3Position + v3Up + v3Cross;
		m_ParticleMesh[3].position = m_v3Position + v3Up - v3Cross;
	}

	for (int iMesh = 0; iMesh < 4; ++iMesh)
	{
		if (!EffectVec3IsFinite(m_ParticleMesh[iMesh].position))
			m_ParticleMesh[iMesh].position = m_v3Position;
	}
}


void CParticleInstance::Transform(const Matrix * c_matLocal, const float c_fZRotation)
{
#ifdef WORLD_EDITOR
	STATEMANAGER.SetParticleColor(m_Color);
#else
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	DWORD dcColor = (DWORD)m_dcColor;
	if (m_dwSkillColor != 0 && m_dwSkillColor != 99999999)
	{
		Color c = Color(m_dwSkillColor);
		Color d = Color(dcColor);
		c.a = d.a;
		dcColor = (DWORD)c;
	}
	STATEMANAGER.SetParticleColor(dcColor);
#else
	STATEMANAGER.SetParticleColor((DWORD)m_dcColor);
#endif
#endif

	/////

	Vector3 v3Up;
	Vector3 v3Cross;

	if (!m_pParticleProperty->m_bStretchFlag)
	{
		CCamera * pCurrentCamera = CCameraManager::Instance().GetCurrentCamera();
		const Vector3 & c_rv3Up = pCurrentCamera->GetUp();
		const Vector3 & c_rv3Cross = pCurrentCamera->GetCross();

		Vector3 v3Rotation;

		switch(m_pParticleProperty->m_byBillboardType) {
		case BILLBOARD_TYPE_LIE:
			{
				float fCos = cosf(ToRadian(m_fRotation)), fSin = sinf(ToRadian(m_fRotation));
				v3Up.x = fCos;
				v3Up.y = -fSin;
				v3Up.z = 0;

				v3Cross.x = fSin;
				v3Cross.y = fCos;
				v3Cross.z = 0;
			}
			break;
		case BILLBOARD_TYPE_2FACE:
		case BILLBOARD_TYPE_3FACE:
			// using setting with y, and local rotation at render
		case BILLBOARD_TYPE_Y:
		{
			v3Up = Vector3(0.0f, 0.0f, 1.0f);
			//v3Up = Vector3(cosf(ToRadian(m_fRotation)),0.0f,-sinf(ToRadian(m_fRotation)));
			const Vector3& c_rv3View = pCurrentCamera->GetView();
			if (v3Up.x * c_rv3View.y - v3Up.y * c_rv3View.x < 0)
				v3Up *= -1;
			auto d3dd = Vector3(c_rv3View.x, c_rv3View.y, 0);
			Vec3Cross(&v3Cross, &v3Up, &d3dd);
			EffectSafeNormalize(&v3Cross, v3Cross);

			if (m_fRotation)
			{
				float fCos = -sinf(ToRadian(m_fRotation)); // + 90
				float fSin = cosf(ToRadian(m_fRotation));

				Vector3 v3Temp = v3Up * fCos - v3Cross * fSin;
				v3Cross = v3Cross * fCos + v3Up * fSin;
				v3Up = v3Temp;
			}

			//Vector3 v3Rotation;
			//Vec3Cross(&v3Rotation, &v3Up, &v3Cross);

		}
		break;
		case BILLBOARD_TYPE_ALL:
		default:
		{
			if (m_fRotation == 0.0f)
			{
				v3Up = -c_rv3Cross;
				v3Cross = c_rv3Up;
			}
			else
			{
				const Vector3& c_rv3View = pCurrentCamera->GetView();
				Matrix matRotation;

				MatrixRotationAxis(&matRotation, &c_rv3View, ToRadian(m_fRotation));
				auto d3dd = (-c_rv3Cross);
				Vec3TransformCoord(&v3Up, &d3dd, &matRotation);
				Vec3TransformCoord(&v3Cross, &c_rv3Up, &matRotation);
			}
		}
		break;
		}
	}
	else
	{
		v3Up = m_v3Position - m_v3LastPosition;

		if (c_matLocal)
		{
			//if (!m_pParticleProperty->m_bAttachFlag)
				Vec3TransformNormal(&v3Up, &v3Up, c_matLocal);
		}

		// NOTE: ӵ ̿ ִ : log(velocity)ŭþ.
		float length = Vec3Length(&v3Up);
		if (!_finite(length) || length < 1.0e-6f)
		{
			v3Up = Vector3(0.0f,0.0f,1.0f);
		}
		else
			v3Up *=(1+log(1+length))/length;
		//Vec3Normalize(&v3Up,&v3Up);
		//v3Up *= 1+log(1+length);

		CCamera * pCurrentCamera = CCameraManager::Instance().GetCurrentCamera();
		const Vector3 & c_rv3View = pCurrentCamera->GetView();
		Vec3Cross(&v3Cross, &v3Up, &c_rv3View);
		EffectSafeNormalize(&v3Cross, v3Cross);

	}

	if (c_fZRotation)
	{
		float x, y;
		float fCos = cosf(c_fZRotation);
		float fSin = sinf(c_fZRotation);

		x = v3Up.x;
		y = v3Up.y;
		v3Up.x = x * fCos - y * fSin;
		v3Up.y = y * fCos + x * fSin;

		x = v3Cross.x;
		y = v3Cross.y;
		v3Cross.x = x * fCos - y * fSin;
		v3Cross.y = y * fCos + x * fSin;
	}

	v3Cross = -(m_v2HalfSize.x*m_v2Scale.x) * v3Cross;
	v3Up = (m_v2HalfSize.y*m_v2Scale.y) * v3Up;

	if (c_matLocal && m_pParticleProperty->m_bAttachFlag)
	{
		Vector3 v3Position;
		Vec3TransformCoord(&v3Position, &m_v3Position, c_matLocal);
		m_ParticleMesh[0].position = v3Position - v3Up + v3Cross;
		m_ParticleMesh[1].position = v3Position - v3Up - v3Cross;
		m_ParticleMesh[2].position = v3Position + v3Up + v3Cross;
		m_ParticleMesh[3].position = v3Position + v3Up - v3Cross;
	}
	else
	{
		m_ParticleMesh[0].position = m_v3Position - v3Up + v3Cross;
		m_ParticleMesh[1].position = m_v3Position - v3Up - v3Cross;
		m_ParticleMesh[2].position = m_v3Position + v3Up + v3Cross;
		m_ParticleMesh[3].position = m_v3Position + v3Up - v3Cross;
	}

	for (int iMesh = 0; iMesh < 4; ++iMesh)
	{
		if (!EffectVec3IsFinite(m_ParticleMesh[iMesh].position))
			m_ParticleMesh[iMesh].position = m_v3Position;
	}
}

void CParticleInstance::Destroy()
{
	if (m_pDecorator)
		m_pDecorator->DeleteThis();

	__Initialize();

}

void CParticleInstance::__Initialize()
{
	//*
	m_pDecorator=NULL;

	m_v3Position = Vector3(0.0f, 0.0f, 0.0f);
	m_v3LastPosition = m_v3Position;
	m_v3Velocity = Vector3(0.0f, 0.0f, 0.0f);

	m_v2Scale = Vector2(1.0f, 1.0f);
#ifdef WORLD_EDITOR
	m_Color = Color(1.0f, 1.0f, 1.0f, 1.0f);
#else
	m_dcColor.m_dwColor = 0xffffffff;
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	m_dwSkillColor = 0;
#endif

	m_byFrameIndex = 0;
	m_ParticleMesh[0].texCoord = Vector2(0.0f, 1.0f);
	m_ParticleMesh[1].texCoord = Vector2(0.0f, 0.0f);
	m_ParticleMesh[2].texCoord = Vector2(1.0f, 1.0f);
	m_ParticleMesh[3].texCoord = Vector2(1.0f, 0.0f);
}

CParticleInstance::CParticleInstance()
{
	__Initialize();
}

CParticleInstance::~CParticleInstance()
{
	Destroy();
}

/*CRayParticleInstance::CRayParticleInstance()
{
#ifdef RAY_TO_AFTERIMAGE
	int i;
	for(i=0;i<RAY_VERTEX_COUNT*2;i+=2)
	{
		m_ParticleMesh[i].texCoord = Vector2(i+0.0f, 1.0f);
		m_ParticleMesh[i+1].texCoord = Vector2(i+1.0f, 0.0f);
	}
#else
	m_ParticleMesh[0].texCoord = Vector2(0.0f, 1.0f);
	m_ParticleMesh[1].texCoord = Vector2(0.0f, 0.0f);
	m_ParticleMesh[2].texCoord = Vector2(0.5f, 1.0f);
	m_ParticleMesh[3].texCoord = Vector2(0.5f, 0.0f);
	m_ParticleMesh[4].texCoord = Vector2(1.0f, 1.0f);
	m_ParticleMesh[5].texCoord = Vector2(1.0f, 0.0f);

	m_bStart = false;
#endif
}

CRayParticleInstance::~CRayParticleInstance()
{
}*/


TPTVertex * CParticleInstance::GetParticleMeshPointer()
{
	return m_ParticleMesh;
}

/*TPTVertex * CRayParticleInstance::GetParticleMeshPointer()
{
	return m_ParticleMesh;
}

void CRayParticleInstance::Transform(const Matrix * c_matLocal, const float c_fZRotation)
{
	assert(false && "NOT_REACHED");
}*/
