//
// ĳ���͸� ����ٴϴ� �ؽ�Ʈ ���� �ҽ� (�̸�, ����̸�, ��帶ũ ��)
//
#include "stdafx.h"
#include <set>
#include <algorithm>
#include <cmath>
#include <climits>
#include "../eterlib/RenderProfiler.h"
#include "../eterBase/GraphicsPerfLog.h"
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
#include "../PerformanceLib/PerfSystem.h"
#include "../PerformanceLib/PerfRenderStats.h"
#endif
#include "../UserInterface/Locale_inc.h"
#ifdef ENABLE_OVERLOAD_PROTECTION
#include "../eterlib/OverloadProtection.h"
#endif
#include "InstanceBase.h"
#include "resource.h"
#include "PythonTextTail.h"
#include "PythonCharacterManager.h"
#include "PythonPlayer.h"
#include "PythonGuild.h"
#include "Locale.h"
#include "MarkManager.h"
#include "PythonSystem.h"
#include "PythonApplication.h"
#ifdef ENABLE_DEBUG_OVERLAY
#include "MetinTraceDebug.h"
#include "PlayerTraceDebug.h"
#endif
#include "../eterLib/ShaderManager.h"
#include "../eterLib/GrpImageInstance.h"
#include "../eterLib/CameraColorCull.h"
#include "../SphereLib/frustum.h"
#include "../GameLib/RaceManager.h"
#if defined(__BL_BATTLE_ROYALE__)
#include "PythonBattleRoyaleManager.h"
#endif

#ifdef __ARENA_LEAGUE__
#include "PythonArenaLeague.h"
#endif

#ifdef ENABLE_UI_SCALE
#include "../EterPythonLib/PythonWindowManager.h"
#include <math.h>
#endif

namespace
{
	// Actors never Frustum-Hide() (spawn-invisible bug) — nameplates need their own
	// comfortably-outside test. Large pad keeps edge names live (no pop/jitter).
	bool IsTextTailPosOffCamera(const Vector3& pos)
	{
#ifdef ENABLE_HIDE_OBJECTS_BEHIND_CAMERA
		if (CameraColorCull_SphereNotVisible(pos, 140.0f))
			return true;
		Vector3d center;
		center.Set(pos.x, pos.y, pos.z);
		return Frustum::Instance().ViewVolumeTestEffects(center, 280.0f) == VS_OUTSIDE;
#else
		(void)pos;
		return false;
#endif
	}

	bool IsTextTailOwnerOffCamera(CInstanceBase* pInst)
	{
		if (!pInst || pInst->IsAlwaysRender())
			return false;
		if (pInst->GetVirtualID() == CPythonPlayer::Instance().GetMainCharacterIndex())
			return false;
		return IsTextTailPosOffCamera(pInst->GetGraphicThingInstanceRef().GetPosition());
	}

	bool IsTextTailScreenPosValid(float screenX, float screenY)
	{
		if (screenX < -50.0f || screenY < -50.0f)
			return false;

		const int iScreenW = CPythonApplication::Instance().GetWidth();
		const int iScreenH = CPythonApplication::Instance().GetHeight();
		if (screenX > static_cast<float>(iScreenW + 50) || screenY > static_cast<float>(iScreenH + 50))
			return false;

		return true;
	}

	// Reject world points that project behind the camera or outside the viewport.
	// Without this guard, Vec3Project mirrors screen Y and names fly to the sky.
	bool IsTextTailProjectionValid(float wx, float wy, float wz, float projectedDepth, float screenX, float screenY)
	{
		if (1 == int(projectedDepth))
			return false;

		Vector3 v3World(wx, wy, wz);
		Vector3 v3View;
		Vec3TransformCoord(&v3View, &v3World, reinterpret_cast<const Matrix*>(&CGraphicBase::GetViewMatrix()));
		if (v3View.z >= 0.0f)
			return false;

		return IsTextTailScreenPosValid(screenX, screenY);
	}

	// ProjectPosition needs view matrix; update once per frame, not per textail.
	void EnsureTextTailViewMatrix()
	{
		static DWORD s_dwLastViewMsec = 0;
		const DWORD now = ELTimer_GetFrameMSec();
		if (now == s_dwLastViewMsec)
			return;
		s_dwLastViewMsec = now;

		CPythonGraphic& rpyGraphic = CPythonGraphic::Instance();
		rpyGraphic.Identity();
		rpyGraphic.UpdateViewMatrix();
	}

	float SnapTextTailCoord(float value)
	{
		return floorf(value + 0.5f);
	}

	// Hold only for sub-pixel noise (zoom micro-jitter). Wider deadzone used to
	// stick names then jump 1px while walking → trepidație pe TextTail.
	float StabilizeTextTailCoord(float value, float previousSnapped)
	{
		const float snapped = SnapTextTailCoord(value);
		if (previousSnapped > -1.0e8f && fabsf(value - previousSnapped) < 0.35f)
			return previousSnapped;
		return snapped;
	}

#ifdef ENABLE_UI_SCALE
	// ProjectPosition returns physical pixels; TextTail is drawn under logical UI ortho.
	// Convert so names stay glued to entities and only appear larger (Origins behavior).
	void ApplyUIScaleToTextTailScreenPos(float & x, float & y)
	{
		const float scale = UI::CWindowManager::Instance().GetUIScale();
		if (scale > 0.001f && fabsf(scale - 1.0f) > 0.001f)
		{
			x /= scale;
			y /= scale;
		}
	}
#endif

#ifdef ENABLE_PLAYTIME_ICON
	float GetPlaytimeIconWidth(CGraphicImageInstance* pPlayTime)
	{
		if (!pPlayTime)
			return 0.0f;

		float fWidth = (float)pPlayTime->GetWidth();
		if (fWidth > 0.0f)
			return fWidth;

		CGraphicImage* pImage = pPlayTime->GetGraphicImagePointer();
		if (pImage)
		{
			fWidth = (float)pImage->GetWidth();
			if (fWidth > 0.0f)
				return fWidth;
		}

		return 32.0f;
	}
#endif
}

#ifdef ENABLE_MOB_STACK_NAME
namespace
{
	bool IsMobOrMetinStackTarget(CInstanceBase* pInst)
	{
		if (!pInst || pInst->IsPC())
			return false;

		return pInst->IsStone() || pInst->IsEnemy();
	}

	bool IsValidTextTailScreenPos(const CPythonTextTail::TTextTail* pTextTail)
	{
		if (!pTextTail)
			return false;

		return IsTextTailScreenPosValid(pTextTail->x, pTextTail->y);
	}
}
#endif

const Color c_TextTail_Player_Color = Color(1.0f, 1.0f, 1.0f, 1.0f);
const Color c_TextTail_Monster_Color = Color(1.0f, 0.0f, 0.0f, 1.0f);
const Color c_TextTail_Item_Color = Color(1.0f, 1.0f, 1.0f, 1.0f);
const Color c_TextTail_Chat_Color = Color(1.0f, 1.0f, 1.0f, 1.0f);
const Color c_TextTail_Info_Color = Color(1.0f, 0.785f, 0.785f, 1.0f);
const Color c_TextTail_Guild_Name_Color = 0xFFEFD3FF;
const float c_TextTail_Name_Position = 30.0f;
const float c_fxMarkPosition = 1.5f;
const float c_fyGuildNamePosition = 15.0f;
const float c_fyMarkPosition = 15.0f + 11.0f;
BOOL bPKTitleEnable = TRUE;
#ifdef ENABLE_EXTENDED_ITEMNAME_ON_GROUND
const Color c_TextTail_SpecialItem_Color = Color(1.0f, 0.67f, 0.0f, 1.0f); //Golden
#endif

// TEXTTAIL_LIVINGTIME_CONTROL
long gs_TextTail_LivingTime = 5000;

static std::set<DWORD> s_ShadowBanMarkVIDs;

long TextTail_GetLivingTime()
{
	assert(gs_TextTail_LivingTime>1000);
	return gs_TextTail_LivingTime;
}

void TextTail_SetLivingTime(long livingTime)
{
	gs_TextTail_LivingTime = livingTime;
}
// END_OF_TEXTTAIL_LIVINGTIME_CONTROL

CGraphicText * ms_pFont = NULL;

#ifdef ENABLE_STABLE_PC_TEXTTAIL_HEIGHT
static float GetStablePCTextTailHeight(DWORD dwRace)
{
	switch (dwRace)
	{
	case 0: // Warrior male
		return 192.0f;

	case 1: // Ninja female
		return 175.0f;

	case 2: // Sura male
		return 192.0f;

	case 3: // Shaman female
		return 175.0f;

	case 4: // Warrior female
		return 175.0f;

	case 5: // Ninja male
		return 192.0f;

	case 6: // Sura female
		return 175.0f;

	case 7: // Shaman male
		return 192.0f;

	}

	return 0.0f;
}

static float GetCharacterTextTailHeight(CInstanceBase* pCharacterInstance, float fAddHeight = 10.0f)
{
	if (pCharacterInstance->IsPC() && !pCharacterInstance->IsPoly())
	{
		float fStableHeight = GetStablePCTextTailHeight(pCharacterInstance->GetRace());
		if (fStableHeight > 0.0f)
		{
			// Pe jos: stable + 10
			// Pe cal: stable + GetBaseHeight() + 10  (doar inaltimea calului, fara fAddHeight 110)
#ifdef RACE_HEIGHT
			return fStableHeight + pCharacterInstance->GetBaseHeight() + 10.0f;
#else
			return fStableHeight + 10.0f;
#endif
		}
	}

#ifdef RACE_HEIGHT
	return pCharacterInstance->GetGraphicThingInstanceRef().GetHeight() + pCharacterInstance->GetBaseHeight() + fAddHeight;
#else
	return pCharacterInstance->GetGraphicThingInstanceRef().GetHeight() + fAddHeight;
#endif
}
#endif

void CPythonTextTail::GetInfo(std::string* pstInfo)
{
	char szInfo[256];
	sprintf(szInfo, "TextTail: ChatTail %u, ChrTail (Map %u, List %u), ItemTail (Map %u, List %u), Pool %u",
		(unsigned)m_ChatTailMap.size(),
		(unsigned)m_CharacterTextTailMap.size(), (unsigned)m_CharacterTextTailList.size(),
		(unsigned)m_ItemTextTailMap.size(), (unsigned)m_ItemTextTailList.size(),
		(unsigned)m_TextTailPool.GetCapacity());

	pstInfo->append(szInfo);
}

void CPythonTextTail::UpdateAllTextTail()
{
	GFXPERF_SCOPE(GFXPERF_TEXTTAIL); // v107 measurement only
	PROFILE_SCOPE(PROF_TEXTTAILS_UPDATE);
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	CPerfSystem::Instance().Telemetry().BeginScope(SPerfScopeId::kText);
#endif
	CInstanceBase * pInstance = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (pInstance)
	{
		TPixelPosition pixelPos;
		pInstance->NEW_GetPixelPosition(&pixelPos);

		TTextTailMap::iterator itorMap;

		if (m_bNamesVisible)
		{
			// Full map distance every frame — staggered UpdateDistance lagged cull/show.
			for (itorMap = m_CharacterTextTailMap.begin(); itorMap != m_CharacterTextTailMap.end(); ++itorMap)
				UpdateDistance(pixelPos, itorMap->second);
		}
		else
		{
			// Names hidden: only refresh pick/target tails already on the showing list.
			for (TTextTail* pTail : m_CharacterTextTailList)
			{
				if (pTail)
					UpdateDistance(pixelPos, pTail);
			}
		}

		for (itorMap = m_ItemTextTailMap.begin(); itorMap != m_ItemTextTailMap.end(); ++itorMap)
			UpdateDistance(pixelPos, itorMap->second);

		for (TChatTailMap::iterator itorChat=m_ChatTailMap.begin(); itorChat!=m_ChatTailMap.end(); ++itorChat)
		{
			UpdateDistance(pixelPos, itorChat->second);

			// Chat name bump only when names are visible (was bypassing hide).
			if (m_bNamesVisible && itorChat->second->bNameFlag)
				ShowCharacterTextTail(itorChat->first);
		}
	}
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	{
		CPerfSystem& perf = CPerfSystem::Instance();
		perf.Telemetry().EndScope(SPerfScopeId::kText);
		if (perf.RenderStats())
			perf.RenderStats()->SetTextTailCount((uint32_t)m_CharacterTextTailMap.size());
	}
#endif
}

void CPythonTextTail::UpdateShowingTextTail()
{
	GFXPERF_SCOPE(GFXPERF_TEXTTAIL); // v107 measurement only
	// Project + distance gate — not Arrange (layout). Wrong scope inflated Nameplates.
	PROFILE_SCOPE(PROF_TEXTTAILS_UPDATE);
	CPythonApplication::Instance().RestoreGameCameraMatrices();
	EnsureTextTailViewMatrix();

	TTextTailList::iterator itor;

#ifdef ENABLE_FIX_MOBS_LAG
	// Sort only when a distance budget/cap actually uses nearest-first order.
	// With NEAR_*_MAX=0 and RENDER_MAX=0 this was pure O(N log N) waste every frame.
	bool needDistanceOrder = false;
#if defined(TEXTTAIL_NEAR_PC_MAX) && (TEXTTAIL_NEAR_PC_MAX > 0)
	needDistanceOrder = true;
#endif
#if defined(TEXTTAIL_NEAR_ENEMY_MAX) && (TEXTTAIL_NEAR_ENEMY_MAX > 0)
	needDistanceOrder = true;
#endif
#if defined(TEXTTAIL_NEAR_STONE_MAX) && (TEXTTAIL_NEAR_STONE_MAX > 0)
	needDistanceOrder = true;
#endif
#if defined(TEXTTAIL_RENDER_MAX) && (TEXTTAIL_RENDER_MAX > 0)
	needDistanceOrder = true;
#endif
#if defined(CROWD_TEXTTAIL_MAX) && (CROWD_TEXTTAIL_MAX > 0)
	needDistanceOrder = true;
#endif
#ifdef ENABLE_OVERLOAD_PROTECTION
	if (!needDistanceOrder && OVERLOAD_PROTECT.GetMaxTextTails() < 0x7fffffff)
		needDistanceOrder = true;
#endif
	if (needDistanceOrder)
	{
		m_CharacterTextTailList.sort([](const TTextTail* a, const TTextTail* b) {
			return a->fDistanceFromPlayer < b->fDistanceFromPlayer;
		});
	}
#endif

	for (itor = m_ItemTextTailList.begin(); itor != m_ItemTextTailList.end(); ++itor)
	{
		UpdateTextTail(*itor);

#ifdef ENABLE_EXTENDED_ITEMNAME_ON_GROUND
		TTextTail* pTextTail = *itor;
		const int iLeftTime = MINMAX(0, pTextTail->ownerTime - time(0), INT_MAX);
		char newItemName[96];
		snprintf(newItemName, sizeof(newItemName), "|cffFFD5A1(%dm %ds)|r |cff%s%s|r",
			((iLeftTime / 60) % 60), (iLeftTime % 60),
			pTextTail->isMineItem ? "FFC800" : "FE5148", pTextTail->ownerName.c_str());
		SetItemTextTailOwner(pTextTail->dwVirtualID, newItemName);
#endif
	}

	for (TChatTailMap::iterator itorChat=m_ChatTailMap.begin(); itorChat!=m_ChatTailMap.end(); ++itorChat)
	{
		UpdateTextTail(itorChat->second);
	}

	int stoneNameBudget = 0;
	int enemyNameBudget = 0;
	int pcNameBudget = 0;
#ifndef TEXTTAIL_NEAR_PC_MAX
#define TEXTTAIL_NEAR_PC_MAX 0
#endif
#ifndef TEXTTAIL_NEAR_ENEMY_MAX
#define TEXTTAIL_NEAR_ENEMY_MAX 0
#endif
#ifndef TEXTTAIL_NEAR_STONE_MAX
#define TEXTTAIL_NEAR_STONE_MAX 0
#endif
	// 0 = unlimited (batch all names — never nearest-N hide).
	int kMaxNearEnemyNames = (TEXTTAIL_NEAR_ENEMY_MAX > 0) ? (int)TEXTTAIL_NEAR_ENEMY_MAX : 0x7fffffff;
	int kMaxNearPCNames = (TEXTTAIL_NEAR_PC_MAX > 0) ? (int)TEXTTAIL_NEAR_PC_MAX : 0x7fffffff;
	int kMaxNearStoneNames = (TEXTTAIL_NEAR_STONE_MAX > 0) ? (int)TEXTTAIL_NEAR_STONE_MAX : 0x7fffffff;
	unsigned nameActive = 0, nameCulled = 0;
	const DWORD dwMainVID = CPythonPlayer::Instance().GetMainCharacterIndex();
	for (itor = m_CharacterTextTailList.begin(); itor != m_CharacterTextTailList.end(); ++itor)
	{
		TTextTail * pTextTail = *itor;

		// Metin + mob + PC names: only project/arrange/render closest (list sorted by distance).
		pTextTail->bStoneNameActive = true;
#ifndef TEXTTAIL_CULL_DIST
#define TEXTTAIL_CULL_DIST 4500.0f
#endif
#ifndef TEXTTAIL_PC_CULL_DIST
#define TEXTTAIL_PC_CULL_DIST 5500.0f
#endif
		if (pTextTail->bIsStone)
		{
			if (pTextTail->fDistanceFromPlayer > TEXTTAIL_CULL_DIST)
			{
				pTextTail->bStoneNameActive = false;
				++nameCulled;
				continue;
			}
			if (++stoneNameBudget > kMaxNearStoneNames)
			{
				pTextTail->bStoneNameActive = false;
				++nameCulled;
				continue;
			}
		}
		else if (pTextTail->bIsEnemy)
		{
			if (pTextTail->fDistanceFromPlayer > TEXTTAIL_CULL_DIST)
			{
				pTextTail->bStoneNameActive = false;
				++nameCulled;
				continue;
			}
			if (++enemyNameBudget > kMaxNearEnemyNames)
			{
				pTextTail->bStoneNameActive = false;
				++nameCulled;
				continue;
			}
		}
		else if (pTextTail->bIsPC)
		{
			if (pTextTail->fDistanceFromPlayer > TEXTTAIL_PC_CULL_DIST)
			{
				pTextTail->bStoneNameActive = false;
				++nameCulled;
				continue;
			}
			if (++pcNameBudget > kMaxNearPCNames)
			{
				pTextTail->bStoneNameActive = false;
				++nameCulled;
				continue;
			}
		}
		// NPC / other: no extra distance cull here — ShowAllTextTail already
		// gates by TEXTTAIL_PC_CULL_DIST. A tighter NPC gate hid shop names.

		// Actors stay isShow=true off-frustum — cull nameplates via frustum pad.
		{
			const bool bMain = (pTextTail->dwVirtualID == dwMainVID);
			const bool bHidden = (pTextTail->pOwner && !pTextTail->pOwner->isShow());
			const bool bOffCam = !bMain && pTextTail->pOwner
				&& IsTextTailPosOffCamera(pTextTail->pOwner->GetPosition());
#ifdef ENABLE_WORLD_OCCLUSION_CULL
			bool bWorldOcc = false;
			if (!bMain)
			{
				CInstanceBase* pOcc = CPythonCharacterManager::Instance().GetInstancePtr(pTextTail->dwVirtualID);
				if (pOcc && pOcc->IsOccludedByWorld())
					bWorldOcc = true;
			}
			if (bHidden || bOffCam || bWorldOcc)
#else
			if (bHidden || bOffCam)
#endif
			{
				pTextTail->bStoneNameActive = false;
				pTextTail->x = -100.0f;
				pTextTail->y = -100.0f;
				++nameCulled;
				continue;
			}
		}

		++nameActive;
		// Always project every frame — staggering screen xy made names slide/jitter with camera.
		UpdateTextTail(pTextTail);

		// NOTE : Chat TextTail�� ���� ��� ��ġ�� �ٲ۴�.
		TChatTailMap::iterator itor = m_ChatTailMap.find(pTextTail->dwVirtualID);
		if (m_ChatTailMap.end() != itor)
		{
			TTextTail * pChatTail = itor->second;
			if (pChatTail->bNameFlag)
			{
				pTextTail->y = pChatTail->y - 17.0f;
			}
		}
	}
#ifdef ENABLE_DEBUG_OVERLAY
	m_dwLastNameActive = nameActive;
	m_dwLastNameCulled = nameCulled;
	if (CPlayerTraceDebug::Instance().IsEnabled())
		CPlayerTraceDebug::Instance().SetNameCullStats(nameActive, nameCulled);
#endif
}

