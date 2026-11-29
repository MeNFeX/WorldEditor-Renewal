#ifndef __INC_ETERLIB_TEXTURECACHE_H__
#define __INC_ETERLIB_TEXTURECACHE_H__

#include <unordered_map>
#include <list>
#include <string>
#include <mutex>
#include <atomic>
#include <vector>
#include <cstdint>

// LRU (Least Recently Used) texture cache for decoded texture pixels.
// Caches decoded pixel data in RAM to avoid redundant texture decoding
// when revisiting zones or reloading textures after teleport/map change.
// Thread-safe via mutex. Default max memory: TEXTURE_CACHE_MAX_MB (1 GB).
// Ported from m2dev-client-src-main.

class CTextureCache
{
public:
	struct TCachedTexture
	{
		std::vector<uint8_t> pixels;
		int width;
		int height;
		size_t memorySize;
		std::string filename;
	};

#ifndef TEXTURE_CACHE_MAX_MB
#define TEXTURE_CACHE_MAX_MB 1024
#endif
	CTextureCache(size_t maxMemoryMB = TEXTURE_CACHE_MAX_MB);
	~CTextureCache();

	// Try to get cached texture. Returns true if found (promotes to MRU).
	bool Get(const std::string& filename, TCachedTexture& outTexture);

	// Add decoded texture to cache. Evicts LRU entries if over budget.
	void Put(const std::string& filename, const TCachedTexture& texture);

	// Clear all cached textures
	void Clear();

	void SetMaxMemoryMB(size_t maxMemoryMB);

	// Statistics
	size_t GetMemoryUsage() const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_currentMemory;
	}
	size_t GetMaxMemory() const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_maxMemory;
	}
	size_t GetCachedCount() const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_cache.size();
	}
	float GetHitRate() const;

private:
	void Evict();

private:
	size_t m_maxMemory;
	size_t m_currentMemory;

	// LRU list: front = least recently used, back = most recently used
	std::list<std::string> m_lruList;

	std::unordered_map<std::string, TCachedTexture> m_cache;

	mutable std::mutex m_mutex;
	std::atomic<size_t> m_hits;
	std::atomic<size_t> m_misses;
};

#endif // __INC_ETERLIB_TEXTURECACHE_H__
