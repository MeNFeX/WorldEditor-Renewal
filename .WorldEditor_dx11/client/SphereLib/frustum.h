/* Copyright (C) John W. Ratcliff, 2001.
 * All rights reserved worldwide.
 *
 * This software is provided "as is" without express or implied
 * warranties. You may freely copy and compile this source into
 * applications you distribute provided that the copyright text
 * below is included in the resulting source code, for example:
 * "Portions Copyright (C) John W. Ratcliff, 2001"
 */
#pragma once

/***********************************************************************/
/** FRUSTUM.H   : Represents a clipping frustum.                       */
/**               You should replace this with your own more robust    */
/**               view frustum clipper.                                */
/**                                                                    */
/**               Written by John W. Ratcliff jratcliff@att.net        */
/***********************************************************************/

#include "../UserInterface/Locale_inc.h"
#include "../EterLib/GrpMathType.h"
#include "vector.h"
#include "../EterBase/Singleton.h"
#include <set>
#include <deque>
#include <vector>
#include <tuple>

class CGraphicTexture;

enum ViewState
{
	VS_INSIDE,
	VS_PARTIAL,
	VS_OUTSIDE
};

class Frustum : public CSingleton<Frustum>
{
public:
	void BuildViewFrustum(Matrix& mat);
	void BuildViewFrustum2(Matrix& mat, float fNear, float fFar, float fFov, float fAspect, const Vector3& vCamera, const Vector3& vLook);
	ViewState ViewVolumeTest(const Vector3d& c_v3Center, const float c_fRadius) const;
	ViewState ViewVolumeTestEffects(const Vector3d& c_v3Center, const float c_fRadius) const;

	// True on snow maps (Ameria: Sohan mountain = aet2_sohan_mountain; legacy map_n_snowm_01).
	// Used so weather there falls as SNOW (not rain) and the terrain takes the ice/snow look.
	bool IsSnowMap() const
	{
		return currentMapNameSave.find("aet2_sohan_mountain") != std::string::npos
			|| currentMapNameSave.find("snowm_01") != std::string::npos;
	}

	Vector3 characterPosition;
	std::string currentMapNameSave;
	int terrainShadow;
	float kingdomMapSelector;
	float getLeaves = 1.0f;
	bool isIndoor = false;
	int shadowType = 1; // default classic cookie (High sets 2 via preset)
	bool isCerApus4Environment = false;
	bool isCerApus4EnvironmentAzrael = false;
	int dynamicLight = 3;
	int selectRainFrustun = 0;
	// Snow-mode toggle (Ninsoare ON/OFF). When true, the precipitation system forces SNOW
	// (snow.dds + slow camera-facing flakes) regardless of the map; otherwise non-snow maps rain.
	bool bSnowMode = false;
	Vector3 previousSunPosition;
	bool isChangingSky = false;
	int specularLight = 1;
	bool isThunderTime = false;
	float thunderFlash = 0.0f;   // lightning flash intensity (decays each frame); brightens canopy + terrain
	bool isThunderTimeTerrain = false;
	float specularRainPower = 15.0f;
	float specularTreePower = 3.5f;
	float specularTerrainPower = 3.5f;
	float shinessTerrain = 0.0f;
	int ambianceEffectsLevel = 0;
	float pointLightIntensity = 1.0f;
	int treeShadow = 3;
	int treeLeafShadow = 1; // 0=tronsoane 1=frunze in umbra 2=frunze + goluri mai clare
	bool isSnowing = false;
	float increaseShadowRangeFrustum = 2.5f;
	// Active CSM cascade while casting (Area uses this for distance cull).
	int shadowCastCascade = 0;
	bool refreshEffect = true;
	int rainEffect = 0;
	float windSpeed;

	float fogDensityNear = 10000.0f;
	float fogDensityFar = 25000.0f;

	float fSharpnessPower;
	float fLightSpecularPower = 1.0f;
	float shadowOpacity = 0.5f;   // terrain cascade shadow strength (Shadow Opacity slider, 0..1)
	float treeAmbientScale = 0.85f;   // canopy ambient scale; lower = darker shaded leaves (Leaf Shadow slider)
	float fDeathCamera = 0.0f;
	float bIsDead = 0.0f;

	Vector3 treeLightDirection = Vector3(-0.707f, -0.300f, 0.707f);

	int bloodLevel = 0;
	float isSnow;
	float isLava;
	int frameCounter;

	int graphicsLevel = 0; // default Low/classic until preset applies
	bool bClassicObjectsShadowMapDraw = false;
	int graphicsWaterLevel = 0;
	int shadowRender = 1;
	int terrainDepthLevel = 0;

	float isNightEnvironment;
	float isStormEnvironment;

