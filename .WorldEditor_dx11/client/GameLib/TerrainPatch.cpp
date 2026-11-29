// TerrainPatch.cpp: implementation of the CTerrainPatch class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "TerrainPatch.h"
#include "../SphereLib/frustum.h"

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CTerrainPatch::SSoftwareTransformPatch::SSoftwareTransformPatch()
{
	__Initialize();
}

CTerrainPatch::SSoftwareTransformPatch::~SSoftwareTransformPatch()
{
	Destroy();
}

void CTerrainPatch::SSoftwareTransformPatch::Create()
{
	assert(NULL==m_akTerrainVertex);
	m_akTerrainVertex=new SoftwareTransformPatch_SSourceVertex[TERRAIN_VERTEX_COUNT];
}

void CTerrainPatch::SSoftwareTransformPatch::Destroy()
{
	if (m_akTerrainVertex)
		delete [] m_akTerrainVertex;

	__Initialize();
}

void CTerrainPatch::SSoftwareTransformPatch::__Initialize()
{
	m_akTerrainVertex=NULL;
}

// F1: DX11 ships HTP (batched-by-texture). STP was TRUE and forced CPU transform + ~370 terrain draws.
bool CTerrainPatch::SOFTWARE_TRANSFORM_PATCH_ENABLE = FALSE;

void CTerrainPatch::Clear()
{
	if (m_pCpuHtVerts)
	{
		delete [] m_pCpuHtVerts;
		m_pCpuHtVerts = NULL;
	}
	m_uCpuHtVertCount = 0;

	m_kHT.m_kVB.Destroy();
	m_kTerrainShaderVB.Destroy();
	m_kST.Destroy();

	m_WaterVertexBuffer.Destroy();
	ClearID();
	SetUse(false);

	m_bWaterExist = false;
	m_bNeedUpdate = true;

	m_dwWaterPriCount = 0;
	m_bWaterSampleValid = false;
	m_fWaterSampleX = m_fWaterSampleY = m_fWaterSampleZ = 0.0f;
	m_byType = PATCH_TYPE_PLAIN;

	m_fMinX = m_fMaxX = m_fMinY = m_fMaxY = m_fMinZ = m_fMaxZ = 0.0f;

	m_dwVersion=0;
}

void CTerrainPatch::BuildWaterVertexBuffer(SWaterVertex* akSrcVertex, UINT uWaterVertexCount)
{
	CGraphicVertexBuffer& rkVB=m_WaterVertexBuffer;
	m_bWaterSampleValid = false;

	if (!rkVB.Create(uWaterVertexCount, INPUT_LAYOUT_PD, D3D11_USAGE_DYNAMIC))
		return;

	SWaterVertex* akDstWaterVertex;
	if (rkVB.Lock((void **) &akDstWaterVertex))
	{
		UINT uVBSize=sizeof(SWaterVertex)*uWaterVertexCount;
		memcpy(akDstWaterVertex, akSrcVertex, uVBSize);
		m_dwWaterPriCount=uWaterVertexCount/3;
		if (uWaterVertexCount > 0)
		{
			m_fWaterSampleX = akSrcVertex[0].x;
			m_fWaterSampleY = akSrcVertex[0].y;
			m_fWaterSampleZ = akSrcVertex[0].z;
			m_bWaterSampleValid = true;
		}
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_UNDERWATER_CAMERA) || defined(AET2_WATER_REFLECTION)
		if (uWaterVertexCount > 0)
		{
			const SWaterVertex& waterVertex = akSrcVertex[0];
			bool tooClose = false;
			for (const auto& point : Frustum::Instance().waterPoints)
			{
				float waterX, waterY, waterZ;
				std::tie(waterX, waterY, waterZ) = point;

				const float dx = waterX - waterVertex.x;
				const float dy = waterY - waterVertex.y;
				const float dz = waterZ - waterVertex.z;
				const float distance = sqrtf(dx * dx + dy * dy + dz * dz);
				if (distance < 300.0f)
				{
					tooClose = true;
					break;
				}
			}

			if (!tooClose && Frustum::Instance().waterPoints.size() < 512)
				Frustum::Instance().waterPoints.insert(std::make_tuple(waterVertex.x, waterVertex.y, waterVertex.z));
		}
#endif

		rkVB.Unlock();
	}
}

void CTerrainPatch::BuildTerrainVertexBuffer(HardwareTransformPatch_SSourceVertex* akSrcVertex)
{
	// STP always needs software-transform source vertices in m_kST.
	__BuildSoftwareTerrainVertexBuffer(akSrcVertex);

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
	if (SOFTWARE_TRANSFORM_PATCH_ENABLE && Frustum::Instance().dynamicLight != 3)
		return;
#else
	if (SOFTWARE_TRANSFORM_PATCH_ENABLE)
		return;
#endif

	__BuildHardwareTerrainVertexBuffer(akSrcVertex);
}

