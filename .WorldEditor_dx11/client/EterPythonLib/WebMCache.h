#pragma once

#include <cstddef>
#include <vector>

class CGraphicExpandedImageInstance;

void WebMCache_PreloadClip(const char* path);
void WebMCache_ProcessPendingUploads(int maxTexturesPerFrame);
bool WebMCache_IsClipReady(const char* path);
bool WebMCache_PrepareClip(const char* path, bool allowSyncFallback);
bool WebMCache_AttachClipInstances(
	const char* path,
	std::vector<CGraphicExpandedImageInstance*>& outInstances,
	size_t& outDelay,
	float& outFrameDurationSec);
bool WebMCache_ForceReloadClip(const char* path);
