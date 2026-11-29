#include "StdAfx.h"

#ifdef AET2_CUSTOM_VEGETATION

#include "VegetationManager.h"
#include "VegetationRendererDX11.h"
#include "../eterPack/EterPackManager.h"
#include "../eterLib/ResourceManager.h"
#include "../eterGrnLib/Thing.h"
#include "../eterGrnLib/Model.h"
#include "../eterBase/CRC32.h"
#include "../SphereLib/frustum.h"
#include "../eterLib/Camera.h"
#include "../eterLib/ShaderManager.h"
#include "../eterLib/ShaderManager.h"
#include "../EterBase/Filename.h"
#include "../EterBase/ClientPath.h"
#include <cstdio>
#include <sstream>
#include <json.hpp>
#include <random>
#include <cmath>
#include <algorithm>

namespace
{
	uint64_t ChunkKey(int cx, int cy)
	{
		return (uint64_t(uint32_t(cx)) << 32) | uint32_t(cy);
	}

	float Rand01(std::mt19937& rng)
	{
		return std::uniform_real_distribution<float>(0.0f, 1.0f)(rng);
	}

	bool ReadPackText(const char* path, std::string& out)
	{
		CMappedFile file;
		LPCVOID pvData = nullptr;
		if (!CEterPackManager::Instance().Get(file, path, &pvData, __FUNCTION__))
			return false;
		out.assign(static_cast<const char*>(pvData), file.Size());
		return true;
	}

	// ATH64: "speedtree_wind": { "strength", "response_time", "start_height",
	//   "shared"/"branch1"/"branch2": { "bend", "oscillation", "speed", "turbulence" },
	//   "ripple": { "amount", "speed", "shimmer" } } - values as in the SpeedTree Fan object.
	void ParseGamesWind(const nlohmann::json& j, SVegetationWindProfile& w)
	{
		if (!j.contains("speedtree_wind") || !j["speedtree_wind"].is_object())
			return;
		const auto& g = j["speedtree_wind"];
		w.strength = g.value("strength", w.strength);
		w.responseTime = g.value("response_time", w.responseTime);
		w.startHeight = g.value("start_height", w.startHeight);
		auto motion = [&g](const char* key, SVegetationGamesWindMotion& m)
		{
			if (!g.contains(key) || !g[key].is_object())
				return;
			const auto& o = g[key];
			m.bend = o.value("bend", m.bend);
			m.oscillation = o.value("oscillation", m.oscillation);
			m.speed = o.value("speed", m.speed);
			m.turbulence = o.value("turbulence", m.turbulence);
		};
		motion("shared", w.shared);
		motion("branch1", w.branch1);
		motion("branch2", w.branch2);
		if (g.contains("ripple") && g["ripple"].is_object())
		{
			const auto& r = g["ripple"];
			w.rippleAmount = r.value("amount", w.rippleAmount);
			w.rippleSpeed = r.value("speed", w.rippleSpeed);
			w.rippleShimmer = r.value("shimmer", w.rippleShimmer);
		}
	}
}

// ATH64: first line of logs/vegetation_trees.txt - was types.json found in the packs?
static std::string s_vegCatalogStatus = "types.json: not loaded yet";

CVegetationManager::CVegetationManager() = default;

CVegetationManager::~CVegetationManager()
{
	Shutdown();
}

bool CVegetationManager::Initialize()
{
	if (m_bInitialized)
		return true;

	m_pRenderer = std::make_unique<CVegetationRendererDX11>();
	ID3D11Device* pDev = CGraphicBase::GetDevice();
	if (pDev)
	{
		if (!m_pRenderer->Initialize(pDev))
			TraceError("CVegetationManager: renderer init failed (will retry on render)");
	}

	LoadTypeCatalog();
	m_bInitialized = true;
	Tracef("CVegetationManager: initialized (%u types, %u migrated CRCs)\n",
		(unsigned)m_types.size(), (unsigned)m_migratedCrc.size());
	return true;
}

void CVegetationManager::Shutdown()
{
	Clear();
	for (TypeGpu& g : m_typeGpu)
	{
		for (int i = 0; i < 3; ++i)
		{
			if (g.thing[i])
			{
				g.thing[i]->Release();
				g.thing[i] = nullptr;
			}
			g.model[i] = nullptr;
		}
	}
	m_typeGpu.clear();
	m_types.clear();
	m_crcToType.clear();
	m_idToType.clear();
	m_migratedCrc.clear();
	m_biomes.clear();
	m_biomeById.clear();
	if (m_pRenderer)
		m_pRenderer->Shutdown();
	m_pRenderer.reset();
	m_bInitialized = false;
}

uint32_t CVegetationManager::HashCrcFromName(const char* name) const
{
	if (!name || !name[0])
		return 0;
	return GetCRC32(name, (int)strlen(name));
}

bool CVegetationManager::LoadTypeCatalog(const char* c_szPath)
{
	// Primary catalog + any biome type fragments under environment/vegetation/
	m_types.clear();
	m_crcToType.clear();
	m_idToType.clear();
	m_migratedCrc.clear();
	m_typeGpu.clear();

	// Root pack (vegetation/types.json); the old d:/ymir work/environment path still works.
	bool catalogLoaded = LoadTypeFile(c_szPath);
	if (!catalogLoaded && LoadTypeFile("d:/ymir work/environment/vegetation/types.json"))
	{
		catalogLoaded = true;
		c_szPath = "d:/ymir work/environment/vegetation/types.json";
	}
	s_vegCatalogStatus = std::string("types.json: ") + c_szPath
		+ (catalogLoaded ? " loaded, " + std::to_string(m_types.size()) + " types" : " NOT FOUND in the packs (or no \"types\" array)");
	if (!catalogLoaded)
	{
		// Optional at first — create empty catalog so runtime still works
		Tracef("CVegetationManager: no type catalog at %s (dual-path idle until JSON exists)\n", c_szPath);
	}

	// Also try well-known biome definition files (types embedded or referenced)
	static const char* kBiomeFiles[] = {
		"d:/ymir work/environment/vegetation/pine_forest.json",
		"d:/ymir work/environment/vegetation/autumn_forest.json",
		"d:/ymir work/environment/vegetation/desert.json",
		"d:/ymir work/environment/vegetation/mountain.json",
		"d:/ymir work/environment/vegetation/grassland.json",
	};
	for (const char* p : kBiomeFiles)
		LoadBiome(p);

	m_typeGpu.resize(m_types.size());
	EnsureBucketCapacity((int)m_types.size());
	return !m_types.empty();
}

