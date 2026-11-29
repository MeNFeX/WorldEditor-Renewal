#include "StdAfx.h"
#include "MapOutdoor.h"
#include "TerrainPatch.h"
#include "AreaTerrain.h"
#include "TerrainQuadtree.h"

#include "../eterlib/Camera.h"
#include "../eterlib/ShaderManager.h"
#include "../eterlib/GrpBase.h"
#include "../eterlib/CameraColorCull.h"
#include "../eterlib/Dx11PassProfiler.h"
#include "../eterlib/GpuFrameTimer.h"
#include "../eterlib/ShaderInit.h"
#include "../eterlib/RenderProfiler.h"
#include "../EterBase/StepTimer.h"
#include "../UserInterface/Locale_inc.h"
#include "../UserInterface/PythonSystem.h"
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
#include "../PerformanceLib/PerfSystem.h"
#include "../PerformanceLib/PerfSceneJobs.h"
#include "../PerformanceLib/PerfJobQueue.h"
#endif
#include "../SphereLib/frustum.h"
#include "../eterlib/StateManager.h"
#include "../EterGrnLib/Material.h"
#include "../eterLib/VTFInstanceManager.h"
#include "../EffectLib/EffectInstance.h"
#include "MapEffectPerfTracker.h"
#ifdef AET2_CUSTOM_VEGETATION
#include "../AthVegetation/VegetationManager.h"
#endif

#define MAX_RENDER_SPALT 150

CArea::TCRCWithNumberVector m_dwRenderedCRCWithNumberVector;

CMapOutdoor::TTerrainNumVector CMapOutdoor::FSortPatchDrawStructWithTerrainNum::m_TerrainNumVector;

void CMapOutdoor::RenderTerrain()
{
	PROFILE_SET_DRAW_CATEGORY(PROF_DRAW_TERRAIN);
	PROFILE_SCOPE(PROF_BG_TERRAIN);

	if (!IsVisiblePart(PART_TERRAIN))
		return;

	if (!m_bSettingTerrainVisible)
		return;

	if (!m_pTerrainPatchProxyList)
		return;

	if (!m_pRootNode)
		return;

	CCamera * pCamera = CCameraManager::Instance().GetCurrentCamera();
	if (!pCamera)
		return;

	auto val = ms_matView * ms_matProj;
	BuildViewFrustum(val);

	Vector3 v3Eye = pCamera->GetEye();
	m_fXforDistanceCaculation = -v3Eye.x;
	m_fYforDistanceCaculation = -v3Eye.y;

	//////////////////////////////////////////////////////////////////////////
	// Push
	m_PatchVector.clear();

	// Evaluate the existing distance limit once for this traversal.
#ifndef MAP_TERRAIN_FAR_DIST_LOW
#define MAP_TERRAIN_FAR_DIST_LOW 18000.0f
#endif
#ifndef MAP_TERRAIN_FAR_DIST_HIGH
#define MAP_TERRAIN_FAR_DIST_HIGH 16000.0f
#endif
	float fMaxDist = (Frustum::Instance().shadowType < 2)
		? MAP_TERRAIN_FAR_DIST_LOW
		: MAP_TERRAIN_FAR_DIST_HIGH;
	{
		const float fov = CGraphicBase::GetFOV();
		if (fov > 5.0f && fov < 120.0f)
		{
			const float fRef = 35.0f;
			float scale = tanf(ToRadian(fov * 0.5f)) / tanf(ToRadian(fRef * 0.5f));
			if (scale < 0.50f) scale = 0.50f;
			if (scale > 1.20f) scale = 1.20f;
			fMaxDist *= scale;
		}
	}
	__RenderTerrain_RecurseRenderQuadTree(m_pRootNode, fMaxDist, true);

	std::sort(m_PatchVector.begin(),m_PatchVector.end());

	if (CTerrainPatch::SOFTWARE_TRANSFORM_PATCH_ENABLE)
	{
		__RenderTerrain_RenderSoftwareTransformPatch();
	}
	else
	{
		__RenderTerrain_RenderHardwareTransformPatch();
	}
}

void CMapOutdoor::__RenderTerrain_RecurseRenderQuadTree(CTerrainQuadtreeNode *Node, float fMaxDist, bool bCullCheckNeed)
{
	if (!Node)
		return;

	if (bCullCheckNeed)
	{
		switch (__RenderTerrain_RecurseRenderQuadTree_CheckBoundingCircle(Node->center, Node->radius))
		{
			case VIEW_ALL:
				// all child nodes need not cull check
				bCullCheckNeed = false;
				break;
			case VIEW_PART:
				break;
			case VIEW_NONE:
				// no need to render
				return;
		}
		// if no need cull check more
		// -> bCullCheckNeed = false;
	}

	if (Node->Size == 1)
	{
		Vector3 v3Center = Node->center;
		float fDistance = fMAX(fabs(v3Center.x + m_fXforDistanceCaculation), fabs(-v3Center.y + m_fYforDistanceCaculation));
		__RenderTerrain_AppendPatch(v3Center, fDistance, Node->PatchNum, fMaxDist);
	}
	else
	{
		if (Node->NW_Node != NULL)
			__RenderTerrain_RecurseRenderQuadTree(Node->NW_Node, fMaxDist, bCullCheckNeed);
		if (Node->NE_Node != NULL)
			__RenderTerrain_RecurseRenderQuadTree(Node->NE_Node, fMaxDist, bCullCheckNeed);
		if (Node->SW_Node != NULL)
			__RenderTerrain_RecurseRenderQuadTree(Node->SW_Node, fMaxDist, bCullCheckNeed);
		if (Node->SE_Node != NULL)
			__RenderTerrain_RecurseRenderQuadTree(Node->SE_Node, fMaxDist, bCullCheckNeed);
	}
}

int	CMapOutdoor::__RenderTerrain_RecurseRenderQuadTree_CheckBoundingCircle(const Vector3 & c_v3Center, const float & c_fRadius)
{
	const int count = 6;

	Vector3 center = c_v3Center;
	center.y = -center.y;

	int i;

	float distance[count];
	for(i = 0; i < count; ++i)
	{
		distance[i] = PlaneDotCoord(&m_plane[i], &center);
		if (distance[i] <= -c_fRadius)
			return VIEW_NONE;
	}

	for(i = 0; i < count;++i)
	{
		if (distance[i] <= c_fRadius)
			return VIEW_PART;
	}

	return VIEW_ALL;
}

void CMapOutdoor::__RenderTerrain_AppendPatch(const Vector3& c_rv3Center, float fDistance, long lPatchNum, float fMaxDist)
{
	assert(NULL!=m_pTerrainPatchProxyList && "CMapOutdoor::__RenderTerrain_AppendPatch");
	if (!m_pTerrainPatchProxyList[lPatchNum].isUsed())
		return;
	if (fDistance > fMaxDist)
		return;

	// v133 Hi-Z occlusion (main camera pass only): a patch completely behind a
	// hill / mountain / buildings in the last frames is not drawn.
	if (SHADERMANAGER.IsOcclusionPassActive())
	{
		CTerrainPatchProxy& rkProxy = m_pTerrainPatchProxyList[lPatchNum];
		const float hx = 0.5f * (rkProxy.GetMaxX() - rkProxy.GetMinX());
		const float hy = 0.5f * (rkProxy.GetMaxY() - rkProxy.GetMinY());
		const float hz = 0.5f * (rkProxy.GetMaxZ() - rkProxy.GetMinZ());
		// Terrain vertices are at y = -fY (see CTerrain patch build).
		const float cx = 0.5f * (rkProxy.GetMaxX() + rkProxy.GetMinX());
		const float cy = -0.5f * (rkProxy.GetMaxY() + rkProxy.GetMinY());
		const float cz = 0.5f * (rkProxy.GetMaxZ() + rkProxy.GetMinZ());
		const float r = sqrtf(hx * hx + hy * hy + hz * hz) + 50.0f;
		if (hx > 0.0f && hy > 0.0f && SHADERMANAGER.IsOccludedCached(&rkProxy, cx, cy, cz, r))
			return;
	}

	// Terrain visibility = real frustum planes in RecurseRenderQuadTree only.
	// Do NOT CameraColorCull patches here — circular FOV cone / behind-eye with
	// large radius cut visible ground into grey voids at high FOV.

	m_pTerrainPatchProxyList[lPatchNum].SetCenterPosition(c_rv3Center);
	m_PatchVector.push_back(std::make_pair(fDistance, lPatchNum));
}

void CMapOutdoor::ApplyLight(DWORD dwVersion, const TLight& c_rkLight)
{
	m_kSTPD.m_dwLightVersion=dwVersion;
	SHADERMANAGER.SetLight(0, &c_rkLight);
}

void CMapOutdoor::InitializeVisibleParts()
{
	m_dwVisiblePartFlags=0xffffffff;
}

void CMapOutdoor::SetVisiblePart(int ePart, bool isVisible)
{
	DWORD dwMask=(1<<ePart);
	if (isVisible)
	{
		m_dwVisiblePartFlags|=dwMask;
	}
	else
	{
		DWORD dwReverseMask=~dwMask;
		m_dwVisiblePartFlags&=dwReverseMask;
	}
}

bool CMapOutdoor::IsVisiblePart(int ePart)
{
	DWORD dwMask=(1<<ePart);
	if (dwMask & m_dwVisiblePartFlags)
		return true;

	return false;
}

void CMapOutdoor::SetSplatLimit(int iSplatNum)
{
	m_iSplatLimit = iSplatNum;
}

std::vector<int> & CMapOutdoor::GetRenderedSplatNum(int * piPatch, int * piSplat, float * pfSplatRatio)
{
	*piPatch = m_iRenderedPatchNum;
	*piSplat = m_iRenderedSplatNum;
	*pfSplatRatio = m_iRenderedSplatNumSqSum/float(m_iRenderedPatchNum);

	return m_RenderedTextureNumVector;
}

CArea::TCRCWithNumberVector & CMapOutdoor::GetRenderedGraphicThingInstanceNum(DWORD * pdwGraphicThingInstanceNum, DWORD * pdwCRCNum)
{
	*pdwGraphicThingInstanceNum = m_dwRenderedGraphicThingInstanceNum;
	*pdwCRCNum = m_dwRenderedCRCNum;

	return m_dwRenderedCRCWithNumberVector;
}

void CMapOutdoor::RenderBeforeLensFlare()
{
	if (!mc_pEnvironmentData)
	{
		TraceError("CMapOutdoor::RenderBeforeLensFlare mc_pEnvironmentData is NULL");
		return;
	}

	// Shadow cascade passes leave a 4094² viewport if restore fails — flare UV
	// and godrays then miss the sun. Always rebind main RT + fullscreen VP.
	CGraphicBase::ForceMainBackbufferAndFullscreenViewport(0, 0);

	m_LensFlare.Compute(GetStableEnvironmentSunDirection());
	// Draw disc before world — opaque buildings overwrite it (classic Metin2)
	m_LensFlare.DrawBeforeFlare();

	// BeginUI inside the flare stomps comparison samplers / sticky flags.
	// Terrain is next — restore receive state or shadows+light look "off".
	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.SetCharacterShadowPass(false);
		BindDx11CascadeShadows();
		float fOp = Frustum::Instance().shadowOpacity;
		if (Frustum::Instance().shadowType < 2)
			fOp = max(fOp, 0.88f);
		if (fOp > 0.01f)
			SHADERMANAGER.SetShadowOpacity(fOp * 120.0f);
	}
}

