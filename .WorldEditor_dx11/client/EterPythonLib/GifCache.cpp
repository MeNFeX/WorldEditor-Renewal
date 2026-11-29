#include "StdAfx.h"
#include "GifCache.h"

#include "../eterLib/GrpImage.h"
#include "../eterLib/GrpExpandedImageInstance.h"
#include "../eterLib/GrpTexture.h"
#include "../eterPack/EterPackManager.h"
#include "../eterBase/Timer.h"

#include <gif_lib.h>
#include <algorithm>
#include <array>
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
	constexpr int GIF_MAX_TEXTURE_UPLOADS_PER_FRAME = 6;

	enum EGifCacheState
	{
		GIF_CACHE_NONE = 0,
		GIF_CACHE_DECODING,
		GIF_CACHE_UPLOADING,
		GIF_CACHE_READY,
		GIF_CACHE_FAILED,
	};

	struct SGifDecodeResult
	{
		std::vector<std::vector<uint8_t>> frames;
		int canvasWidth = 0;
		int canvasHeight = 0;
		size_t animDelay = 2;
	};

	struct SGifCacheEntry
	{
		EGifCacheState state = GIF_CACHE_NONE;
		SGifDecodeResult decodeResult;
		std::vector<CGraphicImage*> images;
		std::vector<std::vector<uint8_t>> retainedFrames;
		size_t uploadIndex = 0;
		int canvasWidth = 0;
		int canvasHeight = 0;
		size_t animDelay = 2;
		uint32_t loadGeneration = 0;
		std::mutex mutex;
	};

	std::map<std::string, std::shared_ptr<SGifCacheEntry>> g_gifCache;
	std::mutex g_gifCacheMapMutex;

	std::string NormalizeGifPath(const char* path)
	{
		if (!path)
			return "";

		std::string normalized(path);
		std::transform(normalized.begin(), normalized.end(), normalized.begin(),
			[](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
		return normalized;
	}

	bool RawFrameToTGAImage(int width, int height, const std::vector<uint8_t>& canvas, std::vector<uint8_t>& outData)
	{
		if (width <= 0 || height <= 0 || canvas.size() < static_cast<size_t>(width * height * 4))
		{
			TraceError("RawFrameToTGAImage: Invalid canvas size.");
			return false;
		}

		std::array<uint8_t, 18> header = { 0 };
		header[2] = 2;
		header[12] = width & 0xFF;
		header[13] = (width >> 8) & 0xFF;
		header[14] = height & 0xFF;
		header[15] = (height >> 8) & 0xFF;
		header[16] = 32;

		outData.clear();
		outData.insert(outData.end(), header.begin(), header.end());

		for (int y = height - 1; y >= 0; --y)
		{
			const size_t rowOffset = static_cast<size_t>(y * width * 4);
			outData.insert(outData.end(), canvas.begin() + rowOffset, canvas.begin() + rowOffset + width * 4);
		}

		return true;
	}

	bool GifIsTransparentIndex(const GraphicsControlBlock& gcb, GifByteType colorIndex)
	{
		return gcb.TransparentColor >= 0 && colorIndex == gcb.TransparentColor;
	}

	void GifFlattenBackgroundToAlpha(const GifFileType* gifFile, std::vector<uint8_t>& canvas, int canvasWidth, int canvasHeight)
	{
		if (!gifFile || !gifFile->SColorMap)
			return;

		if (gifFile->SBackGroundColor < 0 || gifFile->SBackGroundColor >= gifFile->SColorMap->ColorCount)
			return;

		const GifColorType& bgColor = gifFile->SColorMap->Colors[gifFile->SBackGroundColor];

		for (int y = 0; y < canvasHeight; ++y)
		{
			for (int x = 0; x < canvasWidth; ++x)
			{
				uint8_t* pixel = &canvas[(y * canvasWidth + x) * 4];
				if (pixel[0] == bgColor.Blue && pixel[1] == bgColor.Green && pixel[2] == bgColor.Red)
					pixel[3] = 0;
			}
		}
	}

	void GifClearCanvasRect(std::vector<uint8_t>& canvas, int canvasWidth, int canvasHeight, int left, int top, int width, int height)
	{
		for (int y = 0; y < height; ++y)
		{
			for (int x = 0; x < width; ++x)
			{
				const int canvasX = left + x;
				const int canvasY = top + y;
				if (canvasX < 0 || canvasY < 0 || canvasX >= canvasWidth || canvasY >= canvasHeight)
					continue;

				uint8_t* pixel = &canvas[(canvasY * canvasWidth + canvasX) * 4];
				pixel[0] = pixel[1] = pixel[2] = pixel[3] = 0;
			}
		}
	}

	void GifDefringeCanvas(std::vector<uint8_t>& canvas, int canvasWidth, int canvasHeight)
	{
		if (canvasWidth <= 0 || canvasHeight <= 0)
			return;

		std::vector<uint8_t> copy = canvas;

		for (int y = 0; y < canvasHeight; ++y)
		{
			for (int x = 0; x < canvasWidth; ++x)
			{
				const size_t offset = static_cast<size_t>((y * canvasWidth + x) * 4);
				if (copy[offset + 3] != 0)
					continue;

				int sumR = 0;
				int sumG = 0;
				int sumB = 0;
				int count = 0;

				for (int ny = y - 1; ny <= y + 1; ++ny)
				{
					for (int nx = x - 1; nx <= x + 1; ++nx)
					{
						if (nx == x && ny == y)
							continue;
						if (nx < 0 || ny < 0 || nx >= canvasWidth || ny >= canvasHeight)
							continue;

						const size_t neighborOffset = static_cast<size_t>((ny * canvasWidth + nx) * 4);
						if (copy[neighborOffset + 3] == 0)
							continue;

						sumB += copy[neighborOffset + 0];
						sumG += copy[neighborOffset + 1];
						sumR += copy[neighborOffset + 2];
						++count;
					}
				}

				if (count > 0)
				{
					canvas[offset + 0] = static_cast<uint8_t>(sumB / count);
					canvas[offset + 1] = static_cast<uint8_t>(sumG / count);
					canvas[offset + 2] = static_cast<uint8_t>(sumR / count);
				}
			}
		}
	}

	void GifDrawSavedImage(GifFileType* gifFile, int frameIndex, std::vector<uint8_t>& canvas, int canvasWidth, int canvasHeight)
	{
		if (!gifFile || frameIndex < 0 || frameIndex >= gifFile->ImageCount)
			return;

		SavedImage* savedImage = &gifFile->SavedImages[frameIndex];
		if (!savedImage->RasterBits)
			return;

		GifImageDesc& imageDesc = savedImage->ImageDesc;
		ColorMapObject* colorMap = imageDesc.ColorMap ? imageDesc.ColorMap : gifFile->SColorMap;
		if (!colorMap)
			return;

		GraphicsControlBlock gcb;
		gcb.TransparentColor = NO_TRANSPARENT_COLOR;
		DGifSavedExtensionToGCB(gifFile, frameIndex, &gcb);

		const int left = imageDesc.Left;
		const int top = imageDesc.Top;
		const int width = imageDesc.Width;
		const int height = imageDesc.Height;

		for (int y = 0; y < height; ++y)
		{
			for (int x = 0; x < width; ++x)
			{
				const int canvasX = left + x;
				const int canvasY = top + y;
				if (canvasX < 0 || canvasY < 0 || canvasX >= canvasWidth || canvasY >= canvasHeight)
					continue;

				const GifByteType colorIndex = savedImage->RasterBits[y * width + x];
				if (GifIsTransparentIndex(gcb, colorIndex))
					continue;

				if (colorIndex >= colorMap->ColorCount)
					continue;

				const GifColorType& gifColor = colorMap->Colors[colorIndex];
				uint8_t* pixel = &canvas[(canvasY * canvasWidth + canvasX) * 4];
				pixel[0] = gifColor.Blue;
				pixel[1] = gifColor.Green;
				pixel[2] = gifColor.Red;
				pixel[3] = 0xFF;
			}
		}
	}

	bool ComposeGifAnimationFrame(GifFileType* gifFile, int targetFrameIndex, std::vector<uint8_t>& outData)
	{
		if (!gifFile || targetFrameIndex < 0 || targetFrameIndex >= gifFile->ImageCount)
			return false;

		const int canvasWidth = gifFile->SWidth;
		const int canvasHeight = gifFile->SHeight;
		if (canvasWidth <= 0 || canvasHeight <= 0)
			return false;

		std::vector<uint8_t> canvas(static_cast<size_t>(canvasWidth * canvasHeight * 4), 0);
		std::vector<uint8_t> backupBeforeFrame;

		for (int frameIndex = 0; frameIndex <= targetFrameIndex; ++frameIndex)
		{
			if (frameIndex > 0)
			{
				GraphicsControlBlock prevGcb;
				prevGcb.DisposalMode = DISPOSAL_UNSPECIFIED;
				prevGcb.TransparentColor = NO_TRANSPARENT_COLOR;
				if (DGifSavedExtensionToGCB(gifFile, frameIndex - 1, &prevGcb) == GIF_OK)
				{
					SavedImage* prevImage = &gifFile->SavedImages[frameIndex - 1];
					const int left = prevImage->ImageDesc.Left;
					const int top = prevImage->ImageDesc.Top;
					const int width = prevImage->ImageDesc.Width;
					const int height = prevImage->ImageDesc.Height;

					if (prevGcb.DisposalMode == DISPOSE_BACKGROUND)
					{
						GifClearCanvasRect(canvas, canvasWidth, canvasHeight, left, top, width, height);
					}
					else if (prevGcb.DisposalMode == DISPOSE_PREVIOUS && !backupBeforeFrame.empty())
					{
						canvas = backupBeforeFrame;
					}
				}
			}

			backupBeforeFrame = canvas;
			GifDrawSavedImage(gifFile, frameIndex, canvas, canvasWidth, canvasHeight);
		}

		GifFlattenBackgroundToAlpha(gifFile, canvas, canvasWidth, canvasHeight);
		GifDefringeCanvas(canvas, canvasWidth, canvasHeight);
		return RawFrameToTGAImage(canvasWidth, canvasHeight, canvas, outData);
	}

	struct GifMemoryReader
	{
		const BYTE* data;
		size_t size;
		size_t pos;
	};

	int GifReadFromMemory(GifFileType* gif, GifByteType* buf, int count)
	{
		GifMemoryReader* reader = (GifMemoryReader*)gif->UserData;
		if (!reader || !reader->data)
			return 0;

		size_t remaining = reader->size - reader->pos;
		size_t toRead = (size_t)count < remaining ? (size_t)count : remaining;

		if (toRead > 0)
		{
			memcpy(buf, reader->data + reader->pos, toRead);
			reader->pos += toRead;
		}

		return (int)toRead;
	}

	size_t ComputeGifAnimDelay(GifFileType* gifFile)
	{
		if (!gifFile || gifFile->ImageCount <= 0)
			return 2;

		unsigned int totalDelayCs = 0;
		unsigned int delayFrameCount = 0;

		for (int i = 0; i < gifFile->ImageCount; ++i)
		{
			GraphicsControlBlock gcb;
			if (DGifSavedExtensionToGCB(gifFile, i, &gcb) != GIF_OK)
				continue;

			unsigned int delayCs = gcb.DelayTime;
			if (delayCs == 0)
				delayCs = 10;

			totalDelayCs += delayCs;
			++delayFrameCount;
		}

		if (delayFrameCount == 0)
			return 2;

		const unsigned int avgDelayCs = totalDelayCs / delayFrameCount;
		size_t computed = (avgDelayCs * 60 + 50) / 100;
		if (computed < 1)
			computed = 1;
		if (computed > 2)
			computed = 2;
		return computed;
	}

	bool DecodeGifFromMemory(const uint8_t* fileData, size_t fileSize, SGifDecodeResult& outResult)
	{
		if (!fileData || fileSize == 0)
			return false;

		GifMemoryReader memReader;
		memReader.data = fileData;
		memReader.size = fileSize;
		memReader.pos = 0;

		int error = 0;
		GifFileType* gif = DGifOpen(&memReader, GifReadFromMemory, &error);
		if (!gif)
		{
			const char* c_szError = GifErrorString(error);
			TraceError("Failed to open GIF from memory with error: %s", c_szError ? c_szError : "unknown");
			return false;
		}

		if (DGifSlurp(gif) == GIF_ERROR)
		{
			TraceError("Failed to read GIF from memory");
			DGifCloseFile(gif, &error);
			return false;
		}

		outResult.frames.clear();
		outResult.canvasWidth = gif->SWidth;
		outResult.canvasHeight = gif->SHeight;
		outResult.animDelay = ComputeGifAnimDelay(gif);

		for (int i = 0; i < gif->ImageCount; ++i)
		{
			std::vector<uint8_t> tgaBuffer;
			if (!ComposeGifAnimationFrame(gif, i, tgaBuffer))
				continue;

			outResult.frames.push_back(std::move(tgaBuffer));
		}

		DGifCloseFile(gif, &error);

		if (outResult.frames.empty())
		{
			TraceError("Failed to load GIF from memory: no valid frames.");
			return false;
		}

		return true;
	}

	bool ReadGifFileData(const char* path, std::vector<uint8_t>& outData)
	{
		if (!path || !*path)
			return false;

		CMappedFile mappedFile;
		LPCVOID fileData = nullptr;

		if (!CEterPackManager::Instance().Get(mappedFile, path, &fileData, __FUNCTION__))
		{
			TraceError("Failed to load GIF from pack: %s", path);
			return false;
		}

		if (!fileData || mappedFile.Size() == 0)
			return false;

		outData.resize(mappedFile.Size());
		memcpy(outData.data(), fileData, mappedFile.Size());
		return true;
	}

	bool DecodeGifFromPath(const char* path, SGifDecodeResult& outResult)
	{
		std::vector<uint8_t> fileData;
		if (!ReadGifFileData(path, fileData))
			return false;

		return DecodeGifFromMemory(fileData.data(), fileData.size(), outResult);
	}

	void ReleaseCacheImages(SGifCacheEntry& entry)
	{
		for (CGraphicImage* pImage : entry.images)
			delete pImage;

		entry.images.clear();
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

	bool AreCacheImagesValid(const SGifCacheEntry& entry)
	{
		if (entry.state != GIF_CACHE_READY || entry.images.empty())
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

	bool EnsureEntryTexturesReady(SGifCacheEntry& entry)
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

	std::shared_ptr<SGifCacheEntry> GetOrCreateCacheEntry(const std::string& key)
	{
		std::lock_guard<std::mutex> lock(g_gifCacheMapMutex);
		auto it = g_gifCache.find(key);
		if (it != g_gifCache.end())
			return it->second;

		std::shared_ptr<SGifCacheEntry> entry = std::make_shared<SGifCacheEntry>();
		g_gifCache[key] = entry;
		return entry;
	}

	std::shared_ptr<SGifCacheEntry> FindCacheEntry(const std::string& key)
	{
		std::lock_guard<std::mutex> lock(g_gifCacheMapMutex);
		auto it = g_gifCache.find(key);
		if (it == g_gifCache.end())
			return nullptr;
		return it->second;
	}

	void ResetCacheEntryForReload(SGifCacheEntry& entry)
	{
		++entry.loadGeneration;
		ReleaseCacheImages(entry);
		entry.retainedFrames.clear();
		entry.decodeResult.frames.clear();
		entry.canvasWidth = 0;
		entry.canvasHeight = 0;
		entry.animDelay = 2;
		entry.uploadIndex = 0;
		entry.state = GIF_CACHE_NONE;
	}

	void UploadGifTextures(SGifCacheEntry& entry, int maxCount)
	{
		while (entry.uploadIndex < entry.decodeResult.frames.size() && maxCount-- > 0)
		{
			const std::vector<uint8_t>& frameData = entry.decodeResult.frames[entry.uploadIndex];
			if (frameData.empty())
			{
				++entry.uploadIndex;
				continue;
			}

			entry.retainedFrames.push_back(frameData);

			CGraphicImage* pImage = CreateCacheFrameImage(frameData);
			if (pImage)
				entry.images.push_back(pImage);

			++entry.uploadIndex;
		}

		if (entry.uploadIndex >= entry.decodeResult.frames.size())
		{
			entry.decodeResult.frames.clear();
			entry.decodeResult.frames.shrink_to_fit();

			if (entry.images.empty() || entry.retainedFrames.size() != entry.images.size())
				entry.state = GIF_CACHE_FAILED;
			else
				entry.state = GIF_CACHE_READY;
		}
	}

	void StartAsyncDecode(std::shared_ptr<SGifCacheEntry> entry, std::vector<uint8_t> fileData, uint32_t generation)
	{
		std::thread([entry, generation, fileData = std::move(fileData)]() mutable
		{
			SGifDecodeResult decodeResult;
			const bool decoded = DecodeGifFromMemory(fileData.data(), fileData.size(), decodeResult);
			fileData.clear();
			fileData.shrink_to_fit();

			std::lock_guard<std::mutex> lock(entry->mutex);
			if (entry->loadGeneration != generation || entry->state != GIF_CACHE_DECODING)
				return;

			if (!decoded || decodeResult.frames.empty())
			{
				entry->state = GIF_CACHE_FAILED;
				return;
			}

			entry->decodeResult = std::move(decodeResult);
			entry->canvasWidth = entry->decodeResult.canvasWidth;
			entry->canvasHeight = entry->decodeResult.canvasHeight;
			entry->animDelay = entry->decodeResult.animDelay;
			entry->state = GIF_CACHE_UPLOADING;
		}).detach();
	}

	bool SyncDecodeAndUpload(SGifCacheEntry& entry, const char* path)
	{
		std::lock_guard<std::mutex> entryLock(entry.mutex);

		ResetCacheEntryForReload(entry);

		SGifDecodeResult decodeResult;
		if (!DecodeGifFromPath(path, decodeResult))
		{
			entry.state = GIF_CACHE_FAILED;
			return false;
		}

		entry.decodeResult = std::move(decodeResult);
		entry.canvasWidth = entry.decodeResult.canvasWidth;
		entry.canvasHeight = entry.decodeResult.canvasHeight;
		entry.animDelay = entry.decodeResult.animDelay;
		entry.state = GIF_CACHE_UPLOADING;

		const int frameCount = static_cast<int>(entry.decodeResult.frames.size());
		UploadGifTextures(entry, frameCount + 1);
		return entry.state == GIF_CACHE_READY;
	}
}

void GifCache_PreloadGif(const char* path)
{
	const std::string key = NormalizeGifPath(path);
	if (key.empty())
		return;

	std::shared_ptr<SGifCacheEntry> entry = GetOrCreateCacheEntry(key);
	std::lock_guard<std::mutex> entryLock(entry->mutex);

	if (entry->state == GIF_CACHE_READY || entry->state == GIF_CACHE_DECODING || entry->state == GIF_CACHE_UPLOADING)
		return;

	if (entry->state == GIF_CACHE_FAILED)
		ResetCacheEntryForReload(*entry);

	std::vector<uint8_t> fileData;
	if (!ReadGifFileData(path, fileData))
	{
		entry->state = GIF_CACHE_FAILED;
		return;
	}

	++entry->loadGeneration;
	const uint32_t generation = entry->loadGeneration;
	entry->state = GIF_CACHE_DECODING;
	StartAsyncDecode(entry, std::move(fileData), generation);
}

void GifCache_ProcessPendingUploads(int maxTexturesPerFrame)
{
	if (maxTexturesPerFrame <= 0)
		return;

	std::vector<std::pair<std::string, std::shared_ptr<SGifCacheEntry>>> uploadingEntries;
	{
		std::lock_guard<std::mutex> lock(g_gifCacheMapMutex);
		uploadingEntries.reserve(g_gifCache.size());
		for (auto& pair : g_gifCache)
		{
			std::lock_guard<std::mutex> entryLock(pair.second->mutex);
			if (pair.second->state == GIF_CACHE_UPLOADING)
				uploadingEntries.emplace_back(pair.first, pair.second);
		}
	}

	int remainingBudget = maxTexturesPerFrame;
	for (const auto& uploadEntry : uploadingEntries)
	{
		if (remainingBudget <= 0)
			break;

		std::lock_guard<std::mutex> entryLock(uploadEntry.second->mutex);
		if (uploadEntry.second->state != GIF_CACHE_UPLOADING)
			continue;

		const size_t uploadedBefore = uploadEntry.second->uploadIndex;
		UploadGifTextures(*uploadEntry.second, remainingBudget);
		remainingBudget -= static_cast<int>(uploadEntry.second->uploadIndex - uploadedBefore);
	}
}

bool GifCache_IsGifReady(const char* path)
{
	const std::string key = NormalizeGifPath(path);
	std::shared_ptr<SGifCacheEntry> entry = FindCacheEntry(key);
	if (!entry)
		return false;

	std::lock_guard<std::mutex> entryLock(entry->mutex);
	return AreCacheImagesValid(*entry);
}

bool GifCache_PrepareGif(const char* path, bool allowSyncFallback)
{
	const std::string key = NormalizeGifPath(path);
	if (key.empty())
		return false;

	std::shared_ptr<SGifCacheEntry> entry = GetOrCreateCacheEntry(key);
	{
		std::lock_guard<std::mutex> entryLock(entry->mutex);
		if (AreCacheImagesValid(*entry))
		{
			EnsureEntryTexturesReady(*entry);
			return AreCacheImagesValid(*entry);
		}

		if (entry->state == GIF_CACHE_READY)
			ResetCacheEntryForReload(*entry);
	}

	bool shouldPreload = false;
	{
		std::lock_guard<std::mutex> entryLock(entry->mutex);
		shouldPreload = (entry->state == GIF_CACHE_NONE || entry->state == GIF_CACHE_FAILED);
	}
	if (shouldPreload)
		GifCache_PreloadGif(path);

	if (!allowSyncFallback)
		return GifCache_IsGifReady(path);

	for (int waitStep = 0; waitStep < 3000; ++waitStep)
	{
		GifCache_ProcessPendingUploads(GIF_MAX_TEXTURE_UPLOADS_PER_FRAME * 8);

		{
			std::lock_guard<std::mutex> entryLock(entry->mutex);
			if (AreCacheImagesValid(*entry))
			{
				EnsureEntryTexturesReady(*entry);
				return AreCacheImagesValid(*entry);
			}
			if (entry->state == GIF_CACHE_FAILED)
				break;
			if (entry->state == GIF_CACHE_UPLOADING || entry->state == GIF_CACHE_DECODING)
				continue;
			if (entry->state == GIF_CACHE_NONE)
				break;
		}

		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}

	if (!allowSyncFallback)
		return GifCache_IsGifReady(path);

	return SyncDecodeAndUpload(*entry, path);
}

bool GifCache_ForceReloadGif(const char* path)
{
	const std::string key = NormalizeGifPath(path);
	if (key.empty())
		return false;

	std::shared_ptr<SGifCacheEntry> entry = GetOrCreateCacheEntry(key);
	return SyncDecodeAndUpload(*entry, path);
}

bool GifCache_AttachGifInstances(
	const char* path,
	std::vector<CGraphicExpandedImageInstance*>& outInstances,
	size_t& outDelay,
	int& outCanvasWidth,
	int& outCanvasHeight)
{
	const std::string key = NormalizeGifPath(path);
	std::shared_ptr<SGifCacheEntry> entry = FindCacheEntry(key);
	if (!entry)
		return false;

	std::lock_guard<std::mutex> entryLock(entry->mutex);
	if (!AreCacheImagesValid(*entry) && !EnsureEntryTexturesReady(*entry))
		return false;

	if (!AreCacheImagesValid(*entry))
		return false;

	outInstances.clear();
	outInstances.reserve(entry->images.size());

	for (CGraphicImage* pImage : entry->images)
	{
		if (!pImage)
			continue;

		if (!pImage->EnsureTextureReady())
			continue;

		CGraphicExpandedImageInstance* pImageInstance = CGraphicExpandedImageInstance::New();
		pImageInstance->SetImagePointer(pImage);

		if (pImageInstance->IsEmpty())
		{
			CGraphicExpandedImageInstance::Delete(pImageInstance);
			continue;
		}

		outInstances.push_back(pImageInstance);
	}

	if (outInstances.empty())
		return false;

	outDelay = entry->animDelay;
	outCanvasWidth = entry->canvasWidth;
	outCanvasHeight = entry->canvasHeight;
	return true;
}

CGraphicTexture* GifCache_GetAnimatedFrameTexture(const char* path)
{
	if (!path || !*path)
		return nullptr;

	GifCache_ProcessPendingUploads(2);
	if (!GifCache_PrepareGif(path, true))
		return nullptr;

	const std::string key = NormalizeGifPath(path);
	std::shared_ptr<SGifCacheEntry> entry = FindCacheEntry(key);
	if (!entry)
		return nullptr;

	std::lock_guard<std::mutex> entryLock(entry->mutex);
	if (!AreCacheImagesValid(*entry) && !EnsureEntryTexturesReady(*entry))
		return nullptr;
	if (!AreCacheImagesValid(*entry) || entry->images.empty())
		return nullptr;

	size_t delayTicks = entry->animDelay;
	if (delayTicks < 1)
		delayTicks = 2;

	// Same timing model as CAniImageBox: delay counted in ~60Hz ticks.
	const DWORD frameMs = static_cast<DWORD>((delayTicks * 1000) / 60);
	const DWORD safeFrameMs = frameMs < 16 ? 16 : frameMs;
	const size_t frameCount = entry->images.size();
	const size_t frameIndex = (static_cast<size_t>(ELTimer_GetMSec() / safeFrameMs)) % frameCount;

	CGraphicImage* pImage = entry->images[frameIndex];
	if (!pImage)
		return nullptr;
	if (!pImage->EnsureTextureReady())
		return nullptr;

	CGraphicTexture* pTexture = pImage->GetTexturePointer();
	if (!pTexture || !pTexture->GetD3DTexture())
		return nullptr;
	return pTexture;
}
