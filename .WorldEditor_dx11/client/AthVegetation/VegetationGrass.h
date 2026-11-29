#pragma once

#ifdef AET2_CUSTOM_VEGETATION

// Facade over existing AET2_GRASS_GPU carpet so vegetation owns the high-level API.
// Placement/draw still live in CMapOutdoor::RenderGrass until a full extract.

class CMapOutdoor;

class CVegetationGrass
{
public:
	static void OnRenderBegin();
	static void OnRenderEnd();
	static void SetEnabled(bool enabled);
	static bool IsEnabled();

	// Optional: drive density/radius from biome JSON later
	static void ApplyBiomeGrassHints(float densityMul, float radiusMul);

private:
	static bool s_bEnabled;
	static float s_densityMul;
	static float s_radiusMul;
};

#endif