void CMapOutdoor::RenderAfterLensFlare()
{
	CGraphicBase::ForceMainBackbufferAndFullscreenViewport(0, 0);

	// DX11 DrawFlare() is a no-op. AdjustBrightness() does a GPU→CPU depth Map
	// every call — that alone prevents 4-digit FPS. Only needed for godray occlusion.
	if (m_bGodRaysEnabled)
	{
		static unsigned s_occFrame = 0;
		if ((++s_occFrame & 3u) == 0u)
			m_LensFlare.AdjustBrightness();
	}

	m_LensFlare.DrawFlare();
	if (m_bGodRaysEnabled)
	{
		static DWORD s_godFrame = 0;
		static bool s_lastRaysOn = false;
		if ((++s_godFrame & 1) == 0)
		{
			RenderGodRays();
			s_lastRaysOn = SHADERMANAGER.IsGodRaysEnabled();
		}
		else
			SHADERMANAGER.SetGodRaysEnabled(s_lastRaysOn);
	}
}

void CMapOutdoor::SetGodRaysParams(float fDensity, float fDecay, float fExposure)
{
	m_fGodRaysDensity = fDensity;
	m_fGodRaysDecay = fDecay;
	m_fGodRaysExposure = fExposure;
}

void CMapOutdoor::RenderGodRays()
{
	if (!m_bGodRaysEnabled || !mc_pEnvironmentData || !m_LensFlare.IsVisible())
	{
		SHADERMANAGER.SetGodRaysEnabled(false);
		return;
	}

	// Allow dusk/rain — old 0.12 kill erased shafts whenever the env was dim.
	const Color& diffuse = mc_pEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Diffuse;
	const float fAvgDiff = (diffuse.r + diffuse.g + diffuse.b) / 3.0f;
	if (fAvgDiff < 0.035f)
	{
		SHADERMANAGER.SetGodRaysEnabled(false);
		return;
	}

	float uvX = 0.0f;
	float uvY = 0.0f;
	m_LensFlare.GetFlareUV(&uvX, &uvY);
	// Keep shafts while sun is slightly off-screen; hard-kill only far outside.
	if (uvX < -0.55f || uvX > 1.55f || uvY < -0.55f || uvY > 1.55f)
	{
		SHADERMANAGER.SetGodRaysEnabled(false);
		return;
	}

	const float fExposure = (m_fGodRaysExposure > 0.01f) ? m_fGodRaysExposure : 0.42f;
	const float fDecay = (m_fGodRaysDecay > 0.50f) ? m_fGodRaysDecay : 0.945f;
	const float fDensity = (m_fGodRaysDensity > 0.05f) ? m_fGodRaysDensity : 0.78f;
	float fIntensity = m_fGodRaysIntensity;
	if (fIntensity < 0.50f)
		fIntensity = 0.72f;
	fIntensity = min(max(fIntensity, 0.0f), 1.0f);

	{
		CCamera* pCam = CCameraManager::Instance().GetCurrentCamera();
		float fFace = 1.0f;
		if (pCam)
		{
			Vector3 vSun = GetStableEnvironmentSunDirection();
			Vector3 vToSun(-vSun.x, -vSun.y, -vSun.z);
			Vec3Normalize(&vToSun, &vToSun);
			Vector3 vLook = pCam->GetView();
			Vec3Normalize(&vLook, &vLook);
			const float fDot = vToSun.x * vLook.x + vToSun.y * vLook.y + vToSun.z * vLook.z;
			fFace = (fDot + 0.15f) / 0.85f;
			if (fFace < 0.20f) fFace = 0.20f; // pitch-down still keeps shafts
			if (fFace > 1.0f) fFace = 1.0f;
			// Looking straight into the sun: keep shafts, kill white-out (was max intensity).
			if (fFace > 0.82f)
				fFace = 0.82f + (fFace - 0.82f) * 0.25f;
		}
		const float fDx = uvX - 0.5f;
		const float fDy = uvY - 0.5f;
		const float fDist = sqrtf(fDx * fDx + fDy * fDy);
		// Prefer edge shafts (photo 1) over centered white blob (photo 2).
		float fEdgeBias = fDist / 0.42f;
		if (fEdgeBias < 0.0f) fEdgeBias = 0.0f;
		if (fEdgeBias > 1.0f) fEdgeBias = 1.0f;
		fEdgeBias = 0.55f + 0.45f * fEdgeBias;
		float fBright = m_LensFlare.GetAfterBright();
		if (fBright < 0.0f) fBright = 0.0f;
		if (fBright > 1.0f) fBright = 1.0f;
		const float fOcc = m_LensFlare.GetOcclusionFactor();
		fIntensity *= (0.50f + 0.50f * fFace) * fEdgeBias
			* (0.40f + 0.60f * fBright) * (0.25f + 0.75f * fOcc);
	}
	if (fIntensity < 0.04f)
	{
		SHADERMANAGER.SetGodRaysEnabled(false);
		return;
	}

	float fExp = min(max(fExposure, 0.14f), 0.62f);
	SHADERMANAGER.SetGodRaysEnabled(true);
	SHADERMANAGER.SetGodRaysParams(uvX, uvY, fIntensity, fDecay);
	SHADERMANAGER.SetGodRaysRayParams(min(fDensity, 0.92f), 0.95f, fExp, 16);
	SHADERMANAGER.SetGodRaysColor(1.00f, 0.94f, 0.80f);
}

void CMapOutdoor::RenderCollision()
{
	for (int i = 0; i < AROUND_AREA_NUM; ++i)
	{
		CArea * pArea;
		if (GetAreaPointer(i, &pArea))
			pArea->RenderCollision();
	}
}

void CMapOutdoor::RenderScreenFiltering()
{
	m_ScreenFilter.Render();
}

void CMapOutdoor::RenderSky(bool isReflection)
{
	if (IsVisiblePart(PART_SKY))
	{
		// Low preset zeros vSunDirection in the shadow setup so terrain stays flat.
		// Prisma and the other sky shaders read that vector while the dome is drawn.
		// Put the environment sun back for this pass; the terrain pass writes it again.
		if (!isReflection && SHADERMANAGER.IsInitialized() && mc_pEnvironmentData
			&& Frustum::Instance().dynamicLight == 0)
		{
			Vector3 sunDir = mc_pEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Direction;
			const float len = sqrtf(sunDir.x * sunDir.x + sunDir.y * sunDir.y + sunDir.z * sunDir.z);
			if (len > 0.001f)
			{
				sunDir.x /= len;
				sunDir.y /= len;
				sunDir.z /= len;
			}
			if (sunDir.z > 0.0f)
			{
				sunDir.x = -sunDir.x;
				sunDir.y = -sunDir.y;
				sunDir.z = -sunDir.z;
			}
			const Color& diffuse = mc_pEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Diffuse;
			float sunI = (diffuse.r + diffuse.g + diffuse.b) / 3.0f;
			if (sunI < 0.55f)
				sunI = 0.55f;
			SHADERMANAGER.SetSunDirection(sunDir.x, sunDir.y, sunDir.z, sunI);
		}
#ifdef ENABLE_CELESTIAL_BODY
		if (mc_pEnvironmentData)
		{
			const Vector3& lightDir = mc_pEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Direction;
			const Color& diffuse = mc_pEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Diffuse;
			bool bIsNight = ((diffuse.r + diffuse.g + diffuse.b) / 3.0f < 0.5f);
			m_SkyBox.SetLightDirection(lightDir, bIsNight);
		}
#endif
		// Reflection RT: skybox at mirrored eye (PrepareReflectionCapture). Main pass: normal.
		if (isReflection)
			m_SkyBox.RenderWithReflection(true);
		else
			m_SkyBox.Render();
	}
}

void CMapOutdoor::RenderCelestialBody()
{
}

void CMapOutdoor::RenderCloud()
{
	if (IsVisiblePart(PART_CLOUD))
	{
		if (mc_pEnvironmentData && Frustum::Instance().dynamicLight != 0)
		{
			const Vector3& sunDir = mc_pEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Direction;
			SHADERMANAGER.SetSunDirection(sunDir.x, sunDir.y, sunDir.z, 1.0f);
		}
		m_SkyBox.RenderCloud();
	}
}

void CMapOutdoor::RenderTree()
{
	if (IsVisiblePart(PART_TREE))
	{
		PROFILE_SET_DRAW_CATEGORY(PROF_DRAW_SPEEDTREE);
		// Never inherit mirror/shadow sticky flags into main canopy.
		SHADERMANAGER.SetCharacterShadowPass(false);
		SHADERMANAGER.SetReflectionClipZ(0.0f);

		BindDx11CascadeShadows();
		DX11PASS_SCOPE(DX11PASS_TREES_VEG);
		CAthTreeForestDX11::Instance().Render();
	}
}

