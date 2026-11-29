#include "StdAfx.h"
#include "PythonPlayer.h"
#include "PythonApplication.h"
#include "PythonNetworkStream.h"
#include "Packet.h"

#include "../eterlib/Camera.h"
#include "../eterPythonLib/PythonGraphic.h"
#ifdef ENABLE_METIN_QUEUE_AREA_SELECTION
#include "../EterPythonLib/PythonWindowManager.h"
#endif

void CPythonPlayer::NEW_SetMouseMoveState(int eMBS)
{
	if (MBS_PRESS==eMBS)
	{
		NEW_MoveToMouseScreenDirection();

		m_isDirMov=true;
	}
	else if (MBS_CLICK==eMBS)
	{
		NEW_Stop();

		m_isDirMov=false;
	}
}

bool CPythonPlayer::NEW_MoveToMouseScreenDirection()
{
	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();

	long lMouseX;
	long lMouseY;
	rkWndMgr.GetMousePosition(lMouseX, lMouseY);

	long lScrWidth = rkWndMgr.GetScreenWidth();
	long lScrHeight = rkWndMgr.GetScreenHeight();
	float fMouseX=lMouseX/float(lScrWidth);
	float fMouseY=lMouseY/float(lScrHeight);

	float fDirRot;
	NEW_GetMouseDirRotation(fMouseX, fMouseY, &fDirRot);

#ifdef ENABLE_MOVIEMODE_CAMERA
	return NEW_MoveToDirection(fDirRot, false);
#else
	return NEW_MoveToDirection(fDirRot);
#endif
}

void CPythonPlayer::NEW_SetMouseCameraState(int eMBS)
{
	CPythonApplication & rkApp = CPythonApplication::Instance();
	CPythonBackground & rkBG = CPythonBackground::Instance();
	CCamera* pkCmrCur=CCameraManager::Instance().GetCurrentCamera();

	if (pkCmrCur)
	{
		if (MBS_PRESS==eMBS)
		{
			UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();

			long lMouseX;
			long lMouseY;
			rkWndMgr.GetMousePosition(lMouseX, lMouseY);

#ifdef ENABLE_UI_SCALE
			// OnMouseMove -> Camera::Drag uses physical client coords + SetCursorPos.
			// BeginDrag must use the same space or RMB camera warps the cursor (esp. right side at scale>100%).
			{
				const long lw = rkWndMgr.GetScreenWidth();
				const long lh = rkWndMgr.GetScreenHeight();
				const long pw = rkWndMgr.GetPhysicalWidth();
				const long ph = rkWndMgr.GetPhysicalHeight();
				if (lw > 0 && lh > 0 && pw > 0 && ph > 0)
				{
					lMouseX = pw * lMouseX / lw;
					lMouseY = ph * lMouseY / lh;
				}
			}
#endif

			pkCmrCur->BeginDrag(lMouseX, lMouseY);

			if ( !rkBG.IsMapReady() )
				return;

			rkApp.SetCursorNum(CPythonApplication::CAMERA_ROTATE);
			if ( CPythonApplication::CURSOR_MODE_HARDWARE == rkApp.GetCursorMode())
				rkApp.SetCursorVisible(FALSE, true);

		}
		else if (eMBS == MBS_CLICK)
		{
			bool isCameraDrag=pkCmrCur->EndDrag();

			if ( !rkBG.IsMapReady() )
				return;

			rkApp.SetCursorNum(CPythonApplication::NORMAL);
			if ( CPythonApplication::CURSOR_MODE_HARDWARE == rkApp.GetCursorMode())
				rkApp.SetCursorVisible(TRUE);

			if (!isCameraDrag)
			{
#ifdef __AUTO_QUQUE_ATTACK__
				// SHIFT + right click: optional add to queue (left click is primary when mode 4/5 is active)
				if (CPythonApplication::Instance().IsPressed(DIK_LSHIFT))
				{
					CInstanceBase* pkInstPicked;
					if (__GetPickedActorPtr(&pkInstPicked))
					{
						if (pkInstPicked->IsStone())
						{
							AutoFarmQuqueSet(true, pkInstPicked->GetVirtualID());
							return;
						}

						__ChangeTargetToPickedInstance();
						OpenCharacterMenu(pkInstPicked->GetVirtualID());
					}
				}
				else
#endif
				{
					__ChangeTargetToPickedInstance();
					CInstanceBase* pkInstPicked;
					if (__GetPickedActorPtr(&pkInstPicked))
					{
						OpenCharacterMenu(pkInstPicked->GetVirtualID());
					}
				}
			}
		}
	}
}

