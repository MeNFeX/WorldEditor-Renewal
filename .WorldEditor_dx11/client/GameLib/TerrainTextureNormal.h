#pragma once

#include "../PRTerrainLib/TextureSet.h"

// Loads optional per-tile normal maps using the naming rule:
//   grass.dds  ->  grass_n.dds  (same folder, _n before extension)
// Returns a short status string for debug logging.

const char* TerrainTextureNormal_EnsureLoaded(TTerrainTexture& rTex, int iTextureIndex = -1);
