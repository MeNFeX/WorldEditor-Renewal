#include "StdAfx.h"
#include "CRenderTarget.h"
#include "../EterLib/Camera.h"
#include "../EterLib/CRenderTargetManager.h"
#include "../EterLib/StateManager.h"
#include "../EterLib/ShaderManager.h"
#include "../EterPythonLib/PythonGraphic.h"

#include "../EterBase/Timer.h"
#include "../EterBase/CRC32.h"

#include <algorithm>
#include <cmath>

#include "../GameLib/GameType.h"
#include "../GameLib/MapType.h"
#include "../GameLib/ItemData.h"
#include "../GameLib/ItemManager.h"
#include "../GameLib/ActorInstance.h"
#include "../EterLib/GrpObjectInstance.h"
#include "../UserInterface/InstanceBase.h"
#include "../UserInterface/PythonNonPlayer.h"
#include "../EterGrnLib/ThingInstance.h"
#include "../GameLib/RaceData.h"
#include "../UserInterface/StickerCatalog.h"
#include "../UserInterface/StickerMeshUtil.h"
#include "../EterGrnLib/LODController.h"
#include "ResourceManager.h"
#include "GrpImage.h"
#include "GrpScreen.h"
#include "../EterGrnLib/GrannyState.h"
#include "../EterGrnLib/Material.h"
#include "../SphereLib/frustum.h"
#include "../EffectLib/EffectInstance.h"

namespace
{
	constexpr DWORD STICKER_PLANE_SURFACE_BASE = 0x70000000;

	void PreparePreviewModel(CInstanceBase* pModel)
	{
		if (!pModel)
			return;

		// RT models sit at (0,0,0) far from the world camera/player:
		//  - SkipLod: UpdateLODLevel must not clamp ani FPS by world distance
		//  - AlwaysRender: crowd PC Motion/Deform throttles use distance-to-main and
		//    would freeze idle previews (almost never MotionProcess at "far" range).
		// ChangeArmor→SetRace recreates the graphic thing and clears SkipLod — callers
		// must re-run this after gear changes (UpdateModel also re-applies each frame).
		pModel->SetAlwaysRender(true);
		CActorInstance& rkThing = pModel->GetGraphicThingInstanceRef();
		rkThing.SetSkipLod(true);
		// Frustum Hide / Create order can leave isShow=false; GraphicObjectInstance::Render
		// and Deform both early-out then → black RT with attaching FX sparks only.
		rkThing.Show();

		// Keep race attaching FX + boss auras in wiki/RT portraits (spin + glow).
		// Previously DetachBossEffect/ClearAttachingEffect left mobs as tiny dark meshes.

		CActorInstance* pHorse = pModel->GetHorseActorPtr();
		if (pHorse)
		{
			pHorse->SetSkipLod(true);
			pHorse->Show();
		}
	}

	bool IsPreviewStone(CInstanceBase* pModel)
	{
		if (!pModel)
			return false;
		if (pModel->IsStone())
			return true;
		BYTE bRaceType = CActorInstance::TYPE_NPC;
		return CPythonNonPlayer::Instance().GetInstanceType(
				static_cast<DWORD>(pModel->GetRace()), &bRaceType)
			&& bRaceType == CActorInstance::TYPE_STONE;
	}

	bool ResolveGraphicImageSize(CGraphicImage* graphic_image, float& outWidth, float& outHeight)
	{
		if (!graphic_image)
			return false;

		if (!graphic_image->IsData())
			graphic_image->Load();

		if (!graphic_image->IsData() || graphic_image->IsEmpty())
			return false;

		if (!graphic_image->EnsureTextureReady())
			return false;

		outWidth = static_cast<float>(graphic_image->GetWidth());
		outHeight = static_cast<float>(graphic_image->GetHeight());

		if (outWidth >= 1.0f && outHeight >= 1.0f)
			return true;

		if (CGraphicTexture* texture = graphic_image->GetTexturePointer())
		{
			outWidth = static_cast<float>(texture->GetWidth());
			outHeight = static_cast<float>(texture->GetHeight());
		}

		return outWidth >= 1.0f && outHeight >= 1.0f;
	}
}

CRenderTarget::~CRenderTarget()
{
#ifdef ENABLE_ITEM_STICKER_SYSTEM
	ClearStickerWeaponThing();
#endif
}

CRenderTarget::CRenderTarget(const DWORD width, const DWORD height) :
	m_pModel(nullptr),
	m_pMountModel(nullptr),
	m_background(nullptr),
	m_modelRotation(0),
	m_dLastRotationTime(0.0),
	m_visible(false),
	m_dwLastShownMs(0),
	m_bStaleSkipped(false),
	m_pmodelRotationActive(true),
	m_v3Eye(0.0f, 0.0f, 0.0f),
	m_v3Target(0.0f, 0.0f, 0.0f),
	m_v3Up(0.0f, 0.0f, 1.0f),
	m_v3AngularVelocity(0.0f, 0.0f, 0.0f),
	m_bScale(1.0),
	m_bShowModel(true),
	m_bNeedsMountCamera(false),
	m_bNeedsPreviewFit(false),
	m_bPreviewFitFrames(0),
	m_fLastFitExtent(0.0f),
	m_bProcessThisFrame(true),
	m_dLastProcessTime(0.0),
	m_dwModelUpdateFrame(0)
#ifdef ENABLE_ITEM_STICKER_SYSTEM
	, m_bStickerWeaponCameraMode(false)
	, m_bStickerCameraSaved(false)
	, m_bStickerWeaponNeedsFit(false)
	, m_dwStickerWeaponVnum(0)
	, m_pStickerWeaponThing(nullptr)
	, m_bStickerWeaponRectValid(false)
	, m_iStickerWeaponRectLeft(0)
	, m_iStickerWeaponRectTop(0)
	, m_iStickerWeaponRectRight(0)
	, m_iStickerWeaponRectBottom(0)
	, m_fStickerSurfaceBias(0.4f)
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	, m_uPreviewBuffAffect(CInstanceBase::AFFECT_NUM)
#endif
{
	//auto pTex = new CGraphicRenderTargetTexture;
	auto pTex = std::make_unique<CGraphicRenderTargetTexture>();
	if (!pTex->Create(width, height, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_FORMAT_D16_UNORM))
	{
		//delete pTex;
		TraceError("CRenderTarget::CRenderTarget: Could not create CGraphicRenderTargetTexture %dx%d", width, height);
		throw std::runtime_error("CRenderTarget::CRenderTarget: Could not create CGraphicRenderTargetTexture");
	}

	m_renderTargetTexture = std::move(pTex);
	m_clearColor[0] = 0.0f;
	m_clearColor[1] = 0.0f;
	m_clearColor[2] = 0.0f;
	m_clearColor[3] = 1.0f;
	m_bTransparentBg = false;
}

void CRenderTarget::RenderTexture() const
{
	m_dwLastShownMs = ELTimer_GetFrameMSec();
	m_renderTargetTexture->Render(m_bTransparentBg);
}

bool CRenderTarget::IsDisplayStale() const
{
	// 0 = never blitted since becoming visible: render so the first blit has content.
	if (m_dwLastShownMs == 0)
		return false;
	return (ELTimer_GetFrameMSec() - m_dwLastShownMs) > 300;
}

void CRenderTarget::SetRenderingRect(RECT* rect) const
{
	m_renderTargetTexture->SetRenderingRect(rect);
}

void CRenderTarget::CreateTextures() const
{
	m_renderTargetTexture->CreateTextures();
}

void CRenderTarget::ReleaseTextures() const
{
	m_renderTargetTexture->ReleaseTextures();
}

void CRenderTarget::ResetModel()
{
#ifdef ENABLE_ITEM_STICKER_SYSTEM
	SetCameraMode(0);
#endif
	m_pMountModel.reset();
	if (m_pModel)
	{
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		ClearPreviewSkillBuff();
#endif
		m_pModel->DismountHorse();
		m_pModel->ClearWikiAffect();
		m_pModel.reset();
	}
}

void CRenderTarget::SetVisibility(bool isShow)
{
	const bool wasVisible = m_visible;
	m_visible = isShow;
	if (isShow && !wasVisible)
	{
		m_dwLastShownMs = 0;
		m_bStaleSkipped = false;
	}
	if (!isShow)
	{
		m_bProcessThisFrame = false;
		return;
	}

	m_bProcessThisFrame = true;

	if (!m_pModel)
		return;

	PreparePreviewModel(m_pModel.get());
	// Wiki listboxes call SetVisibility(True) every scroll/layout tick. Only reset
	// spin clock + WAIT on hidden→shown — otherwise fElapsed stays ~0 and models freeze.
	if (!wasVisible)
	{
		m_dLastRotationTime = 0.0;
		m_dLastProcessTime = 0.0;
		// Stones have no useful WAIT loop (SPAWN→end). Refresh WAIT freezes them.
		if (!IsPreviewStone(m_pModel.get()))
		{
			m_pModel->Refresh(CRaceMotionData::NAME_WAIT, true);
			m_pModel->SetLoopMotion(CRaceMotionData::NAME_WAIT);
		}
	}
}

void CRenderTarget::EnsurePreviewFlags()
{
	if (m_pModel)
		PreparePreviewModel(m_pModel.get());
	if (m_pMountModel)
		PreparePreviewModel(m_pMountModel.get());
}

static void ComputeMountCamera(CActorInstance* pHorse, Vector3& outEye, Vector3& outTarget)
{
	if (pHorse)
	{
		const float fH = pHorse->GetHeight();
		if (fH > 80.0f)
		{
			// Saddle is roughly at 65 % of mount height.
			const float fSaddle = fH * 0.65f;
			outTarget = Vector3(0.0f, 0.0f, fSaddle);
			// Eye: same distance ratio as SelectModel NPC auto-sizing.
			outEye    = Vector3(0.0f, -(fH * 8.9f), fSaddle + fH * 0.35f);
			return;
		}
	}
	// Fallback — used until resources finish loading.
	outEye    = Vector3(0.0f, -2800.0f, 700.0f);
	outTarget = Vector3(0.0f,     0.0f, 320.0f);
}

void CRenderTarget::SetMountModel(int mountRaceVnum)
{
	if (m_pModel)
		m_pModel->DismountHorse();
	m_bNeedsMountCamera = false;
	if (mountRaceVnum <= 0)
		return;
	if (!m_pModel)
		return;
	m_pModel->MountHorse(static_cast<UINT>(mountRaceVnum));

	// Try to set camera immediately; if the horse model isn't loaded yet (height == 0)
	// UpdateModel() will keep retrying each frame via m_bNeedsMountCamera.
	CActorInstance* pHorse = m_pModel->GetHorseActorPtr();
	if (pHorse)
		pHorse->SetSkipLod(true);
	ComputeMountCamera(pHorse, m_v3Eye, m_v3Target);
	if (!pHorse || pHorse->GetHeight() <= 80.0f)
		m_bNeedsMountCamera = true;  // schedule retry
}

void CRenderTarget::ClearMountModel()
{
	if (m_pModel)
	{
		m_pModel->DismountHorse();
		m_pModel->SetMotionMode(CRaceMotionData::MODE_GENERAL);
		m_pModel->GetGraphicThingInstanceRef().Stop();
		m_pModel->GetGraphicThingInstanceRef().RefreshActorInstance();
		// Reset camera to default character view.
		m_v3Eye    = Vector3(0.0f, -1000.0f, 600.0f);
		m_v3Target = Vector3(0.0f,     0.0f,  95.0f);
	}
	m_bNeedsMountCamera = false;
}