#ifdef __AUTO_QUQUE_ATTACK__
DWORD CPythonPlayer::GetAutoFarmTarget()
{
	return m_vecQuqueAutoAttack.size() ? m_vecQuqueAutoAttack[0] : 0;
}
bool CPythonPlayer::AutoFarmQuqueSet(const bool isAdd, const DWORD dwVirtualID)
{
	bool bShouldStop = false;

	if (isAdd)
	{
		if (std::find(m_vecQuqueAutoAttack.begin(), m_vecQuqueAutoAttack.end(), dwVirtualID) != m_vecQuqueAutoAttack.end())
		{
			PyCallClassMemberFunc(m_ppyGameWindow, "OnRecvQueueMsg", Py_BuildValue("(s)", "REMOVED"));
			AutoFarmQuqueSet(false, dwVirtualID);
			return false;
		}
		else if (m_vecQuqueAutoAttack.size() + 1 > bTotalQuqueAutoAttack)
		{
			PyCallClassMemberFunc(m_ppyGameWindow, "OnRecvQueueMsg", Py_BuildValue("(s)", "MAX"));
			return false;
		}

		PyCallClassMemberFunc(m_ppyGameWindow, "OnRecvQueueMsg", Py_BuildValue("(s)", "ADDED"));
		m_vecQuqueAutoAttack.emplace_back(dwVirtualID);
	}
	else
	{
		if (dwVirtualID == 0) {
			for (const auto& id : m_vecQuqueAutoAttack) {
				CInstanceBase* pkInstTarget = NEW_FindActorPtr(id);
				if (pkInstTarget) {
					pkInstTarget->SetQueueEntity(0);
					pkInstTarget->SetAutoFarmAffect(false);
				}
			}

			NEW_Stop();
			__ClearAutoAttackTargetActorID();
			__ClearTarget();
			__ClearReservedAction();

			m_vecQuqueAutoAttack.clear();
			AutoPathClear();
			PyCallClassMemberFunc(m_ppyGameWindow, "RefreshMetinQueueCount", Py_BuildValue("(ii)", 0, 3));
			return false;
		}
		const auto it = std::find(m_vecQuqueAutoAttack.begin(), m_vecQuqueAutoAttack.end(), dwVirtualID);
		if (it == m_vecQuqueAutoAttack.end())
			return false;

		const bool bWasFront = (!m_vecQuqueAutoAttack.empty() && m_vecQuqueAutoAttack.front() == dwVirtualID);
		bShouldStop =
			bWasFront ||
			(__GetTargetVID() == dwVirtualID) ||
			(m_dwAutoAttackTargetVID == dwVirtualID) ||
			(m_dwVIDReserved == dwVirtualID);

		m_vecQuqueAutoAttack.erase(it);
	}

	CInstanceBase* pkInstTarget = NEW_FindActorPtr(dwVirtualID);
	if (pkInstTarget)
	{
		// Queue flag BEFORE affect — UpdateAttachingInstances distance exception
		// keys off GetQueueElement()==1 (metin queue visible at any range).
		pkInstTarget->SetQueueEntity(isAdd ? 1 : 0);
		pkInstTarget->SetAutoFarmAffect(isAdd);
	}

	if (!isAdd && bShouldStop)
	{
		NEW_Stop();
		__ClearAutoAttackTargetActorID();
		__ClearTarget();
		__ClearReservedAction();
	}

	PyCallClassMemberFunc(m_ppyGameWindow, "RefreshMetinQueueCount", Py_BuildValue("(ii)", dwVirtualID, isAdd ? 1 : 2));
	return true;
}

