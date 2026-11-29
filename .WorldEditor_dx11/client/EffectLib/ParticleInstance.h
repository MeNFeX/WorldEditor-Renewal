#pragma once

#include "../eterlib/GrpBase.h"
#include "../eterLib/Pool.h"
#include "EffectUpdateDecorator.h"
class CParticleProperty;
class CEmitterProperty;

class CParticleInstance
{
	friend class CParticleSystemData;
	friend class CParticleSystemInstance;

	friend class NEffectUpdateDecorator::CBaseDecorator;
	friend class NEffectUpdateDecorator::CAirResistanceDecorator;
	friend class NEffectUpdateDecorator::CGravityDecorator;
	friend class NEffectUpdateDecorator::CRotationDecorator;

	public:
		CParticleInstance();
		~CParticleInstance();

		float GetRadiusApproximation();

		BOOL Update(float fElapsedTime, float fAngle);
		//virtual void Transform(const Matrix * c_matLocal, const float c_fZRotation)=0;
		//virtual void Transform(const Matrix * c_matLocal = NULL)=0;

		//virtual TPTVertex * GetParticleMeshPointer() = 0;

		//__forceinline float GetLifePercentage()
		//{
		//	return m_fLifePercentage;
			//return (m_fLifeTime - m_fLastLifeTime) / m_fLifeTime;
		//}

		//virtual void DeleteThis() = 0;

	protected:
		//float				m_fLifePercentage;
		Vector3			m_v3StartPosition;

		Vector3			m_v3Position;
		Vector3			m_v3LastPosition;
		Vector3			m_v3Velocity;

		Vector2			m_v2HalfSize;
		Vector2			m_v2Scale;

		float				m_fRotation;
#ifdef WORLD_EDITOR
		Color			m_Color;
#else
		DWORDCOLOR			m_dcColor;
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		DWORD				m_dwSkillColor;
#endif

		BYTE				m_byTextureAnimationType;
		float				m_fLastFrameTime;
		BYTE				m_byFrameIndex;

		float				m_fLifeTime;
		float				m_fLastLifeTime;

		CParticleProperty *	m_pParticleProperty;
		CEmitterProperty *	m_pEmitterProperty;

		float m_fAirResistance;
		float m_fRotationSpeed;
		float m_fGravity;

		NEffectUpdateDecorator::CBaseDecorator * m_pDecorator;
	public:
		static CParticleInstance* New();
		static void DestroySystem();

		void Transform(const Matrix * c_matLocal=NULL);
		void Transform(const Matrix * c_matLocal, const float c_fZRotation);
#ifdef WORLD_EDITOR
		Color GetColor() const { return m_Color; }
		DWORD GetBaseColorDw() const { return (DWORD)m_Color; }
#else
		DWORD GetBaseColorDw() const { return m_dcColor.m_dwColor; }
		DWORDCOLOR GetColor() const
		{
			// Same as DX9 Transform(): TFACTOR = skill RGB, keep particle alpha.
#ifdef ENABLE_SKILL_COLOR_SYSTEM
			if (m_dwSkillColor != 0 && m_dwSkillColor != 99999999)
			{
				Color sk(m_dwSkillColor);
				Color base(m_dcColor.m_dwColor);
				sk.a = base.a;
				DWORDCOLOR out;
				out.m_dwColor = (DWORD)sk;
				return out;
			}
#endif
			return m_dcColor;
		}
#endif

		TPTVertex * GetParticleMeshPointer();

		void SetScale(float x, float y) { m_v2Scale.x = x; m_v2Scale.y = y; }

		void DeleteThis();

		void Destroy();

	protected:
		void __Initialize();
		TPTVertex			m_ParticleMesh[4];
	public:
		static CDynamicPool<CParticleInstance> ms_kPool;

};
