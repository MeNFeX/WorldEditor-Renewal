#pragma once

#include <cstdint>
#include <string>

// TSC1 terrain sector cache (Damaris-compatible container).
// One file per sector: cache/terrain_cache/<hash16>.tsc
// Slot size matches Damaris: 87297 bytes; Ameria packs height+normal into slot 0.

namespace TerrainCache
{
	static const uint32_t kMagic = 0x31535354; // 'TSC1' LE
	static const uint32_t kSlotSize = 87297;
	static const uint32_t kHeaderSize = 16;
	static const uint32_t kAmeriaSlotMagic = 0x52544D41; // 'AMTR'
	static const uint32_t kVersion = 2;

#pragma pack(push, 1)
	struct Header
	{
		uint32_t magic;
		uint64_t hash;
		uint32_t count;
	};

	struct SlotHeader
	{
		uint32_t ameriaMagic;
		uint32_t version;
		uint32_t heightBytes;
		uint32_t normalBytes;
		uint16_t coordX;
		uint16_t coordY;
		uint32_t contentHash;
		uint32_t scaleBits;
	};
#pragma pack(pop)

	uint64_t MakeSectorHash(uint16_t coordX, uint16_t coordY, uint32_t contentHash, uint32_t scaleBits);
	uint32_t HashBuffer(const void* data, size_t size);

	std::string GetCacheDirectory();
	std::string MakeCachePath(uint64_t hash);

	// Load normals (and optionally verify height) after height.raw is loaded.
	// Returns true if normals were restored from cache (skip CalculateNormal loop).
	bool TryLoadNormals(
		uint16_t coordX,
		uint16_t coordY,
		float heightScale,
		const void* heightMap,
		size_t heightBytes,
		void* normalMap,
		size_t normalBytes);

	// Save after normals were computed.
	bool SaveNormals(
		uint16_t coordX,
		uint16_t coordY,
		float heightScale,
		const void* heightMap,
		size_t heightBytes,
		const void* normalMap,
		size_t normalBytes);

	void EnsureDirectory();
}
