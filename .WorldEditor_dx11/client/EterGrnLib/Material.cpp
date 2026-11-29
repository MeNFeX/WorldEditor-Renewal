#include "StdAfx.h"
#include "../UserInterface/Locale_inc.h"
#include "Material.h"
#include "Mesh.h"
#include "../eterbase/Filename.h"
#include "../eterbase/Timer.h"
#include "../eterlib/ResourceManager.h"
#include "../eterlib/ShaderManager.h"
#include "../eterlib/GrpScreen.h"
#include "../eterPack/EterPackManager.h"
#include "../SphereLib/frustum.h"
#include "GrannyState.h"
#include <map>

CGraphicImageInstance CGrannyMaterial::ms_akSphereMapInstance[SPHEREMAP_NUM];

Vector3	CGrannyMaterial::ms_v3SpecularTrans(0.0f, 0.0f, 0.0f);
Matrix	CGrannyMaterial::ms_matSpecular;

thread_local ID3D11ShaderResourceView* CGrannyMaterial::ms_pLastTexture[2] = { nullptr, nullptr };
thread_local CGrannyMaterial* CGrannyMaterial::ms_pLastMaterial = nullptr;
thread_local bool CGrannyMaterial::ms_bSpecularStateApplied = false;
thread_local bool CGrannyMaterial::ms_bForceDiffuseOnly = false;
thread_local bool CGrannyMaterial::ms_bTwoSideStateApplied = false;

Color g_fSpecularColor = Color(1.0f, 1.0f, 1.0f, 1.0f);

void CGrannyMaterial::ResetRenderStateCache()
{
	ms_pLastTexture[0] = nullptr;
	ms_pLastTexture[1] = nullptr;
	ms_pLastMaterial = nullptr;
	ms_bSpecularStateApplied = false;
	ms_bTwoSideStateApplied = false;
	ms_bForceDiffuseOnly = false;
}

void CGrannyMaterial::RestoreRenderStateCache()
{
	ms_bSpecularStateApplied = false;
	ms_bTwoSideStateApplied = false;
	ms_bForceDiffuseOnly = false;

	ms_pLastTexture[0] = nullptr;
	ms_pLastTexture[1] = nullptr;
}

void CGrannyMaterial::TranslateSpecularMatrix(float fAddX, float fAddY, float fAddZ)
{
	// Keep scroll in [0,1) — large offsets kill float UV precision and freeze the shine.
	static const float SPECULAR_TRANSLATE_MAX = 1.0f;

	ms_v3SpecularTrans.x += fAddX;
	ms_v3SpecularTrans.y += fAddY;
	ms_v3SpecularTrans.z += fAddZ;

	if (ms_v3SpecularTrans.x >= SPECULAR_TRANSLATE_MAX || ms_v3SpecularTrans.x < 0.0f)
		ms_v3SpecularTrans.x = ms_v3SpecularTrans.x - floorf(ms_v3SpecularTrans.x);
	if (ms_v3SpecularTrans.y >= SPECULAR_TRANSLATE_MAX || ms_v3SpecularTrans.y < 0.0f)
		ms_v3SpecularTrans.y = ms_v3SpecularTrans.y - floorf(ms_v3SpecularTrans.y);
	if (ms_v3SpecularTrans.z >= SPECULAR_TRANSLATE_MAX || ms_v3SpecularTrans.z < 0.0f)
		ms_v3SpecularTrans.z = ms_v3SpecularTrans.z - floorf(ms_v3SpecularTrans.z);

	MatrixTranslation(&ms_matSpecular,
		ms_v3SpecularTrans.x,
		ms_v3SpecularTrans.y,
		ms_v3SpecularTrans.z
	);
}

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
namespace
{
DWORD s_dwSpecularScrollFrameMsDX11 = 0;
}

void CGrannyMaterial::ResetSpecularScrollClock()
{
	s_dwSpecularScrollFrameMsDX11 = 0;
}