void CRenderTarget::SetPetModel(int petMobVnum)
{
	m_pMountModel.reset();
	if (petMobVnum <= 0)
		return;
	CInstanceBase::SCreateData kCreateData{};
	kCreateData.m_bType = CActorInstance::TYPE_NPC;
	kCreateData.m_dwRace = static_cast<DWORD>(petMobVnum);
	auto model = std::make_unique<CInstanceBase>();
	if (!model->Create(kCreateData))
		return;
	model->NEW_SetPixelPosition(TPixelPosition(200, 0, 0));
	PreparePreviewModel(model.get());
	model->SetRotation(0.0f);
	m_pMountModel = std::move(model);
}

void CRenderTarget::ClearPetModel()
{
	m_pMountModel.reset();
}

void CRenderTarget::SetScale(float fScale)
{
	m_bScale = fScale;
	// Do not recreate the model here — SelectModel(..., true) was clearing preview state.
}
void CRenderTarget::SelectModel(const int index, bool isFromScale)
{
	// Visible so Python setters gated on IsReady() (SetMotionIndex/SetArmor/…) work immediately.
	m_visible = true;
	m_bShowModel = true;
	m_bProcessThisFrame = true;

	if (m_pModel && !isFromScale && m_pModel->GetRace() == index)
	{
		// Same race reuse: still re-kick idle loop (once-motion leftover = T-pose).
		PreparePreviewModel(m_pModel.get());
		if (!IsPreviewStone(m_pModel.get()))
		{
			m_pModel->Refresh(CRaceMotionData::NAME_WAIT, true);
			m_pModel->SetLoopMotion(CRaceMotionData::NAME_WAIT);
		}
		// Re-fit: same race may land in a different wiki portrait size.
		if (index > (NRaceData::JOB_MAX_NUM * 2))
		{
			m_bNeedsPreviewFit = true;
			m_bPreviewFitFrames = 0;
			m_fLastFitExtent = 0.0f;
			FitPreviewCamera();
		}
		return;
	}

	if (isFromScale && m_pModel)
		m_pModel.reset();

	CInstanceBase::SCreateData kCreateData{};
	// Prefer mob_proto type; fall back to TYPE_NPC if Create fails.
	kCreateData.m_bType = CActorInstance::TYPE_NPC;
	if (index >= 0 && index < (NRaceData::JOB_MAX_NUM * 2))
		kCreateData.m_bType = CActorInstance::TYPE_PC;
	else
	{
		BYTE bRaceType = CActorInstance::TYPE_NPC;
		if (CPythonNonPlayer::Instance().GetInstanceType(static_cast<DWORD>(index), &bRaceType))
			kCreateData.m_bType = bRaceType;
	}
	kCreateData.m_dwRace = index;
	auto model = std::make_unique<CInstanceBase>();
	if (!model->Create(kCreateData))
	{
		TraceError("CRenderTarget::SelectModel: Create failed race=%d type=%d", index, kCreateData.m_bType);
		// Some races reject enemy/stone in preview — retry as NPC.
		if (kCreateData.m_bType != CActorInstance::TYPE_NPC &&
			kCreateData.m_bType != CActorInstance::TYPE_PC)
		{
			kCreateData.m_bType = CActorInstance::TYPE_NPC;
			model = std::make_unique<CInstanceBase>();
			if (!model->Create(kCreateData))
			{
				TraceError("CRenderTarget::SelectModel: NPC retry failed race=%d", index);
				ResetModel();
				return;
			}
		}
		else
		{
			ResetModel();
			return;
		}
	}
	m_pModel = std::move(model);
	m_pModel->NEW_SetPixelPosition(TPixelPosition(0, 0, 0));
	PreparePreviewModel(m_pModel.get());
	m_pModel->SetRotation(0.0f);
	// PC/NPC/mob: WAIT loop. Stones: keep SPAWN→end from Create (no WAIT).
	if (!IsPreviewStone(m_pModel.get()))
	{
		m_pModel->Refresh(CRaceMotionData::NAME_WAIT, true);
		m_pModel->SetLoopMotion(CRaceMotionData::NAME_WAIT);
	}
	else
	{
		// Ensure race attaching auras exist after any prior Clear on reused slots.
		m_pModel->GetGraphicThingInstanceRef().RefreshActorInstance();
	}

#ifdef ENABLE_SKILL_COLOR_SYSTEM
	// Preview model: skill-urile "effect to target" (ex: 93) se aplica pe el insusi.
	{
		CActorInstance* pkActor = m_pModel->GetGraphicThingInstancePtr();
		if (pkActor)
			pkActor->SetSkillPreviewMode(true);
	}
#endif

	if (index > (NRaceData::JOB_MAX_NUM * 2))
	{
		m_bNeedsPreviewFit = true;
		m_bPreviewFitFrames = 0;
		m_fLastFitExtent = 0.0f;
		FitPreviewCamera();
	}
	else
	{
		m_bNeedsPreviewFit = false;
		m_bPreviewFitFrames = 0;
		float fTargetHeight = 110.0f;
		m_v3Eye.x = 0.0f;
		m_v3Eye.y = -1000.0f;
		m_v3Eye.z = 600.0f;
		m_v3Target.x = 0.0f;
		m_v3Target.y = 0.0f;
		m_v3Target.z = 95.0f;

		auto& camera_manager = CCameraManager::instance();
		camera_manager.SetCurrentCamera(CCameraManager::DEFAULT_ORTHO_CAMERA);
		camera_manager.GetCurrentCamera()->SetTargetHeight(fTargetHeight);
		camera_manager.ResetToPreviousCamera();
	}
	m_modelRotation = 0.0f;
	m_dLastRotationTime = 0.0;
	// Wiki/mob portraits always spin unless Python later disables via SetRotation.
	if (index > (NRaceData::JOB_MAX_NUM * 2))
		m_pmodelRotationActive = true;
}

void CRenderTarget::FitPreviewCamera()
{
	if (!m_pModel)
		return;

	PreparePreviewModel(m_pModel.get());

	CActorInstance* ptrGraphicInstance = m_pModel->GetGraphicThingInstancePtr();
	if (!ptrGraphicInstance)
		return;

	const bool bStone = IsPreviewStone(m_pModel.get());

	// Camera zoom hint from Python SetScale: >1 closer, <1 further. Applied after base dist.
	const float fZoom = (m_bScale > 0.05f) ? m_bScale : 1.0f;

	float fRaceHeight = ptrGraphicInstance->GetHeight();

	float fBoxW = 0.0f, fBoxD = 0.0f, fBoxH = 0.0f;
	{
		Vector3 vtMin(0.0f, 0.0f, 0.0f), vtMax(0.0f, 0.0f, 0.0f);
		ptrGraphicInstance->GetBoundBox(&vtMin, &vtMax);
		fBoxW = fabsf(vtMax.x - vtMin.x);
		fBoxD = fabsf(vtMax.y - vtMin.y);
		fBoxH = fabsf(vtMax.z - vtMin.z);
		if (fBoxH > 1.0f)
			fRaceHeight = (std::max)(fRaceHeight, fBoxH);
	}

	// Full AABB for quadrupeds (depth toward camera); soft-cap so boss wings /
	// attaching FX don't send the camera to infinity (tiny dark portraits).
	float fExtent = (std::max)(fRaceHeight, (std::max)(fBoxW, fBoxD));
	if (!bStone && fRaceHeight > 40.0f && fExtent > fRaceHeight * 1.9f)
		fExtent = fRaceHeight * 1.55f;
	if (bStone)
	{
		// Glow/aura particles inflate AABB — prefer race height for stones.
		const float fStoneCap = (std::max)(fRaceHeight * 1.6f, 280.0f);
		if (fExtent > fStoneCap)
			fExtent = fStoneCap;
	}

	const float fWeakFloor = bStone ? 280.0f : 140.0f;
	const bool bAabbWeak = (fExtent < (bStone ? 80.0f : 20.0f))
		|| (fBoxW < 1.0f && fBoxH < 1.0f && fBoxD < 1.0f);
	if (bAabbWeak)
	{
		fExtent = fWeakFloor;
		fRaceHeight = fWeakFloor;
		m_bNeedsPreviewFit = true;
	}
	else
	{
		if (fRaceHeight < 20.0f)
			fRaceHeight = fExtent;
		if (bStone)
		{
			fExtent = (std::max)(260.0f, fExtent);
			fRaceHeight = (std::max)(200.0f, fRaceHeight);
		}
		fExtent = (std::max)(60.0f, fExtent);
		fRaceHeight = (std::max)(40.0f, (std::min)(fRaceHeight, fExtent));
	}

	// FOV 10° vertical. Use vertical half-tan as primary; only tighten for very
	// narrow slots so we don't over-zoom square chiefpreview frames.
	constexpr float kHalfTanV = 0.08748866f; // tan(5°)
	const float fW = static_cast<float>((std::max)(1, GetWidth()));
	const float fH = static_cast<float>((std::max)(1, GetHeight()));
	const float fAspect = fW / fH;
	float kHalfTan = kHalfTanV;
	if (fAspect < 0.55f)
	{
		const float kHalfTanH = kHalfTanV * (std::max)(0.35f, fAspect);
		kHalfTan = (std::min)(kHalfTanV, kHalfTanH);
	}

	// Tighter margins so wiki 47×87 slots fill with the mesh (was over-zoomed-out).
	const float kMargin = bStone ? 1.22f : 1.12f;
	float fDist = (fExtent * 0.5f) / kHalfTan * kMargin;

	const float boxMin = (std::min)(fW, fH);
	if (bStone)
		fDist *= (boxMin <= 55.0f) ? 1.05f : (boxMin <= 120.0f ? 1.02f : 1.0f);
	else if (boxMin <= 55.0f)
		fDist *= 0.95f; // narrow wiki list — push in so mobs aren't tiny dots
	else if (boxMin <= 120.0f)
		fDist *= 0.98f;

	fDist /= fZoom;

	if (bStone && fDist < 2400.0f)
		fDist = 2400.0f;

	const float kFarLimit = bStone ? 18000.0f : 18000.0f;
	if (fDist > kFarLimit)
		fDist = kFarLimit;
	if (fDist < 280.0f)
		fDist = 280.0f;

	const float fTargetHeight = fRaceHeight * (bStone ? 0.42f : 0.50f);
	m_v3Eye.x = 0.0f;
	m_v3Eye.y = -fDist;
	m_v3Eye.z = fTargetHeight + (bStone ? (fRaceHeight * 0.06f) : 0.0f);
	m_v3Target.x = 0.0f;
	m_v3Target.y = 0.0f;
	m_v3Target.z = fTargetHeight;

	m_fLastFitExtent = fExtent;

	auto& camera_manager = CCameraManager::instance();
	camera_manager.SetCurrentCamera(CCameraManager::DEFAULT_ORTHO_CAMERA);
	camera_manager.GetCurrentCamera()->SetTargetHeight(fTargetHeight);
	camera_manager.ResetToPreviousCamera();
}

