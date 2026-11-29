/*
* Copyright (C) John W. Ratcliff, 2001.
* All rights reserved worldwide.
*
* This software is provided "as is" without express or implied
* warranties. You may freely copy and compile this source into
* applications you distribute provided that the copyright text
* below is included in the resulting source code, for example:
* "Portions Copyright (C) John W. Ratcliff, 2001"
*/

#include "StdAfx.h"
#include "frustum.h"
#include "../EterLib/StateManager.h"
#include "../EterLib/Camera.h"
#include "../EterPack/EterPackManager.h"
#include "../EterBase/Debug.h"
#include <algorithm>
#include <mutex>

ViewState Frustum::ViewVolumeTest(const Vector3d& c_v3Center, const float c_fRadius) const
{
	float newFrustrumExtension = 12.0f;

	// graphicsLevel 0 used 1.0 and culled almost everything vs terrain view radius.
	if (Frustum::Instance().graphicsLevel == 0)
		newFrustrumExtension = 11.0f;

	if (m_bUsingSphere)
	{
		Vector3 v(
			c_v3Center.x - m_v3Center.x,
			c_v3Center.y - m_v3Center.y,
			c_v3Center.z - m_v3Center.z);

		if ((c_fRadius * newFrustrumExtension + m_fRadius) * (c_fRadius * newFrustrumExtension + m_fRadius) < Vec3LengthSq(&v))
		{
			return VS_OUTSIDE;
		}
	}

	const int count = 6;

	Vector3 center = c_v3Center;

	int i;

	float distance[count];
	for (i = 0; i < count; i++)
	{
		distance[i] = PlaneDotCoord(&m_plane[i], &center);
		if (distance[i] <= -c_fRadius * newFrustrumExtension)
			return VS_OUTSIDE;
	}

	for (i = 0; i < count; i++)
	{
		if (distance[i] <= c_fRadius)
			return VS_PARTIAL;
	}

	return VS_INSIDE;
}

ViewState Frustum::ViewVolumeTestEffects(const Vector3d& c_v3Center, const float c_fRadius) const
{
	if (m_bUsingSphere)
	{
		Vector3 v(
			c_v3Center.x - m_v3Center.x,
			c_v3Center.y - m_v3Center.y,
			c_v3Center.z - m_v3Center.z);

		if ((c_fRadius + m_fRadius) * (c_fRadius + m_fRadius) < Vec3LengthSq(&v))
		{
			return VS_OUTSIDE;
		}
	}

	const int count = 6;

	Vector3 center = c_v3Center;

	int i;

	float distance[count];
	for (i = 0; i < count; i++)
	{
		distance[i] = PlaneDotCoord(&m_plane[i], &center);
		if (distance[i] <= -c_fRadius)
			return VS_OUTSIDE;
	}

	for (i = 0; i < count; i++)
	{
		if (distance[i] <= c_fRadius)
			return VS_PARTIAL;
	}

	return VS_INSIDE;
}

void Frustum::BuildViewFrustum(Matrix& mat)
{
	m_bUsingSphere = false;
	m_plane[0] = Plane(mat._13, mat._23, mat._33, mat._43);
	m_plane[1] = Plane(mat._14 - mat._13, mat._24 - mat._23, mat._34 - mat._33, mat._44 - mat._43);
	m_plane[2] = Plane(mat._14 + mat._11, mat._24 + mat._21, mat._34 + mat._31, mat._44 + mat._41);
	m_plane[3] = Plane(mat._14 - mat._11, mat._24 - mat._21, mat._34 - mat._31, mat._44 - mat._41);
	m_plane[4] = Plane(mat._14 + mat._12, mat._24 + mat._22, mat._34 + mat._32, mat._44 + mat._42);
	m_plane[5] = Plane(mat._14 - mat._12, mat._24 - mat._22, mat._34 - mat._32, mat._44 - mat._42);

	for (int i = 0; i < 6; i++)
		PlaneNormalize(&m_plane[i], &m_plane[i]);
}

void Frustum::BuildViewFrustum2(Matrix& mat, float fNear, float fFar, float fFov, float fAspect, const Vector3& vCamera, const Vector3& vLook)
{
	// fFov is degrees (CGraphicBase::SetPerspective). Using it as radians made the
	// early-out sphere wrong — at perspective 100% the radius exploded / collapsed
	// and frustum culling stopped matching the real view (huge FPS swing).
	float fViewLen = fFar - fNear;
	const float fHalfFovRad = (fFov * (3.14159265358979323846f / 180.0f)) * 0.5f;
	float fH = fViewLen * tanf(fHalfFovRad);
	float fW = fH * fAspect;
	Vector3 P(0.0f, 0.0f, fNear + fViewLen * 0.5f);
	Vector3 Q(fW, fH, fViewLen);
	Vector3 PQ = P - Q;
	m_fRadius = Vec3Length(&PQ);
	m_v3Center = vCamera + vLook * (fNear + fViewLen * 0.5f);
	BuildViewFrustum(mat);
	m_bUsingSphere = true;
}
