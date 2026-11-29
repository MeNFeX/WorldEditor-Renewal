#include "StdAfx.h"

#ifdef ENABLE_ITEM_STICKER_SYSTEM

#include "StickerMeshUtil.h"
#include "../EterGrnLib/ModelInstance.h"
#include "../EterGrnLib/Model.h"
#include "../EterGrnLib/Mesh.h"
#include "../../share/m2_item_sticker.hpp"
#include "../GameLib/ActorInstance.h"
#include "../EterPythonLib/PythonGraphic.h"
#include "../EterLib/Camera.h"
#include "../EterGrnLib/LODController.h"
#include <vector>

namespace
{
	bool StickerIntersectTriangle(const Vector3& c_orig, const Vector3& c_dir,
		const Vector3& c_v0, const Vector3& c_v1, const Vector3& c_v2,
		float* pu, float* pv, float* pt)
	{
		const Vector3 edge1 = c_v1 - c_v0;
		const Vector3 edge2 = c_v2 - c_v0;
		Vector3 pvec;
		Vec3Cross(&pvec, &c_dir, &edge2);

		float det = Vec3Dot(&edge1, &pvec);
		Vector3 tvec;
		if (det > 0.0f)
			tvec = c_orig - c_v0;
		else
		{
			tvec = c_v0 - c_orig;
			det = -det;
		}

		if (det < 0.0001f)
			return false;

		float u = Vec3Dot(&tvec, &pvec);
		if (u < 0.0f || u > det)
			return false;

		Vector3 qvec;
		Vec3Cross(&qvec, &tvec, &edge1);
		float v = Vec3Dot(&c_dir, &qvec);
		if (v < 0.0f || u + v > det)
			return false;

		float t = Vec3Dot(&edge2, &qvec);
		const float fInvDet = 1.0f / det;
		t *= fInvDet;
		u *= fInvDet;
		v *= fInvDet;

		*pu = u;
		*pv = v;
		*pt = t;
		return true;
	}
}

namespace StickerMeshUtil
{
	bool IsMeshSurfaceId(DWORD dwSurfaceId)
	{
		if (dwSurfaceId == 0)
			return false;
		if (IsPlaneSurfaceId(dwSurfaceId))
			return false;
		// Weapon stickers use the high bit; body/hair use packed mesh|triangle without that bit.
		if ((dwSurfaceId & STICKER_WEAPON_MESH_SURFACE_FLAG) != 0)
			return true;
		return (dwSurfaceId & 0x00FFFFFF) != 0;
	}

	bool IsPlaneSurfaceId(DWORD dwSurfaceId)
	{
		return (dwSurfaceId & 0xF0000000) == STICKER_PLANE_SURFACE_BASE;
	}

	void DecodeMeshSurfaceId(DWORD dwSurfaceId, int* pMeshIndex, int* pTriangleIndex)
	{
		if (!pMeshIndex || !pTriangleIndex)
			return;

		*pMeshIndex = static_cast<int>((dwSurfaceId >> 24) & 0x7F);
		*pTriangleIndex = static_cast<int>(dwSurfaceId & 0x00FFFFFF) - 1;
	}

	void BuildPickRay(int localX, int localY, int width, int height,
		const Matrix& matView, const Matrix& matProj,
		Vector3& outOrig, Vector3& outDir)
	{
		const float fWidth = static_cast<float>(width > 0 ? width : 1);
		const float fHeight = static_cast<float>(height > 0 ? height : 1);

		Vector3 v;
		v.x = -(((2.0f * localX) / fWidth) - 1.0f) / matProj._11;
		v.y = (((2.0f * localY) / fHeight) - 1.0f) / matProj._22;
		v.z = 1.0f;

		Matrix matViewInverse;
		MatrixInverse(&matViewInverse, NULL, &matView);

		outDir.x = v.x * matViewInverse._11 + v.y * matViewInverse._21 + v.z * matViewInverse._31;
		outDir.y = v.x * matViewInverse._12 + v.y * matViewInverse._22 + v.z * matViewInverse._32;
		outDir.z = v.x * matViewInverse._13 + v.y * matViewInverse._23 + v.z * matViewInverse._33;
		Vec3Normalize(&outDir, &outDir);

		outOrig.x = matViewInverse._41;
		outOrig.y = matViewInverse._42;
		outOrig.z = matViewInverse._43;
	}

