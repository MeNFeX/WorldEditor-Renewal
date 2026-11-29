#pragma once

#ifdef AET2_CUSTOM_VEGETATION

#include <string>
#include <vector>
#include <cstdint>

enum EVegetationPass : uint32_t
{
	VEG_PASS_MAIN       = 1 << 0,
	VEG_PASS_SHADOW     = 1 << 1,
	VEG_PASS_REFLECTION = 1 << 2,
	VEG_PASS_MINIMAP    = 1 << 3,
	VEG_PASS_ALL        = (VEG_PASS_MAIN | VEG_PASS_SHADOW | VEG_PASS_REFLECTION | VEG_PASS_MINIMAP),
};

enum EVegetationLod : int
{
	VEG_LOD_0 = 0, // full
	VEG_LOD_1 = 1, // low
	VEG_LOD_2 = 2, // very low
	VEG_LOD_3 = 3, // billboard
	VEG_LOD_COUNT = 4,
	VEG_LOD_CULLED = -1,
};

// ATH64: SpeedTree "Games" wind (Fan object). Angles in degrees, speeds in Hz,
// as typed in the SpeedTree Modeler. Defaults = Oak_Hero_Field Fan settings.
struct SVegetationGamesWindMotion
{
	float bend = 0.0f;
	float oscillation = 0.0f;
	float speed = 1.0f;
	float turbulence = 0.5f;
};

struct SVegetationWindProfile
{
	float trunk  = 0.05f;
	float branch = 0.35f;
	float leaf   = 0.80f;

	// SpeedTree Games wind (used by SpeedTree wind trees, INPUT_LAYOUT_PNTW)
	float strength = 0.25f;          // Fan: Settings > Strength
	float responseTime = 8.516f;     // Fan: Response Times (strength / direction), seconds
	float startHeight = 0.376f;      // Fan: Games Shared Motion > Start height %
	SVegetationGamesWindMotion shared{ 20.0f, 20.0f, 0.5f, 1.0f };
	SVegetationGamesWindMotion branch1{ 17.0f, 12.0f, 0.9f, 0.6f };
	SVegetationGamesWindMotion branch2{ 10.0f, 10.0f, 1.6f, 0.6f };
	float rippleAmount = 30.0f;      // leaf flutter, degrees
	float rippleSpeed = 9.0f;        // rad/s
	float rippleShimmer = 0.35f;
};

struct SVegetationLodDistances
{
	float lod0 = 2500.0f;  // cm (25m)
	float lod1 = 6000.0f;  // 60m
	float lod2 = 12000.0f; // 120m
	float cull = 18000.0f; // 180m
	float hysteresis = 400.0f;
};

struct SVegetationTypeDesc
{
	std::string id;
	uint32_t crc = 0;
	std::string lodMesh[VEG_LOD_COUNT]; // lod3 may be .dds billboard
	SVegetationWindProfile wind;
	SVegetationLodDistances distances;
	float defaultScaleMin = 0.85f;
	float defaultScaleMax = 1.15f;
	float boundingRadius = 800.0f;
	float minZ = 0.0f;
	float height = 1000.0f;
	bool  isGrass = false;
	bool  preserveExportedFoliage = false;
	// ATH64: per-type size / height in the world (types.json "scale", "z_offset" in cm).
	// SpeedTree trees come at their real size (Oak_Hero_Field ~15.5 m).
	float modelScale = 1.0f;
	float zOffset = 0.0f;
	bool  scaleFromJson = false;   // otherwise SpeedTree trees get the defaults below
	bool  zOffsetFromJson = false;
};

struct SVegetationInstanceData
{
	float x = 0.0f, y = 0.0f, z = 0.0f;
	float yaw = 0.0f;
	float scale = 1.0f;
	float windPhase = 0.0f;
	uint16_t typeIndex = 0;
	int8_t   lod = VEG_LOD_0;
	int8_t   prevLod = VEG_LOD_0;
	uint8_t  flags = 0; // bit0 alive, bit1 visible, bit2 biome, bit3 map-parked, bit4 occluded
	uint8_t  occludedTests = 0; // v133: consecutive Hi-Z tests that found the tree hidden
	uint16_t chunkIndex = 0xffff;
};

enum EVegetationInstanceFlags : uint8_t
{
	VEG_INST_ALIVE   = 1 << 0,
	VEG_INST_VISIBLE = 1 << 1,
	VEG_INST_BIOME   = 1 << 2,
	VEG_INST_PARKED  = 1 << 3,
	VEG_INST_OCCLUDED = 1 << 4, // v133: hidden behind terrain / buildings (main pass only)
};

struct SVegetationBiomeEntry
{
	std::string modelId;
	float density = 0.5f;
	float minScale = 0.85f;
	float maxScale = 1.15f;
};

struct SVegetationBiomeDesc
{
	std::string id;
	std::vector<SVegetationBiomeEntry> vegetation;
	float cellSize = 400.0f;
	float minHeight = -100000.0f;
	float maxHeight = 100000.0f;
};

// GPU instance payload (matches vegetation_vs.hlsl / VTF 4-texel layout + wind phase in unused alpha)
struct alignas(16) SVegetationGpuInstance
{
	float row0[4];
	float row1[4];
	float row2[4];
	float row3[4]; // xyz = translation, w = windPhase
};

static const int VEG_CHUNK_SIZE = 6400; // cm (~64m cells)
static const int VEG_MAX_INSTANCES_PER_DRAW = 2048;

#endif // AET2_CUSTOM_VEGETATION