#ifdef ENABLE_METIN_QUEUE_AREA_SELECTION
void CPythonPlayer::AutoFarmQueueSelectScreenRect(long lLeft, long lTop, long lRight, long lBottom, bool bRemoveMode, int& rAdded, int& rRemoved)
{
	rAdded = 0;
	rRemoved = 0;

	if (lLeft > lRight)
		std::swap(lLeft, lRight);
	if (lTop > lBottom)
		std::swap(lTop, lBottom);

	struct SMetinCandidate
	{
		DWORD dwVID;
		float fDistanceSq;
		bool bInQueue;
	};

	std::vector<SMetinCandidate> kCandidates;
	CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();
	CInstanceBase* pkMain = NEW_GetMainActorPtr();
	TPixelPosition kMainPosition;
	if (pkMain)
		pkMain->NEW_GetPixelPosition(&kMainPosition);

	// Use screen bounds cached during world render (same approach as original system).
	for (CPythonCharacterManager::CharacterIterator it = rkChrMgr.CharacterInstanceBegin();
		it != rkChrMgr.CharacterInstanceEnd(); ++it)
	{
		CInstanceBase* pkInstance = *it;
		if (!pkInstance || !pkInstance->IsStone() || pkInstance->IsDead())
			continue;

		const DWORD dwVID = pkInstance->GetVirtualID();
		RECT kScreenBounds;
		if (!rkChrMgr.GetMetinQueueScreenBounds(dwVID, kScreenBounds))
			continue;
		if (kScreenBounds.right < lLeft || kScreenBounds.left > lRight ||
			kScreenBounds.bottom < lTop || kScreenBounds.top > lBottom)
			continue;

		TPixelPosition kPosition;
		pkInstance->NEW_GetPixelPosition(&kPosition);

		const float fDX = pkMain ? kPosition.x - kMainPosition.x : 0.0f;
		const float fDY = pkMain ? kPosition.y - kMainPosition.y : 0.0f;
		const bool bInQueue = std::find(m_vecQuqueAutoAttack.begin(), m_vecQuqueAutoAttack.end(), dwVID) != m_vecQuqueAutoAttack.end();
		SMetinCandidate kCandidate = { dwVID, fDX * fDX + fDY * fDY, bInQueue };
		kCandidates.push_back(kCandidate);
	}

	std::sort(kCandidates.begin(), kCandidates.end(), [](const SMetinCandidate& a, const SMetinCandidate& b) {
		return a.fDistanceSq < b.fDistanceSq;
	});

	if (bRemoveMode)
	{
		for (const SMetinCandidate& rkCandidate : kCandidates)
		{
			if (!rkCandidate.bInQueue)
				continue;
			if (AutoFarmQuqueSet(false, rkCandidate.dwVID))
				++rRemoved;
		}
	}
	else
	{
		for (const SMetinCandidate& rkCandidate : kCandidates)
		{
			if (rkCandidate.bInQueue)
				continue;
			if (m_vecQuqueAutoAttack.size() >= bTotalQuqueAutoAttack)
				break;
			if (AutoFarmQuqueSet(true, rkCandidate.dwVID))
				++rAdded;
		}
	}
}