void CPythonTextTail::UpdateTextTail(TTextTail * pTextTail)
{
	if (!pTextTail->pOwner)
		return;

#ifdef ENABLE_DEBUG_OVERLAY
	CInstanceBase* pTraceInst = CPythonCharacterManager::Instance().GetInstancePtr(pTextTail->dwVirtualID);
	const bool bTraceStone = (CMetinTraceDebug::Instance().IsEnabled() && pTraceInst && pTraceInst->IsStone());
	CMetinTraceCostScope _mtTxtUpd(bTraceStone ? pTextTail->dwVirtualID : 0, CMetinTraceDebug::COST_CPU_TEXT_UPDATE);
	const bool bTracePC = (pTextTail->bIsPC != false);
	CPlayerTraceCostScope _pcTxtUpd(bTracePC, CPlayerTraceDebug::COST_CPU_TEXT_UPDATE);
#endif

	// Refresh owner pointer rarely — map lookup×N was a chunk of Nameplates ms.
	{
		const DWORD now = ELTimer_GetFrameMSec();
		const bool bNeedOwnerRefresh = !pTextTail->pOwner
			|| (((now / 33u) + pTextTail->dwVirtualID) & 31u) == 0u;
		if (bNeedOwnerRefresh)
		{
			CInstanceBase* pCharInstance = CPythonCharacterManager::Instance().GetInstancePtr(pTextTail->dwVirtualID);
			if (pCharInstance)
			{
				CGraphicObjectInstance* pOwner = pCharInstance->GetGraphicThingInstancePtr();
				if (pOwner && pTextTail->pOwner != pOwner)
					pTextTail->pOwner = pOwner;
			}
		}
	}
	if (!pTextTail->pOwner)
		return;

	/////

	EnsureTextTailViewMatrix();

	CPythonGraphic & rpyGraphic = CPythonGraphic::Instance();

	// Use the cached height (set at registration time) - don't recalculate every frame
	// This prevents the name from jumping around during animations
	// NOTE: fHeight already includes scale from GetHeight()/stone formula at AttachTextTail time.
	// Do NOT multiply by scale again here (was causing names to float too high on mob_scale).
	float fCurrentHeight = pTextTail->fHeight;

	const Vector3 & c_rv3Position = pTextTail->pOwner->GetPosition();
	const float fAnchorZ = c_rv3Position.z + fCurrentHeight;
	const float fPrevX = pTextTail->x;
	const float fPrevY = pTextTail->y;

	// Always Project every frame — staggering kept stale screen xy while the camera
	// moved (names lagged then snapped).
	rpyGraphic.ProjectPosition(c_rv3Position.x,
							   c_rv3Position.y,
							   fAnchorZ,
							   &pTextTail->x,
							   &pTextTail->y,
							   &pTextTail->z);

	pTextTail->x = StabilizeTextTailCoord(pTextTail->x, fPrevX);
	pTextTail->y = StabilizeTextTailCoord(pTextTail->y, fPrevY);

	if (!IsTextTailProjectionValid(c_rv3Position.x, c_rv3Position.y, fAnchorZ, pTextTail->z, pTextTail->x, pTextTail->y))
	{
		pTextTail->x = -100.0f;
		pTextTail->y = -100.0f;
		pTextTail->z = 0.0f;
#ifdef ENABLE_DEBUG_OVERLAY
		if (bTraceStone)
			CMetinTraceDebug::Instance().OnTextTailUpdate(pTextTail->dwVirtualID, pTextTail->x, pTextTail->y, pTextTail->fDistanceFromPlayer, false);
#endif
		return;
	}

#ifdef ENABLE_UI_SCALE
	ApplyUIScaleToTextTailScreenPos(pTextTail->x, pTextTail->y);
	pTextTail->x = StabilizeTextTailCoord(pTextTail->x, fPrevX);
	pTextTail->y = StabilizeTextTailCoord(pTextTail->y, fPrevY);
#endif

	// NOTE : 13m �ۿ� �������� ���̸� �ֽ��ϴ� - [levites]
	if (pTextTail->fDistanceFromPlayer < 1300.0f)
	{
		pTextTail->z = 0.0f;
	}
	else
	{
		pTextTail->z = pTextTail->z * CPythonGraphic::Instance().GetOrthoDepth() * -1.0f;
		pTextTail->z += 10.0f;
	}

#ifdef RGB_ANIMATED_NAME
	// RGB color cycling for Game Masters
	CInstanceBase* pInstance = CPythonCharacterManager::Instance().GetInstancePtr(pTextTail->dwVirtualID);
	if (pInstance && pInstance->IsGameMaster() && pTextTail->pTextInstance)
	{
		DWORD currentTime = CTimer::Instance().GetCurrentMillisecond();
		float t = (currentTime % 5000) / 5000.0f;
		float r = 0.5f + 0.5f * sinf(2.0f * 3.14159f * t);
		float g = 0.5f + 0.5f * sinf(2.0f * 3.14159f * (t + 0.33f));
		float b = 0.5f + 0.5f * sinf(2.0f * 3.14159f * (t + 0.66f));
		pTextTail->pTextInstance->SetColor(r, g, b);
		pTextTail->Color = Color(r, g, b, 1.0f);
	}
#endif
#ifdef ENABLE_DEBUG_OVERLAY
	if (bTraceStone)
	{
		CMetinTraceDebug::Instance().OnTextTailUpdate(
			pTextTail->dwVirtualID, pTextTail->x, pTextTail->y,
			pTextTail->fDistanceFromPlayer, IsTextTailScreenPosValid(pTextTail->x, pTextTail->y));
	}
#endif
}

namespace
{
	// Translate already-laid-out chrome by screen delta — same relative guild/lv/icons,
	// no GetTextSize / full layout. Safe for walk/camera (all elements share dx/dy).
	void TextTail_ShiftChromeByDelta(CPythonTextTail::TTextTail* pTextTail, float dx, float dy)
	{
		if (!pTextTail)
			return;

		auto shiftText = [&](CGraphicTextInstance* pText)
		{
			if (!pText)
				return;
			pText->SetPosition(pText->GetPositionX() + dx, pText->GetPositionY() + dy, pTextTail->z);
			pText->Update();
		};
		auto shiftImg = [&](CGraphicImageInstance* pImg)
		{
			if (!pImg)
				return;
			pImg->SetPosition(pImg->GetPositionX() + dx, pImg->GetPositionY() + dy);
		};

		shiftText(pTextTail->pTextInstance);
		shiftText(pTextTail->pOwnerTextInstance);
		shiftText(pTextTail->pLevelTextInstance);
		shiftText(pTextTail->pTitleTextInstance);
		shiftText(pTextTail->pGuildNameTextInstance);
		if (pTextTail->pMarkInstance)
			pTextTail->pMarkInstance->SetPosition(
				pTextTail->pMarkInstance->GetPositionX() + dx,
				pTextTail->pMarkInstance->GetPositionY() + dy);
#ifdef ENABLE_PLAYTIME_ICON
		// Pure translate only — full Arrange places heart between Lv and title.
		shiftImg(pTextTail->pPlayTimeInstance);
#endif
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
		shiftImg(pTextTail->pLanguageInstance);
#endif
#if defined(WJ_COMBAT_ZONE)
		shiftImg(pTextTail->pCombatZoneRankInstance);
#endif
#ifdef __ARENA_LEAGUE__
		shiftText(pTextTail->pArenaLeagueDivisionTitleInstance);
		shiftImg(pTextTail->pArenaLeagueDivisionInstance);
#endif
#ifdef __ACHIEVEMENT__
		shiftText(pTextTail->pAchievementTitleTextInstance);
#endif
#ifdef ENABLE_GAME_STATISTICS
		shiftImg(pTextTail->pRankingNamePlateBgInstance);
		shiftImg(pTextTail->pRankingNamePlateInstance);
		shiftText(pTextTail->pRankingNamePlateTextInstance);
#endif
#ifdef ENABLE_AFK_SYSTEM
		shiftText(pTextTail->pAfkTextInstance);
#endif
#ifdef ENABLE_LEGENDARY_METIN_STONE
		shiftText(pTextTail->pTimerTextInstance);
#endif
#if defined(__BL_BATTLE_ROYALE__)
		shiftImg(pTextTail->pBattleRoyaleCrownImageInstance);
#endif

		pTextTail->xArranged = pTextTail->x;
		pTextTail->yArranged = pTextTail->y;
		pTextTail->zArranged = pTextTail->z;
		pTextTail->bArrangeValid = true;
	}
}

#if defined(ATH64_ITEMTAIL_GRID_ARRANGE) && ATH64_ITEMTAIL_GRID_ARRANGE
// ---------------------------------------------------------------------------
// v109 ground-item name layout grid (see ArrangeTextTail). Main thread only.
// ---------------------------------------------------------------------------
namespace
{
	typedef CPythonTextTail::TTextTail TItemTail;

	const float kItemTailCell = 128.0f;  // power of two: x / 128 is exact -> floor is monotonic
	const int   kItemTailMaxSpan = 64;   // rect spanning more cells than this per axis -> "big"
	const float kItemTailMaxCoord = 1.0e6f;

	struct SItemTailBin
	{
		bool big;
		int cx1, cy1, cx2, cy2;
	};

	std::vector<TItemTail*> s_itemTails;
	std::vector<SItemTailBin> s_itemBins;
	std::unordered_map<long long, std::vector<int> > s_itemCells; // cell -> ascending indices
	std::vector<int> s_itemBig;                                   // ascending indices

	inline long long ItemTailCellKey(int cx, int cy)
	{
		return ((long long)cx << 32) ^ (long long)(unsigned int)cy;
	}

	inline SItemTailBin ItemTailComputeBin(const TItemTail* p)
	{
		// Same expressions as CPythonTextTail::isIn.
		const float x1 = p->x + p->xStart;
		const float y1 = p->y + p->yStart;
		const float x2 = p->x + p->xEnd;
		const float y2 = p->y + p->yEnd;
		SItemTailBin b;
		b.big = true;
		b.cx1 = b.cy1 = b.cx2 = b.cy2 = 0;
		if (!std::isfinite(x1) || !std::isfinite(y1) || !std::isfinite(x2) || !std::isfinite(y2))
			return b;
		if (fabsf(x1) > kItemTailMaxCoord || fabsf(x2) > kItemTailMaxCoord
			|| fabsf(y1) > kItemTailMaxCoord || fabsf(y2) > kItemTailMaxCoord)
			return b;
		// isIn is true only when x1<=x2 and y1<=y2 on both rects; an inverted rect
		// can never overlap, but keep it as "big" so it is still tested exactly.
		if (x2 < x1 || y2 < y1)
			return b;
		b.cx1 = (int)floorf(x1 / kItemTailCell);
		b.cx2 = (int)floorf(x2 / kItemTailCell);
		b.cy1 = (int)floorf(y1 / kItemTailCell);
		b.cy2 = (int)floorf(y2 / kItemTailCell);
		if (b.cx2 - b.cx1 >= kItemTailMaxSpan || b.cy2 - b.cy1 >= kItemTailMaxSpan)
			return b;
		b.big = false;
		return b;
	}

	inline void ItemTailSortedInsert(std::vector<int>& v, int idx)
	{
		v.insert(std::lower_bound(v.begin(), v.end(), idx), idx);
	}

	inline void ItemTailSortedErase(std::vector<int>& v, int idx)
	{
		std::vector<int>::iterator it = std::lower_bound(v.begin(), v.end(), idx);
		if (it != v.end() && *it == idx)
			v.erase(it);
	}

	void ItemTailBinAdd(int idx)
	{
		const SItemTailBin& b = s_itemBins[idx];
		if (b.big)
		{
			ItemTailSortedInsert(s_itemBig, idx);
			return;
		}
		for (int cy = b.cy1; cy <= b.cy2; ++cy)
			for (int cx = b.cx1; cx <= b.cx2; ++cx)
				ItemTailSortedInsert(s_itemCells[ItemTailCellKey(cx, cy)], idx);
	}

	void ItemTailBinRemove(int idx)
	{
		const SItemTailBin& b = s_itemBins[idx];
		if (b.big)
		{
			ItemTailSortedErase(s_itemBig, idx);
			return;
		}
		for (int cy = b.cy1; cy <= b.cy2; ++cy)
			for (int cx = b.cx1; cx <= b.cx2; ++cx)
			{
				std::unordered_map<long long, std::vector<int> >::iterator it = s_itemCells.find(ItemTailCellKey(cx, cy));
				if (it != s_itemCells.end())
					ItemTailSortedErase(it->second, idx);
			}
	}

	inline bool ItemTailIsIn(const TItemTail* pSource, const TItemTail* pTarget)
	{
		// Byte-for-byte the body of CPythonTextTail::isIn.
		float x1Source = pSource->x + pSource->xStart;
		float y1Source = pSource->y + pSource->yStart;
		float x2Source = pSource->x + pSource->xEnd;
		float y2Source = pSource->y + pSource->yEnd;
		float x1Target = pTarget->x + pTarget->xStart;
		float y1Target = pTarget->y + pTarget->yStart;
		float x2Target = pTarget->x + pTarget->xEnd;
		float y2Target = pTarget->y + pTarget->yEnd;

		return (x1Source <= x2Target && x2Source >= x1Target &&
			y1Source <= y2Target && y2Source >= y1Target);
	}
}

static void ItemTailGrid_Begin(const CPythonTextTail::TTextTailList& rkList)
{
	s_itemTails.assign(rkList.begin(), rkList.end());
	s_itemBins.resize(s_itemTails.size());
	// Keep cell vectors' capacity between frames; drop the map if it grew large.
	if (s_itemCells.size() > 8192)
		s_itemCells.clear();
	else
		for (std::unordered_map<long long, std::vector<int> >::iterator it = s_itemCells.begin(); it != s_itemCells.end(); ++it)
			it->second.clear();
	s_itemBig.clear();
	for (size_t i = 0; i < s_itemTails.size(); ++i)
	{
		s_itemBins[i] = ItemTailComputeBin(s_itemTails[i]);
		// Indices are added in ascending order -> push_back keeps vectors sorted.
		const SItemTailBin& b = s_itemBins[i];
		if (b.big)
			s_itemBig.push_back((int)i);
		else
			for (int cy = b.cy1; cy <= b.cy2; ++cy)
				for (int cx = b.cx1; cx <= b.cx2; ++cx)
					s_itemCells[ItemTailCellKey(cx, cy)].push_back((int)i);
	}
}

static size_t ItemTailGrid_Count()
{
	return s_itemTails.size();
}

static CPythonTextTail::TTextTail* ItemTailGrid_At(size_t i)
{
	return s_itemTails[i];
}

// Minimum list index j != iIns with isIn(tail[iIns], tail[j]); -1 if none.
static int ItemTailGrid_FirstOverlap(size_t iIns)
{
	const TItemTail* pIns = s_itemTails[iIns];
	const int self = (int)iIns;
	const SItemTailBin b = ItemTailComputeBin(pIns);
	int best = INT_MAX;

	if (b.big)
	{
		// Unbinnable source: exact linear scan in list order (original behaviour).
		for (size_t j = 0; j < s_itemTails.size(); ++j)
		{
			if ((int)j == self)
				continue;
			if (ItemTailIsIn(pIns, s_itemTails[j]))
				return (int)j;
		}
		return -1;
	}

	for (int cy = b.cy1; cy <= b.cy2; ++cy)
		for (int cx = b.cx1; cx <= b.cx2; ++cx)
		{
			std::unordered_map<long long, std::vector<int> >::const_iterator it = s_itemCells.find(ItemTailCellKey(cx, cy));
			if (it == s_itemCells.end())
				continue;
			const std::vector<int>& v = it->second;
			for (size_t k = 0; k < v.size(); ++k)
			{
				const int j = v[k];
				if (j >= best)
					break;
				if (j == self)
					continue;
				if (ItemTailIsIn(pIns, s_itemTails[j]))
				{
					best = j;
					break;
				}
			}
		}
	for (size_t k = 0; k < s_itemBig.size(); ++k)
	{
		const int j = s_itemBig[k];
		if (j >= best)
			break;
		if (j == self)
			continue;
		if (ItemTailIsIn(pIns, s_itemTails[j]))
		{
			best = j;
			break;
		}
	}
	return best == INT_MAX ? -1 : best;
}

// Tail iIns moved (y changed): move its grid entries to the new rect.
static void ItemTailGrid_Rebin(size_t iIns)
{
	ItemTailBinRemove((int)iIns);
	s_itemBins[iIns] = ItemTailComputeBin(s_itemTails[iIns]);
	ItemTailBinAdd((int)iIns);
}
#endif