bool CVegetationManager::LoadTypeFile(const char* path)
{
	std::string text;
	if (!ReadPackText(path, text))
		return false;

	try
	{
		nlohmann::json root = nlohmann::json::parse(text);
		if (!root.contains("types") || !root["types"].is_array())
			return false;

		for (const auto& j : root["types"])
		{
			SVegetationTypeDesc t;
			t.id = j.value("id", std::string());
			if (t.id.empty())
				continue;

			if (j.contains("crc"))
				t.crc = j["crc"].get<uint32_t>();
			else if (j.contains("tree_file"))
				t.crc = HashCrcFromName(j["tree_file"].get<std::string>().c_str());
			else
				t.crc = HashCrcFromName(t.id.c_str());

			if (j.contains("lod") && j["lod"].is_array())
			{
				int i = 0;
				for (const auto& lod : j["lod"])
				{
					if (i >= VEG_LOD_COUNT)
						break;
					t.lodMesh[i++] = lod.get<std::string>();
				}
			}
			else if (j.contains("model"))
			{
				t.lodMesh[0] = j["model"].get<std::string>();
			}

			if (j.contains("wind"))
			{
				t.wind.trunk = j["wind"].value("trunk", t.wind.trunk);
				t.wind.branch = j["wind"].value("branch", t.wind.branch);
				t.wind.leaf = j["wind"].value("leaf", t.wind.leaf);
			}
			ParseGamesWind(j, t.wind);
			t.modelScale = (std::max)(0.01f, j.value("scale", t.modelScale));
			t.zOffset = j.value("z_offset", t.zOffset);
			t.scaleFromJson = j.contains("scale");
			t.zOffsetFromJson = j.contains("z_offset");

			if (j.contains("lod_distances") && j["lod_distances"].is_array() && j["lod_distances"].size() >= 3)
			{
				// JSON distances are meters; convert to cm (Metin2 units)
				t.distances.lod0 = j["lod_distances"][0].get<float>() * 100.0f;
				t.distances.lod1 = j["lod_distances"][1].get<float>() * 100.0f;
				t.distances.lod2 = j["lod_distances"][2].get<float>() * 100.0f;
				if (j["lod_distances"].size() >= 4)
					t.distances.cull = j["lod_distances"][3].get<float>() * 100.0f;
				else
					t.distances.cull = t.distances.lod2 * 1.5f;
			}

			t.defaultScaleMin = j.value("min_scale", t.defaultScaleMin);
			t.defaultScaleMax = j.value("max_scale", t.defaultScaleMax);
			t.boundingRadius = j.value("bounding_radius", t.boundingRadius);
			t.isGrass = j.value("is_grass", false);

			const int idx = (int)m_types.size();
			m_types.push_back(t);
			m_idToType[t.id] = idx;
			if (t.crc)
			{
				m_crcToType[t.crc] = idx;
				m_migratedCrc.insert(t.crc);
			}
		}
	}
	catch (const std::exception& e)
	{
		TraceError("CVegetationManager: JSON parse failed (%s): %s", path, e.what());
		return false;
	}

	return true;
}

bool CVegetationManager::LoadBiome(const char* c_szPath)
{
	std::string text;
	if (!ReadPackText(c_szPath, text))
		return false;

	try
	{
		nlohmann::json root = nlohmann::json::parse(text);

		// Biome files may also declare types
		if (root.contains("types") && root["types"].is_array())
		{
			// Merge via temporary write — reuse LoadTypeFile logic inline
			for (const auto& j : root["types"])
			{
				SVegetationTypeDesc t;
				t.id = j.value("id", std::string());
				if (t.id.empty() || m_idToType.count(t.id))
					continue;
				if (j.contains("crc"))
					t.crc = j["crc"].get<uint32_t>();
				else if (j.contains("tree_file"))
					t.crc = HashCrcFromName(j["tree_file"].get<std::string>().c_str());
				else
					t.crc = HashCrcFromName(t.id.c_str());
				if (j.contains("lod") && j["lod"].is_array())
				{
					int i = 0;
					for (const auto& lod : j["lod"])
					{
						if (i >= VEG_LOD_COUNT) break;
						t.lodMesh[i++] = lod.get<std::string>();
					}
				}
				else if (j.contains("model"))
					t.lodMesh[0] = j.value("model", std::string());
				if (j.contains("wind"))
				{
					t.wind.trunk = j["wind"].value("trunk", t.wind.trunk);
					t.wind.branch = j["wind"].value("branch", t.wind.branch);
					t.wind.leaf = j["wind"].value("leaf", t.wind.leaf);
				}
				ParseGamesWind(j, t.wind);
				t.modelScale = (std::max)(0.01f, j.value("scale", t.modelScale));
				t.zOffset = j.value("z_offset", t.zOffset);
				t.scaleFromJson = j.contains("scale");
				t.zOffsetFromJson = j.contains("z_offset");
				if (j.contains("lod_distances") && j["lod_distances"].is_array() && j["lod_distances"].size() >= 3)
				{
					t.distances.lod0 = j["lod_distances"][0].get<float>() * 100.0f;
					t.distances.lod1 = j["lod_distances"][1].get<float>() * 100.0f;
					t.distances.lod2 = j["lod_distances"][2].get<float>() * 100.0f;
					t.distances.cull = (j["lod_distances"].size() >= 4)
						? j["lod_distances"][3].get<float>() * 100.0f
						: t.distances.lod2 * 1.5f;
				}
				t.defaultScaleMin = j.value("min_scale", t.defaultScaleMin);
				t.defaultScaleMax = j.value("max_scale", t.defaultScaleMax);
				const int idx = (int)m_types.size();
				m_types.push_back(t);
				m_idToType[t.id] = idx;
				if (t.crc)
				{
					m_crcToType[t.crc] = idx;
					m_migratedCrc.insert(t.crc);
				}
			}
			m_typeGpu.resize(m_types.size());
			EnsureBucketCapacity((int)m_types.size());
		}

		SVegetationBiomeDesc biome;
		biome.id = root.value("id", std::string());
		if (biome.id.empty())
		{
			// Derive from filename
			const char* slash = strrchr(c_szPath, '/');
			const char* name = slash ? slash + 1 : c_szPath;
			biome.id = name;
			auto dot = biome.id.find('.');
			if (dot != std::string::npos)
				biome.id.resize(dot);
		}
		biome.cellSize = root.value("cell_size", 400.0f);
		biome.minHeight = root.value("min_height", -100000.0f);
		biome.maxHeight = root.value("max_height", 100000.0f);

		const nlohmann::json* vegArr = nullptr;
		if (root.contains("vegetation") && root["vegetation"].is_array())
			vegArr = &root["vegetation"];
		else if (root.contains("biome") && root["biome"].contains("vegetation"))
			vegArr = &root["biome"]["vegetation"];

		if (vegArr)
		{
			for (const auto& e : *vegArr)
			{
				SVegetationBiomeEntry be;
				be.modelId = e.value("model", e.value("id", std::string()));
				be.density = e.value("density", 0.5f);
				be.minScale = e.value("min_scale", 0.85f);
				be.maxScale = e.value("max_scale", 1.15f);
				if (!be.modelId.empty())
					biome.vegetation.push_back(be);
			}
		}

		if (m_biomeById.count(biome.id))
		{
			m_biomes[m_biomeById[biome.id]] = biome;
		}
		else
		{
			m_biomeById[biome.id] = (int)m_biomes.size();
			m_biomes.push_back(biome);
		}
	}
	catch (const std::exception& e)
	{
		TraceError("CVegetationManager: biome parse failed (%s): %s", c_szPath, e.what());
		return false;
	}

	return true;
}