void CPythonPlayer::PreviewMetinQueueScreenRect(long lLeft, long lTop, long lRight, long lBottom, bool bRemoveMode)
{
	m_vecMetinQueuePreviewVIDs.clear();
	m_bMetinQueuePreviewRemove = bRemoveMode;

	if (lLeft > lRight)
		std::swap(lLeft, lRight);
	if (lTop > lBottom)
		std::swap(lTop, lBottom);

	CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();
	for (CPythonCharacterManager::CharacterIterator it = rkChrMgr.CharacterInstanceBegin();
		it != rkChrMgr.CharacterInstanceEnd(); ++it)
	{
		CInstanceBase* pkInstance = *it;
		if (!pkInstance || !pkInstance->IsStone() || pkInstance->IsDead())
			continue;

		const DWORD dwVID = pkInstance->GetVirtualID();
		RECT kScreenBounds;
		if (!rkChrMgr.GetMetinQueueScreenBounds(dwVID, kScreenBounds))
			continue;
		if (kScreenBounds.right < lLeft || kScreenBounds.left > lRight ||
			kScreenBounds.bottom < lTop || kScreenBounds.top > lBottom)
			continue;

		const bool bInQueue = std::find(m_vecQuqueAutoAttack.begin(), m_vecQuqueAutoAttack.end(), dwVID) != m_vecQuqueAutoAttack.end();
		if (bRemoveMode)
		{
			if (!bInQueue)
				continue;
		}
		else if (bInQueue)
		{
			continue;
		}

		m_vecMetinQueuePreviewVIDs.push_back(dwVID);
	}
}

void CPythonPlayer::ClearMetinQueuePreview()
{
	m_vecMetinQueuePreviewVIDs.clear();
	m_bMetinQueuePreviewRemove = false;
}

bool CPythonPlayer::IsMetinQueuePreviewVID(DWORD dwVID) const
{
	return std::find(m_vecMetinQueuePreviewVIDs.begin(), m_vecMetinQueuePreviewVIDs.end(), dwVID) != m_vecMetinQueuePreviewVIDs.end();
}
#endif

void CPythonPlayer::AutoFarmLoop()
{
	CInstanceBase* pkInstMain = NEW_GetMainActorPtr();
	if (!pkInstMain)
		return;

	const DWORD dwNow = ELTimer_GetMSec();
	const bool bDismountMode = __IsLeftButtonQueueDismountMode();
	const bool bOnMount = __IsAutoFarmMounted(pkInstMain);
	const bool bMountCmdReady = (dwNow >= m_dwAutoFarmMountCoolTime);

	// Cleared force-remount once we are back on the horse/mount
	if (m_bAutoFarmForceRemount && bOnMount)
		m_bAutoFarmForceRemount = false;

	// After a broken stone: remount once to travel to next (or finish last kill)
	if (bDismountMode && m_bAutoFarmForceRemount && !bOnMount)
	{
		if (bMountCmdReady)
		{
			__ClearAutoAttackTargetActorID();
			__ClearReservedAction();
			__AutoFarmRequestRemount();
			m_dwAutoFarmMountCoolTime = dwNow + 400;
		}
		return;
	}

	// Idle queue: never auto-remount — allow manual CTRL+G dismount
	if (m_vecQuqueAutoAttack.empty())
	{
		m_bAutoFarmForceRemount = false;
		return;
	}

	if (pkInstMain->IsAttacking() && !(bDismountMode && bOnMount))
		return;

	const DWORD dwVirtualID = GetAutoFarmTarget();
	if (dwVirtualID == 0)
		return;

	CInstanceBase* pkInstStone = NEW_FindActorPtr(dwVirtualID);
	if (!pkInstStone || pkInstStone->IsDead() || !pkInstStone->IsStone())
	{
		AutoFarmQuqueSet(false, dwVirtualID);

		if (bDismountMode)
		{
			m_bAutoFarmForceRemount = true;
			__ClearAutoAttackTargetActorID();
			__ClearTarget();
			__ClearReservedAction();
			if (!__IsAutoFarmMounted(pkInstMain) && bMountCmdReady)
			{
				__AutoFarmRequestRemount();
				m_dwAutoFarmMountCoolTime = dwNow + 400;
			}
		}
		return;
	}

	const float fDist = pkInstMain->GetDistance(pkInstStone);

	if (bDismountMode)
	{
		// Dismount from movement (like CTRL+G mid-run) — no stop delay
		const float fDismountDist = 650.0f;

		if (__IsAutoFarmMounted(pkInstMain))
		{
			if (fDist <= fDismountDist)
			{
				if (bMountCmdReady)
				{
					__AutoFarmRequestDismount();
					m_dwAutoFarmMountCoolTime = dwNow + 200;
				}
				// Keep moving toward stone this frame; next ticks attack on foot
				if (!pkInstMain->IsWalking())
					pkInstMain->NEW_MoveToDestInstanceDirection(*pkInstStone);
				return;
			}

			if (!pkInstMain->IsWalking())
				pkInstMain->NEW_MoveToDestInstanceDirection(*pkInstStone);
			return;
		}

		// On foot + metin in queue but still far: remount and travel (e.g. just added target)
		if (fDist > fDismountDist)
		{
			if (bMountCmdReady)
			{
				__AutoFarmRequestRemount();
				m_dwAutoFarmMountCoolTime = dwNow + 400;
			}
			return;
		}

		// On foot near stone: attack immediately (do not wait for walk to end)
	}
	else if (pkInstMain->IsWalking())
	{
		return;
	}

	CInstanceBase* pkInstVictim = __GetTargetActorPtr();
	if (!pkInstVictim || pkInstVictim->IsDead() || pkInstVictim->GetVirtualID() != dwVirtualID)
	{
		SetTarget(pkInstStone->GetVirtualID());
		__OnPressActor(*pkInstMain, m_dwTargetVID, true);
		OpenCharacterMenu(pkInstStone->GetVirtualID());
	}
	else
	{
		if (pkInstMain->IsWaiting() || (bDismountMode && !pkInstMain->IsAttacking()))
		{
			SetTarget(pkInstVictim->GetVirtualID());
			__OnPressActor(*pkInstMain, m_dwTargetVID, true);
			OpenCharacterMenu(pkInstVictim->GetVirtualID());
		}
		__ReserveProcess_ClickActor();
	}
}
#endif