void CGrannyMaterial::AdvanceSpecularScroll()
{
	extern double g_specularSpd;

	const DWORD dwFrameMs = ELTimer_GetFrameMSec();
	if (s_dwSpecularScrollFrameMsDX11 == dwFrameMs)
		return;

	s_dwSpecularScrollFrameMsDX11 = dwFrameMs;

	// Prefer float seconds — at high FPS DWORD ms often rounds to 0 and scroll freezes.
	float elapsedSec = CTimer::Instance().GetElapsedSecond();
	if (elapsedSec <= 0.0f)
	{
		const DWORD elapsedMs = CTimer::Instance().GetElapsedMilliecond();
		if (elapsedMs == 0)
			return;
		elapsedSec = static_cast<float>(elapsedMs) / 1000.0f;
	}

	// g_specularSpd is UV units per second. Must stay in sync with PythonApplication.
	float specularStep = static_cast<float>(g_specularSpd * static_cast<double>(elapsedSec));
	if (specularStep > 0.12f)
		specularStep = 0.12f;
	TranslateSpecularMatrix(specularStep, specularStep, 0.0f);
}
#else
void CGrannyMaterial::ResetSpecularScrollClock()
{
}

void CGrannyMaterial::AdvanceSpecularScroll()
{
}
#endif

void CGrannyMaterial::SetForceDiffuseOnly(bool bForce)
{
	ms_bForceDiffuseOnly = bForce;
	// Sticky ShaderManager gate survives BeginMesh/RestoreOpaque — CB w alone got wiped mid-draw.
	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.SetMobForceDiffuseOnly(bForce);
}

bool CGrannyMaterial::IsForceDiffuseOnly()
{
	return ms_bForceDiffuseOnly;
}

void CGrannyMaterial::BindBuildingMaps() const
{
	if (!SHADERMANAGER.IsWorldPropMeshMode())
		return;
	ID3D11ShaderResourceView* views[4] = {};
	for (int i = 0; i < 4; ++i)
	{
		auto* image = m_buildingMaps[i].GetPointer();
		if (image && image->EnsureTextureReady(true) && image->GetTexturePointer())
			views[i] = image->GetTexturePointer()->GetD3DTexture();
	}
	if (auto* context = SHADERMANAGER.GetActiveContext())
		context->PSSetShaderResources(104, 4, views);
}

void CGrannyMaterial::ApplyRenderState()
{
	BindBuildingMaps();
	assert(m_pfnApplyRenderState!=NULL && "CGrannyMaterial::SavePipelineState");
	// Mobs: never bind sphere specular — camera-tracking white/blue wash on fur.
	if (ms_bForceDiffuseOnly)
		__ApplyDiffuseRenderState();
	else
		(this->*m_pfnApplyRenderState)();
}

void CGrannyMaterial::RestorePipelineState()
{
	assert(m_pfnRestoreRenderState!=NULL && "CGrannyMaterial::RestorePipelineState");
	if (ms_bForceDiffuseOnly)
		__RestoreDiffuseRenderState();
	else
		(this->*m_pfnRestoreRenderState)();
}

void CGrannyMaterial::Copy(CGrannyMaterial& rkMtrl)
{
	m_pgrnMaterial = rkMtrl.m_pgrnMaterial;
	m_roImage[0] =  rkMtrl.m_roImage[0];
	for (int i = 0; i < 4; ++i) m_buildingMaps[i] = rkMtrl.m_buildingMaps[i];
	m_roImage[1] =  rkMtrl.m_roImage[1];
    m_eType = rkMtrl.m_eType;
}

CGrannyMaterial::CGrannyMaterial()
{
	m_bTwoSideRender = false;
	m_dwLastCullRenderStateForTwoSideRendering = CULL_FRONT;

	Initialize();
}

CGrannyMaterial::~CGrannyMaterial()
{
}

CGrannyMaterial::EType CGrannyMaterial::GetType() const
{
	return m_eType;
}

