#include "StdAfx.h"
#include "PythonBackground.h"
#include "../eterlib/Camera.h"
#include "../eterBase/Timer.h"

//////////////////////////////////////////////////////////////////////////
// 메세지

extern void SetHeightLog(bool isLog);

float CCamera::CAMERA_MIN_DISTANCE = 200.0f;
float CCamera::CAMERA_MAX_DISTANCE = 2500.0f;

void CCamera::ProcessTerrainCollision()
{
	CPythonBackground & rPythonBackground = CPythonBackground::Instance();
	Vector3 v3CollisionPoint;

	// Height floor under the eye (rays miss when already under the mesh).
	const float fTerrainZ = rPythonBackground.GetHeight(m_v3Eye.x, m_v3Eye.y);
	const float fMinEyeZ = fTerrainZ + 2.0f * m_fTerrainCollisionRadius;
	bool bCantGoDown = false;

	if (m_v3Eye.z < fMinEyeZ)
	{
		bCantGoDown = true;
		// ONE soft pitch step onto the orbit sphere ? the old Pitch(2)*16 loop
		// fought mouse-up every frame and made the camera tremble at low angles.
		const float fDeficit = fMinEyeZ - m_v3Eye.z;
		const float fDist = fMAX(1.0f, GetDistance());
		float fDeltaDeg = (fDeficit / fDist) * (180.0f / 3.14159265f) * 1.0f;
		// Soft cap ? 6°/frame fought mouse look and jittered on slopes at ~40 FPS.
		if (fDeltaDeg > 2.5f)
			fDeltaDeg = 2.5f;
		if (fDeltaDeg > 0.05f)
			Pitch(fDeltaDeg);

		if (m_v3Eye.z < fMinEyeZ)
		{
			Vector3 v3NewEye = m_v3Eye;
			// Partial lift ? hard Z snap each frame read as camera tremble.
			v3NewEye.z = m_v3Eye.z + (fMinEyeZ - m_v3Eye.z) * 0.55f;
			if (v3NewEye.z < fMinEyeZ - 0.5f)
				v3NewEye.z = fMinEyeZ;
			SetEye(v3NewEye);
		}
	}
	else if (rPythonBackground.GetPickingPointWithRayOnlyTerrain(m_kTargetToCameraBottomRay, &v3CollisionPoint))
	{
		bCantGoDown = true;
		Vector3 v3CheckVector = m_v3Eye - 2.0f * m_fTerrainCollisionRadius * m_v3Up;
		v3CheckVector.z = rPythonBackground.GetHeight(floorf(v3CheckVector.x), floorf(v3CheckVector.y));
		Vector3 v3NewEye = v3CheckVector + 2.0f * m_fTerrainCollisionRadius * m_v3Up;
		if (v3NewEye.z > m_v3Eye.z)
			SetEye(v3NewEye);
	}

	if (rPythonBackground.GetPickingPointWithRayOnlyTerrain(m_kCameraBottomToTerrainRay, &v3CollisionPoint))
	{
		bCantGoDown = true;
		auto d3dd = (m_v3Eye - v3CollisionPoint);
		if (Vec3Length(&d3dd) < 2.0f * m_fTerrainCollisionRadius)
		{
			Vector3 v3NewEye = v3CollisionPoint + 2.0f * m_fTerrainCollisionRadius * m_v3Up;
			if (v3NewEye.z > m_v3Eye.z)
				SetEye(v3NewEye);
		}
	}

	SetCameraState(bCantGoDown ? CAMERA_STATE_CANTGODOWN : CAMERA_STATE_NORMAL);
/*
	if (rPythonBackground.GetPickingPointWithRayOnlyTerrain(m_kCameraFrontToTerrainRay, &v3CollisionPoint))
	{
		if (Vec3Length(&(m_v3Eye - v3CollisionPoint)) < 4.0f * m_fTerrainCollisionRadius)
		{
			Vector3 v3NewEye = v3CollisionPoint - 4.0f * m_fTerrainCollisionRadius * m_v3View;
			//printf("CameraFrontToTerrain new %f > old %f", v3NewEye.z, m_v3Eye.z);
			SetEye(v3NewEye);
		}
	}

	if (rPythonBackground.GetPickingPointWithRayOnlyTerrain(m_kCameraBackToTerrainRay, &v3CollisionPoint))
	{
		if (Vec3Length(&(m_v3Eye - v3CollisionPoint)) < m_fTerrainCollisionRadius)
		{
			Vector3 v3NewEye = v3CollisionPoint + m_fTerrainCollisionRadius * m_v3View;
			//printf("CameraBackToTerrain new %f > old %f", v3NewEye.z, m_v3Eye.z);
			SetEye(v3NewEye);
		}
	}

	// Left
	if (rPythonBackground.GetPickingPointWithRayOnlyTerrain(m_kCameraLeftToTerrainRay, &v3CollisionPoint))
	{
		SetCameraState(CAMERA_STATE_CANTGOLEFT);
		if (Vec3Length(&(m_v3Eye - v3CollisionPoint)) < 3.0f * m_fTerrainCollisionRadius)
		{
			Vector3 v3NewEye = v3CollisionPoint + 3.0f * m_fTerrainCollisionRadius * m_v3Cross;
			//printf("CameraLeftToTerrain new %f > old %f", v3NewEye.z, m_v3Eye.z);
			SetEye(v3NewEye);
		}
	}
	else
		SetCameraState(CAMERA_STATE_NORMAL);

	// Right
	if (rPythonBackground.GetPickingPointWithRayOnlyTerrain(m_kCameraRightToTerrainRay, &v3CollisionPoint))
	{
		SetCameraState(CAMERA_STATE_CANTGORIGHT);
		if (Vec3Length(&(m_v3Eye - v3CollisionPoint)) < 3.0f * m_fTerrainCollisionRadius)
		{
			Vector3 v3NewEye = v3CollisionPoint - 3.0f * m_fTerrainCollisionRadius * m_v3Cross;
			//printf("CameraRightToTerrain new %f > old %f", v3NewEye.z, m_v3Eye.z);
			SetEye(v3NewEye);
		}
	}
	else
		SetCameraState(CAMERA_STATE_NORMAL);
	*/
}