	void BuildViewMatrix(const Vector3& vEye, const Vector3& vTarget, const Vector3& vUp, Matrix& outView)
	{
		MatrixLookAtRH(&outView, &vEye, &vTarget, &vUp);
	}

	void BuildPreviewProjMatrix(float width, float height, Matrix& outProj)
	{
		const float aspect = (height > 0.0f) ? (width / height) : 1.0f;
#ifdef AMERIA_CLIENT_DEBUG
		if (!(aspect > 0.00001f && aspect <= FLT_MAX))
		{
			MatrixPerspectiveFovRH(&outProj, ToRadian(10.0f), 1.0f, 100.0f, 15000.0f);
			return;
		}
#endif
		MatrixPerspectiveFovRH(&outProj, ToRadian(10.0f), aspect, 100.0f, 15000.0f);
	}

	struct SStickerMeshCpu
	{
		std::vector<TPNTVertex> vertices;
		std::vector<TIndex> indices;
	};

	static void BuildDeformVertsIfNeeded(CGrannyModelInstance* pModelInstance, std::vector<TPNTVertex>& deformVerts)
	{
		deformVerts.clear();
		if (!pModelInstance)
			return;

		CGrannyModel* pModel = pModelInstance->GetModel();
		if (!pModel)
			return;

		if (pModel->CanDeformPNTVertices() && pModel->GetDeformVertexCount() > 0)
		{
			deformVerts.resize(static_cast<size_t>(pModel->GetDeformVertexCount()));
			pModelInstance->DeformPNTVertices(&deformVerts[0]);
		}
	}

	// D3D11 weapon buffers are DYNAMIC. Map() defaults to WRITE_DISCARD, which drops the
	// real mesh and hands back undefined memory. Read the Granny CPU mesh instead.
	static bool CopyStickerMeshCpu(const CGrannyMesh* pMesh,
		const std::vector<TPNTVertex>* pDeformVerts,
		SStickerMeshCpu& out)
	{
		out.vertices.clear();
		out.indices.clear();
		if (!pMesh)
			return false;

		const granny_mesh* pgrnMesh = pMesh->GetGrannyMeshPointer();
		if (!pgrnMesh)
			return false;

		const int vtxCount = GrannyGetMeshVertexCount(pgrnMesh);
		const int idxCount = GrannyGetMeshIndexCount(pgrnMesh);
		if (vtxCount <= 0 || idxCount < 3)
			return false;

		out.indices.resize(static_cast<size_t>(idxCount));
		GrannyCopyMeshIndices(pgrnMesh, static_cast<granny_int32x>(sizeof(TIndex)), &out.indices[0]);

		if (pMesh->CanDeformPNTVertices() && pDeformVerts && !pDeformVerts->empty())
		{
			const int base = pMesh->GetVertexBasePosition();
			if (base < 0 || base + vtxCount > static_cast<int>(pDeformVerts->size()))
				return false;

			out.vertices.assign(pDeformVerts->begin() + base, pDeformVerts->begin() + base + vtxCount);
			return true;
		}

		out.vertices.resize(static_cast<size_t>(vtxCount));
		GrannyCopyMeshVertices(pgrnMesh, GrannyPNT332VertexType, &out.vertices[0]);
		return true;
	}

	static bool FetchStickerTriangle(const SStickerMeshCpu& geom, int tri, const Matrix* pMeshWorld,
		Vector3* p0, Vector3* p1, Vector3* p2)
	{
		if (!pMeshWorld || !p0 || !p1 || !p2 || tri < 0)
			return false;

		const int iBase = tri * 3;
		if (iBase + 2 >= static_cast<int>(geom.indices.size()))
			return false;

		const unsigned vtxCount = static_cast<unsigned>(geom.vertices.size());
		const unsigned i0 = geom.indices[static_cast<size_t>(iBase + 0)];
		const unsigned i1 = geom.indices[static_cast<size_t>(iBase + 1)];
		const unsigned i2 = geom.indices[static_cast<size_t>(iBase + 2)];
		if (i0 >= vtxCount || i1 >= vtxCount || i2 >= vtxCount)
			return false;

		Vec3TransformCoord(p0, &geom.vertices[i0].position, pMeshWorld);
		Vec3TransformCoord(p1, &geom.vertices[i1].position, pMeshWorld);
		Vec3TransformCoord(p2, &geom.vertices[i2].position, pMeshWorld);
		return true;
	}

