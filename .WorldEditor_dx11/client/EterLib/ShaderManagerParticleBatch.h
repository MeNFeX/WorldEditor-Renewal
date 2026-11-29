#pragma once
/*
 * ShaderManagerParticleBatch.h
 * Particle + effect-mesh batch key/stats struct definitions for CShaderManager.
 *
 * This file is #included INSIDE the public section of class CShaderManager in
 * ShaderManager.h so the nested qualified names (CShaderManager::ParticleBatchKey,
 * CShaderManager::ParticleBatchStats, etc.) remain unchanged for all callers.
 *
 * Do NOT include this header directly — include ShaderManager.h instead.
 */

// ---------------------------------------------------------------------------
// Particle CS cross-PSI batcher key + hash
// ---------------------------------------------------------------------------
struct ParticleBatchKey
{
	ID3D11ShaderResourceView* pTexture;
	UINT                      srcBlend;
	UINT                      destBlend;
	BYTE                      colorOp;
	BYTE                      facesPerParticle;
	BYTE                      stretchFlag;
	BYTE                      depthTest;
	float                     rot0, rot1, rot2;

	bool operator==(const ParticleBatchKey& o) const
	{
		return pTexture == o.pTexture && srcBlend == o.srcBlend && destBlend == o.destBlend
			&& colorOp == o.colorOp && facesPerParticle == o.facesPerParticle
			&& stretchFlag == o.stretchFlag && depthTest == o.depthTest
			&& rot0 == o.rot0 && rot1 == o.rot1 && rot2 == o.rot2;
	}
};
struct ParticleBatchKeyHash
{
	size_t operator()(const ParticleBatchKey& k) const
	{
		size_t h = std::hash<void*>()(k.pTexture);
		h ^= (size_t)k.srcBlend         + 0x9e3779b9 + (h << 6) + (h >> 2);
		h ^= (size_t)k.destBlend        + 0x9e3779b9 + (h << 6) + (h >> 2);
		h ^= (size_t)k.colorOp          + 0x9e3779b9 + (h << 6) + (h >> 2);
		h ^= (size_t)k.facesPerParticle + 0x9e3779b9 + (h << 6) + (h >> 2);
		h ^= (size_t)k.stretchFlag      + 0x9e3779b9 + (h << 6) + (h >> 2);
		h ^= (size_t)k.depthTest        + 0x9e3779b9 + (h << 6) + (h >> 2);
		return h;
	}
};

// ---------------------------------------------------------------------------
// Effect mesh (MSE/MDE PDT) batcher key + hash
// One draw per (texture + blend + colorOp + depthTest + effectKind).
// ---------------------------------------------------------------------------
struct EffectMeshBatchKey
{
	ID3D11ShaderResourceView* pTexture;
	DWORD srcBlend;
	DWORD destBlend;
	BYTE  colorOp;
	BYTE  depthTest;
	BYTE  effectKind; // 0 = particle, 1 = effect mesh

	bool operator==(const EffectMeshBatchKey& o) const
	{
		return pTexture == o.pTexture
			&& srcBlend == o.srcBlend && destBlend == o.destBlend
			&& colorOp == o.colorOp && depthTest == o.depthTest
			&& effectKind == o.effectKind;
	}
};
struct EffectMeshBatchKeyHash
{
	size_t operator()(const EffectMeshBatchKey& k) const
	{
		size_t h = std::hash<void*>()(k.pTexture);
		h ^= (size_t)k.srcBlend   + 0x9e3779b9 + (h << 6) + (h >> 2);
		h ^= (size_t)k.destBlend  + 0x9e3779b9 + (h << 6) + (h >> 2);
		h ^= (size_t)k.colorOp    + 0x9e3779b9 + (h << 6) + (h >> 2);
		h ^= (size_t)k.depthTest  + 0x9e3779b9 + (h << 6) + (h >> 2);
		h ^= (size_t)k.effectKind + 0x9e3779b9 + (h << 6) + (h >> 2);
		return h;
	}
};

// ---------------------------------------------------------------------------
// Per-frame particle + effect mesh batch statistics (read by HUD overlay)
// ---------------------------------------------------------------------------
struct ParticleBatchStats
{
	UINT psisContributed;   // PSI systems that fed the batcher this frame
	UINT particlesBatched;  // individual particles enqueued
	UINT batchGroups;       // number of distinct dispatch groups
	UINT dispatches;        // CS dispatches issued
	UINT drawsIssued;       // DrawIndexedInstanced calls for particle output
	UINT meshElemsDrawn;    // effect mesh elements rendered (per-frame)
	UINT meshBatchGroups;
	UINT meshBatchDraws;
	UINT meshBatchVerts;
};