void CMapOutdoor::SetInverseViewAndDynamicShaodwMatrices()
{
	CCamera * pCamera = CCameraManager::Instance().GetCurrentCamera();

	if (!pCamera)
		return;

	// Never inherit sky/shadow sticky CharacterShadowPass into receive pass.
	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.SetCharacterShadowPass(false);

	m_matViewInverse = pCamera->GetInverseViewMatrix();

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
	UpdateDynamicSunPosition();
#endif

	// CHARACTER feet in graphic space — never camera eye / GetTarget.
	// Looking down made camera XY orbit the player → shadows walked with the view.
	Vector3 v3Target(m_v3Player.x, -m_v3Player.y, m_v3Player.z);
	{
		Vector3 vChar;
		if (GetShadowAnchorGfx(vChar))
			v3Target = vChar;
	}

	Vector3 v3LightEye;
	// Light eye must sit AT the sun looking at the character — same as CSM cast
	// (BeginRenderCharacterShadowToTexture: target + ShadowSunDir * dist).
	// Old High path used -ShadowSunDir → eye went underground → m_matDynamicShadow /
	// STP/HTP UV inverted and plaza shadows blinked off with camera orbit.
	if (Frustum::Instance().shadowType >= 2 && m_bShadowSunLatched)
	{
		Vector3 vSun(m_v3ShadowSunDir.x, m_v3ShadowSunDir.y, m_v3ShadowSunDir.z);
		Vec3Normalize(&vSun, &vSun);
		const float dist = SHADOW_LIGHT_OFFSET * 2.0f;
		v3LightEye.x = v3Target.x + vSun.x * dist;
		v3LightEye.y = v3Target.y + vSun.y * dist;
		v3LightEye.z = v3Target.z + vSun.z * dist;
	}
	else
	if (mc_pEnvironmentData)
	{
		Vector3 vLightDir = mc_pEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Direction;
		float len = sqrtf(vLightDir.x * vLightDir.x + vLightDir.y * vLightDir.y + vLightDir.z * vLightDir.z);
		if (len > 0.001f)
		{
			vLightDir.x /= len; vLightDir.y /= len; vLightDir.z /= len;
			// Env Direction = into-scene; negate → toward sun (positive Z).
			Vector3 vSun(-vLightDir.x, -vLightDir.y, -vLightDir.z);
			Vec3Normalize(&vSun, &vSun);
			if (vSun.z < 0.35f)
			{
				float h = sqrtf(vSun.x * vSun.x + vSun.y * vSun.y);
				if (h < 0.001f) { vSun.x = 0.55f; vSun.y = 0.55f; h = sqrtf(vSun.x * vSun.x + vSun.y * vSun.y); }
				vSun.z = 0.35f;
				Vec3Normalize(&vSun, &vSun);
			}
			const float dist = SHADOW_LIGHT_OFFSET * 2.0f;
			v3LightEye.x = v3Target.x + vSun.x * dist;
			v3LightEye.y = v3Target.y + vSun.y * dist;
			v3LightEye.z = v3Target.z + vSun.z * dist;
		}
		else
		{
			v3LightEye.x = v3Target.x - SHADOW_LIGHT_DIR_X * SHADOW_LIGHT_OFFSET;
			v3LightEye.y = v3Target.y - SHADOW_LIGHT_OFFSET;
			v3LightEye.z = v3Target.z + SHADOW_LIGHT_DIR_Z * SHADOW_LIGHT_OFFSET;
		}
	}
	else
	{
		v3LightEye.x = v3Target.x - SHADOW_LIGHT_DIR_X * SHADOW_LIGHT_OFFSET;
		v3LightEye.y = v3Target.y - SHADOW_LIGHT_OFFSET;
		v3LightEye.z = v3Target.z + SHADOW_LIGHT_DIR_Z * SHADOW_LIGHT_OFFSET;
	}

	auto val = Vector3(0.0f, 0.0f, 1.0f);
	MatrixLookAtRH(&m_matLightView, &v3LightEye, &v3Target, &val);
	// DX11 Low cookie receive already uses m_matCharShadowForTerrain (player-locked).
	// Prefer that for m_matDynamicShadow too when valid — avoids pitch-tied UV drift.
	if (m_bCharShadowMatrixReady)
		m_matDynamicShadow = m_matCharShadowForTerrain;
	else
		m_matDynamicShadow = m_matLightView * m_matDynamicShadowScale;

	SHADERMANAGER.SetShadowOpacity(Frustum::Instance().shadowOpacity * 120.0f);
	BindDx11CascadeShadows();

	// Cascade split distances must track *effective* ortho sizes (same caps as shadow pass),
	// otherwise zoom changes viewZ → wrong cascade → blocky pop ("se fut" on approach).
	{
		const float fRange = Frustum::Instance().increaseShadowRangeFrustum;
		float c0 = m_fCascadeSize[0];
		float c1 = m_fCascadeSize[1];
		float c2 = m_fCascadeSize[2];
		float c3 = m_fCascadeSize[3];
		if (fRange > 0.05f && Frustum::Instance().shadowType >= 2)
		{
			c0 *= min(max(fRange * 0.40f, 1.0f), 1.35f);
			c1 *= min(max(fRange * 0.50f, 1.0f), 1.55f);
			c2 *= min(max(fRange * 0.65f, 1.0f), 1.85f);
			c3 *= min(max(fRange * 0.80f, 1.0f), 2.20f);
		}
		SHADERMANAGER.SetCascadeSplits(
			c0 * 1.30f,
			c1 * 1.00f,
			c2 * 1.05f,
			c3 * 1.15f
		);
	}

	// Sun diffuse for terrain + buildings + mobs for the whole frame (not only BeginTerrain).
	if (Frustum::Instance().dynamicLight == 0)
	{
		// Low classic: flat character/terrain fill — no NdotL darkening with sun behind.
		SHADERMANAGER.EnableLight(0, false);
		SHADERMANAGER.SetSunDirection(0.0f, 0.0f, 0.0f, 0.0f);
		SHADERMANAGER.SetGlobalAmbient(0.72f, 0.72f, 0.74f, 1.0f);
	}
	else if (mc_pEnvironmentData && mc_pEnvironmentData->bDirLightsEnable[ENV_DIRLIGHT_BACKGROUND])
	{
		TLight envLight = mc_pEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND];
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
		// Prefer latched CSM sun so building diffuse matches cast shadows / piers.
		if (m_bShadowSunLatched)
		{
			envLight.Direction.x = -m_v3ShadowSunDir.x;
			envLight.Direction.y = -m_v3ShadowSunDir.y;
			envLight.Direction.z = -m_v3ShadowSunDir.z;
			const float fLen = sqrtf(
				envLight.Direction.x * envLight.Direction.x +
				envLight.Direction.y * envLight.Direction.y +
				envLight.Direction.z * envLight.Direction.z);
			if (fLen > 0.0001f)
			{
				envLight.Direction.x /= fLen;
				envLight.Direction.y /= fLen;
				envLight.Direction.z /= fLen;
			}
		}
		else
			envLight.Direction = GetStableEnvironmentSunDirection();
#else
		if (envLight.Direction.z > 0.0f)
		{
			envLight.Direction.x = -envLight.Direction.x;
			envLight.Direction.y = -envLight.Direction.y;
			envLight.Direction.z = -envLight.Direction.z;
		}
#endif
		SHADERMANAGER.EnableLight(0, true);
		SHADERMANAGER.SetLight(0, &envLight);
		// Intensity follows elevation — higher sun = stronger light (realism), night stays dim.
		float sunI = max(0.40f, (envLight.Diffuse.r + envLight.Diffuse.g + envLight.Diffuse.b) / 3.0f);
		const float elev = max(0.0f, -envLight.Direction.z);
		sunI *= (0.55f + 0.55f * elev);
		if (sunI > 1.35f)
			sunI = 1.35f;
		SHADERMANAGER.SetSunDirection(envLight.Direction.x, envLight.Direction.y, envLight.Direction.z, sunI);
		SHADERMANAGER.SetGlobalAmbient(
			envLight.Ambient.r * 0.55f,
			envLight.Ambient.g * 0.55f,
			envLight.Ambient.b * 0.55f,
			1.0f);
	}
	else
	{
		SHADERMANAGER.SetSunDirection(0.35f, 0.25f, -0.90f, 0.90f);
	}

	// Re-bind CSM/cookie every frame after sun upload — flare/sky/UI must not
	// leave terrain without shadow SRVs (looks like light+shadows "died").
	BindDx11CascadeShadows();
	{
		float fOp = Frustum::Instance().shadowOpacity;
		if (Frustum::Instance().shadowType < 2)
			fOp = max(fOp, 0.88f);
		if (fOp > 0.01f)
			SHADERMANAGER.SetShadowOpacity(fOp * 120.0f);
	}
}

void CMapOutdoor::OnRender()
{
#ifdef __PERFORMANCE_CHECKER__
	DWORD t1=ELTimer_GetMSec();
	SetInverseViewAndDynamicShaodwMatrices();

	SetBlendOperation();
	DWORD t2=ELTimer_GetMSec();
	RenderArea();
	DWORD t3=ELTimer_GetMSec();
	if (!m_bEnableTerrainOnlyForHeight)
		RenderTerrain();
	DWORD t4=ELTimer_GetMSec();
	RenderTree();
	DWORD t5=ELTimer_GetMSec();
	DWORD tEnd=ELTimer_GetMSec();

	if (tEnd-t1<7)
		return;

	static FILE* fp=fopen("perf_map_render.txt", "w");
 	fprintf(fp, "MAP.Total %d (Time %d)\n", tEnd-t1, ELTimer_GetMSec());
	fprintf(fp, "MAP.ENV %d\n", t2-t1);
	fprintf(fp, "MAP.OBJ %d\n", t3-t2);
	fprintf(fp, "MAP.TRN %d\n", t4-t3);
	fprintf(fp, "MAP.TRE %d\n", t5-t4);

#else
	SetInverseViewAndDynamicShaodwMatrices();

	SetBlendOperation();

	// Opaque buildings/props FIRST, terrain second (original Metin2 order):
	// terrain is the most expensive pixel shader (multi-pass splat + normals +
	// POM + CSM) and every ground pixel hidden behind a house/wall is now
	// rejected by early-Z instead of being shaded once per splat layer.
	{
		PROFILE_SET_DRAW_CATEGORY(PROF_DRAW_OTHER);
		DX11PASS_SCOPE(DX11PASS_MAIN_AREA);
		RenderArea();
	}
	if (GpuFrameTimer_MainBgPass())
		GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_AREA);

	if (!m_bEnableTerrainOnlyForHeight)
	{
		DX11PASS_SCOPE(DX11PASS_MAIN_TERRAIN);
		RenderTerrain();
	}
	if (GpuFrameTimer_MainBgPass())
		GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_TERRAIN);

	{
		PROFILE_SET_DRAW_CATEGORY(PROF_DRAW_SPEEDTREE);
		DX11PASS_SCOPE(DX11PASS_MAIN_TREES);
		RenderTree();
	}
	if (GpuFrameTimer_MainBgPass())
		GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_TREE);

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
	ClearGlowObjectLights();
#endif

	// Water is drawn AFTER characters (PythonApplication) so legs/hooves
	// sit under the sheet instead of floating on top.

	RenderBlendArea();
#endif
}

struct FAreaRenderShadow
{
	void operator () (CGraphicObjectInstance * pInstance)
	{
		pInstance->RenderShadow();
		pInstance->Hide();
	}
};

struct FPCBlockerHide
{
	void operator () (CGraphicObjectInstance * pInstance)
	{
		pInstance->Hide();
	}
};

struct FRenderPCBlocker
{
	void operator () (CGraphicObjectInstance * pInstance)
	{
		pInstance->Show();
		CGraphicThingInstance* pThingInstance = dynamic_cast <CGraphicThingInstance*> (pInstance);
		if (pThingInstance != NULL)
		{
			if (pThingInstance->HaveBlendThing())
			{
				pThingInstance->BlendRender();
				return;
			}
		}

		pInstance->RenderPCBlocker();
	}
};

