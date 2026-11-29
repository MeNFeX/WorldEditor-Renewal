#pragma once

enum { GRASS_GPU_DBG_BATCHES = 8 };

struct SGrassGpuFrame
{
	unsigned stored;
	unsigned visible;
	unsigned culled;
	unsigned texBatches;
	unsigned draws;
	unsigned mapFails;
	unsigned tris;
	unsigned uploadBytes;
	unsigned placeAttempts;
	unsigned placeKeep;
	unsigned placeFar;
	unsigned placeWater;
	unsigned placeBlock;
	unsigned placeNoTerrain;
	unsigned placeNotGrass;
	unsigned placeNoRule;
	unsigned placeNoConfig;
	unsigned placeNoGpuTex;
	unsigned maxStored;
	unsigned instCap;
	unsigned batchInst[GRASS_GPU_DBG_BATCHES];
	unsigned batchDraws[GRASS_GPU_DBG_BATCHES];
	int batchW[GRASS_GPU_DBG_BATCHES];
	int batchH[GRASS_GPU_DBG_BATCHES];
	int renderGrass;
	int graphicsLevel;
	int mapInConfig;
	int shaderBound;
	int didRefill;
	int gpuResident;
	int wind;
	float placeMs;
	float lastRefillMs;
	float cullMs;
	float uploadMs;
	float drawMs;
	float density;
	float radius;
	float nearRadius;
	char mapName[48];
	char skip[64];
};

SGrassGpuFrame& GrassGpuDebugFrame();