void CTerrainPatch::BuildTerrainShaderVertexBuffer(const WORD* pawRawHeights, UINT uStride)
{
	if (!pawRawHeights || uStride == 0)
		return;

	const UINT uVtxStride = sizeof(TerrainShaderPatch_SVertex);
	if (!m_kTerrainShaderVB.Create(TERRAIN_VERTEX_COUNT, uVtxStride, D3D11_USAGE_DEFAULT))
		return;

	TerrainShaderPatch_SVertex* akDst = NULL;
	if (!m_kTerrainShaderVB.Lock((void**)&akDst))
		return;

	UINT uIndex = 0;
	for (UINT row = 0; row <= CTerrainImpl::PATCH_YSIZE; ++row)
	{
		for (UINT col = 0; col <= CTerrainImpl::PATCH_XSIZE; ++col)
		{
			TerrainShaderPatch_SVertex& vtx = akDst[uIndex++];
			// terrain.fx: height = sHeight + 32768 (must match STP z = rawHeight * scale)
			const WORD wRawH = pawRawHeights[row * uStride + col];
			vtx.sHeight = (SHORT)((int)wRawH - 32768);
			vtx.sMorphDelta = 0;
			vtx.col = (BYTE)col;
			vtx.row = (BYTE)row;
			vtx.isSkirt = 0;
			vtx.pad = 0;
		}
	}

	m_kTerrainShaderVB.Unlock();
}

void CTerrainPatch::__BuildSoftwareTerrainVertexBuffer(HardwareTransformPatch_SSourceVertex* akSrcVertex)
{
	//DWORD dwVBSize=sizeof(HardwareTransformPatch_SSourceVertex)*TERRAIN_VERTEX_COUNT;

	m_kST.Create();

	SoftwareTransformPatch_SSourceVertex* akDstVertex=SoftwareTransformPatch_GetTerrainVertexDataPtr();
	for (UINT uIndex=0; uIndex!=TERRAIN_VERTEX_COUNT; ++uIndex)
	{
		*((HardwareTransformPatch_SSourceVertex*)(akDstVertex+uIndex))=*(akSrcVertex+uIndex);
		akDstVertex[uIndex].dwDiffuse=0xFFFFFFFF;
	}
}

const void* CTerrainPatch::HardwareTransformPatch_GetCpuVertices(UINT* puCount, UINT* puStride) const
{
	if (puCount)
		*puCount = m_uCpuHtVertCount;
	if (puStride)
		*puStride = (UINT)sizeof(HardwareTransformPatch_SSourceVertex);
	if (!m_pCpuHtVerts || m_uCpuHtVertCount == 0)
		return NULL;
	return m_pCpuHtVerts;
}

void CTerrainPatch::__BuildHardwareTerrainVertexBuffer(HardwareTransformPatch_SSourceVertex* akSrcVertex)
{
	if (m_pCpuHtVerts)
	{
		delete [] m_pCpuHtVerts;
		m_pCpuHtVerts = NULL;
		m_uCpuHtVertCount = 0;
	}
	if (akSrcVertex)
	{
		m_pCpuHtVerts = new HardwareTransformPatch_SSourceVertex[TERRAIN_VERTEX_COUNT];
		memcpy(m_pCpuHtVerts, akSrcVertex, sizeof(HardwareTransformPatch_SSourceVertex) * TERRAIN_VERTEX_COUNT);
		m_uCpuHtVertCount = TERRAIN_VERTEX_COUNT;
	}

	CGraphicVertexBuffer& rkVB=m_kHT.m_kVB;
	if (!rkVB.Create(TERRAIN_VERTEX_COUNT, INPUT_LAYOUT_PN, D3D11_USAGE_DYNAMIC))
		return;

	HardwareTransformPatch_SSourceVertex* akDstVertex;
	if (rkVB.Lock((void **) &akDstVertex))
	{
		UINT uVBSize=sizeof(HardwareTransformPatch_SSourceVertex)*TERRAIN_VERTEX_COUNT;

		memcpy(akDstVertex, akSrcVertex, uVBSize);
		rkVB.Unlock();
	}
}