bool CRenderTarget::SelectModelPC(int race, DWORD armor, DWORD weapon, DWORD hair, DWORD sash)
{
	// Must be visible so follow-up Python setters that check IsReady() also work
	m_visible = true;
	m_bProcessThisFrame = true;

	// Force recreate even if same race (gear may differ)
	if (m_pModel)
		m_pModel.reset();

	SelectModel(race, true);
	if (!m_pModel)
		return false;

	if (armor)
		m_pModel->SetArmor(armor);
	if (weapon)
		m_pModel->ChangeWeapon(weapon);
#ifdef ENABLE_SASH_SYSTEM
	if (sash)
		m_pModel->SetSash(sash);
#else
	(void)sash;
#endif

	// Body first + WAIT, then force hair rebind.
	// ChangeHair early-outs when PART_HAIR already matches — clear first so
	// RefreshState always rebinds PART_HAIR to the head bone (ninja/shaman).
	m_pModel->Refresh(CRaceMotionData::NAME_WAIT, true);
	m_pModel->SetLoopMotion(CRaceMotionData::NAME_WAIT);
	m_pModel->SetHair(0);
	if (hair)
		m_pModel->SetHair(hair);
	m_pModel->Refresh(CRaceMotionData::NAME_WAIT, true);
	m_pModel->SetLoopMotion(CRaceMotionData::NAME_WAIT);

	PreparePreviewModel(m_pModel.get());
	m_pModel->Deform();

	// Face / portrait framing — farther so head+hair fit small ESC quick-switch slots
	SetModelV3Eye(0.0f, -310.0f, 160.0f);
	SetModelV3Target(0.0f, 0.0f, 150.0f);
	RotateEyeAroundTarget(-12.0f, 0.0f);

	// Same bg as MultiFunctionalRender (uirendertarget) — temple preview_back,
	// scaled to fill the RT. Never force transparent on small slots.
	SetTransparentBackground(false);
	SetClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	static const char* kBgCandidates[] = {
		"d:/ymir work/ui/game/render/preview_back.tga",
		"d:/ymir work/ui/game/render/render_target.png",
		"d:/ymir work/ui/game/myshop_deco/model_view_bg.sub",
	};
	for (const char* path : kBgCandidates)
	{
		if (CreateBackground(path, 0, 0))
			break;
	}
	return m_pModel != nullptr;
}

int CRenderTarget::GetWidth() const
{
	return m_renderTargetTexture ? m_renderTargetTexture->GetWidth() : 0;
}

int CRenderTarget::GetHeight() const
{
	return m_renderTargetTexture ? m_renderTargetTexture->GetHeight() : 0;
}

bool CRenderTarget::CreateBackground(const char* imgPath, const DWORD width, const DWORD height)
{
	(void)width;
	(void)height;

	const DWORD bgWidth = static_cast<DWORD>(GetWidth());
	const DWORD bgHeight = static_cast<DWORD>(GetHeight());
	if (!bgWidth || !bgHeight)
	{
		TraceError("CRenderTarget::CreateBackground: invalid RT size %ux%u [%s]", bgWidth, bgHeight, imgPath ? imgPath : "");
		return false;
	}

	auto* graphic_image = dynamic_cast<CGraphicImage*>(CResourceManager::instance().GetResourcePointer(imgPath));
	if (!graphic_image)
	{
		TraceError("CRenderTarget::CreateBackground: resource not found [%s] (rt %ux%u)", imgPath ? imgPath : "", bgWidth, bgHeight);
		return false;
	}

	float imgWidth = 0.0f;
	float imgHeight = 0.0f;
	if (!ResolveGraphicImageSize(graphic_image, imgWidth, imgHeight))
	{
		TraceError("CRenderTarget::CreateBackground: load failed or invalid size [%s] (rt %ux%u, isData=%d isEmpty=%d)",
			imgPath ? imgPath : "", bgWidth, bgHeight, graphic_image->IsData() ? 1 : 0, graphic_image->IsEmpty() ? 1 : 0);
		return false;
	}

	m_background = std::make_unique<CGraphicImageInstance>();
	m_background->SetImagePointer(graphic_image);
	m_background->SetPosition(0.0f, 0.0f);
	m_background->SetScale(
		static_cast<float>(bgWidth) / imgWidth,
		static_cast<float>(bgHeight) / imgHeight);

	Tracef("CRenderTarget::CreateBackground OK rt=%ux%u img=%.0fx%.0f [%s]",
		bgWidth, bgHeight, imgWidth, imgHeight, imgPath ? imgPath : "");
	return true;
}

void CRenderTarget::ClearBackground()
{
	m_background.reset();
}

void CRenderTarget::SetClearColor(float r, float g, float b, float a)
{
	m_clearColor[0] = r;
	m_clearColor[1] = g;
	m_clearColor[2] = b;
	m_clearColor[3] = a;
}

void CRenderTarget::SetTransparentBackground(bool enabled)
{
	m_bTransparentBg = enabled;
	if (enabled)
	{
		SetClearColor(0.0f, 0.0f, 0.0f, 0.0f);
		ClearBackground();
	}
}

void CRenderTarget::PaintBackgroundOntoBoundTarget() const
{
	if (!m_background)
		return;

	const float width = static_cast<float>(GetWidth());
	const float height = static_cast<float>(GetHeight());
	if (width < 1.0f || height < 1.0f)
		return;

	auto& python_graphic = CPythonGraphic::Instance();
	// Offscreen flag already pushed by caller — BeginUI keeps this ortho/viewport.
	python_graphic.SetOrtho2D(width, height, python_graphic.GetOrthoDepth());
	python_graphic.SetViewport(0.0f, 0.0f, width, height);
	python_graphic.UpdateViewMatrix();
	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.BeginUI(); // honour IsHoldingOffscreenRenderTarget (keeps RT ortho)
		SHADERMANAGER.SetViewportSize(width, height);
		SHADERMANAGER.SetMatrix(MATRIX_VIEW, &CGraphicBase::GetIdentityMatrix());
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE); // opaque slate over clear
		SHADERMANAGER.CommitRenderState();
		SHADERMANAGER.CommitChanges();
	}
	m_background->Render();
}

void CRenderTarget::RenderBackground() const
{
	if (!m_visible || !m_background || !m_bProcessThisFrame)
		return;

	const float width = static_cast<float>(GetWidth());
	const float height = static_cast<float>(GetHeight());
	if (width < 1.0f || height < 1.0f)
		return;

	m_renderTargetTexture->SetRenderTarget();
	CGraphicRenderTargetTexture::Clear(m_clearColor[0], m_clearColor[1], m_clearColor[2], m_clearColor[3]);
	CGraphicBase::PushHoldOffscreenRenderTarget();

	PaintBackgroundOntoBoundTarget();

	CPythonGraphic::Instance().RestoreViewport();
	CGraphicBase::PopHoldOffscreenRenderTarget();
	m_renderTargetTexture->ResetRenderTarget();
	CGraphicBase::RestoreMainRenderTarget();
	// Must restore CB viewport — otherwise HUD pixel-path uses RT size (UI "hides"
	// until Ultra/Low toggle forces fullscreen again).
	if (SHADERMANAGER.IsInitialized())
	{
		UINT bbW = 0, bbH = 0;
		CGraphicBase::GetBackBufferSize(&bbW, &bbH);
		if (bbW < 64)
			bbW = 1024;
		if (bbH < 64)
			bbH = 768;
		SHADERMANAGER.SetViewportSize((float)bbW, (float)bbH);
		SHADERMANAGER.SanitizeGpuStateForUI();
	}
}

void CRenderTarget::ClampPreviewModelDrift()
{
	if (!m_pModel)
		return;

	TPixelPosition kPos;
	m_pModel->NEW_GetPixelPosition(&kPos);

	const float driftSq = kPos.x * kPos.x + kPos.y * kPos.y;
	constexpr float kMaxDrift = 80.0f;
	if (driftSq <= kMaxDrift * kMaxDrift)
		return;

	m_pModel->NEW_SetPixelPosition(TPixelPosition(0.0f, 0.0f, kPos.z));
}

void CRenderTarget::UpdateModel()
{
	// Not displayed by any UI window lately: no update/deform/render this frame.
	if (m_visible && IsDisplayStale())
	{
		m_bProcessThisFrame = false;
		m_bStaleSkipped = true;
		return;
	}
	if (m_bStaleSkipped)
	{
		// Resumed: restart the clocks so the pause is not one huge animation step.
		m_bStaleSkipped = false;
		m_dLastRotationTime = 0.0;
		m_dLastProcessTime = 0.0;
	}
	if (!IsReady())
	{
		// Keep frame processing while visible so RenderModel can paint slate
		// (post-switch: model may be missing until Python reconfigures).
		m_bProcessThisFrame = m_visible;
		return;
	}
	m_bProcessThisFrame = true;

	// Re-apply every frame: ChangeArmor/SetRace clears SkipLod; crowd LOD freezes far PCs.
	if (m_pModel)
		PreparePreviewModel(m_pModel.get());
	if (m_pMountModel)
		PreparePreviewModel(m_pMountModel.get());

#ifdef ENABLE_ITEM_STICKER_SYSTEM
	if (m_bStickerWeaponCameraMode && m_pStickerWeaponThing)
	{
		if (m_pmodelRotationActive && m_bShowModel)
		{
			const double dNow = CTimer::Instance().GetCurrentSecond();
			if (m_dLastRotationTime <= 0.0)
				m_dLastRotationTime = dNow;
			const float fElapsed = static_cast<float>(dNow - m_dLastRotationTime);
			m_dLastRotationTime = dNow;
			m_modelRotation += 90.0f * fElapsed;
			if (m_modelRotation >= 360.0f)
				m_modelRotation = fmod(m_modelRotation, 360.0f);
		}

		const float targetRot = (m_pmodelRotationActive && m_bShowModel) ? m_modelRotation : 0.0f;
		m_pStickerWeaponThing->SetSkipLod(true);
		m_pStickerWeaponThing->Show();
		m_pStickerWeaponThing->SetRotation(targetRot);
		m_pStickerWeaponThing->Update();
		m_pStickerWeaponThing->Transform();
		if (m_bStickerWeaponNeedsFit && FitStickerWeaponCamera())
			m_bStickerWeaponNeedsFit = false;
		m_dwModelUpdateFrame = ELTimer_GetFrameMSec();
		return;
	}
#endif

	if (!m_pModel)
		return;

	// Keep idle looping unless a skill/once motion is intentionally playing.
	// Gear changes (ChangeArmor→SetRace) can drop SkipLod/AlwaysRender mid-frame;
	// PreparePreviewModel above restores flags, then ensure WAIT is still active.
	// Stones have no useful WAIT — forcing it every tick freezes metin spin/aura.
	{
		const bool bBusy = m_pModel->IsAttacking() || m_pModel->IsDead() || m_pModel->IsKnockDown()
			|| m_pModel->IsUsingSkill();
		if (!bBusy && !m_pModel->IsWaiting() && !IsPreviewStone(m_pModel.get()))
		{
			m_pModel->Refresh(CRaceMotionData::NAME_WAIT, true);
			m_pModel->SetLoopMotion(CRaceMotionData::NAME_WAIT);
		}
	}
	if (m_pMountModel)
	{
		const bool bBusy = m_pMountModel->IsAttacking() || m_pMountModel->IsDead() || m_pMountModel->IsKnockDown()
			|| m_pMountModel->IsUsingSkill();
		if (!bBusy && !m_pMountModel->IsWaiting())
		{
			m_pMountModel->Refresh(CRaceMotionData::NAME_WAIT, true);
			m_pMountModel->SetLoopMotion(CRaceMotionData::NAME_WAIT);
		}
	}

	// 1. Advance rotation using absolute time
	if (m_pmodelRotationActive && m_bShowModel)
	{
		const double dNow = CTimer::Instance().GetCurrentSecond();
		if (m_dLastRotationTime <= 0.0)
			m_dLastRotationTime = dNow;
		const float fElapsed = static_cast<float>(dNow - m_dLastRotationTime);
		m_dLastRotationTime = dNow;
		m_modelRotation += 90.0f * fElapsed;
		if (m_modelRotation >= 360.0f)
			m_modelRotation = fmod(m_modelRotation, 360.0f);
	}

	// 2. Apply rotation. ActorInstance::SetRotation only stores m_fcurRotation;
	//    RotationProcess / CGraphicObjectInstance::SetRotation write m_mRotation
	//    used by Transform. Do both so wiki metins spin even if Update is light.
	const float targetRot = (m_pmodelRotationActive && m_bShowModel) ? m_modelRotation : 0.0f;
	if (m_pModel->IsMountingHorse())
		m_pModel->SetHorseRotation(targetRot);
	else
		m_pModel->SetRotation(targetRot);
	if (m_pMountModel)
		m_pMountModel->SetRotation(targetRot);

	// Belt: push yaw into graphic matrix regardless of ActorInstance blend state.
	{
		CActorInstance& rkActor = m_pModel->GetGraphicThingInstanceRef();
		static_cast<CGraphicObjectInstance&>(rkActor).SetRotation(targetRot);
		if (m_pMountModel)
		{
			CActorInstance& rkMount = m_pMountModel->GetGraphicThingInstanceRef();
			static_cast<CGraphicObjectInstance&>(rkMount).SetRotation(targetRot);
		}
	}

	// Keep AlwaysRender/SkipLod asserted after any Refresh above.
	PreparePreviewModel(m_pModel.get());
	if (m_pMountModel)
		PreparePreviewModel(m_pMountModel.get());

	// 3. Update (commits rotation, state machine, motion) — runs every frame
	m_pModel->Update();
	if (m_pMountModel)
		m_pMountModel->Update();

	// Re-apply graphic yaw after Update — RotationProcess may rewrite from m_rotEnd
	// but stone light-paths can skip it; keep preview spin authoritative.
	{
		CActorInstance& rkActor = m_pModel->GetGraphicThingInstanceRef();
		rkActor.SetRotation(targetRot);
		static_cast<CGraphicObjectInstance&>(rkActor).SetRotation(targetRot);
		if (m_pMountModel)
		{
			CActorInstance& rkMount = m_pMountModel->GetGraphicThingInstanceRef();
			rkMount.SetRotation(targetRot);
			static_cast<CGraphicObjectInstance&>(rkMount).SetRotation(targetRot);
		}
	}

	// 4. Transform (advances animation, builds bone matrices) — runs every frame
	//    Must run every frame to stay in sync with world characters.
	m_pModel->Transform();
	if (m_pMountModel)
		m_pMountModel->Transform();
	m_dwModelUpdateFrame = ELTimer_GetFrameMSec();

	ClampPreviewModelDrift();

	// Re-fit until AABB stabilizes — granny often reports empty/tiny boxes for ~10–20 frames
	// after Create (bosses immense, NPCs black, mobs as a speck).
	if (m_pModel)
	{
		if (m_bNeedsPreviewFit)
		{
			const float fPrev = m_fLastFitExtent;
			FitPreviewCamera();
			++m_bPreviewFitFrames;
			const float fNow = m_fLastFitExtent;
			const bool bGrew = (fPrev > 1.0f && fNow > fPrev * 1.25f);
			if (m_bPreviewFitFrames >= 24 && !bGrew)
				m_bNeedsPreviewFit = false;
			else if (bGrew)
				m_bPreviewFitFrames = (std::min)(static_cast<BYTE>(m_bPreviewFitFrames), static_cast<BYTE>(12));
		}
		else if (m_bPreviewFitFrames < 40)
		{
			// One late catch-up if the mesh AABB lands after we stopped fitting.
			CActorInstance* pAI = m_pModel->GetGraphicThingInstancePtr();
			if (pAI)
			{
				Vector3 vtMin(0.0f, 0.0f, 0.0f), vtMax(0.0f, 0.0f, 0.0f);
				pAI->GetBoundBox(&vtMin, &vtMax);
				const float fBox = (std::max)(fabsf(vtMax.z - vtMin.z),
					(std::max)(fabsf(vtMax.x - vtMin.x), fabsf(vtMax.y - vtMin.y)));
				const float fH = pAI->GetHeight();
				const float fNow = (std::max)(fBox, fH);
				if (fNow > 40.0f && m_fLastFitExtent > 1.0f && fNow > m_fLastFitExtent * 1.35f)
				{
					m_bNeedsPreviewFit = true;
					FitPreviewCamera();
				}
			}
			++m_bPreviewFitFrames;
		}
	}

	// FX Update is owned by INSTANCEBASE_Transform (ENABLE_FIX_EFFECT_MOVEMENT) +
	// DeformModel's single post-deform pass. Do NOT UpdateAttaching here — Fit already
	// Transform'd and a second Update() per tick used to multi-emit boss auras.

	// 5. Retry mount camera
	if (m_bNeedsMountCamera && m_pModel->IsMountingHorse())
	{
		CActorInstance* pHorse = m_pModel->GetHorseActorPtr();
		if (pHorse && pHorse->GetHeight() > 80.0f)
		{
			pHorse->SetSkipLod(true);
			ComputeMountCamera(pHorse, m_v3Eye, m_v3Target);
			m_bNeedsMountCamera = false;
		}
	}
}

