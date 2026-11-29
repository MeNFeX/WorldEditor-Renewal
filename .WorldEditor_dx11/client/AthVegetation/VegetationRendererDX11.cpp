#include "StdAfx.h"
#ifdef AET2_CUSTOM_VEGETATION
#include "VegetationRendererDX11.h"
#include "VegetationManager.h"
#include "../EterBase/Filename.h"
#include "../EterBase/ClientPath.h"
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <unordered_set>
#include "../EterGrnLib/Model.h"
#include "../EterLib/ResourceManager.h"
#include "../EterLib/ShaderManager.h"
#include "../EterLib/VTFInstanceManager.h"
#include "../SphereLib/frustum.h"
#include <algorithm>
#include <cmath>
#include <map>
#include "../EterGrnLib/GrannyApiLock.h"

ID3D11ShaderResourceView* CVegetationRendererDX11::GetMaterialMap(CGraphicImage* diffuse, const char* suffix)
{
	if (!diffuse)
		return nullptr;
	auto name = diffuse->GetFileNameString();
	const auto path = CFileNameHelper::NoExtension(name) + suffix;
	auto [entry, added] = m_normals.try_emplace(path);
	if (added)
	{
		auto& resources = CResourceManager::Instance();
		const bool exists = resources.IsFileExist(path.c_str(), __FUNCTION__);
		if (exists)
			entry->second.SetPointer(static_cast<CGraphicImage*>(resources.GetResourcePointer(path.c_str())));
		auto* loaded = entry->second.GetPointer();
		auto* srv = loaded && loaded->EnsureTextureReady(true)
			? loaded->GetTextureReference().GetD3DTexture() : nullptr;
		char logPath[MAX_PATH];
		ClientPath_MakeUnderRoot(CLIENT_LOG_PATH("surface_maps_separate.txt"), logPath, sizeof(logPath));
		if (auto* file = std::fopen(logPath, "a"))
		{
			D3D11_SHADER_RESOURCE_VIEW_DESC desc = {};
			if (srv)
				srv->GetDesc(&desc);
			std::fprintf(file, "[Trees] %s | format=%u | %s\n",
				srv ? "SRV ready" : (exists ? "upload failed" : "missing in pack"),
				static_cast<unsigned>(desc.Format), path.c_str());
			std::fclose(file);
		}
		return srv;
	}
	auto* image = entry->second.GetPointer();
	return image && image->EnsureTextureReady(true) ? image->GetTextureReference().GetD3DTexture() : nullptr;
}

// ---------------------------------------------------------------------------
// v128 (ATH64_TREE_LEAVES): procedural 3D leaves for the nearest trees.
// The foliage cards of a tree type are sampled once on the CPU: every card
// triangle is scattered with leaf seeds where the card texture has foliage
// (alpha). Each seed = root position, size, card normal, rotation, the card UV
// at that point (leaf colour) and randoms. In the main pass, trees in LOD 0
// (nearest bucket) draw those seeds as real leaf geometry (7 vertices: bent,
// cupped, tapered) with one instanced draw per foliage group instead of the
// flat cards; vegetation_vs builds the leaf, mesh_vtf_ps lights it. Farther
// trees and all shadow passes keep the cards (no extra cost there).
// Texture alpha is read back asynchronously (no GPU stall); until it is ready
// the tree simply keeps its cards.
// ---------------------------------------------------------------------------
#if defined(ATH64_TREE_LEAVES) && ATH64_TREE_LEAVES
namespace
{
	struct SLeafRec
	{
		float px, py, pz, size;
		float nx, ny, nz, rot;
		float u, v, r0, r1;
	};
	struct SAlphaMap
	{
		std::vector<BYTE> a;
		UINT w = 0, h = 0;
		bool ok = false;
	};
	struct SAlphaPending
	{
		ID3D11Texture2D* stage = nullptr;
		DXGI_FORMAT fmt = DXGI_FORMAT_UNKNOWN;
		UINT w = 0, h = 0;
	};
	struct SLeafGroup
	{
		ID3D11Buffer* buf = nullptr;
		ID3D11ShaderResourceView* srv = nullptr;
		UINT count = 0;
	};
	struct SLeafModel
	{
		ID3D11Buffer* vbKey = nullptr;
		int state = 0; // 0 building, 2 ready, 3 failed
		std::map<long long, SLeafGroup> groups; // (mesh << 32) | idxPos
	};

	std::unordered_map<ID3D11ShaderResourceView*, SAlphaMap> s_leafAlpha;
	std::unordered_map<ID3D11ShaderResourceView*, SAlphaPending> s_leafAlphaPending;
	std::unordered_map<CGrannyModel*, SLeafModel> s_leafModels;
	ID3D11Buffer* s_pLeafVB = nullptr;
	ID3D11Buffer* s_pLeafIB = nullptr;
	const UINT kLeafIndexCount = 15;
	const UINT kMaxLeavesPerModel = 7000;

	void LeafReleaseModel(SLeafModel& m)
	{
		for (auto& g : m.groups)
		{
			if (g.second.srv) g.second.srv->Release();
			if (g.second.buf) g.second.buf->Release();
		}
		m.groups.clear();
	}

	// Alpha of a BC1/BC2/BC3/RGBA8 mip into a byte map.
	bool LeafDecodeAlpha(DXGI_FORMAT fmt, const BYTE* p, UINT rowPitch, UINT w, UINT h, std::vector<BYTE>& out)
	{
		out.assign((size_t)w * h, 0);
		switch (fmt)
		{
		case DXGI_FORMAT_BC1_UNORM: case DXGI_FORMAT_BC1_UNORM_SRGB:
		case DXGI_FORMAT_BC2_UNORM: case DXGI_FORMAT_BC2_UNORM_SRGB:
		case DXGI_FORMAT_BC3_UNORM: case DXGI_FORMAT_BC3_UNORM_SRGB:
		{
			const bool bc1 = (fmt == DXGI_FORMAT_BC1_UNORM || fmt == DXGI_FORMAT_BC1_UNORM_SRGB);
			const bool bc2 = (fmt == DXGI_FORMAT_BC2_UNORM || fmt == DXGI_FORMAT_BC2_UNORM_SRGB);
			const UINT blockBytes = bc1 ? 8u : 16u;
			const UINT bw = (w + 3) / 4, bh = (h + 3) / 4;
			for (UINT by = 0; by < bh; ++by)
			{
				const BYTE* row = p + by * rowPitch;
				for (UINT bx = 0; bx < bw; ++bx)
				{
					const BYTE* blk = row + bx * blockBytes;
					BYTE a16[16];
					if (bc1)
					{
						const WORD c0 = (WORD)(blk[0] | (blk[1] << 8));
						const WORD c1 = (WORD)(blk[2] | (blk[3] << 8));
						const DWORD idx = (DWORD)blk[4] | ((DWORD)blk[5] << 8) | ((DWORD)blk[6] << 16) | ((DWORD)blk[7] << 24);
						for (int t = 0; t < 16; ++t)
							a16[t] = (c0 <= c1 && ((idx >> (t * 2)) & 3u) == 3u) ? 0 : 255;
					}
					else if (bc2)
					{
						for (int t = 0; t < 16; ++t)
						{
							const BYTE nib = (BYTE)((blk[t >> 1] >> ((t & 1) * 4)) & 0xF);
							a16[t] = (BYTE)(nib * 17);
						}
					}
					else
					{
						const int a0 = blk[0], a1 = blk[1];
						int pal[8];
						pal[0] = a0; pal[1] = a1;
						if (a0 > a1)
						{
							for (int i = 1; i <= 6; ++i)
								pal[1 + i] = ((7 - i) * a0 + i * a1) / 7;
						}
						else
						{
							for (int i = 1; i <= 4; ++i)
								pal[1 + i] = ((5 - i) * a0 + i * a1) / 5;
							pal[6] = 0;
							pal[7] = 255;
						}
						unsigned long long bits = 0;
						for (int i = 0; i < 6; ++i)
							bits |= (unsigned long long)blk[2 + i] << (8 * i);
						for (int t = 0; t < 16; ++t)
							a16[t] = (BYTE)pal[(bits >> (3 * t)) & 7ull];
					}
					for (int t = 0; t < 16; ++t)
					{
						const UINT x = bx * 4 + (t & 3), y = by * 4 + (t >> 2);
						if (x < w && y < h)
							out[(size_t)y * w + x] = a16[t];
					}
				}
			}
			return true;
		}
		case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
		case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
			for (UINT y = 0; y < h; ++y)
				for (UINT x = 0; x < w; ++x)
					out[(size_t)y * w + x] = p[y * rowPitch + x * 4 + 3];
			return true;
		default:
			return false;
		}
	}