void CMapOutdoor::RenderEffect()
{
	if (!IsVisiblePart(PART_OBJECT))
		return;

	CMapEffectPerfTracker& rkMapFx = CMapEffectPerfTracker::Instance();
	rkMapFx.BeginRender();

	const bool bShaderReady = SHADERMANAGER.IsInitialized();
	bool bOldBatch = false;
	if (bShaderReady)
	{
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
		SHADERMANAGER.SetParticleColorOp(PARTICLE_COLOROP_MODULATE);
		SHADERMANAGER.CommitRenderState();
		SHADERMANAGER.ResetParticleBatcher();
		SHADERMANAGER.SetParticleBatchingActive(true);
		SHADERMANAGER.ResetParticleBatchStats();
		bOldBatch = CEffectInstance::ms_bBatchRenderState;
		CEffectInstance::ms_bBatchRenderState = true;
	}

	STATEMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	STATEMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	STATEMANAGER.SetTexture(0, NULL);
	STATEMANAGER.SetTexture(1, NULL);

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	static std::vector<CEffectInstance*> s_mapFxAll;
	s_mapFxAll.clear();
	s_mapFxAll.reserve(256);

	for (int i = 0; i < AROUND_AREA_NUM; ++i)
	{
		CArea* pArea;
		if (GetAreaPointer(i, &pArea))
			pArea->AppendShownEffects(s_mapFxAll);
	}

	// Nearest-first so a draw cap never drops FX under the camera.
	CCamera* pCam = CCameraManager::Instance().GetCurrentCamera();
	if (pCam && s_mapFxAll.size() > 1)
	{
		const Vector3& eye = pCam->GetEye();
		std::sort(s_mapFxAll.begin(), s_mapFxAll.end(),
			[&eye](CEffectInstance* a, CEffectInstance* b)
			{
				if (!a) return false;
				if (!b) return true;
				const D3DMATRIX& ma = a->GetGlobalMatrix();
				const D3DMATRIX& mb = b->GetGlobalMatrix();
				const float dax = ma._41 - eye.x, day = ma._42 - eye.y, daz = ma._43 - eye.z;
				const float dbx = mb._41 - eye.x, dby = mb._42 - eye.y, dbz = mb._43 - eye.z;
				return (dax * dax + day * day + daz * daz) < (dbx * dbx + dby * dby + dbz * dbz);
			});
	}
	else
	{
		std::sort(s_mapFxAll.begin(), s_mapFxAll.end(),
			[](CEffectInstance* a, CEffectInstance* b) { return a->LessRenderOrder(b); });
	}

	// Cap far map-prop FX — near ones (sorted first) keep full density.
#ifndef MAP_FX_DRAW_CAP
#define MAP_FX_DRAW_CAP 64
#endif
	const size_t kMaxMapFxDraw = (size_t)MAP_FX_DRAW_CAP;
	size_t nDraw = 0;
	for (size_t i = 0; i < s_mapFxAll.size() && nDraw < kMaxMapFxDraw; ++i)
	{
		CEffectInstance* pFx = s_mapFxAll[i];
		if (!pFx)
			continue;
#ifdef ENABLE_HIDE_OBJECTS_BEHIND_CAMERA
		{
			const D3DMATRIX& m = pFx->GetGlobalMatrix();
			if (CameraColorCull_PointNotVisible(
					Vector3(m._41, m._42, m._43), 120.0f))
				continue;
		}
#endif
		pFx->Render();
		++nDraw;
	}

	rkMapFx.AddAreaCounts(0, 0, 0, (DWORD)nDraw);
#else
	for (int i = 0; i < AROUND_AREA_NUM; ++i)
	{
		CArea * pArea;
		if (GetAreaPointer(i, &pArea))
			pArea->RenderEffect();
	}
#endif

	if (bShaderReady)
	{
		CEffectInstance::ms_bBatchRenderState = bOldBatch;
		SHADERMANAGER.FlushParticleBatches();
		SHADERMANAGER.SetParticleBatchingActive(false);
	}
	rkMapFx.EndRender();
}

struct CMapOutdoor_LessThingInstancePtrRenderOrder
{
	bool operator() (CGraphicThingInstance* pkLeft, CGraphicThingInstance* pkRight)
	{
		CCamera * pCurrentCamera = CCameraManager::Instance().GetCurrentCamera();
		const Vector3 & c_rv3CameraPos = pCurrentCamera->GetEye();
		const Vector3 & c_v3LeftPos  = pkLeft->GetPosition();
		const Vector3 & c_v3RightPos = pkRight->GetPosition();

		auto val1 = Vector3(c_rv3CameraPos - c_v3LeftPos);
		auto val2 = Vector3(c_rv3CameraPos - c_v3RightPos);
		return Vec3LengthSq(&val1) < Vec3LengthSq(&val2 );
	}
};

struct CMapOutdoor_FOpaqueThingInstanceRender
{
	inline void operator () (CGraphicThingInstance * pkThingInst)
	{
		pkThingInst->Render();
	}
};
struct CMapOutdoor_FBlendThingInstanceRender
{
	inline void operator () (CGraphicThingInstance * pkThingInst)
	{
		pkThingInst->BlendRender();
	}
};

void CMapOutdoor::RenderArea(bool bRenderAmbience)
{
	if (!IsVisiblePart(PART_OBJECT))
		return;

	CArea::BeginPropRenderFrame();
	PROFILE_SET_DRAW_CATEGORY(PROF_DRAW_OTHER);

	m_dwRenderedCRCNum = 0;
	m_dwRenderedGraphicThingInstanceNum = 0;
	m_dwRenderedCRCWithNumberVector.clear();

	// Re-assert sun + clear sticky shadow-pass so buildings/piers keep dynamic light
	// after sky/water/reflection (vRenderFlags.x / stale sun).
	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.SetCharacterShadowPass(false);
		SHADERMANAGER.RestoreShadowComparisonSampler();
		BindDx11CascadeShadows();
		// Area renders before terrain — keep opacity live so mesh_ps receives
		// PC Local shadows on bridge decks (vShadowParams.x==0 → no receive).
		{
			float fOp = Frustum::Instance().shadowOpacity;
			if (Frustum::Instance().shadowType < 2)
				fOp = max(fOp, 0.88f);
			if (fOp < 0.05f)
				fOp = 0.05f;
			if (m_bDrawShadow)
				SHADERMANAGER.SetShadowOpacity(fOp * 120.0f);
		}
		if (Frustum::Instance().dynamicLight != 0 && mc_pEnvironmentData
			&& mc_pEnvironmentData->bDirLightsEnable[ENV_DIRLIGHT_BACKGROUND])
		{
			TLight envLight = mc_pEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND];
			if (m_bShadowSunLatched)
			{
				envLight.Direction.x = -m_v3ShadowSunDir.x;
				envLight.Direction.y = -m_v3ShadowSunDir.y;
				envLight.Direction.z = -m_v3ShadowSunDir.z;
				const float fLen = sqrtf(
					envLight.Direction.x * envLight.Direction.x +
					envLight.Direction.y * envLight.Direction.y +
					envLight.Direction.z * envLight.Direction.z);
				if (fLen > 0.0001f)
				{
					envLight.Direction.x /= fLen;
					envLight.Direction.y /= fLen;
					envLight.Direction.z /= fLen;
				}
			}
			else
				envLight.Direction = GetStableEnvironmentSunDirection();
			SHADERMANAGER.EnableLight(0, true);
			SHADERMANAGER.SetLight(0, &envLight);
			float sunI = max(0.55f, (envLight.Diffuse.r + envLight.Diffuse.g + envLight.Diffuse.b) / 3.0f);
			if (sunI > 1.25f) sunI = 1.25f;
			SHADERMANAGER.SetSunDirection(envLight.Direction.x, envLight.Direction.y, envLight.Direction.z, sunI);
			SHADERMANAGER.SetGlobalSpecularLightPower(Frustum::Instance().fLightSpecularPower);
		}
		SHADERMANAGER.SetWorldPropMeshMode(true);
	}

	for (int j = 0; j < AROUND_AREA_NUM; ++j)
	{
		CArea* pArea;
		if (GetAreaPointer(j, &pArea))
			pArea->RenderDungeon();
	}

#ifndef WORLD_EDITOR
	std::for_each(m_PCBlockerVector.begin(), m_PCBlockerVector.end(), FPCBlockerHide());

	if (m_bDrawShadow && m_bDrawChrShadow)
	{
		SHADERMANAGER.PushState();

		// DX9 FFP used white FOGCOLOR for cookie modulate. On DX11 that writes into
		// shader vFogColor and on Low (cookie path) washed receivers / voids white —
		// especially indoors where underlay terrain is a bright placeholder.
		// Keep map fog colour; High CSM skips the cookie receive draw entirely.
		if (mc_pEnvironmentData)
			SHADERMANAGER.SetFogColor((DWORD)mc_pEnvironmentData->FogColor);

		// DX11: cascade depth shadows are sampled in terrain/mesh shaders.
		// Skip legacy projected character-shadow cookie (looks like blob shadows).
		BindDx11CascadeShadows();
		// Low: the legacy receiver pass HID near buildings/bridges and redrew
		// them through the old two-texture cookie path (different lighting) →
		// they brightened when the player came close. The VTF prop shaders now
		// sample the character cookie themselves; keep the old path off.
#ifndef DX11_LEGACY_COOKIE_RECEIVERS
#define DX11_LEGACY_COOKIE_RECEIVERS 0
#endif
		if (DX11_LEGACY_COOKIE_RECEIVERS && m_lpCharacterShadowMapTexture && !m_lpShadowMapSRV[0]
			&& !CSkyBox::IsEnclosedNoSky()
			&& !Frustum::Instance().isIndoor)
		{
			SHADERMANAGER.SetMatrix(MATRIX_TEXTURE1, &m_matDynamicShadow);
			SHADERMANAGER.SetShaderResource(1, m_lpCharacterShadowMapTexture);
			SHADERMANAGER.SetSamplerState(1, SAMPLER_ADDRESSU, ADDRESS_BORDER);
			SHADERMANAGER.SetSamplerState(1, SAMPLER_ADDRESSV, ADDRESS_BORDER);
			SHADERMANAGER.SetSamplerState(1, SAMPLER_BORDERCOLOR, 0xFFFFFFFF);
			SHADERMANAGER.SetTwoTextureBlend(true);
			std::for_each(m_ShadowReceiverVector.begin(), m_ShadowReceiverVector.end(), FAreaRenderShadow());
		}

		SHADERMANAGER.PopState();
	}
#endif

	SHADERMANAGER.PushState();
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);

	bool m_isDisableSortRendering = false;

	if (m_isDisableSortRendering)
	{
		for (int i = 0; i < AROUND_AREA_NUM; ++i)
		{
			CArea* pArea;
			if (!GetAreaPointer(i, &pArea))
				continue;

			pArea->RenderVTFBatched();

			m_dwRenderedCRCNum += pArea->DEBUG_GetRenderedCRCNum();
			m_dwRenderedGraphicThingInstanceNum += pArea->DEBUG_GetRenderedGrapphicThingInstanceNum();

			CArea::TCRCWithNumberVector& rCRCWithNumberVector = pArea->DEBUG_GetRenderedCRCWithNumVector();

			for (auto it = rCRCWithNumberVector.begin(); it != rCRCWithNumberVector.end(); ++it)
			{
				DWORD dwCRC = it->dwCRC;

				auto found = std::find_if(
					m_dwRenderedCRCWithNumberVector.begin(),
					m_dwRenderedCRCWithNumberVector.end(),
					CArea::FFindIfCRC(dwCRC));

				if (found == m_dwRenderedCRCWithNumberVector.end())
				{
					CArea::TCRCWithNumber aCRCWithNumber;
					aCRCWithNumber.dwCRC = dwCRC;
					aCRCWithNumber.dwNumber = 1;
					m_dwRenderedCRCWithNumberVector.push_back(aCRCWithNumber);
				}
				else
				{
					found->dwNumber += 1;
				}
			}

#ifdef WORLD_EDITOR
			if (bRenderAmbience)
				pArea->RenderAmbience();
#endif
		}

		std::sort(
			m_dwRenderedCRCWithNumberVector.begin(),
			m_dwRenderedCRCWithNumberVector.end(),
			CArea::CRCNumComp());
	}
	else
	{
		// DX11: gather rigid map props across all areas into one VTF deferred batch.
		if (CVTFInstanceManager::Instance().IsInitialized())
		{
			CVTFInstanceManager::Instance().ClearDeferredRigidBatches();
			CVTFInstanceManager::Instance().ResetFrameStats();
		}

		for (int i = 0; i < AROUND_AREA_NUM; ++i)
		{
			CArea* pArea;
			if (!GetAreaPointer(i, &pArea))
				continue;

			pArea->RenderVTFBatched();

			m_dwRenderedCRCNum += pArea->DEBUG_GetRenderedCRCNum();
			m_dwRenderedGraphicThingInstanceNum += pArea->DEBUG_GetRenderedGrapphicThingInstanceNum();

#ifdef WORLD_EDITOR
			if (bRenderAmbience)
				pArea->RenderAmbience();
#endif
		}

		if (CVTFInstanceManager::Instance().IsInitialized())
		{
			if (CVTFInstanceManager::Instance().HasDeferredRigidBatches())
				CVTFInstanceManager::Instance().FlushDeferredRigidBatches();
			CVTFInstanceManager::Instance().FlushDeferredDungeonBatches();
			// Persist before Metin ResetFrameStats() wipes live counters.
			CVTFInstanceManager::Instance().SnapshotAreaFrameStats();
		}
	}

	SHADERMANAGER.SetWorldPropMeshMode(false);
	SHADERMANAGER.PopState();

