#include "StdAfx.h"
#include "Model.h"
#include "Mesh.h"
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include <DirectXPackedVector.h>

const CGrannyMaterialPalette& CGrannyModel::GetMaterialPalette() const
{
	return m_kMtrlPal;
}

const CGrannyModel::TMeshNode* CGrannyModel::GetMeshNodeList(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType) const
{
	return m_meshNodeLists[eMeshType][eMtrlType];
}

CGrannyMesh * CGrannyModel::GetMeshPointer(int iMesh)
{
	assert(CheckMeshIndex(iMesh));
	assert(m_meshs != NULL);

	return m_meshs + iMesh;
}

const CGrannyMesh* CGrannyModel::GetMeshPointer(int iMesh) const
{
	assert(CheckMeshIndex(iMesh));
	assert(m_meshs != NULL);

	return m_meshs + iMesh;
}

int CGrannyModel::GetRigidVertexCount() const
{
	return m_rigidVtxCount;
}

int CGrannyModel::GetDeformVertexCount() const
{
	return m_deformVtxCount;
}

int CGrannyModel::GetVertexCount() const
{
	return m_vtxCount;
}

int CGrannyModel::GetMeshCount() const
{
	return m_pgrnModel ? m_pgrnModel->MeshBindingCount : 0;
}

granny_model* CGrannyModel::GetGrannyModelPointer()
{
	return m_pgrnModel;
}

ID3D11Buffer* CGrannyModel::GetD3DIndexBuffer() const
{
	return m_idxBuf.GetBuffer();
}

ID3D11Buffer* CGrannyModel::GetPNTD3DVertexBuffer() const
{
	return m_pntVtxBuf.GetBuffer();
}

ID3D11Buffer* CGrannyModel::GetSkinnedD3DVertexBuffer() const
{
	return m_skinnedVtxBuf.GetBuffer();
}

bool CGrannyModel::LockVertices(void** indicies, void** vertices) const
{
	if (!m_idxBuf.Map(indicies))
		return false;

	if (!m_pntVtxBuf.Map(vertices))
	{
		m_idxBuf.Unmap();
		return false;
	}

	return true;
}

void CGrannyModel::UnlockVertices() const
{
	m_idxBuf.Unmap();
	m_pntVtxBuf.Unmap();
}

bool CGrannyModel::LoadPNTVertices()
{
	if (m_rigidVtxCount <= 0)
		return true;

	assert(m_meshs != NULL);

	if (!m_pntVtxBuf.Create(m_rigidVtxCount, m_LayoutType, D3D11_USAGE_DYNAMIC))
		return false;

	void* vertices;
	if (!m_pntVtxBuf.Map(&vertices))
		return false;

	for (int m = 0; m < m_pgrnModel->MeshBindingCount; ++m)
	{
		CGrannyMesh& rMesh = m_meshs[m];
		rMesh.LoadPNTVertices(vertices);
	}

	m_pntVtxBuf.Unmap();
	return true;
}

bool CGrannyModel::LoadSkinnedVertices()
{
	if (m_deformVtxCount <= 0)
		return true;

	assert(m_meshs != NULL);

	// Allocate temporary buffer to fill vertex data
	size_t bufferSize = m_deformVtxCount * sizeof(TSkinnedVertex);
	void* tempVertices = malloc(bufferSize);
	if (!tempVertices)
	{
		TraceError("CGrannyModel::LoadSkinnedVertices - Failed to allocate temp buffer");
		return false;
	}

	// Zero the buffer to ensure clean data
	memset(tempVertices, 0, bufferSize);

	// Fill vertex data from each mesh — use MeshBindings[m].Mesh binding
	// (same as ModelInstance CS path), not only m_pgrnMeshBindingTemp.
	m_maxBoneIndex = 0;
	for (int m = 0; m < m_pgrnModel->MeshBindingCount; ++m)
	{
		CGrannyMesh& rMesh = m_meshs[m];
		int meshMaxBone = 0;
		granny_mesh_binding* pBind = GrannyNewMeshBinding(
			m_pgrnModel->MeshBindings[m].Mesh,
			m_pgrnModel->Skeleton,
			m_pgrnModel->Skeleton);
		if (pBind)
		{
			rMesh.LoadSkinnedVerticesWithBinding(tempVertices, pBind, meshMaxBone);
			GrannyFreeMeshBinding(pBind);
		}
		else
		{
			rMesh.LoadSkinnedVertices(tempVertices);
			meshMaxBone = rMesh.GetMaxBoneIndex();
		}
		if (meshMaxBone > m_maxBoneIndex)
			m_maxBoneIndex = meshMaxBone;
	}

	bool success = m_skinnedVtxBuf.Create(m_deformVtxCount, INPUT_LAYOUT_SKINNED, D3D11_USAGE_IMMUTABLE, tempVertices);

	free(tempVertices);

	if (!success)
	{
		TraceError("CGrannyModel::LoadSkinnedVertices - Failed to create skinned vertex buffer");
		return false;
	}

	m_bHasGPUSkinning = true;
	return true;
}

bool CGrannyModel::LoadIndices()
{
	//assert(m_idxCount > 0);
	if (m_idxCount <= 0)
		return true;

	if (!m_idxBuf.Create(m_idxCount, DXGI_FORMAT_R32_UINT, D3D11_USAGE_DYNAMIC))
		return false;

	void * indices;

	if (!m_idxBuf.Map((void**)&indices))
		return false;

	for (int m = 0; m < m_pgrnModel->MeshBindingCount; ++m)
	{
		CGrannyMesh& rMesh = m_meshs[m];
		rMesh.LoadIndices(indices);
	}

	m_idxBuf.Unmap();
	return true;
}

