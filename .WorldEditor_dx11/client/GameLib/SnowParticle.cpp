#include "StdAfx.h"
#include "SnowParticle.h"
#include "../SphereLib/frustum.h"
#include "../EffectLib/EffectManager.h"
#include "FlyingObjectManager.h"
#include "MapManager.h"
#include <cstring>

const float c_fSnowDistance = 70000.0f;

std::vector<CSnowParticle*> CSnowParticle::ms_kVct_SnowParticlePool;

// Rain ground-splash throttle: denser on High/Ultra (see splashMod in Update).
static int s_rainController = 0;

// Ground splashes reuse rain2.mse (a LOOPING fishing effect). They were created and
// never destroyed: every drop left a permanent white dot on the ground and the
// effect list grew until FPS fell from 200 to 30. Track them in a small ring and
// kill each one after a short life; hard cap on live splashes.
namespace
{
	enum { RAIN_SPLASH_CAP = 48 };
	const DWORD RAIN_SPLASH_LIFE_MS = 380;
	struct SRainSplash { int iIndex; DWORD dwBorn; };
	SRainSplash s_akRainSplash[RAIN_SPLASH_CAP];
	int s_iRainSplashHead = 0;
	int s_iRainSplashCount = 0;

	void RainSplash_Kill(SRainSplash& r)
	{
		if (r.iIndex >= 0)
			CEffectManager::Instance().DestroyEffectInstance((DWORD)r.iIndex);
		r.iIndex = -1;
	}

	void RainSplash_Expire(DWORD dwNow)
	{
		while (s_iRainSplashCount > 0)
		{
			const int iTail = (s_iRainSplashHead - s_iRainSplashCount + RAIN_SPLASH_CAP) % RAIN_SPLASH_CAP;
			SRainSplash& r = s_akRainSplash[iTail];
			if (r.iIndex >= 0 && (dwNow - r.dwBorn) < RAIN_SPLASH_LIFE_MS)
				break;
			RainSplash_Kill(r);
			--s_iRainSplashCount;
		}
	}

	void RainSplash_Push(int iIndex, DWORD dwNow)
	{
		if (iIndex < 0)
			return;
		if (s_iRainSplashCount == RAIN_SPLASH_CAP)
		{
			const int iTail = (s_iRainSplashHead - s_iRainSplashCount + RAIN_SPLASH_CAP) % RAIN_SPLASH_CAP;
			RainSplash_Kill(s_akRainSplash[iTail]);
			--s_iRainSplashCount;
		}
		s_akRainSplash[s_iRainSplashHead].iIndex = iIndex;
		s_akRainSplash[s_iRainSplashHead].dwBorn = dwNow;
		s_iRainSplashHead = (s_iRainSplashHead + 1) % RAIN_SPLASH_CAP;
		++s_iRainSplashCount;
	}
}

void CSnowParticle::DestroyAllRainSplashes()
{
	while (s_iRainSplashCount > 0)
	{
		const int iTail = (s_iRainSplashHead - s_iRainSplashCount + RAIN_SPLASH_CAP) % RAIN_SPLASH_CAP;
		RainSplash_Kill(s_akRainSplash[iTail]);
		--s_iRainSplashCount;
	}
}