void CGrannyMaterial::SetImagePointer(int iStage, CGraphicImage* pImage)
{
	assert(iStage<2 && "CGrannyMaterial::SetImagePointer");
	m_roImage[iStage]=pImage;
	if (iStage != 0)
		return;
	for (auto& map : m_buildingMaps)
		map.Clear();
	if (!pImage)
		return;
	std::string path = pImage->GetFileName();
	for (char& c : path)
		c = c == '\\' ? '/' : (char)tolower((unsigned char)c);
	if (path.find("/zone/c/building/") == std::string::npos ||
		path.size() < 4 || path.compare(path.size()-4, 4, ".dds") != 0)
		return;
	path.resize(path.size()-4);
	static const char* const suffix[] = {"_n.dds", "_h.dds", "_orm.dds", "_s.dds"};
	for (int i = 0; i < 4; ++i)
	{
		const std::string name = path + suffix[i];
		if (CEterPackManager::Instance().isExist(name.c_str()))
			m_buildingMaps[i] = static_cast<CGraphicImage*>(CResourceManager::Instance().GetResourcePointer(name.c_str()));
	}
}

bool CGrannyMaterial::IsIn(const char* c_szImageName, int* piStage)
{
	std::string strImageName = c_szImageName;
	CFileNameHelper::StringPath(strImageName);

	granny_texture * pgrnDiffuseTexture = GrannyGetMaterialTextureByType(m_pgrnMaterial, GrannyDiffuseColorTexture);
	if (pgrnDiffuseTexture)
	{
		std::string strDiffuseFileName = pgrnDiffuseTexture->FromFileName;
		CFileNameHelper::StringPath(strDiffuseFileName);
		if (strDiffuseFileName == strImageName)
		{
			*piStage=0;
			return true;
		}
	}

    granny_texture * pgrnOpacityTexture = GrannyGetMaterialTextureByType(m_pgrnMaterial, GrannyOpacityTexture);
	if (pgrnOpacityTexture)
	{
		std::string strOpacityFileName = pgrnOpacityTexture->FromFileName;
		CFileNameHelper::StringPath(strOpacityFileName);
		if (strOpacityFileName == strImageName)
		{
			*piStage=1;
			return true;
		}
	}

	return false;
}

void CGrannyMaterial::SetSpecularInfo(BOOL bFlag, float fPower, BYTE uSphereMapIndex, bool bCalm)
{
	m_fSpecularPower = fPower;
	m_bSphereMapIndex = uSphereMapIndex;
	m_bSpecularEnable = bFlag;
	m_bCalmSpecular = bCalm && (bFlag != FALSE);

	if (bFlag)
	{
		m_pfnApplyRenderState = &CGrannyMaterial::__ApplySpecularRenderState;
		m_pfnRestoreRenderState = &CGrannyMaterial::__RestoreSpecularRenderState;
	}
	else
	{
		m_bCalmSpecular = false;
		m_pfnApplyRenderState = &CGrannyMaterial::__ApplyDiffuseRenderState;
		m_pfnRestoreRenderState = &CGrannyMaterial::__RestoreDiffuseRenderState;
	}
}

bool CGrannyMaterial::IsEqual(granny_material* pgrnMaterial) const
{
	if (m_pgrnMaterial==pgrnMaterial)
		return true;

	return false;
}

ID3D11ShaderResourceView* CGrannyMaterial::GetD3DTexture(int iStage) const
{
	const CGraphicImage::TRef & ratImage = m_roImage[iStage];

	if (ratImage.IsNull())
		return nullptr;

	CGraphicImage * pImage = ratImage.GetPointer();
	if (!pImage)
		return nullptr;

	// Skinned actors (mobs/PC): always sync upload. Async streaming left t0 unbound
	// → black/wrong fur that "changed color" when the camera moved or on death.
	if (!pImage->EnsureTextureReady(true))
		return nullptr;

	const CGraphicTexture * pTexture = pImage->GetTexturePointer();
	if (!pTexture)
		return nullptr;
	return pTexture->GetD3DTexture();
}

bool CGrannyMaterial::IsTextureLoaded() const
{
	const CGraphicImage::TRef & ratImage = m_roImage[0];

	if (ratImage.IsNull())
		return false;

	CGraphicImage * pImage = ratImage.GetPointer();
	if (!pImage)
		return false;

	if (pImage->IsEmpty())
		return false;

	if (!pImage->EnsureTextureReady(true))
		return false;

	const CGraphicTexture * pTexture = pImage->GetTexturePointer();
	if (!pTexture || pTexture->IsEmpty())
		return false;

	return (pTexture->GetD3DTexture() != NULL);
}