bool CGrannyModel::LoadMeshs()
{
	assert(m_meshs == NULL);
	assert(m_pgrnModel != NULL);

	if (m_pgrnModel->MeshBindingCount <= 0)
		return true;

	granny_skeleton * pgrnSkeleton = m_pgrnModel->Skeleton;

	int vtxRigidPos = 0;
	int vtxDeformPos = 0;
	int vtxPos = 0;
	int idxPos = 0;

	int diffusePNTMeshNodeCount = 0;
	int blendPNTMeshNodeCount = 0;
	int blendPNT2MeshNodeCount = 0;

	int meshCount = GetMeshCount();
	m_meshs = new CGrannyMesh[meshCount];

	// Detect vertex layout type from mesh data
	bool hasTex2 = false;
	bool hasWind = false;
	m_meshLod.assign(meshCount, -1);
	m_maxMeshLod = -1;

	for (int m = 0; m < meshCount; ++m)
	{
		CGrannyMesh& rMesh = m_meshs[m];
		granny_mesh* pgrnMesh = m_pgrnModel->MeshBindings[m].Mesh;

		if (GrannyMeshIsRigid(pgrnMesh))
		{
			if (!rMesh.CreateFromGrannyMeshPointer(pgrnSkeleton, pgrnMesh, vtxRigidPos, idxPos, m_kMtrlPal))
				return false;

			vtxRigidPos += GrannyGetMeshVertexCount(pgrnMesh);
		}
		else
		{
			if (!rMesh.CreateFromGrannyMeshPointer(pgrnSkeleton, pgrnMesh, vtxDeformPos, idxPos, m_kMtrlPal))
				return false;

			vtxDeformPos += GrannyGetMeshVertexCount(pgrnMesh);
		}
		m_bHaveBlendThing |= rMesh.HaveBlendThing();

		// ATH64: SpeedTree exports its LODs as meshes "LOD0", "LOD1", ... (Max may
		// prefix the node name, e.g. "Oak_Hero_Field_LOD1"): "lod" + digits anywhere.
		if (pgrnMesh->Name)
		{
			for (const char* c = pgrnMesh->Name; c[0] && c[1] && c[2]; ++c)
			{
				if (_strnicmp(c, "LOD", 3) == 0 && isdigit((unsigned char)c[3]))
				{
					m_meshLod[m] = atoi(c + 3);
					m_maxMeshLod = (std::max)(m_maxMeshLod, m_meshLod[m]);
					break;
				}
			}
		}

		granny_int32x grni32xTypeCount = GrannyGetTotalTypeSize(pgrnMesh->PrimaryVertexData->VertexType) / sizeof(granny_data_type_definition);
		int i = 0;
		while (i < grni32xTypeCount)
		{
			if (NULL == pgrnMesh->PrimaryVertexData->VertexType[i].Name || 0 == strlen(pgrnMesh->PrimaryVertexData->VertexType[i].Name))
			{
				++i;
				continue;
			}
			if ( 0 == strcmp(pgrnMesh->PrimaryVertexData->VertexType[i].Name, GrannyVertexTextureCoordinatesName"1") )
				hasTex2 = true;
			// ATH64: SpeedTree mesh packer (ATH64_Wind.lua) -> 11 UV sets.
			if ( 0 == strcmp(pgrnMesh->PrimaryVertexData->VertexType[i].Name, GrannyVertexTextureCoordinatesName"10") )
				hasWind = true;
			++i;
		}

		vtxPos += GrannyGetMeshVertexCount(pgrnMesh);
		idxPos += GrannyGetMeshIndexCount(pgrnMesh);

		if (rMesh.GetTriGroupNodeList(CGrannyMaterial::TYPE_DIFFUSE_PNT))
			++diffusePNTMeshNodeCount;

		if (rMesh.GetTriGroupNodeList(CGrannyMaterial::TYPE_BLEND_PNT))
			++blendPNTMeshNodeCount;
	}

	m_meshNodeCapacity = diffusePNTMeshNodeCount + blendPNTMeshNodeCount + blendPNT2MeshNodeCount;
	m_meshNodes = new TMeshNode[m_meshNodeCapacity];

	for (int n = 0; n < meshCount; ++n)
	{
		CGrannyMesh& rMesh = m_meshs[n];
		granny_mesh* pgrnMesh = m_pgrnModel->MeshBindings[n].Mesh;

		CGrannyMesh::EType eMeshType = GrannyMeshIsRigid(pgrnMesh) ? CGrannyMesh::TYPE_RIGID : CGrannyMesh::TYPE_DEFORM;

		if (rMesh.GetTriGroupNodeList(CGrannyMaterial::TYPE_DIFFUSE_PNT))
			AppendMeshNode(eMeshType, CGrannyMaterial::TYPE_DIFFUSE_PNT, n);

		if (rMesh.GetTriGroupNodeList(CGrannyMaterial::TYPE_BLEND_PNT))
			AppendMeshNode(eMeshType, CGrannyMaterial::TYPE_BLEND_PNT, n);
	}

	// Set vertex layout type based on detected components
	if (hasWind && vtxDeformPos == 0)
	{
		m_LayoutType = INPUT_LAYOUT_PNTW;
	}
	else if (hasTex2)
	{
		m_LayoutType = INPUT_LAYOUT_PNT2;
		// For Dungeon Block - mark meshes as PNT2
		for (int n = 0; n < meshCount; ++n)
		{
			CGrannyMesh& rMesh = m_meshs[n];
			rMesh.SetPNT2Mesh();
		}
	}
	else
	{
		m_LayoutType = INPUT_LAYOUT_PNT;
	}

	m_rigidVtxCount = vtxRigidPos;
	m_deformVtxCount = vtxDeformPos;

	m_vtxCount = vtxPos;
	m_idxCount = idxPos;

	return true;
}

BOOL CGrannyModel::CheckMeshIndex(int iIndex) const
{
	if (iIndex < 0)
		return FALSE;
	if (iIndex >= m_meshNodeSize)
		return FALSE;

	return TRUE;
}

void CGrannyModel::AppendMeshNode(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType, int iMesh)
{
	assert(m_meshNodeSize < m_meshNodeCapacity);

	TMeshNode& rMeshNode = m_meshNodes[m_meshNodeSize++];

	rMeshNode.iMesh = iMesh;
	rMeshNode.pMesh = m_meshs + iMesh;
	rMeshNode.pNextMeshNode = m_meshNodeLists[eMeshType][eMtrlType];
	m_meshNodeLists[eMeshType][eMtrlType] = &rMeshNode;
}

bool CGrannyModel::CreateFromGrannyModelPointer(granny_model* pgrnModel)
{
	assert(IsEmpty());

	m_pgrnModel = pgrnModel;

	if (!LoadMeshs())
		return false;

	if (m_LayoutType == INPUT_LAYOUT_PNTW)
	{
		// Own vertex/index buffers (welded, 32-bit indices); rigid only.
		if (!__LoadWindTree())
			return false;
		AddReference();
		return true;
	}

	if (!__LoadVertices())
		return false;

	if (!LoadSkinnedVertices())
	{
		TraceError("CGrannyModel::CreateFromGrannyModelPointer - Failed to load skinned vertices for GPU skinning");
		return false;
	}

	if (!LoadIndices())
		return false;

	AddReference();

	return true;
}

int CGrannyModel::GetIdxCount()
{
	return m_idxCount;
}

bool CGrannyModel::CreateDeviceObjects()
{
	if (m_rigidVtxCount > 0)
		if (!m_pntVtxBuf.CreateDeviceObjects())
			return false;

	// Create GPU skinning vertex buffer
	if (m_deformVtxCount > 0 && m_bHasGPUSkinning)
		if (!m_skinnedVtxBuf.CreateDeviceObjects())
			return false;

	if (m_idxCount > 0)
		if (!m_idxBuf.CreateDeviceObjects())
			return false;

	int meshCount = GetMeshCount();

	for (int i = 0; i < meshCount; ++i)
	{
		CGrannyMesh& rMesh = m_meshs[i];
		rMesh.RebuildTriGroupNodeList();
	}

	return true;
}