void CRenderTarget::DeformModel()
{
	if (!IsReady() || !m_bProcessThisFrame)
		return;
#ifdef ENABLE_ITEM_STICKER_SYSTEM
	if (m_bStickerWeaponCameraMode && m_pStickerWeaponThing)
	{
		m_pStickerWeaponThing->Deform();
		return;
	}
#endif
	if (!m_pModel)
		return;
	// Re-assert every deform: world culling / SetRace can clear SkipLod or Hide.
	PreparePreviewModel(m_pModel.get());
	m_pModel->Deform();
#ifdef ENABLE_MESH_DEFORM_CS
	// ChrMgr may leave defer-CS on; RT models are not in that flush list.
	m_pModel->GetGraphicThingInstanceRef().FlushDeferredMeshDeformCS();
	if (CActorInstance* pHorse = m_pModel->GetHorseActorPtr())
		pHorse->FlushDeferredMeshDeformCS();
#endif
	if (m_pMountModel)
	{
		PreparePreviewModel(m_pMountModel.get());
		m_pMountModel->Deform();
#ifdef ENABLE_MESH_DEFORM_CS
		m_pMountModel->GetGraphicThingInstanceRef().FlushDeferredMeshDeformCS();
#endif
	}
}

void CRenderTarget::RenderModel()
{
	if (!m_visible || !m_bProcessThisFrame)
		return;

	auto& python_graphic = CPythonGraphic::Instance();
	auto& camera_manager = CCameraManager::instance();
	auto& state_manager = CStateManager::Instance();

	const auto width = static_cast<float>(GetWidth());
	const auto height = static_cast<float>(GetHeight());
	if (width < 1.0f || height < 1.0f)
		return;

	m_renderTargetTexture->SetRenderTarget();
	CGraphicBase::PushHoldOffscreenRenderTarget();
	CGraphicRenderTargetTexture::Clear(m_clearColor[0], m_clearColor[1], m_clearColor[2], m_clearColor[3]);
	if (!m_bTransparentBg && m_background)
		PaintBackgroundOntoBoundTarget();

	// Sticker placement renders the weapon thing alone. ResetModel clears m_pModel
	// before SetCameraMode, so this must not skip that pass.
#ifdef ENABLE_ITEM_STICKER_SYSTEM
	const bool bStickerWeaponOnly = m_bStickerWeaponCameraMode && m_pStickerWeaponThing;
#else
	const bool bStickerWeaponOnly = false;
#endif
	if (!m_pModel && !bStickerWeaponOnly)
	{
		CGraphicBase::PopHoldOffscreenRenderTarget();
		m_renderTargetTexture->ResetRenderTarget();
		CGraphicBase::RestoreMainRenderTarget();
		return;
	}

	python_graphic.ClearDepthBuffer();

	const auto fov = python_graphic.GetFOV();
	const auto aspect = python_graphic.GetAspect();
	const auto near_y = python_graphic.GetNear();
	const auto far_y = python_graphic.GetFar();

	// Isolated preview: avoid map fog/shadow/specular path that corrupts RT colors.
	state_manager.SetFogEnabled(false);
	state_manager.SetLightingEnabled(true);
	state_manager.SavePipelineState(PSTATE_DEPTHENABLE, TRUE);
	state_manager.SavePipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
	state_manager.SavePipelineState(PSTATE_BLENDENABLE, FALSE);
	// DX11 + DX9: isolate preview from world fog/shadow/CSM state.
	GrannyState::Instance().PrepareForStandaloneCharacterRender();
	python_graphic.SetOmniLight();

	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.SetInterfacePass(false);
		SHADERMANAGER.UnbindPixelShaderResources();
		// Do NOT zero specular — select/wiki RT must show armor/weapon sphere map.
		if (Frustum::Instance().characterSpecularLightPower < 0.5f)
			Frustum::Instance().characterSpecularLightPower = 1.0f;
		SHADERMANAGER.SetFogEnabled(false);
		SHADERMANAGER.SetShadowOpacity(0.0f);
		SHADERMANAGER.SetClassicCookieShadow(false);
		SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 0.0f, 0.0f);
		SHADERMANAGER.SetTwoTextureBlend(false);
		SHADERMANAGER.SetAlphaTest(false, 0.0f);
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
		SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_FRONT);
		SHADERMANAGER.SetMeshTextureAlphaEnabled(false);
		SHADERMANAGER.SetParticleColor(0xffffffff);
		SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
		SHADERMANAGER.SetLightingEnabled(true);
		SHADERMANAGER.CommitRenderState();
		SHADERMANAGER.CommitChanges();
	}

	python_graphic.SetViewport(0.0f, 0.0f, width, height);
	python_graphic.PushState();

	camera_manager.SetCurrentCamera(CCameraManager::DEFAULT_ORTHO_CAMERA);
	{
		// Local camera avoids shared DEFAULT_ORTHO pitch/lock state breaking orbit drag.
		CCamera kPreviewCam;
		kPreviewCam.SetViewParams(m_v3Eye, m_v3Target, m_v3Up);
		if (m_v3AngularVelocity.z != 0.0f || m_v3AngularVelocity.x != 0.0f)
			kPreviewCam.RotateEyeAroundTarget(m_v3AngularVelocity.z, m_v3AngularVelocity.x);
		camera_manager.GetCurrentCamera()->Unlock();
		camera_manager.GetCurrentCamera()->SetViewParams(kPreviewCam.GetEye(), kPreviewCam.GetTarget(), kPreviewCam.GetUp());
	}

	python_graphic.UpdateViewMatrix();
#ifdef ENABLE_ITEM_STICKER_SYSTEM
	if (bStickerWeaponOnly)
		python_graphic.SetPerspective(10.0f, width / height, 10.0f, 50000.0f);
	else