void CPythonTextTail::ArrangeTextTail()
{
	GFXPERF_SCOPE(GFXPERF_TEXTTAIL); // v107 measurement only
	// Must be scoped in C++: Python only wraps this when RenderProfile is running,
	// otherwise Arrange cost was wrongly billed to PROF_UI_WINDOWS / OVERLAY_CPU_UI.
	PROFILE_SCOPE(PROF_TEXTTAILS_ARRANGE);

	// Nothing to layout (names hidden and no pick/target/item tails).
	if (m_CharacterTextTailList.empty() && m_ItemTextTailList.empty())
		return;

	TTextTailList::iterator itor;
	TTextTailList::iterator itorCompare;

	DWORD dwTime = CTimer::Instance().GetCurrentMillisecond();

#ifdef ENABLE_MOB_STACK_NAME
	if (m_bNamesVisible || !m_CharacterTextTailList.empty())
		RefreshMobNameStacks();
#endif

#if defined(ATH64_ITEMTAIL_GRID_ARRANGE) && ATH64_ITEMTAIL_GRID_ARRANGE
	// v109: same layout as the original O(20*N^2) scan, found through a screen
	// grid. For each tail (list order) the original moves it below the FIRST
	// overlapping tail in list order and restarts, at most 20 times. Here the
	// grid only supplies candidates; the winner is the minimum list index among
	// candidates for which isIn() (same function, same floats) is true, so the
	// resulting x/y are bit-identical. Tails that cannot be binned (non-finite or
	// huge rects) are always candidates.
	ItemTailGrid_Begin(m_ItemTextTailList);
	for (size_t iIns = 0; iIns < ItemTailGrid_Count(); ++iIns)
	{
		TTextTail * pInsertTextTail = ItemTailGrid_At(iIns);

		int yTemp = 5;
		int LimitCount = 0;
		const float yBefore = pInsertTextTail->y;

		while (LimitCount < 20)
		{
			const int j = ItemTailGrid_FirstOverlap(iIns);
			if (j < 0)
				break;
			TTextTail * pCompareTextTail = ItemTailGrid_At((size_t)j);
			pInsertTextTail->y = (pCompareTextTail->y + pCompareTextTail->yEnd + yTemp);
			++LimitCount;
		}
		if (pInsertTextTail->y != yBefore)
			ItemTailGrid_Rebin(iIns);
#else
	for (itor = m_ItemTextTailList.begin(); itor != m_ItemTextTailList.end(); ++itor)
	{
		TTextTail * pInsertTextTail = *itor;

		int yTemp = 5;
		int LimitCount = 0;

		for (itorCompare = m_ItemTextTailList.begin(); itorCompare != m_ItemTextTailList.end();)
		{
			TTextTail * pCompareTextTail = *itorCompare;

			if (*itorCompare == *itor)
			{
				++itorCompare;
				continue;
			}

			if (LimitCount >= 20)
				break;

			if (isIn(pInsertTextTail, pCompareTextTail))
			{
				pInsertTextTail->y = (pCompareTextTail->y + pCompareTextTail->yEnd + yTemp);

				itorCompare = m_ItemTextTailList.begin();
				++LimitCount;
				continue;
			}

			++itorCompare;
		}
#endif


		if (pInsertTextTail->pOwnerTextInstance)
		{
			pInsertTextTail->pOwnerTextInstance->SetPosition(pInsertTextTail->x, pInsertTextTail->y, pInsertTextTail->z);
			pInsertTextTail->pOwnerTextInstance->Update();

			pInsertTextTail->pTextInstance->SetColor(pInsertTextTail->Color.r, pInsertTextTail->Color.g, pInsertTextTail->Color.b);
			pInsertTextTail->pTextInstance->SetPosition(pInsertTextTail->x, pInsertTextTail->y + 15.0f, pInsertTextTail->z);
			pInsertTextTail->pTextInstance->Update();

		}
		else
		{
			pInsertTextTail->pTextInstance->SetColor(pInsertTextTail->Color.r, pInsertTextTail->Color.g, pInsertTextTail->Color.b);
			pInsertTextTail->pTextInstance->SetPosition(pInsertTextTail->x, pInsertTextTail->y, pInsertTextTail->z);
			pInsertTextTail->pTextInstance->Update();

		}
	}

	// One-shot after removing crowd name-only LOD — force full guild/title/lv layout.
	static bool s_forceFullTextTailArrange = true;
	if (s_forceFullTextTailArrange)
	{
		for (itor = m_CharacterTextTailList.begin(); itor != m_CharacterTextTailList.end(); ++itor)
		{
			(*itor)->bArrangeValid = false;
			(*itor)->bChromeLayoutValid = false;
		}
		s_forceFullTextTailArrange = false;
	}

	for (itor = m_CharacterTextTailList.begin(); itor != m_CharacterTextTailList.end(); ++itor)
	{
		TTextTail * pTextTail = *itor;

		if ((pTextTail->bIsStone || pTextTail->bIsEnemy || pTextTail->bIsPC) && !pTextTail->bStoneNameActive)
			continue;

		// Off-screen projection sentinel — no layout math.
		if (!IsTextTailScreenPosValid(pTextTail->x, pTextTail->y))
			continue;

#ifdef ENABLE_MOB_STACK_NAME
		{
			const auto itLeader = m_kMemberToLeaderMap.find(pTextTail);
			if (itLeader != m_kMemberToLeaderMap.end() && itLeader->second != pTextTail)
				continue;
		}
#endif

		// Same pixel — nothing to do.
		if (pTextTail->bArrangeValid
			&& pTextTail->x == pTextTail->xArranged
			&& pTextTail->y == pTextTail->yArranged
			&& pTextTail->z == pTextTail->zArranged)
		{
			continue;
		}

		// Chrome laid out once: pure delta after. Re-full if heart drifted (sky hearts).
		if (pTextTail->bArrangeValid && pTextTail->bChromeLayoutValid
			&& pTextTail->pTextInstance)
		{
			bool bNeedFull = false;
			// GM RGB color updates in UpdateTextTail — no full Arrange every frame.
#ifdef ENABLE_GAME_STATISTICS
			if (pTextTail->pRankingNamePlateInstance && pTextTail->bRankingTitlePlace > 0
				&& (((ELTimer_GetFrameMSec() / 33u) + pTextTail->dwVirtualID) & 15u) == 0u)
				bNeedFull = true;
#endif
#ifdef ENABLE_PLAYTIME_ICON
			// Heart never placed / sky drift — recover sparsely (Nameplates was 4ms+).
			if (!bNeedFull && pTextTail->pPlayTimeInstance)
			{
				const float hy = pTextTail->pPlayTimeInstance->GetPositionY();
				const float hx = pTextTail->pPlayTimeInstance->GetPositionX();
				const float expectY = pTextTail->y - 12.0f;
				const bool bBad = (hx <= 1.0f && hy <= 1.0f && hy >= -1.0f)
					|| (fabsf(hy - expectY) > 40.0f);
				if (bBad && (((ELTimer_GetFrameMSec() / 33u) + pTextTail->dwVirtualID) & 15u) == 0u)
					bNeedFull = true;
			}
#endif
			if (!bNeedFull)
			{
				TextTail_ShiftChromeByDelta(pTextTail,
					pTextTail->x - pTextTail->xArranged,
					pTextTail->y - pTextTail->yArranged);
				continue;
			}
		}

#ifdef ENABLE_DEBUG_OVERLAY
		CInstanceBase* pArrInst = CPythonCharacterManager::Instance().GetInstancePtr(pTextTail->dwVirtualID);
		const bool bArrStone = (CMetinTraceDebug::Instance().IsEnabled() && pArrInst && pArrInst->IsStone());
		CMetinTraceCostScope _mtArr(bArrStone ? pTextTail->dwVirtualID : 0, CMetinTraceDebug::COST_CPU_TEXT_ARRANGE);
		int iArrParts = 0;
#endif

		float fxAdd = 0.0f;
#ifdef RGB_ANIMATED_NAME
		float guildOffset = 0.0f;
		float guildXPosition = 0.0f;
#endif
		#if defined(__BL_BATTLE_ROYALE__)
		float fyAdd = 5.0f;
#endif

		// Mark ��ġ ������Ʈ
		CGraphicMarkInstance * pMarkInstance = pTextTail->pMarkInstance;
		CGraphicTextInstance * pGuildNameInstance = pTextTail->pGuildNameTextInstance;
#if defined(WJ_COMBAT_ZONE)
		CGraphicImageInstance * pCombatZoneRank = pTextTail->pCombatZoneRankInstance;
#endif
#ifdef ENABLE_MULTILANGUAGE_SYSTEM	
		CGraphicImageInstance * pLang = pTextTail->pLanguageInstance;
#endif
#ifdef ENABLE_PLAYTIME_ICON
		CGraphicImageInstance * pPlayTime = pTextTail->pPlayTimeInstance;
#endif
#ifdef __ARENA_LEAGUE__
		CGraphicTextInstance * pDivisionTitle = pTextTail->pArenaLeagueDivisionTitleInstance;
		float fDivisionTitleOffset = pDivisionTitle ? 7.0f : 0.0f;  // Extra offset when division title exists
#endif
#ifdef __ACHIEVEMENT__
		CGraphicTextInstance * pAchievementTitle = pTextTail->pAchievementTitleTextInstance;
		float fAchievementTitleOffset = pAchievementTitle ? 12.0f : 0.0f;
#endif
#if defined(__ARENA_LEAGUE__) && defined(__ACHIEVEMENT__)
		const float fExtraTitleOffset = fDivisionTitleOffset + fAchievementTitleOffset;
#elif defined(__ARENA_LEAGUE__)
		const float fExtraTitleOffset = fDivisionTitleOffset;
#elif defined(__ACHIEVEMENT__)
		const float fExtraTitleOffset = fAchievementTitleOffset;
#else
		const float fExtraTitleOffset = 0.0f;
#endif
		if (pMarkInstance && pGuildNameInstance)
		{
			int iWidth, iHeight;
			int iImageHalfSize = pMarkInstance->GetWidth()/2 + c_fxMarkPosition;
			pGuildNameInstance->GetTextSize(&iWidth, &iHeight);

#ifdef RGB_ANIMATED_NAME
			// GM guild name animation (left-right movement)
			CInstanceBase* pGuildInstance = CPythonCharacterManager::Instance().GetInstancePtr(pTextTail->dwVirtualID);
			if (pGuildInstance && pGuildInstance->IsGameMaster())
			{
				DWORD currentTime = CTimer::Instance().GetCurrentMillisecond();
				float animTime = (currentTime % 2000) / 2000.0f;
				guildOffset = -20.0f * (0.5f + 0.5f * sinf(2.0f * 3.14159f * animTime));
			}
#endif

#if defined(__ARENA_LEAGUE__) || defined(__ACHIEVEMENT__)
#ifdef RGB_ANIMATED_NAME
			pMarkInstance->SetPosition(pTextTail->x - iWidth/2 - iImageHalfSize + guildOffset, pTextTail->y - c_fyMarkPosition - fExtraTitleOffset);
			pGuildNameInstance->SetPosition(pTextTail->x + iImageHalfSize + guildOffset, pTextTail->y - c_fyGuildNamePosition - fExtraTitleOffset, pTextTail->z);
#else
			pMarkInstance->SetPosition(pTextTail->x - iWidth/2 - iImageHalfSize, pTextTail->y - c_fyMarkPosition - fExtraTitleOffset);
			pGuildNameInstance->SetPosition(pTextTail->x + iImageHalfSize, pTextTail->y - c_fyGuildNamePosition - fExtraTitleOffset, pTextTail->z);
#endif
#else
#ifdef RGB_ANIMATED_NAME
			pMarkInstance->SetPosition(pTextTail->x - iWidth/2 - iImageHalfSize + guildOffset, pTextTail->y - c_fyMarkPosition);
			pGuildNameInstance->SetPosition(pTextTail->x + iImageHalfSize + guildOffset, pTextTail->y - c_fyGuildNamePosition, pTextTail->z);
#else
			pMarkInstance->SetPosition(pTextTail->x - iWidth/2 - iImageHalfSize, pTextTail->y - c_fyMarkPosition);
			pGuildNameInstance->SetPosition(pTextTail->x + iImageHalfSize, pTextTail->y - c_fyGuildNamePosition, pTextTail->z);
#endif
#endif
			pGuildNameInstance->Update();
			#if defined(__BL_BATTLE_ROYALE__)
			fyAdd += 15.0f;
#endif
		}

#ifdef __ARENA_LEAGUE__
		// Arena League Division Title positioning (between name and guild name)
		if (pDivisionTitle)
		{
			float fDivisionTitleY;
			if (pGuildNameInstance)
			{
				// Position between name and guild name (guild is at y - 15, name is at y, so put it at y - 7)
				fDivisionTitleY = pTextTail->y - 12.0f;
			}
			else
			{
				// Position above name if no guild
				fDivisionTitleY = pTextTail->y - 12.0f;
			}
			pDivisionTitle->SetPosition(pTextTail->x, fDivisionTitleY, pTextTail->z);
			pDivisionTitle->Update();
		}
#endif

#ifdef __ACHIEVEMENT__
		if (pAchievementTitle)
		{
			float fAchievementTitleY = pTextTail->y - 12.0f;
#ifdef __ARENA_LEAGUE__
			if (pDivisionTitle)
				fAchievementTitleY -= 12.0f;
#endif
			pAchievementTitle->SetPosition(pTextTail->x, fAchievementTitleY, pTextTail->z);
			pAchievementTitle->Update();
		}
#endif

#ifdef ENABLE_GAME_STATISTICS
		if (pTextTail->pRankingNamePlateInstance && pTextTail->bRankingTitlePlace > 0)
		{
			const DWORD dwNow = ELTimer_GetMSec();
			if (dwNow >= pTextTail->dwRankingSpriteTime)
			{
				pTextTail->bRankingSpriteFrame = (pTextTail->bRankingSpriteFrame + 1) % 36;
				pTextTail->dwRankingSpriteTime = dwNow + 50;

				char szSprite[128];
				_snprintf(szSprite, sizeof(szSprite),
					"d:/ymir work/ui/game/title/titles/sprites_%d/%02d.sub",
					1000 + (pTextTail->bRankingTitlePlace - 1),
					pTextTail->bRankingSpriteFrame);

				CResource* pResource = CResourceManager::Instance().GetResourcePointer(szSprite);
				if (pResource && pResource->IsType(CGraphicImage::Type()))
					pTextTail->pRankingNamePlateInstance->SetImagePointer(static_cast<CGraphicImage*>(pResource));
			}

			// Origins layout: sprites animation + title_cat_N.png bar + text inside the bar.
			const float fPlateScale = 2.0f;
			pTextTail->pRankingNamePlateInstance->SetScale(fPlateScale, fPlateScale);
			const float fPlateW = pTextTail->pRankingNamePlateInstance->GetWidth() * fPlateScale;
			const float fPlateH = pTextTail->pRankingNamePlateInstance->GetHeight() * fPlateScale;
			float fPlateY = pTextTail->y - fPlateH - 18.0f - fExtraTitleOffset;
			pTextTail->pRankingNamePlateInstance->SetPosition(pTextTail->x - fPlateW * 0.5f, fPlateY);

			float fBarCenterY = fPlateY + fPlateH * 0.62f;
			if (pTextTail->pRankingNamePlateBgInstance)
			{
				const float fBgScale = 1.0f;
				pTextTail->pRankingNamePlateBgInstance->SetScale(fBgScale, fBgScale);
				const float fBgW = pTextTail->pRankingNamePlateBgInstance->GetWidth() * fBgScale;
				const float fBgH = pTextTail->pRankingNamePlateBgInstance->GetHeight() * fBgScale;
				const float fBgY = fBarCenterY - fBgH * 0.5f;
				pTextTail->pRankingNamePlateBgInstance->SetPosition(pTextTail->x - fBgW * 0.5f, fBgY);
				fBarCenterY = fBgY + fBgH * 0.5f;
			}

			if (pTextTail->pRankingNamePlateTextInstance)
			{
				pTextTail->pRankingNamePlateTextInstance->SetPosition(
					pTextTail->x,
					fBarCenterY,
					pTextTail->z);
				pTextTail->pRankingNamePlateTextInstance->Update();
			}
		}
#endif

		int iNameWidth, iNameHeight;
		pTextTail->pTextInstance->GetTextSize(&iNameWidth, &iNameHeight);

		float fPlaytimeTitleShift = 0.0f;
		float fPlaytimeIconX = -1.0f;
		float fPlaytimeIconW = 0.0f;
		float fPlaytimeTitleAnchorX = 0.0f;
		bool bPlaytimeBetweenLevelTitle = false;
		bool bPlaytimeUseTitleAnchor = false;
		float fPlaytimeIconY = SnapTextTailCoord(pTextTail->y - 10.0f);
#ifdef ENABLE_PLAYTIME_ICON
		if (pPlayTime)
		{
			const float fGap = 7.0f;
			const float fIconW = GetPlaytimeIconWidth(pPlayTime);
			const float nameLeft = pTextTail->x - (iNameWidth / 2.0f);
			const float fxAddForPlaytime = pTextTail->pTitleTextInstance ? 8.0f : 4.0f;

			CGraphicTextInstance* pLevelForIcon = pTextTail->pLevelTextInstance;
			CGraphicTextInstance* pTitleForIcon = pTextTail->pTitleTextInstance;

			if (pLevelForIcon && pTitleForIcon)
			{
				int iTitleWidth = 0, iTitleHeight = 0;
				int iLevelWidth = 0, iLevelHeight = 0;
				pTitleForIcon->GetTextSize(&iTitleWidth, &iTitleHeight);
				pLevelForIcon->GetTextSize(&iLevelWidth, &iLevelHeight);

				fPlaytimeIconY = SnapTextTailCoord(pTextTail->y - 12.0f);

				if (LocaleService_IsEUROPE())
				{
					if (GetDefaultCodePage() == CP_ARABIC)
					{
						const float levelAnchorX = nameLeft - (float)iTitleWidth - (float)iLevelWidth - 8.0f;
						fPlaytimeIconX = SnapTextTailCoord(levelAnchorX + fGap);
						const float iconRightX = fPlaytimeIconX + fIconW;
						fPlaytimeTitleAnchorX = SnapTextTailCoord(iconRightX + fGap + (float)iTitleWidth);
						fPlaytimeTitleShift = fPlaytimeTitleAnchorX - (nameLeft - (float)iTitleWidth - 4.0f);
					}
					else
					{
						// EU: SetPosition = marginea dreapta (RIGHT align).
						const float levelAnchorX = nameLeft - (float)iTitleWidth;
						const float levelVisualRight = levelAnchorX - 8.0f;
						fPlaytimeIconX = SnapTextTailCoord(levelVisualRight + fGap);
						const float iconRightX = fPlaytimeIconX + fIconW;
						fPlaytimeTitleAnchorX = SnapTextTailCoord(iconRightX + fGap + (float)iTitleWidth);
						fPlaytimeTitleShift = fPlaytimeTitleAnchorX - nameLeft;
						bPlaytimeUseTitleAnchor = true;
					}
				}
				else
				{
					const float levelAnchorX = nameLeft - fxAddForPlaytime - (float)iTitleWidth;
					const float titleCenterX = nameLeft - fxAddForPlaytime;
					const float slotCenterX = (levelAnchorX + titleCenterX) * 0.5f;
					fPlaytimeIconX = SnapTextTailCoord(slotCenterX - (fIconW * 0.5f));
					const float iconRightX = fPlaytimeIconX + fIconW;
					fPlaytimeTitleShift = (iconRightX + fGap + ((float)iTitleWidth * 0.5f)) - titleCenterX;
				}

				fPlaytimeIconW = fIconW;
				bPlaytimeBetweenLevelTitle = true;
			}
			else if (pLevelForIcon)
			{
				int iLevelWidth = 0, iLevelHeight = 0;
				pLevelForIcon->GetTextSize(&iLevelWidth, &iLevelHeight);

				if (LocaleService_IsEUROPE())
				{
					if (GetDefaultCodePage() == CP_ARABIC)
					{
						const float levelAnchorX = nameLeft - (float)iLevelWidth - 4.0f;
						fPlaytimeIconX = SnapTextTailCoord(levelAnchorX + fGap);
					}
					else
					{
						const float levelAnchorX = nameLeft;
						fPlaytimeIconX = SnapTextTailCoord(levelAnchorX + fGap);
					}
				}
				else
				{
					const float levelAnchorX = nameLeft - fxAddForPlaytime;
					fPlaytimeIconX = SnapTextTailCoord(levelAnchorX + fGap);
				}

				fPlaytimeIconW = fIconW;
				fPlaytimeTitleShift = fIconW + fGap;
			}
			else
			{
				// Lv/title not ready yet — still pin to name (else heart stays 0,0 → sky).
				fPlaytimeIconX = SnapTextTailCoord(nameLeft - fIconW - fGap);
				fPlaytimeIconY = SnapTextTailCoord(pTextTail->y - 12.0f);
				fPlaytimeIconW = fIconW;
			}
		}
#endif
#if defined(__BL_BATTLE_ROYALE__)
		if (pTextTail->pBattleRoyaleCrownImageInstance)
		{
			float fX = pTextTail->x - pTextTail->pBattleRoyaleCrownImageInstance->GetWidth() / 2;
			float Fy = pTextTail->y - pTextTail->pBattleRoyaleCrownImageInstance->GetHeight() - fyAdd;
			pTextTail->pBattleRoyaleCrownImageInstance->SetPosition(fX, Fy);
		}
#endif
#if defined(WJ_COMBAT_ZONE)
		if (pCombatZoneRank)
		{
		#if defined(__NEW_TITLE__) || defined(ENABLE_TITLE_SYSTEM)
			if (pGuildNameInstance && pMrVegaS_Titan2)
			{
				pCombatZoneRank->SetPosition (pTextTail->x - pCombatZoneRank->GetWidth()/2, pTextTail->y - (c_fyMarkPosition * 4) + 3.0f);
			}
			else if (pGuildNameInstance && !pMrVegaS_Titan2)
			{
				pCombatZoneRank->SetPosition (pTextTail->x - pCombatZoneRank->GetWidth()/2, pTextTail->y - (c_fyMarkPosition * 4) + 15.0f);
			}
			else if (pMrVegaS_Titan2 && !pGuildNameInstance)
			{
				pCombatZoneRank->SetPosition (pTextTail->x - pCombatZoneRank->GetWidth()/2, pTextTail->y - (c_fyMarkPosition * 4) + 15.0f);
			}
			else
			{
				pCombatZoneRank->SetPosition (pTextTail->x - pCombatZoneRank->GetWidth()/2, pTextTail->y - (c_fyMarkPosition * 4) + 30.0f);
			}
		#else
			if (pGuildNameInstance)
			{
				pCombatZoneRank->SetPosition (pTextTail->x - pCombatZoneRank->GetWidth()/2, pTextTail->y - (c_fyMarkPosition * 4) + 15.0f);
			}
			else
			{
				pCombatZoneRank->SetPosition (pTextTail->x - pCombatZoneRank->GetWidth()/2, pTextTail->y - (c_fyMarkPosition * 4) + 30.0f);
			}
		#endif
		}
#endif
		// Title ��ġ ������Ʈ
		CGraphicTextInstance * pTitle = pTextTail->pTitleTextInstance;
		if (pTitle)
		{
			int iTitleWidth, iTitleHeight;
			pTitle->GetTextSize(&iTitleWidth, &iTitleHeight);

			fxAdd = 8.0f;

#ifdef ENABLE_PLAYTIME_ICON
			if (bPlaytimeBetweenLevelTitle && fPlaytimeIconX >= 0.0f)
			{
				if (bPlaytimeUseTitleAnchor || (LocaleService_IsEUROPE() && GetDefaultCodePage() == CP_ARABIC))
				{
					pTitle->SetPosition(SnapTextTailCoord(fPlaytimeTitleAnchorX), pTextTail->y, pTextTail->z);
				}
				else if (LocaleService_IsEUROPE())
				{
					pTitle->SetPosition(SnapTextTailCoord(pTextTail->x - (iNameWidth / 2) + fPlaytimeTitleShift), pTextTail->y, pTextTail->z);
				}
				else
				{
					pTitle->SetPosition(SnapTextTailCoord(pTextTail->x - (iNameWidth / 2) - fxAdd + fPlaytimeTitleShift), pTextTail->y, pTextTail->z);
				}
			}
			else
#endif
			{
				if (LocaleService_IsEUROPE()) // ���Ͼ�� ��Ī�� ��� ��������
				{
					if( GetDefaultCodePage() == CP_ARABIC )
					{
						pTitle->SetPosition(pTextTail->x - (iNameWidth / 2) - iTitleWidth - 4.0f + fPlaytimeTitleShift, pTextTail->y, pTextTail->z);
					}
					else
					{
						pTitle->SetPosition(pTextTail->x - (iNameWidth / 2) + fPlaytimeTitleShift, pTextTail->y, pTextTail->z);
					}
				}
				else
				{
					pTitle->SetPosition(pTextTail->x - (iNameWidth / 2) - fxAdd + fPlaytimeTitleShift, pTextTail->y, pTextTail->z);
				}
			}
			pTitle->Update();

			// Level ��ġ ������Ʈ
			CGraphicTextInstance * pLevel = pTextTail->pLevelTextInstance;
			if (pLevel)
			{
				int iLevelWidth, iLevelHeight;
				pLevel->GetTextSize(&iLevelWidth, &iLevelHeight);

				if (LocaleService_IsEUROPE()) // ���Ͼ�� ��Ī�� ��� ��������
				{
					if( GetDefaultCodePage() == CP_ARABIC )
					{
						pLevel->SetPosition(pTextTail->x - (iNameWidth / 2) - iLevelWidth - iTitleWidth - 8.0f, pTextTail->y, pTextTail->z);
					}
					else
					{
						pLevel->SetPosition(pTextTail->x - (iNameWidth / 2) - iTitleWidth, pTextTail->y, pTextTail->z);
					}
				}
				else
				{
					pLevel->SetPosition(pTextTail->x - (iNameWidth / 2) - fxAdd - iTitleWidth, pTextTail->y, pTextTail->z);
				}

				pLevel->Update();
			}
		}
		else
		{
			fxAdd = 4.0f;

			// Level ��ġ ������Ʈ
			CGraphicTextInstance * pLevel = pTextTail->pLevelTextInstance;
			if (pLevel)
			{
				int iLevelWidth, iLevelHeight;
				pLevel->GetTextSize(&iLevelWidth, &iLevelHeight);

				if (LocaleService_IsEUROPE()) // ���Ͼ�� ��Ī�� ��� ��������
				{
					if( GetDefaultCodePage() == CP_ARABIC )
					{
						pLevel->SetPosition(pTextTail->x - (iNameWidth / 2) - iLevelWidth - 4.0f, pTextTail->y, pTextTail->z);
					}
					else
					{
						pLevel->SetPosition(pTextTail->x - (iNameWidth / 2), pTextTail->y, pTextTail->z);
					}
				}
				else
				{
					pLevel->SetPosition(pTextTail->x - (iNameWidth / 2) - fxAdd, pTextTail->y, pTextTail->z);
				}

				pLevel->Update();
			}
		}

#ifdef RGB_ANIMATED_NAME
		// GM name animation (right movement)
		CInstanceBase* pNameInstance = CPythonCharacterManager::Instance().GetInstancePtr(pTextTail->dwVirtualID);
		float nameOffset = 0.0f;
		if (pNameInstance && pNameInstance->IsGameMaster())
		{
			DWORD currentTime = CTimer::Instance().GetCurrentMillisecond();
			float animTime = (currentTime % 2000) / 2000.0f;
			nameOffset = 20.0f * (0.5f + 0.5f * sinf(2.0f * 3.14159f * animTime));
		}
		pTextTail->pTextInstance->SetColor(pTextTail->Color.r, pTextTail->Color.g, pTextTail->Color.b);
		pTextTail->pTextInstance->SetPosition(SnapTextTailCoord(pTextTail->x + fxAdd + fPlaytimeTitleShift + nameOffset), pTextTail->y, pTextTail->z);
		pTextTail->pTextInstance->Update();
#else
		pTextTail->pTextInstance->SetColor(pTextTail->Color.r, pTextTail->Color.g, pTextTail->Color.b);
		pTextTail->pTextInstance->SetPosition(SnapTextTailCoord(pTextTail->x + fxAdd + fPlaytimeTitleShift), pTextTail->y, pTextTail->z);
		pTextTail->pTextInstance->Update();
#endif

#ifdef ENABLE_AFK_SYSTEM
		{
			CInstanceBase* pAfkInst = CPythonCharacterManager::Instance().GetInstancePtr(pTextTail->dwVirtualID);
			const bool bAfk = (pAfkInst && pAfkInst->IsAfk());
			if (bAfk && !pTextTail->pAfkTextInstance)
				AttachAfk(pTextTail->dwVirtualID);
			else if (!bAfk && pTextTail->pAfkTextInstance)
				DetachAfk(pTextTail->dwVirtualID);

			if (pTextTail->pAfkTextInstance)
			{
				int iNameH = 14;
				if (pTextTail->pTextInstance)
				{
					int iNameW = 0;
					pTextTail->pTextInstance->GetTextSize(&iNameW, &iNameH);
					if (iNameH < 12)
						iNameH = 14;
				}
				// Bottom-aligned: the position is the baseline, so step a full line
				// under the name instead of overlapping it.
				pTextTail->pAfkTextInstance->SetPosition(
					pTextTail->x,
					pTextTail->y + static_cast<float>(iNameH) + 2.0f,
					pTextTail->z);
				pTextTail->pAfkTextInstance->Update();
			}
		}
#endif

#ifdef __ARENA_LEAGUE__
		// Arena League Division icon positioning (before language flag)
		CGraphicImageInstance * pDivision = pTextTail->pArenaLeagueDivisionInstance;
		if (pDivision)
		{
			CGraphicTextInstance * pLevel = pTextTail->pLevelTextInstance;
			
			if (pLevel)
			{
				int iLevelWidth, iLevelHeight;
				pLevel->GetTextSize(&iLevelWidth, &iLevelHeight);

				if (pTitle)
				{
					int iTitleWidth, iTitleHeight;
					pTitle->GetTextSize(&iTitleWidth, &iTitleHeight);
					pDivision->SetPosition(pTextTail->x - (iNameWidth / 2) - 8.0f - iTitleWidth - iLevelWidth - pDivision->GetWidth() - 2.0f, pTextTail->y - 14);
				}
				else
				{
					pDivision->SetPosition(pTextTail->x - (iNameWidth / 2) - 4.0f - iLevelWidth - pDivision->GetWidth() - 2.0f, pTextTail->y - 14);
				}
			}
			else
			{
				// No level, position based on title or just name
				if (pTitle)
				{
					int iTitleWidth, iTitleHeight;
					pTitle->GetTextSize(&iTitleWidth, &iTitleHeight);
					pDivision->SetPosition(pTextTail->x - (iNameWidth / 2) - 8.0f - iTitleWidth - pDivision->GetWidth() - 2.0f, pTextTail->y - 14);
				}
				else
				{
					pDivision->SetPosition(pTextTail->x - (iNameWidth / 2) - 4.0f - pDivision->GetWidth() - 2.0f, pTextTail->y - 14);
				}
			}
		}
#endif

#ifdef ENABLE_MULTILANGUAGE_SYSTEM
		if (pLang)
		{
			CGraphicTextInstance * pLevel = pTextTail->pLevelTextInstance;
#ifdef __ARENA_LEAGUE__
			CGraphicImageInstance * pDivision = pTextTail->pArenaLeagueDivisionInstance;
			float fDivisionOffset = pDivision ? (pDivision->GetWidth() + 8.0f) : 0.0f;
#else
			float fDivisionOffset = 0.0f;
#endif
			
			if (pLevel)
			{
				int iLevelWidth, iLevelHeight;
				pLevel->GetTextSize(&iLevelWidth, &iLevelHeight);

				if (pTitle)
				{
					int iTitleWidth, iTitleHeight;
					pTitle->GetTextSize (&iTitleWidth, &iTitleHeight);
					pLang->SetPosition (pTextTail->x - (iNameWidth / 2) - 8.0f - iTitleWidth - iLevelWidth - fDivisionOffset - pLang->GetWidth() - 1.0f, pTextTail->y - 10);
				}
				if (!pTitle)
				{
					pLang->SetPosition (pTextTail->x - (iNameWidth / 2) - 4.0f - iLevelWidth - fDivisionOffset - pLang->GetWidth() - 1.0f, pTextTail->y - 10);
				}
			}
		}
#endif
#ifdef ENABLE_PLAYTIME_ICON
		if (pPlayTime && fPlaytimeIconX >= 0.0f)
			pPlayTime->SetPosition(fPlaytimeIconX, fPlaytimeIconY);
#endif

#ifdef ENABLE_LEGENDARY_METIN_STONE
		{
			std::map<DWORD, DWORD>::iterator itTimer = m_StoneTimerMap.find(pTextTail->dwVirtualID);
			if (itTimer != m_StoneTimerMap.end() && itTimer->second > 0)
			{
				time_t dwNow = CPythonApplication::Instance().GetServerTimeStamp();
				int iRemain = (int)(itTimer->second - dwNow);
				if (iRemain < 0)
					iRemain = 0;

				int iHour = iRemain / 3600;
				int iMin = (iRemain % 3600) / 60;
				int iSec = iRemain % 60;

				CInstanceBase* pInstOre = CPythonCharacterManager::Instance().GetInstancePtr(pTextTail->dwVirtualID);
#ifdef ENABLE_ORE_SELF_DESTROY_TIMER
				const bool bOreTimer = (pInstOre && pInstOre->IsResource() &&
					pInstOre->GetVirtualNumber() >= 20047 && pInstOre->GetVirtualNumber() <= 20059);
#else
				const bool bOreTimer = false;
#endif

				// Create timer text instance if needed
				if (!pTextTail->pTimerTextInstance)
				{
					pTextTail->pTimerTextInstance = CGraphicTextInstance::New();
					pTextTail->pTimerTextInstance->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_CENTER);
					pTextTail->pTimerTextInstance->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_TOP);
					pTextTail->pTimerTextInstance->SetOutline(true);
					pTextTail->pTimerTextInstance->SetOutLineColor(0.0f, 0.0f, 0.0f, 1.0f);
				}

				{
					static CGraphicText* s_pBoldFont = NULL;
					if (!s_pBoldFont)
						s_pBoldFont = static_cast<CGraphicText*>(CResourceManager::Instance().GetResourcePointer("Tahoma:16b.fnt"));

					if (bOreTimer)
						pTextTail->pTimerTextInstance->SetTextPointer(ms_pFont); // same font as ore name
					else
						pTextTail->pTimerTextInstance->SetTextPointer(s_pBoldFont ? s_pBoldFont : ms_pFont);
				}

				char szTimer[64];
				if (bOreTimer)
				{
					// Origins style under name: "1 min. 53 sec."
					if (iMin > 0)
						snprintf(szTimer, sizeof(szTimer), "%d min. %d sec.", iMin, iSec);
					else
						snprintf(szTimer, sizeof(szTimer), "%d sec.", iSec);

					pTextTail->pTimerTextInstance->SetColor(1.0f, 1.0f, 1.0f);
					// Exact under name (0px gap), same x/z as name so it does not drift with distance.
					pTextTail->pTimerTextInstance->SetPosition(
						pTextTail->x + fxAdd,
						pTextTail->y + (float)iNameHeight,
						pTextTail->z);
				}
				else
				{
					if (iHour > 0)
						snprintf(szTimer, sizeof(szTimer), "[ %dh %02dm %02ds ]", iHour, iMin, iSec);
					else
						snprintf(szTimer, sizeof(szTimer), "[ %02d:%02d ]", iMin, iSec);

					if (iRemain <= 60)
						pTextTail->pTimerTextInstance->SetColor(1.0f, 0.2f, 0.2f);
					else if (iRemain <= 300)
						pTextTail->pTimerTextInstance->SetColor(1.0f, 0.5f, 0.0f);
					else
						pTextTail->pTimerTextInstance->SetColor(1.0f, 0.84f, 0.0f);

					pTextTail->pTimerTextInstance->SetPosition(pTextTail->x, pTextTail->y - 30.0f, pTextTail->z);
				}

				pTextTail->pTimerTextInstance->SetValue(szTimer);
				pTextTail->pTimerTextInstance->Update();
			}
		}
#endif
#ifdef ENABLE_DEBUG_OVERLAY
		if (bArrStone)
		{
			iArrParts = 1; // name
			if (pTextTail->pLevelTextInstance)
				++iArrParts;
#ifdef ENABLE_LEGENDARY_METIN_STONE
			if (pTextTail->pTimerTextInstance)
				++iArrParts;
#endif
			CMetinTraceDebug::Instance().OnTextTailArrange(pTextTail->dwVirtualID, iArrParts);
		}
#endif
		pTextTail->xArranged = pTextTail->x;
		pTextTail->yArranged = pTextTail->y;
		pTextTail->zArranged = pTextTail->z;
		pTextTail->bArrangeValid = true;
		pTextTail->bChromeLayoutValid = true;
	}

	for (TChatTailMap::iterator itorChat=m_ChatTailMap.begin(); itorChat!=m_ChatTailMap.end();)
	{
		TTextTail * pTextTail = itorChat->second;

		if (pTextTail->LivingTime < dwTime)
		{
			DeleteTextTail(pTextTail);
			itorChat = m_ChatTailMap.erase(itorChat);
			continue;
		}
		else
			++itorChat;

		pTextTail->pTextInstance->SetColor(pTextTail->Color);
		pTextTail->pTextInstance->SetPosition(pTextTail->x, pTextTail->y, pTextTail->z);
		pTextTail->pTextInstance->Update();
	}
}