void CSnowParticle::SetCameraVertex(const Vector3 & rv3Up, const Vector3 & rv3Cross)
{
	// On normal (non-snow) maps, orient the billboard along fall direction (slanted rain),
	// not pure vertical (0,0,1) which looked like "straight down" rods.
	const bool bSnowMap = Frustum::Instance().IsSnowMap();
	const bool bUseSnow = bSnowMap || Frustum::Instance().bSnowMode;
	if (!bUseSnow)
	{
		// Camera-facing streak with mild wind tilt (readable from top-down).
		Vector3 up = rv3Up;
		Vector3 across = rv3Cross;
		Vec3Normalize(&up, &up);
		Vec3Normalize(&across, &across);
		// Motion streak = fall direction projected on the screen plane. From the
		// top-down camera the fall is mostly along the view, so the streak shrinks
		// to a short dash (real perspective) instead of a long white rod.
		float fLenMul = 1.0f;
		Vector3 fall = m_v3Velocity;
		if (Vec3LengthSq(&fall) > 1.0f)
		{
			Vec3Normalize(&fall, &fall);
			Vector3 viewDir;
			Vec3Cross(&viewDir, &up, &across);
			Vec3Normalize(&viewDir, &viewDir);
			const float fAlong = Vec3Dot(&fall, &viewDir);
			Vector3 proj = fall - viewDir * fAlong;
			const float fProjLen = sqrtf(Vec3LengthSq(&proj));
			if (fProjLen > 0.05f)
			{
				up = proj / fProjLen;
				Vec3Cross(&across, &viewDir, &up);
				if (Vec3LengthSq(&across) < 1e-6f)
					across = rv3Cross;
				Vec3Normalize(&across, &across);
			}
			// Keep at least ~60% length: from the high game camera the true projection
			// is tiny and the drops vanished.
			fLenMul = (fProjLen < 0.60f) ? 0.60f : ((fProjLen > 1.0f) ? 1.0f : fProjLen);
		}
		m_v3Up = up * (m_fHalfHeight * fLenMul);
		m_v3Cross = across * m_fHalfWidth;
	}
	else if (bSnowMap)
	{
		// SNOW MAP (exact like Nidavelir): spin the billboard so flakes tumble as they fall.
		m_fAngle += m_fRotationSpeed / 5.0f;

		Matrix matRotation;
		MatrixRotationY(&matRotation, m_fAngle);

		Vector4 transformedUp, transformedCross;
		Vec3Transform(&transformedUp, &rv3Up, &matRotation);
		Vec3Transform(&transformedCross, &rv3Cross, &matRotation);

		m_v3Up = Vector3(transformedUp.x, transformedUp.y, transformedUp.z) * m_fHalfWidth;
		m_v3Cross = Vector3(transformedCross.x, transformedCross.y, transformedCross.z) * m_fHalfHeight;
	}
	else
	{
		// SNOW TOGGLE (Ninsoare): simple camera-facing flakes, no rotation.
		m_v3Up = rv3Up * m_fHalfWidth;
		m_v3Cross = rv3Cross * m_fHalfHeight;
	}
}

bool CSnowParticle::IsActivate()
{
	return m_bActivate;
}

void CSnowParticle::Update(float fElapsedTime, const Vector3 & c_rv3Pos)
{
	m_v3Position += m_v3Velocity * fElapsedTime;

	m_v3Position.x += m_v3Cross.x * sin(m_fcurRadian) / 10.0f;
	m_v3Position.y += m_v3Cross.y * sin(m_fcurRadian) / 10.0f;
	m_fcurRadian += m_fPeriod * fElapsedTime;

	if (m_v3Position.z < c_rv3Pos.z - 500.0f)
	{
		// Rain ground splash — denser/closer/larger on High/Ultra
		if (Frustum::Instance().selectRainFrustun > 0
			&& !Frustum::Instance().IsSnowMap()
			&& !Frustum::Instance().bSnowMode)
		{
			const int gfx = Frustum::Instance().graphicsLevel; // 0 low, 1 med, 2 high/ultra
			const int splashMod = (gfx >= 2) ? 2 : ((gfx >= 1) ? 4 : 8); // Ultra: every 2nd tick slot
			if ((s_rainController % splashMod) == 0)
			{
				const float dx = m_v3Position.x - c_rv3Pos.x;
				const float dy = m_v3Position.y - c_rv3Pos.y;
				const float distSq = dx * dx + dy * dy;
				const float minDist = 60.0f;   // skip under feet only
				const float maxDist = (gfx >= 2) ? 4500.0f : 2800.0f;
				if (distSq >= minDist * minDist && distSq <= maxDist * maxDist)
				{
					CMapManager* pMapMgr = CFlyingManager::Instance().GetMapManagerPtr();
					if (pMapMgr)
					{
						float fGroundHeight = pMapMgr->GetHeight(m_v3Position.x, m_v3Position.y);
						float fScale = 1.0f;
						if (gfx >= 2)
							fScale = (Frustum::Instance().selectRainFrustun >= 25) ? 2.2f : 1.75f;
						else if (gfx >= 1)
							fScale = 1.25f;
						else
							fScale = 0.85f;
						const DWORD dwNow = GetTickCount();
						RainSplash_Expire(dwNow);
						const int iSplash = CEffectManager::Instance().CreateEffect(
							"d:/ymir work/effect/etc/fishing/rain2.mse",
							Vector3(m_v3Position.x, m_v3Position.y, fGroundHeight),
							Vector3(0.0f, 0.0f, 0.0f),
							fScale);
						RainSplash_Push(iSplash, dwNow);
					}
				}
			}
		}
		m_bActivate = false;
	}
	else if (abs(m_v3Position.x - c_rv3Pos.x) > c_fSnowDistance)
		m_bActivate = false;
	else if (abs(m_v3Position.y - c_rv3Pos.y) > c_fSnowDistance)
		m_bActivate = false;

	s_rainController++;
	if (s_rainController >= 10)
	{
		s_rainController = 0;
		if (s_iRainSplashCount > 0)
			RainSplash_Expire(GetTickCount());
	}
}

