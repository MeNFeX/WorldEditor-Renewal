#include "StdAfx.h"
#include "ShaderManager.h"
#include <unordered_map>
#include <algorithm>
#include <vector>
#if defined(ENABLE_PERF_MESH_DEFORM_OPT) && ENABLE_PERF_MESH_DEFORM_OPT
#include "../PerformanceLib/PerfMeshDeformPolicy.h"
#endif

/*
 * ShaderManagerMeshDeform.cpp
 * CShaderManager method implementations for the batched MeshDeform CS dispatch.
 *
 * Invisible-body mitigation: UnbindIA() before CopySubresourceRegion so the
 * mega UAV output buffer is never simultaneously bound as an IA vertex buffer.
 * Each entity writes into its own pPrivateOutputBuf. On mega-buffer OOM, solo
 * DispatchMeshDeformCS per entity (private UAV) so PART_MAIN never stays blank.
 */

#ifdef ENABLE_MESH_DEFORM_CS

void CShaderManager::NoteMeshDeformSkippedCleanPalette()
{
	++m_meshDeformCSStats.skippedCleanPalette;
}

#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED

#ifndef MESH_DEFORM_BATCH_BONES
#define MESH_DEFORM_BATCH_BONES 256
#endif
namespace
{
	// Per-entity bone slot in the batch palette: boneCount rounded up to 32
	// (identity-padded), capped at MESH_DEFORM_BATCH_BONES.
	inline UINT BatchBoneSlot(UINT boneCount)
	{
		UINT s = (boneCount + 31u) & ~31u;
		if (s == 0)
			s = 32u;
		if (s > (UINT)MESH_DEFORM_BATCH_BONES)
			s = (UINT)MESH_DEFORM_BATCH_BONES;
		return s;
	}

	// ------------------------------------------------------------------
	// Mega input buffer: every distinct deform input mesh (48 B/vertex, IMMUTABLE
	// structured buffer owned by CGrannyModelInstance / shared-input map) is copied
	// ONCE, on first use, into one big structured buffer. This lets a whole chunk of
	// entities with DIFFERENT meshes run in ONE Dispatch (multi-mesh mode of
	// mesh_deform_batched_cs.hlsl) instead of one serialized Dispatch per mesh.
	// Keys are SRVs held with AddRef, so a freed model can never alias a new one.
	// On overflow the whole cache is reset (dead meshes released) and live meshes
	// are re-copied lazily. Immediate-context ordering keeps earlier dispatches
	// reading the data they were recorded with.
	// ------------------------------------------------------------------
	constexpr UINT kMegaInStride = 48u;               // sizeof(MeshDeformInVert)
	constexpr UINT kMegaInMinVerts = 128u * 1024u;    // 6 MB
	constexpr UINT kMegaInMaxVerts = 1024u * 1024u;   // 48 MB hard cap

	struct SMegaInEntry
	{
		UINT base;
		UINT count;
	};

	struct SMegaInput
	{
		ID3D11Buffer* pBuf = nullptr;
		ID3D11ShaderResourceView* pSRV = nullptr;
		UINT capVerts = 0;
		UINT usedVerts = 0;
		UINT resetGen = 0;
		bool disabled = false;
		std::unordered_map<ID3D11ShaderResourceView*, SMegaInEntry> entries;
	};
	SMegaInput s_megaIn;

#if defined(ATH64_MESH_DEFORM_OUT_RING) && ATH64_MESH_DEFORM_OUT_RING
	// v103 (NETESTAT LA RUNTIME): every chunk of a frame used to Dispatch into the
	// SAME batch output buffer, then CopySubresourceRegion each entity out of it.
	// Chunk k+1's Dispatch therefore had to wait on the GPU until all of chunk k's
	// copies had read the buffer (write-after-read) -> one GPU drain per chunk.
	// Consumers only ever read the private per-entity buffers (markSuccess), so the
	// batch output is scratch: rotate chunks over a small ring of scratch buffers.
	// Same Dispatch, same copies, same bytes in every private buffer.
	constexpr UINT kDefOutRing = 3u;
	struct SDefOutSlot
	{
		ID3D11Buffer* pBuffer = nullptr;
		ID3D11UnorderedAccessView* pUAV = nullptr;
		UINT bytes = 0;
	};
	SDefOutSlot s_defOut[kDefOutRing];
	UINT s_defOutNext = 0;

	void DefOutReleaseAll()
	{
		for (UINT i = 0; i < kDefOutRing; ++i)
		{
			if (s_defOut[i].pUAV) { s_defOut[i].pUAV->Release(); s_defOut[i].pUAV = nullptr; }
			if (s_defOut[i].pBuffer) { s_defOut[i].pBuffer->Release(); s_defOut[i].pBuffer = nullptr; }
			s_defOut[i].bytes = 0;
		}
		s_defOutNext = 0;
	}
#endif

	void MegaInReleaseEntries()
	{
		for (auto& kv : s_megaIn.entries)
			if (kv.first)
				kv.first->Release();
		s_megaIn.entries.clear();
		s_megaIn.usedVerts = 0;
		++s_megaIn.resetGen;
	}

	bool MegaInCreate(ID3D11Device* pDev, UINT capVerts, ID3D11Buffer*& outBuf, ID3D11ShaderResourceView*& outSRV)
	{
		outBuf = nullptr;
		outSRV = nullptr;
		D3D11_BUFFER_DESC desc = {};
		desc.ByteWidth = capVerts * kMegaInStride;
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
		desc.StructureByteStride = kMegaInStride;
		if (FAILED(pDev->CreateBuffer(&desc, nullptr, &outBuf)) || !outBuf)
		{
			outBuf = nullptr;
			return false;
		}
		D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
		srvDesc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
		srvDesc.Format = DXGI_FORMAT_UNKNOWN;
		srvDesc.Buffer.FirstElement = 0;
		srvDesc.Buffer.NumElements = capVerts;
		if (FAILED(pDev->CreateShaderResourceView(outBuf, &srvDesc, &outSRV)) || !outSRV)
		{
			outBuf->Release();
			outBuf = nullptr;
			outSRV = nullptr;
			return false;
		}
		return true;
	}