#ifndef WORLD_EDITOR
	if (m_bDrawShadow && m_bDrawChrShadow)
	{
		std::for_each(
			m_ShadowReceiverVector.begin(),
			m_ShadowReceiverVector.end(),
			std::mem_fn(&CGraphicObjectInstance::Show));
	}
#endif
}

void CMapOutdoor::RenderBlendArea()
{
	if (!IsVisiblePart(PART_OBJECT))
		return;

	static std::vector<CGraphicThingInstance*> s_kVct_pkBlendThingInstSort;
	s_kVct_pkBlendThingInstSort.clear();

	for (int i = 0; i < AROUND_AREA_NUM; ++i)
	{
		CArea * pArea;
		if (GetAreaPointer(i, &pArea))
		{
			pArea->CollectBlendRenderingObject(s_kVct_pkBlendThingInstSort);
		}
	}


	if (s_kVct_pkBlendThingInstSort.size() != 0)
	{
		// Shader handles texture blending
#if defined(ENABLE_MT_AREA_PROP_COLLECT) && ENABLE_MT_AREA_PROP_COLLECT \
	&& defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		{
			CCamera* pCurrentCamera = CCameraManager::Instance().GetCurrentCamera();
			CPerfSceneJobs* pJobs = CPerfSystem::Instance().SceneJobs();
			if (pCurrentCamera && pJobs && s_kVct_pkBlendThingInstSort.size() >= 64)
			{
				const Vector3 eye = pCurrentCamera->GetEye();
				struct SBlendKey
				{
					float distSq;
					uint32_t idx;
				};
				static std::vector<SBlendKey> s_keys;
				static std::vector<CGraphicThingInstance*> s_sorted;
				const uint32_t n = (uint32_t)s_kVct_pkBlendThingInstSort.size();
				s_keys.resize(n);
				CGraphicThingInstance** pp = s_kVct_pkBlendThingInstSort.data();
				SBlendKey* pKeys = s_keys.data();
				pJobs->Queue().ParallelFor(n, 64,
					[pp, pKeys, eye](uint32_t begin, uint32_t end)
					{
						for (uint32_t i = begin; i < end; ++i)
						{
							pKeys[i].idx = i;
							if (!pp[i])
							{
								pKeys[i].distSq = 1.0e30f;
								continue;
							}
							const Vector3& pos = pp[i]->GetPosition();
							const Vector3 d = eye - pos;
							pKeys[i].distSq = Vec3LengthSq(&d);
						}
					});
				std::sort(s_keys.begin(), s_keys.end(),
					[](const SBlendKey& a, const SBlendKey& b)
					{
						if (a.distSq != b.distSq)
							return a.distSq < b.distSq;
						return a.idx < b.idx;
					});
				s_sorted.resize(n);
				for (uint32_t i = 0; i < n; ++i)
					s_sorted[i] = s_kVct_pkBlendThingInstSort[s_keys[i].idx];
				s_kVct_pkBlendThingInstSort.swap(s_sorted);
			}
			else
			{
				std::sort(s_kVct_pkBlendThingInstSort.begin(), s_kVct_pkBlendThingInstSort.end(),
					CMapOutdoor_LessThingInstancePtrRenderOrder());
			}
		}
#else
		std::sort(s_kVct_pkBlendThingInstSort.begin(), s_kVct_pkBlendThingInstSort.end(), CMapOutdoor_LessThingInstancePtrRenderOrder());
#endif

		SHADERMANAGER.PushState();
		SHADERMANAGER.SetWorldPropMeshMode(true);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);

		std::for_each(s_kVct_pkBlendThingInstSort.begin(), s_kVct_pkBlendThingInstSort.end(), CMapOutdoor_FBlendThingInstanceRender());

		SHADERMANAGER.SetWorldPropMeshMode(false);
		SHADERMANAGER.PopState();
	}
}
void CMapOutdoor::RenderDungeon()
{
	for (int i = 0; i < AROUND_AREA_NUM; ++i)
	{
		CArea * pArea;
		if (!GetAreaPointer(i, &pArea))
			continue;
		pArea->RenderDungeon();
	}
}

void CMapOutdoor::RenderPCBlocker()
{
#ifndef WORLD_EDITOR
	if (m_PCBlockerVector.empty())
		return;

	// v134: blockers write depth after the shared MSAA depth resolve -> ASSAO
	// must resolve again this frame.
	CGraphicBase::InvalidateResolvedDepth();
	SHADERMANAGER.PushState();

	// PC blockers = props between the camera and the player. They are hidden in
	// RenderArea and drawn HERE, after characters/mobs/pets — so they inherited
	// the character sun light, the mob ForceDiffuse gate (no CSM receive, flat
	// light) and the PC chrome tune (Local cascade stripped). Rotating the camera
	// moved a house/dock in and out of this list → its shadows vanished and its
	// shade changed. Re-apply exactly the RenderArea world-prop state.
	CGrannyMaterial::SetForceDiffuseOnly(false);
	SHADERMANAGER.SetMobForceDiffuseOnly(false);
	SHADERMANAGER.SetSpecularTune(0.0f, 0.0f);
	SHADERMANAGER.SetCharacterShadowPass(false);
	SHADERMANAGER.RestoreShadowComparisonSampler();
	BindDx11CascadeShadows();
	{
		float fOp = Frustum::Instance().shadowOpacity;
		if (Frustum::Instance().shadowType < 2)
			fOp = max(fOp, 0.88f);
		if (fOp < 0.05f)
			fOp = 0.05f;
		if (m_bDrawShadow)
			SHADERMANAGER.SetShadowOpacity(fOp * 120.0f);
	}
	if (Frustum::Instance().dynamicLight != 0 && mc_pEnvironmentData
		&& mc_pEnvironmentData->bDirLightsEnable[ENV_DIRLIGHT_BACKGROUND])
	{
		TLight envLight = mc_pEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND];
		if (m_bShadowSunLatched)
		{
			envLight.Direction.x = -m_v3ShadowSunDir.x;
			envLight.Direction.y = -m_v3ShadowSunDir.y;
			envLight.Direction.z = -m_v3ShadowSunDir.z;
			const float fLen = sqrtf(envLight.Direction.x * envLight.Direction.x
				+ envLight.Direction.y * envLight.Direction.y
				+ envLight.Direction.z * envLight.Direction.z);
			if (fLen > 0.0001f)
			{
				envLight.Direction.x /= fLen;
				envLight.Direction.y /= fLen;
				envLight.Direction.z /= fLen;
			}
		}
		else
			envLight.Direction = GetStableEnvironmentSunDirection();
		SHADERMANAGER.EnableLight(0, true);
		SHADERMANAGER.SetLight(0, &envLight);
		float sunI = max(0.55f, (envLight.Diffuse.r + envLight.Diffuse.g + envLight.Diffuse.b) / 3.0f);
		if (sunI > 1.25f) sunI = 1.25f;
		SHADERMANAGER.SetSunDirection(envLight.Direction.x, envLight.Direction.y, envLight.Direction.z, sunI);
		SHADERMANAGER.SetGlobalSpecularLightPower(Frustum::Instance().fLightSpecularPower);
	}
	SHADERMANAGER.SetWorldPropMeshMode(true);

	SHADERMANAGER.SetDefaultTexture(0);
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SHADERMANAGER.SetSamplerState(1, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
	SHADERMANAGER.SetSamplerState(1, SAMPLER_ADDRESSV, ADDRESS_CLAMP);
	SHADERMANAGER.SetMatrix(MATRIX_TEXTURE1, &m_matBuildingTransparent);

	CGraphicTexture* pBuildingTex = m_BuildingTransparentImageInstance.GetTexturePointer();
	if (pBuildingTex)
		SHADERMANAGER.SetShaderResource(1, pBuildingTex->GetD3DTexture());

	std::for_each(m_PCBlockerVector.begin(), m_PCBlockerVector.end(), FRenderPCBlocker());

	SHADERMANAGER.SetWorldPropMeshMode(false);
	SHADERMANAGER.PopState();
#endif
}

void CMapOutdoor::SelectIndexBuffer(BYTE byLODLevel, WORD * pwPrimitiveCount, EPrimitiveTopology * pePrimitiveType)
{
#ifdef WORLD_EDITOR
	*pwPrimitiveCount = m_wNumIndices - 2;
	*pePrimitiveType = TOPOLOGY_TRIANGLESTRIP;
	SHADERMANAGER.SetIndexBuffer(m_IndexBuffer.GetD3DIndexBuffer());
#else
	if (0 == byLODLevel)
	{
		*pwPrimitiveCount = m_wNumIndices[byLODLevel] - 2;
		*pePrimitiveType = TOPOLOGY_TRIANGLESTRIP;
	}
	else
	{
		*pwPrimitiveCount =  m_wNumIndices[byLODLevel]/3;
		*pePrimitiveType = TOPOLOGY_TRIANGLELIST;
	}
	SHADERMANAGER.SetIndexBuffer(m_IndexBuffer[byLODLevel].GetD3DIndexBuffer());
#endif
}

void CMapOutdoor::SetPatchDrawVector()
{
	assert(NULL!=m_pTerrainPatchProxyList && "CMapOutdoor::__SetPatchDrawVector");

	m_PatchDrawStructVector.clear();

	std::vector<std::pair<float, long> >::iterator aDistancePatchVectorIterator;

	TPatchDrawStruct aPatchDrawStruct;

	aDistancePatchVectorIterator = m_PatchVector.begin();
	while(aDistancePatchVectorIterator != m_PatchVector.end())
	{
		std::pair<float, long> adistancePatchPair = *aDistancePatchVectorIterator;

		CTerrainPatchProxy * pTerrainPatchProxy = &m_pTerrainPatchProxyList[adistancePatchPair.second];

		if (!pTerrainPatchProxy->isUsed())
		{
			++aDistancePatchVectorIterator;
			continue;
		}

		long lPatchNum = pTerrainPatchProxy->GetPatchNum();
		if (lPatchNum < 0)
		{
			++aDistancePatchVectorIterator;
			continue;
		}

		BYTE byTerrainNum = pTerrainPatchProxy->GetTerrainNum();
		if (0xFF == byTerrainNum)
		{
			++aDistancePatchVectorIterator;
			continue;
		}

		CTerrain * pTerrain;
		if (!GetTerrainPointer(byTerrainNum, &pTerrain))
		{
			++aDistancePatchVectorIterator;
			continue;
		}

		aPatchDrawStruct.fDistance				= adistancePatchPair.first;
		aPatchDrawStruct.byTerrainNum			= byTerrainNum;
		aPatchDrawStruct.lPatchNum				= lPatchNum;
		aPatchDrawStruct.pTerrainPatchProxy		= pTerrainPatchProxy;

		m_PatchDrawStructVector.push_back(aPatchDrawStruct);

		++aDistancePatchVectorIterator;
	}

	std::stable_sort(m_PatchDrawStructVector.begin(), m_PatchDrawStructVector.end(), FSortPatchDrawStructWithTerrainNum());
}