	static bool GetTriangleWorldVertices(CGrannyModelInstance* pModelInstance, int iMeshIndex, int iTriangleIndex,
		Vector3* pV0, Vector3* pV1, Vector3* pV2)
	{
		if (!pModelInstance || !pV0 || !pV1 || !pV2)
			return false;

		CGrannyModel* pModel = pModelInstance->GetModel();
		if (!pModel)
			return false;

		if (iMeshIndex < 0 || iMeshIndex >= pModel->GetMeshCount())
			return false;

		const CGrannyMesh* pMesh = pModel->GetMeshPointer(iMeshIndex);
		if (!pMesh)
			return false;

		const granny_mesh* pgrnMesh = pMesh->GetGrannyMeshPointer();
		if (!pgrnMesh)
			return false;

		const int idxCount = GrannyGetMeshIndexCount(pgrnMesh);
		if (iTriangleIndex < 0 || (iTriangleIndex * 3 + 2) >= idxCount)
			return false;

		const Matrix* pMeshWorld = NULL;
		if (!pModelInstance->GetDeformedMeshWorldMatrix(iMeshIndex, &pMeshWorld) || !pMeshWorld)
			return false;

		std::vector<TPNTVertex> deformVerts;
		BuildDeformVertsIfNeeded(pModelInstance, deformVerts);

		SStickerMeshCpu geom;
		if (!CopyStickerMeshCpu(pMesh, deformVerts.empty() ? NULL : &deformVerts, geom))
			return false;

		return FetchStickerTriangle(geom, iTriangleIndex, pMeshWorld, pV0, pV1, pV2);
	}

	static void BuildFrameFromTriangle(const Vector3& v0, const Vector3& v1, const Vector3& v2,
		float fBaryU, float fBaryV,
		Vector3* pAnchor, Vector3* pTangent, Vector3* pBitangent, float* pHalfSize)
	{
		const Vector3 edge1 = v1 - v0;
		const Vector3 edge2 = v2 - v0;

		Vector3 vNormal;
		Vec3Cross(&vNormal, &edge1, &edge2);
		if (Vec3LengthSq(&vNormal) > 0.000001f)
			Vec3Normalize(&vNormal, &vNormal);
		else
			vNormal = Vector3(0.0f, 0.0f, 1.0f);

		*pAnchor = v0 + edge1 * fBaryU + edge2 * fBaryV;

		*pTangent = edge1;
		if (Vec3LengthSq(pTangent) > 0.000001f)
			Vec3Normalize(pTangent, pTangent);
		else
			*pTangent = Vector3(1.0f, 0.0f, 0.0f);

		Vec3Cross(pBitangent, &vNormal, pTangent);
		if (Vec3LengthSq(pBitangent) > 0.000001f)
			Vec3Normalize(pBitangent, pBitangent);
		else
			*pBitangent = Vector3(0.0f, 0.0f, 1.0f);

		const float fEdge1 = Vec3Length(&edge1);
		const float fEdge2 = Vec3Length(&edge2);
		float fBase = (fEdge1 < fEdge2 ? fEdge1 : fEdge2) * 0.35f;
		if (fBase < 5.0f)
			fBase = 5.0f;

		*pHalfSize = fBase;
	}

	void OrientDecalFrameToward(Vector3& vTangent, Vector3& vBitangent, const Vector3& vToward)
	{
		Vector3 vNormal;
		Vec3Cross(&vNormal, &vTangent, &vBitangent);
		if (Vec3LengthSq(&vNormal) < 0.000001f)
			return;
		if (Vec3Dot(&vNormal, &vToward) < 0.0f)
			vBitangent = -vBitangent;
	}

