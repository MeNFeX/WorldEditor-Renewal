#include "StdAfx.h"
#include "WebMCache.h"
#include "WebMDecoder.h"

#include "../eterLib/GrpImage.h"
#include "../eterLib/GrpExpandedImageInstance.h"
#include "../eterPack/EterPackManager.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace
{
	constexpr int WEBM_MAX_TEXTURE_UPLOADS_PER_FRAME = 3;
	constexpr int WEBM_BURST_TEXTURE_UPLOADS = 32;
	constexpr int WEBM_MAX_CONCURRENT_DECODES = 1;

	std::atomic<int> g_webmActiveDecodes{0};

	enum EWebMCacheState
	{
		WEBM_CACHE_NONE = 0,
		WEBM_CACHE_QUEUED = 1,
		WEBM_CACHE_DECODING = 2,
		WEBM_CACHE_UPLOADING = 3,
		WEBM_CACHE_READY = 4,
		WEBM_CACHE_FAILED = 5,
	};

	struct SWebMCacheEntry
	{
		EWebMCacheState state = WEBM_CACHE_NONE;
		std::vector<uint8_t> fileData;
		WebMDecodeResult decodeResult;
		std::vector<CGraphicImage*> images;
		std::vector<std::vector<uint8_t>> retainedFrames;
		size_t uploadIndex = 0;
		size_t animDelay = 1;
		float frameDurationSec = 1.0f / 60.0f;
		uint32_t loadGeneration = 0;
		bool forceOpaque = true;
		std::mutex mutex;
	};

	std::map<std::string, std::shared_ptr<SWebMCacheEntry>> g_webmCache;
	std::mutex g_webmCacheMapMutex;

	std::string NormalizeWebMPath(const char* path)
	{
		if (!path)
			return "";

		std::string normalized(path);
		std::transform(normalized.begin(), normalized.end(), normalized.begin(),
			[](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
		return normalized;
	}

	bool ReadWebMFileData(const char* path, std::vector<uint8_t>& outData)
	{
		if (!path || !*path)
			return false;

		CMappedFile mappedFile;
		LPCVOID fileData = nullptr;
		if (!CEterPackManager::Instance().Get(mappedFile, path, &fileData, __FUNCTION__))
			return false;

		if (!fileData || mappedFile.Size() == 0)
			return false;

		outData.resize(mappedFile.Size());
		memcpy(outData.data(), fileData, mappedFile.Size());
		return true;
	}

	size_t ComputeAnimDelay(const WebMDecodeResult& decodeResult)
	{
		double fps = decodeResult.fps;
		if (fps <= 0.5)
			fps = 60.0;

		// Game loop ~60Hz: delay = ticks per source frame.
		size_t computed = static_cast<size_t>((60.0 / fps) + 0.5);
		if (computed < 1)
			computed = 1;
		if (computed > 12)
			computed = 12;
		return computed;
	}

	float ComputeFrameDurationSec(const WebMDecodeResult& decodeResult)
	{
		double fps = decodeResult.fps;
		if (fps <= 0.5)
			fps = 60.0;
		if (fps > 60.0)
			fps = 60.0;
		return static_cast<float>(1.0 / fps);
	}

	// White-backdrop chroma key is only for minigame overlays (dice/worldcup).
	// Fullscreen cinematic WebM (login background etc.) must stay fully opaque.
	bool WantWebMChromaKey(const char* path)
	{
		if (!path || !*path)
			return false;

		const std::string key = NormalizeWebMPath(path);
		return key.find("worldcup") != std::string::npos
			|| key.find("anim_goal") != std::string::npos
			|| key.find("anim_save") != std::string::npos
			|| key.find("/dice") != std::string::npos
			|| key.find("\\dice") != std::string::npos
			|| key.find("minigame") != std::string::npos
			|| key.find("spinwheel") != std::string::npos;
	}

	bool ShouldForceWebMOpaque(const char* path)
	{
		return !WantWebMChromaKey(path);
	}

	void ReleaseCacheImages(SWebMCacheEntry& entry)
	{
		for (CGraphicImage* pImage : entry.images)
			delete pImage;

		entry.images.clear();
		entry.uploadIndex = 0;
	}

	CGraphicImage* CreateCacheFrameImage(const std::vector<uint8_t>& tgaData)
	{
		if (tgaData.empty())
			return nullptr;

		CGraphicImage* pImage = new CGraphicImage(
			"",
			tgaData.data(),
			static_cast<int>(tgaData.size()),
			D3DX_FILTER_NONE);

		if (!pImage || pImage->IsEmpty())
		{
			delete pImage;
			return nullptr;
		}

		return pImage;
	}

	bool AreCacheImagesValid(const SWebMCacheEntry& entry)
	{
		if (entry.state != WEBM_CACHE_READY || entry.images.empty())
			return false;

		if (!entry.retainedFrames.empty() && entry.retainedFrames.size() != entry.images.size())
			return false;

		for (CGraphicImage* pImage : entry.images)
		{
			if (!pImage || pImage->IsEmpty())
				return false;
		}

		return true;
	}

	bool EnsureEntryTexturesReady(SWebMCacheEntry& entry)
	{
		if (entry.images.empty() || entry.retainedFrames.empty())
			return false;

		if (entry.images.size() != entry.retainedFrames.size())
			return false;

		bool allValid = true;

		for (size_t i = 0; i < entry.images.size(); ++i)
		{
			CGraphicImage* pImage = entry.images[i];
			if (pImage && !pImage->IsEmpty() && pImage->EnsureTextureReady())
				continue;

			delete pImage;

			pImage = CreateCacheFrameImage(entry.retainedFrames[i]);
			entry.images[i] = pImage;

			if (!pImage)
				allValid = false;
		}

		return allValid;
	}

	void UploadWebMTextures(SWebMCacheEntry& entry, int maxCount)
	{
		while (entry.uploadIndex < entry.decodeResult.frames.size() && maxCount-- > 0)
		{
			const WebMDecodedFrame& decodedFrame = entry.decodeResult.frames[entry.uploadIndex];
			if (decodedFrame.tgaData.empty())
			{
				++entry.uploadIndex;
				continue;
			}

			entry.retainedFrames.push_back(decodedFrame.tgaData);

			CGraphicImage* pImage = CreateCacheFrameImage(decodedFrame.tgaData);
			if (pImage)
				entry.images.push_back(pImage);

			++entry.uploadIndex;
		}

		if (entry.uploadIndex >= entry.decodeResult.frames.size())
		{
			entry.decodeResult.frames.clear();
			entry.decodeResult.frames.shrink_to_fit();
			entry.fileData.clear();
			entry.fileData.shrink_to_fit();

			if (entry.images.empty() || entry.retainedFrames.size() != entry.images.size())
			{
				entry.state = WEBM_CACHE_FAILED;
			}
			else
			{
				entry.state = WEBM_CACHE_READY;
				// Warm GPU textures before playback starts (avoids first-second hitch).
				EnsureEntryTexturesReady(entry);
			}
		}
	}

	std::shared_ptr<SWebMCacheEntry> GetOrCreateCacheEntry(const std::string& key)
	{
		std::lock_guard<std::mutex> lock(g_webmCacheMapMutex);
		auto it = g_webmCache.find(key);
		if (it != g_webmCache.end())
			return it->second;

		std::shared_ptr<SWebMCacheEntry> entry = std::make_shared<SWebMCacheEntry>();
		g_webmCache[key] = entry;
		return entry;
	}

	std::shared_ptr<SWebMCacheEntry> FindCacheEntry(const std::string& key)
	{
		std::lock_guard<std::mutex> lock(g_webmCacheMapMutex);
		auto it = g_webmCache.find(key);
		if (it == g_webmCache.end())
			return nullptr;
		return it->second;
	}

	void ResetCacheEntryForReload(SWebMCacheEntry& entry)
	{
		++entry.loadGeneration;
		ReleaseCacheImages(entry);
		entry.retainedFrames.clear();
		entry.decodeResult.frames.clear();
		entry.fileData.clear();
		entry.uploadIndex = 0;
		entry.state = WEBM_CACHE_NONE;
	}

	void StartAsyncDecode(std::shared_ptr<SWebMCacheEntry> entry, std::vector<uint8_t> fileData, uint32_t generation, bool forceOpaque)
	{
		g_webmActiveDecodes.fetch_add(1);
		std::thread([entry, generation, forceOpaque, fileData = std::move(fileData)]() mutable
		{
			WebMDecodeResult decodeResult;
			const bool decoded = DecodeWebMFromMemory(fileData.data(), fileData.size(), decodeResult, forceOpaque);
			fileData.clear();
			fileData.shrink_to_fit();

			{
				std::lock_guard<std::mutex> lock(entry->mutex);
				if (entry->loadGeneration == generation && entry->state == WEBM_CACHE_DECODING)
				{
					if (!decoded || decodeResult.frames.empty())
					{
						entry->state = WEBM_CACHE_FAILED;
					}
					else
					{
						entry->decodeResult = std::move(decodeResult);
						entry->animDelay = ComputeAnimDelay(entry->decodeResult);
						entry->frameDurationSec = ComputeFrameDurationSec(entry->decodeResult);
						entry->state = WEBM_CACHE_UPLOADING;
					}
				}
			}

			g_webmActiveDecodes.fetch_sub(1);
		}).detach();
	}

	void PumpQueuedDecodes()
	{
		if (g_webmActiveDecodes.load() >= WEBM_MAX_CONCURRENT_DECODES)
			return;

		std::vector<std::shared_ptr<SWebMCacheEntry>> toStart;
		{
			std::lock_guard<std::mutex> lock(g_webmCacheMapMutex);
			for (auto& pair : g_webmCache)
			{
				if (g_webmActiveDecodes.load() + static_cast<int>(toStart.size()) >= WEBM_MAX_CONCURRENT_DECODES)
					break;

				std::lock_guard<std::mutex> entryLock(pair.second->mutex);
				if (pair.second->state != WEBM_CACHE_QUEUED)
					continue;
				if (pair.second->fileData.empty())
				{
					pair.second->state = WEBM_CACHE_FAILED;
					continue;
				}

				pair.second->state = WEBM_CACHE_DECODING;
				toStart.push_back(pair.second);
			}
		}

		for (auto& entry : toStart)
		{
			std::vector<uint8_t> fileData;
			uint32_t generation = 0;
			bool forceOpaque = true;
			{
				std::lock_guard<std::mutex> entryLock(entry->mutex);
				fileData.swap(entry->fileData);
				generation = entry->loadGeneration;
				forceOpaque = entry->forceOpaque;
			}
			StartAsyncDecode(entry, std::move(fileData), generation, forceOpaque);
		}
	}

	bool SyncDecodeAndUpload(SWebMCacheEntry& entry, const char* path)
	{
		std::lock_guard<std::mutex> entryLock(entry.mutex);

		ResetCacheEntryForReload(entry);

		if (!ReadWebMFileData(path, entry.fileData))
		{
			entry.state = WEBM_CACHE_FAILED;
			return false;
		}

		WebMDecodeResult decodeResult;
		if (!DecodeWebMFromMemory(entry.fileData.data(), entry.fileData.size(), decodeResult, ShouldForceWebMOpaque(path)) || decodeResult.frames.empty())
		{
			entry.state = WEBM_CACHE_FAILED;
			return false;
		}

		entry.decodeResult = std::move(decodeResult);
		entry.animDelay = ComputeAnimDelay(entry.decodeResult);
		entry.frameDurationSec = ComputeFrameDurationSec(entry.decodeResult);
		entry.state = WEBM_CACHE_UPLOADING;

		const int frameCount = static_cast<int>(entry.decodeResult.frames.size());
		UploadWebMTextures(entry, frameCount + 1);
		return entry.state == WEBM_CACHE_READY;
	}
}

void WebMCache_PreloadClip(const char* path)
{
	const std::string key = NormalizeWebMPath(path);
	if (key.empty())
		return;

	// Never fully decode long/login cinematics into VRAM cache (causes multi-second hitch).
	if (WebMPathShouldStream(path))
		return;

	std::shared_ptr<SWebMCacheEntry> entry = GetOrCreateCacheEntry(key);
	{
		std::lock_guard<std::mutex> entryLock(entry->mutex);

		if (entry->state == WEBM_CACHE_READY || entry->state == WEBM_CACHE_DECODING ||
			entry->state == WEBM_CACHE_UPLOADING || entry->state == WEBM_CACHE_QUEUED)
			return;

		if (entry->state == WEBM_CACHE_FAILED)
			ResetCacheEntryForReload(*entry);

		std::vector<uint8_t> fileData;
		if (!ReadWebMFileData(path, fileData))
		{
			entry->state = WEBM_CACHE_FAILED;
			return;
		}

		++entry->loadGeneration;
		entry->forceOpaque = ShouldForceWebMOpaque(path);
		entry->fileData = std::move(fileData);
		entry->state = WEBM_CACHE_QUEUED;
	}

	PumpQueuedDecodes();
}

void WebMCache_ProcessPendingUploads(int maxTexturesPerFrame)
{
	PumpQueuedDecodes();

	if (maxTexturesPerFrame <= 0)
		return;

	std::vector<std::pair<std::string, std::shared_ptr<SWebMCacheEntry>>> uploadingEntries;
	{
		std::lock_guard<std::mutex> lock(g_webmCacheMapMutex);
		uploadingEntries.reserve(g_webmCache.size());
		for (auto& pair : g_webmCache)
		{
			std::lock_guard<std::mutex> entryLock(pair.second->mutex);
			if (pair.second->state == WEBM_CACHE_UPLOADING)
				uploadingEntries.emplace_back(pair.first, pair.second);
		}
	}

	int remainingBudget = maxTexturesPerFrame;
	for (const auto& uploadEntry : uploadingEntries)
	{
		if (remainingBudget <= 0)
			break;

		std::lock_guard<std::mutex> entryLock(uploadEntry.second->mutex);
		if (uploadEntry.second->state != WEBM_CACHE_UPLOADING)
			continue;

		const size_t uploadedBefore = uploadEntry.second->uploadIndex;
		UploadWebMTextures(*uploadEntry.second, remainingBudget);
		remainingBudget -= static_cast<int>(uploadEntry.second->uploadIndex - uploadedBefore);
	}
}

bool WebMCache_IsClipReady(const char* path)
{
	const std::string key = NormalizeWebMPath(path);
	std::shared_ptr<SWebMCacheEntry> entry = FindCacheEntry(key);
	if (!entry)
		return false;

	std::lock_guard<std::mutex> entryLock(entry->mutex);
	if (entry->state != WEBM_CACHE_READY)
		return false;

	// Require GPU textures warm — READY alone is not enough to start playback.
	if (!EnsureEntryTexturesReady(*entry))
		return false;

	return AreCacheImagesValid(*entry);
}

bool WebMCache_PrepareClip(const char* path, bool allowSyncFallback)
{
	const std::string key = NormalizeWebMPath(path);
	if (key.empty())
		return false;

	std::shared_ptr<SWebMCacheEntry> entry = GetOrCreateCacheEntry(key);
	{
		std::lock_guard<std::mutex> entryLock(entry->mutex);
		if (AreCacheImagesValid(*entry))
		{
			EnsureEntryTexturesReady(*entry);
			return AreCacheImagesValid(*entry);
		}

		if (entry->state == WEBM_CACHE_READY)
			ResetCacheEntryForReload(*entry);
	}

	bool shouldPreload = false;
	{
		std::lock_guard<std::mutex> entryLock(entry->mutex);
		shouldPreload = (entry->state == WEBM_CACHE_NONE || entry->state == WEBM_CACHE_FAILED);
	}
	if (shouldPreload)
		WebMCache_PreloadClip(path);

	for (int waitStep = 0; waitStep < 3000; ++waitStep)
	{
		// Burst-finish GPU uploads while waiting (do not drip 6/frame during prepare).
		{
			std::lock_guard<std::mutex> entryLock(entry->mutex);
			if (entry->state == WEBM_CACHE_UPLOADING)
			{
				const int remaining = static_cast<int>(entry->decodeResult.frames.size() - entry->uploadIndex) + 1;
				UploadWebMTextures(*entry, remaining > 0 ? remaining : WEBM_BURST_TEXTURE_UPLOADS);
			}
		}

		WebMCache_ProcessPendingUploads(WEBM_BURST_TEXTURE_UPLOADS);

		{
			std::lock_guard<std::mutex> entryLock(entry->mutex);
			if (AreCacheImagesValid(*entry))
			{
				EnsureEntryTexturesReady(*entry);
				return AreCacheImagesValid(*entry);
			}
			if (entry->state == WEBM_CACHE_FAILED)
				break;
			if (entry->state == WEBM_CACHE_UPLOADING || entry->state == WEBM_CACHE_DECODING)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
				continue;
			}
			if (entry->state == WEBM_CACHE_NONE)
				break;
		}

		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}

	if (!allowSyncFallback)
		return WebMCache_IsClipReady(path);

	return SyncDecodeAndUpload(*entry, path);
}

bool WebMCache_ForceReloadClip(const char* path)
{
	const std::string key = NormalizeWebMPath(path);
	if (key.empty())
		return false;

	std::shared_ptr<SWebMCacheEntry> entry = GetOrCreateCacheEntry(key);
	return SyncDecodeAndUpload(*entry, path);
}

bool WebMCache_AttachClipInstances(
	const char* path,
	std::vector<CGraphicExpandedImageInstance*>& outInstances,
	size_t& outDelay,
	float& outFrameDurationSec)
{
	outFrameDurationSec = 1.0f / 60.0f;

	const std::string key = NormalizeWebMPath(path);
	std::shared_ptr<SWebMCacheEntry> entry = FindCacheEntry(key);
	if (!entry)
		return false;

	std::lock_guard<std::mutex> entryLock(entry->mutex);
	if (!EnsureEntryTexturesReady(*entry) || !AreCacheImagesValid(*entry))
		return false;

	outInstances.clear();
	outInstances.reserve(entry->images.size());

	for (CGraphicImage* pImage : entry->images)
	{
		if (!pImage || !pImage->EnsureTextureReady())
		{
			for (CGraphicExpandedImageInstance* pInst : outInstances)
				CGraphicExpandedImageInstance::Delete(pInst);
			outInstances.clear();
			return false;
		}

		CGraphicExpandedImageInstance* pImageInstance = CGraphicExpandedImageInstance::New();
		pImageInstance->SetImagePointer(pImage);

		if (pImageInstance->IsEmpty())
		{
			CGraphicExpandedImageInstance::Delete(pImageInstance);
			for (CGraphicExpandedImageInstance* pInst : outInstances)
				CGraphicExpandedImageInstance::Delete(pInst);
			outInstances.clear();
			return false;
		}

		outInstances.push_back(pImageInstance);
	}

	if (outInstances.empty() || outInstances.size() != entry->images.size())
	{
		for (CGraphicExpandedImageInstance* pInst : outInstances)
			CGraphicExpandedImageInstance::Delete(pInst);
		outInstances.clear();
		return false;
	}

	outDelay = entry->animDelay;
	outFrameDurationSec = entry->frameDurationSec;
	if (outFrameDurationSec <= 0.0f)
		outFrameDurationSec = 1.0f / 60.0f;
	return true;
}
