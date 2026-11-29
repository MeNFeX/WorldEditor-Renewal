#include "StdAfx.h"
#include <algorithm>
#include <cmath>
#include "VTFInstanceManager.h"
#include "../EterBase/GraphicsPerfLog.h"
#include "ShaderManager.h"
#include "ShaderInit.h"
#include "Camera.h"
#include "../EterGrnLib/Model.h"
#include "../EterGrnLib/ModelInstance.h"
#include "../EterGrnLib/Mesh.h"
#include "../EterGrnLib/Material.h"

namespace
{
	bool IsVtfWorldMatrixSane(const Matrix& mat)
	{
		XMFLOAT4X4 w;
		XMStoreFloat4x4(&w, mat);
		const float* f = &w._11;
		for (int i = 0; i < 16; ++i)
		{
			if (!std::isfinite(f[i]))
				return false;
		}
		const float ax = fabsf(w._41) + fabsf(w._42) + fabsf(w._43);
		if (ax > 1.0e7f)
			return false;
		// All-zero / unwritten meshMatrices → verts collapse (transparent shards).
		const float basis = fabsf(w._11) + fabsf(w._22) + fabsf(w._33);
		if (basis < 1.0e-6f)
			return false;
		return true;
	}
}

ID3D11DeviceContext* CVTFInstanceManager::GetActiveContext() const
{
	return m_pContext;
}

// Thread-local batch state definition
thread_local CVTFInstanceManager::SBatchState CVTFInstanceManager::s_batchState;

CVTFInstanceManager::CVTFInstanceManager()
	: m_pDevice(nullptr)
	, m_pContext(nullptr)
	, m_bInitialized(false)
	, m_pTexture(nullptr)
	, m_pSRV(nullptr)
	, m_bPoolReady(false)
{
	ZeroMemory(m_apPoolTex, sizeof(m_apPoolTex));
	ZeroMemory(m_apPoolSRV, sizeof(m_apPoolSRV));
	ZeroMemory(m_auPoolNext, sizeof(m_auPoolNext));
}

// Instances per pool class (last class == VTF_MAX_INSTANCES).
static const UINT s_auVtfPoolCap[4] = { 16, 128, 512, VTF_MAX_INSTANCES };

void CVTFInstanceManager::CreateUploadPool()
{
	DestroyUploadPool();
	if (!m_pDevice)
		return;
	for (int c = 0; c < kVtfPoolClasses; ++c)
	{
		for (int k = 0; k < kVtfPoolRing; ++k)
		{
			D3D11_TEXTURE2D_DESC td = {};
			td.Width = s_auVtfPoolCap[c] * VTF_TEXELS_PER_INSTANCE;
			td.Height = 1;
			td.MipLevels = 1;
			td.ArraySize = 1;
			td.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
			td.SampleDesc.Count = 1;
			td.Usage = D3D11_USAGE_DYNAMIC;
			td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
			td.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
			if (FAILED(m_pDevice->CreateTexture2D(&td, nullptr, &m_apPoolTex[c][k])))
			{
				DestroyUploadPool();
				return;
			}
			D3D11_SHADER_RESOURCE_VIEW_DESC sd = {};
			sd.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
			sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
			sd.Texture2D.MipLevels = 1;
			if (FAILED(m_pDevice->CreateShaderResourceView(m_apPoolTex[c][k], &sd, &m_apPoolSRV[c][k])))
			{
				DestroyUploadPool();
				return;
			}
		}
	}
	m_bPoolReady = true;
}

void CVTFInstanceManager::DestroyUploadPool()
{
	for (int c = 0; c < kVtfPoolClasses; ++c)
	{
		for (int k = 0; k < kVtfPoolRing; ++k)
		{
			if (m_apPoolSRV[c][k]) { m_apPoolSRV[c][k]->Release(); m_apPoolSRV[c][k] = nullptr; }
			if (m_apPoolTex[c][k]) { m_apPoolTex[c][k]->Release(); m_apPoolTex[c][k] = nullptr; }
		}
		m_auPoolNext[c] = 0;
	}
	m_bPoolReady = false;
}

CVTFInstanceManager::~CVTFInstanceManager()
{
	Shutdown();
}