CGraphicImage * CGrannyMaterial::GetImagePointer(int iStage) const
{
	const CGraphicImage::TRef & ratImage = m_roImage[iStage];

	if (ratImage.IsNull())
		return NULL;

	CGraphicImage * pImage = ratImage.GetPointer();
	return pImage;
}

const CGraphicTexture* CGrannyMaterial::GetDiffuseTexture() const
{
	if (m_roImage[0].IsNull())
		return NULL;

	return m_roImage[0].GetPointer()->GetTexturePointer();
}

const CGraphicTexture* CGrannyMaterial::GetOpacityTexture() const
{
	if (m_roImage[1].IsNull())
		return NULL;

	return m_roImage[1].GetPointer()->GetTexturePointer();
}

BOOL CGrannyMaterial::__IsSpecularEnable() const
{
	return m_bSpecularEnable;
}

float CGrannyMaterial::__GetSpecularPower() const
{
	return m_fSpecularPower;
}

extern const std::string& GetModelLocalPath();
extern const std::string& GetModelDirPath();

CGraphicImage* CGrannyMaterial::__GetImagePointer(const char* fileName)
{
	assert(*fileName != '\0');

	CResourceManager& rkResMgr = CResourceManager::Instance();
	CEterPackManager& rkPack = CEterPackManager::Instance();
	const int fileName_len = (int)(strlen(fileName));
	const bool absolute = fileName_len > 2 && fileName[1] == ':';

	// Path as stored ("d:\ymir work\...\x.dds") - every classic Metin2 model.
	if (absolute && rkPack.isExist(fileName))
		return static_cast<CGraphicImage*>(rkResMgr.GetResourcePointer(fileName));

	// SUPPORT_LOCAL_TEXTURE: relative name next to a model loaded by relative path.
	const std::string& modelLocalPath = GetModelLocalPath();
	if (!absolute && fileName_len > 2 && !modelLocalPath.empty())
	{
		const std::string candidate = modelLocalPath + fileName;
		if (rkPack.isExist(candidate.c_str()))
			return static_cast<CGraphicImage*>(rkResMgr.GetResourcePointer(candidate.c_str()));
	}

	// ATH64: SpeedTree -> Max -> Granny exports store a bare file name
	// ("oak_color.dds") or a path from another PC ("C:\Users\...\Oak_Color.dds"):
	// use that file name next to the GR2 (d:/ymir work/tree/.../oak_color.dds).
	{
		const std::string& modelDir = GetModelDirPath();
		const char* slash = (std::max)(strrchr(fileName, '/'), strrchr(fileName, '\\'));
		const std::string baseName = slash ? slash + 1 : fileName;
		if (!modelDir.empty() && !baseName.empty())
		{
			std::string lowerName = baseName;
			for (char& c : lowerName)
				c = (char)tolower((unsigned char)c);
			const std::string* names[2] = { &lowerName, &baseName };
			for (const std::string* name : names)
			{
				const std::string candidate = modelDir + *name;
				if (rkPack.isExist(candidate.c_str()))
					return static_cast<CGraphicImage*>(rkResMgr.GetResourcePointer(candidate.c_str()));
			}
		}
	}

	// Original behaviour (also local files outside the packs).
	if (!absolute && fileName_len > 2)
	{
		char localFileName[256];
		int localFileName_len = (int)(modelLocalPath.length() + 1 + fileName_len);
		if (localFileName_len < sizeof(localFileName) - 1)
		{
			_snprintf(localFileName, sizeof(localFileName), "%s%s", modelLocalPath.c_str(), fileName);
			return static_cast<CGraphicImage*>(rkResMgr.GetResourcePointer(localFileName));
		}
	}

	CResource* pResource = rkResMgr.GetResourcePointer(fileName);
	return static_cast<CGraphicImage*>(pResource);
}