	// 1 ready, 0 unusable, -1 readback in flight.
	int LeafAlphaGet(ID3D11ShaderResourceView* pSRV, const SAlphaMap** ppOut)
	{
		*ppOut = nullptr;
		ID3D11Device* pDev = CGraphicBase::GetDevice();
		ID3D11DeviceContext* pCtx = CGraphicBase::GetContext();
		if (!pSRV || !pDev || !pCtx)
			return 0;
		auto itA = s_leafAlpha.find(pSRV);
		if (itA != s_leafAlpha.end())
		{
			*ppOut = &itA->second;
			return itA->second.ok ? 1 : 0;
		}
		auto itP = s_leafAlphaPending.find(pSRV);
		if (itP != s_leafAlphaPending.end())
		{
			D3D11_MAPPED_SUBRESOURCE mp;
			const HRESULT hr = pCtx->Map(itP->second.stage, 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &mp);
			if (hr == DXGI_ERROR_WAS_STILL_DRAWING)
				return -1;
			SAlphaMap am;
			if (SUCCEEDED(hr))
			{
				am.ok = LeafDecodeAlpha(itP->second.fmt, (const BYTE*)mp.pData, mp.RowPitch, itP->second.w, itP->second.h, am.a);
				am.w = itP->second.w;
				am.h = itP->second.h;
				pCtx->Unmap(itP->second.stage, 0);
			}
			itP->second.stage->Release();
			s_leafAlphaPending.erase(itP);
			auto& slot = s_leafAlpha[pSRV];
			slot = std::move(am);
			*ppOut = &slot;
			return slot.ok ? 1 : 0;
		}
		// Queue a copy of the largest mip <= 128 px wide.
		ID3D11Resource* pRes = nullptr;
		pSRV->GetResource(&pRes);
		ID3D11Texture2D* pTex = nullptr;
		bool bQueued = false;
		if (pRes && SUCCEEDED(pRes->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&pTex)) && pTex)
		{
			D3D11_TEXTURE2D_DESC d;
			pTex->GetDesc(&d);
			const UINT mips = d.MipLevels ? d.MipLevels : 1u;
			UINT mip = 0;
			while (mip + 1 < mips && (d.Width >> mip) > 128u)
				++mip;
			const UINT w = (d.Width >> mip) ? (d.Width >> mip) : 1u;
			const UINT h = (d.Height >> mip) ? (d.Height >> mip) : 1u;
			D3D11_TEXTURE2D_DESC sd = {};
			sd.Width = w;
			sd.Height = h;
			sd.MipLevels = 1;
			sd.ArraySize = 1;
			sd.Format = d.Format;
			sd.SampleDesc.Count = 1;
			sd.Usage = D3D11_USAGE_STAGING;
			sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
			ID3D11Texture2D* pStage = nullptr;
			if (w >= 4 && h >= 4 && d.SampleDesc.Count == 1
				&& SUCCEEDED(pDev->CreateTexture2D(&sd, nullptr, &pStage)) && pStage)
			{
				pCtx->CopySubresourceRegion(pStage, 0, 0, 0, 0, pTex, D3D11CalcSubresource(mip, 0, mips), nullptr);
				SAlphaPending pend;
				pend.stage = pStage;
				pend.fmt = d.Format;
				pend.w = w;
				pend.h = h;
				s_leafAlphaPending[pSRV] = pend;
				bQueued = true;
			}
			pTex->Release();
		}
		if (pRes)
			pRes->Release();
		if (bQueued)
			return -1;
		s_leafAlpha[pSRV] = SAlphaMap();
		return 0;
	}

	bool LeafEnsureMesh()
	{
		if (s_pLeafVB && s_pLeafIB)
			return true;
		ID3D11Device* pDev = CGraphicBase::GetDevice();
		if (!pDev)
			return false;
		// x = 0..1 base -> tip, y = -1/0/+1 across (vegetation_vs builds the leaf).
		TPNTVertex v[7] = {};
		const float ts[3] = { 0.0f, 0.33f, 0.66f };
		for (int i = 0; i < 3; ++i)
		{
			v[i * 2 + 0].position = TPosition(ts[i], -1.0f, 0.0f);
			v[i * 2 + 1].position = TPosition(ts[i], 1.0f, 0.0f);
		}
		v[6].position = TPosition(1.0f, 0.0f, 0.0f);
		for (int i = 0; i < 7; ++i)
		{
			v[i].normal = TNormal(0.0f, 0.0f, 1.0f);
			v[i].texCoord = TTextureCoordinate(0.0f, 0.0f);
		}
		const WORD idx[kLeafIndexCount] = { 0, 1, 2, 2, 1, 3, 2, 3, 4, 4, 3, 5, 4, 5, 6 };
		D3D11_BUFFER_DESC vd = {};
		vd.ByteWidth = sizeof(v);
		vd.Usage = D3D11_USAGE_IMMUTABLE;
		vd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		D3D11_SUBRESOURCE_DATA vdata = { v, 0, 0 };
		D3D11_BUFFER_DESC id = {};
		id.ByteWidth = sizeof(idx);
		id.Usage = D3D11_USAGE_IMMUTABLE;
		id.BindFlags = D3D11_BIND_INDEX_BUFFER;
		D3D11_SUBRESOURCE_DATA idata = { idx, 0, 0 };
		if (FAILED(pDev->CreateBuffer(&vd, &vdata, &s_pLeafVB)) || FAILED(pDev->CreateBuffer(&id, &idata, &s_pLeafIB)))
		{
			if (s_pLeafVB) { s_pLeafVB->Release(); s_pLeafVB = nullptr; }
			if (s_pLeafIB) { s_pLeafIB->Release(); s_pLeafIB = nullptr; }
			return false;
		}
		return true;
	}

	inline unsigned LeafHash(unsigned x)
	{
		x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
		return x;
	}
	inline float LeafRand(unsigned& s)
	{
		s = LeafHash(s + 0x9e3779b9U);
		return (float)(s & 0xFFFFFFu) / 16777215.0f;
	}

	// Build (or keep building) the leaf seeds of a model. Returns the state.
	int LeafBuildModel(CGrannyModel* model)
	{
		ID3D11Buffer* vbKey = model->GetPNTD3DVertexBuffer();
		SLeafModel& lm = s_leafModels[model];
		if (lm.vbKey != vbKey)
		{
			LeafReleaseModel(lm);
			lm.vbKey = vbKey;
			lm.state = 0;
		}
		if (lm.state != 0)
			return lm.state;
		const auto& palette = model->GetMaterialPalette();
		// 1) Every foliage texture alpha must be known (async readback).
		bool bPending = false;
		for (int mi = 0; mi < model->GetMeshCount(); ++mi)
		{
			const CGrannyMesh* mesh = model->GetMeshPointer(mi);
			if (!mesh)
				continue;
			for (auto* g = mesh->GetTriGroupNodeList(CGrannyMaterial::TYPE_BLEND_PNT); g; g = g->pNextTriGroupNode)
			{
				const SAlphaMap* am = nullptr;
				if (LeafAlphaGet(palette.GetMaterialRef(g->mtrlIndex).GetD3DTexture(0), &am) < 0)
					bPending = true;
			}
		}
		if (bPending)
			return 0;

		// 2) CPU copy of the model's vertices / indices.
		const int vtxCount = model->GetRigidVertexCount();
		const int idxCount = model->GetIdxCount();
		if (vtxCount <= 0 || idxCount <= 0)
		{
			lm.state = 3;
			return 3;
		}
		const UINT stride = model->GetLayoutType() == INPUT_LAYOUT_PNT2 ? (UINT)sizeof(TPNT2Vertex) : (UINT)sizeof(TPNTVertex);
		std::vector<BYTE> vtx((size_t)vtxCount * stride + 64, 0);
		std::vector<TIndex> idx((size_t)idxCount + 16, 0);
		{
			CGrannyApiLock lock;
			for (int mi = 0; mi < model->GetMeshCount(); ++mi)
			{
				CGrannyMesh* mesh = model->GetMeshPointer(mi);
				if (!mesh)
					continue;
				mesh->LoadPNTVertices(vtx.data());
				mesh->LoadIndices(idx.data());
			}
		}
		auto Pos = [&](int i) -> const float* { return (const float*)(vtx.data() + (size_t)i * stride); };
		auto UV = [&](int i) -> const float* { return (const float*)(vtx.data() + (size_t)i * stride + 24); };

		// 3) Scatter seeds over the foliage triangles where the card has alpha.
		struct SPending { long long key; std::vector<SLeafRec> recs; };
		std::vector<SPending> all;
		size_t total = 0;
		for (int mi = 0; mi < model->GetMeshCount(); ++mi)
		{
			const CGrannyMesh* mesh = model->GetMeshPointer(mi);
			if (!mesh)
				continue;
			const int vBase = mesh->GetVertexBasePosition();
			for (auto* g = mesh->GetTriGroupNodeList(CGrannyMaterial::TYPE_BLEND_PNT); g; g = g->pNextTriGroupNode)
			{
				const SAlphaMap* am = nullptr;
				if (LeafAlphaGet(palette.GetMaterialRef(g->mtrlIndex).GetD3DTexture(0), &am) != 1 || !am || am->w == 0)
					continue; // unknown format: this group keeps its cards
				SPending pend;
				pend.key = ((long long)mi << 32) | (unsigned)g->idxPos;
				unsigned seed = LeafHash((unsigned)(g->idxPos * 7919 + mi * 104729));
				for (int t = 0; t < g->triCount; ++t)
				{
					const size_t ii = (size_t)g->idxPos + (size_t)t * 3;
					if (ii + 2 >= idx.size())
						break;
					const int i0 = vBase + idx[ii], i1 = vBase + idx[ii + 1], i2 = vBase + idx[ii + 2];
					if (i0 >= vtxCount || i1 >= vtxCount || i2 >= vtxCount)
						continue;
					const float* p0 = Pos(i0); const float* p1 = Pos(i1); const float* p2 = Pos(i2);
					const float e1[3] = { p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2] };
					const float e2[3] = { p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2] };
					float n[3] = { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0] };
					const float n2 = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
					if (n2 < 1e-4f)
						continue;
					const float area = 0.5f * n2;
					n[0] /= n2; n[1] /= n2; n[2] /= n2;
					const float spacing = (std::max)(sqrtf(area) / 7.0f, 4.0f);
					int tries = (int)(area / (spacing * spacing) + 0.5f);
					tries = (std::max)(1, (std::min)(tries, 64));
					const float* t0 = UV(i0); const float* t1 = UV(i1); const float* t2 = UV(i2);
					for (int k = 0; k < tries; ++k)
					{
						float a = LeafRand(seed), b = LeafRand(seed);
						if (a + b > 1.0f) { a = 1.0f - a; b = 1.0f - b; }
						const float c = 1.0f - a - b;
						const float u = t0[0] * c + t1[0] * a + t2[0] * b;
						const float v = t0[1] * c + t1[1] * a + t2[1] * b;
						float fu = u - floorf(u), fv = v - floorf(v);
						const UINT ax = (std::min)((UINT)(fu * am->w), am->w - 1);
						const UINT ay = (std::min)((UINT)(fv * am->h), am->h - 1);
						if (am->a[(size_t)ay * am->w + ax] < 128)
							continue;
						SLeafRec r;
						const float off = (LeafRand(seed) - 0.5f) * spacing * 0.9f; // depth: leaves leave the card plane
						r.px = p0[0] * c + p1[0] * a + p2[0] * b + n[0] * off;
						r.py = p0[1] * c + p1[1] * a + p2[1] * b + n[1] * off;
						r.pz = p0[2] * c + p1[2] * a + p2[2] * b + n[2] * off;
						r.size = spacing * (1.15f + 0.45f * LeafRand(seed));
						const float sgn = (LeafRand(seed) < 0.5f) ? -1.0f : 1.0f;
						// Tilt the card normal randomly (up to ~40 deg) -> every leaf faces its own way.
						float tn[3] = { n[0] * sgn + (LeafRand(seed) - 0.5f) * 1.4f,
							n[1] * sgn + (LeafRand(seed) - 0.5f) * 1.4f,
							n[2] * sgn + (LeafRand(seed) - 0.5f) * 1.4f + 0.25f };
						const float tl = sqrtf(tn[0] * tn[0] + tn[1] * tn[1] + tn[2] * tn[2]);
						r.nx = tn[0] / tl; r.ny = tn[1] / tl; r.nz = tn[2] / tl;
						r.rot = LeafRand(seed) * 6.2831853f;
						r.u = u; r.v = v;
						r.r0 = LeafRand(seed);
						r.r1 = LeafRand(seed);
						pend.recs.push_back(r);
					}
				}
				total += pend.recs.size();
				if (!pend.recs.empty())
					all.push_back(std::move(pend));
			}
		}
		// 4) Keep the budget: thin evenly when a model would exceed it.
		const float keep = (total > kMaxLeavesPerModel) ? (float)kMaxLeavesPerModel / (float)total : 1.0f;
		ID3D11Device* pDev = CGraphicBase::GetDevice();
		for (auto& pend : all)
		{
			std::vector<SLeafRec> recs;
			recs.reserve(pend.recs.size());
			float acc = 0.0f;
			for (const auto& r : pend.recs)
			{
				acc += keep;
				if (acc >= 1.0f) { acc -= 1.0f; recs.push_back(r); }
			}
			if (recs.empty() || !pDev)
				continue;
			SLeafGroup lg;
			D3D11_BUFFER_DESC bd = {};
			bd.ByteWidth = (UINT)(recs.size() * sizeof(SLeafRec));
			bd.Usage = D3D11_USAGE_IMMUTABLE;
			bd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
			bd.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
			bd.StructureByteStride = 16; // read as float4[3] per leaf
			D3D11_SUBRESOURCE_DATA sdat = { recs.data(), 0, 0 };
			if (FAILED(pDev->CreateBuffer(&bd, &sdat, &lg.buf)))
				continue;
			D3D11_SHADER_RESOURCE_VIEW_DESC vd = {};
			vd.Format = DXGI_FORMAT_UNKNOWN;
			vd.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
			vd.Buffer.FirstElement = 0;
			vd.Buffer.NumElements = (UINT)recs.size() * 3;
			if (FAILED(pDev->CreateShaderResourceView(lg.buf, &vd, &lg.srv)))
			{
				lg.buf->Release();
				continue;
			}
			lg.count = (UINT)recs.size();
			lm.groups[pend.key] = lg;
		}
		lm.state = lm.groups.empty() ? 3 : 2;
		return lm.state;
	}
}
#endif

