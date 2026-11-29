#include "StdAfx.h"
#include <vector>
#include "../eterBase/Filename.h"
#include "../eterBase/MappedFile.h"
#include "../eterPack/EterPackManager.h"
#include "../eterBase/Timer.h"
#include "AthTreeForest.h"
#include "AthVegDebug.h"
#include "AthVegConfig.h"
#include "../SphereLib/frustum.h"
#include "../eterBase/Singleton.h"
#include <cfloat>
#include <time.h>
#include <cstring>


CAthTreeForest::CAthTreeForest() : m_afLighting{}, m_afFog{}, m_fWindStrength(0.0f), m_fAccumTime(0)
{
	CSpeedTreeRT::SetNumWindMatrices(c_nNumWindMatrices);

	m_afForestExtents[0] = m_afForestExtents[1] = m_afForestExtents[2] = FLT_MAX;
	m_afForestExtents[3] = m_afForestExtents[4] = m_afForestExtents[5] = -FLT_MAX;

	for (int i = 0; i < c_nNumWindMatrices; ++i)
	{
		memset(m_afLastWindMatrices[i], 0, sizeof(m_afLastWindMatrices[i]));
		m_afLastWindMatrices[i][0] = 1.0f;
		m_afLastWindMatrices[i][5] = 1.0f;
		m_afLastWindMatrices[i][10] = 1.0f;
		m_afLastWindMatrices[i][15] = 1.0f;
	}
}

CAthTreeForest::~CAthTreeForest()
{
	Clear();
}

void CAthTreeForest::Clear()
{
	TTreeMap::iterator itor = m_pMainTreeMap.begin();
	UINT uiCount;

	while (itor != m_pMainTreeMap.end())
	{
		CAthTreeWrapper* pMainTree = (itor++)->second;
		CAthTreeWrapper** ppInstances = pMainTree->GetInstances(uiCount);

		for (UINT i = 0; i < uiCount; ++i)
			delete ppInstances[i];

		delete pMainTree;
	}

	m_pMainTreeMap.clear();
}

CAthTreeWrapper* CAthTreeForest::GetMainTree(DWORD dwCRC)
{
	TTreeMap::iterator itor = m_pMainTreeMap.find(dwCRC);

	if (itor == m_pMainTreeMap.end())
		return NULL;

	return itor->second;
}

BOOL CAthTreeForest::GetMainTree(DWORD dwCRC, CAthTreeWrapper** ppMainTree, const char* c_pszFileName)
{
	TTreeMap::iterator itor = m_pMainTreeMap.find(dwCRC);

	CAthTreeWrapper* pTree;

	if (itor != m_pMainTreeMap.end())
		pTree = itor->second;
	else
	{
		CMappedFile file;
		LPCVOID c_pvData;

		// NOTE : ������ �������� return FALSE �ƴѰ���? - [levites]
		if (!CEterPackManager::Instance().Get(file, c_pszFileName, &c_pvData, __FUNCTION__))
			return FALSE;

		pTree = new CAthTreeWrapper;

		if (!pTree->LoadTree(c_pszFileName, (const BYTE*)c_pvData, file.Size()))
		{
			delete pTree;
			return FALSE;
		}

		m_pMainTreeMap.insert(std::map<DWORD, CAthTreeWrapper*>::value_type(dwCRC, pTree));

		file.Destroy();
	}

	* ppMainTree = pTree;
	return TRUE;
}

CAthTreeWrapper* CAthTreeForest::CreateInstance(float x, float y, float z, DWORD dwTreeCRC, const char* c_szTreeName)
{
	CAthTreeWrapper* pMainTree;
	if (!GetMainTree(dwTreeCRC, &pMainTree, c_szTreeName))
		return NULL;

	CAthTreeWrapper* pTreeInst = pMainTree->MakeInstance();
	pTreeInst->SetPosition(x, y, z);
	pTreeInst->RegisterBoundingSphere();
	return pTreeInst;
}

void CAthTreeForest::DeleteInstance(CAthTreeWrapper* pInstance)
{
	if (!pInstance)
		return;

	CAthTreeWrapper* pParentTree = pInstance->InstanceOf();

	if (!pParentTree)
		return;

	pParentTree->DeleteInstance(pInstance);
}