void CPythonPlayer::NEW_SetMouseSmartState(int eMBS, bool isAuto)
{
	CInstanceBase* pkInstMain=NEW_GetMainActorPtr();
	if (!pkInstMain) return;

#ifdef ENABLE_PVP_CAMERA_MODE
	if (GetCameraMode())
	{
		m_isSmtMov = false;
		return;
	}
#endif

	// PrivateShop
	if (IsOpenPrivateShop())
	{
		// ShopPacket �� ������ ��� ����
		m_isSmtMov=false;
		return;
	}

	// Emotion
	if (__IsProcessingEmotion())
	{
		return;
	}

	// AFFECT_STUN ó��
	if (pkInstMain->IsSleep())
	{
		return;
	}

	if (MBS_PRESS==eMBS)
	{
		m_isSmtMov=true;

		__OnPressSmart(*pkInstMain, isAuto);
	}
	else if (MBS_CLICK==eMBS)
	{
		m_isSmtMov=false;

		__OnClickSmart(*pkInstMain, isAuto);
	}
}

void CPythonPlayer::__OnPressSmart(CInstanceBase& rkInstMain, bool isAuto)
{
	DWORD dwPickedItemID;
	DWORD dwPickedActorID;
	TPixelPosition kPPosPickedGround;

	bool isPickedItemID=__GetPickedItemID(&dwPickedItemID);
	bool isPickedActorID=__GetPickedActorID(&dwPickedActorID);
	bool isPickedGroundPos=__GetPickedGroundPos(&kPPosPickedGround);

#ifdef __AUTO_QUQUE_ATTACK__
	// Queue mode 4/5: left click on metin adds/toggles queue (same feel as auto-attack left click)
	if (isAuto && __IsLeftButtonQueueMode() && isPickedActorID && dwPickedActorID != GetMainCharacterIndex())
	{
		CInstanceBase* pkInstPicked = NEW_FindActorPtr(dwPickedActorID);
		if (pkInstPicked && pkInstPicked->IsStone())
		{
			AutoFarmQuqueSet(true, pkInstPicked->GetVirtualID());
			return;
		}
	}
#endif

	if (isPickedItemID)
	{
		__OnPressItem(rkInstMain, dwPickedItemID);
	}
	else if (isPickedActorID && dwPickedActorID != GetMainCharacterIndex())
	{
		__OnPressActor(rkInstMain, dwPickedActorID, isAuto);
	}
#ifdef ENABLE_IKASHOP_RENEWAL
#ifdef ENABLE_IKASHOP_ENTITIES
	else if (CPythonIkarusShop::instance().CheckPickedShopEntity(nullptr))
		return;
#endif
#endif
	else if (isPickedGroundPos)
	{
		__OnPressGround(rkInstMain, kPPosPickedGround);
	}
	else
	{
		__OnPressScreen(rkInstMain);
	}
}