bool CGrannyMaterial::CreateFromGrannyMaterialPointer(granny_material * pgrnMaterial)
{
	m_pgrnMaterial = pgrnMaterial;

	granny_texture * pgrnDiffuseTexture = NULL;
	granny_texture * pgrnOpacityTexture = NULL;

	if (pgrnMaterial)
	{
		if (pgrnMaterial->MapCount > 1 && !_strnicmp(pgrnMaterial->Name, "Blend", 5))
		{
			// Exported Blend leaf/frond layers can store their texture directly
			// on the child material rather than behind another Diffuse Color map.
			auto getLayerTexture = [](const granny_material* layer) -> granny_texture*
			{
				if (!layer)
					return nullptr;
				auto* texture = GrannyGetMaterialTextureByType(layer, GrannyDiffuseColorTexture);
				return texture ? texture : layer->Texture;
			};
			pgrnDiffuseTexture = getLayerTexture(pgrnMaterial->Maps[0].Material);
			pgrnOpacityTexture = getLayerTexture(pgrnMaterial->Maps[1].Material);
		}
		else
		{
			pgrnDiffuseTexture = GrannyGetMaterialTextureByType(m_pgrnMaterial, GrannyDiffuseColorTexture);
			pgrnOpacityTexture = GrannyGetMaterialTextureByType(m_pgrnMaterial, GrannyOpacityTexture);
		}

		{
			granny_int32 twoSided = 0;
			granny_data_type_definition TwoSidedFieldType[] =
			{
				{GrannyInt32Member, "Two-sided"},
				{GrannyEndMember},
			};
#if GrannyProductMinorVersion==4
			granny_variant twoSideResult = GrannyFindMatchingMember(pgrnMaterial->ExtendedData.Type, pgrnMaterial->ExtendedData.Object, "Two-sided");

			if (NULL != twoSideResult.Type)
				GrannyConvertSingleObject(twoSideResult.Type, twoSideResult.Object, TwoSidedFieldType, &twoSided);
#elif GrannyProductMinorVersion==7
			granny_variant twoSideResult;
			bool findMatchResult = GrannyFindMatchingMember(pgrnMaterial->ExtendedData.Type, pgrnMaterial->ExtendedData.Object, "Two-sided", &twoSideResult);
			if (NULL != twoSideResult.Type && findMatchResult)
				GrannyConvertSingleObject(twoSideResult.Type, twoSideResult.Object, TwoSidedFieldType, &twoSided);
#elif GrannyProductMinorVersion==11 || GrannyProductMinorVersion==9 || GrannyProductMinorVersion==8
			granny_variant twoSideResult;
			bool gfmm_bool = GrannyFindMatchingMember(pgrnMaterial->ExtendedData.Type, pgrnMaterial->ExtendedData.Object, "Two-sided", &twoSideResult);
			if (NULL != twoSideResult.Type)
				GrannyConvertSingleObject(twoSideResult.Type, twoSideResult.Object, TwoSidedFieldType, &twoSided, 0);
#else
#error "unknown granny version"
#endif

			m_bTwoSideRender = 1 == twoSided;
		}
	}

	if (pgrnDiffuseTexture)
		SetImagePointer(0, __GetImagePointer(pgrnDiffuseTexture->FromFileName));

	if (pgrnOpacityTexture)
		m_roImage[1].SetPointer(__GetImagePointer(pgrnOpacityTexture->FromFileName));

	bool bHasOpacityMap = false;
	if (!m_roImage[1].IsNull())
	{
		const char * c_szOpacityFileName = m_roImage[1].GetPointer()->GetFileName();
		if (c_szOpacityFileName && '\0' != *c_szOpacityFileName)
			bHasOpacityMap = CEterPackManager::Instance().isExist(c_szOpacityFileName);

		if (!bHasOpacityMap)
			m_roImage[1] = NULL;
	}

	m_eType = bHasOpacityMap ? TYPE_BLEND_PNT : TYPE_DIFFUSE_PNT;

	return true;
}

void CGrannyMaterial::Initialize()
{
	m_roImage[0] = NULL;
	m_roImage[1] = NULL;
	m_bCalmSpecular = false;

	SetSpecularInfo(FALSE, 0.0f, 0);
}