	bool PickModelInstance(CGrannyModelInstance* pModelInstance,
		const Vector3& vRayOrig, const Vector3& vRayDir,
		SPickResult* pResult)
	{
		if (!pModelInstance || !pResult)
			return false;

		CGrannyModel* pModel = pModelInstance->GetModel();
		if (!pModel)
			return false;

		std::vector<TPNTVertex> deformVerts;
		BuildDeformVertsIfNeeded(pModelInstance, deformVerts);
		const std::vector<TPNTVertex>* pDeformVerts = deformVerts.empty() ? NULL : &deformVerts;

		float fBestT = 100000000.0f;
		bool bFound = false;
		SPickResult best;

		const int meshCount = pModel->GetMeshCount();
		for (int m = 0; m < meshCount; ++m)
		{
			const CGrannyMesh* pMesh = pModel->GetMeshPointer(m);
			if (!pMesh)
				continue;

			const Matrix* pMeshWorld = NULL;
			if (!pModelInstance->GetDeformedMeshWorldMatrix(m, &pMeshWorld) || !pMeshWorld)
				continue;

			SStickerMeshCpu geom;
			if (!CopyStickerMeshCpu(pMesh, pDeformVerts, geom))
				continue;

			const int triCount = static_cast<int>(geom.indices.size() / 3);
			for (int tri = 0; tri < triCount; ++tri)
			{
				Vector3 v0, v1, v2;
				if (!FetchStickerTriangle(geom, tri, pMeshWorld, &v0, &v1, &v2))
					continue;

				float u = 0.0f;
				float v = 0.0f;
				float t = 0.0f;
				if (!StickerIntersectTriangle(vRayOrig, vRayDir, v0, v1, v2, &u, &v, &t))
					continue;
				if (t <= 0.0f || t >= fBestT)
					continue;

				fBestT = t;
				best.bHit = true;
				best.iMeshIndex = m;
				best.iTriangleIndex = tri;
				best.fBaryU = u;
				best.fBaryV = v;
				best.fDistance = t;
				best.vPos = vRayOrig + vRayDir * t;

				Vector3 e1 = v1 - v0;
				Vector3 e2 = v2 - v0;
				Vec3Cross(&best.vNormal, &e1, &e2);
				if (Vec3LengthSq(&best.vNormal) > 0.000001f)
					Vec3Normalize(&best.vNormal, &best.vNormal);
				else
					best.vNormal = Vector3(0.0f, 0.0f, 1.0f);

				bFound = true;
			}
		}

		if (bFound)
			*pResult = best;

		return bFound;
	}

	bool ComputeDecalFrameFromRay(CGrannyModelInstance* pModelInstance,
		const Vector3& vRayOrig, const Vector3& vRayDir,
		SPickResult* pPickResult,
		Vector3* pAnchor, Vector3* pTangent, Vector3* pBitangent, float* pHalfSize)
	{
		if (!pModelInstance || !pAnchor || !pTangent || !pBitangent || !pHalfSize)
			return false;

		SPickResult pick;
		if (!PickModelInstance(pModelInstance, vRayOrig, vRayDir, &pick))
			return false;

		if (pPickResult)
			*pPickResult = pick;

		Vector3 v0, v1, v2;
		if (!GetTriangleWorldVertices(pModelInstance, pick.iMeshIndex, pick.iTriangleIndex, &v0, &v1, &v2))
			return false;

		BuildFrameFromTriangle(v0, v1, v2, pick.fBaryU, pick.fBaryV, pAnchor, pTangent, pBitangent, pHalfSize);
		// Orientation lock is stored in STICKER_FLAG_FLIP_N at pick time (not camera-follow).
		return true;
	}

	bool ComputeDecalFrame(CGrannyModelInstance* pModelInstance,
		DWORD dwSurfaceId, WORD wU, WORD wV, WORD wScale,
		Vector3* pAnchor, Vector3* pTangent, Vector3* pBitangent, float* pHalfSize)
	{
		if (!pModelInstance || !pAnchor || !pTangent || !pBitangent || !pHalfSize)
			return false;

		if (IsMeshSurfaceId(dwSurfaceId))
		{
			int iMeshIndex = 0;
			int iTriangleIndex = 0;
			DecodeMeshSurfaceId(dwSurfaceId, &iMeshIndex, &iTriangleIndex);

			Vector3 v0, v1, v2;
			if (!GetTriangleWorldVertices(pModelInstance, iMeshIndex, iTriangleIndex, &v0, &v1, &v2))
				return false;

			const float fBaryU = static_cast<float>(wU) / static_cast<float>(STICKER_WORD_MAX);
			const float fBaryV = static_cast<float>(wV) / static_cast<float>(STICKER_WORD_MAX);
			BuildFrameFromTriangle(v0, v1, v2, fBaryU, fBaryV, pAnchor, pTangent, pBitangent, pHalfSize);
			return true;
		}

		return false;
	}