float CMapOutdoor::__GetNoFogDistance()
{
	return (float)(CTerrainImpl::CELLSCALE * m_lViewRadius) * 0.5f;
}

float CMapOutdoor::__GetFogDistance()
{
	return (float)(CTerrainImpl::CELLSCALE * m_lViewRadius) * 0.75f;
}

struct FPatchNumMatch
{
	long m_lPatchNumToCheck;
	FPatchNumMatch(long lPatchNum)
	{
		m_lPatchNumToCheck = lPatchNum;
	}
	bool operator() (std::pair<long, BYTE> aPair)
	{
		return m_lPatchNumToCheck == aPair.first;
	}
};

void CMapOutdoor::NEW_DrawWireFrame(CTerrainPatchProxy * pTerrainPatchProxy, WORD wPrimitiveCount, EPrimitiveTopology ePrimitiveType)
{
	DWORD dwFillMode = SHADERMANAGER.GetPipelineState(PSTATE_FILLMODE);
	SHADERMANAGER.SetPipelineState(PSTATE_FILLMODE, FILL_WIREFRAME);

	bool bFogEnable = SHADERMANAGER.GetFogEnabled();
	SHADERMANAGER.SetFogEnabled(false);

	SHADERMANAGER.SetDefaultTexture(0);
	SHADERMANAGER.SetShaderResource(1, NULL);

	SHADERMANAGER.DrawIndexed(ePrimitiveType, 0, m_iPatchTerrainVertexCount, 0, wPrimitiveCount);

	SHADERMANAGER.SetPipelineState(PSTATE_FILLMODE, dwFillMode);
	SHADERMANAGER.SetFogEnabled(bFogEnable);
}

void CMapOutdoor::DrawWireFrame(long patchnum, WORD wPrimitiveCount, EPrimitiveTopology ePrimitiveType)
{
	assert(NULL!=m_pTerrainPatchProxyList && "CMapOutdoor::DrawWireFrame");

	CTerrainPatchProxy * pTerrainPatchProxy= &m_pTerrainPatchProxyList[patchnum];

	if (!pTerrainPatchProxy->isUsed())
		return;

	long sPatchNum = pTerrainPatchProxy->GetPatchNum();
	if (sPatchNum < 0)
		return;
	BYTE ucTerrainNum = pTerrainPatchProxy->GetTerrainNum();
	if (0xFF == ucTerrainNum)
		return;

	DWORD dwFillMode = SHADERMANAGER.GetPipelineState(PSTATE_FILLMODE);
	SHADERMANAGER.SetPipelineState(PSTATE_FILLMODE, FILL_WIREFRAME);

	bool bFogEnable2 = SHADERMANAGER.GetFogEnabled();
	SHADERMANAGER.SetFogEnabled(false);

	SHADERMANAGER.SetDefaultTexture(0);
	SHADERMANAGER.SetShaderResource(1, NULL);

	SHADERMANAGER.DrawIndexed(ePrimitiveType, 0, m_iPatchTerrainVertexCount, 0, wPrimitiveCount);

	SHADERMANAGER.SetPipelineState(PSTATE_FILLMODE, dwFillMode);
	SHADERMANAGER.SetFogEnabled(bFogEnable2);
}

// Attr
void CMapOutdoor::RenderMarkedArea()
{
	if (!m_pTerrainPatchProxyList)
		return;

	SHADERMANAGER.PushState();

	m_matWorldForCommonUse._41 = 0.0f;
	m_matWorldForCommonUse._42 = 0.0f;
	SHADERMANAGER.SetMatrix(MATRIX_WORLD, &m_matWorldForCommonUse);

	WORD wPrimitiveCount;
	EPrimitiveTopology eType;
	SelectIndexBuffer(0, &wPrimitiveCount, &eType);

	Matrix matTexTransform;
	MatrixScaling(&matTexTransform, m_fTerrainTexCoordBase * 32.0f, -m_fTerrainTexCoordBase * 32.0f, 0.0f);
	MatrixMultiply(&matTexTransform, &m_matViewInverse, &matTexTransform);

	SHADERMANAGER.SetMatrix(MATRIX_TEXTURE0, &matTexTransform);
	SHADERMANAGER.SetMatrix(MATRIX_TEXTURE1, &matTexTransform);

	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);

	static long lStartTime = timeGetTime();
	float fTime = float((timeGetTime() - lStartTime) % 3000) / 3000.0f;
	float fAlpha = fabs(fTime - 0.5f) / 2.0f + 0.1f;

	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.SetParticleColor(Color(1.0f, 1.0f, 1.0f, fAlpha));

	SHADERMANAGER.SetSamplerState(1, SAMPLER_MINFILTER, FILTER_ANISOTROPIC);
	SHADERMANAGER.SetSamplerState(1, SAMPLER_MAGFILTER, FILTER_ANISOTROPIC);
	SHADERMANAGER.SetSamplerState(1, SAMPLER_MIPFILTER, FILTER_ANISOTROPIC);
	SHADERMANAGER.SetSamplerState(1, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
	SHADERMANAGER.SetSamplerState(1, SAMPLER_ADDRESSV, ADDRESS_CLAMP);

	CGraphicTexture* pAttrTex = m_attrImageInstance.GetTexturePointer();
	if (!pAttrTex)
		return;
	SHADERMANAGER.SetShaderResource(0, pAttrTex->GetD3DTexture());

	RecurseRenderAttr(m_pRootNode);

	SHADERMANAGER.PopState();
}

void CMapOutdoor::RecurseRenderAttr(CTerrainQuadtreeNode *Node, bool bCullEnable)
{
	if (!Node)
		return;

	if (bCullEnable)
	{
		if (__RenderTerrain_RecurseRenderQuadTree_CheckBoundingCircle(Node->center, Node->radius)==VIEW_NONE)
			return;
	}

	{
		if (Node->Size == 1)
		{
			DrawPatchAttr(Node->PatchNum);
		}
		else
		{
			if (Node->NW_Node != NULL)
				RecurseRenderAttr(Node->NW_Node, bCullEnable);
			if (Node->NE_Node != NULL)
				RecurseRenderAttr(Node->NE_Node, bCullEnable);
			if (Node->SW_Node != NULL)
				RecurseRenderAttr(Node->SW_Node, bCullEnable);
			if (Node->SE_Node != NULL)
				RecurseRenderAttr(Node->SE_Node, bCullEnable);
		}
 	}
}

void CMapOutdoor::DrawPatchAttr(long patchnum)
{
	CTerrainPatchProxy * pTerrainPatchProxy = &m_pTerrainPatchProxyList[patchnum];
	if (!pTerrainPatchProxy->isUsed())
		return;

	long sPatchNum = pTerrainPatchProxy->GetPatchNum();
	if (sPatchNum < 0)
		return;

	BYTE ucTerrainNum = pTerrainPatchProxy->GetTerrainNum();
	if (0xFF == ucTerrainNum)
		return;

	// Deal with this material buffer
	CTerrain * pTerrain;
	if (!GetTerrainPointer(ucTerrainNum, &pTerrain))
		return;

	if (!pTerrain->IsMarked())
		return;

	WORD wCoordX, wCoordY;
	pTerrain->GetCoordinate(&wCoordX, &wCoordY);

	m_matWorldForCommonUse._41 = -(float) (wCoordX * CTerrainImpl::XSIZE * CTerrainImpl::CELLSCALE);
	m_matWorldForCommonUse._42 = (float) (wCoordY * CTerrainImpl::YSIZE * CTerrainImpl::CELLSCALE);

	Matrix matTexTransform, matTexTransformTemp;
	MatrixMultiply(&matTexTransform, &m_matViewInverse, &m_matWorldForCommonUse);
	MatrixMultiply(&matTexTransform, &matTexTransform, &m_matStaticShadow);
	SHADERMANAGER.SetMatrix(MATRIX_TEXTURE1, &matTexTransform);

	TTerrainSplatPatch & rAttrSplatPatch = pTerrain->GetMarkedSplatPatch();
 	SHADERMANAGER.SetShaderResource(1, rAttrSplatPatch.Splats[0].pd3dTexture);

	SHADERMANAGER.SetInputLayout(INPUT_LAYOUT_PN);
	SHADERMANAGER.SetVertexBuffer(0, pTerrainPatchProxy->HardwareTransformPatch_GetVertexBufferPtr()->GetD3DVertexBuffer(), m_iPatchTerrainVertexSize);

#ifdef WORLD_EDITOR
	SHADERMANAGER.DrawIndexed(TOPOLOGY_TRIANGLESTRIP, 0, m_iPatchTerrainVertexCount, 0, m_wNumIndices - 2);
#else
	SHADERMANAGER.DrawIndexed(TOPOLOGY_TRIANGLESTRIP, 0, m_iPatchTerrainVertexCount, 0, m_wNumIndices[0] - 2);
#endif
}

void CMapOutdoor::UpdatePuddleReflection()
{
	// Balti OFF -> dry fast; ON + rain -> wet fast so puddles appear on rain.
	if (Frustum::Instance().fPuddleEnable < 0.5f)
	{
		Frustum::Instance().puddleThreshold += 0.025f;
		if (Frustum::Instance().puddleThreshold > 1.5f)
			Frustum::Instance().puddleThreshold = 1.5f;
		return;
	}

	if (Frustum::Instance().selectRainFrustun == 0)
	{
		Frustum::Instance().puddleThreshold += 0.00015f;
		if (Frustum::Instance().puddleThreshold > 1.5f)
			Frustum::Instance().puddleThreshold = 1.5f;
	}
	else
	{
		// Snap wet faster when Balti ON but thresh still dry/high
		if (Frustum::Instance().puddleThreshold > 0.6f && Frustum::Instance().selectRainFrustun > 0)
			Frustum::Instance().puddleThreshold = 0.32f;
		float step = 0.035f;
		if (Frustum::Instance().selectRainFrustun >= 25)
			step = 0.055f;
		else if (Frustum::Instance().selectRainFrustun >= 16)
			step = 0.045f;
		else if (Frustum::Instance().selectRainFrustun >= 8)
			step = 0.030f;
		Frustum::Instance().puddleThreshold -= step;
		if (Frustum::Instance().puddleThreshold < 0.0f)
			Frustum::Instance().puddleThreshold = 0.0f;
	}
}