void CAthTreeForest::UpdateSystem(float fCurrentTime)
{
	// One update per millisecond. OnRender + Forest::Render + shadow used
	// different clocks and +1.1 wind per call → trees/shadows shook.
	(void)fCurrentTime;
	const DWORD dwNow = ELTimer_GetMSec();
	static DWORD s_dwLastMs = 0;
	if (dwNow == s_dwLastMs)
		return;

	float fElapsedTime = (s_dwLastMs == 0) ? (1.0f / 60.0f) : ((float)(dwNow - s_dwLastMs) * 0.001f);
	if (fElapsedTime < 0.0f || fElapsedTime > 0.1f)
		fElapsedTime = 1.0f / 60.0f;
	s_dwLastMs = dwNow;

	CSpeedTreeRT::SetTime(fElapsedTime);
	m_fAccumTime += fElapsedTime;
	SetupWindMatrices(m_fAccumTime);
}

void CAthTreeForest::AdjustExtents(float x, float y, float z)
{
	m_afForestExtents[0] = __min(m_afForestExtents[0], x);
	m_afForestExtents[1] = __min(m_afForestExtents[1], y);
	m_afForestExtents[2] = __min(m_afForestExtents[2], z);
	m_afForestExtents[3] = __max(m_afForestExtents[3], x);
	m_afForestExtents[4] = __max(m_afForestExtents[4], y);
	m_afForestExtents[5] = __max(m_afForestExtents[5], z);
}

void CAthTreeForest::SetWindStrength(float fStrength)
{
	m_fWindStrength = fStrength;

	TTreeMap::iterator itor = m_pMainTreeMap.begin();
	UINT uiCount;

	while (itor != m_pMainTreeMap.end())
	{
		CAthTreeWrapper* pMainTree = (itor++)->second;
		CAthTreeWrapper** ppInstances = pMainTree->GetInstances(uiCount);

		pMainTree->GetSpeedTree()->SetWindStrength(m_fWindStrength * Frustum::Instance().windLevel);

		for (UINT i = 0; i < uiCount; ++i)
		{
			if (ppInstances[i])
				ppInstances[i]->GetSpeedTree()->SetWindStrength(m_fWindStrength * Frustum::Instance().windLevel);
		}
	}
}

