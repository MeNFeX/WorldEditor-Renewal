#pragma once
#include "../eterlib/GrpVertexBuffer.h"
#include "../eterlib/GrpIndexBuffer.h"

#include "Mesh.h"

class CGrannyModel : public CReferenceObject
{
	public:
		typedef struct SMeshNode
		{
			int					iMesh;
			const CGrannyMesh * pMesh;
			SMeshNode *			pNextMeshNode;
		} TMeshNode;

	public:
		CGrannyModel();
		virtual ~CGrannyModel();

		bool IsEmpty() const;
		bool CreateFromGrannyModelPointer(granny_model* pgrnModel);
		bool CreateDeviceObjects();
		void DestroyDeviceObjects();
		void Destroy();

		int GetRigidVertexCount() const;
		int GetDeformVertexCount() const;
		int GetVertexCount() const;

		int GetIdxCount();
		int GetMeshCount() const;
		CGrannyMesh * GetMeshPointer(int iMesh);
		granny_model * GetGrannyModelPointer();
		const CGrannyMesh* GetMeshPointer(int iMesh) const;

		ID3D11Buffer* GetPNTD3DVertexBuffer() const;
		EInputLayoutType GetLayoutType() const { return m_LayoutType; }
		ID3D11Buffer* GetSkinnedD3DVertexBuffer() const;  // GPU skinning vertex buffer
		ID3D11Buffer* GetD3DIndexBuffer() const;
		DXGI_FORMAT GetIndexFormat() const { return m_idxBuf.GetFormat(); }

		// ATH64 PNTW (SpeedTree Games-wind trees, see __LoadWindTree)
		int  GetMeshLodLevel(int iMesh) const { return (iMesh >= 0 && iMesh < (int)m_meshLod.size()) ? m_meshLod[iMesh] : -1; }
		int  GetMaxMeshLod() const { return m_maxMeshLod; }
		bool HasWindData() const { return m_bWindData; }
		// Bark winding found at load: 0 = keep two-sided, 1 = CULL_FRONT, 2 = CULL_BACK.
		int  GetWindBarkCull() const { return m_windBarkCull; }
		// Load report of a SpeedTree wind tree (fit, weld, wind data) for the vegetation log.
		const std::string& GetWindReport() const { return m_windReport; }
		// Model-space bounds of the most detailed LOD: min xyz, max xyz.
		bool GetWindTreeBounds(float out[6]) const
		{
			if (!m_bWindBounds) return false;
			for (int i = 0; i < 6; ++i) out[i] = m_windBounds[i];
			return true;
		}
		// Trunk collision cylinder found in the bark of the most detailed LOD:
		// center x, y, radius, base z, height (model space).
		bool GetWindTreeTrunk(float out[5]) const
		{
			if (!m_bWindTrunk) return false;
			for (int i = 0; i < 5; ++i) out[i] = m_windTrunk[i];
			return true;
		}

		// GPU Skinning support
		bool HasGPUSkinning() const { return m_bHasGPUSkinning; }
		int GetMaxBoneIndex() const { return m_maxBoneIndex; }

		const CGrannyModel::TMeshNode*  GetMeshNodeList(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType) const;

		bool LockVertices(void** indicies, void** vertices) const;
		void UnlockVertices() const;
		bool CanDeformPNTVertices() const { return false; }
		bool LockIndices(void** indices) const { if (indices) *indices = NULL; return false; }
		void UnlockIndices() const {}
		void DeformPNTVertices(void*, Matrix*, const std::vector<granny_mesh_binding*>&) const {}

		const CGrannyMaterialPalette& GetMaterialPalette() const;

	protected:
		bool LoadMeshs();
		bool LoadPNTVertices();
		bool LoadSkinnedVertices();  // Load skinned vertices for GPU skinning
		bool LoadIndices();
		void Initialize();

		BOOL CheckMeshIndex(int iIndex) const;
		void AppendMeshNode(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType, int iMesh);

	protected:
		// Granny Data
		granny_model *			m_pgrnModel;

		// Static Data
		CGrannyMesh *			m_meshs;

		CGraphicVertexBuffer	m_pntVtxBuf;	// for rigid mesh
		CGraphicVertexBuffer	m_skinnedVtxBuf; // for GPU skinned mesh (static buffer with blend weights)
		CGraphicIndexBuffer		m_idxBuf;
		bool					m_bHasGPUSkinning;
		int						m_maxBoneIndex;  // Max bone index used across all meshes (for selective upload)

		TMeshNode *				m_meshNodes;
		TMeshNode *				m_meshNodeLists[CGrannyMesh::TYPE_MAX_NUM][CGrannyMaterial::TYPE_MAX_NUM];

		int						m_deformVtxCount;
		int						m_rigidVtxCount;
		int						m_vtxCount;
		int						m_idxCount;

		int						m_meshNodeSize;
		int						m_meshNodeCapacity;

		CGrannyMaterialPalette	m_kMtrlPal;
	private:
		bool					m_bHaveBlendThing;
	public:
		bool					HaveBlendThing() { return m_bHaveBlendThing; }

	//////////////////////////////////////////////////////////////////////////
	// Vertex layout type (PNT or PNT2)
	protected:
		bool __LoadVertices();
		bool __LoadWindTree();
	protected:
		EInputLayoutType m_LayoutType;
		std::vector<int>	m_meshLod;
		int					m_maxMeshLod;
		bool				m_bWindData;
		bool				m_bWindBounds;
		float				m_windBounds[6];
		bool				m_bWindTrunk;
		std::string			m_windReport;
		std::string			m_windCullReport;
		int					m_windBarkCull;
		float				m_windTrunk[5];
	//////////////////////////////////////////////////////////////////////////
};
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