void CGrannyMaterial::__ApplyDiffuseRenderState()
{
	ID3D11ShaderResourceView* pTexture = GetD3DTexture(0);

	SHADERMANAGER.SetShaderResource(0, pTexture);

	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.SetShaderResource(6, NULL);
		SHADERMANAGER.SetSpecularColor(0.0f, 0.0f, 0.0f);
		SHADERMANAGER.SetSpecularScrollOffset(0.0f, 0.0f);
		// Never wipe ForceDiffuseOnly (w < 0) here — old SpecularTune(0,0) before the
		// mob branch raced Commit and left fur under cascade for a draw.
		if (!ms_bForceDiffuseOnly)
			SHADERMANAGER.SetSpecularTune(0.0f, 0.0f);
	}

	// Mobs (ForceDiffuseOnly): always opaque — BLEND_PNT alpha-test on fur DDS
	// punched grass-through holes and zebra flicker when the camera moved.
	if (ms_bForceDiffuseOnly)
	{
		if (SHADERMANAGER.IsInitialized())
		{
			SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
			// w < 0 → mesh_skinned_ps skips skill-glow spill (neon corpses)
			SHADERMANAGER.SetSpecularTune(0.0f, -1.0f);
		}
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
		SHADERMANAGER.SetAlphaTest(false, 0.0f);
		// Map props: keep one-sided cull — CULL_NONE drew yurt inner+outer roofs
		// in the same depth and shredded the texture ("2 plane pe cort").
		if (SHADERMANAGER.IsWorldPropMeshMode())
			SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_FRONT);
		else if (m_bTwoSideRender || m_eType == TYPE_BLEND_PNT)
			SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
		return;
	}

	if (m_eType == TYPE_BLEND_PNT)
	{
		// Metin DX9 opacity cutout: alpha-test + Z-write, no blend.
		// Actors: CULL_NONE (sash ribbons). Map props: CULL_FRONT (yurt shells).
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
		SHADERMANAGER.SetAlphaTest(true, 1.0f / 255.0f);
		if (SHADERMANAGER.IsWorldPropMeshMode())
			SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_FRONT);
		else
			SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	}
	else
	{
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
		SHADERMANAGER.SetAlphaTest(false, 0.0f);
		if (SHADERMANAGER.IsWorldPropMeshMode())
			SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_FRONT);
		else if (m_bTwoSideRender)
			SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	}
}

void CGrannyMaterial::__RestoreDiffuseRenderState()
{
	if (m_eType == TYPE_BLEND_PNT)
		SHADERMANAGER.SetAlphaTest(false, 0.0f);

	// Under ForceDiffuseOnly, Apply clears specular but the old Restore did not —
	// leftover SRV6 / vPBRParams made fur black/glossy after the flag dropped.
	if (ms_bForceDiffuseOnly && SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.SetShaderResource(6, NULL);
		SHADERMANAGER.SetSpecularColor(0.0f, 0.0f, 0.0f);
		SHADERMANAGER.SetSpecularTune(0.0f, -1.0f);
		SHADERMANAGER.SetSpecularScrollOffset(0.0f, 0.0f);
		SHADERMANAGER.SetSpecularPower(0.0f);
	}
}

void CGrannyMaterial::BindSphereMap()
{
	if (!SHADERMANAGER.IsInitialized())
		return;
	if (m_bSphereMapIndex >= SPHEREMAP_NUM)
		return;
	CGraphicTexture* pkSphere = ms_akSphereMapInstance[m_bSphereMapIndex].GetTexturePointer();
	SHADERMANAGER.SetShaderResource(6, pkSphere ? pkSphere->GetD3DTexture() : NULL);
}