	// Returns the first vertex of pSRV's mesh inside the mega input buffer.
	bool MegaInResolve(ID3D11Device* pDev, ID3D11DeviceContext* pCtx,
		ID3D11ShaderResourceView* pSrcSRV, UINT vertexCount, UINT& outBase)
	{
		if (s_megaIn.disabled || !pDev || !pCtx || !pSrcSRV || vertexCount == 0 || vertexCount > kMegaInMaxVerts)
			return false;

		auto it = s_megaIn.entries.find(pSrcSRV);
		if (it != s_megaIn.entries.end())
		{
			if (it->second.count != vertexCount)
				return false;
			outBase = it->second.base;
			return true;
		}

		// Validate the source: whole-buffer structured view, 48-byte stride.
		D3D11_SHADER_RESOURCE_VIEW_DESC sd = {};
		pSrcSRV->GetDesc(&sd);
		if (sd.ViewDimension != D3D11_SRV_DIMENSION_BUFFER || sd.Buffer.FirstElement != 0
			|| sd.Buffer.NumElements < vertexCount)
			return false;
		ID3D11Resource* pRes = nullptr;
		pSrcSRV->GetResource(&pRes);
		if (!pRes)
			return false;
		D3D11_RESOURCE_DIMENSION dim = D3D11_RESOURCE_DIMENSION_UNKNOWN;
		pRes->GetType(&dim);
		if (dim != D3D11_RESOURCE_DIMENSION_BUFFER)
		{
			pRes->Release();
			return false;
		}
		ID3D11Buffer* pSrcBuf = static_cast<ID3D11Buffer*>(pRes);
		D3D11_BUFFER_DESC bd = {};
		pSrcBuf->GetDesc(&bd);
		if (bd.StructureByteStride != kMegaInStride || bd.ByteWidth < vertexCount * kMegaInStride)
		{
			pRes->Release();
			return false;
		}

		// Capacity: grow (GPU copy of the used range) or reset when the cap is hit.
		if (s_megaIn.usedVerts + vertexCount > s_megaIn.capVerts)
		{
			UINT want = s_megaIn.capVerts ? s_megaIn.capVerts * 2u : kMegaInMinVerts;
			while (want < s_megaIn.usedVerts + vertexCount && want < kMegaInMaxVerts)
				want *= 2u;
			if (want > kMegaInMaxVerts)
				want = kMegaInMaxVerts;

			if (s_megaIn.usedVerts + vertexCount > want)
			{
				// Full at the hard cap: drop everything (releases dead meshes), re-add lazily.
				MegaInReleaseEntries();
			}
			if (want > s_megaIn.capVerts)
			{
				ID3D11Buffer* pNewBuf = nullptr;
				ID3D11ShaderResourceView* pNewSRV = nullptr;
				if (!MegaInCreate(pDev, want, pNewBuf, pNewSRV))
				{
					TraceError("MeshDeform mega input: create %u verts failed — multi-mesh dispatch off", want);
					s_megaIn.disabled = true;
					pRes->Release();
					return false;
				}
				if (s_megaIn.pBuf && s_megaIn.usedVerts > 0)
				{
					D3D11_BOX box = { 0, 0, 0, s_megaIn.usedVerts * kMegaInStride, 1, 1 };
					pCtx->CopySubresourceRegion(pNewBuf, 0, 0, 0, 0, s_megaIn.pBuf, 0, &box);
				}
				if (s_megaIn.pSRV) s_megaIn.pSRV->Release();
				if (s_megaIn.pBuf) s_megaIn.pBuf->Release();
				s_megaIn.pBuf = pNewBuf;
				s_megaIn.pSRV = pNewSRV;
				s_megaIn.capVerts = want;
			}
			if (s_megaIn.usedVerts + vertexCount > s_megaIn.capVerts)
			{
				pRes->Release();
				return false;
			}
		}

		D3D11_BOX src = { 0, 0, 0, vertexCount * kMegaInStride, 1, 1 };
		pCtx->CopySubresourceRegion(s_megaIn.pBuf, 0, s_megaIn.usedVerts * kMegaInStride, 0, 0, pSrcBuf, 0, &src);
		pRes->Release();

		pSrcSRV->AddRef();
		SMegaInEntry e;
		e.base = s_megaIn.usedVerts;
		e.count = vertexCount;
		s_megaIn.entries.emplace(pSrcSRV, e);
		s_megaIn.usedVerts += vertexCount;
		outBase = e.base;
		return true;
	}
}

#if defined(ATH64_MESH_DEFORM_DIRECT_BONES) && ATH64_MESH_DEFORM_DIRECT_BONES
namespace
{
	// v113: frame-wide bone palette buffer, written DIRECTLY at enqueue time.
	// Before: palette -> CPU staging vector (copy 1) -> per-chunk mapped bone
	// buffer (copy 2). Now: palette -> mapped frame buffer (one copy). Same bytes
	// (palette, then identity padding up to BatchBoneSlot), same per-entity slot
	// layout; each entity's boneOffset points at its slot in this buffer.
	// Invariant per frame: either ALL queued entities are "direct" (flagged
	// boneStagingOffset) or NONE are (any failure converts them back to staging).
	constexpr UINT kMdbDirectFlag = 0x80000000u;
	constexpr UINT kMdbMinCap = 16384u; // matrices (1 MB)

	struct SMdbDirectBones
	{
		ID3D11Buffer* pBuf = nullptr;
		ID3D11ShaderResourceView* pSRV = nullptr;
		UINT cap = 0;
		ID3D11DeviceContext* pCtxMapped = nullptr;
		XMMATRIX* p = nullptr;
		UINT used = 0;
		UINT lastUsed = 0;
		bool disabledThisFrame = false;
		// (slot offset, source palette) - only for the rare solo fallback path.
		std::vector<std::pair<UINT, const XMMATRIX*> > src;
	};
	SMdbDirectBones s_mdb;

	bool MdbCreate(ID3D11Device* pDev, UINT cap, ID3D11Buffer** ppBuf, ID3D11ShaderResourceView** ppSRV)
	{
		*ppBuf = nullptr;
		*ppSRV = nullptr;
		if (!pDev || cap == 0)
			return false;
		D3D11_BUFFER_DESC d = {};
		d.ByteWidth = cap * (UINT)sizeof(XMMATRIX);
		d.Usage = D3D11_USAGE_DYNAMIC;
		d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		d.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
		d.StructureByteStride = (UINT)sizeof(XMMATRIX);
		if (FAILED(pDev->CreateBuffer(&d, nullptr, ppBuf)) || !*ppBuf)
			return false;
		D3D11_SHADER_RESOURCE_VIEW_DESC v = {};
		v.Format = DXGI_FORMAT_UNKNOWN;
		v.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
		v.Buffer.FirstElement = 0;
		v.Buffer.NumElements = cap;
		if (FAILED(pDev->CreateShaderResourceView(*ppBuf, &v, ppSRV)) || !*ppSRV)
		{
			(*ppBuf)->Release();
			*ppBuf = nullptr;
			return false;
		}
		return true;
	}

	void MdbUnmap()
	{
		if (s_mdb.pCtxMapped && s_mdb.pBuf)
			s_mdb.pCtxMapped->Unmap(s_mdb.pBuf, 0);
		s_mdb.pCtxMapped = nullptr;
		s_mdb.p = nullptr;
	}

	void MdbRelease()
	{
		MdbUnmap();
		if (s_mdb.pSRV) { s_mdb.pSRV->Release(); s_mdb.pSRV = nullptr; }
		if (s_mdb.pBuf) { s_mdb.pBuf->Release(); s_mdb.pBuf = nullptr; }
		s_mdb.cap = 0;
		s_mdb.used = 0;
		s_mdb.src.clear();
	}

	// Map a fresh (discarded) frame buffer with room for at least `need` matrices.
	bool MdbBeginMapped(ID3D11Device* pDev, ID3D11DeviceContext* pCtx, UINT need)
	{
		if (!pDev || !pCtx)
			return false;
		UINT want = s_mdb.lastUsed + s_mdb.lastUsed / 4u + need;
		if (want < kMdbMinCap)
			want = kMdbMinCap;
		if (s_mdb.cap < want)
		{
			MdbRelease();
			if (!MdbCreate(pDev, want, &s_mdb.pBuf, &s_mdb.pSRV))
				return false;
			s_mdb.cap = want;
		}
		D3D11_MAPPED_SUBRESOURCE m = {};
		if (FAILED(pCtx->Map(s_mdb.pBuf, 0, D3D11_MAP_WRITE_DISCARD, 0, &m)) || !m.pData)
			return false;
		s_mdb.pCtxMapped = pCtx;
		s_mdb.p = reinterpret_cast<XMMATRIX*>(m.pData);
		s_mdb.used = 0;
		s_mdb.src.clear();
		return true;
	}