bool CVTFInstanceManager::Initialize(ID3D11Device* pDevice, ID3D11DeviceContext* pContext)
{
	if (m_bInitialized)
		return true;

	if (!pDevice || !pContext)
		return false;

	m_pDevice = pDevice;
	m_pContext = pContext;

	// Create the VTF texture: R32G32B32A32_FLOAT format
	// Width = VTF_TEXTURE_WIDTH (4096), Height = 1
	// Each instance uses 4 consecutive texels
	D3D11_TEXTURE2D_DESC texDesc = {};
	texDesc.Width = VTF_TEXTURE_WIDTH;
	texDesc.Height = VTF_TEXTURE_HEIGHT;
	texDesc.MipLevels = 1;
	texDesc.ArraySize = 1;
	texDesc.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
	texDesc.SampleDesc.Count = 1;
	texDesc.SampleDesc.Quality = 0;
	texDesc.Usage = D3D11_USAGE_DYNAMIC;
	texDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	texDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

	HRESULT hr = m_pDevice->CreateTexture2D(&texDesc, nullptr, &m_pTexture);
	if (FAILED(hr))
	{
		TraceError("CVTFInstanceManager::Initialize - Failed to create VTF texture (hr=0x%08X)", hr);
		return false;
	}

	// Create SRV
	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MostDetailedMip = 0;
	srvDesc.Texture2D.MipLevels = 1;

	hr = m_pDevice->CreateShaderResourceView(m_pTexture, &srvDesc, &m_pSRV);
	if (FAILED(hr))
	{
		TraceError("CVTFInstanceManager::Initialize - Failed to create VTF SRV (hr=0x%08X)", hr);
		m_pTexture->Release();
		m_pTexture = nullptr;
		return false;
	}

	CreateUploadPool();
	m_bInitialized = true;
	Tracef("CVTFInstanceManager initialized: %dx%d R32G32B32A32_FLOAT (max %d instances)\n",
		VTF_TEXTURE_WIDTH, VTF_TEXTURE_HEIGHT, VTF_MAX_INSTANCES);
	return true;
}

void CVTFInstanceManager::Shutdown()
{
	DestroyUploadPool();
	if (m_pSRV)
	{
		m_pSRV->Release();
		m_pSRV = nullptr;
	}
	if (m_pTexture)
	{
		m_pTexture->Release();
		m_pTexture = nullptr;
	}
	m_bInitialized = false;
}

void CVTFInstanceManager::BeginBatch()
{
	s_batchState.instanceData.clear();
	s_batchState.uInstanceCount = 0;
}

int CVTFInstanceManager::AddInstance(const Matrix* pWorld, float fDiffuseR, float fDiffuseG,
	float fDiffuseB, float fDiffuseA)
{
	XMFLOAT4 vParams(fDiffuseR, fDiffuseG, fDiffuseB, fDiffuseA);
	return AddInstance(pWorld, vParams);
}

int CVTFInstanceManager::AddInstance(const Matrix* pWorld, const XMFLOAT4& vParams)
{
	if (s_batchState.uInstanceCount >= VTF_MAX_INSTANCES)
		return -1;

	(void)vParams;

	SVTFInstanceData data;

	// Raw row-major rows into the VTF texture. mesh_vtf_vs rebuilds with matrix(row0..3)
	// and mul(float4, matrix). Do NOT transpose here — CB upload uses Transpose because
	// HLSL cbuffers are column-major; Texture2D.Load path is not.
	const float* m = reinterpret_cast<const float*>(pWorld);
	data.matWorldRow0 = XMFLOAT4(m[0], m[1], m[2], m[3]);
	data.matWorldRow1 = XMFLOAT4(m[4], m[5], m[6], m[7]);
	data.matWorldRow2 = XMFLOAT4(m[8], m[9], m[10], m[11]);
	data.matWorldRow3 = XMFLOAT4(m[12], m[13], m[14], m[15]);

	int idx = static_cast<int>(s_batchState.uInstanceCount);
	s_batchState.instanceData.push_back(data);
	s_batchState.uInstanceCount++;
	return idx;
}