bool CVegetationManager::ReloadAll()
{
	const size_t live = m_liveCount;
	LoadTypeCatalog();
	Tracef("CVegetationManager: reloaded catalog (live instances=%u)\n", (unsigned)live);
	return true;
}

bool CVegetationManager::IsMigratedCrc(uint32_t crc) const
{
	return m_migratedCrc.find(crc) != m_migratedCrc.end();
}

int CVegetationManager::FindTypeIndexByCrc(uint32_t crc) const
{
	auto it = m_crcToType.find(crc);
	return it == m_crcToType.end() ? -1 : it->second;
}

int CVegetationManager::FindTypeIndexById(const char* id) const
{
	if (!id)
		return -1;
	auto it = m_idToType.find(id);
	return it == m_idToType.end() ? -1 : it->second;
}

const SVegetationTypeDesc* CVegetationManager::GetType(int typeIndex) const
{
	if (typeIndex < 0 || typeIndex >= (int)m_types.size())
		return nullptr;
	return &m_types[typeIndex];
}

void CVegetationManager::EnsureBucketCapacity(int typeCount)
{
	if (typeCount < 0)
		typeCount = 0;
	if (typeCount > MAX_TYPES)
		typeCount = MAX_TYPES;
	if ((int)m_buckets.size() < typeCount)
		m_buckets.resize(typeCount);
#ifdef ENABLE_CSM_STABLE_CASTERS
	if (m_shadowBuckets.size() < m_buckets.size())
		m_shadowBuckets.resize(m_buckets.size());
#endif
	m_bucketTypeCount = (int)m_buckets.size();
}

int CVegetationManager::RegisterOrGetType(uint32_t crc, const char* c_szTreeName)
{
	int existing = FindTypeIndexByCrc(crc);
	if (existing >= 0)
		return existing;
	if (c_szTreeName)
	{
		existing = FindTypeIndexById(c_szTreeName);
		if (existing >= 0)
		{
			if (crc)
			{
				m_crcToType[crc] = existing;
				m_migratedCrc.insert(crc);
				m_types[existing].crc = crc;
			}
			return existing;
		}
	}

	if ((int)m_types.size() >= MAX_TYPES)
	{
		TraceError("CVegetationManager: type limit %d reached", MAX_TYPES);
		return -1;
	}

	SVegetationTypeDesc t;
	t.id = (c_szTreeName && c_szTreeName[0]) ? c_szTreeName : ("tree_" + std::to_string(crc));
	t.crc = crc ? crc : HashCrcFromName(t.id.c_str());
	if (c_szTreeName && t.id.size() > 4 && _stricmp(t.id.c_str() + t.id.size() - 4, ".gr2") == 0)
		t.lodMesh[0] = t.id;
	const int idx = (int)m_types.size();
	m_types.push_back(t);
	m_idToType[t.id] = idx;
	m_crcToType[t.crc] = idx;
	m_migratedCrc.insert(t.crc);
	m_typeGpu.push_back(TypeGpu{});
	EnsureBucketCapacity((int)m_types.size());
	return idx;
}