struct CameraCollisionChecker
{
	bool m_isBlocked;
	std::vector<Vector3>* m_pkVct_v3Position;
	CDynamicSphereInstance * m_pdsi;

	CameraCollisionChecker(CDynamicSphereInstance * pdsi, std::vector<Vector3>* pkVct_v3Position) : m_pdsi(pdsi), m_pkVct_v3Position(pkVct_v3Position), m_isBlocked(false)
	{
	}
	void operator () (CGraphicObjectInstance* pOpponent)
	{
		if (pOpponent->CollisionDynamicSphere(*m_pdsi))
 		{
			m_pkVct_v3Position->push_back(pOpponent->GetPosition());
			m_isBlocked = true;
 		}
	}
};

void CCamera::ProcessBuildingCollision()
{
	float fMoveAmountSmall = 2.0f;
	float fMoveAmountLarge = 4.0f;

	Vector3 v3CheckVector;

	CDynamicSphereInstance s;
	s.fRadius = m_fObjectCollisionRadius;
	s.v3LastPosition = m_v3Eye;

	Vector3d aVector3d;
	aVector3d.Set(m_v3Eye.x, m_v3Eye.y, m_v3Eye.z);

	// 뒤

	CCullingManager & rkCullingMgr = CCullingManager::Instance();

	{
		v3CheckVector = m_v3Eye - m_fObjectCollisionRadius * m_v3View;
		s.v3Position = v3CheckVector;

		std::vector<Vector3> kVct_kPosition;
		CameraCollisionChecker kCameraCollisionChecker(&s, &kVct_kPosition);
		rkCullingMgr.ForInRange(aVector3d, m_fObjectCollisionRadius, &kCameraCollisionChecker);
		bool bCollide = kCameraCollisionChecker.m_isBlocked;

		if (bCollide)
		{
			if (m_v3AngularVelocity.y > 0.0f)
			{
				m_v3AngularVelocity.y = 0.0f;
				m_v3AngularVelocity.z += fMoveAmountLarge;
			}
			//		m_v3AngularVelocity.y = fMAX(fMoveAmountSmall, m_v3AngularVelocity.y);
			//// 		m_v3AngularVelocity.y += fMoveAmountSmall;

			if (kVct_kPosition.size() > 1)
			{
				//			m_v3AngularVelocity.z = fMAX(fMoveAmountSmall, m_v3AngularVelocity.z);
				m_v3AngularVelocity.z += fMoveAmountSmall;
			}
			else
			{
				auto d3dd = (kVct_kPosition[0] - m_v3Eye);
				Vec3Cross(&v3CheckVector, &d3dd, &m_v3View);
				float fDot = Vec3Dot(&v3CheckVector, &m_v3Up);
				if (fDot < 0)
				{
					//				m_v3AngularVelocity.x = fMIN(-fMoveAmountSmall, m_v3AngularVelocity.x);
					m_v3AngularVelocity.x -= fMoveAmountSmall;
				}
				else if (fDot > 0)
				{
					//				m_v3AngularVelocity.x = fMAX(fMoveAmountSmall, m_v3AngularVelocity.x);
					m_v3AngularVelocity.x += fMoveAmountSmall;
				}
				else
				{
					//				m_v3AngularVelocity.z = fMAX(fMoveAmountSmall, m_v3AngularVelocity.z);
					m_v3AngularVelocity.z += fMoveAmountSmall;
				}
			}
		}
	}

	// 위
	{
		v3CheckVector = m_v3Eye + 2.0f * m_fObjectCollisionRadius * m_v3Up;
		s.v3Position = v3CheckVector;

		std::vector<Vector3> kVct_kPosition;
		CameraCollisionChecker kCameraCollisionChecker(&s, &kVct_kPosition);
		rkCullingMgr.ForInRange(aVector3d, m_fObjectCollisionRadius, &kCameraCollisionChecker);
		bool bCollide = kCameraCollisionChecker.m_isBlocked;

		if (bCollide)
		{
			m_v3AngularVelocity.z = fMIN(-fMoveAmountSmall, m_v3AngularVelocity.y);
	// 		m_v3AngularVelocity.z -= 1.0f;
		}
	}

	// 좌
	{
		v3CheckVector = m_v3Eye + 3.0f * m_fObjectCollisionRadius * m_v3Cross;
		s.v3Position = v3CheckVector;

		std::vector<Vector3> kVct_kPosition;
		CameraCollisionChecker kCameraCollisionChecker(&s, &kVct_kPosition);
		rkCullingMgr.ForInRange(aVector3d, m_fObjectCollisionRadius, &kCameraCollisionChecker);
		bool bCollide = kCameraCollisionChecker.m_isBlocked;

		if (bCollide)
		{
			if (m_v3AngularVelocity.x > 0.0f)
			{
				m_v3AngularVelocity.x = 0.0f;
				m_v3AngularVelocity.y += fMoveAmountLarge;
			}
		}
	}

	// 우
	{
		v3CheckVector = m_v3Eye - 3.0f * m_fObjectCollisionRadius * m_v3Cross;
		s.v3Position = v3CheckVector;

		std::vector<Vector3> kVct_kPosition;
		CameraCollisionChecker kCameraCollisionChecker(&s, &kVct_kPosition);
		rkCullingMgr.ForInRange(aVector3d, m_fObjectCollisionRadius, &kCameraCollisionChecker);
		bool bCollide = kCameraCollisionChecker.m_isBlocked;

		if (bCollide)
		{
			if (m_v3AngularVelocity.x < 0.0f)
			{
				m_v3AngularVelocity.x = 0.0f;
				m_v3AngularVelocity.y += fMoveAmountLarge;
			}
		}
	}

	// 아래
	{
		v3CheckVector = m_v3Eye - 2.0f * m_fTerrainCollisionRadius * m_v3Up;
		s.v3Position = v3CheckVector;

		std::vector<Vector3> kVct_kPosition;
		CameraCollisionChecker kCameraCollisionChecker(&s, &kVct_kPosition);
		rkCullingMgr.ForInRange(aVector3d, m_fObjectCollisionRadius, &kCameraCollisionChecker);
		bool bCollide = kCameraCollisionChecker.m_isBlocked;

		if (bCollide)
		{
			if (m_v3AngularVelocity.z < 0.0f)
			{
				m_v3AngularVelocity.z = 0.0f;
				m_v3AngularVelocity.y += fMoveAmountLarge;
			}
		}
	}

	// 앞
	{
		v3CheckVector = m_v3Eye + 4.0f * m_fObjectCollisionRadius * m_v3View;
		s.v3Position = v3CheckVector;

		std::vector<Vector3> kVct_kPosition;
		CameraCollisionChecker kCameraCollisionChecker(&s, &kVct_kPosition);
		rkCullingMgr.ForInRange(aVector3d, m_fObjectCollisionRadius, &kCameraCollisionChecker);
		bool bCollide = kCameraCollisionChecker.m_isBlocked;

		if (bCollide)
		{
			if (m_v3AngularVelocity.y > 0.0f)
			{
				m_v3AngularVelocity.y = 0.0f;
				m_v3AngularVelocity.z += fMoveAmountLarge;
			}
			//		m_v3AngularVelocity.y = fMAX(fMoveAmountSmall, m_v3AngularVelocity.y);
			//// 		m_v3AngularVelocity.y += fMoveAmountSmall;

			if (kVct_kPosition.size() > 1)
			{
				//			m_v3AngularVelocity.z = fMAX(fMoveAmountSmall, m_v3AngularVelocity.z);
				m_v3AngularVelocity.z += fMoveAmountSmall;
			}
			else
			{
				auto d3dd = (kVct_kPosition[0] - m_v3Eye);
				Vec3Cross(&v3CheckVector, &d3dd, &m_v3View);
				float fDot = Vec3Dot(&v3CheckVector, &m_v3Up);
				if (fDot < 0)
				{
					//				m_v3AngularVelocity.x = fMIN(-fMoveAmountSmall, m_v3AngularVelocity.x);
					m_v3AngularVelocity.x -= fMoveAmountSmall;
				}
				else if (fDot > 0)
				{
					//				m_v3AngularVelocity.x = fMAX(fMoveAmountSmall, m_v3AngularVelocity.x);
					m_v3AngularVelocity.x += fMoveAmountSmall;
				}
				else
				{
					//				m_v3AngularVelocity.z = fMAX(fMoveAmountSmall, m_v3AngularVelocity.z);
					m_v3AngularVelocity.z += fMoveAmountSmall;
				}
			}
		}
	}
}

