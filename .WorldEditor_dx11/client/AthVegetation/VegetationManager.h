#pragma once

#ifdef AET2_CUSTOM_VEGETATION

#include "VegetationTypes.h"
#include "../EterLib/CollisionData.h"
#include "../eterBase/Singleton.h"
#include <unordered_map>
#include <unordered_set>
#include <memory>
#include <array>

class CGraphicThing;
class CGrannyModel;

class CVegetationRendererDX11;

class CVegetationManager : public CSingleton<CVegetationManager>
{
public:
	typedef uint32_t InstanceHandle;
	static const InstanceHandle INVALID_HANDLE = 0xffffffffu;
	static const int MAX_TYPES = 4096;

	CVegetationManager();
	~CVegetationManager();

	bool Initialize();
	void Shutdown();
	bool IsInitialized() const { return m_bInitialized; }

	bool LoadTypeCatalog(const char* c_szPath = "vegetation/types.json"); // root pack
	bool LoadBiome(const char* c_szPath);
	bool ReloadAll();

	bool IsMigratedCrc(uint32_t crc) const;
	int  FindTypeIndexByCrc(uint32_t crc) const;
	int  FindTypeIndexById(const char* id) const;
	const SVegetationTypeDesc* GetType(int typeIndex) const;

	// Auto-register the GR2 referenced by a map placement.
	int  RegisterOrGetType(uint32_t crc, const char* c_szTreeName);

	// Placement API. Returns INVALID_HANDLE when the asset cannot be loaded.
	InstanceHandle CreateInstance(float x, float y, float z, uint32_t dwTreeCRC, const char* c_szTreeName,
		float yaw = 0.0f, float scale = 1.0f);
	void DeleteInstance(InstanceHandle handle);
	void MoveInstance(InstanceHandle handle, float x, float y, float z);
	void SetInstanceParked(InstanceHandle handle, bool parked);
	void Clear();
	void ClearBiomeInstances();

	void Update(float fCurrentTime, float eyeX, float eyeY, float eyeZ);
	void Render(EVegetationPass pass, int cascadeIndex = -1);

	// Biome scatter — height via callback to avoid GameLib↔AthVegetation include cycle
	unsigned ScatterBiome(const char* biomeId, float minX, float minY, float maxX, float maxY,
		float (*pfnGetHeight)(float x, float y, void* user), void* heightUser, uint32_t seed = 1);

	void SetGrassEnabled(bool b) { m_bGrassEnabled = b; }
	bool IsGrassEnabled() const { return m_bGrassEnabled; }
	void NotifyGrassRenderBegin();
	void NotifyGrassRenderEnd();

	void SetWindStrength(float f) { m_fWindStrength = f; }
	float GetWindStrength() const { return m_fWindStrength; }

	size_t GetInstanceCount() const { return m_liveCount; }
	size_t GetTypeCount() const { return m_types.size(); }
	size_t GetVisibleCount() const { return m_visibleCount; }

	CVegetationRendererDX11* GetRenderer() { return m_pRenderer.get(); }

	const std::vector<InstanceHandle>& GetBucket(int typeIndex, int lod) const;
#ifdef ENABLE_CSM_STABLE_CASTERS
	// Shadow casters around the player; the main buckets are camera-frustum culled.
	const std::vector<InstanceHandle>& GetShadowBucket(int typeIndex, int lod) const;
#endif
	const SVegetationInstanceData* GetInstance(InstanceHandle h) const;
	CGrannyModel* GetTypeModel(int typeIndex, int lod, int* resolvedLod = nullptr);
	const CStaticCollisionDataVector* GetTreeCollision(int typeIndex) const;
	int GetBucketTypeCount() const { return m_bucketTypeCount; }

private:
	struct Chunk
	{
		int cellX = 0;
		int cellY = 0;
		std::vector<InstanceHandle> instances;
		float aabbMin[3]{};
		float aabbMax[3]{};
		bool dirty = true;
	};

	struct TypeGpu
	{
		CGraphicThing* thing[3] = {};
		CGrannyModel* model[3] = {};
		CStaticCollisionDataVector collision;
		bool ready = false;
	};

	void EnsureChunk(float x, float y, uint16_t& outChunk);
	void RebuildChunkBounds(uint16_t chunkIndex);
	void CullAndSelectLod(float eyeX, float eyeY, float eyeZ);
#ifdef ENABLE_CSM_STABLE_CASTERS
	void SelectShadowCasters(int cascadeIndex);
#endif
	int  SelectLod(float dist, const SVegetationLodDistances& d, int prevLod) const;
	bool LoadTypeFile(const char* path);
	bool EnsureTypeGpu(int typeIndex);
	void EnsureBucketCapacity(int typeCount);
	uint32_t HashCrcFromName(const char* name) const;

	bool m_bInitialized = false;
	bool m_bGrassEnabled = true;
	float m_fTime = 0.0f;
	float m_fWindStrength = 1.0f;

	std::vector<SVegetationTypeDesc> m_types;
	std::unordered_map<uint32_t, int> m_crcToType;
	std::unordered_map<std::string, int> m_idToType;
	std::unordered_set<uint32_t> m_migratedCrc;

	std::vector<SVegetationInstanceData> m_instances;
	std::vector<InstanceHandle> m_freeList;
	size_t m_liveCount = 0;
	size_t m_visibleCount = 0;

	std::vector<Chunk> m_chunks;
	std::unordered_map<uint64_t, uint16_t> m_chunkLookup;

	std::vector<SVegetationBiomeDesc> m_biomes;
	std::unordered_map<std::string, int> m_biomeById;

	std::vector<TypeGpu> m_typeGpu;

	std::unique_ptr<CVegetationRendererDX11> m_pRenderer;

	std::vector<std::array<std::vector<InstanceHandle>, VEG_LOD_COUNT>> m_buckets;
#ifdef ENABLE_CSM_STABLE_CASTERS
	std::vector<std::array<std::vector<InstanceHandle>, VEG_LOD_COUNT>> m_shadowBuckets;
#endif
	int m_bucketTypeCount = 0;
};

#define VEGETATION_MANAGER CVegetationManager::Instance()

#endif // AET2_CUSTOM_VEGETATION