	bool BuildWeaponScreenPickRay(CActorInstance& rkActor, DWORD dwWeaponPart, WORD wU, WORD wV,
		Vector3& outOrig, Vector3& outDir)
	{
		return BuildPartScreenPickRay(rkActor, dwWeaponPart, wU, wV, outOrig, outDir);
	}

	bool BuildPartScreenPickRay(CActorInstance& rkActor, DWORD dwPart, WORD wU, WORD wV,
		Vector3& outOrig, Vector3& outDir)
	{
		if (dwPart >= rkActor.GetLODControllerCount())
			return false;

		Vector3 vMin;
		Vector3 vMax;
		if (!rkActor.GetBoundBox(dwPart, &vMin, &vMax))
			return false;

		const Matrix* pMeshWorld = NULL;
		CGrannyLODController* pPartLOD = rkActor.GetLODControllerPointer(dwPart);
		if (!pPartLOD || !pPartLOD->isModelInstance())
			return false;

		CGrannyModelInstance* pPartModel = pPartLOD->GetModelInstance();
		if (!pPartModel || !pPartModel->GetDeformedMeshWorldMatrix(0, &pMeshWorld) || !pMeshWorld)
			return false;

		UINT uWidth = 0;
		UINT uHeight = 0;
		CGraphicBase::GetBackBufferSize(&uWidth, &uHeight);
		const int screenWidth = uWidth > 0 ? static_cast<int>(uWidth) : 1;
		const int screenHeight = uHeight > 0 ? static_cast<int>(uHeight) : 1;

		CCamera* pCamera = CCameraManager::Instance().GetCurrentCamera();
		if (!pCamera)
			return false;

		auto& python_graphic = CPythonGraphic::Instance();
		Matrix matProj;
#ifdef AMERIA_CLIENT_DEBUG
		if (!(python_graphic.GetAspect() > 0.00001f && python_graphic.GetAspect() <= FLT_MAX))
			return false;
#endif
		MatrixPerspectiveFovRH(&matProj,
			ToRadian(python_graphic.GetFOV()),
			python_graphic.GetAspect(),
			python_graphic.GetNear(),
			python_graphic.GetFar());

		const Matrix& matView = pCamera->GetViewMatrix();

		const Vector3 corners[8] = {
			Vector3(vMin.x, vMin.y, vMin.z),
			Vector3(vMax.x, vMin.y, vMin.z),
			Vector3(vMin.x, vMax.y, vMin.z),
			Vector3(vMax.x, vMax.y, vMin.z),
			Vector3(vMin.x, vMin.y, vMax.z),
			Vector3(vMax.x, vMin.y, vMax.z),
			Vector3(vMin.x, vMax.y, vMax.z),
			Vector3(vMax.x, vMax.y, vMax.z),
		};

		float fMinX = 100000.0f;
		float fMinY = 100000.0f;
		float fMaxX = -100000.0f;
		float fMaxY = -100000.0f;
		bool bAny = false;

		for (int i = 0; i < 8; ++i)
		{
			Vector3 vWorld;
			Vec3TransformCoord(&vWorld, &corners[i], pMeshWorld);

			float fX = 0.0f;
			float fY = 0.0f;
			float fZ = 0.0f;
			python_graphic.ProjectPosition(vWorld.x, vWorld.y, vWorld.z, &fX, &fY, &fZ);
			if (fZ < 0.0f || fZ > 1.0f)
				continue;

			bAny = true;
			if (fX < fMinX) fMinX = fX;
			if (fY < fMinY) fMinY = fY;
			if (fX > fMaxX) fMaxX = fX;
			if (fY > fMaxY) fMaxY = fY;
		}

		if (!bAny)
			return false;

		if (fMinX < 0.0f) fMinX = 0.0f;
		if (fMinY < 0.0f) fMinY = 0.0f;
		if (fMaxX > static_cast<float>(screenWidth - 1)) fMaxX = static_cast<float>(screenWidth - 1);
		if (fMaxY > static_cast<float>(screenHeight - 1)) fMaxY = static_cast<float>(screenHeight - 1);
		if (fMaxX <= fMinX || fMaxY <= fMinY)
			return false;

		const float fU = static_cast<float>(wU) / static_cast<float>(STICKER_WORD_MAX);
		const float fV = static_cast<float>(wV) / static_cast<float>(STICKER_WORD_MAX);
		const int localX = static_cast<int>(fMinX + (fMaxX - fMinX) * fU);
		const int localY = static_cast<int>(fMinY + (fMaxY - fMinY) * fV);

		BuildPickRay(localX, localY, screenWidth, screenHeight, matView, matProj, outOrig, outDir);
		return true;
	}