	// Grow while mapped: copy what was already written into a bigger mapped buffer.
	bool MdbGrowMapped(ID3D11Device* pDev, ID3D11DeviceContext* pCtx, UINT need)
	{
		UINT newCap = s_mdb.cap * 2u;
		if (newCap < s_mdb.used + need + 4096u)
			newCap = s_mdb.used + need + 4096u;
		ID3D11Buffer* pNewBuf = nullptr;
		ID3D11ShaderResourceView* pNewSRV = nullptr;
		if (!MdbCreate(pDev, newCap, &pNewBuf, &pNewSRV))
			return false;
		D3D11_MAPPED_SUBRESOURCE m = {};
		if (FAILED(pCtx->Map(pNewBuf, 0, D3D11_MAP_WRITE_DISCARD, 0, &m)) || !m.pData)
		{
			pNewSRV->Release();
			pNewBuf->Release();
			return false;
		}
		XMMATRIX* pNew = reinterpret_cast<XMMATRIX*>(m.pData);
		if (s_mdb.used)
			memcpy(pNew, s_mdb.p, sizeof(XMMATRIX) * (size_t)s_mdb.used);
		const UINT used = s_mdb.used;
		std::vector<std::pair<UINT, const XMMATRIX*> > src;
		src.swap(s_mdb.src);
		MdbRelease();
		s_mdb.pBuf = pNewBuf;
		s_mdb.pSRV = pNewSRV;
		s_mdb.cap = newCap;
		s_mdb.pCtxMapped = pCtx;
		s_mdb.p = pNew;
		s_mdb.used = used;
		s_mdb.src.swap(src);
		return true;
	}

	const XMMATRIX* MdbSourceFor(UINT offset)
	{
		std::vector<std::pair<UINT, const XMMATRIX*> >::const_iterator it = std::lower_bound(
			s_mdb.src.begin(), s_mdb.src.end(), std::make_pair(offset, (const XMMATRIX*)nullptr),
			[](const std::pair<UINT, const XMMATRIX*>& a, const std::pair<UINT, const XMMATRIX*>& b) { return a.first < b.first; });
		if (it != s_mdb.src.end() && it->first == offset)
			return it->second;
		return nullptr;
	}
}
#endif

#if defined(ATH64_MESH_DEFORM_ALIAS_OUT) && ATH64_MESH_DEFORM_ALIAS_OUT
namespace
{
	// v116: no per-entity CopySubresourceRegion after the batch Dispatch.
	// Each chunk k of a flush writes into its own persistent output buffer
	// s_aliasPool[k]; every entity's draw binding points at (pool[k], byteOffset)
	// directly (the render path already binds buffer + byte offset). The private
	// per-entity buffer is filled LAZILY, only for entities that are NOT deformed
	// again in the next flush (clean palette / culled / despawned): their region is
	// copied out BEFORE that flush's dispatches overwrite pool[k] (same context, so
	// the GPU executes copy-then-overwrite in order), and their binding is moved to
	// the private buffer. Entities deformed every frame are never copied.
	// Invariant: every instance whose binding points into the pool has an entry in
	// s_aliasPend (keyed by its binding field). Destroyed instances are removed via
	// MeshDeformAlias_Forget (called from __DestroyMeshDeformCSBuffers).
	struct SAliasSlot
	{
		ID3D11Buffer* pBuffer = nullptr;
		ID3D11UnorderedAccessView* pUAV = nullptr;
		UINT bytes = 0;
	};
	std::vector<SAliasSlot> s_aliasPool;
	UINT s_aliasChunk = 0;

	struct SAliasPend
	{
		UINT* pOff = nullptr;
		UINT* pGen = nullptr;
		bool* pValid = nullptr;
		ID3D11Buffer* pPool = nullptr;     // not owned (pool slot)
		ID3D11Buffer* pPrivate = nullptr;  // AddRef'd while pending
		UINT off = 0;
		UINT bytes = 0;
		UINT gen = 0;
		UINT mark = 0;
	};
	// Heap-allocated and never destroyed: model instances may be cleared during
	// static destruction at exit (after this TU's statics are gone).
	typedef std::unordered_map<ID3D11Buffer**, SAliasPend> TAliasPendMap;
	TAliasPendMap& AliasPendMap()
	{
		static TAliasPendMap* s_p = new TAliasPendMap();
		return *s_p;
	}
#define s_aliasPend (AliasPendMap())
	UINT s_aliasMark = 0;
	bool s_aliasFlushSinceBegin = false;

	void AliasPoolRelease()
	{
		for (SAliasSlot& sl : s_aliasPool)
		{
			if (sl.pUAV) sl.pUAV->Release();
			if (sl.pBuffer) sl.pBuffer->Release();
		}
		s_aliasPool.clear();
		s_aliasChunk = 0;
	}

	// Binding still exactly what the batch set? Solo dispatch / invalidate /
	// stale-clear null it; only a flush ever points a binding into the pool.
	// (The generation is NOT compared: a re-enqueue updates it before the flush.)
	inline bool AliasStillBound(ID3D11Buffer** ppOut, const SAliasPend& p)
	{
		return *ppOut == p.pPool && *p.pOff == p.off;
	}

	// Copy the entity's verts out of the pool into its private buffer and rebind.
	void AliasResolveCopy(ID3D11DeviceContext* pCtx, ID3D11Buffer** ppOut, SAliasPend& p, UINT curGen)
	{
		if (AliasStillBound(ppOut, p) && p.pPrivate && p.pPool && p.bytes > 0)
		{
			D3D11_BOX box = { p.off, 0, 0, p.off + p.bytes, 1, 1 };
			pCtx->CopySubresourceRegion(p.pPrivate, 0, 0, 0, 0, p.pPool, 0, &box);
			*ppOut = p.pPrivate;
			*p.pOff = 0;
			*p.pGen = curGen;
		}
		if (p.pPrivate)
		{
			p.pPrivate->Release();
			p.pPrivate = nullptr;
		}
	}

	// No copy possible (teardown / failed re-deform): drop the binding so the
	// render path re-deforms (ForceDispatchMeshDeformCS) instead of reading the pool.
	void AliasResolveInvalidate(ID3D11Buffer** ppOut, SAliasPend& p)
	{
		if (AliasStillBound(ppOut, p))
		{
			*ppOut = nullptr;
			*p.pOff = 0;
			*p.pGen = 0;
			if (p.pValid)
				*p.pValid = false;
		}
		if (p.pPrivate)
		{
			p.pPrivate->Release();
			p.pPrivate = nullptr;
		}
	}

	void AliasResolveAllCopy(ID3D11DeviceContext* pCtx, UINT curGen)
	{
		for (auto& kv : s_aliasPend)
			AliasResolveCopy(pCtx, kv.first, kv.second, curGen);
		s_aliasPend.clear();
	}
}

// Called from CGrannyModelInstance::__DestroyMeshDeformCSBuffers (extern there).
void MeshDeformAlias_Forget(ID3D11Buffer** ppOut)
{
	if (s_aliasPend.empty())
		return;
	auto it = s_aliasPend.find(ppOut);
	if (it == s_aliasPend.end())
		return;
	if (it->second.pPrivate)
		it->second.pPrivate->Release();
	s_aliasPend.erase(it);
}
#endif

// Called from CShaderManager resource teardown (declared extern there, no header change).
void MeshDeformMegaInput_Release()
{
	for (auto& kv : s_megaIn.entries)
		if (kv.first)
			kv.first->Release();
	s_megaIn.entries.clear();
	if (s_megaIn.pSRV) { s_megaIn.pSRV->Release(); s_megaIn.pSRV = nullptr; }
	if (s_megaIn.pBuf) { s_megaIn.pBuf->Release(); s_megaIn.pBuf = nullptr; }
	s_megaIn.capVerts = 0;
	s_megaIn.usedVerts = 0;
	s_megaIn.disabled = false;
	++s_megaIn.resetGen;
#if defined(ATH64_MESH_DEFORM_OUT_RING) && ATH64_MESH_DEFORM_OUT_RING
	DefOutReleaseAll();
#endif
#if defined(ATH64_MESH_DEFORM_DIRECT_BONES) && ATH64_MESH_DEFORM_DIRECT_BONES
	MdbRelease();
	s_mdb.lastUsed = 0;
#endif
#if defined(ATH64_MESH_DEFORM_ALIAS_OUT) && ATH64_MESH_DEFORM_ALIAS_OUT
	for (auto& kv : s_aliasPend)
		AliasResolveInvalidate(kv.first, kv.second);
	s_aliasPend.clear();
	AliasPoolRelease();
#endif
}