// ATH64: logs/vegetation_trees.txt - what every tree type loaded as (layout, meshes,
// Granny vertex members, materials/textures, SpeedTree wind report). One block per type.
static void VegetationLogTreeType(const SVegetationTypeDesc& t, CGrannyModel* model)
{
	static bool s_first = true;
	char path[MAX_PATH];
	ClientPath_MakeUnderRoot(CLIENT_LOG_PATH("vegetation_trees.txt"), path, sizeof(path));
	FILE* file = std::fopen(path, s_first ? "w" : "a");
	if (file && s_first)
		std::fprintf(file, "%s\n", s_vegCatalogStatus.c_str());
	s_first = false;
	if (!file)
		return;
	const EInputLayoutType layout = model->GetLayoutType();
	std::fprintf(file, "=== %s\n  layout: %s, meshes %d, vertices %d, indices %d (%s)\n", t.lodMesh[0].c_str(),
		layout == INPUT_LAYOUT_PNTW ? "PNTW (SpeedTree wind)" : (layout == INPUT_LAYOUT_PNT2 ? "PNT2 (old path)" : "PNT (old path)"),
		model->GetMeshCount(), model->GetVertexCount(), model->GetIdxCount(),
		model->GetIndexFormat() == DXGI_FORMAT_R32_UINT ? "32-bit" : "16-bit");
	for (int m = 0; m < model->GetMeshCount(); ++m)
	{
		CGrannyMesh* mesh = model->GetMeshPointer(m);
		const granny_mesh* gm = mesh ? mesh->GetGrannyMeshPointer() : nullptr;
		if (!gm)
			continue;
		std::fprintf(file, "  mesh %d \"%s\": %d vertices, %d indices, LOD %d, members:", m, gm->Name ? gm->Name : "",
			GrannyGetMeshVertexCount(gm), GrannyGetMeshIndexCount(gm), model->GetMeshLodLevel(m));
		const granny_data_type_definition* type = gm->PrimaryVertexData ? gm->PrimaryVertexData->VertexType : nullptr;
		for (int i = 0; type && type[i].Type != GrannyEndMember && i < 64; ++i)
			std::fprintf(file, " %s", type[i].Name ? type[i].Name : "?");
		std::fprintf(file, "\n");
		const auto& palette = model->GetMaterialPalette();
		for (int g = 0; g < mesh->GetTriGroupCount(); ++g)
		{
			const CGrannyMesh::TTriGroupNode* group = mesh->GetTriGroup(g);
			if (!group)
				continue;
			const CGrannyMaterial& material = palette.GetMaterialRef(group->mtrlIndex);
			CGraphicImage* image = material.GetImagePointer(0);
			std::fprintf(file, "    group %d: %d tris, diffuse %s%s, %s, two-sided %d, foliage flag %d\n", g, group->triCount,
				image ? image->GetFileName() : "(none)", material.GetD3DTexture(0) ? "" : " [NOT LOADED]",
				material.GetType() == CGrannyMaterial::TYPE_BLEND_PNT ? "blend" : "diffuse",
				material.IsTwoSided() ? 1 : 0, group->windFlags & 1);
		}
	}
	if (layout == INPUT_LAYOUT_PNTW)
		std::fprintf(file, "%s  type: minZ %.1f height %.1f radius %.1f, scale %.2f, z offset %.1f, wind strength %.2f\n",
			model->GetWindReport().c_str(), t.minZ, t.height, t.boundingRadius, t.modelScale, t.zOffset, t.wind.strength);
	else
		std::fprintf(file, "  NOT a SpeedTree wind tree: needs TextureCoordinates10 (Granny 'Coords per vertex' = 11)\n");
	std::fclose(file);
}

bool CVegetationManager::EnsureTypeGpu(int typeIndex)
{
	if (typeIndex < 0 || typeIndex >= (int)m_typeGpu.size())
		return false;
	TypeGpu& g = m_typeGpu[typeIndex];
	if (g.ready)
		return g.model[0] != nullptr;

	SVegetationTypeDesc& t = m_types[typeIndex];
	CResourceManager& rkRes = CResourceManager::Instance();

	for (int lod = 0; lod < 3; ++lod)
	{
		if (t.lodMesh[lod].empty())
			continue;
		if (t.lodMesh[lod].size() >= 4)
		{
			const char* ext = t.lodMesh[lod].c_str() + t.lodMesh[lod].size() - 4;
			if (_stricmp(ext, ".dds") == 0 || _stricmp(ext, ".tga") == 0 || _stricmp(ext, ".png") == 0)
			{
				continue;
			}
		}

		CGraphicThing* pThing = (CGraphicThing*)rkRes.GetResourcePointer(t.lodMesh[lod].c_str());
		if (!pThing)
			continue;
		pThing->AddReference();
		if (pThing->IsEmpty() || pThing->GetModelCount() <= 0)
		{
			pThing->Release();
			continue;
		}
		pThing->CreateDeviceObjects();
		g.thing[lod] = pThing;
		g.model[lod] = pThing->GetModelPointer(0);
	}


	if (g.model[0])
    {
        const auto sdkPath = CFileNameHelper::NoExtension(t.lodMesh[0]) + ".stsdk";
        t.preserveExportedFoliage = rkRes.IsFileExist(sdkPath.c_str(), __FUNCTION__);
    }

	// ATH64: SpeedTree wind trees take bounds and trunk collision from the mesh
	// (no .tree.txt needed); older trees still read <name>.tree.txt.
	const bool windTree = g.model[0] && g.model[0]->GetLayoutType() == INPUT_LAYOUT_PNTW;
	std::string metadata;
	const std::string metadataPath = CFileNameHelper::NoExtension(t.lodMesh[0]) + ".tree.txt";
	if (!windTree && ReadPackText(metadataPath.c_str(), metadata))
	{
		std::istringstream input(metadata);
		float bounds[6]{};
		if (input >> bounds[0] >> bounds[1] >> bounds[2] >> bounds[3] >> bounds[4] >> bounds[5])
		{
			t.minZ = bounds[2];
			t.height = (std::max)(1.0f, bounds[5] - bounds[2]);
			const float x = (std::max)(fabsf(bounds[0]), fabsf(bounds[3]));
			const float y = (std::max)(fabsf(bounds[1]), fabsf(bounds[4]));
			t.boundingRadius = sqrtf(x * x + y * y + t.height * t.height * 0.25f) + 32.0f;
			int shape;
			CStaticCollisionData collision{};
			collision.quatRotation = Quaternion(0.0f, 0.0f, 0.0f, 1.0f);
			while (input >> shape >> collision.v3Position.x >> collision.v3Position.y
				>> collision.v3Position.z >> collision.fDimensions[0] >> collision.fDimensions[1])
			{
				collision.dwType = shape == 0 ? COLLISION_TYPE_SPHERE : COLLISION_TYPE_CYLINDER;
				g.collision.push_back(collision);
			}
		}
	}

	// ATH64: SpeedTree wind tree - exported leaves are kept (no procedural leaf
	// cards over them) and the bounds come from the mesh itself.
	if (windTree)
	{
		t.preserveExportedFoliage = true;
		float b[6];
		if (g.model[0]->GetWindTreeBounds(b))
		{
			t.minZ = b[2];
			t.height = (std::max)(1.0f, b[5] - b[2]);
			const float x = (std::max)(fabsf(b[0]), fabsf(b[3]));
			const float y = (std::max)(fabsf(b[1]), fabsf(b[4]));
			t.boundingRadius = sqrtf(x * x + y * y + t.height * t.height * 0.25f) + 32.0f;
		}
		// Defaults for SpeedTree trees (types.json "scale" / "z_offset" override):
		// Metin2 trees are bigger than real ones (old baiyang2: 26 m), so a real
		// size SpeedTree tree (Oak 15.5 m) is scaled 1.7x, and it is lifted until
		// the lowest root tip is at ground level (SpeedTree roots go ~1 m under z 0).
		if (!t.scaleFromJson)
			t.modelScale = 1.7f;
		if (!t.zOffsetFromJson)
			t.zOffset = t.minZ < 0.0f ? -t.minZ * t.modelScale : 0.0f;

		float trunk[5];
		if (g.model[0]->GetWindTreeTrunk(trunk))
		{
			CStaticCollisionData collision{};
			collision.dwType = COLLISION_TYPE_CYLINDER;
			collision.quatRotation = Quaternion(0.0f, 0.0f, 0.0f, 1.0f);
			collision.v3Position.x = trunk[0] * t.modelScale;
			collision.v3Position.y = trunk[1] * t.modelScale;
			collision.v3Position.z = trunk[3] * t.modelScale + t.zOffset;
			collision.fDimensions[0] = trunk[2] * t.modelScale;
			collision.fDimensions[1] = trunk[4] * t.modelScale;
			g.collision.push_back(collision);
		}
	}

	// World culling radius follows the type scale (minZ / height stay in model
	// space: the wind shader works there).
	t.boundingRadius *= t.modelScale;

	g.ready = true;
	if (g.model[0])
		VegetationLogTreeType(t, g.model[0]);
	return g.model[0] != nullptr;
}