	namespace
	{
		void AssignDecalUV(const Vector3& pos,
			const Vector3& vAnchor,
			const Vector3& vTangent,
			const Vector3& vBitangent,
			float fHalfSize,
			float* pU, float* pV)
		{
			const Vector3 rel = pos - vAnchor;
			const float su = Vec3Dot(&rel, &vTangent) / fHalfSize;
			const float sv = Vec3Dot(&rel, &vBitangent) / fHalfSize;
			*pU = su * 0.5f + 0.5f;
			*pV = sv * 0.5f + 0.5f;
		}

		bool UvBoundsOverlapDecal(float u0, float v0, float u1, float v1, float u2, float v2)
		{
			const float uMin = (u0 < u1 ? (u0 < u2 ? u0 : u2) : (u1 < u2 ? u1 : u2));
			const float uMax = (u0 > u1 ? (u0 > u2 ? u0 : u2) : (u1 > u2 ? u1 : u2));
			const float vMin = (v0 < v1 ? (v0 < v2 ? v0 : v2) : (v1 < v2 ? v1 : v2));
			const float vMax = (v0 > v1 ? (v0 > v2 ? v0 : v2) : (v1 > v2 ? v1 : v2));
			return !(uMax < 0.0f || uMin > 1.0f || vMax < 0.0f || vMin > 1.0f);
		}
	}

	void BuildFlatDecalQuad(const Vector3& vAnchor,
		const Vector3& vTangent,
		const Vector3& vBitangent,
		float fHalfSize,
		std::vector<SDecalVertex>& outVerts)
	{
		outVerts.clear();
		const Vector3 v0 = vAnchor - vTangent * fHalfSize - vBitangent * fHalfSize;
		const Vector3 v1 = vAnchor + vTangent * fHalfSize - vBitangent * fHalfSize;
		const Vector3 v2 = vAnchor - vTangent * fHalfSize + vBitangent * fHalfSize;
		const Vector3 v3 = vAnchor + vTangent * fHalfSize + vBitangent * fHalfSize;

		SDecalVertex a, b, c, d;
		a.pos = v0; a.u = 0.0f; a.v = 0.0f;
		b.pos = v1; b.u = 1.0f; b.v = 0.0f;
		c.pos = v2; c.u = 0.0f; c.v = 1.0f;
		d.pos = v3; d.u = 1.0f; d.v = 1.0f;

		outVerts.push_back(a);
		outVerts.push_back(b);
		outVerts.push_back(c);
		outVerts.push_back(b);
		outVerts.push_back(d);
		outVerts.push_back(c);
	}

	void ApplyStickerTextureUV(DWORD dwFlags, std::vector<SDecalVertex>& verts)
	{
		if (!StickerFlipU(dwFlags) && !StickerFlipV(dwFlags))
			return;

		for (size_t i = 0; i < verts.size(); ++i)
			StickerApplyTextureUV(dwFlags, verts[i].u, verts[i].v);
	}