void CShaderManager::BeginMeshDeformBatchFrame()
{
#if defined(ATH64_MESH_DEFORM_ALIAS_OUT) && ATH64_MESH_DEFORM_ALIAS_OUT
	// A Begin with no Flush since the previous Begin (empty deform pass, despawn /
	// warp resets): move every pool binding to its private buffer now, so nothing
	// can outlive the pool contents.
	if (!s_aliasFlushSinceBegin && !s_aliasPend.empty() && m_pContext)
	{
		m_dx11Cache.UnbindIA();
		m_eCurrentShader = SHADER_NONE;
		AliasResolveAllCopy(m_pContext, m_uMeshDeformBatchFrameGen + 1u);
	}
	s_aliasFlushSinceBegin = false;
#endif
	++m_uMeshDeformBatchFrameGen;
	m_uMeshDeformBatchWriteIndex = m_uMeshDeformBatchFrameGen & 1u;
	m_meshDeformBatchQueue.clear();
	m_meshDeformBatchBoneStaging.clear();
#if defined(ATH64_MESH_DEFORM_DIRECT_BONES) && ATH64_MESH_DEFORM_DIRECT_BONES
	MdbUnmap();
	s_mdb.used = 0;
	s_mdb.src.clear();
	s_mdb.disabledThisFrame = false;
#endif
}

bool CShaderManager::EnqueueMeshDeformBatch(const MeshDeformBatchEnqueue& item)
{
	if (!m_bMeshDeformCSBatchedAvailable || !item.pInputSRV || !item.pBones || item.vertexCount == 0 || item.boneCount <= 0)
		return false;
	if (!item.pPrivateOutputBuf || !item.ppOutBuffer || !item.pOutByteOffset || !item.pOutGeneration || !item.pOutHasValid)
		return false;

#ifndef MESH_DEFORM_BATCH_BONES
#define MESH_DEFORM_BATCH_BONES 256
#endif
	const UINT bonesPerEntity = (UINT)MESH_DEFORM_BATCH_BONES;
#if defined(ENABLE_PERF_MESH_DEFORM_OPT) && ENABLE_PERF_MESH_DEFORM_OPT
	UINT boneCount = CPerfMeshDeformPolicy::EffectiveBoneCopyCount((UINT)item.boneCount, bonesPerEntity);
#else
	UINT boneCount = (UINT)item.boneCount;
	if (boneCount > bonesPerEntity)
		boneCount = bonesPerEntity;
#endif

	MeshDeformBatchItemInternal q{};
	q.pModelKey = item.pModelKey ? item.pModelKey : item.pInputSRV;
	q.pInputSRV = item.pInputSRV;
	q.vertexCount = item.vertexCount;
	q.boneCount = boneCount;
	q.boneStagingOffset = (UINT)m_meshDeformBatchBoneStaging.size();
	q.pPrivateOutputBuf = item.pPrivateOutputBuf;
	q.pPrivateOutputUAV = item.pPrivateOutputUAV;
	q.ppOutBuffer = item.ppOutBuffer;
	q.pOutByteOffset = item.pOutByteOffset;
	q.pOutGeneration = item.pOutGeneration;
	q.pOutHasValid = item.pOutHasValid;
	q.pBonePaletteDirty = item.pBonePaletteDirty;

#if defined(ATH64_MESH_DEFORM_DIRECT_BONES) && ATH64_MESH_DEFORM_DIRECT_BONES
	{
		const UINT slot = BatchBoneSlot(boneCount);
		// Turn every already-direct entity back into a staging entity (same bytes),
		// then stop direct mode for this frame. Keeps the all-or-none invariant.
		auto abandonDirect = [&]()
		{
			if (s_mdb.p)
			{
				for (MeshDeformBatchItemInternal& e : m_meshDeformBatchQueue)
				{
					if ((e.boneStagingOffset & kMdbDirectFlag) == 0)
						continue;
					// Re-read the source palette (never read back write-combined mapped memory).
					const UINT off = e.boneStagingOffset & ~kMdbDirectFlag;
					const XMMATRIX* pSrc = MdbSourceFor(off);
					const UINT st = (UINT)m_meshDeformBatchBoneStaging.size();
					m_meshDeformBatchBoneStaging.resize(st + BatchBoneSlot(e.boneCount), XMMatrixIdentity());
					if (pSrc)
						memcpy(&m_meshDeformBatchBoneStaging[st], pSrc, sizeof(XMMATRIX) * e.boneCount);
					e.boneStagingOffset = st;
				}
			}
			MdbUnmap();
			s_mdb.used = 0;
			s_mdb.src.clear();
			s_mdb.disabledThisFrame = true;
		};

		if (!s_mdb.disabledThisFrame && !s_mdb.p && m_meshDeformBatchQueue.empty())
		{
			if (!MdbBeginMapped(m_pDevice, m_pContext, slot))
				s_mdb.disabledThisFrame = true;
		}
		else if (!s_mdb.disabledThisFrame && !s_mdb.p)
		{
			// Queue already has staging entities (direct was not started first): stay staging.
			s_mdb.disabledThisFrame = true;
		}
		if (s_mdb.p && s_mdb.used + slot > s_mdb.cap)
		{
			if (!MdbGrowMapped(m_pDevice, m_pContext, slot))
				abandonDirect();
		}
		if (s_mdb.p)
		{
			XMMATRIX* pDst = s_mdb.p + s_mdb.used;
			memcpy(pDst, item.pBones, sizeof(XMMATRIX) * boneCount);
			const XMMATRIX ident = XMMatrixIdentity();
			for (UINT k = boneCount; k < slot; ++k)
				pDst[k] = ident;
			q.boneStagingOffset = kMdbDirectFlag | s_mdb.used;
			s_mdb.src.push_back(std::make_pair(s_mdb.used, reinterpret_cast<const XMMATRIX*>(item.pBones)));
			s_mdb.used += slot;
			(void)bonesPerEntity;
			m_meshDeformBatchQueue.push_back(q);
			m_meshDeformCSStats.batchEnqueued++;
			return true;
		}
	}
	// abandonDirect() may have appended converted entities to staging: re-take the end.
	q.boneStagingOffset = (UINT)m_meshDeformBatchBoneStaging.size();
#endif
	// Stage only the padded slot (was a fixed 256 = 16 KB identity fill per entity).
	(void)bonesPerEntity;
	m_meshDeformBatchBoneStaging.resize(q.boneStagingOffset + BatchBoneSlot(boneCount), XMMatrixIdentity());
	memcpy(&m_meshDeformBatchBoneStaging[q.boneStagingOffset], item.pBones, sizeof(XMMATRIX) * boneCount);

	m_meshDeformBatchQueue.push_back(q);
	m_meshDeformCSStats.batchEnqueued++;
	return true;
}