void CVegetationManager::EnsureChunk(float x, float y, uint16_t& outChunk)
{
	const int cx = (int)floorf(x / float(VEG_CHUNK_SIZE));
	const int cy = (int)floorf(y / float(VEG_CHUNK_SIZE));
	const uint64_t key = ChunkKey(cx, cy);
	auto it = m_chunkLookup.find(key);
	if (it != m_chunkLookup.end())
	{
		outChunk = it->second;
		return;
	}
	Chunk c;
	c.cellX = cx;
	c.cellY = cy;
	outChunk = (uint16_t)m_chunks.size();
	m_chunks.push_back(c);
	m_chunkLookup[key] = outChunk;
}

void CVegetationManager::RebuildChunkBounds(uint16_t chunkIndex)
{
	if (chunkIndex >= m_chunks.size())
		return;
	Chunk& c = m_chunks[chunkIndex];
	bool first = true;
	for (InstanceHandle h : c.instances)
	{
		if (h >= m_instances.size())
			continue;
		const SVegetationInstanceData& inst = m_instances[h];
		if (!(inst.flags & VEG_INST_ALIVE))
			continue;
		const SVegetationTypeDesc* t = GetType(inst.typeIndex);
		const float r = t ? t->boundingRadius * inst.scale : 800.0f;
		if (first)
		{
			c.aabbMin[0] = inst.x - r; c.aabbMin[1] = inst.y - r; c.aabbMin[2] = inst.z;
			c.aabbMax[0] = inst.x + r; c.aabbMax[1] = inst.y + r; c.aabbMax[2] = inst.z + r * 2.0f;
			first = false;
		}
		else
		{
			c.aabbMin[0] = (std::min)(c.aabbMin[0], inst.x - r);
			c.aabbMin[1] = (std::min)(c.aabbMin[1], inst.y - r);
			c.aabbMin[2] = (std::min)(c.aabbMin[2], inst.z);
			c.aabbMax[0] = (std::max)(c.aabbMax[0], inst.x + r);
			c.aabbMax[1] = (std::max)(c.aabbMax[1], inst.y + r);
			c.aabbMax[2] = (std::max)(c.aabbMax[2], inst.z + r * 2.0f);
		}
	}
	c.dirty = false;
}

CVegetationManager::InstanceHandle CVegetationManager::CreateInstance(float x, float y, float z,
	uint32_t dwTreeCRC, const char* c_szTreeName, float yaw, float scale)
{
	if (!m_bInitialized)
		Initialize();

	int typeIndex = RegisterOrGetType(dwTreeCRC, c_szTreeName);
	if (typeIndex < 0)
		return INVALID_HANDLE;

	if (!EnsureTypeGpu(typeIndex))
	{
		TraceError("Could not load GR2 tree: %s", c_szTreeName ? c_szTreeName : "");
		return INVALID_HANDLE;
	}

	InstanceHandle handle;
	if (!m_freeList.empty())
	{
		handle = m_freeList.back();
		m_freeList.pop_back();
	}
	else
	{
		handle = (InstanceHandle)m_instances.size();
		m_instances.push_back(SVegetationInstanceData{});
	}

	SVegetationInstanceData& inst = m_instances[handle];
	inst.x = x; inst.y = y; inst.z = z;
	inst.yaw = yaw;
	inst.scale = scale > 0.01f ? scale : 1.0f;
	inst.windPhase = float((handle * 2654435761u) & 0xffff) / 65535.0f * 6.2831853f;
	inst.typeIndex = (uint16_t)typeIndex;
	inst.lod = VEG_LOD_0;
	inst.prevLod = VEG_LOD_0;
	inst.flags = VEG_INST_ALIVE | VEG_INST_VISIBLE;

	EnsureChunk(x, y, inst.chunkIndex);
	m_chunks[inst.chunkIndex].instances.push_back(handle);
	m_chunks[inst.chunkIndex].dirty = true;
	++m_liveCount;
	return handle;
}

void CVegetationManager::MoveInstance(InstanceHandle handle, float x, float y, float z)
{
	if (handle >= m_instances.size() || !(m_instances[handle].flags & VEG_INST_ALIVE))
		return;
	auto& instance = m_instances[handle];
	if (instance.x == x && instance.y == y && instance.z == z)
		return;
	const auto previous = instance.chunkIndex;
	uint16_t next;
	EnsureChunk(x, y, next);
	if (previous != next)
	{
		auto& handles = m_chunks[previous].instances;
		handles.erase(std::remove(handles.begin(), handles.end(), handle), handles.end());
		m_chunks[next].instances.push_back(handle);
		instance.chunkIndex = next;
	}
	m_chunks[previous].dirty = true;
	m_chunks[next].dirty = true;
	instance.x = x;
	instance.y = y;
	instance.z = z;
}