#endif
		python_graphic.SetPerspective(10.0f, width / height, 100.0f, 50000.0f);

	if (m_bShowModel)
	{
#ifdef ENABLE_ITEM_STICKER_SYSTEM
		if (m_bStickerWeaponCameraMode && m_pStickerWeaponThing)
		{
			m_pStickerWeaponThing->Render();
			RenderStickerPreview();
			UpdateStickerWeaponScreenRectCache();
		}
		else
#endif
		{
			if (m_pMountModel)
				m_pMountModel->Render();
			if (m_pModel)
			{
				// Re-assert preview flags — ChangeArmor/SetRace can clear SkipLod mid-session.
				PreparePreviewModel(m_pModel.get());
				m_pModel->Render();
				// Effects/skills need alpha blend + particle path (skill color lives in particle CB).
				state_manager.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
				state_manager.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
				state_manager.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
				state_manager.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
				state_manager.SetLightingEnabled(false);
#ifdef ENABLE_GRAPHIC_ON_OFF
				m_pModel->GetGraphicThingInstancePtr()->ShowAllAttachingEffectEx();
#else
				m_pModel->GetGraphicThingInstancePtr()->ShowAllAttachingEffect();
#endif
				if (SHADERMANAGER.IsInitialized())
				{
					SHADERMANAGER.SetMeshTextureAlphaEnabled(true);
					SHADERMANAGER.BeginParticle();
					SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
					SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
					SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
					SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
					SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
					SHADERMANAGER.SetLightingEnabled(false);
					SHADERMANAGER.CommitRenderState();
					SHADERMANAGER.CommitChanges();
				}
				const bool bOldBatch = CEffectInstance::ms_bBatchRenderState;
				CEffectInstance::ms_bBatchRenderState = false;
				m_pModel->GetGraphicThingInstancePtr()->RenderAllAttachingEffectWiki();
				CEffectInstance::ms_bBatchRenderState = bOldBatch;
				if (SHADERMANAGER.IsInitialized())
					SHADERMANAGER.FlushParticleBatches();
				// World path draws traces via CharacterManager; RT must draw them here.
				// Blend/depth already match particle/trace (alpha on, Z write off).
				m_pModel->RenderTrace();
#ifdef ENABLE_ITEM_STICKER_SYSTEM
				if (m_stickerPreview.bActive)
					RenderStickerPreview();
#endif
			}
		}
	}

	camera_manager.ResetToPreviousCamera();
	python_graphic.RestoreViewport();
	python_graphic.PopState();
	python_graphic.SetPerspective(fov, aspect, near_y, far_y);

	CGraphicBase::PopHoldOffscreenRenderTarget();
	m_renderTargetTexture->ResetRenderTarget();
	CGraphicBase::RestoreMainRenderTarget();

	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.SetInterfacePass(false);
		SHADERMANAGER.UnbindPixelShaderResources();
		SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 0.0f, 0.0f);
		SHADERMANAGER.SetTwoTextureBlend(false);
		SHADERMANAGER.SetShaderResource(1, NULL);
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
		// Hand off to world/UI: do NOT leave particle ADD / CULL_FRONT / depth-write from RT effects.
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
		SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
		{
			UINT bbW = 0, bbH = 0;
			CGraphicBase::GetBackBufferSize(&bbW, &bbH);
			if (bbW < 64)
				bbW = 1024;
			if (bbH < 64)
				bbH = 768;
			SHADERMANAGER.SetViewportSize((float)bbW, (float)bbH);
		}
		SHADERMANAGER.SanitizeGpuStateForUI();
		python_graphic.UpdateViewMatrix();
		python_graphic.UpdateProjMatrix();
		SHADERMANAGER.CommitRenderState();
		SHADERMANAGER.CommitChanges();
	}

	GrannyState::Instance().ClearStandaloneCharacterRender();
	state_manager.RestorePipelineState(PSTATE_BLENDENABLE);
	state_manager.RestorePipelineState(PSTATE_DEPTHWRITEMASK);
	state_manager.RestorePipelineState(PSTATE_DEPTHENABLE);
}

void CRenderTarget::SetModelV3Eye(float x, float y, float z)
{
	m_v3Eye.x = x;
	m_v3Eye.y = y;
	m_v3Eye.z = z;
}

void CRenderTarget::SetModelV3Target(float x, float y, float z)
{
	m_v3Target.x = x;
	m_v3Target.y = y;
	m_v3Target.z = z;
}

void CRenderTarget::RotateEyeAroundTarget(float fPitchDegree, float fRollDegree)
{
	m_v3AngularVelocity.x = fRollDegree;
	m_v3AngularVelocity.z = fPitchDegree;
}

void CRenderTarget::Zoom(float fRatio)
{
	if (fRatio == 1.0f)
		return;
	Vector3 v3Temp = m_v3Eye - m_v3Target;
	v3Temp *= fRatio;
	m_v3Eye = v3Temp + m_v3Target;
}

#ifdef __SKILL_COSTUME__
// Helper: Returneaza arma default pentru skill (bazat pe Elendos)
static DWORD GetDefaultWeaponBySkillID(UINT uSkillID)
{
	// Warrior skills -> one-hand sword
	if (uSkillID >= 1 && uSkillID <= 6)
		return 19;  // basic sword
	// Assassin skills -> dagger
	if (uSkillID >= 31 && uSkillID <= 36)
		return 1009;
	// Sura skills -> sword
	if (uSkillID >= 61 && uSkillID <= 66)
		return 19;
	// Shaman skills -> fan
	if (uSkillID >= 91 && uSkillID <= 96)
		return 7009;
	// Second skill group
	if (uSkillID >= 16 && uSkillID <= 21)
		return 19;
	if (uSkillID >= 46 && uSkillID <= 51)
		return 2009;
	if (uSkillID >= 76 && uSkillID <= 81)
		return 19;
	if (uSkillID >= 106 && uSkillID <= 111)
		return 7009;
	return 19;
}

// Helper: Returneaza armura default pentru rasa
static DWORD GetDefaultArmorByRace(DWORD dwRace)
{
	switch (dwRace)
	{
	case 0: case 4: // Warrior M/W
		return 11209;
	case 1: case 5: // Assassin M/W
		return 11409;
	case 2: case 6: // Sura M/W
		return 11609;
	case 3: case 7: // Shaman M/W
		return 11809;
	default:
		return 11209;
	}
}

void CRenderTarget::SetSkillPreview(DWORD dwItemVnum)
{
	if (!m_visible)
		return;

	CItemData* pItemData;
	if (!CItemManager::Instance().GetItemDataPointer(dwItemVnum, &pItemData))
		return;

	UINT uSkill = pItemData->GetValue(3);
	BYTE bSkillSet = static_cast<BYTE>(pItemData->GetValue(4));

	DWORD dwRace = m_pModel ? m_pModel->GetRace() : 0;

	CInstanceBase::SCreateData kCreateData{};
	kCreateData.m_bType = CActorInstance::TYPE_PC;
	kCreateData.m_dwRace = dwRace;

	auto model = std::make_unique<CInstanceBase>();
	if (!model->Create(kCreateData))
	{
		ResetModel();
		return;
	}

	m_pModel = std::move(model);
	m_pModel->NEW_SetPixelPosition(TPixelPosition(0, 0, 0));
	m_pModel->GetGraphicThingInstancePtr()->ClearAttachingEffect();
	m_modelRotation = 0.0f;
	m_dLastRotationTime = 0.0;
	PreparePreviewModel(m_pModel.get());
	{
		CActorInstance* pkActor = m_pModel->GetGraphicThingInstancePtr();
		if (pkActor)
			pkActor->SetSkillPreviewMode(true);
	}
	m_pModel->SetRotation(0.0f);

	DWORD dwWeapon = GetDefaultWeaponBySkillID(uSkill);
	DWORD dwArmor = GetDefaultArmorByRace(dwRace);
	m_pModel->ChangeArmor(dwArmor);
	m_pModel->ChangeWeapon(dwWeapon);

	m_pModel->Refresh(CRaceMotionData::NAME_WAIT, true);
	m_pModel->SetLoopMotion(CRaceMotionData::NAME_WAIT);

	float fTargetHeight = 110.0f;
	m_v3Eye.x = 0.0f;
	m_v3Eye.y = -2200.0f;
	m_v3Eye.z = 450.0f;
	m_v3Target.x = 0.0f;
	m_v3Target.y = 0.0f;
	m_v3Target.z = 120.0f;

	auto& camera_manager = CCameraManager::instance();
	camera_manager.SetCurrentCamera(CCameraManager::DEFAULT_ORTHO_CAMERA);
	camera_manager.GetCurrentCamera()->SetTargetHeight(fTargetHeight);
	camera_manager.ResetToPreviousCamera();

	m_pModel->SetSkillPreview(uSkill, bSkillSet, 0);
}

void CRenderTarget::SetSkillPreviewByMotion(UINT uSkillMotionIndex, BYTE bSkillSet)
{
	if (!m_visible || !m_pModel)
		return;

	m_pModel->SetSkillPreview(uSkillMotionIndex, bSkillSet, 0);
}
#endif

#if defined(ENABLE_SKILL_COLOR_SYSTEM) || defined(ENABLE_EFFECT_COLOR_SYSTEM) || defined(ENABLE_WEAPON_TRACE_COLOR_SYSTEM)
#include "../UserInterface/GameType.h"
#include "../UserInterface/PythonCharacterManager.h"
#include "../UserInterface/PythonPlayer.h"
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
#include "../GameLib/RaceMotionData.h"
#endif

#ifdef ENABLE_SKILL_COLOR_SYSTEM
void CRenderTarget::ClearPreviewSkillBuff()
{
	if (!m_pModel || m_uPreviewBuffAffect >= CInstanceBase::AFFECT_NUM)
	{
		m_uPreviewBuffAffect = CInstanceBase::AFFECT_NUM;
		return;
	}

	m_pModel->SCRIPT_SetAffect(m_uPreviewBuffAffect, false);
	m_uPreviewBuffAffect = CInstanceBase::AFFECT_NUM;
}

void CRenderTarget::ApplyPreviewSkillBuff(UINT uSkillIndex)
{
	if (!m_pModel)
		return;

	UINT uAffect = CInstanceBase::AFFECT_NUM;
	if (!CPythonPlayer::Instance().SkillIndexToAffectIndex(uSkillIndex, &uAffect))
	{
		ClearPreviewSkillBuff();
		return;
	}

	if (m_uPreviewBuffAffect != uAffect)
		ClearPreviewSkillBuff();

	m_uPreviewBuffAffect = uAffect;
	m_pModel->SCRIPT_SetAffect(uAffect, false);
	m_pModel->SCRIPT_SetAffect(uAffect, true);
}

void CRenderTarget::ApplyPreviewSkillColors(BYTE bSkillSlot, UINT uSkillIndex, DWORD dwCol1, DWORD dwCol2, DWORD dwCol3, DWORD dwCol4, DWORD dwCol5, bool bReplayMotion)
{
	if (!m_visible || !m_pModel)
		return;

	DWORD dwData[ESkillColorLength::MAX_COLOR_SLOTS][ESkillColorLength::MAX_EFFECT_COUNT];
	memset(dwData, 0, sizeof(dwData));

	CInstanceBase* pMain = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (pMain)
	{
		for (BYTE slot = 0; slot < ESkillColorLength::MAX_COLOR_SLOTS; ++slot)
		{
			DWORD* pCols = pMain->GetSkillColor(slot);
			if (pCols)
				memcpy(dwData[slot], pCols, sizeof(DWORD) * ESkillColorLength::MAX_EFFECT_COUNT);
		}
	}

	if (bSkillSlot < ESkillColorLength::MAX_COLOR_SLOTS)
	{
		dwData[bSkillSlot][0] = dwCol1;
		dwData[bSkillSlot][1] = dwCol2;
		dwData[bSkillSlot][2] = dwCol3;
		dwData[bSkillSlot][3] = dwCol4;
		dwData[bSkillSlot][4] = dwCol5;
	}

	m_pModel->ChangeSkillColor(reinterpret_cast<const DWORD*>(dwData));

	UINT uBuffAffect = CInstanceBase::AFFECT_NUM;
	if (CPythonPlayer::Instance().SkillIndexToAffectIndex(uSkillIndex, &uBuffAffect))
		ApplyPreviewSkillBuff(uSkillIndex);
	else
		ClearPreviewSkillBuff();

#ifdef __SKILL_COSTUME__
	// Always replay so attached FX (sword aura, etc.) are recreated with the new tint.
	(void)bReplayMotion;
	m_pModel->SetSkillPreview(uSkillIndex, 0, bSkillSlot);
#endif
}
#endif

