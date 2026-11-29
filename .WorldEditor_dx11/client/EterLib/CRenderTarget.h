#pragma once

#include <memory>
#include "../../share/m2_item_sticker.hpp"
#include "GrpRenderTargetTexture.h"

class CInstanceBase;
class CGraphicImageInstance;
class CGraphicThingInstance;

class CRenderTarget
{
public:
	CRenderTarget(DWORD width, DWORD height);
	~CRenderTarget();

	void SetVisibility(bool isShow);
	void SetRotation(bool bRot) { m_pmodelRotationActive = bRot; }
	bool IsReady()
	{
#ifdef ENABLE_ITEM_STICKER_SYSTEM
		if (m_visible && m_bStickerWeaponCameraMode && m_pStickerWeaponThing)
			return true;
#endif
		return (m_visible && m_pModel);
	}
	std::unique_ptr<CInstanceBase>& GetModel() { return m_pModel; }

	void RotateEyeAroundTarget(float fPitchDegree, float fRollDegree);
	void Zoom(float fRatio);

	void SelectModel(int index, bool isFromScale= false);
	// PC portrait for ESC quick-switch: race + gear + face camera (uses existing RT pipeline)
	// Returns false if Create/SelectModel failed (no m_pModel) — Python must not assume success.
	bool SelectModelPC(int race, DWORD armor = 0, DWORD weapon = 0, DWORD hair = 0, DWORD sash = 0);
	void ResetModel();
	bool HasModel() const { return m_pModel != nullptr; }

	// Frame the current preview model so it fits the RT texture (wiki 47x87, shop, etc.).
	void FitPreviewCamera();

	// Mount: calls MountHorse() on the character — character attaches to horse's saddle bone.
	// Horse is rendered automatically inside CInstanceBase::Render() via m_kHorse.
	void SetMountModel(int mountRaceVnum);
	void ClearMountModel();

	// Pet: renders a companion NPC next to the character.
	void SetPetModel(int petMobVnum);
	void ClearPetModel();

	void EnsurePreviewFlags();

	void UpdateModel();
	void DeformModel();
	void RenderModel();
	void ClampPreviewModelDrift();
	void SetRenderingRect(RECT* rect) const;

	// UI previews don't need full game FPS — skip rebuild when false (keeps last texture).
	bool ShouldProcessThisFrame() const { return m_bProcessThisFrame; }
	void SetProcessThisFrame(bool v) { m_bProcessThisFrame = v; }

	void CreateTextures() const;
	void ReleaseTextures() const;
	void RenderTexture() const;

	bool CreateBackground(const char* imgPath, DWORD width = 0, DWORD height = 0);
	void ClearBackground();
	void RenderBackground() const;
	// Paint m_background while RT is already bound (after Clear, before 3D).
	void PaintBackgroundOntoBoundTarget() const;
	void SetClearColor(float r, float g, float b, float a = 1.0f);
	// Transparent RT clear + SRCALPHA blit → UI image under the RT shows through.
	void SetTransparentBackground(bool enabled);
	bool IsTransparentBackground() const { return m_bTransparentBg; }
	int GetWidth() const;
	int GetHeight() const;

	void SetModelV3Eye(float x, float y, float z);
	void SetModelV3Target(float x, float y, float z);

	void SetModelStatus(bool bStatus) { m_bShowModel = bStatus; }

	float GetScale() { return m_bScale; }
	void SetScale(float fScale);