void CAthTreeForest::SetupWindMatrices(float fTimeInSecs)
{
	// matrix computational data
	static float afMatrixTimes[c_nNumWindMatrices] = { 0.0f };
	static float afFrequencies[c_nNumWindMatrices][2] =
	{
		{ 0.12f, 0.52f },
		{ 0.06f, 0.20f },
		{ 0.10f, 0.15f },
		{ 0.27f, 0.40f }
	};

	// compute time since last call
	static float fTimeOfLastCall = 0.0f;
	float fTimeSinceLastCall = fTimeInSecs - fTimeOfLastCall;
	fTimeOfLastCall = fTimeInSecs;

	// wind strength
	static float fOldStrength = m_fWindStrength;

	// Phase must be frame-rate independent. Old "+1.1 per UpdateSystem call" made
	// bamboo thrash at 140+ FPS (same 1.1 at 60fps was the intended speed).
	// Still when strength≈0 so "Vant Copaci=0" freezes canopy.
	const float fPhaseScale = (m_fWindStrength < 0.01f)
		? 0.0f
		: (0.55f + 0.55f * min(m_fWindStrength * 2.5f, 1.6f));
	const float fPhaseStep = 1.1f * (fTimeSinceLastCall * 60.0f) * fPhaseScale;
	for (int i = 0; i < c_nNumWindMatrices; ++i)
		afMatrixTimes[i] += fPhaseStep;

	// m_fWindStrength = envWind(0..1) * treeMult(0..2). Default env=0.2,tree=1 → 0.2.
	// Old *18 made default only ~3.6° — "Vant Copaci" looked broken. Scale so
	// default ≈14°, tree=1.34 ≈19°, tree=2 ≈28°, hard-cap storm.
	float fBaseAngle = m_fWindStrength * 70.0f;
	if (fBaseAngle > 42.0f)
		fBaseAngle = 42.0f;

	// build rotation matrices
	for (int j = 0; j < c_nNumWindMatrices; ++j)
	{
		// adjust time to prevent "jumping"
		if (m_fWindStrength != 0.0f)
			afMatrixTimes[j] = ((afMatrixTimes[j] * fOldStrength) / m_fWindStrength) / 1.0f;

		// compute percentages for each axis
		float const fBaseFreq = 0.01f;
		float const fXPercent = sinf(fBaseFreq * afFrequencies[j % c_nNumWindMatrices][0] * (afMatrixTimes[j]));
		float const fYPercent = cosf(fBaseFreq * afFrequencies[j % c_nNumWindMatrices][1] * (afMatrixTimes[j]));


		// build compound rotation matrix (rotate on 'x' then on 'y')
		const float c_fDeg2Rad = 57.2957795f;
		float fSinX = sinf(fBaseAngle * fXPercent / c_fDeg2Rad);
		float fSinY = sinf(fBaseAngle * fYPercent / c_fDeg2Rad);
		float fCosX = cosf(fBaseAngle * fXPercent / c_fDeg2Rad);
		float fCosY = cosf(fBaseAngle * fYPercent / c_fDeg2Rad);

		float afMatrix[16] = { 0.0f };
		afMatrix[0] = fCosY;
		afMatrix[2] = -fSinY;
		afMatrix[4] = fSinX * fSinY;
		afMatrix[5] = fCosX;
		afMatrix[6] = fSinX * fCosY;
		afMatrix[8] = fSinY * fCosX;
		afMatrix[9] = -fSinX;
		afMatrix[10] = fCosX * fCosY;
		afMatrix[15] = 1.0f;

		memcpy(m_afLastWindMatrices[j], afMatrix, sizeof(afMatrix));

#ifdef WRAPPER_USE_CPU_WIND
		CSpeedTreeRT::SetWindMatrix(j, afMatrix);
#endif

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_GPU_WIND)
		// graphics API specific
		UploadWindMatrix(c_nVertexShader_WindMatrices + j * 4, afMatrix);
		// Wind debug logging DISABLED (no spam / no per-frame file writes to athveg_debug.txt +
		// ameria_wind_debug.txt). Set s_bWindDebug to true to re-enable wind diagnostics.
		static const bool s_bWindDebug = false;
		if (s_bWindDebug && j == 0)
		{
			static unsigned int s_uWindLog = 0;
			if (s_uWindLog < 20 || AthVegDebugShouldLogFrame(120))
			{
				AthVegDebugLogWindState(m_fWindStrength, fBaseAngle, afMatrixTimes[0], fTimeSinceLastCall, afMatrix);
				++s_uWindLog;
			}

			static float s_lastM2 = -999.0f;
			static int s_windDumpCnt = 0;
			if ((++s_windDumpCnt % 30) == 0)
			{
				const bool changed = (fabsf(afMatrix[2] - s_lastM2) > 0.0001f);
				s_lastM2 = afMatrix[2];
				FILE* fp = fopen("ameria_wind_debug.txt", "w");
				if (fp)
				{
					fprintf(fp, "=== AMERIA WIND DEBUG ===\n");
					fprintf(fp, "m_fWindStrength=%.4f  Frustum.windLevel=%.4f  fBaseAngle=%.4f\n",
						m_fWindStrength, Frustum::Instance().windLevel, fBaseAngle);
					fprintf(fp, "windMatrix[0]: m0=%.4f m2=%.4f m5=%.4f m8=%.4f m9=%.4f\n",
						afMatrix[0], afMatrix[2], afMatrix[5], afMatrix[8], afMatrix[9]);
					fprintf(fp, "windAnimating(m2 changed over ~30 frames)=%d  <- 0 => wind matrix FROZEN/identity (no sway)\n", changed ? 1 : 0);
					fclose(fp);
				}
			}
		}
#endif
	}

	// track wind strength
	fOldStrength = m_fWindStrength;
}

void CAthTreeForest::ReuploadWindMatrices(void) const
{
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_GPU_WIND)
	for (int j = 0; j < c_nNumWindMatrices; ++j)
		UploadWindMatrix(c_nVertexShader_WindMatrices + j * 4, m_afLastWindMatrices[j]);
#endif
}