void CCamera::Update()
{
// 	ProcessBuildingCollision();

	// EMA dt clamp [1ms, 33ms] ? camera only; sim keeps raw frame dt.
	float fRawDt = CTimer::Instance().GetElapsedSecond();
	if (fRawDt < 0.001f)
		fRawDt = 0.001f;
	if (fRawDt > 0.033f)
		fRawDt = 0.033f;
	static float s_fCamDt = 1.0f / 60.0f;
	s_fCamDt = s_fCamDt * 0.75f + fRawDt * 0.25f;
	const float fDt = s_fCamDt;

	// Cap per-frame look after a stall (accumulated cursor warp) so one frame
	// does not whip the view; mouse pixels still drive feel at steady 40 FPS.
	Vector3 v3Apply = m_v3AngularVelocity;
	const float fMaxLook = 12.0f;
	if (v3Apply.x > fMaxLook) v3Apply.x = fMaxLook;
	else if (v3Apply.x < -fMaxLook) v3Apply.x = -fMaxLook;
	if (v3Apply.z > fMaxLook) v3Apply.z = fMaxLook;
	else if (v3Apply.z < -fMaxLook) v3Apply.z = -fMaxLook;

	// Drag() already applied the sample ? don't double-rotate the same delta.
	if (!m_bDragLookApplied)
		RotateEyeAroundTarget(v3Apply.z, v3Apply.x);
	m_bDragLookApplied = false;

	float fNewDistance=fMAX(CAMERA_MIN_DISTANCE, fMIN( CAMERA_MAX_DISTANCE, GetDistance() - m_v3AngularVelocity.y ) );
	SetDistance(fNewDistance);

	if (m_bProcessTerrainCollision)
 		ProcessTerrainCollision();

	// Frame-rate independent drag/zoom coast.
	const float fDamp = powf(0.68f, fDt * 60.0f);
	m_v3AngularVelocity *= fDamp;
	if (fabs(m_v3AngularVelocity.x) < 0.08f)
		m_v3AngularVelocity.x = 0.0f;
	if (fabs(m_v3AngularVelocity.y) < 0.08f)
		m_v3AngularVelocity.y = 0.0f;
	if (fabs(m_v3AngularVelocity.z) < 0.08f)
		m_v3AngularVelocity.z = 0.0f;

	// Keep look-at height stable while zooming. Coupling it to distance tilted the
	// view every zoom step so the sky slid over gates/mountains and UI names jittered.
	SetTargetHeight(CAMERA_TARGET_STANDARD);

	// Cinematic
#ifdef __20040725_CAMERA_WORK__
	m_MovementPosition += m_MovementSpeed;

	if (0.0f != m_MovementPosition.m_fViewDir)
		MoveFront(m_MovementPosition.m_fViewDir);
	if (0.0f != m_MovementPosition.m_fCrossDir)
		MoveAlongCross(m_MovementPosition.m_fCrossDir);
	if (0.0f != m_MovementPosition.m_fUpDir)
		MoveVertical(m_MovementPosition.m_fUpDir);
#endif
}