void CVegetationRendererDX11::ReleaseLeaves()
{
#if defined(ATH64_TREE_LEAVES) && ATH64_TREE_LEAVES
	for (auto& m : s_leafModels)
		LeafReleaseModel(m.second);
	s_leafModels.clear();
	for (auto& p : s_leafAlphaPending)
		if (p.second.stage) p.second.stage->Release();
	s_leafAlphaPending.clear();
	s_leafAlpha.clear();
	if (s_pLeafVB) { s_pLeafVB->Release(); s_pLeafVB = nullptr; }
	if (s_pLeafIB) { s_pLeafIB->Release(); s_pLeafIB = nullptr; }
#endif
}

namespace
{
	// Layout of CBTreeWind (vegetation_wind_vs.hlsl, b12).
	struct STreeWindCB
	{
		float wind[4];    // xy = world direction, z = strength, w = time
		float gust[4];    // x = gust, y = turbulence
		float shared[4];  // bend (rad), oscillation (rad), speed (Hz), start height
		float branch1[4]; // bend (rad), oscillation (rad), speed (Hz), turbulence
		float branch2[4];
		float ripple[4];  // amount, speed, shimmer, -
		float tree[4];    // min z, 1 / height
	};
	static_assert(sizeof(STreeWindCB) % 16 == 0, "constant buffer size");