void CMapOutdoor::SetPuddleReflectionRenderTarget()
{
	if (!ms_pDevice || !ms_pContext)
		return;

	{
		UINT nVP = 1;
		memset(&m_WaterReflectionSavedViewport, 0, sizeof(m_WaterReflectionSavedViewport));
		ms_pContext->RSGetViewports(&nVP, &m_WaterReflectionSavedViewport);
		if (m_WaterReflectionSavedViewport.Width < 2.0f || m_WaterReflectionSavedViewport.Height < 2.0f)
			m_WaterReflectionSavedViewport = CGraphicBase::GetViewport();
		m_bWaterReflectionSavedViewport =
			(m_WaterReflectionSavedViewport.Width >= 2.0f && m_WaterReflectionSavedViewport.Height >= 2.0f);
	}

	// Match main view aspect — square 1:1 RT + ScreenPos UV made mirrors empty.
	float fAspect = 16.0f / 9.0f;
	if (m_bWaterReflectionSavedViewport && m_WaterReflectionSavedViewport.Height > 1.0f)
		fAspect = m_WaterReflectionSavedViewport.Width / m_WaterReflectionSavedViewport.Height;
	if (fAspect < 0.5f) fAspect = 0.5f;
	if (fAspect > 2.5f) fAspect = 2.5f;
	// Half-res puddle mirror — 1600 was ~4× fill vs 720 with little visual gain in rain.
	const UINT kLong = (Frustum::Instance().graphicsLevel >= 2) ? 720u : 640u;
	const UINT kMinShort = 360u;
	UINT texW = kLong;
	UINT texH = (UINT)((float)texW / fAspect + 0.5f);
	if (texH < kMinShort) texH = kMinShort;
	if (texH > kLong) { texH = kLong; texW = (UINT)((float)texH * fAspect + 0.5f); }
	if (texW < kMinShort) texW = kMinShort;
	texW = (texW + 1u) & ~1u;
	texH = (texH + 1u) & ~1u;

	if (m_pPuddleRTV && (m_uPuddleRTWidth != texW || m_uPuddleRTHeight != texH))
	{
		SAFE_RELEASE(m_pPuddleSRV);
		SAFE_RELEASE(m_pPuddleRTV);
		SAFE_RELEASE(m_pPuddleColorTex);
		SAFE_RELEASE(m_pPuddleDSV);
		SAFE_RELEASE(m_pPuddleDepthTex);
		m_uPuddleRTWidth = 0;
		m_uPuddleRTHeight = 0;
	}

	if (!m_pPuddleRTV)
	{
		D3D11_TEXTURE2D_DESC colorDesc = {};
		colorDesc.Width = texW;
		colorDesc.Height = texH;
		colorDesc.MipLevels = 1;
		colorDesc.ArraySize = 1;
		colorDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
		colorDesc.SampleDesc.Count = 1;
		colorDesc.Usage = D3D11_USAGE_DEFAULT;
		colorDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

		if (FAILED(ms_pDevice->CreateTexture2D(&colorDesc, NULL, &m_pPuddleColorTex)))
		{
			TraceError("CMapOutdoor Unable to create Puddle Reflection color texture\n");
			return;
		}
		if (FAILED(ms_pDevice->CreateRenderTargetView(m_pPuddleColorTex, NULL, &m_pPuddleRTV)))
		{
			TraceError("CMapOutdoor Unable to create Puddle Reflection RTV\n");
			return;
		}
		if (FAILED(ms_pDevice->CreateShaderResourceView(m_pPuddleColorTex, NULL, &m_pPuddleSRV)))
		{
			TraceError("CMapOutdoor Unable to create Puddle Reflection SRV\n");
			return;
		}

		D3D11_TEXTURE2D_DESC depthDesc = {};
		depthDesc.Width = texW;
		depthDesc.Height = texH;
		depthDesc.MipLevels = 1;
		depthDesc.ArraySize = 1;
		depthDesc.Format = DXGI_FORMAT_R16_TYPELESS;
		depthDesc.SampleDesc.Count = 1;
		depthDesc.Usage = D3D11_USAGE_DEFAULT;
		depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;

		if (FAILED(ms_pDevice->CreateTexture2D(&depthDesc, NULL, &m_pPuddleDepthTex)))
		{
			TraceError("CMapOutdoor Unable to create Puddle Reflection depth texture\n");
			return;
		}

		D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
		dsvDesc.Format = DXGI_FORMAT_D16_UNORM;
		dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
		if (FAILED(ms_pDevice->CreateDepthStencilView(m_pPuddleDepthTex, &dsvDesc, &m_pPuddleDSV)))
		{
			TraceError("CMapOutdoor Unable to create Puddle Reflection DSV\n");
			return;
		}
		m_uPuddleRTWidth = texW;
		m_uPuddleRTHeight = texH;
	}

	SHADERMANAGER.UnbindPixelShaderResources();
	STATEMANAGER.PushRenderTarget();
	ms_pContext->OMSetRenderTargets(1, &m_pPuddleRTV, m_pPuddleDSV);

	D3D11_VIEWPORT vp = {};
	vp.Width = (float)m_uPuddleRTWidth;
	vp.Height = (float)m_uPuddleRTHeight;
	vp.MinDepth = 0.0f;
	vp.MaxDepth = 1.0f;
	ms_pContext->RSSetViewports(1, &vp);

	float clearColor[4] = { 0.55f, 0.70f, 0.88f, 1.0f };
	if (mc_pEnvironmentData)
	{
		clearColor[0] = mc_pEnvironmentData->FogColor.r * 0.25f + 0.48f;
		clearColor[1] = mc_pEnvironmentData->FogColor.g * 0.25f + 0.60f;
		clearColor[2] = mc_pEnvironmentData->FogColor.b * 0.25f + 0.80f;
	}
	ms_pContext->ClearRenderTargetView(m_pPuddleRTV, clearColor);
	ms_pContext->ClearDepthStencilView(m_pPuddleDSV, D3D11_CLEAR_DEPTH, 1.0f, 0);
}

void CMapOutdoor::RestorePuddleReflectionRenderTarget()
{
	STATEMANAGER.PopRenderTarget();
	if (!ms_pContext)
		return;

	SHADERMANAGER.UnbindPixelShaderResources();
	SHADERMANAGER.SetReflectionClipZ(0.0f);
	SHADERMANAGER.CommitChanges();

	ID3D11RenderTargetView* pRTV = GetRenderTargetView();
	ID3D11DepthStencilView* pDSV = GetDepthStencilView();
	if (pRTV)
		ms_pContext->OMSetRenderTargets(1, &pRTV, pDSV);
	// Do NOT clear main depth here — that wiped the frame and made puddles/shadows look wrong.

	D3D11_VIEWPORT vp = m_bWaterReflectionSavedViewport
		? m_WaterReflectionSavedViewport
		: CGraphicBase::GetViewport();
	if (vp.Width < 2.0f || vp.Height < 2.0f)
		vp = CGraphicBase::GetViewport();
	if (vp.Width >= 2.0f && vp.Height >= 2.0f)
	{
		ms_pContext->RSSetViewports(1, &vp);
		SHADERMANAGER.SetViewportSize(vp.Width, vp.Height);
	}
}

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
void CMapOutdoor::SetWaterReflectionRenderTarget()
{
	if (!ms_pDevice || !ms_pContext)
		return;

	// Capture main viewport first — reflection RT MUST match its aspect.
	// Old square 2048x2048 + widescreen proj stretched piers / "reflected up".
	{
		UINT nVP = 1;
		memset(&m_WaterReflectionSavedViewport, 0, sizeof(m_WaterReflectionSavedViewport));
		ms_pContext->RSGetViewports(&nVP, &m_WaterReflectionSavedViewport);
		if (m_WaterReflectionSavedViewport.Width < 2.0f || m_WaterReflectionSavedViewport.Height < 2.0f)
			m_WaterReflectionSavedViewport = CGraphicBase::GetViewport();
		m_bWaterReflectionSavedViewport =
			(m_WaterReflectionSavedViewport.Width >= 2.0f && m_WaterReflectionSavedViewport.Height >= 2.0f);
	}

	float mainW = m_WaterReflectionSavedViewport.Width;
	float mainH = m_WaterReflectionSavedViewport.Height;
	if (mainW < 2.0f) mainW = 1920.0f;
	if (mainH < 2.0f) mainH = 1080.0f;
	const float aspect = mainW / mainH;

	// Quality-scaled planar RT: High/Ultra gets clearer mirrors; Med stays cheap.
	// Longest side — never full-screen (reflection pass cost scales with pixels).
	const int waterQ = Frustum::Instance().graphicsWaterLevel;
	const UINT kLong = (waterQ >= 2) ? 960u : 640u;
	const UINT kMinShort = (waterQ >= 2) ? 540u : 360u;
	UINT texW = kLong;
	UINT texH = kLong;
	if (aspect >= 1.0f)
	{
		texW = kLong;
		texH = (UINT)((float)kLong / aspect + 0.5f);
	}
	else
	{
		texH = kLong;
		texW = (UINT)((float)kLong * aspect + 0.5f);
	}
	if (texW < kMinShort) texW = kMinShort;
	if (texH < kMinShort) texH = kMinShort;
	texW = (texW + 1u) & ~1u;
	texH = (texH + 1u) & ~1u;
	m_iWaterReflectionTexWidth = (int)texW;
	m_iWaterReflectionTexHeight = (int)texH;

	if (m_pWaterReflColorTex)
	{
		D3D11_TEXTURE2D_DESC cur = {};
		m_pWaterReflColorTex->GetDesc(&cur);
		if (cur.Width != texW || cur.Height != texH)
		{
			SAFE_RELEASE(m_pWaterReflRTV);
			SAFE_RELEASE(m_pWaterReflSRV);
			SAFE_RELEASE(m_pWaterReflColorTex);
			SAFE_RELEASE(m_pWaterReflDSV);
			SAFE_RELEASE(m_pWaterReflDepthTex);
		}
	}

	if (!m_pWaterReflRTV)
	{
		D3D11_TEXTURE2D_DESC colorDesc = {};
		colorDesc.Width = texW;
		colorDesc.Height = texH;
		colorDesc.MipLevels = 1;
		colorDesc.ArraySize = 1;
		colorDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
		colorDesc.SampleDesc.Count = 1;
		colorDesc.Usage = D3D11_USAGE_DEFAULT;
		colorDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

		if (FAILED(ms_pDevice->CreateTexture2D(&colorDesc, NULL, &m_pWaterReflColorTex)))
		{
			TraceError("CMapOutdoor Unable to create Water Reflection color texture\n");
			return;
		}
		if (FAILED(ms_pDevice->CreateRenderTargetView(m_pWaterReflColorTex, NULL, &m_pWaterReflRTV)))
		{
			TraceError("CMapOutdoor Unable to create Water Reflection RTV\n");
			return;
		}
		if (FAILED(ms_pDevice->CreateShaderResourceView(m_pWaterReflColorTex, NULL, &m_pWaterReflSRV)))
		{
			TraceError("CMapOutdoor Unable to create Water Reflection SRV\n");
			return;
		}

		D3D11_TEXTURE2D_DESC depthDesc = {};
		depthDesc.Width = texW;
		depthDesc.Height = texH;
		depthDesc.MipLevels = 1;
		depthDesc.ArraySize = 1;
		depthDesc.Format = DXGI_FORMAT_R16_TYPELESS;
		depthDesc.SampleDesc.Count = 1;
		depthDesc.Usage = D3D11_USAGE_DEFAULT;
		depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;

		if (FAILED(ms_pDevice->CreateTexture2D(&depthDesc, NULL, &m_pWaterReflDepthTex)))
		{
			TraceError("CMapOutdoor Unable to create Water Reflection depth texture\n");
			return;
		}

		D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
		dsvDesc.Format = DXGI_FORMAT_D16_UNORM;
		dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
		if (FAILED(ms_pDevice->CreateDepthStencilView(m_pWaterReflDepthTex, &dsvDesc, &m_pWaterReflDSV)))
		{
			TraceError("CMapOutdoor Unable to create Water Reflection DSV\n");
			return;
		}
	}

	// Skip binding main RT just to immediately replace it with the water RT.
	SHADERMANAGER.UnbindPixelShaderResources();

	STATEMANAGER.PushRenderTarget();
	ms_pContext->OMSetRenderTargets(1, &m_pWaterReflRTV, m_pWaterReflDSV);

	D3D11_VIEWPORT vp = {};
	vp.Width = (float)texW;
	vp.Height = (float)texH;
	vp.MinDepth = 0.0f;
	vp.MaxDepth = 1.0f;
	ms_pContext->RSSetViewports(1, &vp);

	// Soft blue clear — empty open water must NOT stamp white rectangles.
	float clearColor[4] = { 0.10f, 0.22f, 0.34f, 1.0f };
	if (mc_pEnvironmentData)
	{
		clearColor[0] = mc_pEnvironmentData->FogColor.r * 0.12f + 0.08f;
		clearColor[1] = mc_pEnvironmentData->FogColor.g * 0.12f + 0.18f;
		clearColor[2] = mc_pEnvironmentData->FogColor.b * 0.12f + 0.30f;
		clearColor[3] = 1.0f;
	}
	ms_pContext->ClearRenderTargetView(m_pWaterReflRTV, clearColor);
	ms_pContext->ClearDepthStencilView(m_pWaterReflDSV, D3D11_CLEAR_DEPTH, 1.0f, 0);
}
#endif