#ifdef ENABLE_MOB_STACK_NAME
std::string CPythonTextTail::GetBaseNameFromTextTail(TTextTail* pTextTail)
{
	auto it = m_OriginalNameMap.find(pTextTail->dwVirtualID);
	if (it != m_OriginalNameMap.end())
		return it->second;
	if (pTextTail->pTextInstance)
		return std::string(pTextTail->pTextInstance->GetValueStringReference());
	return std::string();
}

void CPythonTextTail::ProjectTextTailAtWorldPoint(TTextTail* pTextTail, const SMobStackWorldAnchor& worldPos)
{
	if (!pTextTail || !pTextTail->pOwner)
		return;

	float fCurrentHeight = pTextTail->fHeight;
	// fHeight already includes scale from registration - do not multiply again

	EnsureTextTailViewMatrix();
	CPythonGraphic& rpyGraphic = CPythonGraphic::Instance();
	const float fAnchorZ = worldPos.z + fCurrentHeight;
	rpyGraphic.ProjectPosition(worldPos.x,
		worldPos.y,
		fAnchorZ,
		&pTextTail->x,
		&pTextTail->y,
		&pTextTail->z);

	pTextTail->x = floorf(pTextTail->x);
	pTextTail->y = floorf(pTextTail->y);

	if (!IsTextTailProjectionValid(worldPos.x, worldPos.y, fAnchorZ, pTextTail->z, pTextTail->x, pTextTail->y))
	{
		pTextTail->x = -100.0f;
		pTextTail->y = -100.0f;
		pTextTail->z = 0.0f;
		return;
	}

#ifdef ENABLE_UI_SCALE
	ApplyUIScaleToTextTailScreenPos(pTextTail->x, pTextTail->y);
	pTextTail->x = floorf(pTextTail->x);
	pTextTail->y = floorf(pTextTail->y);
#endif

	if (pTextTail->fDistanceFromPlayer < 1300.0f)
		pTextTail->z = 0.0f;
	else
	{
		pTextTail->z = pTextTail->z * CPythonGraphic::Instance().GetOrthoDepth() * -1.0f;
		pTextTail->z += 10.0f;
	}
}

void CPythonTextTail::RefreshMobNameStacks()
{
	m_kStackCountMap.clear();
	m_kMemberToLeaderMap.clear();
	m_kStackTargets.clear();
	if (m_kStackCountMap.bucket_count() < 8192)
	{
		m_kStackCountMap.reserve(8192);
		m_kMemberToLeaderMap.reserve(8192);
	}

	struct SMobStackEntry
	{
		TTextTail* pTail;
		DWORD dwVID;
		const std::string* pName;	// points into m_OriginalNameMap / text instance (stable this call)
		size_t nameHash;
		int cellX, cellY;
		float wx, wy, wz;
	};

	// Flat entry list sorted by (name, cell) — replaces std::map<string-key, vector>
	// that allocated two strings + a vector per tail every frame.
	static std::vector<SMobStackEntry> s_entries;
	s_entries.clear();
	const std::hash<std::string> kHashStr;

	for (TTextTail* pTextTail : m_CharacterTextTailList)
	{
		CInstanceBase* pInst = CPythonCharacterManager::Instance().GetInstancePtr(pTextTail->dwVirtualID);
		const bool bTarget = IsMobOrMetinStackTarget(pInst);
		if (bTarget)
			m_kStackTargets.push_back(pTextTail);
		if (!bTarget || !pTextTail->pOwner || !IsValidTextTailScreenPos(pTextTail)
			|| ((pTextTail->bIsStone || pTextTail->bIsEnemy || pTextTail->bIsPC) && !pTextTail->bStoneNameActive))
		{
			m_kStackCountMap[pTextTail] = 1;
			m_kMemberToLeaderMap[pTextTail] = pTextTail;
			continue;
		}

		const std::string* pName = nullptr;
		{
			auto itName = m_OriginalNameMap.find(pTextTail->dwVirtualID);
			if (itName != m_OriginalNameMap.end())
				pName = &itName->second;
			else if (pTextTail->pTextInstance)
				pName = &pTextTail->pTextInstance->GetValueStringReference();
		}
		if (!pName || pName->empty())
		{
			m_kStackCountMap[pTextTail] = 1;
			m_kMemberToLeaderMap[pTextTail] = pTextTail;
			continue;
		}

		const Vector3& worldPos = pTextTail->pOwner->GetPosition();
		SMobStackEntry entry;
		entry.pTail = pTextTail;
		entry.dwVID = pTextTail->dwVirtualID;
		entry.pName = pName;
		entry.nameHash = kHashStr(*pName);
		entry.cellX = static_cast<int>(worldPos.x / MOB_STACK_GRID_CELL);
		entry.cellY = static_cast<int>(worldPos.y / MOB_STACK_GRID_CELL);
		entry.wx = worldPos.x;
		entry.wy = worldPos.y;
		entry.wz = worldPos.z;
		s_entries.push_back(entry);
	}

	// Stable: keeps list (distance) order inside each group — same chunks as before.
	std::stable_sort(s_entries.begin(), s_entries.end(),
		[](const SMobStackEntry& l, const SMobStackEntry& r)
		{
			if (l.nameHash != r.nameHash) return l.nameHash < r.nameHash;
			if (l.pName != r.pName && *l.pName != *r.pName) return *l.pName < *r.pName;
			if (l.cellX != r.cellX) return l.cellX < r.cellX;
			return l.cellY < r.cellY;
		});

	const float stackDistSq = MOB_STACK_NAME_WORLD_DIST * MOB_STACK_NAME_WORLD_DIST;
	static std::unordered_set<DWORD> activeAnchorLeaders;
	activeAnchorLeaders.clear();

	const size_t totalEntries = s_entries.size();
	// Automatic scratch buffers: shared by all groups in this invocation,
	// never shared between concurrent calls. The lambda captures are valid.
	std::vector<int> parent;
	std::vector<int> clusterSize;
	std::vector<std::vector<int>> clusters;
	for (size_t runBegin = 0; runBegin < totalEntries; )
	{
		size_t runEnd = runBegin + 1;
		{
			const SMobStackEntry& h = s_entries[runBegin];
			while (runEnd < totalEntries)
			{
				const SMobStackEntry& e = s_entries[runEnd];
				if (e.cellX != h.cellX || e.cellY != h.cellY || e.nameHash != h.nameHash
					|| (e.pName != h.pName && *e.pName != *h.pName))
					break;
				++runEnd;
			}
		}
		SMobStackEntry* entries = &s_entries[runBegin];
		const int n = static_cast<int>(runEnd - runBegin);
		runBegin = runEnd;
		if (n <= 0)
			continue;

		// No union or cluster can reach MOB_STACK_MIN_MERGE_COUNT if this
		// entire (name, cell) group is smaller. The previous path still
		// allocated two vectors and std::map nodes for each singleton/pair
		// on every frame (expensive with thousands of distinct mob names).
		// Keep the same identity leader/count as the normal small-cluster path.
		if (n < MOB_STACK_MIN_MERGE_COUNT)
		{
			for (int i = 0; i < n; ++i)
			{
				m_kMemberToLeaderMap[entries[i].pTail] = entries[i].pTail;
				m_kStackCountMap[entries[i].pTail] = 1;
			}
			continue;
		}

		// Crowd fast-path: same name+grid cell already implies proximity.
		// Avoid O(n²) unite for 100–500 identical mobs (was ~UI 13ms).
		if (n >= MOB_STACK_FAST_CROWD_N)
		{
			for (int base = 0; base < n; base += MOB_STACK_MAX_GROUP_SIZE)
			{
				const int chunkEnd = (base + MOB_STACK_MAX_GROUP_SIZE < n)
					? (base + MOB_STACK_MAX_GROUP_SIZE) : n;
				const int nCount = chunkEnd - base;
				if (nCount < MOB_STACK_MIN_MERGE_COUNT)
				{
					for (int i = base; i < chunkEnd; ++i)
					{
						m_kMemberToLeaderMap[entries[i].pTail] = entries[i].pTail;
						m_kStackCountMap[entries[i].pTail] = 1;
					}
					continue;
				}

				int leaderIdx = base;
				for (int i = base + 1; i < chunkEnd; ++i)
				{
					if (entries[i].dwVID < entries[leaderIdx].dwVID)
						leaderIdx = i;
				}

				TTextTail* pLeaderTail = entries[leaderIdx].pTail;
				float sumX = 0.0f, sumY = 0.0f, sumZ = 0.0f;
				for (int i = base; i < chunkEnd; ++i)
				{
					sumX += entries[i].wx;
					sumY += entries[i].wy;
					sumZ += entries[i].wz;
					m_kMemberToLeaderMap[entries[i].pTail] = pLeaderTail;
				}
				m_kStackCountMap[pLeaderTail] = nCount;

				SMobStackWorldAnchor centroid;
				centroid.x = sumX / static_cast<float>(nCount);
				centroid.y = sumY / static_cast<float>(nCount);
				centroid.z = sumZ / static_cast<float>(nCount);

				const DWORD leaderVID = pLeaderTail->dwVirtualID;
				const auto itAnchor = m_kStackAnchorWorldMap.find(leaderVID);
				if (itAnchor != m_kStackAnchorWorldMap.end())
				{
					const float blend = MOB_STACK_NAME_ANCHOR_SMOOTH;
					const float keep = 1.0f - blend;
					centroid.x = itAnchor->second.x * keep + centroid.x * blend;
					centroid.y = itAnchor->second.y * keep + centroid.y * blend;
					centroid.z = itAnchor->second.z * keep + centroid.z * blend;
				}
				m_kStackAnchorWorldMap[leaderVID] = centroid;
				activeAnchorLeaders.insert(leaderVID);
				ProjectTextTailAtWorldPoint(pLeaderTail, centroid);
			}
			continue;
		}

		// Reuse DSU storage across groups in this call: avoid two heap
		// allocations per group whenever there are many distinct mob stacks.
		parent.resize(n);
		clusterSize.assign(n, 1);
		for (int i = 0; i < n; ++i)
			parent[i] = i;

		auto findRoot = [&parent](int idx) {
			while (parent[idx] != idx)
			{
				parent[idx] = parent[parent[idx]];
				idx = parent[idx];
			}
			return idx;
		};

		auto unite = [&](int a, int b) {
			int ra = findRoot(a);
			int rb = findRoot(b);
			if (ra == rb)
				return;

			if (clusterSize[ra] + clusterSize[rb] > MOB_STACK_MAX_GROUP_SIZE)
				return;

			if (clusterSize[ra] < clusterSize[rb])
			{
				std::swap(ra, rb);
			}

			parent[rb] = ra;
			clusterSize[ra] += clusterSize[rb];
		};

		for (int i = 0; i < n; ++i)
		{
			for (int j = i + 1; j < n; ++j)
			{
				const float ddx = entries[i].wx - entries[j].wx;
				const float ddy = entries[i].wy - entries[j].wy;
				if (ddx * ddx + ddy * ddy <= stackDistSq)
					unite(i, j);
			}
		}

		// Roots are integers in [0,n). A persistent vector of buckets
		// preserves the old std::map root iteration order without allocating
		// RB-tree nodes every time a small group is arranged.
		if (clusters.size() < static_cast<size_t>(n))
			clusters.resize(n);
		for (int i = 0; i < n; ++i)
			clusters[i].clear();
		for (int i = 0; i < n; ++i)
			clusters[findRoot(i)].push_back(i);

		for (int root = 0; root < n; ++root)
		{
			const std::vector<int>& indices = clusters[root];
			if (indices.empty())
				continue;

			const int nCount = static_cast<int>(indices.size());

			if (nCount < MOB_STACK_MIN_MERGE_COUNT)
			{
				for (const int idx : indices)
				{
					m_kMemberToLeaderMap[entries[idx].pTail] = entries[idx].pTail;
					m_kStackCountMap[entries[idx].pTail] = 1;
				}
				continue;
			}

			int leaderIdx = indices[0];
			for (const int idx : indices)
			{
				if (entries[idx].dwVID < entries[leaderIdx].dwVID)
					leaderIdx = idx;
			}

			TTextTail* pLeaderTail = entries[leaderIdx].pTail;

			float sumX = 0.0f;
			float sumY = 0.0f;
			float sumZ = 0.0f;
			for (const int idx : indices)
			{
				sumX += entries[idx].wx;
				sumY += entries[idx].wy;
				sumZ += entries[idx].wz;
				m_kMemberToLeaderMap[entries[idx].pTail] = pLeaderTail;
			}

			m_kStackCountMap[pLeaderTail] = nCount;

			SMobStackWorldAnchor centroid;
			centroid.x = sumX / static_cast<float>(nCount);
			centroid.y = sumY / static_cast<float>(nCount);
			centroid.z = sumZ / static_cast<float>(nCount);

			const DWORD leaderVID = pLeaderTail->dwVirtualID;
			const auto itAnchor = m_kStackAnchorWorldMap.find(leaderVID);
			if (itAnchor != m_kStackAnchorWorldMap.end())
			{
				const float blend = MOB_STACK_NAME_ANCHOR_SMOOTH;
				const float keep = 1.0f - blend;
				centroid.x = itAnchor->second.x * keep + centroid.x * blend;
				centroid.y = itAnchor->second.y * keep + centroid.y * blend;
				centroid.z = itAnchor->second.z * keep + centroid.z * blend;
			}

			m_kStackAnchorWorldMap[leaderVID] = centroid;
			activeAnchorLeaders.insert(leaderVID);
			ProjectTextTailAtWorldPoint(pLeaderTail, centroid);
		}
	}

	for (auto it = m_kStackAnchorWorldMap.begin(); it != m_kStackAnchorWorldMap.end();)
	{
		if (activeAnchorLeaders.count(it->first) == 0)
			it = m_kStackAnchorWorldMap.erase(it);
		else
			++it;
	}

	const bool useOutline = CPythonSystem::Instance().IsShowOutline();
	for (TTextTail* pTextTail : m_kStackTargets)
	{
		if (m_kMemberToLeaderMap[pTextTail] != pTextTail)
			continue;

		const auto itOrigName = m_OriginalNameMap.find(pTextTail->dwVirtualID);
		if (itOrigName == m_OriginalNameMap.end() || !pTextTail->pTextInstance)
			continue;

		const int nCount = m_kStackCountMap[pTextTail];
		auto itLastLabel = m_kLastStackLabelMap.find(pTextTail->dwVirtualID);
		const std::string& originalName = itOrigName->second;
		bool labelChanged = false;

		if (nCount <= 1)
		{
			// Reuse the original name by reference: no per-frame temporary
			// std::string construction for the common unstacked case.
			labelChanged = itLastLabel == m_kLastStackLabelMap.end()
				|| itLastLabel->second != originalName;
			if (labelChanged)
			{
				pTextTail->pTextInstance->SetValue(originalName.c_str());
				m_kLastStackLabelMap[pTextTail->dwVirtualID] = originalName;
			}
		}
		else
		{
			char szStackName[CHARACTER_NAME_MAX_LEN + 16];
			snprintf(szStackName, sizeof(szStackName), "%s (%d)", originalName.c_str(), nCount);
			labelChanged = itLastLabel == m_kLastStackLabelMap.end()
				|| itLastLabel->second != szStackName;
			if (labelChanged)
			{
				pTextTail->pTextInstance->SetValue(szStackName);
				m_kLastStackLabelMap[pTextTail->dwVirtualID] = szStackName;
			}
		}

		pTextTail->pTextInstance->SetOutline(useOutline);
		if (useOutline)
			pTextTail->pTextInstance->SetOutLineColor(0.0f, 0.0f, 0.0f, 1.0f);

		if (labelChanged)
			pTextTail->pTextInstance->Update();
	}
}
#endif