	inline float WindDeg(float degrees) { return degrees * (3.14159265f / 180.0f); }
}

void CVegetationRendererDX11::ReleaseWind()
{
	if (m_pWindCB)
	{
		m_pWindCB->Release();
		m_pWindCB = nullptr;
	}
	m_windTime = -1.0f;
}

// One wind for the whole world: the direction drifts slowly and the gusts follow
// their target with the SpeedTree response time (Fan > Response Times).
void CVegetationRendererDX11::UpdateWindState()
{
	const float t = m_time;
	// F12 Copaci (surface tune target 2): F.y wind direction (x 180 deg), F.z wind speed.
	const float dirBase = SHADERMANAGER.GetSurfaceTune(2, 9) * 3.14159265f;
	const float dirTarget = dirBase + 0.20f * sinf(t * 0.021f) + 0.10f * sinf(t * 0.057f + 1.3f);
	// Slow, gentle gusts (periods 12-30 s): the Modeler's wind never surges.
	float gustTarget = 0.5f + 0.22f * sinf(t * 0.21f) + 0.10f * sinf(t * 0.53f + 1.1f);
	gustTarget = gustTarget < 0.0f ? 0.0f : (gustTarget > 1.0f ? 1.0f : gustTarget);
	const float turbulence = 0.5f + 0.5f * sinf(t * 0.37f) * sinf(t * 0.11f); // slow: no visible surges
	if (m_windTime < 0.0f || t < m_windTime)
	{
		m_windAngle = dirTarget;
		m_windGust = gustTarget;
		m_windTurbulence = turbulence;
		m_windTime = t;
		m_windClock = t;
		return;
	}
	const float dt = (std::min)(t - m_windTime, 0.25f);
	if (dt <= 0.0f)
		return;
	m_windTime = t;
	m_windClock += dt * SHADERMANAGER.GetSurfaceTune(2, 10);
	const float response = (std::max)(SVegetationWindProfile{}.responseTime, 0.05f);
	m_windAngle += (dirTarget - m_windAngle) * (1.0f - expf(-dt / response));
	m_windGust += (gustTarget - m_windGust) * (1.0f - expf(-dt / (response * 0.35f)));
	m_windTurbulence = turbulence;
}

void CVegetationRendererDX11::BindWind(ID3D11DeviceContext* context, const SVegetationTypeDesc& type, bool still)
{
	if (!context)
		return;
	if (!m_pWindCB)
	{
		ID3D11Device* device = CGraphicBase::GetDevice();
		if (!device)
			return;
		D3D11_BUFFER_DESC bd = {};
		bd.ByteWidth = sizeof(STreeWindCB);
		bd.Usage = D3D11_USAGE_DEFAULT;
		bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		if (FAILED(device->CreateBuffer(&bd, nullptr, &m_pWindCB)))
		{
			m_pWindCB = nullptr;
			return;
		}
	}
	const SVegetationWindProfile& w = type.wind;
	STreeWindCB cb = {};
	cb.wind[0] = cosf(m_windAngle);
	cb.wind[1] = sinf(m_windAngle);
	cb.wind[2] = still ? 0.0f : w.strength * m_wind * SHADERMANAGER.GetSurfaceTune(2, 8); // F12 wind strength
	cb.wind[3] = m_windClock;
	cb.gust[0] = m_windGust;
	cb.gust[1] = m_windTurbulence;
	cb.shared[0] = WindDeg(w.shared.bend);
	cb.shared[1] = WindDeg(w.shared.oscillation);
	cb.shared[2] = w.shared.speed;
	cb.shared[3] = w.startHeight;
	const SVegetationGamesWindMotion* branches[2] = { &w.branch1, &w.branch2 };
	float* out[2] = { cb.branch1, cb.branch2 };
	for (int i = 0; i < 2; ++i)
	{
		out[i][0] = WindDeg(branches[i]->bend);
		out[i][1] = WindDeg(branches[i]->oscillation);
		out[i][2] = branches[i]->speed;
		out[i][3] = branches[i]->turbulence;
	}
	cb.ripple[0] = w.rippleAmount * SHADERMANAGER.GetSurfaceTune(2, 11); // F12 leaf flutter
	cb.ripple[1] = w.rippleSpeed;
	cb.ripple[2] = w.rippleShimmer;
	cb.tree[0] = type.minZ;
	cb.tree[1] = 1.0f / (std::max)(type.height, 1.0f);
	context->UpdateSubresource(m_pWindCB, 0, nullptr, &cb, 0, 0);
	context->VSSetConstantBuffers(12, 1, &m_pWindCB);
}

// ---------------------------------------------------------------------------
// v133 impostors
// ---------------------------------------------------------------------------
namespace
{
	const UINT kImpYaw = 16;       // views around the tree
	const UINT kImpPitch = 3;      // 0, 30, 60 degrees above the horizon
	const UINT kImpTile = 256;     // pixels per view
	const UINT kImpMargin = 8;     // gutter against mip bleeding
	const float kImpPitchStep = 0.5235988f;

	struct SImpostorCB
	{
		float bounds[4]; // half size, centre z, yaw views, pitch views
		float pitch[4];  // pitch step, inner tile fraction, centre x, centre y
	};
}

void CVegetationRendererDX11::ReleaseImpostors()
{
	for (auto& it : m_impostors)
		for (int i = 0; i < 2; ++i)
		{
			if (it.second.srv[i]) it.second.srv[i]->Release();
			if (it.second.tex[i]) it.second.tex[i]->Release();
		}
	m_impostors.clear();
	if (m_pImpostorVB) { m_pImpostorVB->Release(); m_pImpostorVB = nullptr; }
	if (m_pImpostorCB) { m_pImpostorCB->Release(); m_pImpostorCB = nullptr; }
}