void CMapOutdoor::BindMainColorTargetAndViewport()
{
	if (!ms_pContext)
		return;

	SHADERMANAGER.UnbindPixelShaderResources();
	// After water/puddle mirror: clear sticky clip + shadow-pass so main receive
	// (bridges/buildings) does not inherit reflection state and drop CSM.
	SHADERMANAGER.SetReflectionClipZ(0.0f);
	SHADERMANAGER.SetCharacterShadowPass(false);
	SHADERMANAGER.CommitChanges();

	ID3D11RenderTargetView* pRTV = GetRenderTargetView();
	ID3D11DepthStencilView* pDSV = GetDepthStencilView();
	if (pRTV)
		ms_pContext->OMSetRenderTargets(1, &pRTV, pDSV);
	// Reflection uses a 1024 RT; if depth ever leaked onto the main DSV the
	// sky would fail z-test and show a blocky terrain ghost. Scene has not
	// been drawn yet, so a depth clear is safe.
	if (pDSV)
		ms_pContext->ClearDepthStencilView(pDSV, D3D11_CLEAR_DEPTH, 1.0f, 0);

	D3D11_VIEWPORT vp = m_bWaterReflectionSavedViewport
		? m_WaterReflectionSavedViewport
		: CGraphicBase::GetViewport();
	if (vp.Width < 2.0f || vp.Height < 2.0f)
		vp = CGraphicBase::GetViewport();
	if (vp.Width >= 2.0f && vp.Height >= 2.0f)
	{
		ms_pContext->RSSetViewports(1, &vp);
		SHADERMANAGER.SetViewportSize(vp.Width, vp.Height);
	}
}

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
void CMapOutdoor::RestoreWaterReflectionRenderTarget()
{
	STATEMANAGER.PopRenderTarget();
	BindMainColorTargetAndViewport();
}
#endif

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
void CMapOutdoor::UpdateDynamicSunPosition()
{
	if (!mc_pEnvironmentData)
		return;

	// Shadow-latched sun is authoritative — do not lerp toward env (that fought
	// CSM and flipped building lit faces while ground shadows trembled).
	if (m_bShadowSunLatched)
	{
		Vector3 vInto(-m_v3ShadowSunDir.x, -m_v3ShadowSunDir.y, -m_v3ShadowSunDir.z);
		Vec3Normalize(&vInto, &vInto);
		m_current_v3SunPosition = vInto;
		Frustum::Instance().rotatedLightDirection = vInto;
		Frustum::Instance().treeLightDirection = vInto;
		return;
	}

	// Follow stable env sun so Frustum/water/trees match LensFlare + lighting.
	const Vector3 vOrbit = GetStableEnvironmentSunDirection();
	Vector3 v3SunTarget(vOrbit.x, vOrbit.y, vOrbit.z);

	Vector3 vCur(m_current_v3SunPosition.x, m_current_v3SunPosition.y, m_current_v3SunPosition.z);
	float fCurLen = sqrtf(vCur.x * vCur.x + vCur.y * vCur.y + vCur.z * vCur.z);
	if (fCurLen < 0.0001f)
		vCur = v3SunTarget;
	else
	{
		vCur.x /= fCurLen;
		vCur.y /= fCurLen;
		vCur.z /= fCurLen;
	}

	Vector3 vDelta(v3SunTarget.x - vCur.x, v3SunTarget.y - vCur.y, v3SunTarget.z - vCur.z);
	float fDelta = sqrtf(vDelta.x * vDelta.x + vDelta.y * vDelta.y + vDelta.z * vDelta.z);
	const float fMaxStep = 0.04f;
	if (fDelta > 0.008f)
	{
		const float fT = (fDelta > fMaxStep) ? (fMaxStep / fDelta) : 1.0f;
		vCur.x += vDelta.x * fT;
		vCur.y += vDelta.y * fT;
		vCur.z += vDelta.z * fT;
		float fN = sqrtf(vCur.x * vCur.x + vCur.y * vCur.y + vCur.z * vCur.z);
		if (fN > 0.0001f)
		{
			vCur.x /= fN;
			vCur.y /= fN;
			vCur.z /= fN;
		}
	}
	else
	{
		vCur = v3SunTarget;
	}

	m_current_v3SunPosition.x = vCur.x;
	m_current_v3SunPosition.y = vCur.y;
	m_current_v3SunPosition.z = vCur.z;

	Frustum::Instance().rotatedLightDirection = Vector3(vCur.x, vCur.y, vCur.z);
	Frustum::Instance().treeLightDirection = Frustum::Instance().rotatedLightDirection;
}

void CMapOutdoor::SkyUtil()
{
	if (!mc_pEnvironmentData)
		return;

	Frustum::Instance().currentEnvironmentFace = mc_pEnvironmentData->strSkyBoxFaceFileName[0].c_str();
	Frustum::Instance().waterSunDirection = Vector3(0.0f, 0.0f, 0.0f);
	Frustum::Instance().characterSpecularLightPower = 0.8f;
	Frustum::Instance().isNightEnvironment = 0.0f;
	Frustum::Instance().isStormEnvironment = 0.0f;
	Frustum::Instance().AmbientLight = Vector3(0.4f, 0.4f, 0.4f);
	Frustum::Instance().env8 = false;
	Frustum::Instance().env11 = false;

	const std::string& envFace = Frustum::Instance().currentEnvironmentFace;

	if (envFace.find("environment01_front") != std::string::npos)
	{
		Frustum::Instance().terrainLightPowerEnvBased = 7.0f;
		Frustum::Instance().isNightEnvironment = 1.0f;
		Frustum::Instance().waterOpacity = 0.7f;
	}
	else if (envFace.find("environment02_front") != std::string::npos)
	{
		Frustum::Instance().terrainLightPowerEnvBased = 7.0f;
		Frustum::Instance().characterSpecularLightPower = 1.4f;
		Frustum::Instance().waterOpacity = 1.0f;
	}
	else if (envFace.find("environment03_front") != std::string::npos)
	{
		Frustum::Instance().terrainLightPowerEnvBased = 4.5f;
		Frustum::Instance().characterSpecularLightPower = 1.0f;
		Frustum::Instance().waterOpacity = 1.0f;
	}
	else if (envFace.find("environment04_front") != std::string::npos)
	{
		Frustum::Instance().terrainLightPowerEnvBased = 7.0f;
		Frustum::Instance().waterOpacity = 0.6f;
	}
	else if (envFace.find("environment05_front") != std::string::npos)
	{
		Frustum::Instance().terrainLightPowerEnvBased = 4.0f;
		Frustum::Instance().characterSpecularLightPower = 1.1f;
		Frustum::Instance().waterOpacity = 1.0f;
		Frustum::Instance().AmbientLight = Vector3(0.03f, 0.03f, 0.03f);
	}
	else if (envFace.find("environment06_front") != std::string::npos)
	{
		Frustum::Instance().terrainLightPowerEnvBased = 8.0f;
		Frustum::Instance().characterSpecularLightPower = 1.6f;
		Frustum::Instance().waterOpacity = 1.0f;
		Frustum::Instance().AmbientLight = Vector3(0.8f, 0.8f, 0.8f);
	}
	else if (envFace.find("environment07_front") != std::string::npos)
	{
		Frustum::Instance().terrainLightPowerEnvBased = 7.0f;
		Frustum::Instance().characterSpecularLightPower = 1.1f;
		Frustum::Instance().waterOpacity = 0.8f;
		Frustum::Instance().AmbientLight = Vector3(0.03f, 0.03f, 0.03f);
	}
	else if (envFace.find("skyboxridack26") != std::string::npos)
	{
		Frustum::Instance().terrainLightPowerEnvBased = 4.0f;
		Frustum::Instance().characterSpecularLightPower = 1.1f;
		Frustum::Instance().waterOpacity = 0.8f;
		Frustum::Instance().env8 = true;
	}
	else if (envFace.find("environment09_front") != std::string::npos)
	{
		Frustum::Instance().terrainLightPowerEnvBased = 11.5f;
		Frustum::Instance().characterSpecularLightPower = 1.1f;
		Frustum::Instance().waterOpacity = 0.7f;
		Frustum::Instance().AmbientLight = Vector3(0.8f, 0.8f, 0.8f);
	}
	else if (envFace.find("environment10_front") != std::string::npos)
	{
		Frustum::Instance().terrainLightPowerEnvBased = 7.5f;
		Frustum::Instance().characterSpecularLightPower = 1.45f;
		Frustum::Instance().waterOpacity = 1.0f;
		Frustum::Instance().AmbientLight = Vector3(0.8f, 0.8f, 0.8f);
	}
	else if (envFace.find("environment11_front") != std::string::npos)
	{
		Frustum::Instance().terrainLightPowerEnvBased = 7.5f;
		Frustum::Instance().waterSunDirection = Vector3(-0.020000f, -0.967921f, -0.215650f);
		Frustum::Instance().characterSpecularLightPower = 2.1f;
		Frustum::Instance().waterOpacity = 0.9f;
		Frustum::Instance().AmbientLight = Vector3(0.03f, 0.03f, 0.03f);
		Frustum::Instance().env11 = true;
	}
	else if (envFace.find("rain") != std::string::npos)
	{
		Frustum::Instance().terrainLightPowerEnvBased = 7.0f;
		Frustum::Instance().characterSpecularLightPower = 2.0f;
		Frustum::Instance().isNightEnvironment = 1.0f;
		Frustum::Instance().waterOpacity = 1.0f;
	}
	else if (envFace.find("storm") != std::string::npos || envFace.find("wow") != std::string::npos)
	{
		Frustum::Instance().terrainLightPowerEnvBased = 10.0f;
		Frustum::Instance().characterSpecularLightPower = 2.0f;
		Frustum::Instance().isNightEnvironment = 1.0f;
		Frustum::Instance().isStormEnvironment = 1.0f;
		Frustum::Instance().waterOpacity = 1.0f;
	}
	else
	{
		Frustum::Instance().terrainLightPowerEnvBased = 6.0f;
		Frustum::Instance().characterSpecularLightPower = 1.0f;
		Frustum::Instance().waterOpacity = 1.0f;
	}

	UpdateDynamicSunPosition();
#ifdef AETHERUM2_SYSTEM_GRAFIC
	if (CPythonSystem::Instance().GetRenderPreset() == 1)
		Frustum::Instance().fLightSpecularPower = 0.0f; // Low: terrain specular off
#endif
}
#endif

//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