void CVegetationManager::DeleteInstance(InstanceHandle handle)
{
	if (handle >= m_instances.size())
		return;
	SVegetationInstanceData& inst = m_instances[handle];
	if (!(inst.flags & VEG_INST_ALIVE))
		return;

	if (inst.chunkIndex < m_chunks.size())
	{
		auto& vec = m_chunks[inst.chunkIndex].instances;
		vec.erase(std::remove(vec.begin(), vec.end(), handle), vec.end());
		m_chunks[inst.chunkIndex].dirty = true;
	}

	inst.flags = 0;
	m_freeList.push_back(handle);
	if (m_liveCount > 0)
		--m_liveCount;
}

void CVegetationManager::SetInstanceParked(InstanceHandle handle, bool parked)
{
	if (handle >= m_instances.size())
		return;
	SVegetationInstanceData& inst = m_instances[handle];
	if (!(inst.flags & VEG_INST_ALIVE))
		return;
	if (parked)
	{
		inst.flags |= VEG_INST_PARKED;
		inst.flags &= ~VEG_INST_VISIBLE;
		inst.lod = VEG_LOD_CULLED;
	}
	else
	{
		inst.flags &= ~VEG_INST_PARKED;
	}
}

void CVegetationManager::Clear()
{
	m_instances.clear();
	m_freeList.clear();
	m_chunks.clear();
	m_chunkLookup.clear();
	m_liveCount = 0;
	m_visibleCount = 0;
	for (auto& typeBuckets : m_buckets)
		for (int l = 0; l < VEG_LOD_COUNT; ++l)
			typeBuckets[l].clear();
}

void CVegetationManager::ClearBiomeInstances()
{
	for (InstanceHandle h = 0; h < m_instances.size(); ++h)
	{
		if ((m_instances[h].flags & VEG_INST_ALIVE) && (m_instances[h].flags & VEG_INST_BIOME))
			DeleteInstance(h);
	}
}

int CVegetationManager::SelectLod(float dist, const SVegetationLodDistances& d, int prevLod) const
{
	const float h = d.hysteresis;
	// Expand thresholds toward previous LOD to reduce popping
	float t0 = d.lod0, t1 = d.lod1, t2 = d.lod2, tc = d.cull;
	if (prevLod == VEG_LOD_0) { t0 += h; }
	else if (prevLod == VEG_LOD_1) { t0 -= h; t1 += h; }
	else if (prevLod == VEG_LOD_2) { t1 -= h; t2 += h; }
	else if (prevLod == VEG_LOD_3) { t2 -= h; tc += h; }

	if (dist >= tc) return VEG_LOD_CULLED;
	if (dist >= t2) return VEG_LOD_3;
	if (dist >= t1) return VEG_LOD_2;
	if (dist >= t0) return VEG_LOD_1;
	return VEG_LOD_0;
}

void CVegetationManager::CullAndSelectLod(float eyeX, float eyeY, float eyeZ)
{
	for (int t = 0; t < m_bucketTypeCount; ++t)
		for (int l = 0; l < VEG_LOD_COUNT; ++l)
			m_buckets[t][l].clear();

	m_visibleCount = 0;
	Frustum& fr = Frustum::Instance();

	for (uint16_t ci = 0; ci < m_chunks.size(); ++ci)
	{
		Chunk& chunk = m_chunks[ci];
		if (chunk.dirty)
			RebuildChunkBounds(ci);

		if (!chunk.instances.empty())
		{
			const float cx = 0.5f * (chunk.aabbMin[0] + chunk.aabbMax[0]);
			const float cy = 0.5f * (chunk.aabbMin[1] + chunk.aabbMax[1]);
			const float cz = 0.5f * (chunk.aabbMin[2] + chunk.aabbMax[2]);
			const float dx = chunk.aabbMax[0] - chunk.aabbMin[0];
			const float dy = chunk.aabbMax[1] - chunk.aabbMin[1];
			const float dz = chunk.aabbMax[2] - chunk.aabbMin[2];
			const float radius = 0.5f * sqrtf(dx * dx + dy * dy + dz * dz);
			Vector3d center(cx, cy, cz);
			if (fr.ViewVolumeTest(center, radius) == VS_OUTSIDE)
				continue;
		}

		for (InstanceHandle h : chunk.instances)
		{
			if (h >= m_instances.size())
				continue;
			SVegetationInstanceData& inst = m_instances[h];
			if (!(inst.flags & VEG_INST_ALIVE))
				continue;
			if (inst.flags & VEG_INST_PARKED)
			{
				inst.flags &= ~VEG_INST_VISIBLE;
				inst.lod = VEG_LOD_CULLED;
				continue;
			}

			const SVegetationTypeDesc* type = GetType(inst.typeIndex);
			if (!type)
				continue;

			const float idx = inst.x - eyeX;
			const float idy = inst.y - eyeY;
			const float idz = inst.z - eyeZ;
			const float dist = sqrtf(idx * idx + idy * idy + idz * idz);

			Vector3d ic(inst.x, inst.y, inst.z + type->boundingRadius * 0.5f * inst.scale);
			if (fr.ViewVolumeTest(ic, type->boundingRadius * inst.scale) == VS_OUTSIDE)
			{
				inst.flags &= ~VEG_INST_VISIBLE;
				inst.lod = VEG_LOD_CULLED;
				continue;
			}

			const int lod = SelectLod(dist, type->distances, inst.prevLod);
			inst.prevLod = (int8_t)((lod < 0) ? VEG_LOD_3 : lod);
			inst.lod = (int8_t)lod;
			if (lod < 0 || lod >= VEG_LOD_COUNT)
			{
				inst.flags &= ~VEG_INST_VISIBLE;
				continue;
			}

			inst.flags |= VEG_INST_VISIBLE;
			// v133 Hi-Z occlusion: hidden two tests in a row -> skipped by the main
			// pass only (water reflection / minimap / shadows still draw it).
			// Shown again as soon as one test sees it.
			if (SHADERMANAGER.IsSphereOccludedCPU(inst.x, inst.y, inst.z + type->boundingRadius * 0.5f * inst.scale, type->boundingRadius * inst.scale))
			{
				if (inst.occludedTests < 255)
					++inst.occludedTests;
			}
			else
				inst.occludedTests = 0;
			if (inst.occludedTests >= 2)
				inst.flags |= VEG_INST_OCCLUDED;
			else
				inst.flags &= ~VEG_INST_OCCLUDED;
			if (inst.typeIndex < (int)m_buckets.size())
			{
				m_buckets[inst.typeIndex][lod].push_back(h);
				++m_visibleCount;
			}
		}
	}

	// v134: near -> far inside every bucket. The instances of one draw are
	// rasterized in buffer order; with the nearest tree first its leaves fill
	// the depth buffer and the leaves behind it fail early-Z instead of running
	// the (discard) leaf shader on every MSAA pixel. Chunk order was random.
	static std::vector<std::pair<float, InstanceHandle> > s_sortScratch;
	for (int t = 0; t < m_bucketTypeCount; ++t)
	{
		for (int l = 0; l < VEG_LOD_COUNT; ++l)
		{
			std::vector<InstanceHandle>& bucket = m_buckets[t][l];
			if (bucket.size() < 2)
				continue;
			s_sortScratch.clear();
			s_sortScratch.reserve(bucket.size());
			for (InstanceHandle h : bucket)
			{
				const SVegetationInstanceData& inst = m_instances[h];
				const float sx = inst.x - eyeX;
				const float sy = inst.y - eyeY;
				const float sz = inst.z - eyeZ;
				s_sortScratch.push_back(std::make_pair(sx * sx + sy * sy + sz * sz, h));
			}
			std::sort(s_sortScratch.begin(), s_sortScratch.end(),
				[](const std::pair<float, InstanceHandle>& a, const std::pair<float, InstanceHandle>& b) { return a.first < b.first; });
			for (size_t i = 0; i < bucket.size(); ++i)
				bucket[i] = s_sortScratch[i].second;
		}
	}
}