void CPythonTextTail::Render()
{
	GFXPERF_SCOPE(GFXPERF_TEXTTAIL); // v107 measurement only
	PROFILE_SET_DRAW_CATEGORY(PROF_DRAW_TEXT);
	PROFILE_SCOPE(PROF_TEXTTAILS_RENDER);
	TTextTailList::iterator itor;

	static std::vector<TTextTail*> s_textTailIconPass;
	s_textTailIconPass.clear();
	s_textTailIconPass.reserve(m_CharacterTextTailList.size());

#ifdef ENABLE_FIX_MOBS_LAG
	CGraphicTextInstance::BeginWorldTextBatch();
#endif

#ifdef ENABLE_ADVANCED_GAME_OPTIONS
	bool hideFlag = CPythonSystem::Instance().GetCountryFlag();
#endif

	// Name outlines are ALWAYS kept (user option only) - never dropped in crowds.
	// The softOn pass below restores outlines on tails that an older build
	// switched off; it only touches instances whose state differs.
	const bool bCrowdNoOutline = false;
	const bool bUserOutline = CPythonSystem::Instance().IsShowOutline();

	int renderedCount = 0;
#ifdef ENABLE_DEBUG_OVERLAY
	DWORD dwOverlayRendered = 0;
	DWORD dwOverlaySkipped = 0;
#endif
	const bool applyTextCaps = !RenderProfileBypassGameOptimizations();
	float maxTextTailDistance = 1.0e9f;
	int maxTextTailCount = 0x7fffffff;
	if (applyTextCaps)
	{
#ifndef TEXTTAIL_PC_CULL_DIST
#define TEXTTAIL_PC_CULL_DIST 5500.0f
#endif
		maxTextTailDistance = TEXTTAIL_PC_CULL_DIST;
#ifndef TEXTTAIL_RENDER_MAX
#define TEXTTAIL_RENDER_MAX 0
#endif
#if defined(TEXTTAIL_RENDER_MAX) && (TEXTTAIL_RENDER_MAX > 0)
		maxTextTailCount = (int)TEXTTAIL_RENDER_MAX;
#elif defined(ENABLE_OVERLOAD_PROTECTION)
		maxTextTailCount = OVERLOAD_PROTECT.GetMaxTextTails();
#else
		maxTextTailCount = 0x7fffffff;
#endif
#if defined(CROWD_TEXTTAIL_MAX) && (CROWD_TEXTTAIL_MAX > 0) && defined(CROWD_TEXTTAIL_ALIVE)
		{
			const unsigned alive = CPythonCharacterManager::Instance().GetAliveEntityCount();
			if (alive >= (unsigned)CROWD_TEXTTAIL_ALIVE && maxTextTailCount > (int)CROWD_TEXTTAIL_MAX)
				maxTextTailCount = (int)CROWD_TEXTTAIL_MAX;
		}
#endif
		// NEVER apply PerfSys textTailSoftMax here — that hid PC names in Extreme crowds.
	}

#ifdef ENABLE_MOB_STACK_NAME
	for (itor = m_CharacterTextTailList.begin(); itor != m_CharacterTextTailList.end(); ++itor)
	{
		TTextTail* pTextTail = *itor;

		const auto itLeader = m_kMemberToLeaderMap.find(pTextTail);
		if (itLeader != m_kMemberToLeaderMap.end() && itLeader->second != pTextTail)
		{
#ifdef ENABLE_DEBUG_OVERLAY
			++dwOverlaySkipped;
#endif
			continue;
		}
#else
	for (itor = m_CharacterTextTailList.begin(); itor != m_CharacterTextTailList.end(); ++itor)
	{
		TTextTail* pTextTail = *itor;
#endif

		if (applyTextCaps)
		{
			if (pTextTail->fDistanceFromPlayer > maxTextTailDistance)
			{
#ifdef ENABLE_OVERLOAD_PROTECTION
				OVERLOAD_PROTECT.OnSkippedTextTail();
#endif
#ifdef ENABLE_DEBUG_OVERLAY
				++dwOverlaySkipped;
#endif
				continue;
			}

			if (++renderedCount > maxTextTailCount)
			{
#ifdef ENABLE_DEBUG_OVERLAY
				dwOverlaySkipped += static_cast<DWORD>(m_CharacterTextTailList.size() - renderedCount + 1);
#endif
#ifdef ENABLE_OVERLOAD_PROTECTION
				OVERLOAD_PROTECT.OnSkippedTextTail(
					static_cast<unsigned>(m_CharacterTextTailList.size() - renderedCount + 1));
#endif
				break;
			}
		}

		// Behind camera / offscreen tails keep x,y sentinel — skip GPU work.
		if (!IsTextTailScreenPosValid(pTextTail->x, pTextTail->y))
		{
#ifdef ENABLE_DEBUG_OVERLAY
			++dwOverlaySkipped;
			if (CMetinTraceDebug::Instance().IsEnabled() && pTextTail->bIsStone)
				CMetinTraceDebug::Instance().OnTextTailRender(pTextTail->dwVirtualID, 0, true);
#endif
			continue;
		}

		if ((pTextTail->bIsStone || pTextTail->bIsEnemy || pTextTail->bIsPC) && !pTextTail->bStoneNameActive)
		{
#ifdef ENABLE_DEBUG_OVERLAY
			++dwOverlaySkipped;
			if (CMetinTraceDebug::Instance().IsEnabled() && pTextTail->bIsStone)
				CMetinTraceDebug::Instance().OnTextTailRender(pTextTail->dwVirtualID, 0, true);
#endif
			continue;
		}

#ifdef ENABLE_WORLD_OCCLUSION_CULL
		{
			const DWORD dwMainVID = CPythonPlayer::Instance().GetMainCharacterIndex();
			if (pTextTail->dwVirtualID != dwMainVID)
			{
				CInstanceBase* pOcc = CPythonCharacterManager::Instance().GetInstancePtr(pTextTail->dwVirtualID);
				if (pOcc && pOcc->IsOccludedByWorld())
				{
#ifdef ENABLE_DEBUG_OVERLAY
					++dwOverlaySkipped;
#endif
					continue;
				}
			}
		}
#endif

		// ALWAYS full TextTail for PC/enemy/stone — name + guild + title + lv + flag.
		const bool bStone = pTextTail->bIsStone;

#ifdef ENABLE_DEBUG_OVERLAY
		const bool bRndStone = (CMetinTraceDebug::Instance().IsEnabled() && bStone);
		CMetinTraceCostScope _mtRnd(bRndStone ? pTextTail->dwVirtualID : 0, CMetinTraceDebug::COST_CPU_TEXT_RENDER);
		CPlayerTraceCostScope _pcRnd(pTextTail->bIsPC, CPlayerTraceDebug::COST_CPU_TEXT_RENDER);
#endif

		// Pass 1 — text only. Only touch SetOutline when value changes (avoid churn).
		if (bCrowdNoOutline)
		{
			auto softOff = [](CGraphicTextInstance* p)
			{
				if (p && p->IsOutline())
					p->SetOutline(false);
			};
			softOff(pTextTail->pTextInstance);
			softOff(pTextTail->pGuildNameTextInstance);
			softOff(pTextTail->pTitleTextInstance);
			softOff(pTextTail->pLevelTextInstance);
#ifdef ENABLE_AFK_SYSTEM
			softOff(pTextTail->pAfkTextInstance);
#endif
		}
		else
		{
			// Crowd left (or never entered): give back what the crowd path removed.
			// Only touches instances whose state differs → no churn in normal play.
			auto softOn = [](CGraphicTextInstance* p, bool bWant)
			{
				if (p && bWant && !p->IsOutline())
					p->SetOutline(true);
			};
			softOn(pTextTail->pTextInstance, bUserOutline);
			softOn(pTextTail->pGuildNameTextInstance, bUserOutline);
			softOn(pTextTail->pTitleTextInstance, bUserOutline || pTextTail->bForceTitleOutline);
			softOn(pTextTail->pLevelTextInstance, bUserOutline);
#ifdef ENABLE_AFK_SYSTEM
			softOn(pTextTail->pAfkTextInstance, bUserOutline);
#endif
		}
		pTextTail->pTextInstance->Render();
#ifdef ENABLE_DEBUG_OVERLAY
		++dwOverlayRendered;
#endif

		if (pTextTail->pGuildNameTextInstance)
			pTextTail->pGuildNameTextInstance->Render();

		if (pTextTail->pTitleTextInstance)
			pTextTail->pTitleTextInstance->Render();

#ifdef ENABLE_GAME_STATISTICS
		if (pTextTail->pRankingNamePlateTextInstance)
			pTextTail->pRankingNamePlateTextInstance->Render();
#endif

#ifdef ENABLE_AFK_SYSTEM
		if (pTextTail->pAfkTextInstance)
			pTextTail->pAfkTextInstance->Render();
#endif

		if (pTextTail->pLevelTextInstance)
			pTextTail->pLevelTextInstance->Render();

#ifdef __ARENA_LEAGUE__
		if (pTextTail->pArenaLeagueDivisionTitleInstance)
			pTextTail->pArenaLeagueDivisionTitleInstance->Render();
#endif
#ifdef __ACHIEVEMENT__
		if (pTextTail->pAchievementTitleTextInstance)
			pTextTail->pAchievementTitleTextInstance->Render();
#endif
#ifdef ENABLE_LEGENDARY_METIN_STONE
		if (pTextTail->pTimerTextInstance)
			pTextTail->pTimerTextInstance->Render();
#endif

		// Queue icons for pass 2 (marks/flags share atlases → deferred image batch).
		s_textTailIconPass.push_back(pTextTail);

#ifdef ENABLE_DEBUG_OVERLAY
		if (bRndStone)
		{
			int parts = 1;
			if (pTextTail->pLevelTextInstance)
				++parts;
#ifdef ENABLE_LEGENDARY_METIN_STONE
			if (pTextTail->pTimerTextInstance)
				++parts;
#endif
			if (pTextTail->pTextInstance && pTextTail->pTextInstance->IsOutline())
				parts += 4;
			CMetinTraceDebug::Instance().OnTextTailRender(pTextTail->dwVirtualID, parts, false);
		}
#endif
	}

#if defined(ATH64_ITEMTAIL_BATCH_BOX) && ATH64_ITEMTAIL_BATCH_BOX
	// v110: the black outline + 30% black background of every ground-item name were
	// 2 immediate draws per item (BeginUI + VB map each). All boxes are black, so a
	// black line (alpha 1) and a black bar (alpha .3, SRCALPHA/INVSRCALPHA, depth
	// off) give the same pixel whatever their order -> drawn in a few batched draws.
	// Item texts were already deferred to the world text batch (flushed below), so
	// boxes still land under all texts exactly as before.
	if (!m_ItemTextTailList.empty())
	{
		static std::vector<float> s_itemBoxRects;
		s_itemBoxRects.clear();
		s_itemBoxRects.reserve(m_ItemTextTailList.size() * 5);
		for (itor = m_ItemTextTailList.begin(); itor != m_ItemTextTailList.end(); ++itor)
		{
			const TTextTail * pTextTail = *itor;
			s_itemBoxRects.push_back(pTextTail->x + pTextTail->xStart);
			s_itemBoxRects.push_back(pTextTail->y + pTextTail->yStart);
			s_itemBoxRects.push_back(pTextTail->x + pTextTail->xEnd);
			s_itemBoxRects.push_back(pTextTail->y + pTextTail->yEnd);
			s_itemBoxRects.push_back(pTextTail->z);
		}
		const UINT nRects = (UINT)m_ItemTextTailList.size();
		CPythonGraphic::Instance().SetDiffuseColor(0.0f, 0.0f, 0.0f, 1.0f);
		CPythonGraphic::Instance().RenderBoxes2dBatch(&s_itemBoxRects[0], nRects);
		CPythonGraphic::Instance().SetDiffuseColor(0.0f, 0.0f, 0.0f, 0.3f);
		CPythonGraphic::Instance().RenderBars2dBatch(&s_itemBoxRects[0], nRects);
	}
	for (itor = m_ItemTextTailList.begin(); itor != m_ItemTextTailList.end(); ++itor)
	{
		TTextTail * pTextTail = *itor;

		pTextTail->pTextInstance->Render();

		if (pTextTail->pOwnerTextInstance)
			pTextTail->pOwnerTextInstance->Render();
	}
#else
	for (itor = m_ItemTextTailList.begin(); itor != m_ItemTextTailList.end(); ++itor)
	{
		TTextTail * pTextTail = *itor;

		RenderTextTailBox(pTextTail);
		pTextTail->pTextInstance->Render();

		if (pTextTail->pOwnerTextInstance)
			pTextTail->pOwnerTextInstance->Render();
	}
#endif

	for (TChatTailMap::iterator itorChat = m_ChatTailMap.begin(); itorChat!=m_ChatTailMap.end(); ++itorChat)
	{
		TTextTail * pTextTail = itorChat->second;
		if (!pTextTail->pOwner || !pTextTail->pOwner->isShow())
			continue;
#ifdef ENABLE_WORLD_OCCLUSION_CULL
		{
			CInstanceBase* pOcc = CPythonCharacterManager::Instance().GetInstancePtr(pTextTail->dwVirtualID);
			if (pOcc
				&& pTextTail->dwVirtualID != CPythonPlayer::Instance().GetMainCharacterIndex()
				&& pOcc->IsOccludedByWorld())
				continue;
		}
#endif
		RenderTextTailName(pTextTail);
	}

	if (applyTextCaps)
		PROFILE_COUNTER_SET(PROF_COUNTER_TEXTTAIL_VISIBLE, renderedCount);
	else
		PROFILE_COUNTER_SET(PROF_COUNTER_TEXTTAIL_VISIBLE, m_CharacterTextTailList.size());

#ifdef ENABLE_DEBUG_OVERLAY
	m_dwLastNameRendered = dwOverlayRendered;
	m_dwLastNameRenderSkipped = dwOverlaySkipped;
#endif

#ifdef ENABLE_FIX_MOBS_LAG
	CGraphicTextInstance::FlushWorldTextBatch();
#endif

	// Pass 2 — guild marks / flags / crowns (image defer batch, same atlas = 1 draw).
	for (TTextTail* pTextTail : s_textTailIconPass)
	{
		if (!pTextTail)
			continue;
		if (pTextTail->pMarkInstance && pTextTail->pGuildNameTextInstance)
			pTextTail->pMarkInstance->Render();

#ifdef ENABLE_GAME_STATISTICS
		if (pTextTail->pRankingNamePlateInstance)
			pTextTail->pRankingNamePlateInstance->Render();
		if (pTextTail->pRankingNamePlateBgInstance)
			pTextTail->pRankingNamePlateBgInstance->Render();
#endif
#if defined(__BL_BATTLE_ROYALE__)
		if (pTextTail->pBattleRoyaleCrownImageInstance)
			pTextTail->pBattleRoyaleCrownImageInstance->Render();
#endif
#if defined(WJ_COMBAT_ZONE)
		if (pTextTail->pCombatZoneRankInstance)
			pTextTail->pCombatZoneRankInstance->Render();
#endif
#ifdef ENABLE_ADVANCED_GAME_OPTIONS
		if (hideFlag)
#endif
		{
#ifdef __ARENA_LEAGUE__
			if (pTextTail->pArenaLeagueDivisionInstance)
				pTextTail->pArenaLeagueDivisionInstance->Render();
#endif
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
			if (pTextTail->pLanguageInstance)
				pTextTail->pLanguageInstance->Render();
#endif
#ifdef ENABLE_PLAYTIME_ICON
			if (pTextTail->pPlayTimeInstance)
				pTextTail->pPlayTimeInstance->Render();
#endif
		}
	}
	s_textTailIconPass.clear();
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
	CGraphicImageInstance::FlushDeferredUIBatch();
#endif

	// Prevent subsequent UI draws from counting as Name Text in overlay.
	PROFILE_SET_DRAW_CATEGORY(PROF_DRAW_UI);
}

void CPythonTextTail::RenderTextTailBox(TTextTail * pTextTail)
{
	// ������ �׵θ�
	CPythonGraphic::Instance().SetDiffuseColor(0.0f, 0.0f, 0.0f, 1.0f);
	CPythonGraphic::Instance().RenderBox2d(pTextTail->x + pTextTail->xStart,
										   pTextTail->y + pTextTail->yStart,
										   pTextTail->x + pTextTail->xEnd,
										   pTextTail->y + pTextTail->yEnd,
										   pTextTail->z);

	// ������ �����ڽ�
	CPythonGraphic::Instance().SetDiffuseColor(0.0f, 0.0f, 0.0f, 0.3f);
	CPythonGraphic::Instance().RenderBar2d(pTextTail->x + pTextTail->xStart,
										   pTextTail->y + pTextTail->yStart,
										   pTextTail->x + pTextTail->xEnd,
										   pTextTail->y + pTextTail->yEnd,
										   pTextTail->z);
}

void CPythonTextTail::RenderTextTailName(TTextTail * pTextTail)
{
	pTextTail->pTextInstance->Render();
}

void CPythonTextTail::HideAllTextTail()
{
	// Clear only when something was shown — avoid per-frame map teardown when names are off.
	if (m_CharacterTextTailList.empty() && m_ItemTextTailList.empty() && m_CharacterTextTailSet.empty())
	{
#ifdef ENABLE_MOB_STACK_NAME
		if (m_kStackCountMap.empty() && m_kMemberToLeaderMap.empty()
			&& m_kLastStackLabelMap.empty() && m_kStackAnchorWorldMap.empty())
			return;
#else
		return;
#endif
	}

	m_CharacterTextTailList.clear();
	m_CharacterTextTailSet.clear();
	m_ItemTextTailList.clear();
	m_ItemTextTailShownSet.clear();
#ifdef ENABLE_MOB_STACK_NAME
	m_kStackCountMap.clear();
	m_kMemberToLeaderMap.clear();
	m_kLastStackLabelMap.clear();
	m_kStackAnchorWorldMap.clear();
#endif
}

void CPythonTextTail::UpdateDistance(const TPixelPosition & c_rCenterPosition, TTextTail * pTextTail)
{
	const Vector3 & c_rv3Position = pTextTail->pOwner->GetPosition();
	Vector2 v2Distance(c_rv3Position.x - c_rCenterPosition.x, -c_rv3Position.y - c_rCenterPosition.y);
	pTextTail->fDistanceFromPlayer = Vec2Length(&v2Distance);
}

void CPythonTextTail::ShowAllTextTail()
{
#ifndef TEXTTAIL_PC_CULL_DIST
#define TEXTTAIL_PC_CULL_DIST 5500.0f
#endif
#ifdef ENABLE_FIX_MOBS_LAG
	const float MAX_SHOW_DISTANCE = TEXTTAIL_PC_CULL_DIST;
#else
	const float MAX_SHOW_DISTANCE = TEXTTAIL_PC_CULL_DIST * 1.5f;
#endif

	TTextTailMap::iterator itor;
	for (itor = m_CharacterTextTailMap.begin(); itor != m_CharacterTextTailMap.end(); ++itor)
	{
		TTextTail * pTextTail = itor->second;
		if (pTextTail->fDistanceFromPlayer < MAX_SHOW_DISTANCE)
			ShowCharacterTextTail(itor->first);
	}
	for (itor = m_ItemTextTailMap.begin(); itor != m_ItemTextTailMap.end(); ++itor)
	{
		TTextTail * pTextTail = itor->second;
		if (pTextTail->fDistanceFromPlayer < MAX_SHOW_DISTANCE)
			ShowItemTextTail(itor->first);
	}

	for (itor = m_ChatTailMap.begin(); itor != m_ChatTailMap.end(); ++itor)
	{
		auto* pTextTail = itor->second;
		if (pTextTail->fDistanceFromPlayer < MAX_SHOW_DISTANCE) 
		{
			static auto& system = CPythonSystem::Instance();
			if (system.IsShowOutline())
				pTextTail->pTextInstance->SetOutline(true);
			else
				pTextTail->pTextInstance->SetOutline(false);
		}
	}
}

void CPythonTextTail::ShowCharacterTextTail(DWORD VirtualID)
{
	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(VirtualID);

	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	// O(1) membership check instead of O(N) std::find on std::list
	if (m_CharacterTextTailSet.count(pTextTail))
	{
		return;
	}

	// NOTE : ShowAll �ÿ��� ��� Instance �� Pointer �� ã�Ƽ� üũ�ϹǷ� ���ϰ� �ɸ� ���ɼ��� �ִ�.
	//        CInstanceBase �� TextTail �� ���� ������ �ִ� ���� ���� ���� ������ ��..
	if (!pTextTail->pOwner->isShow())
		return;

	CInstanceBase * pInstance = CPythonCharacterManager::Instance().GetInstancePtr(pTextTail->dwVirtualID);
	if (!pInstance)
		return;

	// Actors never Frustum-Hide — skip off-camera name show (same pad as UpdateShowing).
	if (IsTextTailOwnerOffCamera(pInstance))
		return;

#ifdef ENABLE_WORLD_OCCLUSION_CULL
	if (pInstance->IsOccludedByWorld())
		return;
#endif

	if (pInstance->IsGuildWall())
		return;

#ifdef ENABLE_GRAPHIC_ON_OFF
	// Town NPCs: don't gate names on GetRenderStatus (effect LOD can clear it).
	if (!pInstance->IsNPC() && !pInstance->GetRenderStatus())
		return;
	// npc_status only hides private shops (vnum 30000–30007), not town NPCs.
	if (pInstance->IsShop() && !CPythonSystem::Instance().GetShopNameStatus())
		return;
#endif

	static auto& system = CPythonSystem::Instance();
	const bool useOutline = system.IsShowOutline();
	if (pTextTail->pTextInstance)
	{
		if (useOutline)
			pTextTail->pTextInstance->SetOutline(true);
		else
			pTextTail->pTextInstance->SetOutline(false);
	}
	if (pTextTail->pLevelTextInstance)
	{
		if (useOutline)
			pTextTail->pLevelTextInstance->SetOutline(true);
		else
			pTextTail->pLevelTextInstance->SetOutline(false);
	}
	if (pTextTail->pTitleTextInstance)
	{
		if (pTextTail->bForceTitleOutline)
		{
			pTextTail->pTitleTextInstance->SetOutline(true);
			pTextTail->pTitleTextInstance->SetOutLineColor(pTextTail->dwTitleOutlineColor);
		}
		else if (useOutline)
			pTextTail->pTitleTextInstance->SetOutline(true);
		else
			pTextTail->pTitleTextInstance->SetOutline(false);
	}
#ifdef ENABLE_AFK_SYSTEM
	if (pTextTail->pAfkTextInstance)
	{
		if (useOutline)
			pTextTail->pAfkTextInstance->SetOutline(true);
		else
			pTextTail->pAfkTextInstance->SetOutline(false);
	}
#endif
	if (pTextTail->pGuildNameTextInstance)
	{
		if (useOutline)
			pTextTail->pGuildNameTextInstance->SetOutline(true);
		else
			pTextTail->pGuildNameTextInstance->SetOutline(false);
	}

	if (pInstance->CanPickInstance())
	{
		m_CharacterTextTailList.push_back(pTextTail);
		m_CharacterTextTailSet.insert(pTextTail);
	}
}

void CPythonTextTail::ShowItemTextTail(DWORD VirtualID)
{
	TTextTailMap::iterator itor = m_ItemTextTailMap.find(VirtualID);

	if (m_ItemTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

#if defined(ATH64_ITEMTAIL_FAST_SHOW) && ATH64_ITEMTAIL_FAST_SHOW
	if (m_ItemTextTailShownSet.find(pTextTail) != m_ItemTextTailShownSet.end())
		return;
#else
	if (m_ItemTextTailList.end() != std::find(m_ItemTextTailList.begin(), m_ItemTextTailList.end(), pTextTail))
		return;
#endif

	if (pTextTail->pTextInstance)
	{
		static auto& system = CPythonSystem::Instance();
		if (system.IsShowOutline())
			pTextTail->pTextInstance->SetOutline(true);
		else
			pTextTail->pTextInstance->SetOutline(false);
	}

	m_ItemTextTailList.push_back(pTextTail);
	m_ItemTextTailShownSet.insert(pTextTail);
}

bool CPythonTextTail::isIn(CPythonTextTail::TTextTail * pSource, CPythonTextTail::TTextTail * pTarget)
{
	float x1Source = pSource->x + pSource->xStart;
	float y1Source = pSource->y + pSource->yStart;
	float x2Source = pSource->x + pSource->xEnd;
	float y2Source = pSource->y + pSource->yEnd;
	float x1Target = pTarget->x + pTarget->xStart;
	float y1Target = pTarget->y + pTarget->yStart;
	float x2Target = pTarget->x + pTarget->xEnd;
	float y2Target = pTarget->y + pTarget->yEnd;

	if (x1Source <= x2Target && x2Source >= x1Target &&
	    y1Source <= y2Target && y2Source >= y1Target)
	{
		return true;
	}

	return false;
}

bool CPythonTextTail::RegisterCharacterTextTail(DWORD dwGuildID,
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
	BYTE dwNewIsGuildName,
#endif
	DWORD dwVirtualID, const Color & c_rColor, float fAddHeight)
{
	CInstanceBase * pCharacterInstance = CPythonCharacterManager::Instance().GetInstancePtr(dwVirtualID);

	if (!pCharacterInstance)
		return false;
#if defined(WJ_COMBAT_ZONE)	&& defined(WJ_COMBAT_ZONE_HIDE_INFO_USER)
	CPythonCharacterManager & rkChrMgr = CPythonCharacterManager::Instance();
	CInstanceBase* pkInstMain = rkChrMgr.GetMainInstancePtr();

	if (pCharacterInstance->IsCombatZoneMap() && pCharacterInstance != pkInstMain && !pkInstMain->IsGameMaster())
		return false;
#endif

	CInstanceBase* pInstance = CPythonCharacterManager::Instance().GetMainInstancePtr();

	uint32_t raceNum = pCharacterInstance->GetRace();
	const char* originalName = pCharacterInstance->GetNameString();
	const char* displayName = originalName;

	char chrName[CHARACTER_NAME_MAX_LEN + 1 + 32];

	if (pInstance)
	{
		if (pInstance->IsGameMaster() && pInstance != pCharacterInstance && !pCharacterInstance->IsPC())
		{
			snprintf(chrName, sizeof(chrName),
				"%s |cFF00FF00(%u)|r",
				originalName, raceNum);

			displayName = chrName;
		}
	}

	// Calculate text tail height
	float fTextTailHeight;
	
	if (pCharacterInstance->IsStone())
	{
		// For stones: check metin_height.txt for custom base height
		float fBaseStoneHeight = 120.0f; // Default base height
		
		float fCustomHeight;
		if (CRaceManager::Instance().GetMetinHeight(pCharacterInstance->GetRace(), fCustomHeight))
		{
			fBaseStoneHeight = fCustomHeight;
		}
		
		// Apply asymmetric scale - different behavior for shrink vs grow
		Vector3 v3Scale = pCharacterInstance->GetGraphicThingInstanceRef().GetScale();
		float fScale = v3Scale.z;
		float fReducedScale;
		
		if (fScale < 1.0f)
		{
			// When shrinking: text follows more closely (pow 0.7)
			fReducedScale = powf(fScale, 0.7f);
		}
		else
		{
			// When growing: text barely moves (pow 0.05)
			fReducedScale = powf(fScale, 0.05f);
		}
		
		fTextTailHeight = fBaseStoneHeight * fReducedScale;
	}
	else
	{
		// For other entities: use GetHeight() + fAddHeight (110.0f mounted, 10.0f normal)
#ifdef ENABLE_STABLE_PC_TEXTTAIL_HEIGHT
		fTextTailHeight = GetCharacterTextTailHeight(pCharacterInstance, fAddHeight);
#else
		fTextTailHeight = pCharacterInstance->GetGraphicThingInstanceRef().GetHeight() + fAddHeight;
#endif
	}

	TTextTail * pTextTail = RegisterTextTail(dwVirtualID,
											 displayName,
											 pCharacterInstance->GetGraphicThingInstancePtr(),
											 fTextTailHeight,
											 c_rColor);
	pTextTail->bIsStone = pCharacterInstance->IsStone() ? true : false;
	pTextTail->bIsEnemy = (pCharacterInstance->IsEnemy() && !pCharacterInstance->IsPC() && !pCharacterInstance->IsStone()) ? true : false;
	pTextTail->bIsPC = (pCharacterInstance->IsPC() && !pCharacterInstance->IsPoly()) ? true : false;

	CGraphicTextInstance * pTextInstance = pTextTail->pTextInstance;
	if (CPythonSystem::Instance().IsShowOutline())
	{
		pTextInstance->SetOutline(true);
		pTextInstance->SetOutLineColor(0.0f, 0.0f, 0.0f, 1.0f);
	}
	else
		pTextInstance->SetOutline(false);
	pTextInstance->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_BOTTOM);

	pTextTail->pMarkInstance=NULL;
	pTextTail->pGuildNameTextInstance=NULL;
	pTextTail->pTitleTextInstance=NULL;
	pTextTail->pLevelTextInstance=NULL;
#ifdef ENABLE_AFK_SYSTEM
	pTextTail->pAfkTextInstance=NULL;
#endif
#if defined(__BL_BATTLE_ROYALE__)
	pTextTail->pBattleRoyaleCrownImageInstance = NULL;

	if (pCharacterInstance->IsAffect(CInstanceBase::AFFECT_BATTLE_ROYALE_CROWN))
	{
		CGraphicImage* pImage = (CGraphicImage*)CResourceManager::Instance().GetResourcePointer(PythonBattleRoyaleManager::Instance().GetCrownImagePath().c_str());
		pTextTail->pBattleRoyaleCrownImageInstance = CGraphicImageInstance::New();
		pTextTail->pBattleRoyaleCrownImageInstance->SetImagePointer(pImage);
	}
#endif
#if defined(WJ_COMBAT_ZONE)
	pTextTail->pCombatZoneRankInstance=NULL;
#endif
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
	pTextTail->pLanguageInstance=NULL;
#endif
#ifdef ENABLE_PLAYTIME_ICON
	pTextTail->pPlayTimeInstance=NULL;
#endif
#ifdef __ARENA_LEAGUE__
	pTextTail->pArenaLeagueDivisionInstance=NULL;
	pTextTail->pArenaLeagueDivisionTitleInstance=NULL;
#endif
#ifdef __ACHIEVEMENT__
	pTextTail->pAchievementTitleTextInstance=NULL;
#endif
#ifdef ENABLE_GAME_STATISTICS
	pTextTail->pRankingNamePlateBgInstance=NULL;
	pTextTail->pRankingNamePlateInstance=NULL;
	pTextTail->pRankingNamePlateTextInstance=NULL;
	pTextTail->bRankingTitlePlace=0;
	pTextTail->bRankingSpriteFrame=0;
	pTextTail->dwRankingSpriteTime=0;
#endif
#ifdef ENABLE_FIX_GUILD_NONAME
	pTextTail->dwGuildID = dwGuildID;
#endif
	if (0 != dwGuildID)
	{
		pTextTail->pMarkInstance = CGraphicMarkInstance::New();

		DWORD dwMarkID = CGuildMarkManager::Instance().GetMarkID(dwGuildID);

		if (dwMarkID != CGuildMarkManager::INVALID_MARK_ID)
		{
			std::string markImagePath;

			if (CGuildMarkManager::Instance().GetMarkImageFilename(dwMarkID / CGuildMarkImage::MARK_TOTAL_COUNT, markImagePath))
			{
				pTextTail->pMarkInstance->SetImageFileName(markImagePath.c_str());
				pTextTail->pMarkInstance->Load();
				pTextTail->pMarkInstance->SetIndex(dwMarkID % CGuildMarkImage::MARK_TOTAL_COUNT);
			}
		}

		std::string strGuildName;
		if (!CPythonGuild::Instance().GetGuildName(dwGuildID, &strGuildName))
#ifdef ENABLE_FIX_GUILD_NONAME
			strGuildName.clear();
#else
			strGuildName = "Noname";
#endif
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
		if (dwNewIsGuildName == 3)
			strGuildName.insert(0, ENABLE_SHOW_LIDER_AND_GENERAL_GUILD_VALUE1);
		else if (dwNewIsGuildName == 2)
			strGuildName.insert(0, ENABLE_SHOW_LIDER_AND_GENERAL_GUILD_VALUE2);
#endif

		CGraphicTextInstance *& prGuildNameInstance = pTextTail->pGuildNameTextInstance;
		prGuildNameInstance = CGraphicTextInstance::New();
		prGuildNameInstance->SetTextPointer(ms_pFont);
		prGuildNameInstance->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_CENTER);
		prGuildNameInstance->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_BOTTOM);
		prGuildNameInstance->SetValue(strGuildName.c_str());
		prGuildNameInstance->SetOutline(true);
		
#ifdef __GUILD_NAMECOLOR_SYSTEM__
		BYTE bStatus = 0;
		BYTE bColorsText[4] = {255, 255, 255, 0};
		BYTE bColorsOutline[5] = {0, 0, 0, 255, 0};
		
		if (CPythonGuild::Instance().GetGuildNameColor(dwGuildID, &bStatus, bColorsText, bColorsOutline) && bStatus > 0)
		{
			prGuildNameInstance->SetColor(bColorsText[0] / 255.0f, bColorsText[1] / 255.0f, bColorsText[2] / 255.0f);
			prGuildNameInstance->SetOutLineColor(bColorsOutline[0] / 255.0f, bColorsOutline[1] / 255.0f, bColorsOutline[2] / 255.0f, bColorsOutline[3] / 255.0f);
		}
		else
#endif
		{
			prGuildNameInstance->SetColor(c_TextTail_Guild_Name_Color.r, c_TextTail_Guild_Name_Color.g, c_TextTail_Guild_Name_Color.b);
			prGuildNameInstance->SetOutLineColor(0.0f, 0.0f, 0.0f, 1.0f);
		}
		
		prGuildNameInstance->Update();
	}