bool CVegetationRendererDX11::BakeImpostor(CVegetationManager& manager, int typeIndex, SImpostor& imp)
{
	int modelLod = 0;
	CGrannyModel* model = manager.GetTypeModel(typeIndex, 0, &modelLod);
	if (!model || model->GetLayoutType() != INPUT_LAYOUT_PNTW || !model->GetPNTD3DVertexBuffer() || !model->GetD3DIndexBuffer())
		return false; // not loaded yet: try again later
	float bounds[6];
	if (!model->GetWindTreeBounds(bounds))
	{
		imp.failed = true;
		return false;
	}
	ID3D11Device* device = SHADERMANAGER.GetDevice();
	ID3D11DeviceContext* ctx = SHADERMANAGER.GetActiveContext();
	if (!device || !ctx || !SHADERMANAGER.IsShaderValid(SHADER_VEGETATION_IMPOSTOR_BAKE) || !SHADERMANAGER.IsShaderValid(SHADER_VEGETATION_IMPOSTOR))
	{
		imp.failed = true;
		return false;
	}

	const UINT W = kImpYaw * kImpTile, H = kImpPitch * kImpTile;
	ID3D11RenderTargetView* rtv[2] = {};
	ID3D11Texture2D* depthTex = nullptr;
	ID3D11DepthStencilView* dsv = nullptr;
	bool ok = true;
	for (int i = 0; ok && i < 2; ++i)
	{
		D3D11_TEXTURE2D_DESC td = {};
		td.Width = W;
		td.Height = H;
		td.MipLevels = 0; // full chain
		td.ArraySize = 1;
		td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		td.SampleDesc.Count = 1;
		td.Usage = D3D11_USAGE_DEFAULT;
		td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
		td.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
		ok = SUCCEEDED(device->CreateTexture2D(&td, nullptr, &imp.tex[i]))
			&& SUCCEEDED(device->CreateShaderResourceView(imp.tex[i], nullptr, &imp.srv[i]));
		if (ok)
		{
			D3D11_RENDER_TARGET_VIEW_DESC rd = {};
			rd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			rd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
			rd.Texture2D.MipSlice = 0;
			ok = SUCCEEDED(device->CreateRenderTargetView(imp.tex[i], &rd, &rtv[i]));
		}
	}
	if (ok)
	{
		D3D11_TEXTURE2D_DESC dd = {};
		dd.Width = W;
		dd.Height = H;
		dd.MipLevels = 1;
		dd.ArraySize = 1;
		dd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
		dd.SampleDesc.Count = 1;
		dd.Usage = D3D11_USAGE_DEFAULT;
		dd.BindFlags = D3D11_BIND_DEPTH_STENCIL;
		ok = SUCCEEDED(device->CreateTexture2D(&dd, nullptr, &depthTex))
			&& SUCCEEDED(device->CreateDepthStencilView(depthTex, nullptr, &dsv));
	}
	if (ok && !m_pImpostorVB)
	{
		const float corners[8] = { 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f };
		D3D11_BUFFER_DESC bd = {};
		bd.ByteWidth = sizeof(corners);
		bd.Usage = D3D11_USAGE_IMMUTABLE;
		bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		D3D11_SUBRESOURCE_DATA init = { corners, 0, 0 };
		ok = SUCCEEDED(device->CreateBuffer(&bd, &init, &m_pImpostorVB));
	}
	if (ok && !m_pImpostorCB)
	{
		D3D11_BUFFER_DESC bd = {};
		bd.ByteWidth = sizeof(SImpostorCB);
		bd.Usage = D3D11_USAGE_DYNAMIC;
		bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		ok = SUCCEEDED(device->CreateBuffer(&bd, nullptr, &m_pImpostorCB));
	}
	if (!ok)
	{
		for (int i = 0; i < 2; ++i)
		{
			if (rtv[i]) rtv[i]->Release();
			if (imp.srv[i]) { imp.srv[i]->Release(); imp.srv[i] = nullptr; }
			if (imp.tex[i]) { imp.tex[i]->Release(); imp.tex[i] = nullptr; }
		}
		if (dsv) dsv->Release();
		if (depthTex) depthTex->Release();
		imp.failed = true;
		TraceError("Vegetation: impostor atlas for type %d could not be created", typeIndex);
		return false;
	}

	imp.cx = 0.5f * (bounds[0] + bounds[3]);
	imp.cy = 0.5f * (bounds[1] + bounds[4]);
	imp.cz = 0.5f * (bounds[2] + bounds[5]);
	const float hx = 0.5f * (bounds[3] - bounds[0]), hy = 0.5f * (bounds[4] - bounds[1]), hz = 0.5f * (bounds[5] - bounds[2]);
	const float S = sqrtf(hx * hx + hy * hy + hz * hz) * 1.02f;
	imp.halfSize = S;

	// Save what the frame had bound.
	ID3D11RenderTargetView* savedRTV[2] = {};
	ID3D11DepthStencilView* savedDSV = nullptr;
	ctx->OMGetRenderTargets(2, savedRTV, &savedDSV);
	UINT vpCount = 1;
	D3D11_VIEWPORT savedVP = {};
	ctx->RSGetViewports(&vpCount, &savedVP);
	const Matrix savedView = SHADERMANAGER.GetTransformMatrix(MATRIX_VIEW);
	const Matrix savedProj = SHADERMANAGER.GetTransformMatrix(MATRIX_PROJECTION);

	const float clearAlbedo[4] = { 0.16f, 0.20f, 0.11f, 0.0f }; // leaf-ish colour under alpha 0 (no dark mip fringe)
	const float clearNormal[4] = { 0.5f, 0.5f, 1.0f, 0.0f };
	ctx->ClearRenderTargetView(rtv[0], clearAlbedo);
	ctx->ClearRenderTargetView(rtv[1], clearNormal);
	ctx->ClearDepthStencilView(dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
	ctx->OMSetRenderTargets(2, rtv, dsv);

	SHADERMANAGER.PushState();
	SHADERMANAGER.BeginVegetationImpostorBake();
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSU, ADDRESS_WRAP);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSV, ADDRESS_WRAP);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MINFILTER, FILTER_LINEAR);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MAGFILTER, FILTER_LINEAR);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MIPFILTER, FILTER_LINEAR);
	SHADERMANAGER.SetVertexBuffer(0, model->GetPNTD3DVertexBuffer(), (UINT)sizeof(TPNTWPackedVertex), 0);
	SHADERMANAGER.SetIndexBuffer(model->GetD3DIndexBuffer(), model->GetIndexFormat(), 0);
	Matrix identity;
	MatrixIdentity(&identity);
	const auto& palette = model->GetMaterialPalette();
	const int maxMeshLod = model->GetMaxMeshLod();
	for (UINT row = 0; row < kImpPitch; ++row)
	{
		for (UINT k = 0; k < kImpYaw; ++k)
		{
			const float a = (float)k * 6.2831853f / (float)kImpYaw;
			const float p = (float)row * kImpPitchStep;
			const float sa = sinf(a), ca = cosf(a), sp = sinf(p), cp = cosf(p);
			const float dir[3] = { ca * cp, sa * cp, sp };
			const float up[3] = { -ca * sp, -sa * sp, cp };
			const float right[3] = { sa, -ca, 0.0f };
			const float fwd[3] = { -dir[0], -dir[1], -dir[2] };
			const float dist = S * 3.0f;
			const float eye[3] = { imp.cx + dir[0] * dist, imp.cy + dir[1] * dist, imp.cz + dir[2] * dist };
			Matrix V;
			MatrixIdentity(&V);
			V._11 = right[0]; V._12 = up[0]; V._13 = fwd[0];
			V._21 = right[1]; V._22 = up[1]; V._23 = fwd[1];
			V._31 = right[2]; V._32 = up[2]; V._33 = fwd[2];
			V._41 = -(right[0] * eye[0] + right[1] * eye[1] + right[2] * eye[2]);
			V._42 = -(up[0] * eye[0] + up[1] * eye[1] + up[2] * eye[2]);
			V._43 = -(fwd[0] * eye[0] + fwd[1] * eye[1] + fwd[2] * eye[2]);
			const float zn = S * 0.5f, zf = S * 5.5f;
			Matrix P;
			MatrixIdentity(&P);
			P._11 = 1.0f / S;
			P._22 = 1.0f / S;
			P._33 = 1.0f / (zf - zn);
			P._43 = -zn / (zf - zn);
			P._44 = 1.0f;
			SHADERMANAGER.SetViewProjection(&V, &P);
			SHADERMANAGER.SetWorldMatrix(&identity);
			D3D11_VIEWPORT vp = {};
			vp.TopLeftX = (float)(k * kImpTile + kImpMargin);
			vp.TopLeftY = (float)(row * kImpTile + kImpMargin);
			vp.Width = (float)(kImpTile - 2 * kImpMargin);
			vp.Height = (float)(kImpTile - 2 * kImpMargin);
			vp.MinDepth = 0.0f;
			vp.MaxDepth = 1.0f;
			ctx->RSSetViewports(1, &vp);
			for (int meshIndex = 0; meshIndex < model->GetMeshCount(); ++meshIndex)
			{
				if (maxMeshLod >= 0 && model->GetMeshLodLevel(meshIndex) != 0)
					continue;
				const auto* mesh = model->GetMeshPointer(meshIndex);
				for (const auto kind : { CGrannyMaterial::TYPE_DIFFUSE_PNT, CGrannyMaterial::TYPE_BLEND_PNT })
				{
					for (auto* group = mesh->GetTriGroupNodeList(kind); group; group = group->pNextTriGroupNode)
					{
						const auto& material = palette.GetMaterialRef(group->mtrlIndex);
						auto* diffuse = material.GetD3DTexture(0);
						if (!diffuse || group->triCount <= 0)
							continue;
						const bool foliage = kind == CGrannyMaterial::TYPE_BLEND_PNT
							|| (group->windFlags & 1) != 0 || material.IsTwoSided();
						SHADERMANAGER.SetShaderResource(0, diffuse);
						SHADERMANAGER.SetMaterialParams(0.30f, foliage ? 1.0f : 0.0f, 0.0f, 0.0f);
						SHADERMANAGER.CommitChanges();
						SHADERMANAGER.DrawIndexedInstanced(TOPOLOGY_TRIANGLELIST, group->triCount * 3, 1,
							group->idxPos, mesh->GetVertexBasePosition());
					}
				}
			}
		}
	}
	SHADERMANAGER.PopState();

	SHADERMANAGER.SetViewProjection(&savedView, &savedProj);
	ctx->OMSetRenderTargets(2, savedRTV, savedDSV);
	ctx->RSSetViewports(1, &savedVP);
	for (int i = 0; i < 2; ++i)
		if (savedRTV[i])
			savedRTV[i]->Release();
	if (savedDSV)
		savedDSV->Release();
	for (int i = 0; i < 2; ++i)
		rtv[i]->Release();
	dsv->Release();
	depthTex->Release();
	ctx->GenerateMips(imp.srv[0]);
	ctx->GenerateMips(imp.srv[1]);
	imp.ready = true;
	Tracef("Vegetation: impostor atlas baked for type %d (%ux%u, half size %.0f)\n", typeIndex, W, H, S);
	return true;
}