#ifdef ENABLE_CSM_STABLE_CASTERS
// Same caster rule as CAthTreeForestDX11::RenderToShadowMap: distance from the player,
// never the camera frustum — off-screen trees still shadow visible roofs and ground.
void CVegetationManager::SelectShadowCasters(int cascadeIndex)
{
	for (int t = 0; t < m_bucketTypeCount; ++t)
		for (int l = 0; l < VEG_LOD_COUNT; ++l)
			m_shadowBuckets[t][l].clear();

	Vector3 vRef = Frustum::Instance().characterPosition;
	if (fabsf(vRef.x) < 0.01f && fabsf(vRef.y) < 0.01f && fabsf(vRef.z) < 0.01f)
	{
		CCamera* pCam = CCameraManager::Instance().GetCurrentCamera();
		if (!pCam)
			return;
		vRef = pCam->GetTarget();
	}

	// Match AthTreeForest — keep casters while walking away (was too tight → pop).
	const float fCastRadius = (cascadeIndex <= 0) ? 48000.0f : 70000.0f;

	for (uint16_t ci = 0; ci < m_chunks.size(); ++ci)
	{
		Chunk& chunk = m_chunks[ci];
		if (chunk.instances.empty())
			continue;
		if (chunk.dirty)
			RebuildChunkBounds(ci);

		const float cdx = 0.5f * (chunk.aabbMin[0] + chunk.aabbMax[0]) - vRef.x;
		const float cdy = 0.5f * (chunk.aabbMin[1] + chunk.aabbMax[1]) - vRef.y;
		const float cdz = 0.5f * (chunk.aabbMin[2] + chunk.aabbMax[2]) - vRef.z;
		const float ex = chunk.aabbMax[0] - chunk.aabbMin[0];
		const float ey = chunk.aabbMax[1] - chunk.aabbMin[1];
		const float ez = chunk.aabbMax[2] - chunk.aabbMin[2];
		const float chunkRad = 0.5f * sqrtf(ex * ex + ey * ey + ez * ez);
		if (SHADERMANAGER.IsShadowCullActive())
		{
			const float cx = 0.5f * (chunk.aabbMin[0] + chunk.aabbMax[0]);
			const float cy = 0.5f * (chunk.aabbMin[1] + chunk.aabbMax[1]);
			const float cz = 0.5f * (chunk.aabbMin[2] + chunk.aabbMax[2]);
			if (!SHADERMANAGER.IsInShadowCull(cx, cy, cz, chunkRad))
				continue;
		}
		else
		{
			const float chunkReach = fCastRadius + chunkRad;
			if (cdx * cdx + cdy * cdy + cdz * cdz > chunkReach * chunkReach)
				continue;
		}

		for (InstanceHandle h : chunk.instances)
		{
			if (h >= m_instances.size())
				continue;
			const SVegetationInstanceData& inst = m_instances[h];
			if (!(inst.flags & VEG_INST_ALIVE) || (inst.flags & VEG_INST_PARKED))
				continue;
			if (inst.typeIndex >= (int)m_shadowBuckets.size())
				continue;
			const SVegetationTypeDesc* type = GetType(inst.typeIndex);
			if (!type)
				continue;

			const float dx = inst.x - vRef.x;
			const float dy = inst.y - vRef.y;
			const float dz = inst.z - vRef.z;
			const float dist = sqrtf(dx * dx + dy * dy + dz * dz);
			float fInstRad = type->boundingRadius * inst.scale;
			// Long shadow tip — keep casting while walking away from the tip.
			if (fInstRad < 4500.0f)
				fInstRad = 4500.0f;
			if (SHADERMANAGER.IsShadowCullActive())
			{
				if (!SHADERMANAGER.IsInShadowCull(inst.x, inst.y, inst.z, fInstRad))
					continue;
			}
			else if (dist > fCastRadius + fInstRad)
				continue;

			// Never drop shadow because color LOD culled — that made "certain trees"
			// lose contact the moment you walked past their cull distance.
			int lod = SelectLod(dist, type->distances, VEG_LOD_CULLED);
			if (lod < 0 || lod >= VEG_LOD_COUNT)
				lod = VEG_LOD_COUNT - 1;
			m_shadowBuckets[inst.typeIndex][lod].push_back(h);
		}
	}
}
#endif