void CPythonPlayer::__OnClickSmart(CInstanceBase& rkInstMain, bool isAuto)
{
	DWORD dwPickedItemID;
	DWORD dwPickedActorID;
	TPixelPosition kPPosPickedGround;
	if (__GetPickedItemID(&dwPickedItemID))
	{
		__OnClickItem(rkInstMain, dwPickedItemID);
	}
	else if (__GetPickedActorID(&dwPickedActorID))
	{
#ifdef __AUTO_QUQUE_ATTACK__
		// Already handled on press — avoid toggle-off on click release
		if (isAuto && __IsLeftButtonQueueMode())
		{
			CInstanceBase* pkInstPicked = NEW_FindActorPtr(dwPickedActorID);
			if (pkInstPicked && pkInstPicked->IsStone())
				return;
		}
#endif
		__OnClickActor(rkInstMain, dwPickedActorID, isAuto);
	}
#ifdef ENABLE_IKASHOP_RENEWAL
#ifdef ENABLE_IKASHOP_ENTITIES
	else if (DWORD dwPickedShopVID = 0; CPythonIkarusShop::instance().CheckPickedShopEntity(&dwPickedShopVID))
		CPythonNetworkStream::instance().SendIkarusShopOnClickShopEntity(dwPickedShopVID);
#endif
#endif
	else if (__GetPickedGroundPos(&kPPosPickedGround))
	{
		__OnClickGround(rkInstMain, kPPosPickedGround);
	}
	else
	{
		rkInstMain.NEW_Stop();
	}
}

void CPythonPlayer::__ShowPickedEffect(const TPixelPosition& c_rkPPosPickedGround)
{
#ifdef __MOVIE_MODE__
	CInstanceBase* pkInstMain=NEW_GetMainActorPtr();
	if (!pkInstMain) return;

#ifdef ENABLE_PVP_CAMERA_MODE
	if (GetCameraMode())
		return;
#endif

	if (pkInstMain->IsMovieMode())
		return;
#endif
	NEW_ShowEffect(EFFECT_PICK, c_rkPPosPickedGround);
}

bool CPythonPlayer::NEW_SetMouseFunc(int eMBT, int eMBF)
{
	if (eMBT>=MBT_NUM)
		return false;

	m_aeMBFButton[eMBT]=eMBF;
	return true;
}

int CPythonPlayer::NEW_GetMouseFunc(int eMBT)
{
	if (eMBT>=MBT_NUM)
		return false;

	return m_aeMBFButton[eMBT];
}

void CPythonPlayer::SetQuickCameraMode(bool isEnable)
{
	if (isEnable)
	{
	}
	else
	{
		NEW_SetMouseCameraState(MBS_CLICK);
	}
}