	bool IsShow() const { return m_visible; }

#ifdef __SKILL_COSTUME__
	// Skill Preview - pentru a previzualiza efectele skill costume
	void SetSkillPreview(DWORD dwItemVnum);
	void SetSkillPreviewByMotion(UINT uSkillMotionIndex, BYTE bSkillSet);
#endif

#ifdef ENABLE_SKILL_COLOR_SYSTEM
	void ApplyPreviewSkillColors(BYTE bSkillSlot, UINT uSkillIndex, DWORD dwCol1, DWORD dwCol2, DWORD dwCol3, DWORD dwCol4, DWORD dwCol5, bool bReplayMotion = true);
	void ClearPreviewSkillBuff();
	void ApplyPreviewSkillBuff(UINT uSkillIndex);
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	void ApplyPreviewEffectColors(BYTE bSlot, DWORD dwCol1, DWORD dwCol2, DWORD dwCol3, DWORD dwCol4, DWORD dwCol5);
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
	void ApplyPreviewWeaponTraceColor(DWORD dwColor, bool bReplayAttack = true);
#endif

#ifdef ENABLE_ITEM_STICKER_SYSTEM
	bool PickStickerSurface(int localX, int localY, int* pHit, int* pMeshIndex, int* pTriangleIndex, int* pPartIndex,
		int* pBaryU, int* pBaryV, int* pUvU, int* pUvV,
		float* pPosX, float* pPosY, float* pPosZ, float* pNormalX, float* pNormalY, float* pNormalZ, float* pDistance,
		int* pFlipNormal = NULL);
	void SetStickerPreview(DWORD dwVnum, WORD wU, WORD wV, WORD wScale, WORD wRotation, DWORD dwSurfaceId, DWORD dwFlags, BYTE bTargetType);
	void ClearStickerPreview();
	void SetStickerSurfaceBias(float fBias);
	float GetStickerSurfaceBias() const { return m_fStickerSurfaceBias; }
	bool GetStickerPlanePlacement(int localX, int localY, int* pOk, int* pU, int* pV, int* pSurfaceId);
	void SetCameraMode(int iMode, DWORD dwWeaponVnum = 0);
	bool GetStickerWeaponScreenRect(int* pOk, int* pLeft, int* pTop, int* pRight, int* pBottom);
	bool GetStickerPlaneScreenPosition(int u, int v, int surfaceId, bool bBothSides, int* pOk, int* pX, int* pY);
#endif

private:
	std::unique_ptr<CInstanceBase> m_pModel;
	std::unique_ptr<CInstanceBase> m_pMountModel;  // companion pet NPC rendered alongside character
	std::unique_ptr<CGraphicImageInstance> m_background;
	std::unique_ptr<CGraphicRenderTargetTexture> m_renderTargetTexture;
	float m_clearColor[4]; // RGBA clear (a=0 when m_bTransparentBg)
	bool m_bTransparentBg; // alpha-blend present so underlay UI shows through
	float m_modelRotation;
	double m_dLastRotationTime;
	bool m_pmodelRotationActive;
	bool m_visible;
	// Frame time the UI last blitted this RT (RenderTexture). Python often leaves
	// a preview "visible" after its window closed; a preview nobody displays must
	// not re-render a full model + effects every frame (2.8-4.7 ms GPU in logs).
	mutable DWORD m_dwLastShownMs;
	bool m_bStaleSkipped;
	bool IsDisplayStale() const;
	bool m_bShowModel;
	float m_bScale;
	Vector3 m_v3AngularVelocity;
	Vector3 m_v3Eye;
	Vector3 m_v3Target;
	Vector3 m_v3Up;
	bool m_bNeedsMountCamera;  // retries camera sizing each frame until horse model is loaded
	bool m_bNeedsPreviewFit;   // re-FitPreviewCamera until AABB is stable after Create
	BYTE m_bPreviewFitFrames;
	float m_fLastFitExtent;    // detect late AABB growth (bosses) and re-fit
	bool m_bProcessThisFrame;
	double m_dLastProcessTime;
	mutable DWORD m_dwModelUpdateFrame;
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	UINT m_uPreviewBuffAffect;
#endif
#ifdef ENABLE_ITEM_STICKER_SYSTEM
	struct SStickerPreviewState
	{
		bool bActive;
		DWORD dwVnum;
		WORD wU, wV, wScale, wRotation;
		DWORD dwSurfaceId, dwFlags;
		BYTE bTargetType;
		SStickerPreviewState() { Clear(); }
		void Clear()
		{
			bActive = false;
			dwVnum = 0;
			wU = wV = STICKER_DEFAULT_POS;
			wScale = STICKER_DEFAULT_SCALE;
			wRotation = 0;
			dwSurfaceId = 0;
			dwFlags = 0;
			bTargetType = 0;
		}
	} m_stickerPreview;
	bool m_bStickerWeaponCameraMode;
	bool m_bStickerCameraSaved;
	bool m_bStickerWeaponNeedsFit;
	DWORD m_dwStickerWeaponVnum;
	CGraphicThingInstance* m_pStickerWeaponThing;
	Vector3 m_v3SavedEye;
	Vector3 m_v3SavedTarget;
	void ClearStickerWeaponThing();
	bool EnsureStickerWeaponThing(DWORD dwWeaponVnum);
	bool FitStickerWeaponCamera();
	bool ComputeStickerWeaponAnchor(Vector3* pAnchor, Vector3* pTangent, Vector3* pBitangent, float* pHalfSize) const;
	void UpdateStickerWeaponScreenRectCache();
	void RenderStickerPreview();
	bool m_bStickerWeaponRectValid;
	int m_iStickerWeaponRectLeft;
	int m_iStickerWeaponRectTop;
	int m_iStickerWeaponRectRight;
	int m_iStickerWeaponRectBottom;
	float m_fStickerSurfaceBias;
#endif
};
