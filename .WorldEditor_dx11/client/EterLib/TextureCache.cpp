#include "StdAfx.h"
#include "TextureCache.h"
#include <algorithm>

// LRU texture cache implementation.
// Ported from m2dev-client-src-main/src/EterLib/TextureCache.cpp

CTextureCache::CTextureCache(size_t maxMemoryMB)
	: m_maxMemory(maxMemoryMB * 1024 * 1024)
	, m_currentMemory(0)
	, m_hits(0)
	, m_misses(0)
{
}

CTextureCache::~CTextureCache()
{
	Clear();
}

void CTextureCache::SetMaxMemoryMB(size_t maxMemoryMB)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_maxMemory = maxMemoryMB * 1024 * 1024;
	while (m_currentMemory > m_maxMemory && !m_cache.empty())
		Evict();
}

bool CTextureCache::Get(const std::string& filename, TCachedTexture& outTexture)
{
	std::lock_guard<std::mutex> lock(m_mutex);

	auto it = m_cache.find(filename);
	if (it == m_cache.end())
	{
		m_misses.fetch_add(1);
		return false;
	}

	// Keep the existing by-key lookup for map reloads. Move the live list node in place.
	if (m_lruList.back() != filename)
	{
		auto node = std::find(m_lruList.begin(), m_lruList.end(), filename);
		if (node != m_lruList.end())
			m_lruList.splice(m_lruList.end(), m_lruList, node);
	}

	outTexture = it->second;

	m_hits.fetch_add(1);
	return true;
}

void CTextureCache::Put(const std::string& filename, const TCachedTexture& texture)
{
	std::lock_guard<std::mutex> lock(m_mutex);

	auto it = m_cache.find(filename);
	if (it != m_cache.end())
	{
		const size_t oldSize = it->second.memorySize;
		if (oldSize <= m_currentMemory)
			m_currentMemory -= oldSize;
		else
			m_currentMemory = 0;
		m_lruList.remove(filename);
		m_cache.erase(it);
	}

	if (m_maxMemory == 0 || texture.memorySize > m_maxMemory / 4)
		return;

	while (m_currentMemory + texture.memorySize > m_maxMemory && !m_cache.empty())
		Evict();

	m_lruList.push_back(filename);
	try
	{
		m_cache.emplace(filename, texture);
	}
	catch (...)
	{
		m_lruList.pop_back();
		throw;
	}
	m_currentMemory += texture.memorySize;
}

void CTextureCache::Clear()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_cache.clear();
	m_lruList.clear();
	m_currentMemory = 0;
}

float CTextureCache::GetHitRate() const
{
	size_t hits = m_hits.load();
	size_t misses = m_misses.load();
	size_t total = hits + misses;

	if (total == 0)
		return 0.0f;

	return (float)hits / (float)total;
}

void CTextureCache::Evict()
{
	if (m_lruList.empty())
		return;

	const std::string filename = m_lruList.front();
	m_lruList.pop_front();

	auto it = m_cache.find(filename);
	if (it == m_cache.end())
		return;

	const size_t sz = it->second.memorySize;
	if (sz <= m_currentMemory)
		m_currentMemory -= sz;
	else
		m_currentMemory = 0;
	m_cache.erase(it);
}
