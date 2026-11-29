#pragma once

#include <cstddef>
#include <vector>

class CGraphicExpandedImageInstance;
class CGraphicTexture;

void GifCache_PreloadGif(const char* path);
void GifCache_ProcessPendingUploads(int maxTexturesPerFrame);
bool GifCache_IsGifReady(const char* path);
bool GifCache_PrepareGif(const char* path, bool allowSyncFallback = true);
bool GifCache_ForceReloadGif(const char* path);
bool GifCache_AttachGifInstances(
	const char* path,
	std::vector<CGraphicExpandedImageInstance*>& outInstances,
	size_t& outDelay,
	int& outCanvasWidth,
	int& outCanvasHeight);

// Returns current animated frame texture for 3D/decal rendering (null if not ready).
CGraphicTexture* GifCache_GetAnimatedFrameTexture(const char* path);