void CGrannyModel::DestroyDeviceObjects()
{
	m_pntVtxBuf.DestroyDeviceObjects();
	m_skinnedVtxBuf.DestroyDeviceObjects();
	m_idxBuf.DestroyDeviceObjects();
}

bool CGrannyModel::IsEmpty() const
{
	if (m_pgrnModel)
		return false;

	return true;
}

void CGrannyModel::Destroy()
{
	m_kMtrlPal.Clear();

	if (m_meshNodes)
		delete [] m_meshNodes;

	if (m_meshs)
		delete [] m_meshs;

	m_pntVtxBuf.Destroy();
	m_idxBuf.Destroy();

	Initialize();
}

bool CGrannyModel::__LoadVertices()
{
	if (m_rigidVtxCount <= 0)
		return true;

	assert(m_meshs != NULL);

	if (!m_pntVtxBuf.Create(m_rigidVtxCount, m_LayoutType, D3D11_USAGE_DYNAMIC))
		return false;

	void* vertices;
	if (!m_pntVtxBuf.Map(&vertices))
		return false;

	for (int m = 0; m < m_pgrnModel->MeshBindingCount; ++m)
	{
		CGrannyMesh& rMesh = m_meshs[m];
		rMesh.NEW_LoadVertices(vertices);
	}

	m_pntVtxBuf.Unmap();
	return true;
}

void CGrannyModel::Initialize()
{
	memset(m_meshNodeLists, 0, sizeof(m_meshNodeLists));

	m_pgrnModel = NULL;
	m_meshs = NULL;
	m_meshNodes = NULL;

	m_meshNodeSize = 0;
	m_meshNodeCapacity = 0;

	m_rigidVtxCount = 0;
	m_deformVtxCount = 0;
	m_vtxCount = 0;
	m_idxCount = 0;

	m_bHasGPUSkinning = false;
	m_maxBoneIndex = 0;

	m_LayoutType = INPUT_LAYOUT_PNT;
	m_bHaveBlendThing = false;

	m_meshLod.clear();
	m_maxMeshLod = -1;
	m_bWindData = false;
	m_bWindBounds = false;
	for (int i = 0; i < 6; ++i)
		m_windBounds[i] = 0.0f;
	m_bWindTrunk = false;
	m_windBarkCull = 0;
	m_windCullReport.clear();
	for (int i = 0; i < 5; ++i)
		m_windTrunk[i] = 0.0f;
	m_windReport.clear();
}

CGrannyModel::CGrannyModel()
{
	Initialize();
}

