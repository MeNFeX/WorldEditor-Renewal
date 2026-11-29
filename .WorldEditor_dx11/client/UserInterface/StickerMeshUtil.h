#pragma once

#ifdef ENABLE_ITEM_STICKER_SYSTEM

#include "../EterLib/GrpBase.h"
#include <vector>

class CGrannyModelInstance;
class CActorInstance;

namespace StickerMeshUtil
{
	struct SPickResult
	{
		bool bHit;
		int iMeshIndex;
		int iTriangleIndex;
		float fBaryU;
		float fBaryV;
		float fDistance;
		Vector3 vPos;
		Vector3 vNormal;

		SPickResult()
		{
			bHit = false;
			iMeshIndex = 0;
			iTriangleIndex = 0;
			fBaryU = 0.0f;
			fBaryV = 0.0f;
			fDistance = 0.0f;
			vPos = Vector3(0.0f, 0.0f, 0.0f);
			vNormal = Vector3(0.0f, 0.0f, 1.0f);
		}
	};

	struct SDecalVertex
	{
		Vector3 pos;
		float u;
		float v;
	};

	enum
	{
		STICKER_PLANE_SURFACE_BASE = 0x70000000,
		STICKER_WEAPON_MESH_SURFACE_FLAG = 0x80000000,
	};

	bool IsMeshSurfaceId(DWORD dwSurfaceId);
	bool IsPlaneSurfaceId(DWORD dwSurfaceId);
	void DecodeMeshSurfaceId(DWORD dwSurfaceId, int* pMeshIndex, int* pTriangleIndex);

	void BuildPickRay(int localX, int localY, int width, int height,
		const Matrix& matView, const Matrix& matProj,
		Vector3& outOrig, Vector3& outDir);

	void BuildViewMatrix(const Vector3& vEye, const Vector3& vTarget, const Vector3& vUp, Matrix& outView);
	void BuildPreviewProjMatrix(float width, float height, Matrix& outProj);

	bool PickModelInstance(CGrannyModelInstance* pModelInstance,
		const Vector3& vRayOrig, const Vector3& vRayDir,
		SPickResult* pResult);

	bool ComputeDecalFrame(CGrannyModelInstance* pModelInstance,
		DWORD dwSurfaceId, WORD wU, WORD wV, WORD wScale,
		Vector3* pAnchor, Vector3* pTangent, Vector3* pBitangent, float* pHalfSize);

	bool ComputeDecalFrameFromRay(CGrannyModelInstance* pModelInstance,
		const Vector3& vRayOrig, const Vector3& vRayDir,
		SPickResult* pPickResult,
		Vector3* pAnchor, Vector3* pTangent, Vector3* pBitangent, float* pHalfSize);

	// Projects sticker UVs onto nearby mesh triangles (keeps original verts = seamless).
	// Draw with D3DTADDRESS_BORDER + transparent border to hide UV outside [0,1].
	bool BuildMeshDecal(CGrannyModelInstance* pModelInstance,
		const Vector3& vAnchor,
		const Vector3& vTangent,
		const Vector3& vBitangent,
		const Vector3& vNormal,
		float fHalfSize,
		float fBias,
		std::vector<SDecalVertex>& outVerts);

	void BuildFlatDecalQuad(const Vector3& vAnchor,
		const Vector3& vTangent,
		const Vector3& vBitangent,
		float fHalfSize,
		std::vector<SDecalVertex>& outVerts);

	// Flip bitangent so cross(tangent,bitangent) faces toward vToward (mesh-outward / pick side).
	void OrientDecalFrameToward(Vector3& vTangent, Vector3& vBitangent, const Vector3& vToward);

	void ApplyStickerTextureUV(DWORD dwFlags, std::vector<SDecalVertex>& verts);

	bool BuildWeaponScreenPickRay(CActorInstance& rkActor, DWORD dwWeaponPart, WORD wU, WORD wV,
		Vector3& outOrig, Vector3& outDir);
	bool BuildPartScreenPickRay(CActorInstance& rkActor, DWORD dwPart, WORD wU, WORD wV,
		Vector3& outOrig, Vector3& outDir);
}

#endif