bool CPythonPlayer::NEW_SetMouseState(int eMBT, int eMBS)
{
	if (eMBT>=MBT_NUM)
		return false;

	int eMBF = m_aeMBFButton[eMBT];

	switch (eMBF)
	{
		case MBF_MOVE:
			if (__CanMove())
				NEW_SetMouseMoveState(eMBS);
			break;
		case MBF_SMART:
			if (CPythonApplication::Instance().IsPressed(DIK_LCONTROL) || CPythonApplication::Instance().IsPressed(DIK_RCONTROL))
			{
				NEW_Attack();
			}
			else
			{
				NEW_SetMouseSmartState(eMBS, false);
			}
			break;
		case MBF_CAMERA:
			NEW_SetMouseCameraState(eMBS);
			break;
		case MBF_AUTO:
#ifdef __AUTO_QUQUE_ATTACK__
		case MBF_QUEUE_ON:
		case MBF_QUEUE_DISMOUNT:
#endif

			NEW_SetMouseSmartState(eMBS, true);
			break;
		case MBF_ATTACK:
			NEW_Attack();
			break;
		case MBF_SKILL:
			if (CPythonApplication::Instance().IsPressed(DIK_LCONTROL))
			{
				NEW_SetMouseCameraState(eMBS);
			}
			else
			{
				if (MBS_PRESS == eMBS)
				{
 					__ChangeTargetToPickedInstance();
					__UseCurrentSkill();
				}
			}
			break;
	}

	return true;
}

void CPythonPlayer::NEW_SetMouseMiddleButtonState(int eMBState)
{
	NEW_SetMouseCameraState(eMBState);
}



void CPythonPlayer::NEW_RefreshMouseWalkingDirection()
{
	CInstanceBase* pkInstMain = NEW_GetMainActorPtr();
	if (!pkInstMain) return;

	switch (m_eReservedMode)
	{
		case MODE_CLICK_ITEM:
		{
			CPythonItem& rkIT=CPythonItem::Instance();

			TPixelPosition kPPosPickedItem;
			if (rkIT.GetGroundItemPosition(m_dwIIDReserved, &kPPosPickedItem))
			{
				if (pkInstMain->NEW_GetDistanceFromDestPixelPosition(kPPosPickedItem)<20.0f)
				{
					CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();

					TPixelPosition kPPosCur;
					pkInstMain->NEW_GetPixelPosition(&kPPosCur);

					float fCurRot=pkInstMain->GetRotation();
					rkNetStream.SendCharacterStatePacket(kPPosCur,  fCurRot, CInstanceBase::FUNC_WAIT, 0);
					SendClickItemPacket(m_dwIIDReserved);

					pkInstMain->NEW_Stop();

					__ClearReservedAction();
				}
				else
				{
					pkInstMain->NEW_MoveToDestPixelPositionDirection(kPPosPickedItem);
				}
			}
			else
			{
				__ClearReservedAction();
			}

			break;
		}

		case MODE_CLICK_ACTOR:
		{
			__ReserveProcess_ClickActor();
			break;
		}

		case MODE_CLICK_POSITION:
		{
			if (!pkInstMain->isLock())
			if (NEW_IsEmptyReservedDelayTime(CPythonApplication::Instance().GetGlobalElapsedTime()))
			{
				pkInstMain->NEW_MoveToDestPixelPositionDirection(m_kPPosReserved);
				__ClearReservedAction();
			}
			break;
		}

		case MODE_USE_SKILL:
		{
			CInstanceBase* pkInstReserved=NEW_FindActorPtr(m_dwVIDReserved);
			if (pkInstReserved)
			{
				float fDistance=pkInstMain->GetDistance(pkInstReserved);

				// #0000806: [M2EU] ���濡�� ����(���ѱ�) źȯ�� ��ų ��� �ȵ�
				extern bool IS_HUGE_RACE(unsigned int vnum);
				if (IS_HUGE_RACE(pkInstReserved->GetRace())) // �Ŵ� ������ ������ ����
				{
					fDistance -= 200.0f; // TEMP: �ϴ� �ϵ� �ڵ� ó��. ���������δ� �ٿ�� ���Ǿ �����ؾ���
				}

				if (fDistance < float(m_dwSkillRangeReserved))
				{
					// ���� ���� Target �� �ٲ�� ���� ���� �ִ� - [levites]
					SetTarget(m_dwVIDReserved);
					if (__UseSkill(m_dwSkillSlotIndexReserved))
						__ClearReservedAction();
				}
				else
				{
					if (IsBackgroundAutomationActive())
					{
						TPixelPosition kDst;
						pkInstReserved->NEW_GetPixelPosition(&kDst);
						AutoPathMoveToPixelPosition(pkInstMain, kDst, pkInstReserved->GetVirtualID());
					}
					else
						pkInstMain->NEW_MoveToDestInstanceDirection(*pkInstReserved);
				}
			}
			else
			{
				__ClearReservedAction();
			}
			break;
		}
	}

	if (m_isSmtMov)
		__OnPressSmart(*pkInstMain, false);

	if (m_isDirMov)
		NEW_MoveToMouseScreenDirection();

	if (m_isDirKey)
		NEW_SetMultiDirKeyState(m_isLeft, m_isRight, m_isUp, m_isDown);

	if (m_isAtkKey)
		NEW_Attack();

	m_iComboOld=pkInstMain->GetComboIndex();
}