CGrannyModel::~CGrannyModel()
{
	Destroy();
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec

//////////////////////////////////////////////////////////////////////////
// ATH64 PNTW: SpeedTree Games-wind trees.
// GR2 from SpeedTree (mesh packer ATH64_Wind.lua) -> FBX -> 3ds Max -> Granny.
// TextureCoordinates0..10:
//  0 uv | 1 b1 pivot xy | 2 b1 pivot z, b1 weight | 3 b1 dir xy | 4 b1 dir z, b2 weight
//  5 b2 pivot xy | 6 b2 pivot z, ripple | 7 b2 dir xy | 8 b2 dir z, AO
//  9 raw pos xy | 10 raw pos z, flags (geometry type + 8 * two-sided)
// Pivots/directions are in SpeedTree space; the unit/axis conversion done on the
// way (SpeedTree export, Max import, Granny) is recovered by fitting the raw
// position (9/10) to the final vertex position, then applied to the wind data.
// Vertices are welded (Max splits every face corner) and drawn with 32-bit indices.
//////////////////////////////////////////////////////////////////////////
namespace
{
	granny_data_type_definition GrannyPNTWSourceVertexType[] =
	{
		{GrannyReal32Member, GrannyVertexPositionName, 0, 3},
		{GrannyReal32Member, GrannyVertexNormalName, 0, 3},
		{GrannyReal32Member, GrannyVertexTextureCoordinatesName"0", 0, 2},
		{GrannyReal32Member, GrannyVertexTextureCoordinatesName"1", 0, 2},
		{GrannyReal32Member, GrannyVertexTextureCoordinatesName"2", 0, 2},
		{GrannyReal32Member, GrannyVertexTextureCoordinatesName"3", 0, 2},
		{GrannyReal32Member, GrannyVertexTextureCoordinatesName"4", 0, 2},
		{GrannyReal32Member, GrannyVertexTextureCoordinatesName"5", 0, 2},
		{GrannyReal32Member, GrannyVertexTextureCoordinatesName"6", 0, 2},
		{GrannyReal32Member, GrannyVertexTextureCoordinatesName"7", 0, 2},
		{GrannyReal32Member, GrannyVertexTextureCoordinatesName"8", 0, 2},
		{GrannyReal32Member, GrannyVertexTextureCoordinatesName"9", 0, 2},
		{GrannyReal32Member, GrannyVertexTextureCoordinatesName"10", 0, 2},
		{GrannyEndMember}
	};

	struct SWindSrcVertex
	{
		float pos[3];
		float nrm[3];
		float uv[11][2];
	};
	static_assert(sizeof(SWindSrcVertex) == 112, "must match GrannyPNTWSourceVertexType");

	struct SWindLeafStat
	{
		unsigned foliageVerts = 0, noRipple = 0, noDist = 0, layoutV2 = 0;
		double distSum = 0.0;
	};
	SWindLeafStat s_windStat;

	inline DWORD WindUnorm8(float v)
	{
		v = v * 255.0f + 0.5f;
		return (DWORD)(v < 0.0f ? 0.0f : (v > 255.0f ? 255.0f : v));
	}

	// B8G8R8A8_UNORM (COLOR semantic): shader .rgb = xyz, .a = a.
	inline DWORD WindPackDir(const float d[3], float a)
	{
		return (WindUnorm8(a) << 24) | (WindUnorm8(d[0] * 0.5f + 0.5f) << 16)
			| (WindUnorm8(d[1] * 0.5f + 0.5f) << 8) | WindUnorm8(d[2] * 0.5f + 0.5f);
	}

	// v133: 76-byte loader vertex -> 48-byte GPU vertex (see TPNTWPackedVertex).
	inline DWORD WindHalf2(float a, float b)
	{
		return (DWORD)DirectX::PackedVector::XMConvertFloatToHalf(a)
			| ((DWORD)DirectX::PackedVector::XMConvertFloatToHalf(b) << 16);
	}

	inline void WindOctEncode(float x, float y, float z, float& ox, float& oy)
	{
		const float s = fabsf(x) + fabsf(y) + fabsf(z);
		if (s < 1e-8f)
		{
			ox = 0.0f; // decodes to +Z
			oy = 0.0f;
			return;
		}
		x /= s;
		y /= s;
		if (z < 0.0f)
		{
			const float tx = (1.0f - fabsf(y)) * (x >= 0.0f ? 1.0f : -1.0f);
			const float ty = (1.0f - fabsf(x)) * (y >= 0.0f ? 1.0f : -1.0f);
			x = tx;
			y = ty;
		}
		ox = x;
		oy = y;
	}

	inline DWORD WindSnorm16(float v)
	{
		v = v < -1.0f ? -1.0f : (v > 1.0f ? 1.0f : v);
		return (DWORD)(WORD)(short)floorf(v * 32767.0f + 0.5f);
	}

	inline float WindChannel(DWORD c, int shift)
	{
		return (float)((c >> shift) & 0xFFu) / 255.0f;
	}

	TPNTWPackedVertex WindPackVertex(const TPNTWVertex& v)
	{
		TPNTWPackedVertex o;
		o.position = v.position;
		o.texCoord = v.texCoord;
		float nx = v.normal.x, ny = v.normal.y, nz = v.normal.z;
		const float nl = sqrtf(nx * nx + ny * ny + nz * nz);
		if (nl > 1e-8f)
		{
			nx /= nl; ny /= nl; nz /= nl;
		}
		else
		{
			nx = 0.0f; ny = 0.0f; nz = 1.0f;
		}
		float ox, oy;
		WindOctEncode(nx, ny, nz, ox, oy);
		o.packed[0] = WindSnorm16(ox) | (WindSnorm16(oy) << 16);
		o.packed[1] = WindHalf2(v.wind1[0], v.wind1[1]);
		o.packed[2] = WindHalf2(v.wind1[2], v.wind1[3]);
		o.packed[3] = WindHalf2(v.wind2[0], v.wind2[1]);
		o.packed[4] = WindHalf2(v.wind2[2], v.wind2[3]);
		// dir1/dir2 are ARGB (r = bits 16..23 = x, g = 8..15 = y, b = 0..7 = z, a = 24..31).
		WindOctEncode(WindChannel(v.dir1, 16) * 2.0f - 1.0f, WindChannel(v.dir1, 8) * 2.0f - 1.0f,
			WindChannel(v.dir1, 0) * 2.0f - 1.0f, ox, oy);
		// Foliage (leaf flag byte) always flutters: ripple >= 0.45 (the old VS did
		// max(ripple, flag * 0.45); exports without branch data carry ripple 0).
		DWORD ripple = (v.dir1 >> 24) & 0xFFu;
		if ((v.leaf & 0xFFu) != 0 && ripple < 115u)
			ripple = 115u;
		o.packed[5] = WindUnorm8(ox * 0.5f + 0.5f) | (WindUnorm8(oy * 0.5f + 0.5f) << 8)
			| (ripple << 16) | (((v.dir2 >> 24) & 0xFFu) << 24);
		WindOctEncode(WindChannel(v.dir2, 16) * 2.0f - 1.0f, WindChannel(v.dir2, 8) * 2.0f - 1.0f,
			WindChannel(v.dir2, 0) * 2.0f - 1.0f, ox, oy);
		o.packed[6] = WindUnorm8(ox * 0.5f + 0.5f) | (WindUnorm8(oy * 0.5f + 0.5f) << 8)
			| (((v.leaf >> 16) & 0xFFu) << 16) | (((v.leaf >> 8) & 0xFFu) << 24);
		return o;
	}

	// ATH64_Wind.lua v2 stores branch directions octahedral-encoded in 2 floats.
	void WindOctDecode(float x, float y, float out[3])
	{
		float z = 1.0f - fabsf(x) - fabsf(y);
		if (z < 0.0f)
		{
			const float ox = (1.0f - fabsf(y)) * (x >= 0.0f ? 1.0f : -1.0f);
			const float oy = (1.0f - fabsf(x)) * (y >= 0.0f ? 1.0f : -1.0f);
			x = ox;
			y = oy;
		}
		const float l = sqrtf(x * x + y * y + z * z);
		const float il = l > 1e-8f ? 1.0f / l : 0.0f;
		out[0] = x * il; out[1] = y * il; out[2] = z * il;
	}

	inline float WindHash01(float a, float b, float c)
	{
		const float v = sinf(a * 12.9898f + b * 78.233f + c * 37.719f) * 43758.5453f;
		return v - floorf(v);
	}

	bool WindInvert4(const double m[4][4], double out[4][4])
	{
		double a[4][8];
		for (int r = 0; r < 4; ++r)
			for (int c = 0; c < 8; ++c)
				a[r][c] = c < 4 ? m[r][c] : (c - 4 == r ? 1.0 : 0.0);
		for (int c = 0; c < 4; ++c)
		{
			int piv = c;
			for (int r = c + 1; r < 4; ++r)
				if (fabs(a[r][c]) > fabs(a[piv][c]))
					piv = r;
			if (fabs(a[piv][c]) < 1e-12)
				return false;
			if (piv != c)
				for (int k = 0; k < 8; ++k)
					std::swap(a[c][k], a[piv][k]);
			const double inv = 1.0 / a[c][c];
			for (int k = 0; k < 8; ++k)
				a[c][k] *= inv;
			for (int r = 0; r < 4; ++r)
			{
				if (r == c)
					continue;
				const double f = a[r][c];
				if (f != 0.0)
					for (int k = 0; k < 8; ++k)
						a[r][k] -= f * a[c][k];
			}
		}
		for (int r = 0; r < 4; ++r)
			for (int c = 0; c < 4; ++c)
				out[r][c] = a[r][c + 4];
		return true;
	}

	struct SWindVertexHash
	{
		size_t operator()(const TPNTWVertex& v) const
		{
			const unsigned char* p = reinterpret_cast<const unsigned char*>(&v);
			unsigned long long h = 1469598103934665603ull;
			for (size_t i = 0; i < sizeof(TPNTWVertex); ++i)
			{
				h ^= p[i];
				h *= 1099511628211ull;
			}
			return (size_t)h;
		}
	};
	struct SWindVertexEqual
	{
		bool operator()(const TPNTWVertex& a, const TPNTWVertex& b) const
		{
			return memcmp(&a, &b, sizeof(TPNTWVertex)) == 0;
		}
	};
}

bool CGrannyModel::__LoadWindTree()
{
	const int meshCount = GetMeshCount();
	if (meshCount <= 0 || m_idxCount <= 0)
		return true;

	// 1) Source vertices / mesh-relative indices.
	std::vector<std::vector<SWindSrcVertex>> src(meshCount);
	std::vector<std::vector<UINT>> srcIdx(meshCount);
	for (int m = 0; m < meshCount; ++m)
	{
		granny_mesh* pgrnMesh = m_pgrnModel->MeshBindings[m].Mesh;
		const int vc = GrannyGetMeshVertexCount(pgrnMesh);
		const int ic = GrannyGetMeshIndexCount(pgrnMesh);
		if (vc > 0)
		{
			src[m].resize(vc);
			GrannyCopyMeshVertices(pgrnMesh, GrannyPNTWSourceVertexType, src[m].data());
		}
		if (ic > 0)
		{
			srcIdx[m].resize(ic);
			GrannyCopyMeshIndices(pgrnMesh, sizeof(UINT), srcIdx[m].data());
		}
	}

	// 1b) Max/Granny flip V (v -> 1 - v) on every UV set. SpeedTree UVs + DDS are
	// already D3D-ready, so the flip is undone on UV 0 (texture) and 1..10 (wind).
	// Detect it on the flags channel (10.v): the packer writes geometry type +
	// 8 * two-sided + 16 (>= 0, older exports without +16 too), so a flipped
	// value is <= 1 and mostly negative. Undo the flip on UV 1..10.
	bool vFlipped = false;
	{
		size_t total = 0, low = 0;
		for (int m = 0; m < meshCount; ++m)
			for (size_t i = 0; i < src[m].size(); i += 5)
			{
				++total;
				if (src[m][i].uv[10][1] < 0.5f)
					++low;
			}
		vFlipped = total > 0 && low * 2 > total;
		if (vFlipped)
			for (int m = 0; m < meshCount; ++m)
				for (SWindSrcVertex& v : src[m])
					for (int k = 1; k <= 10; ++k)
						v.uv[k][1] = 1.0f - v.uv[k][1];
	}

	// 2) Fit final = A * [raw, 1] (least squares, every 3rd vertex is plenty).
	double MtM[4][4] = {}, FtM[3][4] = {};
	bool anyWeight = false;
	double rawExtent = 0.0;
	double pivotExtent = 0.0;
	for (int m = 0; m < meshCount; ++m)
	{
		for (size_t i = 0; i < src[m].size(); ++i)
		{
			const SWindSrcVertex& v = src[m][i];
			if (v.uv[2][1] > 0.0f || v.uv[4][1] > 0.0f)
				anyWeight = true;
			pivotExtent = (std::max)(pivotExtent, (double)(fabsf(v.uv[1][0]) + fabsf(v.uv[1][1]) + fabsf(v.uv[2][0])
				+ fabsf(v.uv[5][0]) + fabsf(v.uv[5][1]) + fabsf(v.uv[6][0])));
			if ((i % 3) != 0)
				continue;
			const double r[4] = { v.uv[9][0], v.uv[9][1], v.uv[10][0], 1.0 };
			rawExtent = (std::max)(rawExtent, fabs(r[0]) + fabs(r[1]) + fabs(r[2]));
			for (int a = 0; a < 4; ++a)
			{
				for (int b = 0; b < 4; ++b)
					MtM[a][b] += r[a] * r[b];
				for (int k = 0; k < 3; ++k)
					FtM[k][a] += v.pos[k] * r[a];
			}
		}
	}

	float A[3][4] = { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 } };
	bool fitOk = false;
	double inv[4][4];
	if (rawExtent > 1e-3 && WindInvert4(MtM, inv))
	{
		for (int k = 0; k < 3; ++k)
			for (int c = 0; c < 4; ++c)
			{
				double sum = 0.0;
				for (int a = 0; a < 4; ++a)
					sum += FtM[k][a] * inv[a][c];
				A[k][c] = (float)sum;
			}
		fitOk = true;
	}

	// Fit check: the conversion is exact, so the error must be tiny.
	double err2 = 0.0, ext2 = 0.0;
	size_t errN = 0;
	if (fitOk)
	{
		for (int m = 0; m < meshCount; ++m)
			for (size_t i = 0; i < src[m].size(); i += 7)
			{
				const SWindSrcVertex& v = src[m][i];
				const float r[3] = { v.uv[9][0], v.uv[9][1], v.uv[10][0] };
				for (int k = 0; k < 3; ++k)
				{
					const double f = A[k][0] * r[0] + A[k][1] * r[1] + A[k][2] * r[2] + A[k][3];
					err2 += (f - v.pos[k]) * (f - v.pos[k]);
					ext2 += (double)v.pos[k] * v.pos[k];
				}
				++errN;
			}
		const double rms = errN ? sqrt(err2 / errN) : 0.0;
		const double size = errN ? sqrt(ext2 / errN) : 0.0;
		if (rms > 0.02 * (std::max)(size, 1.0))
		{
			TraceError("CGrannyModel: SpeedTree wind data does not match the mesh (fit rms %.2f, size %.1f) - wind data ignored", rms, size);
			fitOk = false;
		}
	}
	// Branch pivots must exist: an export where every pivot is 0 carries no
	// usable branch data -> trunk sway only (AO and leaf flags are still used).
	m_bWindData = fitOk && anyWeight && pivotExtent > 1e-3;

	// SpeedTree Games weights are small (Oak: <= 0.28 for level 1). Normalize per
	// tree so the branch tips get the full Fan bend, like the Modeler preview.
	s_windStat = SWindLeafStat();
	float maxW1 = 0.0f, maxW2 = 0.0f, maxRipple = 0.0f;
	for (int m = 0; m < meshCount; ++m)
		for (const SWindSrcVertex& v : src[m])
		{
			maxW1 = (std::max)(maxW1, v.uv[2][1]);
			maxW2 = (std::max)(maxW2, v.uv[4][1]);
			maxRipple = (std::max)(maxRipple, v.uv[6][1]);
		}
	const float invW1 = maxW1 > 1e-4f ? 1.0f / maxW1 : 0.0f;
	const float invW2 = maxW2 > 1e-4f ? 1.0f / maxW2 : 0.0f;
	const float invRipple = maxRipple > 1e-4f ? 1.0f / maxRipple : 0.0f;
	if (fitOk && !m_bWindData)
		TraceError("CGrannyModel: SpeedTree export has no branch pivots - trunk sway only (check the mesh packer)");

	auto xformPoint = [&](float x, float y, float z, float out[3])
	{
		for (int k = 0; k < 3; ++k)
			out[k] = A[k][0] * x + A[k][1] * y + A[k][2] * z + A[k][3];
	};
	auto xformDir = [&](float x, float y, float z, float out[3])
	{
		float l2 = 0.0f;
		for (int k = 0; k < 3; ++k)
		{
			out[k] = A[k][0] * x + A[k][1] * y + A[k][2] * z;
			l2 += out[k] * out[k];
		}
		const float il = l2 > 1e-12f ? 1.0f / sqrtf(l2) : 0.0f;
		for (int k = 0; k < 3; ++k)
			out[k] *= il;
	};

	// 2b) Use the SpeedTree model space itself (raw position, cm, Z up) instead of
	// what came out of Max: the Max system unit (inches -> 0.394), the import axis
	// and the pivot no longer change the tree. Normals go back with the inverse of
	// the fitted rotation; pivots/directions are already raw, so A becomes identity.
	const float fitRows[3][4] = {
		{ A[0][0], A[0][1], A[0][2], A[0][3] },
		{ A[1][0], A[1][1], A[1][2], A[1][3] },
		{ A[2][0], A[2][1], A[2][2], A[2][3] } };
	if (fitOk)
	{
		for (int m = 0; m < meshCount; ++m)
			for (SWindSrcVertex& v : src[m])
			{
				const float n[3] = { v.nrm[0], v.nrm[1], v.nrm[2] };
				float r[3];
				for (int k = 0; k < 3; ++k)
					r[k] = A[0][k] * n[0] + A[1][k] * n[1] + A[2][k] * n[2]; // A^T * n
				const float l2 = r[0] * r[0] + r[1] * r[1] + r[2] * r[2];
				const float il = l2 > 1e-20f ? 1.0f / sqrtf(l2) : 0.0f;
				v.nrm[0] = r[0] * il; v.nrm[1] = r[1] * il; v.nrm[2] = r[2] * il;
				v.pos[0] = v.uv[9][0]; v.pos[1] = v.uv[9][1]; v.pos[2] = v.uv[10][0];
			}
		for (int k = 0; k < 3; ++k)
			for (int c = 0; c < 4; ++c)
				A[k][c] = (k == c) ? 1.0f : 0.0f;
	}

	// 3) Pack + weld per mesh.
	int boundsLod = 1 << 30;
	for (int m = 0; m < meshCount; ++m)
		boundsLod = (std::min)(boundsLod, m_meshLod.empty() ? -1 : m_meshLod[m]);

	std::vector<TPNTWVertex> vertices;
	std::vector<UINT> indices((size_t)m_idxCount, 0);
	std::vector<float> barkPoints; // xyz of bark (non-foliage) vertices, most detailed LOD
	size_t barkOutward = 0, barkInward = 0; // bark winding vote
	size_t srcTotal = 0;
	bool first = true;
	for (int m = 0; m < meshCount; ++m)
	{
		CGrannyMesh& rMesh = m_meshs[m];
		const std::vector<SWindSrcVertex>& sv = src[m];
		srcTotal += sv.size();
		const int base = (int)vertices.size();
		rMesh.SetVertexBasePosition(base);

		std::unordered_map<TPNTWVertex, UINT, SWindVertexHash, SWindVertexEqual> unique;
		unique.reserve(sv.size());
		std::vector<UINT> remap(sv.size());
		std::vector<BYTE> foliage(sv.size(), 0);
		const bool countBounds = m_meshLod.empty() || m_meshLod[m] == boundsLod;
		for (size_t i = 0; i < sv.size(); ++i)
		{
			const SWindSrcVertex& s = sv[i];
			TPNTWVertex d;
			memset(&d, 0, sizeof(d));
			d.position.x = s.pos[0]; d.position.y = s.pos[1]; d.position.z = s.pos[2];
			d.normal.x = s.nrm[0]; d.normal.y = s.nrm[1]; d.normal.z = s.nrm[2];
			// SpeedTree DDS + SpeedTree UVs already match D3D: the V flip done by
			// Max/Granny is undone on the texture coordinate too (checked on the
			// leaf atlas alpha: flipped V samples the bark area of the atlas).
			d.texCoord.x = s.uv[0][0]; d.texCoord.y = vFlipped ? 1.0f - s.uv[0][1] : s.uv[0][1];
			float ao = 1.0f;
			// Flags: geometry type + 8 * two-sided + 16 (marker) + 32 (v2 layout).
			int flags = fitOk ? (int)floorf(s.uv[10][1] + 0.5f) : 0;
			const bool layoutV2 = flags >= 32;
			if (layoutV2)
			{
				flags -= 32;
				++s_windStat.layoutV2;
			}
			if (flags >= 16)
				flags -= 16;
			if (flags < 0)
				flags = 0;
			bool isFoliage = false;
			if (fitOk)
			{
				const int geometryType = flags & 7; // Branch=0, Frond, Leaf, FacingLeaf, Billboard
				isFoliage = (flags & 8) != 0 || (geometryType >= 1 && geometryType <= 3);
			}
			// Per-leaf data (v2: phase + distance from the leaf stem; v1: one phase
			// per twig from the level-2 pivot, fixed distance).
			float leafPhase = WindHash01(s.uv[5][0], s.uv[5][1], s.uv[6][0]);
			float leafDist = 25.0f;
			if (layoutV2)
			{
				leafPhase = s.uv[4][0] - floorf(s.uv[4][0]);
				leafDist = (std::max)(0.0f, s.uv[8][0]);
			}
			if (isFoliage)
			{
				++s_windStat.foliageVerts;
				if (leafDist < 5.0f)
				{
					// Fronds / cluster cards carry no stem distance: use the distance
					// to the twig pivot so the card still flaps from its base.
					++s_windStat.noDist;
					const float dx = s.pos[0] - s.uv[5][0], dy = s.pos[1] - s.uv[5][1], dz = s.pos[2] - s.uv[6][0];
					leafDist = (std::min)(60.0f, (std::max)(12.0f, sqrtf(dx * dx + dy * dy + dz * dz) * 0.35f));
				}
				s_windStat.distSum += leafDist;
			}
			// b = 1 for foliage (shader: leaves always flutter, like the Modeler).
			d.leaf = (WindUnorm8(leafPhase) << 16) | (WindUnorm8(leafDist / 100.0f) << 8) | (isFoliage ? 0xFFu : 0u);
			if (m_bWindData)
			{
				float p1[3], p2[3], d1[3], d2[3];
				xformPoint(s.uv[1][0], s.uv[1][1], s.uv[2][0], p1);
				xformPoint(s.uv[5][0], s.uv[5][1], s.uv[6][0], p2);
				if (layoutV2)
				{
					WindOctDecode(s.uv[3][0], s.uv[3][1], d1);
					WindOctDecode(s.uv[7][0], s.uv[7][1], d2);
				}
				else
				{
					xformDir(s.uv[3][0], s.uv[3][1], s.uv[4][0], d1);
					xformDir(s.uv[7][0], s.uv[7][1], s.uv[8][0], d2);
				}
				const float w1 = (std::min)(1.0f, (std::max)(0.0f, s.uv[2][1] * invW1));
				const float w2 = (std::min)(1.0f, (std::max)(0.0f, s.uv[4][1] * invW2));
				d.wind1[0] = p1[0]; d.wind1[1] = p1[1]; d.wind1[2] = p1[2]; d.wind1[3] = w1;
				d.wind2[0] = p2[0]; d.wind2[1] = p2[1]; d.wind2[2] = p2[2]; d.wind2[3] = w2;
				float ripple = (std::min)(1.0f, (std::max)(0.0f, s.uv[6][1] * invRipple));
				if (isFoliage)
				{
					// SpeedTree paints ripple low on most leaves (max 0.7, many near 0):
					// lift the curve and keep a floor so every leaf moves.
					if (ripple < 0.05f)
						++s_windStat.noRipple;
					ripple = (std::max)(0.45f, sqrtf(ripple));
				}
				ao = (std::min)(1.0f, (std::max)(0.0f, s.uv[8][1]));
				d.dir1 = WindPackDir(d1, ripple);
				d.dir2 = WindPackDir(d2, ao);
			}
			else
			{
				const float up[3] = { 0.0f, 0.0f, 1.0f };
				if (fitOk)
					ao = (std::min)(1.0f, (std::max)(0.0f, s.uv[8][1]));
				d.dir1 = WindPackDir(up, 0.0f);
				d.dir2 = WindPackDir(up, ao);
			}
			foliage[i] = isFoliage ? 1 : 0;

			auto it = unique.find(d);
			if (it == unique.end())
			{
				const UINT local = (UINT)(vertices.size() - base);
				unique.emplace(d, local);
				vertices.push_back(d);
				remap[i] = local;
			}
			else
				remap[i] = it->second;

			if (countBounds)
			{
				const float p[3] = { s.pos[0], s.pos[1], s.pos[2] };
				for (int k = 0; k < 3; ++k)
				{
					if (first || p[k] < m_windBounds[k]) m_windBounds[k] = p[k];
					if (first || p[k] > m_windBounds[k + 3]) m_windBounds[k + 3] = p[k];
				}
				first = false;
			}
		}

		const std::vector<UINT>& si = srcIdx[m];
		const int idxBase = rMesh.GetIndexBasePosition();
		for (size_t i = 0; i < si.size() && idxBase + i < indices.size(); ++i)
			indices[idxBase + i] = si[i] < remap.size() ? remap[si[i]] : 0;

		// Foliage hint per material group (alpha test, back-face lighting).
		granny_mesh* pgrnMesh = m_pgrnModel->MeshBindings[m].Mesh;
		const granny_tri_material_group* pgrnGroups = GrannyGetMeshTriangleGroups(pgrnMesh);
		const int grnGroupCount = GrannyGetMeshTriangleGroupCount(pgrnMesh);
		for (int g = 0; g < rMesh.GetTriGroupCount(); ++g)
		{
			CGrannyMesh::TTriGroupNode* group = rMesh.GetTriGroup(g);
			if (!group)
				continue;
			if (!fitOk)
			{
				// No SpeedTree vertex flags (default mesh packer): every material
				// that is not bark is a leaf / frond card ("Bark_Base_Mat").
				const int mi = (pgrnGroups && g < grnGroupCount) ? pgrnGroups[g].MaterialIndex : -1;
				const granny_material* mat = (mi >= 0 && mi < pgrnMesh->MaterialBindingCount)
					? pgrnMesh->MaterialBindings[mi].Material : nullptr;
				std::string name = (mat && mat->Name) ? mat->Name : "";
				for (char& c : name)
					c = (char)tolower((unsigned char)c);
				if (!name.empty() && name.find("bark") == std::string::npos)
					group->windFlags |= 1;
				continue;
			}
			const int local = group->idxPos - idxBase;
			const int count = (std::min)(group->triCount * 3, 3 * 256);
			for (int k = 0; k < count; ++k)
			{
				const size_t ii = (size_t)local + k;
				if (ii < si.size() && si[ii] < foliage.size() && foliage[si[ii]])
				{
					group->windFlags |= 1;
					break;
				}
			}
		}

		// Bark winding vote (all LODs): geometric face normal vs. the exported
		// vertex normals. Lets the renderer back-face cull the (closed) bark
		// with the right mode; ambiguous meshes stay two-sided.
		for (int g = 0; g < rMesh.GetTriGroupCount(); ++g)
		{
			const CGrannyMesh::TTriGroupNode* group = rMesh.GetTriGroup(g);
			if (!group || (group->windFlags & 1))
				continue;
			const int local = group->idxPos - idxBase;
			for (int t = 0; t < group->triCount; ++t)
			{
				const size_t i0 = (size_t)local + t * 3;
				if (i0 + 2 >= si.size())
					break;
				const UINT a = si[i0], b = si[i0 + 1], c = si[i0 + 2];
				if (a >= sv.size() || b >= sv.size() || c >= sv.size())
					continue;
				const float* p0 = sv[a].pos; const float* p1 = sv[b].pos; const float* p2 = sv[c].pos;
				const float e1[3] = { p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2] };
				const float e2[3] = { p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2] };
				const float gn[3] = { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0] };
				float vn[3];
				for (int k = 0; k < 3; ++k)
					vn[k] = sv[a].nrm[k] + sv[b].nrm[k] + sv[c].nrm[k];
				const float d = gn[0] * vn[0] + gn[1] * vn[1] + gn[2] * vn[2];
				if (d > 0.0f)
					++barkOutward;
				else if (d < 0.0f)
					++barkInward;
			}
		}

		// Bark vertices of the most detailed LOD -> trunk collision below.
		if (countBounds)
		{
			std::vector<BYTE> used(sv.size(), 0);
			for (int g = 0; g < rMesh.GetTriGroupCount(); ++g)
			{
				const CGrannyMesh::TTriGroupNode* group = rMesh.GetTriGroup(g);
				if (!group || (group->windFlags & 1))
					continue;
				const int local = group->idxPos - idxBase;
				for (int k = 0; k < group->triCount * 3; ++k)
				{
					const size_t ii = (size_t)local + k;
					if (ii >= si.size() || si[ii] >= sv.size() || used[si[ii]])
						continue;
					used[si[ii]] = 1;
					const float* p = sv[si[ii]].pos;
					barkPoints.insert(barkPoints.end(), { p[0], p[1], p[2] });
				}
			}
		}
	}
	m_bWindBounds = !first;
	// > 90% agreement -> cull; otherwise keep the bark two-sided.
	{
		const size_t total = barkOutward + barkInward;
		m_windBarkCull = 0;
		if (total >= 64)
		{
			if (barkOutward * 10 >= total * 9)
				m_windBarkCull = 1; // CCW outward, like every Max/Granny model -> CULL_FRONT
			else if (barkInward * 10 >= total * 9)
				m_windBarkCull = 2; // mirrored winding -> CULL_BACK
		}
		char cullLine[160];
		_snprintf_s(cullLine, _TRUNCATE, "  bark winding: outward %u, inward %u -> %s\n",
			(unsigned)barkOutward, (unsigned)barkInward,
			m_windBarkCull == 1 ? "cull front (one-sided bark)" : m_windBarkCull == 2 ? "cull back (one-sided bark)" : "two-sided (ambiguous)");
		m_windCullReport = cullLine;
	}

	// Trunk cylinder: bark in a band low on the tree (above the root flare,
	// below the first forks). Center = mean, radius = 85th percentile distance.
	if (m_bWindBounds)
	{
		const float minZ = m_windBounds[2];
		const float height = (std::max)(1.0f, m_windBounds[5] - m_windBounds[2]);
		const float bandLo = minZ + height * 0.06f, bandHi = minZ + height * 0.16f;
		double cx = 0.0, cy = 0.0;
		size_t count = 0;
		for (size_t i = 0; i + 2 < barkPoints.size(); i += 3)
			if (barkPoints[i + 2] >= bandLo && barkPoints[i + 2] <= bandHi)
			{
				cx += barkPoints[i];
				cy += barkPoints[i + 1];
				++count;
			}
		float radius = height * 0.03f;
		if (count >= 8)
		{
			cx /= count;
			cy /= count;
			std::vector<float> dist;
			dist.reserve(count);
			for (size_t i = 0; i + 2 < barkPoints.size(); i += 3)
				if (barkPoints[i + 2] >= bandLo && barkPoints[i + 2] <= bandHi)
					dist.push_back(sqrtf((float)((barkPoints[i] - cx) * (barkPoints[i] - cx) + (barkPoints[i + 1] - cy) * (barkPoints[i + 1] - cy))));
			const size_t nth = (size_t)(dist.size() * 0.85f);
			std::nth_element(dist.begin(), dist.begin() + (std::min)(nth, dist.size() - 1), dist.end());
			radius = dist[(std::min)(nth, dist.size() - 1)];
		}
		else
		{
			cx = (m_windBounds[0] + m_windBounds[3]) * 0.5;
			cy = (m_windBounds[1] + m_windBounds[4]) * 0.5;
		}
		m_windTrunk[0] = (float)cx;
		m_windTrunk[1] = (float)cy;
		m_windTrunk[2] = (std::max)(radius, 5.0f);
		m_windTrunk[3] = minZ;
		m_windTrunk[4] = height * 0.35f;
		m_bWindTrunk = true;
	}

	if (vertices.empty())
		return false;

	// v133: upload the 48-byte packed vertex (decoded in vegetation_wind_vs.hlsl).
	std::vector<TPNTWPackedVertex> packedVerts(vertices.size());
	for (size_t i = 0; i < vertices.size(); ++i)
		packedVerts[i] = WindPackVertex(vertices[i]);
	if (!m_pntVtxBuf.Create((int)packedVerts.size(), INPUT_LAYOUT_PNTW, D3D11_USAGE_DEFAULT, packedVerts.data()))
		return false;
	if (!m_idxBuf.Create(m_idxCount, DXGI_FORMAT_R32_UINT, D3D11_USAGE_DEFAULT, indices.data()))
		return false;

	m_rigidVtxCount = (int)vertices.size();
	m_vtxCount = m_rigidVtxCount;

	{
		char line[1024];
		_snprintf_s(line, _TRUNCATE,
			"  wind tree: %d meshes (max LOD %d), %u -> %u vertices after weld, %d indices (32-bit)\n"
			"  UV V flipped on the way (Max/Granny): %s\n"
			"  Max/Granny transform (ignored, SpeedTree cm space used): %s  rows [%.3f %.3f %.3f | %.1f] [%.3f %.3f %.3f | %.1f] [%.3f %.3f %.3f | %.1f]\n"
			"  branch data: %s (weights>0: %s, pivot extent %.1f, max weight L1 %.3f L2 %.3f ripple %.3f -> normalized to 1)\n",
			meshCount, m_maxMeshLod, (unsigned)srcTotal, (unsigned)vertices.size(), m_idxCount,
			vFlipped ? "yes (undone on UV 0-10)" : "no",
			fitOk ? "ok" : "FAILED (no raw position in UV 9/10)",
			fitRows[0][0], fitRows[0][1], fitRows[0][2], fitRows[0][3], fitRows[1][0], fitRows[1][1], fitRows[1][2], fitRows[1][3],
			fitRows[2][0], fitRows[2][1], fitRows[2][2], fitRows[2][3],
			m_bWindData ? "yes" : "NO -> trunk sway only", anyWeight ? "yes" : "no", pivotExtent, maxW1, maxW2, maxRipple);
		m_windReport = line;
		_snprintf_s(line, _TRUNCATE,
			"  leaves: layout v2 on %u/%u vertices, foliage vertices %u, without ripple %u (%.0f%%), without stem distance %u (fallback), mean leaf distance %.1f cm\n",
			s_windStat.layoutV2, (unsigned)srcTotal, s_windStat.foliageVerts, s_windStat.noRipple,
			s_windStat.foliageVerts ? 100.0 * s_windStat.noRipple / s_windStat.foliageVerts : 0.0,
			s_windStat.noDist, s_windStat.foliageVerts ? s_windStat.distSum / s_windStat.foliageVerts : 0.0);
		m_windReport += line;
		m_windReport += m_windCullReport;
		// Export check: value range of every SpeedTree UV channel (an all-zero /
		// all-constant channel means the mesh packer did not write it).
		m_windReport += "  uv ranges (after V unflip):";
		for (int k = 1; k <= 10; ++k)
			for (int c = 0; c < 2; ++c)
			{
				float lo = 0.0f, hi = 0.0f;
				bool any = false;
				for (int m = 0; m < meshCount; ++m)
					for (size_t i = 0; i < src[m].size(); i += 3)
					{
						const float v = src[m][i].uv[k][c];
						if (!any || v < lo) lo = v;
						if (!any || v > hi) hi = v;
						any = true;
					}
				_snprintf_s(line, _TRUNCATE, " uv%d.%c[%.2f..%.2f]", k, c ? 'y' : 'x', lo, hi);
				m_windReport += line;
			}
		m_windReport += "\n";
		if (m_bWindTrunk)
		{
			_snprintf_s(line, _TRUNCATE, "  bounds z %.1f..%.1f, trunk cylinder center (%.1f, %.1f) radius %.1f height %.1f\n",
				m_windBounds[2], m_windBounds[5], m_windTrunk[0], m_windTrunk[1], m_windTrunk[2], m_windTrunk[4]);
			m_windReport += line;
		}
		for (int m = 0; m < meshCount; ++m)
		{
			CGrannyMesh& rMesh = m_meshs[m];
			int foliageGroups = 0;
			for (int g = 0; g < rMesh.GetTriGroupCount(); ++g)
				if (rMesh.GetTriGroup(g) && (rMesh.GetTriGroup(g)->windFlags & 1))
					++foliageGroups;
			_snprintf_s(line, _TRUNCATE, "  mesh %d: LOD %d, vertex base %d, %d material groups (%d foliage)\n",
				m, m_meshLod.empty() ? -1 : m_meshLod[m], rMesh.GetVertexBasePosition(), rMesh.GetTriGroupCount(), foliageGroups);
			m_windReport += line;
		}
	}
	Tracef("CGrannyModel: SpeedTree wind tree - %d meshes (max LOD %d), %u -> %u vertices after weld, wind data: %s\n",
		meshCount, m_maxMeshLod, (unsigned)srcTotal, (unsigned)vertices.size(), m_bWindData ? "yes" : "no (trunk sway only)");
	return true;
}