#ifdef ENABLE_EFFECT_COLOR_SYSTEM
void CRenderTarget::ApplyPreviewEffectColors(BYTE bSlot, DWORD dwCol1, DWORD dwCol2, DWORD dwCol3, DWORD dwCol4, DWORD dwCol5)
{
	if (!m_visible || !m_pModel)
		return;

	DWORD dwData[EEffectColorLength::MAX_EFFECT_COLOR_SLOTS][EEffectColorLength::MAX_EFFECT_COLOR_LAYERS];
	memset(dwData, 0, sizeof(dwData));

	CInstanceBase* pMain = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (pMain)
	{
		for (BYTE slot = 0; slot < EEffectColorLength::MAX_EFFECT_COLOR_SLOTS; ++slot)
		{
			DWORD* pCols = pMain->GetEffectColor(slot);
			if (pCols)
				memcpy(dwData[slot], pCols, sizeof(DWORD) * EEffectColorLength::MAX_EFFECT_COLOR_LAYERS);
		}
	}

	if (bSlot < EEffectColorLength::MAX_EFFECT_COLOR_SLOTS)
	{
		dwData[bSlot][0] = dwCol1;
		dwData[bSlot][1] = dwCol2;
		dwData[bSlot][2] = dwCol3;
		dwData[bSlot][3] = dwCol4;
		dwData[bSlot][4] = dwCol5;
	}

	m_pModel->ChangeEffectColor(reinterpret_cast<const DWORD*>(dwData));
}
#endif

#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
void CRenderTarget::ApplyPreviewWeaponTraceColor(DWORD dwColor, bool bReplayAttack)
{
	if (!m_visible || !m_pModel)
		return;

	// Combo root-motion drifts the preview off-camera after repeated opens/replays.
	m_pModel->NEW_SetPixelPosition(TPixelPosition(0.0f, 0.0f, 1.0f));
	m_pModel->SetRotation(0.0f);
	m_pModel->ChangeWeaponTraceColor(dwColor);

	if (!bReplayAttack)
		return;

	// Reset to WAIT first so the motion queue cannot grow unbounded.
	m_pModel->Refresh(CRaceMotionData::NAME_WAIT, true);
	m_pModel->SetLoopMotion(CRaceMotionData::NAME_WAIT);
	m_pModel->PushOnceMotion(CRaceMotionData::NAME_COMBO_ATTACK_1);
	m_pModel->PushOnceMotion(CRaceMotionData::NAME_COMBO_ATTACK_2);
	m_pModel->PushOnceMotion(CRaceMotionData::NAME_COMBO_ATTACK_3);
}
#endif

#ifdef ENABLE_ITEM_STICKER_SYSTEM
bool CRenderTarget::PickStickerSurface(int localX, int localY, int* pHit, int* pMeshIndex, int* pTriangleIndex, int* pPartIndex,
	int* pBaryU, int* pBaryV, int* pUvU, int* pUvV,
	float* pPosX, float* pPosY, float* pPosZ, float* pNormalX, float* pNormalY, float* pNormalZ, float* pDistance,
	int* pFlipNormal)
{
	if (!pHit || !pMeshIndex || !pTriangleIndex || !pPartIndex || !pBaryU || !pBaryV || !pUvU || !pUvV ||
		!pPosX || !pPosY || !pPosZ || !pNormalX || !pNormalY || !pNormalZ || !pDistance)
		return false;

	*pHit = 0;
	if (pFlipNormal)
		*pFlipNormal = 0;

	CGrannyModelInstance* pModelInstance = nullptr;
	int partIndex = 0;

	if (m_bStickerWeaponCameraMode && m_pStickerWeaponThing)
	{
		if (m_dwModelUpdateFrame != ELTimer_GetFrameMSec())
		{
			m_pStickerWeaponThing->Update();
			m_pStickerWeaponThing->Transform();
			m_dwModelUpdateFrame = ELTimer_GetFrameMSec();
		}
		m_pStickerWeaponThing->Deform();

		if (m_pStickerWeaponThing->GetLODControllerCount() == 0)
			return false;

		CGrannyLODController* pLOD = m_pStickerWeaponThing->GetLODControllerPointer(0);
		if (!pLOD || !pLOD->isModelInstance())
			return false;

		pModelInstance = pLOD->GetModelInstance();
		partIndex = 0;
	}
	else if (m_pModel)
	{
		if (m_dwModelUpdateFrame != ELTimer_GetFrameMSec())
		{
			m_pModel->Update();
			m_pModel->Transform();
			m_dwModelUpdateFrame = ELTimer_GetFrameMSec();
		}
		m_pModel->Deform();

		CActorInstance* pActor = m_pModel->GetGraphicThingInstancePtr();
		if (!pActor)
			return false;

		const DWORD dwPart = (m_stickerPreview.bTargetType == STICKER_TARGET_COSTUME_HAIR)
			? CRaceData::PART_HAIR
			: CRaceData::PART_MAIN;

		if (dwPart >= pActor->GetLODControllerCount())
			return false;

		CGrannyLODController* pLOD = pActor->GetLODControllerPointer(dwPart);
		if (!pLOD || !pLOD->isModelInstance())
			return false;

		pModelInstance = pLOD->GetModelInstance();
		partIndex = static_cast<int>(dwPart);
	}
	else
	{
		return false;
	}

	if (!pModelInstance)
		return false;

	CCamera kPreviewCam;
	kPreviewCam.SetViewParams(m_v3Eye, m_v3Target, m_v3Up);
	if (m_v3AngularVelocity.z != 0.0f || m_v3AngularVelocity.x != 0.0f)
		kPreviewCam.RotateEyeAroundTarget(m_v3AngularVelocity.z, m_v3AngularVelocity.x);

	Matrix matView;
	Matrix matProj;
	StickerMeshUtil::BuildViewMatrix(kPreviewCam.GetEye(), kPreviewCam.GetTarget(), kPreviewCam.GetUp(), matView);
	StickerMeshUtil::BuildPreviewProjMatrix(static_cast<float>(GetWidth()), static_cast<float>(GetHeight()), matProj);

	Vector3 vOrig;
	Vector3 vDir;
	const int width = GetWidth() > 0 ? GetWidth() : 1;
	const int height = GetHeight() > 0 ? GetHeight() : 1;
	StickerMeshUtil::BuildPickRay(localX, localY, width, height, matView, matProj, vOrig, vDir);

	StickerMeshUtil::SPickResult pick;
	if (!StickerMeshUtil::PickModelInstance(pModelInstance, vOrig, vDir, &pick))
	{
		Vector3 vDirNeg = -vDir;
		if (!StickerMeshUtil::PickModelInstance(pModelInstance, vOrig, vDirNeg, &pick))
			return false;
	}

	// Lock sticker to the clicked side: if mesh winding faces away from the pick camera,
	// store FLIP_N so bias/render keep that same face forever (no camera follow, no flicker).
	{
		const Vector3 vToCam = vOrig - pick.vPos;
		if (Vec3Dot(&pick.vNormal, &vToCam) < 0.0f)
		{
			pick.vNormal = -pick.vNormal;
			if (pFlipNormal)
				*pFlipNormal = 1;
		}
	}

	*pHit = 1;
	*pMeshIndex = pick.iMeshIndex;
	*pTriangleIndex = pick.iTriangleIndex;
	*pPartIndex = partIndex;
	*pBaryU = static_cast<int>(pick.fBaryU * static_cast<float>(STICKER_WORD_MAX));
	*pBaryV = static_cast<int>(pick.fBaryV * static_cast<float>(STICKER_WORD_MAX));
	*pUvU = *pBaryU;
	*pUvV = *pBaryV;
	*pPosX = pick.vPos.x;
	*pPosY = pick.vPos.y;
	*pPosZ = pick.vPos.z;
	*pNormalX = pick.vNormal.x;
	*pNormalY = pick.vNormal.y;
	*pNormalZ = pick.vNormal.z;
	*pDistance = pick.fDistance;
	return true;
}

bool CRenderTarget::GetStickerPlanePlacement(int localX, int localY, int* pOk, int* pU, int* pV, int* pSurfaceId)
{
	if (!pOk || !pU || !pV || !pSurfaceId)
		return false;

	*pOk = 0;

	int hit = 0;
	int meshIndex = 0;
	int triangleIndex = 0;
	int partIndex = 0;
	int baryU = 0;
	int baryV = 0;
	int uvU = 0;
	int uvV = 0;
	float px = 0.0f;
	float py = 0.0f;
	float pz = 0.0f;
	float nx = 0.0f;
	float ny = 0.0f;
	float nz = 0.0f;
	float dist = 0.0f;

	if (PickStickerSurface(localX, localY, &hit, &meshIndex, &triangleIndex, &partIndex,
		&baryU, &baryV, &uvU, &uvV, &px, &py, &pz, &nx, &ny, &nz, &dist) && hit)
	{
		*pOk = 1;
		*pU = baryU;
		*pV = baryV;
		if (m_bStickerWeaponCameraMode)
		{
			*pSurfaceId = StickerMeshUtil::STICKER_WEAPON_MESH_SURFACE_FLAG
				| (static_cast<DWORD>(meshIndex) << 24)
				| static_cast<DWORD>(triangleIndex + 1);
		}
		else
		{
			*pSurfaceId = (static_cast<DWORD>(meshIndex & 0x7F) << 24)
				| static_cast<DWORD>(triangleIndex + 1);
		}
		return true;
	}

	const int width = GetWidth() > 0 ? GetWidth() : 1;
	const int height = GetHeight() > 0 ? GetHeight() : 1;
	*pOk = 1;
	*pU = (int)((float) localX / (float) width * (float) STICKER_WORD_MAX);
	*pV = (int)((float) localY / (float) height * (float) STICKER_WORD_MAX);
	*pSurfaceId = STICKER_PLANE_SURFACE_BASE + 1;
	return true;
}

void CRenderTarget::SetStickerPreview(DWORD dwVnum, WORD wU, WORD wV, WORD wScale, WORD wRotation, DWORD dwSurfaceId, DWORD dwFlags, BYTE bTargetType)
{
	m_stickerPreview.bActive = dwVnum != 0;
	m_stickerPreview.dwVnum = dwVnum;
	m_stickerPreview.wU = wU;
	m_stickerPreview.wV = wV;
	m_stickerPreview.wScale = wScale;
	m_stickerPreview.wRotation = wRotation;
	m_stickerPreview.dwSurfaceId = dwSurfaceId;
	m_stickerPreview.dwFlags = dwFlags;
	m_stickerPreview.bTargetType = bTargetType;
	m_bStickerWeaponRectValid = false;
}

void CRenderTarget::SetStickerSurfaceBias(float fBias)
{
	if (fBias < 0.0f)
		fBias = 0.0f;
	if (fBias > 5.0f)
		fBias = 5.0f;
	m_fStickerSurfaceBias = fBias;
}

void CRenderTarget::ClearStickerPreview()
{
	m_stickerPreview.Clear();
	m_bStickerWeaponRectValid = false;
}

void CRenderTarget::ClearStickerWeaponThing()
{
	if (m_pStickerWeaponThing)
	{
		CGraphicThingInstance::Delete(m_pStickerWeaponThing);
		m_pStickerWeaponThing = nullptr;
	}
	m_dwStickerWeaponVnum = 0;
	m_bStickerWeaponNeedsFit = false;
}

bool CRenderTarget::EnsureStickerWeaponThing(DWORD dwWeaponVnum)
{
	if (dwWeaponVnum == 0)
		return false;

	if (m_pStickerWeaponThing && m_dwStickerWeaponVnum == dwWeaponVnum)
		return true;

	CItemData* pItemData = nullptr;
	if (!CItemManager::Instance().GetItemDataPointer(dwWeaponVnum, &pItemData) || !pItemData)
		return false;

	CGraphicThing* pThing = pItemData->GetModelThing();
	if (!pThing)
		return false;

	ClearStickerWeaponThing();

	m_pStickerWeaponThing = CGraphicThingInstance::New();
	m_pStickerWeaponThing->ReserveModelThing(1);
	m_pStickerWeaponThing->ReserveModelInstance(1);
	m_pStickerWeaponThing->RegisterModelThing(0, pThing);
	m_pStickerWeaponThing->SetModelInstance(0, 0, 0);
	m_pStickerWeaponThing->SetPosition(0.0f, 0.0f, 0.0f);
	m_pStickerWeaponThing->SetSkipLod(true);
	m_pStickerWeaponThing->Show();
	m_dwStickerWeaponVnum = dwWeaponVnum;
	m_bStickerWeaponNeedsFit = true;

	if (!m_bStickerCameraSaved)
	{
		m_v3SavedEye = m_v3Eye;
		m_v3SavedTarget = m_v3Target;
		m_bStickerCameraSaved = true;
	}

	m_v3Target = Vector3(0.0f, 0.0f, 50.0f);
	m_v3Eye = Vector3(0.0f, -400.0f, 50.0f);
	return true;
}