void CVegetationRendererDX11::RenderPass(CVegetationManager& manager, EVegetationPass pass, int cascadeIndex)
{
	if (!VTFMANAGER.IsInitialized())
		return;
	// v133: bake missing impostors (at most one per frame) before this pass binds anything.
	if (pass == VEG_PASS_MAIN)
	{
		for (int typeIndex = 0; typeIndex < manager.GetBucketTypeCount(); ++typeIndex)
		{
			const auto* t = manager.GetType(typeIndex);
			if (!t || t->isGrass)
				continue;
			int ml = 0;
			CGrannyModel* m = manager.GetTypeModel(typeIndex, 0, &ml);
			if (!m || m->GetLayoutType() != INPUT_LAYOUT_PNTW)
				continue;
			SImpostor& imp = m_impostors[typeIndex];
			if (!imp.ready && !imp.failed)
			{
				BakeImpostor(manager, typeIndex, imp);
				break;
			}
		}
	}
	const bool shadow = pass == VEG_PASS_SHADOW;
	const float normalStrength = shadow ? 0.0f : Frustum::Instance().fTreeNormalStrength;
	SHADERMANAGER.PushState();
	SHADERMANAGER.BeginVegetation();
	bool windShader = false; // ATH64: SHADER_VEGETATION_WIND bound (SpeedTree wind trees)
	UpdateWindState();
	auto* context = SHADERMANAGER.GetActiveContext();
	if (!context)
	{
		SHADERMANAGER.PopState();
		return;
	}
    auto logRenderedTree = [pass](const std::string& path, int lod, unsigned instances)
    {
        if (pass != VEG_PASS_MAIN || path.empty() || !instances)
            return;
        // v133: integer key (was a string built on every draw call, every frame).
        static std::unordered_set<unsigned long long> logged;
        if (!logged.insert(((unsigned long long)(uintptr_t)&path << 4) ^ (unsigned)lod).second)
            return;
        char logPath[MAX_PATH];
        ClientPath_MakeUnderRoot(CLIENT_LOG_PATH("trees_rendered.txt"), logPath, sizeof(logPath));
        if (auto* file = std::fopen(logPath, logged.size() == 1 ? "w" : "a"))
        {
            const auto slash = path.find_last_of("/\\");
            const char* name = path.c_str() + (slash == std::string::npos ? 0 : slash + 1);
            std::fprintf(file, "%s | path=%s | LOD=%d | first batch=%u\n",
                name, path.c_str(), lod, instances);
            std::fclose(file);
        }
    };
	const char* const mapSuffixes[] = {"_orm.dds", "_h.dds"};
	// Read back the live slots once per material and graphics level, after CommitChanges.
	auto logDrawMaps = [&](CGraphicImage* image, ID3D11ShaderResourceView* const* expected, bool foliage)
	{
		if (shadow || !image)
			return;
		// v133: integer key (was a string built on every draw call, every frame).
		static std::unordered_set<unsigned long long> logged;
		const float quality = SHADERMANAGER.GetGraphicsQuality();
		unsigned qBits = 0, nBits = 0;
		memcpy(&qBits, &quality, 4);
		memcpy(&nBits, &normalStrength, 4);
		const unsigned long long key = ((unsigned long long)(uintptr_t)image * 0x9E3779B97F4A7C15ull)
			^ ((unsigned long long)qBits << 1) ^ ((unsigned long long)nBits << 33) ^ (foliage ? 1ull : 0ull);
		if (!logged.insert(key).second)
			return;

		ID3D11ShaderResourceView* actual[_countof(mapSuffixes)] = {};
		ID3D11ShaderResourceView* normal = nullptr;
		ID3D11ShaderResourceView* displacement = nullptr;
		context->PSGetShaderResources(12, _countof(actual), actual);
		context->PSGetShaderResources(6, 1, &normal);
		context->VSGetShaderResources(7, 1, &displacement);
		char path[MAX_PATH];
		ClientPath_MakeUnderRoot(CLIENT_LOG_PATH("surface_maps_separate.txt"), path, sizeof(path));
		if (auto* file = std::fopen(path, "a"))
		{
			std::fprintf(file, "[Tree draw] quality=%.2f normalStrength=%.2f normal=%s | %s",
				quality, normalStrength, normal ? "bound" : "off", image->GetFileName());
			for (size_t i = 0; i < _countof(actual); ++i)
			{
				auto* bound = actual[i];
				std::fprintf(file, " | %s:%s", mapSuffixes[i],
					bound == expected[i] ? (bound ? "bound" : "fallback") : "slot mismatch");
			}
			std::fprintf(file, " | height VS:%s\n", displacement == expected[1] ? (displacement ? "bound" : "fallback") : "slot mismatch");
			std::fclose(file);
		}
		for (auto* srv : actual)
			if (srv)
				srv->Release();
		if (normal)
			normal->Release();
		if (displacement)
			displacement->Release();
	};
	ID3D11ShaderResourceView* previousMaps[_countof(mapSuffixes)] = {};
	context->PSGetShaderResources(12, _countof(previousMaps), previousMaps);
	ID3D11ShaderResourceView* previousDisplacement = nullptr;
	context->VSGetShaderResources(7, 1, &previousDisplacement);
	SHADERMANAGER.SetCharacterShadowPass(shadow);
	SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
	SHADERMANAGER.SetTime(m_time, 0.0f);
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSU, ADDRESS_WRAP);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSV, ADDRESS_WRAP);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MINFILTER, FILTER_ANISOTROPIC);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MAXANISOTROPY, 8);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MAGFILTER, FILTER_LINEAR);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MIPFILTER, FILTER_LINEAR);

	for (int typeIndex = 0; typeIndex < manager.GetBucketTypeCount(); ++typeIndex)
	{
		const auto* type = manager.GetType(typeIndex);
		if (!type || type->isGrass)
			continue;

		for (int lod = 0; lod < VEG_LOD_COUNT; ++lod)
		{
#ifdef ENABLE_CSM_STABLE_CASTERS
			const auto& bucket = shadow ? manager.GetShadowBucket(typeIndex, lod) : manager.GetBucket(typeIndex, lod);
#else
			const auto& bucket = manager.GetBucket(typeIndex, lod);
#endif
			if (bucket.empty())
				continue;
			int modelLod = 0;
			auto* model = manager.GetTypeModel(typeIndex, (std::min)(lod, int(VEG_LOD_2)), &modelLod);
			if (!model || !model->GetPNTD3DVertexBuffer() || !model->GetD3DIndexBuffer())
				continue;

			// ATH64: SpeedTree wind trees (PNTW): own vertex format/shader, 32-bit
			// indices, and their LODs are meshes "LOD0..n" of the same model.
			const bool windTree = model->GetLayoutType() == INPUT_LAYOUT_PNTW;
			const UINT stride = windTree ? (UINT)sizeof(TPNTWPackedVertex)
				: (model->GetLayoutType() == INPUT_LAYOUT_PNT2 ? (UINT)sizeof(TPNT2Vertex) : (UINT)sizeof(TPNTVertex));
			const int maxMeshLod = windTree ? model->GetMaxMeshLod() : -1;
			int meshLod = maxMeshLod >= 0 ? (std::min)(lod, maxMeshLod) : -1;
			// v133: wind-tree shadows use a lower LOD (the shadow map cannot show
			// the LOD0 detail anyway): near cascades one step down, far ones the lowest.
			if (shadow && meshLod >= 0)
				meshLod = (std::min)(maxMeshLod, cascadeIndex >= 2 ? maxMeshLod : meshLod + 1);
			if (windTree != windShader)
			{
				if (windTree)
					SHADERMANAGER.BeginVegetationWind();
				else
					SHADERMANAGER.BeginVegetation();
				windShader = windTree;
			}
			SHADERMANAGER.SetVertexBuffer(0, model->GetPNTD3DVertexBuffer(), stride, 0);
			SHADERMANAGER.SetIndexBuffer(model->GetD3DIndexBuffer(), model->GetIndexFormat(), 0);
			// v128: Far / Big shadow cascades (re-baked only now and then) use
			// the rest pose: a re-bake can no longer make distant tree shadows
			// jump to a different wind pose. Mid (C1) keeps the live wind.
			const bool staticShadow = shadow && cascadeIndex >= 2;
			SHADERMANAGER.SetEmissiveColor(type->minZ, 1.0f / type->height, staticShadow ? 0.0f : m_wind);
			if (windTree)
				BindWind(context, *type, staticShadow);
#if defined(ATH64_TREE_LEAVES) && ATH64_TREE_LEAVES
			// v128: nearest trees draw procedural 3D leaves instead of cards.
			SLeafModel* pLeafModel = nullptr;
			if (!type->preserveExportedFoliage && !shadow && pass == VEG_PASS_MAIN && lod == 0
				&& LeafEnsureMesh() && LeafBuildModel(model) == 2)
				pLeafModel = &s_leafModels[model];
#endif
			for (size_t first = 0; first < bucket.size(); first += VEG_MAX_INSTANCES_PER_DRAW)
			{
				VTFMANAGER.BeginBatch();
				const auto end = (std::min)(bucket.size(), first + VEG_MAX_INSTANCES_PER_DRAW);
				for (size_t i = first; i < end; ++i)
				{
					const auto* instance = manager.GetInstance(bucket[i]);
					if (!instance || !(instance->flags & VEG_INST_ALIVE) || (instance->flags & VEG_INST_PARKED))
						continue;
					// v133: Hi-Z occluded trees are left out of the camera pass only.
					if (pass == VEG_PASS_MAIN && (instance->flags & VEG_INST_OCCLUDED))
						continue;
					const float angle = instance->yaw * (3.14159265f / 180.f);
					const float scale = instance->scale * type->modelScale;
					const float c = cosf(angle) * scale;
					const float s = sinf(angle) * scale;
					Matrix matrix(c, s, 0, instance->windPhase, -s, c, 0, 0,
						0, 0, scale, 0, instance->x, instance->y, instance->z + type->zOffset, 1);
					VTFMANAGER.AddInstance(&matrix);
				}
				if (!VTFMANAGER.GetInstanceCount() || !VTFMANAGER.CommitAndBind(8))
					continue;
				// v133: far wind trees in the camera pass -> one impostor quad each.
				if (windTree && pass == VEG_PASS_MAIN && lod == VEG_LOD_3 && m_pImpostorVB && m_pImpostorCB)
				{
					auto itImp = m_impostors.find(typeIndex);
					if (itImp != m_impostors.end() && itImp->second.ready)
					{
						const SImpostor& imp = itImp->second;
						D3D11_MAPPED_SUBRESOURCE mappedImp;
						if (SUCCEEDED(context->Map(m_pImpostorCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedImp)))
						{
							SImpostorCB icb = {
								{ imp.halfSize, imp.cz, (float)kImpYaw, (float)kImpPitch },
								{ kImpPitchStep, (float)(kImpTile - 2 * kImpMargin) / (float)kImpTile, imp.cx, imp.cy } };
							memcpy(mappedImp.pData, &icb, sizeof(icb));
							context->Unmap(m_pImpostorCB, 0);
							SHADERMANAGER.BeginVegetationImpostor();
							context->VSSetConstantBuffers(13, 1, &m_pImpostorCB);
							SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
							SHADERMANAGER.SetVertexBuffer(0, m_pImpostorVB, (UINT)(sizeof(float) * 2), 0);
							SHADERMANAGER.SetShaderResource(0, imp.srv[0]);
							SHADERMANAGER.SetShaderResourceNullable(6, imp.srv[1]);
							ID3D11ShaderResourceView* noMaps[2] = {};
							context->PSSetShaderResources(12, 2, noMaps);
							// formatFlags 8 = exported foliage (alpha as authored), normal strength 1.
							SHADERMANAGER.SetTerrainVisualParams(8.0f, 1.0f, 1.0f, 1.0f);
							SHADERMANAGER.SetMaterialParams(0.30f, 1.0f, 1.0f, 0.0f);
							SHADERMANAGER.CommitChanges();
							SHADERMANAGER.DrawInstanced(TOPOLOGY_TRIANGLESTRIP, 4, VTFMANAGER.GetInstanceCount(), 0, 0);
							ID3D11Buffer* nullCB = nullptr;
							context->VSSetConstantBuffers(13, 1, &nullCB);
							// Back to the mesh state the rest of the loop expects.
							SHADERMANAGER.BeginVegetationWind();
							BindWind(context, *type, staticShadow);
							SHADERMANAGER.SetVertexBuffer(0, model->GetPNTD3DVertexBuffer(), stride, 0);
							SHADERMANAGER.SetIndexBuffer(model->GetD3DIndexBuffer(), model->GetIndexFormat(), 0);
							VTFMANAGER.Unbind(8);
							continue;
						}
					}
				}
				const auto& palette = model->GetMaterialPalette();
				for (int meshIndex = 0; meshIndex < model->GetMeshCount(); ++meshIndex)
				{
					if (meshLod >= 0 && model->GetMeshLodLevel(meshIndex) != meshLod)
						continue;
					const auto* mesh = model->GetMeshPointer(meshIndex);
					for (const auto kind : {CGrannyMaterial::TYPE_DIFFUSE_PNT, CGrannyMaterial::TYPE_BLEND_PNT})
					{
						for (auto* group = mesh->GetTriGroupNodeList(kind); group; group = group->pNextTriGroupNode)
						{
							const auto& material = palette.GetMaterialRef(group->mtrlIndex);
							auto* diffuse = material.GetD3DTexture(0);
							if (!diffuse)
								continue;
							// Wind trees: leaf / frond / two-sided groups from the SpeedTree
							// vertex flags (no separate opacity map in the export).
							const bool foliage = kind == CGrannyMaterial::TYPE_BLEND_PNT
								|| (windTree && ((group->windFlags & 1) != 0 || material.IsTwoSided()));
							// v133: closed SpeedTree bark is one-sided (winding checked at load);
							// leaves, fronds, shadows and the old trees stay two-sided.
							{
								const int barkCull = (windTree && !foliage && !shadow) ? model->GetWindBarkCull() : 0;
								SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE,
									barkCull == 1 ? CULL_FRONT : barkCull == 2 ? CULL_BACK : CULL_NONE);
							}
							auto* image = material.GetImagePointer(0);
							auto* normal = normalStrength > 0.0f ? GetMaterialMap(image, "_n.dds") : nullptr;
							D3D11_SHADER_RESOURCE_VIEW_DESC colorDesc = {}, normalDesc = {};
							diffuse->GetDesc(&colorDesc);
							if (normal)
								normal->GetDesc(&normalDesc);
							const bool srgb = colorDesc.Format == DXGI_FORMAT_BC1_UNORM_SRGB
								|| colorDesc.Format == DXGI_FORMAT_BC2_UNORM_SRGB || colorDesc.Format == DXGI_FORMAT_BC3_UNORM_SRGB
								|| colorDesc.Format == DXGI_FORMAT_BC7_UNORM_SRGB || colorDesc.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB
								|| colorDesc.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
							const unsigned formatFlags = (normalDesc.Format == DXGI_FORMAT_BC5_UNORM ? 1u : 0u)
								| (srgb ? 2u : 0u) | (normalDesc.Format == DXGI_FORMAT_BC5_SNORM ? 4u : 0u)
								| (type->preserveExportedFoliage ? 8u : 0u);
							SHADERMANAGER.SetTerrainVisualParams(static_cast<float>(formatFlags), normalStrength, 1.0f, 1.0f);

							ID3D11ShaderResourceView* maps[_countof(mapSuffixes)] = {};
							for (size_t i = 0; i < _countof(maps); ++i)
								if (!shadow || i == 1)
									maps[i] = GetMaterialMap(image, mapSuffixes[i]);
							context->PSSetShaderResources(12, _countof(maps), maps);
							// v132: SpeedTree bark without a _h map: the bark colour (red channel)
							// drives the F12 Height displacement, so the trunk still gets relief.
							SHADERMANAGER.SetVertexShaderResource(7, maps[1] ? maps[1] : ((windTree && !foliage) ? diffuse : nullptr));
#if defined(ATH64_TREE_LEAVES) && ATH64_TREE_LEAVES
							if (foliage && pLeafModel)
							{
								auto itLeaf = pLeafModel->groups.find(((long long)meshIndex << 32) | (unsigned)group->idxPos);
								if (itLeaf != pLeafModel->groups.end() && itLeaf->second.count > 0)
								{
									const SLeafGroup& lg = itLeaf->second;
									SHADERMANAGER.SetShaderResource(0, diffuse);
									SHADERMANAGER.SetShaderResourceNullable(6, normal);
									SHADERMANAGER.SetVertexBuffer(0, s_pLeafVB, sizeof(TPNTVertex), 0);
									SHADERMANAGER.SetIndexBuffer(s_pLeafIB, DXGI_FORMAT_R16_UINT, 0);
									SHADERMANAGER.SetVertexShaderResource(9, lg.srv);
									// w = 1: geometric leaf mode, z = leaves per tree.
									SHADERMANAGER.SetMaterialParams(0.35f, 1.0f, (float)lg.count, 1.0f);
									SHADERMANAGER.CommitChanges();
									logDrawMaps(image, maps, foliage);
									logRenderedTree(type->lodMesh[modelLod], lod, VTFMANAGER.GetInstanceCount());
									SHADERMANAGER.DrawIndexedInstanced(TOPOLOGY_TRIANGLELIST, kLeafIndexCount,
										VTFMANAGER.GetInstanceCount() * lg.count, 0, 0, 0);
									SHADERMANAGER.SetVertexBuffer(0, model->GetPNTD3DVertexBuffer(), stride, 0);
									SHADERMANAGER.SetIndexBuffer(model->GetD3DIndexBuffer(), model->GetIndexFormat(), 0);
									continue;
								}
							}
#endif
							SHADERMANAGER.SetShaderResource(0, diffuse);
							SHADERMANAGER.SetShaderResourceNullable(6, normal);
							SHADERMANAGER.SetMaterialParams(type->preserveExportedFoliage ? 0.30f : 0.35f, foliage ? 1.f : 0.f,
								normal ? normalStrength : 0.f, 0.f);
							SHADERMANAGER.CommitChanges();
							logDrawMaps(image, maps, foliage);
							if (group->triCount > 0)
								logRenderedTree(type->lodMesh[modelLod], lod, VTFMANAGER.GetInstanceCount());
							SHADERMANAGER.DrawIndexedInstanced(TOPOLOGY_TRIANGLELIST, group->triCount * 3,
								VTFMANAGER.GetInstanceCount(), group->idxPos, mesh->GetVertexBasePosition());
						}
					}
				}
				VTFMANAGER.Unbind(8);
			}
		}
	}
	SHADERMANAGER.SetShaderResourceNullable(6, nullptr);
	if (windShader)
	{
		ID3D11Buffer* nullCB = nullptr;
		context->VSSetConstantBuffers(12, 1, &nullCB);
	}
	context->PSSetShaderResources(12, _countof(previousMaps), previousMaps);
	for (auto* srv : previousMaps)
		if (srv)
			srv->Release();
	SHADERMANAGER.SetVertexShaderResource(7, previousDisplacement);
	if (previousDisplacement)
		previousDisplacement->Release();
#if defined(ATH64_TREE_LEAVES) && ATH64_TREE_LEAVES
	SHADERMANAGER.SetVertexShaderResource(9, nullptr);
#endif
	SHADERMANAGER.PopState();
}
#endif