	float isUnderwater = 0.0f;
	float underwaterCameraTransition = 0.0f;
	float underwaterCameraTimer = 0.0f;
	float checkUnderwaterPosition = 0.0f;
	bool isPlayingUnderwaterSound = false;
	bool isPlayingSurfaceSound = false;
	float waterLevel = 0.0f;
	float waterOpacity = 1.0f;
	bool env8 = false;
	bool env11 = false;

	std::string currentEnvironmentFace;
	float terrainLightPowerEnvBased = 6.0f;
	float userTerrainLightScale = 1.0f;   // user slider (Graphics): multiplies terrainLightPowerEnvBased on ON
	float characterSpecularLightPower = 1.5f;
	Vector3 waterSunDirection;
	Vector3 AmbientLight;

	std::set<std::tuple<float, float, float>> waterPoints;

	float waterHeightNew;






	bool grassTexturesInitialized = false;
	std::deque<Matrix> grassMatrices;
	std::deque<int> grassMatrixTypes;   // grass type (0-3) per instance in grassMatrices (kept in sync; fallback ATTRIBUTE_GRASS)
	std::deque<CGraphicTexture*> grassMatrixTextures; // per-instance grass tex from grassinfo; nullptr = use grassMatrixTypes
	Vector3 lastGrassPosition = { FLT_MAX, FLT_MAX, FLT_MAX };
	Vector3 lastGrassShadowPosition = { FLT_MAX, FLT_MAX, FLT_MAX };
	std::deque<Matrix> grassShadowMatrices;
	int grassType = 0;

	bool icyDungeonReflection = false;
	bool iceSohanTexture = false;
	bool mapWithGrass = false;
	float renderSnowGraphics;

	float puddleThreshold = 1.5f;
	float snowThreshold = 0.0f;
	float puddleLevel = 0.0f;
	float fPuddleReflectOpacity = 0.5f;   // puddle reflection opacity slider (0..1), fed to TerrainBase c96
	float fPuddleEnable = 1.0f;           // puddle ON/OFF toggle (0/1), fed to TerrainBase c97
	bool bPuddleReflectionPass = false;   // true while drawing into puddle RT (skip sampling)
	bool bWaterReflectionPass = false;    // true while drawing into planar water RT
	// Saved GAME cam (optional). Leaf tables in mirror use CURRENT (mirror) cam —
	// game-cam tables + mirror VP caused dark flat leaf pads on water.
	bool bLeafBillboardCamValid = false;
	Vector3 vLeafBillboardEye = { 0.0f, 0.0f, 0.0f };
	Vector3 vLeafBillboardDir = { 0.0f, 1.0f, 0.0f };
	float fWaterShaderEnable = 1.0f;      // AET2 water shader ON/OFF (0/1), from WATER_SHADER_ENABLE
	float fGlowLightingEnable = 0.0f;     // skill glow lighting reflection on terrain (0/1)
	float fTerrainNormalMapEnable = 1.0f; // terrain _n.dds bump ON/OFF
	float fTreeNormalStrength = 1.0f;
	float fTerrainNormalStrength = 1.0f;  // bump intensity 0.5..1.5
	float fWaterReflectOpacity = 0.7f;    // water reflection opacity (0..1), WaterShadowMap c98
	float fWaterReflectEnable = 1.0f;     // water reflection ON/OFF (0/1), WaterShadowMap c99
	float fWaterWaveIntensity = 1.0f;     // wave height scale (0.5..2.0), VS c32 multiplier
	float fWaterColorContrast = 1.0f;     // water base contrast (0.5..1.5), PS c100
	float fWaterColorTint = 0.0f;         // blue tint amount (0..1), PS c101
	bool initialSpawn = true;
	bool renderTarget;

	Vector3 rotatedLightDirection;
	Vector3 rotatedSunOriginalPosition = { 0.989174f, -0.018248f, -0.145609f };
	float exactHour = 0.0f;
	float fExactHourValue = 0.0f;

	float windLevel = 1.0f;
	int branchWindLevel = 1;

	bool visibleGuildArea;
	int renderGrass = 0;   // default off — High preset enables; avoids High grass before LoadConfig
	float fGrassDensity = 0.75f;       // 0..1 placement density (spacing + keep chance)
	float fGrassViewRadius = 20000.0f; // placement + fade radius, 2000..25600
	float fGrassHeightScale = 0.75f;   // 0..1 blade height (slider jos → sus)
	float fGrassHeightSink = 6.0f;     // ground tuck; blade length is fGrassHeightScale


private:
	bool m_bUsingSphere;
	Vector3 m_v3Center;
	float m_fRadius;
	Plane m_plane[6];
};
