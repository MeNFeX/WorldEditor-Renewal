#pragma once

#include "../eterLib/GrpMathType.h"

struct SParticleVertex
{
	Vector3 v3Pos;
	float u, v;
};

struct BlurVertex
{
	Vector3 pos;
	FLOAT       rhw;
    DWORD       color;
	FLOAT		tu, tv;

	static const DWORD FVF;

	BlurVertex(Vector3 p, float w,DWORD c,float u,float v):pos(p),rhw(w),color(c),tu(u),tv(v) {}
	BlurVertex(const Vector3& p, DWORD c, float u, float v): pos(p.x, p.y, p.z), rhw(1.0f), color(c), tu(u), tv(v) {}
	~BlurVertex(){};
};

class CSnowParticle
{
	public:
		CSnowParticle();
		~CSnowParticle();

		static CSnowParticle * New();
		static void Delete(CSnowParticle * pSnowParticle);
		static void DestroyPool();
		static void DestroyAllRainSplashes();

		void Init(const Vector3 & c_rv3Pos);
		void SetCameraVertex(const Vector3 & rv3Up, const Vector3 & rv3Cross);
		bool IsActivate();

		void Update(float fElapsedTime, const Vector3 & c_rv3Pos);
		const Vector3 & GetPosition() const { return m_v3Position; }
		const Vector3 & GetVelocity() const { return m_v3Velocity; }
		float GetHalfWidth() const { return m_fHalfWidth; }
		float GetHalfHeight() const { return m_fHalfHeight; }
		void GetVerticies(SParticleVertex & rv3Vertex1, SParticleVertex & rv3Vertex2,
						  SParticleVertex & rv3Vertex3, SParticleVertex & rv3Vertex4);

	protected:
		bool m_bActivate;
		bool m_bChangedSize;
		float m_fHalfWidth;
		float m_fHalfHeight;

		Vector3 m_v3Velocity;
		Vector3 m_v3Position;

		Vector3 m_v3Up;
		Vector3 m_v3Cross;

		float m_fPeriod;
		float m_fcurRadian;
		float m_fAmplitude;
		float m_fRotationSpeed;   // snow flake tumble speed (Nidavelir)
		float m_fAngle = 30.0f;   // accumulated billboard spin angle

	public:
		static std::vector<CSnowParticle*> ms_kVct_SnowParticlePool;
};