#if defined(WJ_COMBAT_ZONE)	
	if (pCharacterInstance->IsPC())
	{
		BYTE iCombatZoneRankID = pCharacterInstance->GetCombatZoneRank();
		switch (iCombatZoneRankID)
		{
			case 1:
			case 2:
			case 3:
			{
				pTextTail->pCombatZoneRankInstance = CGraphicImageInstance::New();
				char c_pszRank[256];
				sprintf(c_pszRank, "d:/ymir work/effect/etc/ranking_battle/ranker_%d.tga", iCombatZoneRankID);
				pTextTail->pCombatZoneRankInstance->SetImagePointer((CGraphicImage*)CResourceManager::Instance().GetResourcePointer(c_pszRank));
			}
			break;
		}
	}
#endif

	m_CharacterTextTailMap.insert(TTextTailMap::value_type(dwVirtualID, pTextTail));

#ifdef ENABLE_LEGENDARY_METIN_STONE
	ApplyPendingStoneTimer(dwVirtualID);
#endif

#ifdef ENABLE_MULTILANGUAGE_SYSTEM
	if (pCharacterInstance->IsPC() && !pCharacterInstance->IsBuffi())
	{
		BYTE c_pszLang = pCharacterInstance->GetLanguage();
		const char* langlist[] = { "en","de","tr","pt","es","fr","ro","pl","it","cz","hu" };
		if (c_pszLang > 11 || c_pszLang == 0)
			c_pszLang = 1;

		char szPath[256];
		sprintf(szPath, "d:/ymir work/ui/language_flag/%s.tga", langlist[c_pszLang -1]);
		if (CResourceManager::Instance().IsFileExist(szPath, __FUNCTION__))
		{
			pTextTail->pLanguageInstance = CGraphicImageInstance::New();
			pTextTail->pLanguageInstance->SetImagePointer((CGraphicImage*)CResourceManager::Instance().GetResourcePointer(szPath));
		}
	}
#endif
#ifdef ENABLE_PLAYTIME_ICON
	if (pCharacterInstance->IsPC())
	{
		const char* rutbeIcon = pCharacterInstance->GetMyTimeIcon();
		if (rutbeIcon && rutbeIcon[0] != '\0')
		{
			CGraphicImage* pImage = (CGraphicImage*)CResourceManager::Instance().GetResourcePointer(rutbeIcon);
			if (pImage)
			{
				pTextTail->pPlayTimeInstance = CGraphicImageInstance::New();
				pTextTail->pPlayTimeInstance->SetImagePointer(pImage);
			}
		}
	}
#endif
#ifdef ENABLE_MOB_STACK_NAME
	if (pCharacterInstance->IsStone() || pCharacterInstance->IsEnemy())
		m_OriginalNameMap[dwVirtualID] = originalName;
#endif

	if (s_ShadowBanMarkVIDs.find(dwVirtualID) != s_ShadowBanMarkVIDs.end())
		AttachLevel(dwVirtualID, "[SHADOW BAN]", Color(1.0f, 0.15f, 0.15f, 1.0f));

#ifdef ENABLE_DEBUG_OVERLAY
	if (CMetinTraceDebug::Instance().IsEnabled() && pCharacterInstance->IsStone())
	{
		const bool bOutline = CPythonSystem::Instance().IsShowOutline() ? true : false;
		CMetinTraceDebug::Instance().OnTextTailRegister(
			dwVirtualID, fTextTailHeight, bOutline, displayName);
	}
#endif
	return true;
}

#ifdef ENABLE_EXTENDED_ITEMNAME_ON_GROUND
void CPythonTextTail::RegisterItemTextTail(DWORD VirtualID, const char * c_szText, int ownerTime, CGraphicObjectInstance * pOwner, const Color itemColor)
#else
void CPythonTextTail::RegisterItemTextTail(DWORD VirtualID, const char * c_szText, CGraphicObjectInstance * pOwner)
#endif
{
#ifdef __DEBUG
	char szName[256];
	spritnf(szName, "%s[%d]", c_szText, VirtualID);
#endif

#ifdef ENABLE_EXTENDED_ITEMNAME_ON_GROUND
	TTextTail * pTextTail = RegisterTextTail(VirtualID, c_szText, pOwner, c_TextTail_Name_Position, itemColor);
	pTextTail->ownerTime = ownerTime;
	pTextTail->ownerName = "";
	pTextTail->isMineItem = false;
#else
	Color c_d3dColor = c_TextTail_Item_Color;
	TTextTail * pTextTail = RegisterTextTail(VirtualID, c_szText, pOwner, c_TextTail_Name_Position, c_d3dColor);
#endif
	m_ItemTextTailMap.insert(TTextTailMap::value_type(VirtualID, pTextTail));
}


void CPythonTextTail::RegisterChatTail(DWORD VirtualID, const char * c_szChat)
{
	CInstanceBase * pCharacterInstance = CPythonCharacterManager::Instance().GetInstancePtr(VirtualID);

	if (!pCharacterInstance)
		return;

	TChatTailMap::iterator itor = m_ChatTailMap.find(VirtualID);

	if (m_ChatTailMap.end() != itor)
	{
		TTextTail * pTextTail = itor->second;

		pTextTail->pTextInstance->SetValue(c_szChat);
		pTextTail->pTextInstance->Update();
		pTextTail->Color = c_TextTail_Chat_Color;
		pTextTail->pTextInstance->SetColor(c_TextTail_Chat_Color);

		// TEXTTAIL_LIVINGTIME_CONTROL
		pTextTail->LivingTime = CTimer::Instance().GetCurrentMillisecond() + TextTail_GetLivingTime();
		// END_OF_TEXTTAIL_LIVINGTIME_CONTROL

		pTextTail->bNameFlag = TRUE;

		return;
	}

	TTextTail * pTextTail = RegisterTextTail(VirtualID,
											 c_szChat,
											 pCharacterInstance->GetGraphicThingInstancePtr(),
#ifdef ENABLE_STABLE_PC_TEXTTAIL_HEIGHT
											 GetCharacterTextTailHeight(pCharacterInstance),
#else
											 pCharacterInstance->GetGraphicThingInstanceRef().GetHeight() + 10.0f,
#endif
											 c_TextTail_Chat_Color);


	// TEXTTAIL_LIVINGTIME_CONTROL
	pTextTail->LivingTime = CTimer::Instance().GetCurrentMillisecond() + TextTail_GetLivingTime();
	// END_OF_TEXTTAIL_LIVINGTIME_CONTROL

	pTextTail->bNameFlag = TRUE;
	pTextTail->pTextInstance->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_BOTTOM);
	m_ChatTailMap.insert(TTextTailMap::value_type(VirtualID, pTextTail));
}

