#include "StdAfx.h"
#include "TerrainCache.h"

#include "../EterBase/ClientPath.h"
#include "../EterBase/Debug.h"

#include <stdio.h>
#include <string.h>
#include <vector>

namespace TerrainCache
{
	static uint32_t Fnv1a32(const void* data, size_t size)
	{
		const uint8_t* p = static_cast<const uint8_t*>(data);
		uint32_t h = 2166136261u;
		for (size_t i = 0; i < size; ++i)
		{
			h ^= p[i];
			h *= 16777619u;
		}
		return h;
	}

	uint32_t HashBuffer(const void* data, size_t size)
	{
		return Fnv1a32(data, size);
	}

	uint64_t MakeSectorHash(uint16_t coordX, uint16_t coordY, uint32_t contentHash, uint32_t scaleBits)
	{
		uint64_t h = 0xDA7A715CULL; // seed (hex only; 'M' is not a hex digit)
		h ^= (uint64_t(coordX) << 32) | uint64_t(coordY);
		h *= 0x9E3779B97F4A7C15ULL;
		h ^= (uint64_t(scaleBits) << 32) | contentHash;
		h *= 0xBF58476D1CE4E5B9ULL;
		return h;
	}

	std::string GetCacheDirectory()
	{
		char path[MAX_PATH];
		ClientPath_MakeUnderRoot(CLIENT_TERRAIN_CACHE_DIR, path, MAX_PATH);
		return std::string(path);
	}

	std::string MakeCachePath(uint64_t hash)
	{
		char name[64];
		sprintf_s(name, "%016llx.tsc", static_cast<unsigned long long>(hash));
		char dir[MAX_PATH];
		ClientPath_MakeUnderRoot(CLIENT_TERRAIN_CACHE_DIR, dir, MAX_PATH);
		std::string full = dir;
		full += "\\";
		full += name;
		return full;
	}

	void EnsureDirectory()
	{
		ClientPath_EnsureDirUnderRoot(CLIENT_TERRAIN_CACHE_DIR);
	}

	bool TryLoadNormals(
		uint16_t coordX,
		uint16_t coordY,
		float heightScale,
		const void* heightMap,
		size_t heightBytes,
		void* normalMap,
		size_t normalBytes)
	{
		if (!heightMap || !normalMap || heightBytes == 0 || normalBytes == 0)
			return false;

		const uint32_t contentHash = HashBuffer(heightMap, heightBytes);
		uint32_t scaleBits;
		static_assert(sizeof(scaleBits) == sizeof(heightScale), "Unexpected height scale size");
		memcpy(&scaleBits, &heightScale, sizeof(scaleBits));
		const uint64_t hash = MakeSectorHash(coordX, coordY, contentHash, scaleBits);
		const std::string path = MakeCachePath(hash);

		FILE* fp = nullptr;
		if (fopen_s(&fp, path.c_str(), "rb") != 0 || !fp)
			return false;

		Header hdr{};
		if (fread(&hdr, 1, sizeof(hdr), fp) != sizeof(hdr) || hdr.magic != kMagic || hdr.count < 1)
		{
			fclose(fp);
			return false;
		}

		std::vector<uint8_t> slot(kSlotSize);
		if (fread(slot.data(), 1, kSlotSize, fp) != kSlotSize)
		{
			fclose(fp);
			return false;
		}
		fclose(fp);

		SlotHeader* sh = reinterpret_cast<SlotHeader*>(slot.data());
		if (sh->ameriaMagic != kAmeriaSlotMagic || sh->version != kVersion || sh->scaleBits != scaleBits)
			return false;
		if (sh->coordX != coordX || sh->coordY != coordY || sh->contentHash != contentHash)
			return false;
		if (sh->heightBytes != heightBytes || sh->normalBytes != normalBytes)
			return false;

		const size_t need = sizeof(SlotHeader) + heightBytes + normalBytes;
		if (need > kSlotSize)
			return false;

		const uint8_t* src = slot.data() + sizeof(SlotHeader);
		// Height is already loaded from disk; verify match.
		if (memcmp(src, heightMap, heightBytes) != 0)
			return false;
		memcpy(normalMap, src + heightBytes, normalBytes);
		Tracef("TerrainCache HIT %s\n", path.c_str());
		return true;
	}

	bool SaveNormals(
		uint16_t coordX,
		uint16_t coordY,
		float heightScale,
		const void* heightMap,
		size_t heightBytes,
		const void* normalMap,
		size_t normalBytes)
	{
		if (!heightMap || !normalMap || heightBytes == 0 || normalBytes == 0)
			return false;

		const size_t need = sizeof(SlotHeader) + heightBytes + normalBytes;
		if (need > kSlotSize)
		{
			TraceError("TerrainCache: sector too large for TSC1 slot (%u > %u)",
				static_cast<unsigned>(need), kSlotSize);
			return false;
		}

		EnsureDirectory();

		const uint32_t contentHash = HashBuffer(heightMap, heightBytes);
		uint32_t scaleBits;
		static_assert(sizeof(scaleBits) == sizeof(heightScale), "Unexpected height scale size");
		memcpy(&scaleBits, &heightScale, sizeof(scaleBits));
		const uint64_t hash = MakeSectorHash(coordX, coordY, contentHash, scaleBits);
		const std::string path = MakeCachePath(hash);

		std::vector<uint8_t> slot(kSlotSize, 0);
		SlotHeader* sh = reinterpret_cast<SlotHeader*>(slot.data());
		sh->ameriaMagic = kAmeriaSlotMagic;
		sh->version = kVersion;
		sh->heightBytes = static_cast<uint32_t>(heightBytes);
		sh->normalBytes = static_cast<uint32_t>(normalBytes);
		sh->coordX = coordX;
		sh->coordY = coordY;
		sh->contentHash = contentHash;
		sh->scaleBits = scaleBits;

		uint8_t* dst = slot.data() + sizeof(SlotHeader);
		memcpy(dst, heightMap, heightBytes);
		memcpy(dst + heightBytes, normalMap, normalBytes);

		Header hdr{};
		hdr.magic = kMagic;
		hdr.hash = hash;
		hdr.count = 1;

		FILE* fp = nullptr;
		if (fopen_s(&fp, path.c_str(), "wb") != 0 || !fp)
			return false;

		const bool ok =
			fwrite(&hdr, 1, sizeof(hdr), fp) == sizeof(hdr) &&
			fwrite(slot.data(), 1, kSlotSize, fp) == kSlotSize;
		fclose(fp);

		if (ok)
			Tracef("TerrainCache SAVE %s\n", path.c_str());
		return ok;
	}
}