bool CVTFInstanceManager::CommitAndBind(UINT vsSlot)
{
	if (!m_bInitialized || s_batchState.uInstanceCount == 0)
		return false;

	// Pick the smallest pool texture that fits; fall back to the full-size one.
	ID3D11Texture2D* pTex = m_pTexture;
	ID3D11ShaderResourceView* pSRV = m_pSRV;
	if (m_bPoolReady)
	{
		for (int c = 0; c < kVtfPoolClasses; ++c)
		{
			if (s_batchState.uInstanceCount <= s_auVtfPoolCap[c])
			{
				const UINT k = m_auPoolNext[c];
				m_auPoolNext[c] = (k + 1) % kVtfPoolRing;
				pTex = m_apPoolTex[c][k];
				pSRV = m_apPoolSRV[c][k];
				break;
			}
		}
	}

	D3D11_MAPPED_SUBRESOURCE mapped;
	HRESULT hr = GetActiveContext()->Map(pTex, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
	if (FAILED(hr))
	{
		TraceError("CVTFInstanceManager::CommitAndBind - Map failed (hr=0x%08X)", hr);
		return false;
	}

	const size_t bytes = static_cast<size_t>(s_batchState.uInstanceCount) * sizeof(SVTFInstanceData);
	if (mapped.RowPitch >= bytes)
	{
		memcpy(mapped.pData, s_batchState.instanceData.data(), bytes);
	}
	else
	{
		XMFLOAT4* pTexels = reinterpret_cast<XMFLOAT4*>(mapped.pData);
		for (UINT i = 0; i < s_batchState.uInstanceCount; ++i)
		{
			const SVTFInstanceData& inst = s_batchState.instanceData[i];
			UINT baseTexel = i * VTF_TEXELS_PER_INSTANCE;
			pTexels[baseTexel + 0] = inst.matWorldRow0;
			pTexels[baseTexel + 1] = inst.matWorldRow1;
			pTexels[baseTexel + 2] = inst.matWorldRow2;
			pTexels[baseTexel + 3] = inst.matWorldRow3;
		}
	}

	GetActiveContext()->Unmap(pTex, 0);
	GetActiveContext()->VSSetShaderResources(vsSlot, 1, &pSRV);

	return true;
}

void CVTFInstanceManager::DrawIndexedInstanced(D3D11_PRIMITIVE_TOPOLOGY topology,
	UINT indexCountPerInstance, UINT startIndexLocation, INT baseVertexLocation)
{
	GFXPERF_SUBMIT_SCOPE(); // v118 submit-time overlay (perf_bench)
	if (!m_bInitialized || s_batchState.uInstanceCount == 0)
		return;

	SHADERMANAGER.SetPrimitiveTopologyIfChanged(topology);
	GetActiveContext()->DrawIndexedInstanced(indexCountPerInstance, s_batchState.uInstanceCount,
		startIndexLocation, baseVertexLocation, 0);
}

void CVTFInstanceManager::DrawInstanced(D3D11_PRIMITIVE_TOPOLOGY topology,
	UINT vertexCountPerInstance, UINT startVertexLocation)
{
	GFXPERF_SUBMIT_SCOPE(); // v118 submit-time overlay (perf_bench)
	if (!m_bInitialized || s_batchState.uInstanceCount == 0)
		return;

	SHADERMANAGER.SetPrimitiveTopologyIfChanged(topology);
	GetActiveContext()->DrawInstanced(vertexCountPerInstance, s_batchState.uInstanceCount,
		startVertexLocation, 0);
}

void CVTFInstanceManager::Unbind(UINT vsSlot)
{
	if (GetActiveContext())
	{
		ID3D11ShaderResourceView* pNull = nullptr;
		GetActiveContext()->VSSetShaderResources(vsSlot, 1, &pNull);
	}
}

// 
// Deferred Rigid Mesh Batching
// 

void CVTFInstanceManager::ClearDeferredRigidBatches()
{
	// Keep map buckets — clear() every frame reallocates vectors for 2k+ metins (WS climb / hitch).
	for (auto& kv : m_deferredRigidBatches)
		kv.second.clear();
	m_drawnRigidVIDs.clear();
	m_frameStats = {};
}

size_t CVTFInstanceManager::GetDeferredRigidCount() const
{
	size_t n = 0;
	for (const auto& kv : m_deferredRigidBatches)
		n += kv.second.size();
	return n;
}

size_t CVTFInstanceManager::GetDeferredShadowCount() const
{
	size_t n = 0;
	for (const auto& kv : m_deferredShadowBatches)
		n += kv.second.size();
	return n;
}

void CVTFInstanceManager::InvalidateModelInstance(const CGrannyModelInstance* pModelInst)
{
	if (!pModelInst)
		return;

	// Both maps hold raw instance pointers, so a dying instance has to erase itself from them.
	// Erase-remove per bucket, then drop buckets that are left empty so the maps cannot grow
	// unbounded across screen changes.
	auto purge = [pModelInst](auto& batches)
	{
		for (auto it = batches.begin(); it != batches.end(); )
		{
			auto& vec = it->second;
			vec.erase(std::remove_if(vec.begin(), vec.end(),
			                         [pModelInst](const SDeferredRigidInstance& e)
			                         { return e.pModelInst == pModelInst; }),
			          vec.end());
			it = vec.empty() ? batches.erase(it) : std::next(it);
		}
	};
	purge(m_deferredRigidBatches);
	purge(m_deferredShadowBatches);
	for (auto it = m_deferredDungeonBatches.begin(); it != m_deferredDungeonBatches.end(); )
	{
		auto& vec = it->second;
		vec.erase(std::remove(vec.begin(), vec.end(), pModelInst), vec.end());
		it = vec.empty() ? m_deferredDungeonBatches.erase(it) : std::next(it);
	}
}

bool CVTFInstanceManager::DeferRigidModelInstance(CGrannyModel* pModel, CGrannyModelInstance* pModelInst, DWORD dwVID)
{
	if (!m_bInitialized || !pModel || !pModelInst)
		return false;

	ID3D11ShaderResourceView* pFirstTex = nullptr;
	CGrannyMaterialPalette& rkMtrlPal = pModelInst->GetMaterialPaletteRef();
	if (rkMtrlPal.GetMaterialCount() > 0)
		pFirstTex = rkMtrlPal.GetMaterialRef(0).GetD3DTexture(0);

	SDeferredBatchKey key;
	key.pModel = pModel;
	key.pFirstTexture = pFirstTex;

	SDeferredRigidInstance inst;
	inst.pModelInst = pModelInst;
	inst.pPoseDonor = nullptr;
	inst.dwVID = dwVID;
	m_deferredRigidBatches[key].push_back(inst);
	return true;
}

bool CVTFInstanceManager::DeferRigidModelInstanceByModel(CGrannyModel* pModel, CGrannyModelInstance* pModelInst, DWORD dwVID)
{
	if (!m_bInitialized || !pModel || !pModelInst)
		return false;

	// Same GR2 path shares CGrannyModel* — coalesce all instances regardless of palette SRV identity.
	SDeferredBatchKey key;
	key.pModel = pModel;
	key.pFirstTexture = nullptr;

	SDeferredRigidInstance inst;
	inst.pModelInst = pModelInst;
	inst.pPoseDonor = nullptr;
	inst.dwVID = dwVID;
	m_deferredRigidBatches[key].push_back(inst);
	return true;
}

bool CVTFInstanceManager::DeferRigidModelInstanceByModelSharedPose(CGrannyModel* pModel,
	CGrannyModelInstance* pModelInst,
	CGrannyModelInstance* pPoseDonor,
	const Matrix& instActorWorld,
	const Matrix& donorActorWorld)
{
	if (!m_bInitialized || !pModel || !pModelInst || !pPoseDonor)
		return false;

	SDeferredBatchKey key;
	key.pModel = pModel;
	key.pFirstTexture = nullptr;

	SDeferredRigidInstance inst;
	inst.pModelInst = pModelInst;
	inst.pPoseDonor = pPoseDonor;
	inst.instActorWorld = instActorWorld;
	inst.donorActorWorld = donorActorWorld;
	m_deferredRigidBatches[key].push_back(inst);
	return true;
}

void CVTFInstanceManager::FlushDeferredRigidBatches()
{
	if (!m_bInitialized || m_deferredRigidBatches.empty())
		return;

	auto noteDrawn = [this](const SDeferredRigidInstance& inst)
	{
		if (inst.dwVID != 0)
			m_drawnRigidVIDs.insert(inst.dwVID);
	};

	auto tryBuildMatrix = [](SDeferredRigidInstance& defInst, int iMeshIdx, Matrix& outMat) -> bool
	{
		if (defInst.pPoseDonor)
		{
			const Matrix* pDonorMats = defInst.pPoseDonor->GetMeshMatricesPtr();
			if (!pDonorMats)
				return false;
			XMMATRIX invDonor = XMMatrixInverse(nullptr, defInst.donorActorWorld);
			XMMATRIX relative = XMMatrixMultiply(pDonorMats[iMeshIdx], invDonor);
			outMat = XMMatrixMultiply(relative, defInst.instActorWorld);
			return IsVtfWorldMatrixSane(outMat);
		}

		const Matrix* pMeshMatrices = defInst.pModelInst->GetMeshMatricesPtr();
		if (!pMeshMatrices)
			return false;
		outMat = pMeshMatrices[iMeshIdx];
		return IsVtfWorldMatrixSane(outMat);
	};

	// v85: "drawn" bookkeeping without per-frame hash-node allocations. Was a
	// std::unordered_set<CGrannyModelInstance*> built per group per frame
	// (one heap node per stone) + a fresh std::vector per chunk. Same pointer
	// semantics: collect, sort+unique, binary_search in the fallback pass.
	// Function-local (not static): stays correct even if a nested flush ever ran
	// from inside a draw. Two allocations per flush call instead of one per stone.
	std::vector<CGrannyModelInstance*> s_drawnModelInsts;
	std::vector<size_t> s_chunkOkIdx;
	s_drawnModelInsts.reserve(256);
	s_chunkOkIdx.reserve(256);

	auto drawRigidMtrlList = [&](CGrannyModel* pModel,
		std::vector<SDeferredRigidInstance>& instances,
		CGrannyMaterialPalette& rkMtrlPal,
		CGrannyMaterial::EType eMtrlType,
		std::vector<CGrannyModelInstance*>& drawnModelInsts)
	{
		const CGrannyModel::TMeshNode* pMeshNode = pModel->GetMeshNodeList(
			CGrannyMesh::TYPE_RIGID, eMtrlType);
		while (pMeshNode)
		{
			const CGrannyMesh* pMesh = pMeshNode->pMesh;
			const int iMeshIdx = pMeshNode->iMesh;
			const int vtxBasePos = pMesh->GetVertexBasePosition();

			for (size_t base = 0; base < instances.size(); base += VTF_MAX_INSTANCES)
			{
				const size_t chunkEnd = min(base + VTF_MAX_INSTANCES, instances.size());

				BeginBatch();
				std::vector<size_t>& chunkOkIdx = s_chunkOkIdx;
				chunkOkIdx.clear();

				for (size_t ii = base; ii < chunkEnd; ++ii)
				{
					SDeferredRigidInstance& defInst = instances[ii];
					Matrix worldMat;
					if (!tryBuildMatrix(defInst, iMeshIdx, worldMat))
						continue;
					if (AddInstance(&worldMat) < 0)
						continue;
					chunkOkIdx.push_back(ii);
				}

				if (GetInstanceCount() == 0 || !CommitAndBind())
				{
					Unbind();
					continue;
				}

				for (size_t ii : chunkOkIdx)
				{
					SDeferredRigidInstance& defInst = instances[ii];
					if (defInst.pModelInst)
						drawnModelInsts.push_back(defInst.pModelInst);
					noteDrawn(defInst);
				}

				const CGrannyMesh::TTriGroupNode* pTriGroupNode = pMesh->GetTriGroupNodeList(eMtrlType);
				while (pTriGroupNode)
				{
					CGrannyMaterial& rkMtrl = rkMtrlPal.GetMaterialRef(pTriGroupNode->mtrlIndex);
					ID3D11ShaderResourceView* pTex0 = rkMtrl.GetD3DTexture(0);

					struct STriSpan { int idxPos; int indexCount; };
					STriSpan spans[32];
					int spanCount = 0;
					spans[spanCount++] = { pTriGroupNode->idxPos, pTriGroupNode->triCount * 3 };

					const CGrannyMesh::TTriGroupNode* pWalk = pTriGroupNode->pNextTriGroupNode;
					while (pWalk && spanCount < 32)
					{
						CGrannyMaterial& rkNext = rkMtrlPal.GetMaterialRef(pWalk->mtrlIndex);
						if (rkNext.GetD3DTexture(0) != pTex0)
							break;
						spans[spanCount++] = { pWalk->idxPos, pWalk->triCount * 3 };
						pWalk = pWalk->pNextTriGroupNode;
					}

					std::sort(spans, spans + spanCount, [](const STriSpan& a, const STriSpan& b) {
						return a.idxPos < b.idxPos;
					});

					rkMtrl.ApplyRenderState();
					int run = 0;
					while (run < spanCount)
					{
						int minIdx = spans[run].idxPos;
						int maxIdxEnd = spans[run].idxPos + spans[run].indexCount;
						int next = run + 1;
						while (next < spanCount && spans[next].idxPos == maxIdxEnd)
						{
							maxIdxEnd += spans[next].indexCount;
							++next;
						}
						const int indexCount = maxIdxEnd - minIdx;
						if (indexCount > 0)
						{
							SHADERMANAGER.DrawIndexedInstanced(
								TOPOLOGY_TRIANGLELIST,
								indexCount,
								GetInstanceCount(),
								minIdx,
								vtxBasePos,
								0);
							m_frameStats.vtfDraws++;
						}
						run = next;
					}
					rkMtrl.RestorePipelineState();
					pTriGroupNode = pWalk;
				}

				Unbind();
			}

			pMeshNode = pMeshNode->pNextMeshNode;
		}
	};

	for (auto& groupPair : m_deferredRigidBatches)
	{
		const UINT groupSize = (UINT)groupPair.second.size();
		m_frameStats.deferredInstances += groupSize;
		if (groupSize > m_frameStats.maxGroupSize)
			m_frameStats.maxGroupSize = groupSize;
	}

	// Front-to-back instance order: thousands of stones/props overlapping on screen
	// were drawn in collect order, so every covered pixel ran the full PS (GPU
	// "Main Characters" 15 ms at 2000 metins). Nearest-first lets early-Z reject
	// hidden fragments. The blend pass below reuses the reversed order (far→near).
	XMFLOAT3 eye(0.0f, 0.0f, 0.0f);
	bool bHaveEye = false;
	if (CCamera* pCam = CCameraManager::Instance().GetCurrentCamera())
	{
		const Vector3& e = pCam->GetEye();
		eye = XMFLOAT3(e.x, e.y, e.z);
		bHaveEye = true;
	}
	static std::vector<std::pair<float, size_t>> s_order;
	static std::vector<SDeferredRigidInstance> s_sorted;
	auto sortInstances = [&](std::vector<SDeferredRigidInstance>& v, bool bNearFirst)
	{
		if (!bHaveEye || v.size() < 2)
			return;
		s_order.clear();
		s_order.reserve(v.size());
		for (size_t i = 0; i < v.size(); ++i)
		{
			float d = 0.0f;
			const SDeferredRigidInstance& r = v[i];
			const Matrix* pM = r.pPoseDonor ? nullptr : (r.pModelInst ? r.pModelInst->GetMeshMatricesPtr() : nullptr);
			float x, y, z;
			if (pM) { x = pM[0]._41; y = pM[0]._42; z = pM[0]._43; }
			else { x = r.instActorWorld._41; y = r.instActorWorld._42; z = r.instActorWorld._43; }
			const float dx = x - eye.x, dy = y - eye.y, dz = z - eye.z;
			d = dx * dx + dy * dy + dz * dz;
			s_order.emplace_back(bNearFirst ? d : -d, i);
		}
		std::sort(s_order.begin(), s_order.end(),
			[](const std::pair<float, size_t>& a, const std::pair<float, size_t>& b) { return a.first < b.first; });
		s_sorted.clear();
		s_sorted.reserve(v.size());
		for (const auto& o : s_order)
			s_sorted.push_back(v[o.second]);
		v.swap(s_sorted);
	};

	// v78: groups (one per model) were drawn in unordered_map hash order, so a big
	// building next to the camera could be drawn after the props it hides. Draw the
	// group whose nearest instance is closest first -> early-Z rejects more pixels.
	// Cross-group order was arbitrary before, so this changes no defined ordering.
	static std::vector<std::pair<float, decltype(&*m_deferredRigidBatches.begin())>> s_groupOrder;
	s_groupOrder.clear();
	s_groupOrder.reserve(m_deferredRigidBatches.size());
	for (auto& gp : m_deferredRigidBatches)
	{
		float best = 3.0e38f;
		if (bHaveEye)
		{
			for (const SDeferredRigidInstance& r : gp.second)
			{
				const Matrix* pM = r.pPoseDonor ? nullptr : (r.pModelInst ? r.pModelInst->GetMeshMatricesPtr() : nullptr);
				float x, y, z;
				if (pM) { x = pM[0]._41; y = pM[0]._42; z = pM[0]._43; }
				else { x = r.instActorWorld._41; y = r.instActorWorld._42; z = r.instActorWorld._43; }
				const float dx = x - eye.x, dy = y - eye.y, dz = z - eye.z;
				const float d = dx * dx + dy * dy + dz * dz;
				if (d < best)
					best = d;
			}
		}
		s_groupOrder.emplace_back(best, &gp);
	}
	if (bHaveEye)
		std::stable_sort(s_groupOrder.begin(), s_groupOrder.end(),
			[](const decltype(s_groupOrder)::value_type& a, const decltype(s_groupOrder)::value_type& b) { return a.first < b.first; });

	for (auto& orderEntry : s_groupOrder)
	{
		auto& groupPair = *orderEntry.second;
		CGrannyModel* pModel = groupPair.first.pModel;
		std::vector<SDeferredRigidInstance>& instances = groupPair.second;
		if (instances.empty())
			continue;

		m_frameStats.groups++;

		ID3D11Buffer* pRigidVB = pModel->GetPNTD3DVertexBuffer();
		ID3D11Buffer* pIdxBuf = pModel->GetD3DIndexBuffer();
		const CGrannyModel::TMeshNode* pDiffuseHead = pModel->GetMeshNodeList(
			CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
		const CGrannyModel::TMeshNode* pBlendHead = pModel->GetMeshNodeList(
			CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);

		if (!pRigidVB || !pIdxBuf || (!pDiffuseHead && !pBlendHead))
		{
			m_frameStats.fallbackInstances += (UINT)instances.size();
			for (auto& inst : instances)
			{
				inst.pModelInst->RenderWithOneTexture();
				noteDrawn(inst);
			}
			continue;
		}

		m_frameStats.vtfBatchedInstances += (UINT)instances.size();

		CGrannyMaterialPalette& rkMtrlPal = instances[0].pModelInst->GetMaterialPaletteRef();
		std::vector<CGrannyModelInstance*>& drawnModelInsts = s_drawnModelInsts;
		drawnModelInsts.clear();

		SHADERMANAGER.BeginMeshVTF();
		SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
		SHADERMANAGER.SetAlphaTest(false, 0.0f);
		SHADERMANAGER.SetTwoTextureBlend(false);
		SHADERMANAGER.CommitChanges();
		SHADERMANAGER.SetVertexBuffer(0, pRigidVB, sizeof(TPNTVertex));
		SHADERMANAGER.SetIndexBuffer(pIdxBuf, pModel->GetIndexFormat(), 0);

		if (pDiffuseHead)
		{
			sortInstances(instances, true);
			drawRigidMtrlList(pModel, instances, rkMtrlPal, CGrannyMaterial::TYPE_DIFFUSE_PNT, drawnModelInsts);
		}
		if (pBlendHead)
		{
			sortInstances(instances, false);
			drawRigidMtrlList(pModel, instances, rkMtrlPal, CGrannyMaterial::TYPE_BLEND_PNT, drawnModelInsts);
		}

		SHADERMANAGER.End();

		std::sort(drawnModelInsts.begin(), drawnModelInsts.end());
		drawnModelInsts.erase(std::unique(drawnModelInsts.begin(), drawnModelInsts.end()), drawnModelInsts.end());

		// Matrix gate miss → solo draw (keeps stones/props visible; clears WasInstanced hole).
		for (auto& inst : instances)
		{
			if (!inst.pModelInst || std::binary_search(drawnModelInsts.begin(), drawnModelInsts.end(), inst.pModelInst))
				continue;
			inst.pModelInst->RenderWithOneTexture();
			noteDrawn(inst);
			++m_frameStats.fallbackInstances;
		}
	}

	for (auto& kv : m_deferredRigidBatches)
		kv.second.clear();
}

static bool DungeonInstanceTexHash(CGrannyModelInstance* pModelInst, unsigned long long* pHash)
{
	if (!pModelInst || !pHash)
		return false;
	CGrannyModel* pModel = pModelInst->GetModel();
	if (!pModel || !pModel->GetPNTD3DVertexBuffer() || !pModel->GetD3DIndexBuffer())
		return false;
	if (!pModelInst->GetMeshMatricesPtr())
		return false;
	const CGrannyModel::TMeshNode* pNode = pModel->GetMeshNodeList(
		CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);
	if (!pNode)
		return false;

	unsigned long long h = 1469598103934665603ull;
	bool any = false;
	CGrannyMaterialPalette& pal = pModelInst->GetMaterialPaletteRef();
	for (; pNode; pNode = pNode->pNextMeshNode)
	{
		const CGrannyMesh::TTriGroupNode* pTri = pNode->pMesh->GetTriGroupNodeList(CGrannyMaterial::TYPE_BLEND_PNT);
		while (pTri)
		{
			CGrannyMaterial& rkMtrl = pal.GetMaterialRef(pTri->mtrlIndex);
			h ^= (unsigned long long)(uintptr_t)rkMtrl.GetD3DTexture(0);
			h *= 1099511628211ull;
			h ^= (unsigned long long)(uintptr_t)rkMtrl.GetD3DTexture(1);
			h *= 1099511628211ull;
			any = true;
			pTri = pTri->pNextTriGroupNode;
		}
	}
	if (!any)
		return false;
	*pHash = h;
	return true;
}

bool CVTFInstanceManager::CanDeferDungeonInstance(CGrannyModelInstance* pModelInst) const
{
	unsigned long long hash = 0;
	return m_bInitialized && DungeonInstanceTexHash(pModelInst, &hash);
}

void CVTFInstanceManager::DeferDungeonInstance(CGrannyModelInstance* pModelInst)
{
	unsigned long long hash = 0;
	if (!DungeonInstanceTexHash(pModelInst, &hash))
		return;
	SDungeonBatchKey key;
	key.pModel = pModelInst->GetModel();
	key.texHash = hash;
	m_deferredDungeonBatches[key].push_back(pModelInst);
}

void CVTFInstanceManager::FlushDeferredDungeonBatches()
{
	if (!m_bInitialized)
		return;

	bool bAny = false;
	for (const auto& kv : m_deferredDungeonBatches)
	{
		if (!kv.second.empty())
		{
			bAny = true;
			break;
		}
	}
	if (!bAny)
		return;

	SHADERMANAGER.BeginMesh2TexVTF();
	SHADERMANAGER.SetLightmapModulate(true);
	SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
	SHADERMANAGER.SetAlphaTest(false, 0.0f);
	SHADERMANAGER.SetTwoTextureBlend(false);
	SHADERMANAGER.CommitChanges();

	for (auto& groupPair : m_deferredDungeonBatches)
	{
		std::vector<CGrannyModelInstance*>& instances = groupPair.second;
		if (instances.empty())
			continue;

		CGrannyModel* pModel = groupPair.first.pModel;
		ID3D11Buffer* pVB = pModel->GetPNTD3DVertexBuffer();
		ID3D11Buffer* pIB = pModel->GetD3DIndexBuffer();
		const CGrannyModel::TMeshNode* pHead = pModel->GetMeshNodeList(
			CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);
		if (!pVB || !pIB || !pHead)
			continue;

		const UINT groupSize = (UINT)instances.size();
		m_frameStats.deferredInstances += groupSize;
		m_frameStats.vtfBatchedInstances += groupSize;
		m_frameStats.groups++;
		if (groupSize > m_frameStats.maxGroupSize)
			m_frameStats.maxGroupSize = groupSize;

		SHADERMANAGER.SetVertexBuffer(0, pVB, sizeof(TPNT2Vertex));
		SHADERMANAGER.SetIndexBuffer(pIB, pModel->GetIndexFormat(), 0);

		CGrannyMaterialPalette& rkMtrlPal = instances[0]->GetMaterialPaletteRef();
		const CGrannyModel::TMeshNode* pMeshNode = pHead;
		while (pMeshNode)
		{
			const CGrannyMesh* pMesh = pMeshNode->pMesh;
			const int iMeshIdx = pMeshNode->iMesh;
			const int vtxBasePos = pMesh->GetVertexBasePosition();

			for (size_t base = 0; base < instances.size(); base += VTF_MAX_INSTANCES)
			{
				const size_t chunkEnd = min(base + VTF_MAX_INSTANCES, instances.size());
				BeginBatch();
				for (size_t ii = base; ii < chunkEnd; ++ii)
				{
					const Matrix* pMeshMatrices = instances[ii]->GetMeshMatricesPtr();
					if (pMeshMatrices)
						AddInstance(&pMeshMatrices[iMeshIdx]);
				}
				if (GetInstanceCount() == 0 || !CommitAndBind())
				{
					Unbind();
					continue;
				}

				const CGrannyMesh::TTriGroupNode* pTri = pMesh->GetTriGroupNodeList(CGrannyMaterial::TYPE_BLEND_PNT);
				while (pTri)
				{
					CGrannyMaterial& rkMtrl = rkMtrlPal.GetMaterialRef(pTri->mtrlIndex);
					ID3D11ShaderResourceView* pTex0 = rkMtrl.GetD3DTexture(0);
					ID3D11ShaderResourceView* pTex1 = rkMtrl.GetD3DTexture(1);

					int indexCount = pTri->triCount * 3;
					int idxPos = pTri->idxPos;
					const CGrannyMesh::TTriGroupNode* pWalk = pTri->pNextTriGroupNode;
					while (pWalk)
					{
						CGrannyMaterial& rkNext = rkMtrlPal.GetMaterialRef(pWalk->mtrlIndex);
						if (rkNext.GetD3DTexture(0) != pTex0 || rkNext.GetD3DTexture(1) != pTex1)
							break;
						if (pWalk->idxPos != idxPos + indexCount)
							break;
						indexCount += pWalk->triCount * 3;
						pWalk = pWalk->pNextTriGroupNode;
					}

					rkMtrl.BindBuildingMaps();
					SHADERMANAGER.SetShaderResource(0, pTex0);
					SHADERMANAGER.SetShaderResource(1, pTex1);
					if (indexCount > 0)
					{
						SHADERMANAGER.DrawIndexedInstanced(
							TOPOLOGY_TRIANGLELIST,
							indexCount,
							GetInstanceCount(),
							idxPos,
							vtxBasePos,
							0);
						m_frameStats.vtfDraws++;
					}
					pTri = pWalk;
				}
				Unbind();
			}
			pMeshNode = pMeshNode->pNextMeshNode;
		}
	}

	SHADERMANAGER.SetLightmapModulate(false);
	SHADERMANAGER.End();

	for (auto& kv : m_deferredDungeonBatches)
		kv.second.clear();
}

// 
// Shadow-pass Deferred Rigid Mesh Batching
// 
void CVTFInstanceManager::ClearDeferredShadowBatches()
{
	for (auto& kv : m_deferredShadowBatches)
		kv.second.clear();
}

bool CVTFInstanceManager::DeferRigidModelInstanceForShadow(CGrannyModel* pModel, CGrannyModelInstance* pModelInst)
{
	if (!m_bInitialized || !pModel || !pModelInst)
		return false;
	SDeferredRigidInstance inst;
	inst.pModelInst = pModelInst;
	inst.pPoseDonor = nullptr;
	m_deferredShadowBatches[pModel].push_back(inst);
	return true;
}

void CVTFInstanceManager::FlushDeferredShadowBatches()
{
	if (!m_bInitialized || m_deferredShadowBatches.empty())
		return;

	SHADERMANAGER.PushState();
	SHADERMANAGER.BeginShadowVTF();
	SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
	SHADERMANAGER.SetAlphaTest(false, 0.0f);
	SHADERMANAGER.SetTwoTextureBlend(false);
	SHADERMANAGER.CommitChanges();

	for (auto& groupPair : m_deferredShadowBatches)
	{
		CGrannyModel* pModel = groupPair.first;
		std::vector<SDeferredRigidInstance>& instances = groupPair.second;
		if (instances.empty())
			continue;

		m_shadowFrameStats.groups++;

		ID3D11Buffer* pRigidVB = pModel->GetPNTD3DVertexBuffer();
		ID3D11Buffer* pIdxBuf = pModel->GetD3DIndexBuffer();
		if (!pRigidVB || !pIdxBuf)
			continue;

		m_shadowFrameStats.vtfBatchedInstances += (UINT)instances.size();

		SHADERMANAGER.SetVertexBuffer(0, pRigidVB, sizeof(TPNTVertex));
		SHADERMANAGER.SetIndexBuffer(pIdxBuf, pModel->GetIndexFormat(), 0);

		const int meshCount = pModel->GetMeshCount();

		const CGrannyModel::TMeshNode* pMeshNode = pModel->GetMeshNodeList(
			CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);

		while (pMeshNode)
		{
			const CGrannyMesh* pMesh = pMeshNode->pMesh;
			int iMeshIdx = pMeshNode->iMesh;
			int vtxBasePos = pMesh->GetVertexBasePosition();

			if (iMeshIdx < 0 || iMeshIdx >= meshCount)
			{
				pMeshNode = pMeshNode->pNextMeshNode;
				continue;
			}

			for (size_t base = 0; base < instances.size(); base += VTF_MAX_INSTANCES)
			{
				const size_t chunkEnd = min(base + VTF_MAX_INSTANCES, instances.size());

				BeginBatch();
				for (size_t ii = base; ii < chunkEnd; ++ii)
				{
					const Matrix* pMeshMatrices = instances[ii].pModelInst->GetMeshMatricesPtr();
					if (pMeshMatrices)
						AddInstance(&pMeshMatrices[iMeshIdx]);
				}
				if (GetInstanceCount() == 0 || !CommitAndBind())
				{
					Unbind();
					continue;
				}

				const CGrannyMesh::TTriGroupNode* pTriGroupNode = pMesh->GetTriGroupNodeList(
					CGrannyMaterial::TYPE_DIFFUSE_PNT);
				if (!pTriGroupNode)
				{
					Unbind();
					continue;
				}

				// Depth pass: one draw spanning all DIFFUSE_PNT tri-groups (no material binds).
				int minIdx = pTriGroupNode->idxPos;
				int maxIdxEnd = pTriGroupNode->idxPos + pTriGroupNode->triCount * 3;
				for (const CGrannyMesh::TTriGroupNode* p = pTriGroupNode->pNextTriGroupNode; p; p = p->pNextTriGroupNode)
				{
					const int end = p->idxPos + p->triCount * 3;
					if (p->idxPos < minIdx)
						minIdx = p->idxPos;
					if (end > maxIdxEnd)
						maxIdxEnd = end;
				}
				const int indexCount = maxIdxEnd - minIdx;
				if (indexCount > 0)
				{
					SHADERMANAGER.DrawIndexedInstanced(
						TOPOLOGY_TRIANGLELIST,
						indexCount,
						GetInstanceCount(),
						minIdx,
						vtxBasePos,
						0);
					m_shadowFrameStats.vtfDraws++;
				}

				Unbind();
			}

			pMeshNode = pMeshNode->pNextMeshNode;
		}
	}

	Unbind();
	SHADERMANAGER.End();
	SHADERMANAGER.PopState();
	for (auto& kv : m_deferredShadowBatches)
		kv.second.clear();
}