void CTerrainPatch::SoftwareTransformPatch_UpdateTerrainLighting(DWORD dwVersion
, const TLight& c_rkLight
, const TMaterial& c_rkMtrl
)
{
	if (m_dwVersion==dwVersion)
		return;

	m_dwVersion=dwVersion;

	SoftwareTransformPatch_SSourceVertex* akSrcVertex=SoftwareTransformPatch_GetTerrainVertexDataPtr();
	if (!akSrcVertex)
		return;

	Vector3 kLightDir=c_rkLight.Direction;


	DWORD dwDot;
	DWORD dwAmbientR=(c_rkMtrl.Ambient.r*c_rkLight.Ambient.r+c_rkMtrl.Emissive.r)*255.0f;
	DWORD dwAmbientG=(c_rkMtrl.Ambient.g*c_rkLight.Ambient.g+c_rkMtrl.Emissive.g)*255.0f;
	DWORD dwAmbientB=(c_rkMtrl.Ambient.b*c_rkLight.Ambient.b+c_rkMtrl.Emissive.b)*255.0f;
	DWORD dwDiffuseR=(c_rkMtrl.Diffuse.r*c_rkLight.Diffuse.r)*255.0f;
	DWORD dwDiffuseG=(c_rkMtrl.Diffuse.g*c_rkLight.Diffuse.g)*255.0f;
	DWORD dwDiffuseB=(c_rkMtrl.Diffuse.b*c_rkLight.Diffuse.b)*255.0f;

	if (dwDiffuseR>255-dwAmbientR)
		dwDiffuseR=255-dwAmbientR;

	if (dwDiffuseG+dwAmbientG>255)
		dwDiffuseG=255-dwAmbientG;

	if (dwDiffuseB+dwAmbientB>255)
		dwDiffuseB=255-dwAmbientB;

	for (UINT uIndex=0; uIndex!=CTerrainPatch::TERRAIN_VERTEX_COUNT; ++uIndex)
	{
		float fDot=Vec3Dot(&akSrcVertex[uIndex].kNormal, &kLightDir);

		const float N=0xffffff;
		const int S=24;
		if (fDot<0.0f)
			dwDot=(N*-fDot);
		else
			dwDot=(N*+fDot);

		akSrcVertex[uIndex].dwDiffuse=(0xff000000)|
			(((dwDiffuseR*dwDot>>S)+dwAmbientR)<<16)|
			(((dwDiffuseG*dwDot>>S)+dwAmbientG)<<8)|
			((dwDiffuseB*dwDot>>S)+dwAmbientB);
	}

}

UINT CTerrainPatch::GetWaterFaceCount()
{
	return m_dwWaterPriCount;
}

bool CTerrainPatch::GetWaterSamplePosition(float& x, float& y, float& z) const
{
	if (!m_bWaterSampleValid)
		return false;
	x = m_fWaterSampleX;
	y = m_fWaterSampleY;
	z = m_fWaterSampleZ;
	return true;
}

CTerrainPatchProxy::CTerrainPatchProxy()
{
	Clear();
}

CTerrainPatchProxy::~CTerrainPatchProxy()
{
	Clear();
}

void CTerrainPatchProxy::SetCenterPosition(const Vector3& c_rv3Center)
{
	m_v3Center=c_rv3Center;
}

bool CTerrainPatchProxy::IsIn(const Vector3& c_rv3Target, float fRadius)
{
	float dx=m_v3Center.x-c_rv3Target.x;
	float dy=m_v3Center.y-c_rv3Target.y;
	float fDist=dx*dx+dy*dy;
	float fCheck=fRadius*fRadius;

	if (fDist<fCheck)
		return true;

	return false;
}

void CTerrainPatchProxy::SoftwareTransformPatch_UpdateTerrainLighting(DWORD dwVersion
, const TLight& c_rkLight
, const TMaterial& c_rkMtrl
)
{
	if (m_pTerrainPatch)
		m_pTerrainPatch->SoftwareTransformPatch_UpdateTerrainLighting(dwVersion, c_rkLight, c_rkMtrl);
}

CGraphicVertexBuffer* CTerrainPatchProxy::HardwareTransformPatch_GetVertexBufferPtr()
{
	if (m_pTerrainPatch)
		return m_pTerrainPatch->HardwareTransformPatch_GetVertexBufferPtr();

	return NULL;
}

const void* CTerrainPatchProxy::HardwareTransformPatch_GetCpuVertices(UINT* puCount, UINT* puStride) const
{
	if (m_pTerrainPatch)
		return m_pTerrainPatch->HardwareTransformPatch_GetCpuVertices(puCount, puStride);

	if (puCount)
		*puCount = 0;
	if (puStride)
		*puStride = 0;
	return NULL;
}

CGraphicVertexBuffer* CTerrainPatchProxy::TerrainShaderPatch_GetVertexBufferPtr()
{
	if (m_pTerrainPatch)
		return m_pTerrainPatch->TerrainShaderPatch_GetVertexBufferPtr();
	return NULL;
}

SoftwareTransformPatch_SSourceVertex* CTerrainPatchProxy::SoftwareTransformPatch_GetTerrainVertexDataPtr()
{
	if (m_pTerrainPatch)
		return m_pTerrainPatch->SoftwareTransformPatch_GetTerrainVertexDataPtr();

	return NULL;
}

UINT CTerrainPatchProxy::GetWaterFaceCount()
{
	if (m_pTerrainPatch)
		return m_pTerrainPatch->GetWaterFaceCount();

	return 0;
}

bool CTerrainPatchProxy::GetWaterSamplePosition(float& x, float& y, float& z) const
{
	if (m_pTerrainPatch)
		return m_pTerrainPatch->GetWaterSamplePosition(x, y, z);
	return false;
}

void CTerrainPatchProxy::Clear()
{
	m_bUsed = false;
	m_sPatchNum = 0;
	m_byTerrainNum = 0xFF;

	m_pTerrainPatch = NULL;
}