	bool BuildMeshDecal(CGrannyModelInstance* pModelInstance,
		const Vector3& vAnchor,
		const Vector3& vTangent,
		const Vector3& vBitangent,
		const Vector3& vNormal,
		float fHalfSize,
		float fBias,
		std::vector<SDecalVertex>& outVerts)
	{
		outVerts.clear();
		if (!pModelInstance || fHalfSize <= 0.001f)
			return false;

		CGrannyModel* pModel = pModelInstance->GetModel();
		if (!pModel)
			return false;

		std::vector<TPNTVertex> deformVerts;
		BuildDeformVertsIfNeeded(pModelInstance, deformVerts);
		const std::vector<TPNTVertex>* pDeformVerts = deformVerts.empty() ? NULL : &deformVerts;

		// Keep original mesh triangles (shared verts) so the sticker stays continuous.
		// UV outside [0,1] is made transparent via D3DTADDRESS_BORDER at draw time.
		const float fRadius = fHalfSize * 1.75f;
		const float fRadiusSq = fRadius * fRadius;
		const float fMinFacing = 0.35f;
		const size_t kMaxDecalVerts = 1536; // 512 tris
		const Vector3 biasOffset = vNormal * fBias;

		const int meshCount = pModel->GetMeshCount();
		for (int m = 0; m < meshCount; ++m)
		{
			const CGrannyMesh* pMesh = pModel->GetMeshPointer(m);
			if (!pMesh)
				continue;

			const Matrix* pMeshWorld = NULL;
			if (!pModelInstance->GetDeformedMeshWorldMatrix(m, &pMeshWorld) || !pMeshWorld)
				continue;

			SStickerMeshCpu geom;
			if (!CopyStickerMeshCpu(pMesh, pDeformVerts, geom))
				continue;

			const int triCount = static_cast<int>(geom.indices.size() / 3);

			for (int tri = 0; tri < triCount; ++tri)
			{
				if (outVerts.size() + 3 > kMaxDecalVerts)
					break;

				Vector3 w0, w1, w2;
				if (!FetchStickerTriangle(geom, tri, pMeshWorld, &w0, &w1, &w2))
					continue;

				const Vector3 c = (w0 + w1 + w2) * (1.0f / 3.0f);
				const Vector3 d0 = w0 - vAnchor;
				const Vector3 d1 = w1 - vAnchor;
				const Vector3 d2 = w2 - vAnchor;
				const Vector3 dc = c - vAnchor;
				if (Vec3LengthSq(&d0) > fRadiusSq &&
					Vec3LengthSq(&d1) > fRadiusSq &&
					Vec3LengthSq(&d2) > fRadiusSq &&
					Vec3LengthSq(&dc) > fRadiusSq)
					continue;

				Vector3 edge1 = w1 - w0;
				Vector3 edge2 = w2 - w0;
				Vector3 faceN;
				Vec3Cross(&faceN, &edge1, &edge2);
				if (Vec3LengthSq(&faceN) < 0.000001f)
					continue;
				Vec3Normalize(&faceN, &faceN);

				float fFacing = Vec3Dot(&faceN, &vNormal);
				if (fFacing < fMinFacing)
					continue;

				// Thin blades: reject tris on the opposite face (behind the sticker plane).
				const float fPlaneDist = Vec3Dot(&dc, &vNormal);
				if (fPlaneDist < -fHalfSize * 0.15f)
					continue;

				float u0 = 0.0f, v0 = 0.0f, u1 = 0.0f, v1 = 0.0f, u2 = 0.0f, v2 = 0.0f;
				AssignDecalUV(w0, vAnchor, vTangent, vBitangent, fHalfSize, &u0, &v0);
				AssignDecalUV(w1, vAnchor, vTangent, vBitangent, fHalfSize, &u1, &v1);
				AssignDecalUV(w2, vAnchor, vTangent, vBitangent, fHalfSize, &u2, &v2);
				if (!UvBoundsOverlapDecal(u0, v0, u1, v1, u2, v2))
					continue;

				SDecalVertex dv;
				dv.pos = w0 + biasOffset;
				dv.u = u0;
				dv.v = v0;
				outVerts.push_back(dv);

				dv.pos = w1 + biasOffset;
				dv.u = u1;
				dv.v = v1;
				outVerts.push_back(dv);

				dv.pos = w2 + biasOffset;
				dv.u = u2;
				dv.v = v2;
				outVerts.push_back(dv);
			}

			if (outVerts.size() + 3 > kMaxDecalVerts)
				break;
		}

		return outVerts.size() >= 3;
	}
}

#endif