void CSnowParticle::GetVerticies(SParticleVertex & rv3Vertex1, SParticleVertex & rv3Vertex2,
								 SParticleVertex & rv3Vertex3, SParticleVertex & rv3Vertex4)
{
	rv3Vertex1.v3Pos = m_v3Position - m_v3Cross - m_v3Up;
	rv3Vertex1.u = 0.0f;
	rv3Vertex1.v = 0.0f;

	rv3Vertex2.v3Pos = m_v3Position + m_v3Cross - m_v3Up;
	rv3Vertex2.u = 1.0f;
	rv3Vertex2.v = 0.0f;

	rv3Vertex3.v3Pos = m_v3Position - m_v3Cross + m_v3Up;
	rv3Vertex3.u = 0.0f;
	rv3Vertex3.v = 1.0f;

	rv3Vertex4.v3Pos = m_v3Position + m_v3Cross + m_v3Up;
	rv3Vertex4.u = 1.0f;
	rv3Vertex4.v = 1.0f;
}

void CSnowParticle::Init(const Vector3 & c_rv3Pos)
{
	float fRot = frandom(0.0f, 36000.0f) / 100.0f;
	float fDistance = frandom(0.0f, c_fSnowDistance) / 10.0f;

	m_v3Position.x = c_rv3Pos.x + fDistance*sin((double)ToRadian(fRot));
	m_v3Position.y = c_rv3Pos.y + fDistance*cos((double)ToRadian(fRot));
	m_v3Position.z = c_rv3Pos.z + frandom(1500.0f, 2000.0f);
	m_v3Velocity.x = 0.0f;
	m_v3Velocity.y = 0.0f;
	m_bActivate = true;
	m_bChangedSize = false;
	m_fcurRadian = frandom(-1.6f, 1.6f);
	m_fAmplitude = frandom(1.0f, 3.0f);

	const bool bSnowMap = Frustum::Instance().IsSnowMap();
	const bool bUseSnow = bSnowMap || Frustum::Instance().bSnowMode;
	if (!bUseSnow)
	{
		// Thin × long camera cards (top-down Metin2). World-stretch along fall
		// foreshortens into Minecraft cubes when the cam looks down.
		const float storm = (Frustum::Instance().selectRainFrustun == 25) ? 1.40f : 1.0f;
		const float drizzle = (Frustum::Instance().selectRainFrustun == 8) ? 0.85f : 1.0f;
		const float rain = (Frustum::Instance().selectRainFrustun == 16) ? 1.12f : 1.0f;
		const float windXY = frandom(1400.0f, 2600.0f) * storm * drizzle * rain;
		const float windAngle = frandom(0.35f, 1.15f);
		m_v3Velocity.x = cosf(windAngle) * windXY;
		m_v3Velocity.y = sinf(windAngle) * windXY * 0.65f;
		if (Frustum::Instance().selectRainFrustun == 8)
			m_v3Velocity.z = frandom(-3200.0f, -5200.0f) * drizzle;
		else if (Frustum::Instance().selectRainFrustun == 25)
			m_v3Velocity.z = frandom(-4600.0f, -7600.0f) * storm;
		else
			m_v3Velocity.z = frandom(-3800.0f, -6200.0f) * rain;
		// Visible thin streaks (too thin + soft alpha made air drops invisible).
		m_fHalfWidth = frandom(2.6f, 4.4f) * storm;
		m_fHalfHeight = frandom(75.0f, 125.0f) * storm * rain;
		if (Frustum::Instance().selectRainFrustun == 8)
			m_fHalfHeight *= 0.85f;
		else if (Frustum::Instance().selectRainFrustun == 25)
			m_fHalfHeight *= 1.20f;
		float gfxMul = 1.0f;
		if (Frustum::Instance().graphicsLevel >= 2)
			gfxMul = 1.10f;
		else if (Frustum::Instance().graphicsLevel <= 0)
			gfxMul = 0.85f;
		m_fHalfWidth *= gfxMul;
		m_fHalfHeight *= gfxMul;
		m_fPeriod = 0.1f;
	}
	else if (bSnowMap)
	{
		// SNOW MAP (exact like Nidavelir): drifting flakes with wind + tumble rotation, size varies.
		// Intensity follows the weather button — Furtuna (selectRainFrustun==25) blows into a blizzard.
		fRot = frandom(0.0f, 36000.0f) / 10.0f;
		m_v3Position.x = c_rv3Pos.x + fDistance * sin((double)ToRadian(fRot));
		m_v3Position.y = c_rv3Pos.y + fDistance * cos((double)ToRadian(fRot));

		const float fSpeedFactor = (Frustum::Instance().selectRainFrustun == 25) ? 1.75f : 0.75f;
		m_v3Velocity.x = fSpeedFactor * fDistance * -cos((double)ToRadian(fRot)) + frandom(-1.0f, 1.0f); // wind
		m_v3Velocity.y = fSpeedFactor * fDistance * -sin((double)ToRadian(fRot)) + frandom(-1.0f, 1.0f); // wind
		m_v3Velocity.z = fSpeedFactor * frandom(-200.0f, -1000.0f);

		const float fSizeFactor = frandom(0.2f, 0.4f);
		m_fHalfWidth = fSizeFactor * frandom(25.0f, 40.0f);
		m_fHalfHeight = m_fHalfWidth;

		m_fPeriod = frandom(1.5f, 5.0f);
		m_fRotationSpeed = frandom(-1.0f, 1.0f); // billboard tumble speed

		const float windForce = (float)(rand() % 100) / 1000.0f;
		m_v3Position += Vector3(windForce, 0, windForce);
	}
	else
	{
		// SNOW TOGGLE (Ninsoare button): old simple version — slow straight fall, small flakes.
		m_v3Velocity.z = frandom(-50.0f, -200.0f);
		m_fHalfWidth = frandom(2.0f, 7.0f);
		m_fHalfHeight = m_fHalfWidth;
		m_fPeriod = frandom(1.5f, 5.0f);
	}
}

CSnowParticle * CSnowParticle::New()
{
	if (ms_kVct_SnowParticlePool.empty())
	{
		return new CSnowParticle;
	}

	CSnowParticle * pParticle = ms_kVct_SnowParticlePool.back();
	ms_kVct_SnowParticlePool.pop_back();
	return pParticle;
}

void CSnowParticle::Delete(CSnowParticle * pSnowParticle)
{
	ms_kVct_SnowParticlePool.push_back(pSnowParticle);
}

void CSnowParticle::DestroyPool()
{
	stl_wipe(ms_kVct_SnowParticlePool);
}

CSnowParticle::CSnowParticle()
{
}
CSnowParticle::~CSnowParticle()
{
}