void CShaderManager::FlushMeshDeformBatch()
{
	if (!m_bMeshDeformCSBatchedAvailable || !m_pContext || m_meshDeformBatchQueue.empty())
	{
#if defined(ATH64_MESH_DEFORM_ALIAS_OUT) && ATH64_MESH_DEFORM_ALIAS_OUT
		s_aliasFlushSinceBegin = true;
		if (!s_aliasPend.empty() && m_pContext)
		{
			m_dx11Cache.UnbindIA();
			m_eCurrentShader = SHADER_NONE;
			AliasResolveAllCopy(m_pContext, m_uMeshDeformBatchFrameGen);
		}
#endif
		m_meshDeformBatchQueue.clear();
		m_meshDeformBatchBoneStaging.clear();
#if defined(ATH64_MESH_DEFORM_DIRECT_BONES) && ATH64_MESH_DEFORM_DIRECT_BONES
		MdbUnmap();
		s_mdb.used = 0;
		s_mdb.src.clear();
#endif
		return;
	}
#if defined(ATH64_MESH_DEFORM_DIRECT_BONES) && ATH64_MESH_DEFORM_DIRECT_BONES
	// All-or-none (see s_mdb): the buffer must be unmapped before any Dispatch reads it.
	const bool bDirectBones = (m_meshDeformBatchQueue[0].boneStagingOffset & kMdbDirectFlag) != 0;
	MdbUnmap();
	if (bDirectBones)
		s_mdb.lastUsed = s_mdb.used;
#else
	const bool bDirectBones = false;
#endif

	LARGE_INTEGER t0{}, t1{}, freq{};
	QueryPerformanceFrequency(&freq);
	QueryPerformanceCounter(&t0);

#ifndef MESH_DEFORM_BATCH_BONES
#define MESH_DEFORM_BATCH_BONES 256
#endif
#if defined(ATH64_MESH_DEFORM_ALIAS_OUT) && ATH64_MESH_DEFORM_ALIAS_OUT
	// Per queue index: 1 = binding set this flush (private or pool).
	static std::vector<unsigned char> s_aliasOk;
	MeshDeformBatchItemInternal* const pQueueBase = m_meshDeformBatchQueue.data();
	auto markSuccess = [&](MeshDeformBatchItemInternal& q, UINT frameGen, bool copyOk)
#else
	auto markSuccess = [](MeshDeformBatchItemInternal& q, UINT frameGen, bool copyOk)
#endif
	{
#if defined(ENABLE_PERF_MESH_DEFORM_OPT) && ENABLE_PERF_MESH_DEFORM_OPT
		if (!CPerfMeshDeformPolicy::ShouldMarkBatchSuccess(q.pPrivateOutputBuf != nullptr, copyOk))
			return;
#else
		(void)copyOk;
		if (!q.pPrivateOutputBuf)
			return;
#endif
		if (q.ppOutBuffer)
			*q.ppOutBuffer = q.pPrivateOutputBuf;
		if (q.pOutByteOffset)
			*q.pOutByteOffset = 0;
		if (q.pOutGeneration)
			*q.pOutGeneration = frameGen;
		if (q.pOutHasValid)
			*q.pOutHasValid = true;
		if (q.pBonePaletteDirty)
			*q.pBonePaletteDirty = false;
#if defined(ATH64_MESH_DEFORM_ALIAS_OUT) && ATH64_MESH_DEFORM_ALIAS_OUT
		// Binding is the private buffer now: the old pool entry (if any) is obsolete.
		{
			auto it = s_aliasPend.find(q.ppOutBuffer);
			if (it != s_aliasPend.end())
			{
				if (it->second.pPrivate)
					it->second.pPrivate->Release();
				s_aliasPend.erase(it);
			}
			const size_t idx = (size_t)(&q - pQueueBase);
			if (idx < s_aliasOk.size())
				s_aliasOk[idx] = 1;
		}
#endif
	};
#if defined(ATH64_MESH_DEFORM_ALIAS_OUT) && ATH64_MESH_DEFORM_ALIAS_OUT
	// Bind the entity straight to its region of the pool slot (no copy).
	auto markSuccessAlias = [&](MeshDeformBatchItemInternal& q, UINT frameGen, ID3D11Buffer* pPool, UINT byteOff, UINT byteSize)
	{
#if defined(ENABLE_PERF_MESH_DEFORM_OPT) && ENABLE_PERF_MESH_DEFORM_OPT
		if (!CPerfMeshDeformPolicy::ShouldMarkBatchSuccess(q.pPrivateOutputBuf != nullptr, true))
			return;
#else
		if (!q.pPrivateOutputBuf)
			return;
#endif
		if (!q.ppOutBuffer || !q.pOutByteOffset || !q.pOutGeneration || !pPool)
			return;
		*q.ppOutBuffer = pPool;
		*q.pOutByteOffset = byteOff;
		*q.pOutGeneration = frameGen;
		if (q.pOutHasValid)
			*q.pOutHasValid = true;
		if (q.pBonePaletteDirty)
			*q.pBonePaletteDirty = false;
		SAliasPend& p = s_aliasPend[q.ppOutBuffer];
		if (p.pPrivate)
			p.pPrivate->Release();
		p.pOff = q.pOutByteOffset;
		p.pGen = q.pOutGeneration;
		p.pValid = q.pOutHasValid;
		p.pPool = pPool;
		p.pPrivate = q.pPrivateOutputBuf;
		p.pPrivate->AddRef();
		p.off = byteOff;
		p.bytes = byteSize;
		p.gen = frameGen;
		p.mark = 0;
		const size_t idx = (size_t)(&q - pQueueBase);
		if (idx < s_aliasOk.size())
			s_aliasOk[idx] = 1;
	};
#endif

	// Sort by input SRV + vertexCount — same mesh binding only (never mix bone maps).
	std::stable_sort(m_meshDeformBatchQueue.begin(), m_meshDeformBatchQueue.end(),
		[](const MeshDeformBatchItemInternal& a, const MeshDeformBatchItemInternal& b)
		{
			if (a.pInputSRV != b.pInputSRV)
				return a.pInputSRV < b.pInputSRV;
			if (a.vertexCount != b.vertexCount)
				return a.vertexCount < b.vertexCount;
			return a.pModelKey < b.pModelKey;
		});

	const UINT totalEntities = (UINT)m_meshDeformBatchQueue.size();
#if defined(ATH64_MESH_DEFORM_ALIAS_OUT) && ATH64_MESH_DEFORM_ALIAS_OUT
	s_aliasFlushSinceBegin = true;
	s_aliasOk.assign(totalEntities, 0);
	s_aliasChunk = 0;
	if (!s_aliasPend.empty())
	{
		if (++s_aliasMark == 0)
			s_aliasMark = 1;
		for (const MeshDeformBatchItemInternal& q : m_meshDeformBatchQueue)
		{
			auto it = s_aliasPend.find(q.ppOutBuffer);
			if (it != s_aliasPend.end())
				it->second.mark = s_aliasMark;
		}
		// Copies are issued before any Dispatch of this flush -> read last flush's data.
		m_dx11Cache.UnbindIA();
		m_eCurrentShader = SHADER_NONE;
		for (auto it = s_aliasPend.begin(); it != s_aliasPend.end();)
		{
			if (it->second.mark == s_aliasMark)
			{
				++it; // deformed again below; decided at the end of this flush
				continue;
			}
			AliasResolveCopy(m_pContext, it->first, it->second, m_uMeshDeformBatchFrameGen);
			it = s_aliasPend.erase(it);
		}
	}
#endif

#ifndef MESH_DEFORM_BATCH_MAX_ENTS
#define MESH_DEFORM_BATCH_MAX_ENTS 96
#endif
#ifndef MESH_DEFORM_BATCH_MAX_OUTPUT_BYTES
#define MESH_DEFORM_BATCH_MAX_OUTPUT_BYTES (48u * 1024u * 1024u)
#endif
	// The queue is processed in CHUNKS of up to MAX_ENTS. Previously only the first
	// chunk was batched and every entity past it was dispatched solo (500-player
	// plaza: enq=1693 → batch=2 + ~1200 overflow solo dispatches, each re-uploading a
	// 9.6 KB bone constant buffer). Chunk boundaries snap to SRV-group boundaries.
	const UINT softMaxEnts = (UINT)MESH_DEFORM_BATCH_MAX_ENTS;
	const UINT softMaxOut = (UINT)MESH_DEFORM_BATCH_MAX_OUTPUT_BYTES;

	auto soloOne = [&](MeshDeformBatchItemInternal& q)
	{
		if (!q.pInputSRV || !q.pPrivateOutputUAV || q.vertexCount == 0 || q.boneCount == 0)
			return;
#if defined(ATH64_MESH_DEFORM_DIRECT_BONES) && ATH64_MESH_DEFORM_DIRECT_BONES
		if (q.boneStagingOffset & kMdbDirectFlag)
		{
			const XMMATRIX* pSrc = MdbSourceFor(q.boneStagingOffset & ~kMdbDirectFlag);
			if (!pSrc)
				return;
			SetBoneMatrices(reinterpret_cast<const Matrix*>(pSrc), (int)q.boneCount);
		}
		else
#endif
		{
		if (q.boneStagingOffset + q.boneCount > m_meshDeformBatchBoneStaging.size())
			return;
		SetBoneMatrices(
			reinterpret_cast<const Matrix*>(&m_meshDeformBatchBoneStaging[q.boneStagingOffset]),
			(int)q.boneCount);
		}
		if (DispatchMeshDeformCS(q.pInputSRV, q.pPrivateOutputUAV, q.vertexCount))
			markSuccess(q, m_uMeshDeformBatchFrameGen, true);
	};

	// Returns false only on a GPU resource failure (caller solos the rest).
	auto flushChunk = [&](UINT cBegin, UINT cEnd, UINT chunkVerts, UINT chunkBones) -> bool
	{
		const UINT chunkEnts = cEnd - cBegin;
		const UINT useOutputBytes = chunkVerts * 32u;
#if defined(ATH64_MESH_DEFORM_ALIAS_OUT) && ATH64_MESH_DEFORM_ALIAS_OUT
		// One persistent buffer per chunk index; draws bind (slot, offset) directly.
		if (s_aliasPool.size() <= s_aliasChunk)
			s_aliasPool.resize(s_aliasChunk + 1);
		SAliasSlot& ringSlot = s_aliasPool[s_aliasChunk];
		++s_aliasChunk;
		if (useOutputBytes > ringSlot.bytes)
		{
			// Pending copies from this slot were issued at the start of the flush;
			// entities re-deformed in this flush get a new binding (or are invalidated
			// at the end if that fails), so nobody keeps drawing the old buffer.
			GpuBuffer tmp{};
			const UINT growTo = useOutputBytes + useOutputBytes / 4u;
			if (!CreateRawVertexUAVBuffer(growTo, tmp))
			{
				TraceError("FlushMeshDeformBatch: alias output create failed (%u bytes) — solo CS fallback", growTo);
				return false;
			}
			if (ringSlot.pUAV) ringSlot.pUAV->Release();
			if (ringSlot.pBuffer) ringSlot.pBuffer->Release();
			ringSlot.pBuffer = tmp.pBuffer;
			ringSlot.pUAV = tmp.pUAV;
			ringSlot.bytes = growTo;
		}
		GpuBuffer outBuf{};
		outBuf.pBuffer = ringSlot.pBuffer;
		outBuf.pUAV = ringSlot.pUAV;
#elif defined(ATH64_MESH_DEFORM_OUT_RING) && ATH64_MESH_DEFORM_OUT_RING
		// Only .pBuffer / .pUAV of outBuf are used below.
		SDefOutSlot& ringSlot = s_defOut[s_defOutNext % kDefOutRing];
		++s_defOutNext;
		if (useOutputBytes > ringSlot.bytes)
		{
			GpuBuffer tmp{};
			const UINT growTo = useOutputBytes + useOutputBytes / 4u;
			if (!CreateRawVertexUAVBuffer(growTo, tmp))
			{
				TraceError("FlushMeshDeformBatch: ring output create failed (%u bytes) — solo CS fallback", growTo);
				return false;
			}
			if (ringSlot.pUAV) ringSlot.pUAV->Release();
			if (ringSlot.pBuffer) ringSlot.pBuffer->Release();
			ringSlot.pBuffer = tmp.pBuffer;
			ringSlot.pUAV = tmp.pUAV;
			ringSlot.bytes = growTo;
		}
		GpuBuffer outBuf{};
		outBuf.pBuffer = ringSlot.pBuffer;
		outBuf.pUAV = ringSlot.pUAV;
#else
		const UINT writeIdx = m_uMeshDeformBatchWriteIndex & 1u;
		GpuBuffer& outBuf = m_meshDeformBatchOutput[writeIdx];
#endif

		ID3D11ShaderResourceView* pBonesSRV = m_meshDeformBatchBones.pSRV;
		m_meshDeformBatchBoneOffsets.resize(chunkEnts);
		if (bDirectBones)
		{
#if defined(ATH64_MESH_DEFORM_DIRECT_BONES) && ATH64_MESH_DEFORM_DIRECT_BONES
			pBonesSRV = s_mdb.pSRV;
			for (UINT i = 0; i < chunkEnts; ++i)
				m_meshDeformBatchBoneOffsets[i] = m_meshDeformBatchQueue[cBegin + i].boneStagingOffset & ~kMdbDirectFlag;
#endif
		}
		else if (chunkBones > m_uMeshDeformBatchBonesCapacity)
		{
			ReleaseGpuBuffer(m_meshDeformBatchBones);
			const UINT growTo = chunkBones + chunkBones / 4u + 256u;
			if (!CreateStructuredBuffer(sizeof(XMMATRIX), growTo, true, m_meshDeformBatchBones))
			{
				TraceError("FlushMeshDeformBatch: bone buffer create failed (%u) — solo CS fallback", growTo);
				m_uMeshDeformBatchBonesCapacity = 0;
				return false;
			}
			m_uMeshDeformBatchBonesCapacity = growTo;
		}
		if (chunkEnts > m_uMeshDeformBatchEntitiesCapacity
			|| m_meshDeformBatchEntities.elementSize != sizeof(MeshDeformEntityInfo))
		{
			ReleaseGpuBuffer(m_meshDeformBatchEntities);
			if (!CreateStructuredBuffer(sizeof(MeshDeformEntityInfo), softMaxEnts, true, m_meshDeformBatchEntities))
			{
				TraceError("FlushMeshDeformBatch: entity buffer create failed (%u) — solo CS fallback", softMaxEnts);
				m_uMeshDeformBatchEntitiesCapacity = 0;
				return false;
			}
			m_uMeshDeformBatchEntitiesCapacity = softMaxEnts;
		}
#if !(defined(ATH64_MESH_DEFORM_OUT_RING) && ATH64_MESH_DEFORM_OUT_RING) && !(defined(ATH64_MESH_DEFORM_ALIAS_OUT) && ATH64_MESH_DEFORM_ALIAS_OUT)
		if (useOutputBytes > m_uMeshDeformBatchOutputBytes[writeIdx])
		{
			ReleaseGpuBuffer(outBuf);
			if (!CreateRawVertexUAVBuffer(useOutputBytes, outBuf))
			{
				TraceError("FlushMeshDeformBatch: output UAV create failed (%u bytes) — solo CS fallback", useOutputBytes);
				m_uMeshDeformBatchOutputBytes[writeIdx] = 0;
				return false;
			}
			m_uMeshDeformBatchOutputBytes[writeIdx] = useOutputBytes;
		}
#endif

		// Tight bone packing: each entity gets a slot of BatchBoneSlot(boneCount)
		// matrices (identity-padded in staging), not a fixed 256 — 2-4x less upload.
		if (!bDirectBones)
		{
			// Gather each entity's palette straight into the mapped GPU buffer
			// (was staging -> ordered vector -> mapped: two full copies of
			// ~1.5k palettes per frame at 500 PCs).
			D3D11_MAPPED_SUBRESOURCE mapped{};
			if (FAILED(m_pContext->Map(m_meshDeformBatchBones.pBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
			{
				TraceError("FlushMeshDeformBatch: bone Map failed — solo CS fallback");
				return false;
			}
			XMMATRIX* pDst = reinterpret_cast<XMMATRIX*>(mapped.pData);
			UINT off = 0;
			for (UINT i = 0; i < chunkEnts; ++i)
			{
				const auto& q = m_meshDeformBatchQueue[cBegin + i];
				const UINT slot = BatchBoneSlot(q.boneCount);
				memcpy(pDst + off,
					&m_meshDeformBatchBoneStaging[q.boneStagingOffset],
					sizeof(XMMATRIX) * slot);
				m_meshDeformBatchBoneOffsets[i] = off;
				off += slot;
			}
			m_pContext->Unmap(m_meshDeformBatchBones.pBuffer, 0);
		}

		m_dx11Cache.UnbindIA();
		m_eCurrentShader = SHADER_NONE;

		// ---- Multi-mesh path: the WHOLE chunk (all meshes) in ONE Dispatch. ----
		// Was: one Dispatch per mesh group (solo groups straight into private UAVs),
		// ~27 serialized UAV dispatches on an empty map. Falls through to the legacy
		// per-group loop below if anything is unavailable.
		if (chunkEnts > 0 && chunkEnts <= 65535u)
		{
			bool multiOk = false;
			UINT maxVerts = 0;
			m_meshDeformBatchEntitiesScratch.resize(chunkEnts);
			for (int attempt = 0; attempt < 2 && !multiOk; ++attempt)
			{
				const UINT gen0 = s_megaIn.resetGen;
				bool ok = true;
				UINT base = 0;
				maxVerts = 0;
				for (UINT i = 0; i < chunkEnts; ++i)
				{
					const auto& q = m_meshDeformBatchQueue[cBegin + i];
					UINT srcBase = 0;
					if (!MegaInResolve(m_pDevice, m_pContext, q.pInputSRV, q.vertexCount, srcBase))
					{
						ok = false;
						break;
					}
					MeshDeformEntityInfo& ei = m_meshDeformBatchEntitiesScratch[i];
					ei.boneOffset = m_meshDeformBatchBoneOffsets[i];
					ei.dstVertexBase = base;
					ei.pad0 = srcBase;          // first input vertex in mega input
					ei.pad1 = q.vertexCount;    // per-entity vertex count
					base += q.vertexCount;
					if (q.vertexCount > maxVerts)
						maxVerts = q.vertexCount;
				}
				if (!ok)
					break;
				// A cache reset mid-chunk invalidates earlier bases — redo once.
				multiOk = (gen0 == s_megaIn.resetGen) && base == chunkVerts;
			}

			// Flat 1D grid over the chunk's real vertex total. The old 2D grid
			// (ceil(maxVerts/64) x entities) launched mostly-empty groups whenever one
			// big mesh shared a chunk with small ones (measured ~1.4 ms GPU).
			const UINT groupsX = (chunkVerts + 63u) / 64u;
			if (multiOk && maxVerts > 0 && chunkVerts > 0 && groupsX <= 65535u)
			{
				D3D11_MAPPED_SUBRESOURCE mapped{};
				if (SUCCEEDED(m_pContext->Map(m_meshDeformBatchEntities.pBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
				{
					memcpy(mapped.pData, m_meshDeformBatchEntitiesScratch.data(),
						chunkEnts * sizeof(MeshDeformEntityInfo));
					m_pContext->Unmap(m_meshDeformBatchEntities.pBuffer, 0);

					m_cbMeshDeformBatch.startVertex = 0xFFFFFFFFu; // MULTI_MESH_MODE in HLSL
					m_cbMeshDeformBatch.vertexCount = chunkVerts; // total in multi-mesh mode
					m_cbMeshDeformBatch.entityCount = chunkEnts;
					m_cbMeshDeformBatch.bonesPerEntity = (UINT)MESH_DEFORM_BATCH_BONES;
					if (m_pCBMeshDeformBatch.Update(m_pContext, m_cbMeshDeformBatch))
					{
						CSSetSRV(0, s_megaIn.pSRV);
						CSSetSRV(1, pBonesSRV);
						CSSetSRV(2, m_meshDeformBatchEntities.pSRV);
						CSSetUAV(0, outBuf.pUAV);
						m_pCBMeshDeformBatch.BindCS(m_pContext, 0);
						DispatchCompute(CS_MESH_DEFORM_BATCHED, groupsX, 1, 1);
						CSUnbindResources();

						UINT byteOff = 0;
						for (UINT i = cBegin; i < cEnd; ++i)
						{
							auto& q = m_meshDeformBatchQueue[i];
							const UINT byteSize = q.vertexCount * 32u;
#if defined(ATH64_MESH_DEFORM_ALIAS_OUT) && ATH64_MESH_DEFORM_ALIAS_OUT
							if (byteSize > 0)
								markSuccessAlias(q, m_uMeshDeformBatchFrameGen, outBuf.pBuffer, byteOff, byteSize);
							byteOff += byteSize;
							continue;
#endif
							bool copyOk = false;
							if (q.pPrivateOutputBuf && outBuf.pBuffer && byteSize > 0)
							{
								D3D11_BOX srcBox = { byteOff, 0, 0, byteOff + byteSize, 1, 1 };
								m_pContext->CopySubresourceRegion(
									q.pPrivateOutputBuf, 0, 0, 0, 0,
									outBuf.pBuffer, 0, &srcBox);
								copyOk = true;
							}
							byteOff += byteSize;
							markSuccess(q, m_uMeshDeformBatchFrameGen, copyOk);
						}

						m_meshDeformCSStats.batchDispatches++;
						m_meshDeformCSStats.batchGroups++;
						m_meshDeformCSStats.batchEntities += chunkEnts;
						m_meshDeformCSStats.batchVerts += chunkVerts;
						if (chunkEnts > m_meshDeformCSStats.maxEntitiesPerDispatch)
							m_meshDeformCSStats.maxEntitiesPerDispatch = chunkEnts;
						return true;
					}
				}
			}
		}

		// One CS per contiguous same-SRV + same vertexCount group inside the chunk.
		UINT groupStart = cBegin;
		UINT chunkVertBase = 0; // vertices written to outBuf before groupStart
		while (groupStart < cEnd)
		{
			ID3D11ShaderResourceView* pSRV = m_meshDeformBatchQueue[groupStart].pInputSRV;
			const UINT vertCount = m_meshDeformBatchQueue[groupStart].vertexCount;
			// D3D11 hard limit: <= 65535 thread groups per Dispatch dimension (64 threads
			// each). A big same-mesh pack (500 identical horses x ~9k verts) exceeded it,
			// the Dispatch was dropped and every horse in the pack rendered empty.
			const UINT maxEntsPerDispatch = (vertCount > 0)
				? ((65535u * 64u) / vertCount > 0 ? (65535u * 64u) / vertCount : 1u)
				: 1u;
			UINT groupEnd = groupStart + 1;
			while (groupEnd < cEnd
				&& (groupEnd - groupStart) < maxEntsPerDispatch
				&& m_meshDeformBatchQueue[groupEnd].pInputSRV == pSRV
				&& m_meshDeformBatchQueue[groupEnd].vertexCount == vertCount)
				++groupEnd;
			const UINT entityCount = groupEnd - groupStart;

#if defined(ENABLE_PERF_MESH_DEFORM_OPT) && ENABLE_PERF_MESH_DEFORM_OPT
			// Single-entity groups: write directly to private UAV (skip mega copy).
			if (CPerfMeshDeformPolicy::PreferPrivateUavForSingleEntity(entityCount))
			{
				auto& q = m_meshDeformBatchQueue[groupStart];
				soloOne(q);
				chunkVertBase += vertCount;
				groupStart = groupEnd;
				continue;
			}
#endif
			m_meshDeformBatchEntitiesScratch.resize(entityCount);
			{
				UINT base = chunkVertBase;
				for (UINT i = 0; i < entityCount; ++i)
				{
					m_meshDeformBatchEntitiesScratch[i].boneOffset = m_meshDeformBatchBoneOffsets[groupStart - cBegin + i];
					m_meshDeformBatchEntitiesScratch[i].dstVertexBase = base;
					m_meshDeformBatchEntitiesScratch[i].pad0 = 0;
					m_meshDeformBatchEntitiesScratch[i].pad1 = 0;
					base += vertCount;
				}
			}
			{
				D3D11_MAPPED_SUBRESOURCE mapped{};
				if (FAILED(m_pContext->Map(m_meshDeformBatchEntities.pBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
				{
					for (UINT i = groupStart; i < groupEnd; ++i)
						soloOne(m_meshDeformBatchQueue[i]);
					chunkVertBase += vertCount * entityCount;
					groupStart = groupEnd;
					continue;
				}
				memcpy(mapped.pData, m_meshDeformBatchEntitiesScratch.data(),
					entityCount * sizeof(MeshDeformEntityInfo));
				m_pContext->Unmap(m_meshDeformBatchEntities.pBuffer, 0);
			}

			m_cbMeshDeformBatch.startVertex = 0;
			m_cbMeshDeformBatch.vertexCount = vertCount;
			m_cbMeshDeformBatch.entityCount = entityCount;
			// Shader clamps bone >= bonesPerEntity to 0 — keep the old 256 bound.
			m_cbMeshDeformBatch.bonesPerEntity = (UINT)MESH_DEFORM_BATCH_BONES;
			if (!m_pCBMeshDeformBatch.Update(m_pContext, m_cbMeshDeformBatch))
			{
				for (UINT i = groupStart; i < groupEnd; ++i)
					soloOne(m_meshDeformBatchQueue[i]);
				chunkVertBase += vertCount * entityCount;
				groupStart = groupEnd;
				continue;
			}

			CSSetSRV(0, pSRV);
			CSSetSRV(1, pBonesSRV);
			CSSetSRV(2, m_meshDeformBatchEntities.pSRV);
			CSSetUAV(0, outBuf.pUAV);
			m_pCBMeshDeformBatch.BindCS(m_pContext, 0);

			const UINT total = vertCount * entityCount;
			const UINT groups = (total + 63u) / 64u;
			DispatchCompute(CS_MESH_DEFORM_BATCHED, groups, 1, 1);
			CSUnbindResources();

			UINT byteOff = chunkVertBase * 32u;
			for (UINT i = groupStart; i < groupEnd; ++i)
			{
				auto& q = m_meshDeformBatchQueue[i];
				const UINT byteSize = q.vertexCount * 32u;
#if defined(ATH64_MESH_DEFORM_ALIAS_OUT) && ATH64_MESH_DEFORM_ALIAS_OUT
				if (byteSize > 0)
					markSuccessAlias(q, m_uMeshDeformBatchFrameGen, outBuf.pBuffer, byteOff, byteSize);
				byteOff += byteSize;
				continue;
#endif
				bool copyOk = false;
				if (q.pPrivateOutputBuf && outBuf.pBuffer && byteSize > 0)
				{
					D3D11_BOX srcBox;
					srcBox.left = byteOff;
					srcBox.right = byteOff + byteSize;
					srcBox.top = 0;
					srcBox.bottom = 1;
					srcBox.front = 0;
					srcBox.back = 1;
					m_pContext->CopySubresourceRegion(
						q.pPrivateOutputBuf, 0, 0, 0, 0,
						outBuf.pBuffer, 0, &srcBox);
					copyOk = true;
				}
				byteOff += byteSize;
				markSuccess(q, m_uMeshDeformBatchFrameGen, copyOk);
			}

			m_meshDeformCSStats.batchDispatches++;
			m_meshDeformCSStats.batchGroups++;
			m_meshDeformCSStats.batchEntities += entityCount;
			m_meshDeformCSStats.batchVerts += total;
			if (entityCount > m_meshDeformCSStats.maxEntitiesPerDispatch)
				m_meshDeformCSStats.maxEntitiesPerDispatch = entityCount;

			chunkVertBase += total;
			groupStart = groupEnd;
		}
		return true;
	};

	UINT chunkBegin = 0;
	while (chunkBegin < totalEntities)
	{
		UINT v = 0, b = 0, e = chunkBegin;
		for (; e < totalEntities && (e - chunkBegin) < softMaxEnts; ++e)
		{
			const auto& q = m_meshDeformBatchQueue[e];
			const UINT nv = v + q.vertexCount;
			if (nv * 32u > softMaxOut && e > chunkBegin)
				break;
			v = nv;
			b += BatchBoneSlot(q.boneCount);
		}
		// Snap the cut to an SRV-group boundary so a pack is not split in two dispatches.
		if (e < totalEntities && e > chunkBegin + 1
			&& m_meshDeformBatchQueue[e].pInputSRV == m_meshDeformBatchQueue[e - 1].pInputSRV
			&& m_meshDeformBatchQueue[e].vertexCount == m_meshDeformBatchQueue[e - 1].vertexCount)
		{
			UINT g = e - 1;
			while (g > chunkBegin
				&& m_meshDeformBatchQueue[g - 1].pInputSRV == m_meshDeformBatchQueue[e].pInputSRV
				&& m_meshDeformBatchQueue[g - 1].vertexCount == m_meshDeformBatchQueue[e].vertexCount)
				--g;
			if (g > chunkBegin)
			{
				for (UINT k = g; k < e; ++k)
				{
					v -= m_meshDeformBatchQueue[k].vertexCount;
					b -= BatchBoneSlot(m_meshDeformBatchQueue[k].boneCount);
				}
				e = g;
			}
		}

		if (!flushChunk(chunkBegin, e, v, b))
		{
			for (UINT i = chunkBegin; i < totalEntities; ++i)
				soloOne(m_meshDeformBatchQueue[i]);
			break;
		}
		chunkBegin = e;
	}

#if defined(ATH64_MESH_DEFORM_ALIAS_OUT) && ATH64_MESH_DEFORM_ALIAS_OUT
	// An entity queued this flush that got no new binding may still point at a pool
	// region that was just overwritten: drop it so the render path re-deforms it.
	for (UINT i = 0; i < totalEntities && i < (UINT)s_aliasOk.size(); ++i)
	{
		if (s_aliasOk[i])
			continue;
		MeshDeformBatchItemInternal& q = m_meshDeformBatchQueue[i];
		auto it = s_aliasPend.find(q.ppOutBuffer);
		if (it == s_aliasPend.end() || it->second.mark != s_aliasMark)
			continue;
		AliasResolveInvalidate(it->first, it->second);
		s_aliasPend.erase(it);
	}
#endif
	m_dx11Cache.UnbindIA();
	m_eCurrentShader = SHADER_NONE;
	m_meshDeformBatchQueue.clear();
	m_meshDeformBatchBoneStaging.clear();
#if defined(ATH64_MESH_DEFORM_DIRECT_BONES) && ATH64_MESH_DEFORM_DIRECT_BONES
	s_mdb.used = 0;
	s_mdb.src.clear();
#endif

	QueryPerformanceCounter(&t1);
	if (freq.QuadPart > 0)
		m_meshDeformCSStats.cpuSubmitUs += (UINT)(((t1.QuadPart - t0.QuadPart) * 1000000ull) / (unsigned long long)freq.QuadPart);
}

#endif // ENABLE_MESH_DEFORM_CS_BATCHED
#endif // ENABLE_MESH_DEFORM_CS