//DOAR UN SINGUR LIGHT SE POATE ACTIVA!
//#define LIGHT_TEST_1
#define LIGHT_TEST_2
//#define LIGHT_TEST_3

void CAthTreeForest::SyncDynamicTreeLightFromFrustum()
{
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_TREE_DYNAMIC_LIGHT)
	m_afLighting[0] = Frustum::Instance().treeLightDirection.x;
	m_afLighting[1] = Frustum::Instance().treeLightDirection.y;
	m_afLighting[2] = Frustum::Instance().treeLightDirection.z;
#endif
}

void CAthTreeForest::SetLight(const float* afDirection, const float* afAmbient, const float* afDiffuse)
{
	m_afLighting[0] = Frustum::Instance().treeLightDirection[0];
	m_afLighting[1] = Frustum::Instance().treeLightDirection[1];
	m_afLighting[2] = Frustum::Instance().treeLightDirection[2];
	m_afLighting[3] = 1.0f;

	// Slightly lower ambient => the shaded side of the canopy goes a bit darker (more depth,
	// closer to Nidavelir). The lit side is diffuse-dominated so it barely changes.
	const float fTreeAmbientScale = Frustum::Instance().treeAmbientScale;
	m_afLighting[4] = afAmbient[0] * fTreeAmbientScale;
	m_afLighting[5] = afAmbient[1] * fTreeAmbientScale;
	m_afLighting[6] = afAmbient[2] * fTreeAmbientScale;
	m_afLighting[7] = afAmbient[3];

	m_afLighting[8] = afDiffuse[0];
	m_afLighting[9] = afDiffuse[1];
	m_afLighting[10] = afDiffuse[2];
	m_afLighting[11] = afDiffuse[3];

	// === LIGHTNING (storm) — ported from MartySama ===
	// On heavy rain (Ploaie/Furtuna = selectRainFrustun 16/25), a strike fires on the system clock at
	// :10/:30/:50. Each strike sets a flash value (Frustum.thunderFlash=0.85) that DECAYS each frame =>
	// a short bright spike (~0.3s), not a 2s glow. The flash brightens the canopy ambient here and the
	// terrain in TerrainBase (g_thunderFlash). isThunderTime marks the strike edge for the thunder sound.
	{
		static bool s_bLastStrike = false;
		const bool bRainStorm = !Frustum::Instance().IsSnowMap()
			&& (Frustum::Instance().selectRainFrustun == 25);   // lightning/thunder ONLY on rain Furtuna (not snow)
		bool bStrike = false;
		if (bRainStorm)
		{
			time_t ct = time(0);
			struct tm* lt = localtime(&ct);
			bStrike = (lt && (lt->tm_sec % 10 == 0));   // strike every ~10s (more frequent)
			if (bStrike && !s_bLastStrike)
				Frustum::Instance().thunderFlash = 0.85f;   // new lightning strike
		}
		s_bLastStrike = bStrike;
		Frustum::Instance().isThunderTime = bStrike;
		Frustum::Instance().isThunderTimeTerrain = bStrike;

		if (Frustum::Instance().thunderFlash > 0.0f)
		{
			Frustum::Instance().thunderFlash -= 0.08f;   // decay -> short, snappier flash
			if (Frustum::Instance().thunderFlash < 0.0f)
				Frustum::Instance().thunderFlash = 0.0f;
		}
		const float fFlash = Frustum::Instance().thunderFlash;
		m_afLighting[4] += fFlash;   // bright canopy flash
		m_afLighting[5] += fFlash;
		m_afLighting[6] += fFlash;
	}
}

void CAthTreeForest::SetFog(float fFogNear, float fFogFar)
{
	const float c_fFogLinearScale = (1.0f / (fFogFar - fFogNear));

	m_afFog[0] = fFogNear;
	m_afFog[1] = fFogFar;
	m_afFog[2] = c_fFogLinearScale;
	m_afFog[3] = 0.0f;
}

void CAthTreeForest::ClearFog()
{
	m_afFog[0] = 999999.0f;
	m_afFog[1] = 1000000.0f;
	m_afFog[2] = 0.0f;
	m_afFog[3] = 0.0f;
}

//martysama0134's 484266e236b8a7567df2ca6d4004b570