bool CRenderTarget::FitStickerWeaponCamera()
{
	if (!m_pStickerWeaponThing)
		return false;

	Vector3 vtMin(100000.0f, 100000.0f, 100000.0f);
	Vector3 vtMax(-100000.0f, -100000.0f, -100000.0f);
	m_pStickerWeaponThing->GetBoundBox(&vtMin, &vtMax);

	const float fBoxW = vtMax.x - vtMin.x;
	const float fBoxD = vtMax.y - vtMin.y;
	const float fBoxH = vtMax.z - vtMin.z;
	if (fBoxW < 0.0f || fBoxD < 0.0f || fBoxH < 0.0f)
		return false;
	if (fBoxW <= 1.0f && fBoxD <= 1.0f && fBoxH <= 1.0f)
		return false;
	if (fBoxW > 20000.0f || fBoxD > 20000.0f || fBoxH > 20000.0f)
		return false;

	const Vector3 center(
		(vtMin.x + vtMax.x) * 0.5f,
		(vtMin.y + vtMax.y) * 0.5f,
		(vtMin.z + vtMax.z) * 0.5f);

	float fExtent = fBoxW;
	if (fBoxD > fExtent)
		fExtent = fBoxD;
	if (fBoxH > fExtent)
		fExtent = fBoxH;

	constexpr float kHalfTanV = 0.08748866f; // tan(5 deg), matches the 10 deg preview FOV
	float fDist = (fExtent * 0.5f) / kHalfTanV * 1.45f;
	if (fDist < 180.0f)
		fDist = 180.0f;

	m_v3Target = center;
	m_v3Eye = Vector3(center.x, center.y - fDist, center.z);
	return true;
}

void CRenderTarget::SetCameraMode(int iMode, DWORD dwWeaponVnum)
{
	if (iMode != 0)
	{
		if (dwWeaponVnum == 0 && m_pModel)
			dwWeaponVnum = m_pModel->GetPart(CRaceData::PART_WEAPON);

		if (!EnsureStickerWeaponThing(dwWeaponVnum))
		{
			m_bStickerWeaponCameraMode = false;
			return;
		}

		m_bStickerWeaponCameraMode = true;
		return;
	}

	m_bStickerWeaponCameraMode = false;
	ClearStickerWeaponThing();
	m_bStickerWeaponRectValid = false;

	if (m_bStickerCameraSaved)
	{
		m_v3Eye = m_v3SavedEye;
		m_v3Target = m_v3SavedTarget;
		m_bStickerCameraSaved = false;
	}
}

bool CRenderTarget::ComputeStickerWeaponAnchor(Vector3* pAnchor, Vector3* pTangent, Vector3* pBitangent, float* pHalfSize) const
{
	if (!pAnchor || !pTangent || !pBitangent || !pHalfSize)
		return false;

	CGrannyModelInstance* pModelInstance = nullptr;
	CGraphicThingInstance* pThing = nullptr;
	DWORD dwBoundPart = 0;

	if (m_bStickerWeaponCameraMode && m_pStickerWeaponThing)
	{
		pThing = const_cast<CGraphicThingInstance*>(m_pStickerWeaponThing);
		if (m_dwModelUpdateFrame != ELTimer_GetFrameMSec())
		{
			pThing->Update();
			pThing->Transform();
			m_dwModelUpdateFrame = ELTimer_GetFrameMSec();
		}
		pThing->Deform();

		if (pThing->GetLODControllerCount() == 0)
			return false;

		CGrannyLODController* pLOD = pThing->GetLODControllerPointer(0);
		if (!pLOD || !pLOD->isModelInstance())
			return false;

		pModelInstance = pLOD->GetModelInstance();
		dwBoundPart = 0;
	}
	else if (m_pModel)
	{
		if (m_dwModelUpdateFrame != ELTimer_GetFrameMSec())
		{
			m_pModel->Update();
			m_pModel->Transform();
			m_dwModelUpdateFrame = ELTimer_GetFrameMSec();
		}
		m_pModel->Deform();

		CActorInstance* pActor = m_pModel->GetGraphicThingInstancePtr();
		if (!pActor)
			return false;

		dwBoundPart = (m_stickerPreview.bTargetType == STICKER_TARGET_COSTUME_HAIR)
			? CRaceData::PART_HAIR
			: CRaceData::PART_MAIN;

		if (dwBoundPart >= pActor->GetLODControllerCount())
			return false;

		CGrannyLODController* pLOD = pActor->GetLODControllerPointer(dwBoundPart);
		if (!pLOD || !pLOD->isModelInstance())
			return false;

		pModelInstance = pLOD->GetModelInstance();
		pThing = pActor;
	}
	else
	{
		return false;
	}

	if (!pModelInstance || !pThing)
		return false;

	if (StickerMeshUtil::IsMeshSurfaceId(m_stickerPreview.dwSurfaceId))
	{
		if (StickerMeshUtil::ComputeDecalFrame(pModelInstance,
			m_stickerPreview.dwSurfaceId,
			m_stickerPreview.wU,
			m_stickerPreview.wV,
			m_stickerPreview.wScale,
			pAnchor, pTangent, pBitangent, pHalfSize))
		{
			if (StickerFlipNormal(m_stickerPreview.dwFlags))
				*pBitangent = -(*pBitangent);
			return true;
		}
	}
	else
	{
		CCamera kPreviewCam;
		kPreviewCam.SetViewParams(m_v3Eye, m_v3Target, m_v3Up);
		if (m_v3AngularVelocity.z != 0.0f || m_v3AngularVelocity.x != 0.0f)
			kPreviewCam.RotateEyeAroundTarget(m_v3AngularVelocity.z, m_v3AngularVelocity.x);

		Matrix matView;
		Matrix matProj;
		StickerMeshUtil::BuildViewMatrix(kPreviewCam.GetEye(), kPreviewCam.GetTarget(), kPreviewCam.GetUp(), matView);
		StickerMeshUtil::BuildPreviewProjMatrix(static_cast<float>(GetWidth()), static_cast<float>(GetHeight()), matProj);

		const int width = GetWidth() > 0 ? GetWidth() : 1;
		const int height = GetHeight() > 0 ? GetHeight() : 1;
		const int localX = static_cast<int>((static_cast<float>(m_stickerPreview.wU) / static_cast<float>(STICKER_WORD_MAX)) * width);
		const int localY = static_cast<int>((static_cast<float>(m_stickerPreview.wV) / static_cast<float>(STICKER_WORD_MAX)) * height);

		Vector3 vOrig;
		Vector3 vDir;
		StickerMeshUtil::BuildPickRay(localX, localY, width, height, matView, matProj, vOrig, vDir);

		if (StickerMeshUtil::ComputeDecalFrameFromRay(pModelInstance, vOrig, vDir, NULL,
			pAnchor, pTangent, pBitangent, pHalfSize))
		{
			if (StickerFlipNormal(m_stickerPreview.dwFlags))
				*pBitangent = -(*pBitangent);
			return true;
		}

		Vector3 vDirNeg = -vDir;
		if (StickerMeshUtil::ComputeDecalFrameFromRay(pModelInstance, vOrig, vDirNeg, NULL,
			pAnchor, pTangent, pBitangent, pHalfSize))
		{
			if (StickerFlipNormal(m_stickerPreview.dwFlags))
				*pBitangent = -(*pBitangent);
			return true;
		}
	}

	// Plane / bbox fallback — keeps sticker visible when mesh pick misses.
	Vector3 vMin;
	Vector3 vMax;
	if (!pThing->GetBoundBox(dwBoundPart, &vMin, &vMax))
		pThing->GetBoundBox(&vMin, &vMax);

	const float uFrac = static_cast<float>(m_stickerPreview.wU) / static_cast<float>(STICKER_WORD_MAX);
	const float vFrac = static_cast<float>(m_stickerPreview.wV) / static_cast<float>(STICKER_WORD_MAX);

	Vector3 vLocal(
		vMin.x + (vMax.x - vMin.x) * uFrac,
		(vMin.y + vMax.y) * 0.5f,
		vMin.z + (vMax.z - vMin.z) * vFrac);

	const Matrix* pMeshWorld = NULL;
	if (pModelInstance->GetDeformedMeshWorldMatrix(0, &pMeshWorld) && pMeshWorld)
	{
		Vec3TransformCoord(pAnchor, &vLocal, pMeshWorld);
		Vector3 vTangentLocal(1.0f, 0.0f, 0.0f);
		Vector3 vBitangentLocal(0.0f, 0.0f, 1.0f);
		Vec3TransformNormal(pTangent, &vTangentLocal, pMeshWorld);
		Vec3TransformNormal(pBitangent, &vBitangentLocal, pMeshWorld);
	}
	else
	{
		const Matrix& matWorld = pThing->GetWorldMatrix();
		Vec3TransformCoord(pAnchor, &vLocal, &matWorld);
		Vector3 vTangentLocal(1.0f, 0.0f, 0.0f);
		Vector3 vBitangentLocal(0.0f, 0.0f, 1.0f);
		Vec3TransformNormal(pTangent, &vTangentLocal, &matWorld);
		Vec3TransformNormal(pBitangent, &vBitangentLocal, &matWorld);
	}

	Vec3Normalize(pTangent, pTangent);
	Vec3Normalize(pBitangent, pBitangent);

	const float fSpanX = vMax.x - vMin.x;
	const float fSpanY = vMax.y - vMin.y;
	const float fSpanZ = vMax.z - vMin.z;
	float fSpan = fSpanX;
	if (fSpanY < fSpan) fSpan = fSpanY;
	if (fSpanZ < fSpan) fSpan = fSpanZ;
	*pHalfSize = fSpan * 0.22f;
	if (*pHalfSize < 5.0f)
		*pHalfSize = 5.0f;
	return true;
}