void CGrannyMaterial::__ApplySpecularRenderState()
{
	// Cutout (BLEND_PNT) still needs sphere chrome — early diffuse-only return
	// left sash/acce gold flat after VS_INST ACCE. Keep alpha-test, then bind specular.
	const bool bCutout = (m_eType == TYPE_BLEND_PNT);
	if (bCutout)
		__ApplyDiffuseRenderState();
	else
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);

	ID3D11ShaderResourceView* pTexture = GetD3DTexture(0);
	// Do NOT Reload() here — Clear() wipes m_deferredFileData, then pack Get for
	// "d:\ymir work\..." often fails → permanent black weapons/hair/face.
	// GetD3DTexture already calls EnsureTextureReady() which uploads deferred bytes.
	SHADERMANAGER.SetShaderResource(0, pTexture);

	if (SHADERMANAGER.IsInitialized() && !ms_bForceDiffuseOnly)
	{
		CGraphicTexture* pkSphere = ms_akSphereMapInstance[m_bSphereMapIndex].GetTexturePointer();
		SHADERMANAGER.SetShaderResource(6, pkSphere ? pkSphere->GetD3DTexture() : NULL);

		// Keep TEXTURE1 for DX9-compat; PS scroll uses vPBRParams.xy (matTexture1 is
		// stomped by terrain splat / shadow projection and often kills animation).
		SHADERMANAGER.SetTextureMatrix(1, &ms_matSpecular);
		// Always live scroll (user wants moving chrome). Strobe is prevented by
		// whole-PC solo when sash is equipped — not by freezing UV.
		// Calm: slightly softer tune only (attach parts still animate with armor).
		SHADERMANAGER.SetSpecularScrollOffset(ms_v3SpecularTrans.x, ms_v3SpecularTrans.y);

		SHADERMANAGER.SetSpecularColor(g_fSpecularColor.r, g_fSpecularColor.g, g_fSpecularColor.b);
		SHADERMANAGER.SetSpecularPower(__GetSpecularPower());

		float fCharSpec = Frustum::Instance().characterSpecularLightPower;
		if (fCharSpec < 0.25f)
			fCharSpec = 1.0f;
		if (fCharSpec > 1.25f)
			fCharSpec = 1.25f;
		if (m_bCalmSpecular)
			SHADERMANAGER.SetSpecularTune(1.05f * fCharSpec, 40.0f);
		else
			SHADERMANAGER.SetSpecularTune(1.35f * fCharSpec, 48.0f);
	}

	// Sash/weapon: two-sided. Map props: one-sided (yurt inner/outer z-fight).
	if (SHADERMANAGER.IsWorldPropMeshMode())
		SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_FRONT);
	else
		SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	(void)bCutout;
	(void)m_bTwoSideRender;
}

void CGrannyMaterial::__RestoreSpecularRenderState()
{
	// DX11: clear sticky sphere map so the next mesh cannot inherit chrome wash.
	// Do NOT zero SpecularTune/Color — raced LockPcMeshSpecular → strobe.
	// Do NOT zero scroll xy — VS_INST Restore between tri-groups made skinned
	// sash/weapon chrome flip scroll on/off every draw ("trepideaza").
	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.SetShaderResource(6, NULL);
	if (SHADERMANAGER.IsWorldPropMeshMode())
		SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_FRONT);
	else
		SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
}

void CGrannyMaterial::CreateSphereMap(UINT uMapIndex, const char* c_szSphereMapImageFileName)
{
	CResourceManager& rkResMgr = CResourceManager::Instance();
	CGraphicImage * pImage = (CGraphicImage *)rkResMgr.GetResourcePointer(c_szSphereMapImageFileName);
	ms_akSphereMapInstance[uMapIndex].SetImagePointer(pImage);
}

void CGrannyMaterial::DestroySphereMap()
{
	// Shutdown can hit this after heap stress (mass shop spawn); never let
	// a bad image ref take down the whole process mid-Destroy().
	__try
	{
		for (UINT uMapIndex = 0; uMapIndex < SPHEREMAP_NUM; ++uMapIndex)
			ms_akSphereMapInstance[uMapIndex].Destroy();
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
	}
}

/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CGrannyMaterialPalette::CGrannyMaterialPalette()
{
}

CGrannyMaterialPalette::~CGrannyMaterialPalette()
{
	Clear();
}

void CGrannyMaterialPalette::Copy(const CGrannyMaterialPalette& rkMtrlPalSrc)
{
	m_mtrlVector=rkMtrlPalSrc.m_mtrlVector;
}

void CGrannyMaterialPalette::Clear()
{
	m_mtrlVector.clear();
}

CGrannyMaterial& CGrannyMaterialPalette::GetMaterialRef(DWORD mtrlIndex)
{
	assert(mtrlIndex<m_mtrlVector.size());
	return *m_mtrlVector[mtrlIndex].GetPointer();
}