void CPythonTextTail::RegisterInfoTail(DWORD VirtualID, const char * c_szChat)
{
	CInstanceBase * pCharacterInstance = CPythonCharacterManager::Instance().GetInstancePtr(VirtualID);

	if (!pCharacterInstance)
		return;

	TChatTailMap::iterator itor = m_ChatTailMap.find(VirtualID);

	if (m_ChatTailMap.end() != itor)
	{
		TTextTail * pTextTail = itor->second;

		pTextTail->pTextInstance->SetValue(c_szChat);
		pTextTail->pTextInstance->Update();
		pTextTail->Color = c_TextTail_Info_Color;
		pTextTail->pTextInstance->SetColor(c_TextTail_Info_Color);

		// TEXTTAIL_LIVINGTIME_CONTROL
		pTextTail->LivingTime = CTimer::Instance().GetCurrentMillisecond() + TextTail_GetLivingTime();
		// END_OF_TEXTTAIL_LIVINGTIME_CONTROL

		pTextTail->bNameFlag = FALSE;

		return;
	}

	TTextTail * pTextTail = RegisterTextTail(VirtualID,
											 c_szChat,
											 pCharacterInstance->GetGraphicThingInstancePtr(),
#ifdef ENABLE_STABLE_PC_TEXTTAIL_HEIGHT
											 GetCharacterTextTailHeight(pCharacterInstance),
#else
											 pCharacterInstance->GetGraphicThingInstanceRef().GetHeight() + 10.0f,
#endif
											 c_TextTail_Info_Color);

	// TEXTTAIL_LIVINGTIME_CONTROL
	pTextTail->LivingTime = CTimer::Instance().GetCurrentMillisecond() + TextTail_GetLivingTime();
	// END_OF_TEXTTAIL_LIVINGTIME_CONTROL

	pTextTail->bNameFlag = FALSE;
	pTextTail->pTextInstance->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_BOTTOM);
	m_ChatTailMap.insert(TTextTailMap::value_type(VirtualID, pTextTail));
}

bool CPythonTextTail::GetTextTailPosition(DWORD dwVID, float* px, float* py, float* pz)
{
	TTextTailMap::iterator itorCharacter = m_CharacterTextTailMap.find(dwVID);

	if (m_CharacterTextTailMap.end() == itorCharacter)
	{
		return false;
	}

	TTextTail * pTextTail = itorCharacter->second;
	*px=pTextTail->x;
	*py=pTextTail->y;
	*pz=pTextTail->z;

	return true;
}

bool CPythonTextTail::IsChatTextTail(DWORD dwVID)
{
	TChatTailMap::iterator itorChat = m_ChatTailMap.find(dwVID);

	if (m_ChatTailMap.end() == itorChat)
		return false;

	return true;
}

void CPythonTextTail::SetCharacterTextTailColor(DWORD VirtualID, const Color & c_rColor)
{
	TTextTailMap::iterator itorCharacter = m_CharacterTextTailMap.find(VirtualID);

	if (m_CharacterTextTailMap.end() == itorCharacter)
		return;

	TTextTail * pTextTail = itorCharacter->second;
	pTextTail->pTextInstance->SetColor(c_rColor);
	pTextTail->Color = c_rColor;
}

#ifdef __GUILD_NAMECOLOR_SYSTEM__
void CPythonTextTail::SetGuildNameColor(DWORD VirtualID)
{
	TTextTailMap::iterator itorCharacter = m_CharacterTextTailMap.find(VirtualID);
	if (m_CharacterTextTailMap.end() == itorCharacter)
		return;

	TTextTail * pTextTail = itorCharacter->second;
	if (!pTextTail->pGuildNameTextInstance)
		return;

	CInstanceBase* pInstance = CPythonCharacterManager::Instance().GetInstancePtr(VirtualID);
	if (!pInstance)
		return;

	DWORD dwGuildID = pInstance->GetGuildID();
	if (dwGuildID == 0)
		return;

	BYTE bStatus = 0;
	BYTE bColorsText[4] = {255, 255, 255, 0};
	BYTE bColorsOutline[5] = {0, 0, 0, 255, 0};

	// Make sure outline is enabled
	pTextTail->pGuildNameTextInstance->SetOutline(true);

	if (CPythonGuild::Instance().GetGuildNameColor(dwGuildID, &bStatus, bColorsText, bColorsOutline) && bStatus > 0)
	{
		pTextTail->pGuildNameTextInstance->SetColor(bColorsText[0] / 255.0f, bColorsText[1] / 255.0f, bColorsText[2] / 255.0f);
		pTextTail->pGuildNameTextInstance->SetOutLineColor(bColorsOutline[0] / 255.0f, bColorsOutline[1] / 255.0f, bColorsOutline[2] / 255.0f, bColorsOutline[3] / 255.0f);
	}
	else
	{
		pTextTail->pGuildNameTextInstance->SetColor(c_TextTail_Guild_Name_Color.r, c_TextTail_Guild_Name_Color.g, c_TextTail_Guild_Name_Color.b);
		pTextTail->pGuildNameTextInstance->SetOutLineColor(0.0f, 0.0f, 0.0f, 1.0f);
	}
	
	pTextTail->pGuildNameTextInstance->Update();
}
#endif

#ifdef ENABLE_EXTENDED_ITEMNAME_ON_GROUND
void CPythonTextTail::SetItemTextTailOwner(DWORD dwVID, const char * c_szName, bool isRealName)
#else
void CPythonTextTail::SetItemTextTailOwner(DWORD dwVID, const char * c_szName)
#endif
{
	TTextTailMap::iterator itor = m_ItemTextTailMap.find(dwVID);
	if (m_ItemTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

#ifndef ENABLE_EXTENDED_ITEMNAME_ON_GROUND
	if (strlen(c_szName) > 0)
#endif
	{
		if (!pTextTail->pOwnerTextInstance)
			pTextTail->pOwnerTextInstance = CGraphicTextInstance::New();

#ifdef ENABLE_EXTENDED_ITEMNAME_ON_GROUND
		if (isRealName)
		{
			pTextTail->ownerName = c_szName;
			CInstanceBase* pInstance = CPythonCharacterManager::Instance().GetMainInstancePtr();
			if (pInstance)
			{
				if (!strcmp(pInstance->GetNameString(), c_szName))
					pTextTail->isMineItem = true;
				else
					pTextTail->isMineItem = false;
			}
		}
#endif

		pTextTail->pOwnerTextInstance->SetTextPointer(ms_pFont);
		pTextTail->pOwnerTextInstance->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_CENTER);
		pTextTail->pOwnerTextInstance->SetValue(c_szName);
#ifdef ENABLE_EXTENDED_ITEMNAME_ON_GROUND
		pTextTail->pOwnerTextInstance->SetColor(Color(1.0f, 1.0f, 1.0f, 1.0f));
#else
		pTextTail->pOwnerTextInstance->SetColor(1.0f, 1.0f, 0.0f);
#endif

		pTextTail->pOwnerTextInstance->Update();

		int xOwnerSize, yOwnerSize;
		pTextTail->pOwnerTextInstance->GetTextSize(&xOwnerSize, &yOwnerSize);
		pTextTail->yStart = -2.0f;
#ifdef ENABLE_EXTENDED_ITEMNAME_ON_GROUND
		pTextTail->yEnd = float(yOwnerSize + 4)*2;
#else
		pTextTail->yEnd += float(yOwnerSize + 4);
#endif
		pTextTail->xStart = fMIN(pTextTail->xStart, float(-xOwnerSize / 2 - 1));
		pTextTail->xEnd = fMAX(pTextTail->xEnd, float(xOwnerSize / 2 + 1));

		
	}
#ifndef ENABLE_EXTENDED_ITEMNAME_ON_GROUND
	else
	{
		if (pTextTail->pOwnerTextInstance)
		{
			CGraphicTextInstance::Delete(pTextTail->pOwnerTextInstance);
			pTextTail->pOwnerTextInstance = NULL;
		}

		int xSize, ySize;
		pTextTail->pTextInstance->GetTextSize(&xSize, &ySize);
		pTextTail->xStart	= (float) (-xSize / 2 - 2);
		pTextTail->yStart	= -2.0f;
		pTextTail->xEnd		= (float) (xSize / 2 + 2);
		pTextTail->yEnd		= (float) ySize;
	}
#endif
}

void CPythonTextTail::DeleteCharacterTextTail(DWORD VirtualID)
{
	TTextTailMap::iterator itorCharacter = m_CharacterTextTailMap.find(VirtualID);
	TTextTailMap::iterator itorChat = m_ChatTailMap.find(VirtualID);

	if (m_CharacterTextTailMap.end() != itorCharacter)
	{
		DeleteTextTail(itorCharacter->second);
		m_CharacterTextTailMap.erase(itorCharacter);
	}
	// Missing entry is normal: Register early-out, already detached, or VID remap.
	// Do not spam syserr (esp. VID 0 on select / create / destroy).

	if (m_ChatTailMap.end() != itorChat)
	{
		DeleteTextTail(itorChat->second);
		m_ChatTailMap.erase(itorChat);
	}

#ifdef ENABLE_MOB_STACK_NAME
	m_OriginalNameMap.erase(VirtualID);
	m_kLastStackLabelMap.erase(VirtualID);
	m_kStackAnchorWorldMap.erase(VirtualID);
#endif

}

void CPythonTextTail::DeleteItemTextTail(DWORD VirtualID)
{
	TTextTailMap::iterator itor = m_ItemTextTailMap.find(VirtualID);

	if (m_ItemTextTailMap.end() == itor)
	{
		Tracef(" CPythonTextTail::DeleteItemTextTail - None Item Text Tail\n");
		return;
	}

	DeleteTextTail(itor->second);
	m_ItemTextTailMap.erase(itor);
}

CPythonTextTail::TTextTail * CPythonTextTail::RegisterTextTail(DWORD dwVirtualID, const char * c_szText, CGraphicObjectInstance * pOwner, float fHeight, const Color & c_rColor, const char* displayName)
{
	TTextTail * pTextTail = m_TextTailPool.Alloc();

	pTextTail->dwVirtualID = dwVirtualID;
	pTextTail->pOwner = pOwner;
	pTextTail->pTextInstance = CGraphicTextInstance::New();
	pTextTail->pOwnerTextInstance = NULL;
	pTextTail->fHeight = fHeight;
#ifdef ENABLE_FIX_GUILD_NONAME
	pTextTail->dwGuildID = 0;
#endif

	const char* textToDisplay = displayName ? displayName : c_szText;

	pTextTail->pTextInstance->SetTextPointer(ms_pFont);
	pTextTail->pTextInstance->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_CENTER);
	pTextTail->pTextInstance->SetValue(textToDisplay);
	pTextTail->pTextInstance->SetColor(c_rColor.r, c_rColor.g, c_rColor.b);
	pTextTail->pTextInstance->Update();

	int xSize, ySize;
	pTextTail->pTextInstance->GetTextSize(&xSize, &ySize);
	pTextTail->xStart				= (float) (-xSize / 2 - 2);
	pTextTail->yStart				= -2.0f;
	pTextTail->xEnd					= (float) (xSize / 2 + 2);
	pTextTail->yEnd					= (float) ySize;
	pTextTail->Color				= c_rColor;
	pTextTail->fDistanceFromPlayer	= 0.0f;
	pTextTail->x = -100.0f;
	pTextTail->y = -100.0f;
	pTextTail->z = 0.0f;
	pTextTail->xArranged = -9999.0f;
	pTextTail->yArranged = -9999.0f;
	pTextTail->zArranged = 0.0f;
	pTextTail->bArrangeValid = false;
	pTextTail->bChromeLayoutValid = false;
	pTextTail->bIsStone = false;
	pTextTail->bIsEnemy = false;
	pTextTail->bIsPC = false;
	pTextTail->bStoneNameActive = true;
	pTextTail->pMarkInstance = NULL;
	pTextTail->pGuildNameTextInstance = NULL;
	pTextTail->pTitleTextInstance = NULL;
	pTextTail->bForceTitleOutline = false;
	pTextTail->dwTitleOutlineColor = 0;
	pTextTail->pLevelTextInstance = NULL;
#ifdef ENABLE_AFK_SYSTEM
	pTextTail->pAfkTextInstance = NULL;
#endif
#if defined(__BL_BATTLE_ROYALE__)
	pTextTail->pBattleRoyaleCrownImageInstance = NULL;
#endif
#if defined(WJ_COMBAT_ZONE)
	pTextTail->pCombatZoneRankInstance = NULL;
#endif
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
	pTextTail->pLanguageInstance = NULL;
#endif
#ifdef ENABLE_PLAYTIME_ICON
	pTextTail->pPlayTimeInstance = NULL;
#endif
#ifdef __ARENA_LEAGUE__
	pTextTail->pArenaLeagueDivisionInstance = NULL;
	pTextTail->pArenaLeagueDivisionTitleInstance = NULL;
#endif
#ifdef __ACHIEVEMENT__
	pTextTail->pAchievementTitleTextInstance = NULL;
#endif
#ifdef ENABLE_GAME_STATISTICS
	pTextTail->pRankingNamePlateBgInstance = NULL;
	pTextTail->pRankingNamePlateInstance = NULL;
	pTextTail->pRankingNamePlateTextInstance = NULL;
	pTextTail->bRankingTitlePlace = 0;
	pTextTail->bRankingSpriteFrame = 0;
	pTextTail->dwRankingSpriteTime = 0;
#endif
#ifdef ENABLE_LEGENDARY_METIN_STONE
	pTextTail->pTimerTextInstance = NULL;
	pTextTail->dwTimerEndTime = 0;
#endif
	return pTextTail;
}

void CPythonTextTail::DeleteTextTail(TTextTail * pTextTail)
{
	if (!pTextTail)
		return;

	// Drop from showing containers before Free — same-frame Arrange/Render can
	// still walk the list after DetachTextTail and hit a recycled pool object.
	m_CharacterTextTailList.remove(pTextTail);
	m_CharacterTextTailSet.erase(pTextTail);
	m_ItemTextTailList.remove(pTextTail);
	m_ItemTextTailShownSet.erase(pTextTail);

	if (pTextTail->pTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pTextInstance);
		pTextTail->pTextInstance = NULL;
	}
	if (pTextTail->pOwnerTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pOwnerTextInstance);
		pTextTail->pOwnerTextInstance = NULL;
	}
	if (pTextTail->pMarkInstance)
	{
		CGraphicMarkInstance::Delete(pTextTail->pMarkInstance);
		pTextTail->pMarkInstance = NULL;
	}
	if (pTextTail->pGuildNameTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pGuildNameTextInstance);
		pTextTail->pGuildNameTextInstance = NULL;
	}
	if (pTextTail->pTitleTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pTitleTextInstance);
		pTextTail->pTitleTextInstance = NULL;
	}
#ifdef ENABLE_AFK_SYSTEM
	if (pTextTail->pAfkTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pAfkTextInstance);
		pTextTail->pAfkTextInstance = NULL;
	}
#endif
	if (pTextTail->pLevelTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pLevelTextInstance);
		pTextTail->pLevelTextInstance = NULL;
	}
#if defined(__BL_BATTLE_ROYALE__)
	if (pTextTail->pBattleRoyaleCrownImageInstance)
	{
		CGraphicImageInstance::Delete(pTextTail->pBattleRoyaleCrownImageInstance);
		pTextTail->pBattleRoyaleCrownImageInstance = NULL;
	}
#endif
#if defined(WJ_COMBAT_ZONE)
	if (pTextTail->pCombatZoneRankInstance)
	{
		CGraphicImageInstance::Delete(pTextTail->pCombatZoneRankInstance);
		pTextTail->pCombatZoneRankInstance = NULL;
	}
#endif
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
	if (pTextTail->pLanguageInstance)
	{
		CGraphicImageInstance::Delete(pTextTail->pLanguageInstance);
		pTextTail->pLanguageInstance = NULL;
	}
#endif
#ifdef ENABLE_PLAYTIME_ICON
	if (pTextTail->pPlayTimeInstance)
	{
		CGraphicImageInstance::Delete(pTextTail->pPlayTimeInstance);
		pTextTail->pPlayTimeInstance = NULL;
	}
#endif
#ifdef __ARENA_LEAGUE__
	if (pTextTail->pArenaLeagueDivisionInstance)
	{
		CGraphicImageInstance::Delete(pTextTail->pArenaLeagueDivisionInstance);
		pTextTail->pArenaLeagueDivisionInstance = NULL;
	}
	if (pTextTail->pArenaLeagueDivisionTitleInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pArenaLeagueDivisionTitleInstance);
		pTextTail->pArenaLeagueDivisionTitleInstance = NULL;
	}
#endif
#ifdef __ACHIEVEMENT__
	if (pTextTail->pAchievementTitleTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pAchievementTitleTextInstance);
		pTextTail->pAchievementTitleTextInstance = NULL;
	}
#endif
#ifdef ENABLE_GAME_STATISTICS
	if (pTextTail->pRankingNamePlateBgInstance)
	{
		CGraphicImageInstance::Delete(pTextTail->pRankingNamePlateBgInstance);
		pTextTail->pRankingNamePlateBgInstance = NULL;
	}
	if (pTextTail->pRankingNamePlateInstance)
	{
		CGraphicImageInstance::Delete(pTextTail->pRankingNamePlateInstance);
		pTextTail->pRankingNamePlateInstance = NULL;
	}
	if (pTextTail->pRankingNamePlateTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pRankingNamePlateTextInstance);
		pTextTail->pRankingNamePlateTextInstance = NULL;
	}
#endif
#ifdef ENABLE_LEGENDARY_METIN_STONE
	if (pTextTail->pTimerTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pTimerTextInstance);
		pTextTail->pTimerTextInstance = NULL;
	}
	pTextTail->dwTimerEndTime = 0;
#endif
	m_TextTailPool.Free(pTextTail);
}

int CPythonTextTail::Pick(int ixMouse, int iyMouse)
{
	for (TTextTailMap::iterator itor = m_ItemTextTailMap.begin(); itor != m_ItemTextTailMap.end(); ++itor)
	{
		TTextTail * pTextTail = itor->second;

		if (ixMouse >= pTextTail->x + pTextTail->xStart && ixMouse <= pTextTail->x + pTextTail->xEnd &&
			iyMouse >= pTextTail->y + pTextTail->yStart && iyMouse <= pTextTail->y + pTextTail->yEnd)
		{
			SelectItemName(itor->first);
			return (itor->first);
		}
	}

	return -1;
}

void CPythonTextTail::SelectItemName(DWORD dwVirtualID)
{
	TTextTailMap::iterator itor = m_ItemTextTailMap.find(dwVirtualID);

	if (m_ItemTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;
	pTextTail->pTextInstance->SetColor(0.1f, 0.9f, 0.1f);
}

void CPythonTextTail::AttachTitle(DWORD dwVID, const char * c_szName, const Color & c_rColor, DWORD dwOutlineColor)
{
	if (!bPKTitleEnable)
		return;

	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	CGraphicTextInstance *& prTitle = pTextTail->pTitleTextInstance;
	if (!prTitle)
	{
		prTitle = CGraphicTextInstance::New();
		prTitle->SetTextPointer(ms_pFont);

		if (LocaleService_IsEUROPE())
			prTitle->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_RIGHT);
		else
			prTitle->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_CENTER);
		prTitle->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_BOTTOM);
	}

	prTitle->SetValue(c_szName);
	prTitle->SetColor(c_rColor.r, c_rColor.g, c_rColor.b);

	// Legenda (or forced outline): always draw outline with given color.
	if (dwOutlineColor)
	{
		pTextTail->bForceTitleOutline = true;
		pTextTail->dwTitleOutlineColor = dwOutlineColor;
		prTitle->SetOutline(true);
		prTitle->SetOutLineColor(dwOutlineColor);
	}
	else
	{
		pTextTail->bForceTitleOutline = false;
		pTextTail->dwTitleOutlineColor = 0;
		if (CPythonSystem::Instance().IsShowOutline())
		{
			prTitle->SetOutline(true);
			prTitle->SetOutLineColor(0.0f, 0.0f, 0.0f, 1.0f);
		}
		else
		{
			prTitle->SetOutline(false);
		}
	}

	prTitle->Update();
	pTextTail->bArrangeValid = false;
	pTextTail->bChromeLayoutValid = false;
}

void CPythonTextTail::DetachTitle(DWORD dwVID)
{
	if (!bPKTitleEnable)
		return;

	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	if (pTextTail->pTitleTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pTitleTextInstance);
		pTextTail->pTitleTextInstance = NULL;
	}
	pTextTail->bForceTitleOutline = false;
	pTextTail->dwTitleOutlineColor = 0;
	pTextTail->bArrangeValid = false;
	pTextTail->bChromeLayoutValid = false;
}

#ifdef ENABLE_AFK_SYSTEM
void CPythonTextTail::SetAfkTag(const char * c_szText)
{
	if (c_szText && c_szText[0])
		m_strAfkTag = c_szText;
	else
		m_strAfkTag = "[AFK]";
}

void CPythonTextTail::AttachAfk(DWORD dwVID)
{
	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	CGraphicTextInstance *& prAfk = pTextTail->pAfkTextInstance;
	if (!prAfk)
	{
		prAfk = CGraphicTextInstance::New();
		prAfk->SetTextPointer(ms_pFont);
		prAfk->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_CENTER);
		prAfk->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_BOTTOM);
		prAfk->SetOutline(true);
		prAfk->SetOutLineColor(0.0f, 0.0f, 0.0f, 1.0f);
	}

	prAfk->SetValue(m_strAfkTag.c_str());
	prAfk->SetColor(1.0f, 0.85f, 0.25f);
	prAfk->Update();
}

void CPythonTextTail::DetachAfk(DWORD dwVID)
{
	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	if (pTextTail->pAfkTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pAfkTextInstance);
		pTextTail->pAfkTextInstance = NULL;
	}
}
#endif

