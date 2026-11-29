#pragma once
// Color-pass only. NEVER use on shadow casters.
//
// CameraColorCull_SphereNotVisible: eye-plane only (fast).
// Side/top/bottom off-screen culling for actors lives in InstanceBase /
// PythonTextTail via Frustum::ViewVolumeTestEffects with a large pad —
// actors never Frustum-Hide() (spawn-invisible bug), so color/update must
// apply the rectangular frustum themselves.
// Do NOT use a circular FOV cone — tighter at screen corners and cuts
// visible terrain/props (hard diagonal void on the right / bottom).

#include "Camera.h"

inline bool CameraColorCull_SphereNotVisible(const Vector3& center, float radius)
{
	CCamera* pCam = CCameraManager::Instance().GetCurrentCamera();
	if (!pCam)
		return false;

	Vector3 fwd = pCam->GetView();
	if (Vec3LengthSq(&fwd) < 0.01f)
		return false;
	Vec3Normalize(&fwd, &fwd);

	const Vector3& eye = pCam->GetEye();
	const Vector3 to(center.x - eye.x, center.y - eye.y, center.z - eye.z);
	const float along = Vec3Dot(&to, &fwd);

	// Sphere fully behind the eye plane (with small slack). Anything that still
	// intersects the near half-space stays — real frustum planes handle sides.
	const float pad = (radius > 40.0f) ? radius : 40.0f;
	return (along + pad) < 0.0f;
}

inline bool CameraColorCull_PointNotVisible(const Vector3& pos, float approxRadius = 80.0f)
{
	return CameraColorCull_SphereNotVisible(pos, approxRadius);
}