void CRenderTarget::UpdateStickerWeaponScreenRectCache()
{
	m_bStickerWeaponRectValid = false;

	const CGraphicThingInstance* pThing = nullptr;
	if (m_bStickerWeaponCameraMode && m_pStickerWeaponThing)
		pThing = m_pStickerWeaponThing;
	else
		return;

	Vector3 vMin;
	Vector3 vMax;
	CGraphicThingInstance* pMutableThing = const_cast<CGraphicThingInstance*>(pThing);
	if (!pMutableThing->GetBoundBox(0, &vMin, &vMax))
		pMutableThing->GetBoundBox(&vMin, &vMax);

	const Matrix& matWorld = pMutableThing->GetWorldMatrix();
	const Vector3 corners[8] = {
		Vector3(vMin.x, vMin.y, vMin.z),
		Vector3(vMax.x, vMin.y, vMin.z),
		Vector3(vMin.x, vMax.y, vMin.z),
		Vector3(vMax.x, vMax.y, vMin.z),
		Vector3(vMin.x, vMin.y, vMax.z),
		Vector3(vMax.x, vMin.y, vMax.z),
		Vector3(vMin.x, vMax.y, vMax.z),
		Vector3(vMax.x, vMax.y, vMax.z),
	};

	auto& python_graphic = CPythonGraphic::Instance();
	float fMinX = 100000.0f;
	float fMinY = 100000.0f;
	float fMaxX = -100000.0f;
	float fMaxY = -100000.0f;
	bool bAny = false;

	for (int i = 0; i < 8; ++i)
	{
		Vector3 vWorld;
		Vec3TransformCoord(&vWorld, &corners[i], &matWorld);

		float fX = 0.0f;
		float fY = 0.0f;
		float fZ = 0.0f;
		python_graphic.ProjectPosition(vWorld.x, vWorld.y, vWorld.z, &fX, &fY, &fZ);
		if (fZ < 0.0f || fZ > 1.0f)
			continue;

		bAny = true;
		if (fX < fMinX) fMinX = fX;
		if (fY < fMinY) fMinY = fY;
		if (fX > fMaxX) fMaxX = fX;
		if (fY > fMaxY) fMaxY = fY;
	}

	if (!bAny)
		return;

	const int width = GetWidth() > 0 ? GetWidth() : 1;
	const int height = GetHeight() > 0 ? GetHeight() : 1;
	m_iStickerWeaponRectLeft = static_cast<int>(fMinX);
	m_iStickerWeaponRectTop = static_cast<int>(fMinY);
	m_iStickerWeaponRectRight = static_cast<int>(fMaxX);
	m_iStickerWeaponRectBottom = static_cast<int>(fMaxY);

	if (m_iStickerWeaponRectLeft < 0) m_iStickerWeaponRectLeft = 0;
	if (m_iStickerWeaponRectTop < 0) m_iStickerWeaponRectTop = 0;
	if (m_iStickerWeaponRectRight > width - 1) m_iStickerWeaponRectRight = width - 1;
	if (m_iStickerWeaponRectBottom > height - 1) m_iStickerWeaponRectBottom = height - 1;
	if (m_iStickerWeaponRectRight <= m_iStickerWeaponRectLeft || m_iStickerWeaponRectBottom <= m_iStickerWeaponRectTop)
		return;

	m_bStickerWeaponRectValid = true;
}

bool CRenderTarget::GetStickerWeaponScreenRect(int* pOk, int* pLeft, int* pTop, int* pRight, int* pBottom)
{
	if (!pOk || !pLeft || !pTop || !pRight || !pBottom)
		return false;

	*pOk = 0;
	if (!m_bStickerWeaponRectValid)
		return false;

	*pOk = 1;
	*pLeft = m_iStickerWeaponRectLeft;
	*pTop = m_iStickerWeaponRectTop;
	*pRight = m_iStickerWeaponRectRight;
	*pBottom = m_iStickerWeaponRectBottom;
	return true;
}

bool CRenderTarget::GetStickerPlaneScreenPosition(int u, int v, int surfaceId, bool bBothSides, int* pOk, int* pX, int* pY)
{
	(void) surfaceId;
	(void) bBothSides;

	if (!pOk || !pX || !pY)
		return false;

	*pOk = 0;
	SStickerPreviewState saved = m_stickerPreview;
	m_stickerPreview.wU = static_cast<WORD>(u);
	m_stickerPreview.wV = static_cast<WORD>(v);

	Vector3 vAnchor;
	Vector3 vTangent;
	Vector3 vBitangent;
	float fHalfSize = 0.0f;
	if (!ComputeStickerWeaponAnchor(&vAnchor, &vTangent, &vBitangent, &fHalfSize))
	{
		m_stickerPreview = saved;
		return false;
	}
	m_stickerPreview = saved;

	Vector3 vNormal;
	Vec3Cross(&vNormal, &vTangent, &vBitangent);
	Vec3Normalize(&vNormal, &vNormal);

	CCamera kPreviewCam;
	kPreviewCam.SetViewParams(m_v3Eye, m_v3Target, m_v3Up);
	if (m_v3AngularVelocity.z != 0.0f || m_v3AngularVelocity.x != 0.0f)
		kPreviewCam.RotateEyeAroundTarget(m_v3AngularVelocity.z, m_v3AngularVelocity.x);
	const Vector3 vToCam = kPreviewCam.GetEye() - vAnchor;
	if (Vec3Dot(&vNormal, &vToCam) < 0.0f)
		vNormal = -vNormal;
	vAnchor += vNormal * 1.25f;

	float fScreenX = 0.0f;
	float fScreenY = 0.0f;
	float fScreenZ = 0.0f;
	CPythonGraphic::Instance().ProjectPosition(vAnchor.x, vAnchor.y, vAnchor.z, &fScreenX, &fScreenY, &fScreenZ);
	if (fScreenZ < 0.0f || fScreenZ > 1.0f)
		return false;

	*pOk = 1;
	*pX = static_cast<int>(fScreenX);
	*pY = static_cast<int>(fScreenY);
	return true;
}

void CRenderTarget::RenderStickerPreview()
{
	if (!m_stickerPreview.bActive || m_stickerPreview.dwVnum == 0)
		return;

	const std::string path = CStickerCatalog::Instance().GetTexturePath(m_stickerPreview.dwVnum);
	if (path.empty())
		return;

	CGraphicTexture* pTexture = CStickerCatalog::Instance().GetRenderTexture(m_stickerPreview.dwVnum);
	if (!pTexture || !pTexture->GetD3DTexture())
		return;

	Vector3 vAnchor;
	Vector3 vTangent;
	Vector3 vBitangent;
	float fHalfSize = 0.0f;
	if (!ComputeStickerWeaponAnchor(&vAnchor, &vTangent, &vBitangent, &fHalfSize))
		return;

	CGrannyModelInstance* pModelInstance = nullptr;
	if (m_bStickerWeaponCameraMode && m_pStickerWeaponThing)
	{
		if (m_pStickerWeaponThing->GetLODControllerCount() > 0)
		{
			CGrannyLODController* pLOD = m_pStickerWeaponThing->GetLODControllerPointer(0);
			if (pLOD && pLOD->isModelInstance())
				pModelInstance = pLOD->GetModelInstance();
		}
	}
	else if (m_pModel)
	{
		CActorInstance* pActor = m_pModel->GetGraphicThingInstancePtr();
		if (pActor)
		{
			const DWORD dwBoundPart = (m_stickerPreview.bTargetType == STICKER_TARGET_COSTUME_HAIR)
				? CRaceData::PART_HAIR
				: CRaceData::PART_MAIN;
			if (dwBoundPart < pActor->GetLODControllerCount())
			{
				CGrannyLODController* pLOD = pActor->GetLODControllerPointer(dwBoundPart);
				if (pLOD && pLOD->isModelInstance())
					pModelInstance = pLOD->GetModelInstance();
			}
		}
	}

	const float fScaleFactor = static_cast<float>(m_stickerPreview.wScale) / static_cast<float>(STICKER_DEFAULT_SCALE);
	fHalfSize *= fScaleFactor;

	const float fRotAngle = static_cast<float>(m_stickerPreview.wRotation) / static_cast<float>(STICKER_WORD_MAX) * 6.283185307f;
	Vector3 vTangentRot = vTangent;
	Vector3 vBitangentRot = vBitangent;

	Vector3 vNormal;
	Vec3Cross(&vNormal, &vTangent, &vBitangent);
	Vec3Normalize(&vNormal, &vNormal);

	if (fRotAngle != 0.0f)
	{
		Matrix matRot;
		MatrixRotationAxis(&matRot, &vNormal, fRotAngle);
		Vec3TransformNormal(&vTangentRot, &vTangent, &matRot);
		Vec3TransformNormal(&vBitangentRot, &vBitangent, &matRot);
	}

	const float fPitchDeg = StickerDecodePitchDegrees(m_stickerPreview.dwFlags);
	if (fPitchDeg != 0.0f)
	{
		Matrix matPitch;
		MatrixRotationAxis(&matPitch, &vTangentRot, fPitchDeg * (3.14159265f / 180.0f));
		Vec3TransformNormal(&vBitangentRot, &vBitangentRot, &matPitch);
	}

	struct SStickerVertex
	{
		float x, y, z;
		DWORD color;
		float u, v;
	};

	const DWORD diffuse = D3DCOLOR_ARGB(255, 255, 255, 255);
	const float fSurfaceBias = StickerDecodeSurfaceBias(m_stickerPreview.dwFlags);
	const bool bMultiTri = StickerUseMultiTriRender(m_stickerPreview.dwFlags);
	std::vector<StickerMeshUtil::SDecalVertex> decalVerts;
	if (bMultiTri && pModelInstance && StickerMeshUtil::BuildMeshDecal(pModelInstance,
		vAnchor, vTangentRot, vBitangentRot, vNormal, fHalfSize, fSurfaceBias, decalVerts))
	{
		StickerMeshUtil::ApplyStickerTextureUV(m_stickerPreview.dwFlags, decalVerts);
	}
	else
	{
		const Vector3 vFlatAnchor = vAnchor + vNormal * fSurfaceBias;
		StickerMeshUtil::BuildFlatDecalQuad(vFlatAnchor, vTangentRot, vBitangentRot, fHalfSize, decalVerts);
		StickerMeshUtil::ApplyStickerTextureUV(m_stickerPreview.dwFlags, decalVerts);
	}

	if (decalVerts.size() < 3)
		return;

	std::vector<SStickerVertex> vertices;
	vertices.reserve(decalVerts.size());
	for (size_t i = 0; i < decalVerts.size(); ++i)
	{
		SStickerVertex v;
		v.x = decalVerts[i].pos.x;
		v.y = decalVerts[i].pos.y;
		v.z = decalVerts[i].pos.z;
		v.color = diffuse;
		v.u = decalVerts[i].u;
		v.v = decalVerts[i].v;
		vertices.push_back(v);
	}

	auto& state_manager = CStateManager::Instance();
	state_manager.SavePipelineState(PSTATE_BLENDENABLE, TRUE);
	state_manager.SavePipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	state_manager.SavePipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	state_manager.SavePipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	// Facing filter in BuildMeshDecal already keeps only the picked side.
	state_manager.SavePipelineState(PSTATE_CULLMODE, CULL_NONE);

	state_manager.SaveSamplerState(0, SAMPLER_ADDRESSU, ADDRESS_BORDER);
	state_manager.SaveSamplerState(0, SAMPLER_ADDRESSV, ADDRESS_BORDER);
	state_manager.SaveSamplerState(0, SAMPLER_BORDERCOLOR, 0);
	state_manager.SaveSamplerState(0, SAMPLER_MINFILTER, FILTER_LINEAR);
	state_manager.SaveSamplerState(0, SAMPLER_MAGFILTER, FILTER_LINEAR);

	Matrix matIdentity;
	MatrixIdentity(&matIdentity);
	state_manager.SetMatrix(MATRIX_WORLD, &matIdentity);

	state_manager.SetTexture(0, pTexture->GetD3DTexture());
	state_manager.SetTexture(1, nullptr);

	state_manager.DrawDynamic(TOPOLOGY_TRIANGLELIST,
		static_cast<UINT>(vertices.size() / 3),
		&vertices[0],
		sizeof(SStickerVertex));

	state_manager.RestoreSamplerState(0, SAMPLER_MAGFILTER);
	state_manager.RestoreSamplerState(0, SAMPLER_MINFILTER);
	state_manager.RestoreSamplerState(0, SAMPLER_BORDERCOLOR);
	state_manager.RestoreSamplerState(0, SAMPLER_ADDRESSV);
	state_manager.RestoreSamplerState(0, SAMPLER_ADDRESSU);

	state_manager.RestorePipelineState(PSTATE_CULLMODE);
	state_manager.RestorePipelineState(PSTATE_DEPTHWRITEMASK);
	state_manager.RestorePipelineState(PSTATE_DESTBLEND);
	state_manager.RestorePipelineState(PSTATE_SRCBLEND);
	state_manager.RestorePipelineState(PSTATE_BLENDENABLE);
}
#endif