const CGrannyMaterial& CGrannyMaterialPalette::GetMaterialRef(DWORD mtrlIndex) const
{
	assert(mtrlIndex < m_mtrlVector.size());
	return *m_mtrlVector[mtrlIndex].GetPointer();
}

void CGrannyMaterialPalette::SetMaterialImagePointer(const char* c_szImageName, CGraphicImage* pImage)
{
	DWORD size=(DWORD)(m_mtrlVector.size());
	DWORD i;
	for (i=0; i<size; ++i)
	{
		CGrannyMaterial::TRef& roMtrl=m_mtrlVector[i];

		int iStage;
		if (roMtrl->IsIn(c_szImageName, &iStage))
		{
			CGrannyMaterial* pkNewMtrl=new CGrannyMaterial;
			pkNewMtrl->Copy(*roMtrl.GetPointer());
			pkNewMtrl->SetImagePointer(iStage, pImage);
			roMtrl=pkNewMtrl;

			return;
		}
	}
}

void CGrannyMaterialPalette::SetMaterialData(const char* c_szMtrlName, const SMaterialData& c_rkMaterialData)
{
	if (c_szMtrlName)
	{
		std::vector<CGrannyMaterial::TRef>::iterator i;
		for (i=m_mtrlVector.begin(); i!=m_mtrlVector.end(); ++i)
		{
			CGrannyMaterial::TRef& roMtrl=*i;

			int iStage;
			if (roMtrl->IsIn(c_szMtrlName, &iStage))
			{
				CGrannyMaterial* pkNewMtrl=new CGrannyMaterial;
				pkNewMtrl->Copy(*roMtrl.GetPointer());
				pkNewMtrl->SetImagePointer(iStage, c_rkMaterialData.pImage);
				pkNewMtrl->SetSpecularInfo(c_rkMaterialData.isSpecularEnable, c_rkMaterialData.fSpecularPower,
					c_rkMaterialData.bSphereMapIndex, c_rkMaterialData.bCalmSpecular != 0);
				roMtrl=pkNewMtrl;

				return;
			}
		}
	}
	else
	{
		std::vector<CGrannyMaterial::TRef>::iterator i;
		for (i=m_mtrlVector.begin(); i!=m_mtrlVector.end(); ++i)
		{
			CGrannyMaterial::TRef& roMtrl=*i;
			roMtrl->SetSpecularInfo(c_rkMaterialData.isSpecularEnable, c_rkMaterialData.fSpecularPower,
				c_rkMaterialData.bSphereMapIndex, c_rkMaterialData.bCalmSpecular != 0);
		}
	}
}

void CGrannyMaterialPalette::SetSpecularInfo(const char* c_szMtrlName, BOOL bEnable, float fPower)
{
	DWORD size=(DWORD)(m_mtrlVector.size());
	DWORD i;
	if (c_szMtrlName)
	{
		for (i=0; i<size; ++i)
		{
			CGrannyMaterial::TRef& roMtrl=m_mtrlVector[i];

			int iStage;
			if (roMtrl->IsIn(c_szMtrlName, &iStage))
			{
				roMtrl->SetSpecularInfo(bEnable, fPower, 0);
				return;
			}
		}
	}
	else
	{
		for (i=0; i<size; ++i)
		{
			CGrannyMaterial::TRef& roMtrl=m_mtrlVector[i];
			roMtrl->SetSpecularInfo(bEnable, fPower, 0);
		}
	}
}

DWORD CGrannyMaterialPalette::RegisterMaterial(granny_material* pgrnMaterial)
{
	DWORD size=(DWORD)(m_mtrlVector.size());
	DWORD i;
	for (i=0; i<size; ++i)
	{
		CGrannyMaterial::TRef& roMtrl=m_mtrlVector[i];
		if (roMtrl->IsEqual(pgrnMaterial))
			return i;
	}

	CGrannyMaterial* pkNewMtrl=new CGrannyMaterial;
	pkNewMtrl->CreateFromGrannyMaterialPointer(pgrnMaterial);
	m_mtrlVector.push_back(pkNewMtrl);

	return size;
}

DWORD CGrannyMaterialPalette::GetMaterialCount() const
{
	return (DWORD)(m_mtrlVector.size());
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