#ifdef __ACHIEVEMENT__
void CPythonTextTail::AttachAchievementTitle(DWORD dwVID, const char* c_szName, const Color& c_rColor, const Color* pOutlineColor)
{
	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	if (pTextTail->pAchievementTitleTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pAchievementTitleTextInstance);
		pTextTail->pAchievementTitleTextInstance = NULL;
	}

	pTextTail->pAchievementTitleTextInstance = CGraphicTextInstance::New();
	pTextTail->pAchievementTitleTextInstance->SetTextPointer(ms_pFont);
	pTextTail->pAchievementTitleTextInstance->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_CENTER);
	pTextTail->pAchievementTitleTextInstance->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_BOTTOM);
	pTextTail->pAchievementTitleTextInstance->SetOutline(true);
	pTextTail->pAchievementTitleTextInstance->SetValue(c_szName);
	pTextTail->pAchievementTitleTextInstance->SetColor(c_rColor.r, c_rColor.g, c_rColor.b);
	if (pOutlineColor)
		pTextTail->pAchievementTitleTextInstance->SetOutLineColor(pOutlineColor->r, pOutlineColor->g, pOutlineColor->b, pOutlineColor->a);
	pTextTail->pAchievementTitleTextInstance->Update();
}

void CPythonTextTail::DetachAchievementTitle(DWORD dwVID)
{
	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	if (pTextTail->pAchievementTitleTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pAchievementTitleTextInstance);
		pTextTail->pAchievementTitleTextInstance = NULL;
	}
}
#endif

#ifdef ENABLE_GAME_STATISTICS
void CPythonTextTail::AttachRankingNamePlate(DWORD dwVID, BYTE bPlace, const char* c_szText, const Color& c_rColor)
{
	if (bPlace < 1 || bPlace > 3 || !c_szText || !c_szText[0])
	{
		DetachRankingNamePlate(dwVID);
		return;
	}

	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail* pTextTail = itor->second;
	pTextTail->bRankingTitlePlace = bPlace;
	pTextTail->bRankingSpriteFrame = 0;
	pTextTail->dwRankingSpriteTime = ELTimer_GetMSec();

	// Origins mapping: sprites_1000->title_cat_3, sprites_1001->title_cat_1, sprites_1002->title_cat_2
	static const BYTE s_abTitleCatByPlace[4] = { 0, 3, 1, 2 };

	char szBg[128];
	_snprintf(szBg, sizeof(szBg),
		"d:/ymir work/ui/game/title/title_cat_%u.png",
		(unsigned)s_abTitleCatByPlace[bPlace]);

	CResource* pBgResource = CResourceManager::Instance().GetResourcePointer(szBg);
	if (!pBgResource || !pBgResource->IsType(CGraphicImage::Type()))
	{
		TraceError("AttachRankingNamePlate: missing background %s", szBg);
		DetachRankingNamePlate(dwVID);
		return;
	}

	char szSprite[128];
	_snprintf(szSprite, sizeof(szSprite),
		"d:/ymir work/ui/game/title/titles/sprites_%d/00.sub",
		1000 + (bPlace - 1));

	CResource* pResource = CResourceManager::Instance().GetResourcePointer(szSprite);
	if (!pResource || !pResource->IsType(CGraphicImage::Type()))
	{
		TraceError("AttachRankingNamePlate: missing sprite %s", szSprite);
		DetachRankingNamePlate(dwVID);
		return;
	}

	if (!pTextTail->pRankingNamePlateBgInstance)
		pTextTail->pRankingNamePlateBgInstance = CGraphicImageInstance::New();
	pTextTail->pRankingNamePlateBgInstance->SetImagePointer(static_cast<CGraphicImage*>(pBgResource));
	pTextTail->pRankingNamePlateBgInstance->SetScale(1.0f, 1.0f);

	if (!pTextTail->pRankingNamePlateInstance)
		pTextTail->pRankingNamePlateInstance = CGraphicImageInstance::New();
	pTextTail->pRankingNamePlateInstance->SetImagePointer(static_cast<CGraphicImage*>(pResource));
	pTextTail->pRankingNamePlateInstance->SetScale(2.0f, 2.0f);

	if (!pTextTail->pRankingNamePlateTextInstance)
	{
		pTextTail->pRankingNamePlateTextInstance = CGraphicTextInstance::New();
		pTextTail->pRankingNamePlateTextInstance->SetTextPointer(ms_pFont);
		pTextTail->pRankingNamePlateTextInstance->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_CENTER);
		pTextTail->pRankingNamePlateTextInstance->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_CENTER);
		pTextTail->pRankingNamePlateTextInstance->SetOutline(true);
		pTextTail->pRankingNamePlateTextInstance->SetOutLineColor(0.0f, 0.0f, 0.0f, 1.0f);
	}

	pTextTail->pRankingNamePlateTextInstance->SetValue(c_szText);
	pTextTail->pRankingNamePlateTextInstance->SetColor(c_rColor.r, c_rColor.g, c_rColor.b);
	pTextTail->pRankingNamePlateTextInstance->Update();
}

void CPythonTextTail::DetachRankingNamePlate(DWORD dwVID)
{
	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail* pTextTail = itor->second;
	pTextTail->bRankingTitlePlace = 0;
	pTextTail->bRankingSpriteFrame = 0;
	pTextTail->dwRankingSpriteTime = 0;

	if (pTextTail->pRankingNamePlateBgInstance)
	{
		CGraphicImageInstance::Delete(pTextTail->pRankingNamePlateBgInstance);
		pTextTail->pRankingNamePlateBgInstance = NULL;
	}
	if (pTextTail->pRankingNamePlateInstance)
	{
		CGraphicImageInstance::Delete(pTextTail->pRankingNamePlateInstance);
		pTextTail->pRankingNamePlateInstance = NULL;
	}
	if (pTextTail->pRankingNamePlateTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pRankingNamePlateTextInstance);
		pTextTail->pRankingNamePlateTextInstance = NULL;
	}
}
#endif

void CPythonTextTail::EnablePKTitle(BOOL bFlag)
{
	bPKTitleEnable = bFlag;
}

#ifdef ENABLE_FIX_GUILD_NONAME
void CPythonTextTail::UpdateGuildNameByID(DWORD dwGuildID, const char* c_szName)
{
	if (!c_szName || dwGuildID == 0)
		return;

	for (TTextTailMap::iterator it = m_CharacterTextTailMap.begin(); it != m_CharacterTextTailMap.end(); ++it)
	{
		TTextTail* pTextTail = it->second;
		if (!pTextTail)
			continue;
		if (pTextTail->dwGuildID != dwGuildID)
			continue;
		if (!pTextTail->pGuildNameTextInstance)
			continue;

		pTextTail->pGuildNameTextInstance->SetValue(c_szName);
		pTextTail->pGuildNameTextInstance->Update();
	}
}
#endif

#ifdef __GUILD_NAMECOLOR_SYSTEM__
void CPythonTextTail::UpdateGuildNameColor(DWORD dwGuildID)
{
	BYTE bStatus = 0;
	BYTE bColorsText[4] = {255, 255, 255, 0};
	BYTE bColorsOutline[5] = {0, 0, 0, 255, 0};
	
	bool bHasColor = CPythonGuild::Instance().GetGuildNameColor(dwGuildID, &bStatus, bColorsText, bColorsOutline) && bStatus > 0;
	
	//TraceError("UpdateGuildNameColor: GuildID=%d, Status=%d, HasColor=%d", dwGuildID, bStatus, bHasColor);
	//TraceError("  Text RGB: %d,%d,%d", bColorsText[0], bColorsText[1], bColorsText[2]);
	//TraceError("  Outline RGBA: %d,%d,%d,%d", bColorsOutline[0], bColorsOutline[1], bColorsOutline[2], bColorsOutline[3]);
	
	TTextTailMap::iterator itor = m_CharacterTextTailMap.begin();
	for (; itor != m_CharacterTextTailMap.end(); ++itor)
	{
		TTextTail* pTextTail = itor->second;
		if (!pTextTail->pGuildNameTextInstance)
			continue;
		
		CInstanceBase* pInstance = CPythonCharacterManager::Instance().GetInstancePtr(pTextTail->dwVirtualID);
		if (!pInstance)
			continue;
		
		if (pInstance->GetGuildID() == dwGuildID)
		{
			SetGuildNameColor(pTextTail->dwVirtualID);
		}
	}
}
#endif

void CPythonTextTail::AttachLevel(DWORD dwVID, const char * c_szText, const Color & c_rColor)
{
	if (!bPKTitleEnable)
		return;

	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	CGraphicTextInstance *& prLevel = pTextTail->pLevelTextInstance;
	if (!prLevel)
	{
		prLevel = CGraphicTextInstance::New();
		prLevel->SetTextPointer(ms_pFont);

		prLevel->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_RIGHT);
		prLevel->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_BOTTOM);
	}

	prLevel->SetValue(c_szText);
	prLevel->SetColor(c_rColor.r, c_rColor.g, c_rColor.b);
	prLevel->Update();
	pTextTail->bArrangeValid = false;
	pTextTail->bChromeLayoutValid = false;
}

void CPythonTextTail::DetachLevel(DWORD dwVID)
{
	if (!bPKTitleEnable)
		return;

	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	if (pTextTail->pLevelTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pLevelTextInstance);
		pTextTail->pLevelTextInstance = NULL;
	}
	pTextTail->bArrangeValid = false;
	pTextTail->bChromeLayoutValid = false;
}

void CPythonTextTail::SetShadowBanMark(DWORD dwVID, bool bMark)
{
	if (bMark)
	{
		s_ShadowBanMarkVIDs.insert(dwVID);
		AttachLevel(dwVID, "[SHADOW BAN]", Color(1.0f, 0.15f, 0.15f, 1.0f));
	}
	else
	{
		s_ShadowBanMarkVIDs.erase(dwVID);
		DetachLevel(dwVID);

		CInstanceBase * pInstance = CPythonCharacterManager::Instance().GetInstancePtr(dwVID);
		if (pInstance)
		{
#ifdef ENABLE_YOHARA_SYSTEM
			if (pInstance->GetConquerorLevel())
				pInstance->UpdateTextTailConquerorLevel(pInstance->GetConquerorLevel());
			else if (pInstance->GetLevel())
				pInstance->UpdateTextTailLevel(pInstance->GetLevel());
#else
			if (pInstance->GetLevel())
				pInstance->UpdateTextTailLevel(pInstance->GetLevel());
#endif
		}
	}
}

#ifdef __ARENA_LEAGUE__
void CPythonTextTail::AttachArenaLeagueDivision(DWORD dwVID, int iDivision)
{
	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	// Get the image index for this division
	int iImageIndex = CPythonArenaLeague::GetDivisionImageIndex(iDivision);

	// Build the image path - try different formats
	char szPath[256];
	const char* extensions[] = { "sub", "dds", "tga", "png" };
	bool bFound = false;
	
	for (int i = 0; i < 4 && !bFound; ++i)
	{
		sprintf(szPath, "d:/ymir work/ui/game/arena_league/division/title_%d.%s", iImageIndex, extensions[i]);
		if (CResourceManager::Instance().IsFileExist(szPath, __FUNCTION__))
		{
			bFound = true;
		}
	}
	
	if (!bFound)
		return;

	// Clean up existing icon instance if any
	if (pTextTail->pArenaLeagueDivisionInstance)
	{
		CGraphicImageInstance::Delete(pTextTail->pArenaLeagueDivisionInstance);
		pTextTail->pArenaLeagueDivisionInstance = NULL;
	}

	// Create new icon instance
	pTextTail->pArenaLeagueDivisionInstance = CGraphicImageInstance::New();
	pTextTail->pArenaLeagueDivisionInstance->SetImagePointer((CGraphicImage*)CResourceManager::Instance().GetResourcePointer(szPath));

	// Clean up existing title instance if any
	if (pTextTail->pArenaLeagueDivisionTitleInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pArenaLeagueDivisionTitleInstance);
		pTextTail->pArenaLeagueDivisionTitleInstance = NULL;
	}

	// Create the division title text
	const char* szDivisionName = CPythonArenaLeague::GetDivisionName(iDivision);
	pTextTail->pArenaLeagueDivisionTitleInstance = CGraphicTextInstance::New();
	pTextTail->pArenaLeagueDivisionTitleInstance->SetTextPointer(ms_pFont);
	pTextTail->pArenaLeagueDivisionTitleInstance->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_CENTER);
	pTextTail->pArenaLeagueDivisionTitleInstance->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_BOTTOM);
	pTextTail->pArenaLeagueDivisionTitleInstance->SetOutline(true);
	pTextTail->pArenaLeagueDivisionTitleInstance->SetValue(szDivisionName);
	
	// Set color based on division tier
	if (iDivision <= DIVISION_BRONZE_III)
		pTextTail->pArenaLeagueDivisionTitleInstance->SetColor(0.8f, 0.5f, 0.2f); // Bronze color
	else if (iDivision <= DIVISION_SILVER_III)
		pTextTail->pArenaLeagueDivisionTitleInstance->SetColor(0.75f, 0.75f, 0.75f); // Silver color
	else if (iDivision <= DIVISION_GOLD_III)
		pTextTail->pArenaLeagueDivisionTitleInstance->SetColor(1.0f, 0.84f, 0.0f); // Gold color
	else if (iDivision <= DIVISION_PLATINIUM_III)
		pTextTail->pArenaLeagueDivisionTitleInstance->SetColor(0.0f, 0.8f, 0.8f); // Platinum color (cyan)
	else if (iDivision <= DIVISION_DIAMOND_III)
		pTextTail->pArenaLeagueDivisionTitleInstance->SetColor(0.7f, 0.85f, 1.0f); // Diamond color (light blue)
	else if (iDivision == DIVISION_MASTER)
		pTextTail->pArenaLeagueDivisionTitleInstance->SetColor(0.6f, 0.3f, 0.9f); // Master color (purple)
	else if (iDivision == DIVISION_CHALLENGER)
		pTextTail->pArenaLeagueDivisionTitleInstance->SetColor(1.0f, 0.4f, 0.4f); // Challenger color (red/orange)
	else
		pTextTail->pArenaLeagueDivisionTitleInstance->SetColor(1.0f, 1.0f, 1.0f); // Default white
	
	pTextTail->pArenaLeagueDivisionTitleInstance->Update();
}

void CPythonTextTail::DetachArenaLeagueDivision(DWORD dwVID)
{
	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	if (pTextTail->pArenaLeagueDivisionInstance)
	{
		CGraphicImageInstance::Delete(pTextTail->pArenaLeagueDivisionInstance);
		pTextTail->pArenaLeagueDivisionInstance = NULL;
	}
	
	if (pTextTail->pArenaLeagueDivisionTitleInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pArenaLeagueDivisionTitleInstance);
		pTextTail->pArenaLeagueDivisionTitleInstance = NULL;
	}
}

void CPythonTextTail::UpdateArenaLeagueDivision(DWORD dwVID)
{
	// This function updates the division icon for the main player based on current MMR
	CInstanceBase * pMainInstance = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (!pMainInstance)
		return;

	// Only update for the main player
	if (pMainInstance->GetVirtualID() != dwVID)
		return;

	// Check if either emblem is enabled (prioritize SoloQ, then FlexQ)
	bool bShowEmblem = false;
	int iMMR = ARENA_LEAGUE_DEFAULT_MMR;
	
	if (CPythonArenaLeague::Instance().GetMMREmblem(TYPE_SOLOQ))
	{
		bShowEmblem = true;
		iMMR = CPythonArenaLeague::Instance().GetMMR(TYPE_SOLOQ);
	}
	else if (CPythonArenaLeague::Instance().GetMMREmblem(TYPE_FLEXQ))
	{
		bShowEmblem = true;
		iMMR = CPythonArenaLeague::Instance().GetMMR(TYPE_FLEXQ);
	}
	
	if (bShowEmblem)
	{
		// Get MMR and calculate division
		int iDivision = CPythonArenaLeague::GetDivisionByMMR(iMMR);
		AttachArenaLeagueDivision(dwVID, iDivision);
	}
	else
	{
		DetachArenaLeagueDivision(dwVID);
	}
}
#endif

#ifdef ENABLE_YOHARA_SYSTEM
void CPythonTextTail::AttachConquerorLevel(DWORD dwVID, const char* c_szText)
{
	if (!bPKTitleEnable)
		return;

	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail* pTextTail = itor->second;

	CGraphicTextInstance*& prLevel = pTextTail->pLevelTextInstance;
	if (!prLevel)
	{
		prLevel = CGraphicTextInstance::New();
		prLevel->SetTextPointer(ms_pFont);
		prLevel->SetOutline(true);

		prLevel->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_RIGHT);
		prLevel->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_BOTTOM);
	}

	prLevel->SetValue(c_szText);
	prLevel->SetColor(140.0f / 255.0f, 200.0f / 255.0f, 255.0f / 255.0f, 1.0f);
	prLevel->SetOutLineColor(140.0f / 255.0f * 0.5f, 200.0f / 255.0f * 0.5f, 255.0f / 255.0f * 0.5f, 1.0f);
	prLevel->Update();
}

#endif

#ifdef ENABLE_LEGENDARY_METIN_STONE
void CPythonTextTail::AttachStoneTimer(DWORD dwVID, DWORD dwEndTimestamp)
{
	TraceError("STONE_V4: AttachStoneTimer VID=%u EndTime=%u", dwVID, dwEndTimestamp);

	// Always store in persistent map regardless of text tail state
	m_StoneTimerMap[dwVID] = dwEndTimestamp;

	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
	{
		TraceError("STONE_V4: VID=%u text tail not yet in map", dwVID);
		m_PendingStoneTimerMap[dwVID] = dwEndTimestamp;
		return;
	}

	TTextTail * pTextTail = itor->second;
	pTextTail->dwTimerEndTime = dwEndTimestamp;
	pTextTail->bArrangeValid = false;
	pTextTail->bChromeLayoutValid = false;

	// Save original name
	if (m_StoneOrigNameMap.find(dwVID) == m_StoneOrigNameMap.end())
	{
		m_StoneOrigNameMap[dwVID] = pTextTail->pTextInstance->GetValueStringReference();
		TraceError("STONE_V4: VID=%u saved origName='%s' timerMap.size=%d",
			dwVID, m_StoneOrigNameMap[dwVID].c_str(), (int)m_StoneTimerMap.size());
	}
}

void CPythonTextTail::DetachStoneTimer(DWORD dwVID)
{
	// Remove from persistent maps
	m_StoneTimerMap.erase(dwVID);

	std::map<DWORD, std::string>::iterator itName = m_StoneOrigNameMap.find(dwVID);
	if (itName != m_StoneOrigNameMap.end())
	{
		TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
		if (itor != m_CharacterTextTailMap.end())
		{
			itor->second->pTextInstance->SetValue(itName->second.c_str());
			itor->second->pTextInstance->Update();
			itor->second->dwTimerEndTime = 0;
		}
		m_StoneOrigNameMap.erase(itName);
	}
}

void CPythonTextTail::ApplyPendingStoneTimer(DWORD dwVID)
{
	std::map<DWORD, DWORD>::iterator it = m_PendingStoneTimerMap.find(dwVID);
	if (it == m_PendingStoneTimerMap.end())
		return;

	DWORD dwEndTimestamp = it->second;
	m_PendingStoneTimerMap.erase(it);

	AttachStoneTimer(dwVID, dwEndTimestamp);
}

DWORD CPythonTextTail::GetStoneTimerEndTime(DWORD dwVID) const
{
	std::map<DWORD, DWORD>::const_iterator it = m_StoneTimerMap.find(dwVID);
	if (it == m_StoneTimerMap.end())
		return 0;
	return it->second;
}
#endif

void CPythonTextTail::Initialize()
{
	// DEFAULT_FONT
	//ms_pFont = (CGraphicText *)CResourceManager::Instance().GetTypeResourcePointer(g_strDefaultFontName.c_str());

	CGraphicText* pkDefaultFont = static_cast<CGraphicText*>(DefaultFont_GetResource());
	if (!pkDefaultFont)
	{
		TraceError("CPythonTextTail::Initialize - CANNOT_FIND_DEFAULT_FONT");
		return;
	}

	ms_pFont = pkDefaultFont;
	// END_OF_DEFAULT_FONT

	m_bNamesVisible = CPythonSystem::Instance().IsAlwaysShowName();
}

void CPythonTextTail::Destroy()
{
	m_TextTailPool.Clear();
}

void CPythonTextTail::Clear()
{
	m_CharacterTextTailMap.clear();
	m_CharacterTextTailList.clear();
	m_CharacterTextTailSet.clear();
	m_ItemTextTailMap.clear();
	m_ItemTextTailList.clear();
	m_ItemTextTailShownSet.clear();
	m_ChatTailMap.clear();

#ifdef ENABLE_LEGENDARY_METIN_STONE
	m_PendingStoneTimerMap.clear();
	m_StoneTimerMap.clear();
	m_StoneOrigNameMap.clear();
#endif
#ifdef ENABLE_MOB_STACK_NAME
	m_OriginalNameMap.clear();
	m_kStackCountMap.clear();
	m_kMemberToLeaderMap.clear();
	m_kLastStackLabelMap.clear();
	m_kStackAnchorWorldMap.clear();
#endif
#ifdef ENABLE_DEBUG_OVERLAY
	m_dwLastNameActive = 0;
	m_dwLastNameCulled = 0;
	m_dwLastNameRendered = 0;
	m_dwLastNameRenderSkipped = 0;
#endif
	m_TextTailPool.Clear();
}

CPythonTextTail::CPythonTextTail()
	: m_bNamesVisible(true)
{
#ifdef ENABLE_AFK_SYSTEM
	m_strAfkTag = "[AFK]";
#endif
	Clear();
}

CPythonTextTail::~CPythonTextTail()
{
	Destroy();
}