void CVegetationManager::Update(float fCurrentTime, float eyeX, float eyeY, float eyeZ)
{
	if (!m_bInitialized)
		return;
	m_fTime = fCurrentTime;
	if (m_pRenderer)
	{
		m_pRenderer->SetTime(fCurrentTime);
		m_pRenderer->SetWindStrength(m_fWindStrength);
	}
	CullAndSelectLod(eyeX, eyeY, eyeZ);
}

void CVegetationManager::Render(EVegetationPass pass, int cascadeIndex)
{
	if (!m_bInitialized || m_liveCount == 0)
		return;

	if (!m_pRenderer)
		return;
	if (!m_pRenderer->IsReady())
	{
		ID3D11Device* pDev = CGraphicBase::GetDevice();
		if (!pDev || !m_pRenderer->Initialize(pDev))
			return;
	}

#ifdef ENABLE_CSM_STABLE_CASTERS
	const bool bShadowPass = (pass == VEG_PASS_SHADOW);
	if (bShadowPass)
		SelectShadowCasters(cascadeIndex);
	const auto& passBuckets = bShadowPass ? m_shadowBuckets : m_buckets;
#else
	const auto& passBuckets = m_buckets;
#endif

	// Ensure GPU resources for types that have visible instances
	for (int t = 0; t < m_bucketTypeCount; ++t)
	{
		bool any = false;
		for (int l = 0; l < VEG_LOD_COUNT; ++l)
		{
			if (!passBuckets[t][l].empty()) { any = true; break; }
		}
		if (any)
			EnsureTypeGpu(t);
	}

	m_pRenderer->RenderPass(*this, pass, cascadeIndex);
}

unsigned CVegetationManager::ScatterBiome(const char* biomeId, float minX, float minY, float maxX, float maxY,
	float (*pfnGetHeight)(float x, float y, void* user), void* heightUser, uint32_t seed)
{
	if (!biomeId || !pfnGetHeight)
		return 0;
	auto it = m_biomeById.find(biomeId);
	if (it == m_biomeById.end())
	{
		TraceError("CVegetationManager::ScatterBiome: unknown biome '%s'", biomeId);
		return 0;
	}

	const SVegetationBiomeDesc& biome = m_biomes[it->second];
	std::mt19937 rng(seed);
	unsigned placed = 0;

	const float cell = biome.cellSize > 10.0f ? biome.cellSize : 400.0f;
	for (float y = minY; y < maxY; y += cell)
	{
		for (float x = minX; x < maxX; x += cell)
		{
			for (const SVegetationBiomeEntry& e : biome.vegetation)
			{
				if (Rand01(rng) > e.density)
					continue;

				const float jx = x + Rand01(rng) * cell;
				const float jy = y + Rand01(rng) * cell;
				float jz = pfnGetHeight(jx, jy, heightUser);
				if (jz < biome.minHeight || jz > biome.maxHeight)
					continue;

				int typeIndex = FindTypeIndexById(e.modelId.c_str());
				if (typeIndex < 0)
					continue;

				const SVegetationTypeDesc* t = GetType(typeIndex);
				const float scale = e.minScale + Rand01(rng) * (e.maxScale - e.minScale);
				const float yaw = Rand01(rng) * 360.0f;

				InstanceHandle h = CreateInstance(jx, jy, jz, t ? t->crc : 0, e.modelId.c_str(), yaw, scale);
				if (h != INVALID_HANDLE)
				{
					m_instances[h].flags |= VEG_INST_BIOME;
					++placed;
				}
			}
		}
	}

	Tracef("CVegetationManager: ScatterBiome '%s' placed %u\n", biomeId, placed);
	return placed;
}

void CVegetationManager::NotifyGrassRenderBegin()
{
	// Hook point for future grass ownership transfer from CMapOutdoor::RenderGrass
}

void CVegetationManager::NotifyGrassRenderEnd()
{
}

const std::vector<CVegetationManager::InstanceHandle>& CVegetationManager::GetBucket(int typeIndex, int lod) const
{
	static std::vector<InstanceHandle> empty;
	if (typeIndex < 0 || typeIndex >= (int)m_buckets.size() || lod < 0 || lod >= VEG_LOD_COUNT)
		return empty;
	return m_buckets[typeIndex][lod];
}

#ifdef ENABLE_CSM_STABLE_CASTERS
const std::vector<CVegetationManager::InstanceHandle>& CVegetationManager::GetShadowBucket(int typeIndex, int lod) const
{
	static std::vector<InstanceHandle> empty;
	if (typeIndex < 0 || typeIndex >= (int)m_shadowBuckets.size() || lod < 0 || lod >= VEG_LOD_COUNT)
		return empty;
	return m_shadowBuckets[typeIndex][lod];
}
#endif

const SVegetationInstanceData* CVegetationManager::GetInstance(InstanceHandle h) const
{
	if (h >= m_instances.size())
		return nullptr;
	return &m_instances[h];
}

CGrannyModel* CVegetationManager::GetTypeModel(int typeIndex, int lod, int* resolvedLod)
{
	if (typeIndex < 0 || typeIndex >= (int)m_typeGpu.size())
		return nullptr;
	if (lod < 0 || lod > 2)
		return nullptr;
	EnsureTypeGpu(typeIndex);
	CGrannyModel* p = m_typeGpu[typeIndex].model[lod];
	if (!p)
	{
		for (int i = lod - 1; i >= 0; --i)
			if (m_typeGpu[typeIndex].model[i])
				{
				if (resolvedLod) *resolvedLod = i;
				return m_typeGpu[typeIndex].model[i];
			}
		for (int i = lod + 1; i < 3; ++i)
			if (m_typeGpu[typeIndex].model[i])
				{
				if (resolvedLod) *resolvedLod = i;
				return m_typeGpu[typeIndex].model[i];
			}
	}
	if (p && resolvedLod) *resolvedLod = lod;
	return p;
}

const CStaticCollisionDataVector* CVegetationManager::GetTreeCollision(int typeIndex) const
{
	if (typeIndex < 0 || typeIndex >= static_cast<int>(m_typeGpu.size()))
		return nullptr;
	return &m_typeGpu[typeIndex].collision;
}

#endif // AET2_CUSTOM_VEGETATION