BOOL CPythonPlayer::__IsRightButtonSkillMode()
{
	return MBF_SKILL == m_aeMBFButton[MBT_RIGHT];
}

#ifdef __AUTO_QUQUE_ATTACK__
bool CPythonPlayer::__IsLeftButtonQueueMode()
{
	const int eFunc = m_aeMBFButton[MBT_LEFT];
	return (eFunc == MBF_QUEUE_ON || eFunc == MBF_QUEUE_DISMOUNT) ? true : false;
}

bool CPythonPlayer::__IsLeftButtonQueueDismountMode()
{
	return (m_aeMBFButton[MBT_LEFT] == MBF_QUEUE_DISMOUNT) ? true : false;
}

bool CPythonPlayer::__IsAutoFarmMounted(CInstanceBase* pkInst) const
{
	if (!pkInst)
		return false;

	// Classic horse / costume mount actor
	if (pkInst->IsMountingHorse())
		return true;

	if (pkInst->GetMountVnum() != 0)
		return true;

#ifdef ENABLE_STANDING_MOUNT
	if (pkInst->IsMountingHoverBoard())
		return true;
#endif

	// Fallback: horse/mount motion modes (covers delayed sync / special mounts)
	switch (pkInst->GetGraphicThingInstanceRef().GetMotionMode())
	{
	case CRaceMotionData::MODE_HORSE:
	case CRaceMotionData::MODE_HORSE_ONEHAND_SWORD:
	case CRaceMotionData::MODE_HORSE_TWOHAND_SWORD:
	case CRaceMotionData::MODE_HORSE_DUALHAND_SWORD:
	case CRaceMotionData::MODE_HORSE_BOW:
	case CRaceMotionData::MODE_HORSE_FAN:
	case CRaceMotionData::MODE_HORSE_BELL:
#ifdef ENABLE_WOLFMAN_CHARACTER
	case CRaceMotionData::MODE_HORSE_CLAW:
#endif
#ifdef ENABLE_STANDING_MOUNT
	case CRaceMotionData::MODE_HORSE_STAND:
	case CRaceMotionData::MODE_HORSE_STAND_SWORD:
	case CRaceMotionData::MODE_HORSE_STAND_TWOHAND_SWORD:
	case CRaceMotionData::MODE_HORSE_STAND_DUALHAND_SWORD:
	case CRaceMotionData::MODE_HORSE_STAND_BOW:
	case CRaceMotionData::MODE_HORSE_STAND_BOW_SPECIAL:
	case CRaceMotionData::MODE_HORSE_STAND_FAN:
	case CRaceMotionData::MODE_HORSE_STAND_BELL:
#endif
		return true;
	default:
		break;
	}

	return false;
}

void CPythonPlayer::__AutoFarmRequestDismount()
{
	// Same as CTRL+G while mounted: toggle ride off, keep costume mount equipped
	CPythonNetworkStream::Instance().SendChatPacket("/ride", CHAT_TYPE_TALKING);
}

void CPythonPlayer::__AutoFarmRequestRemount()
{
	// Same as CTRL+G while on foot: ride again (costume still equipped)
	CPythonNetworkStream::Instance().SendChatPacket("/ride", CHAT_TYPE_TALKING);
}
#endif
