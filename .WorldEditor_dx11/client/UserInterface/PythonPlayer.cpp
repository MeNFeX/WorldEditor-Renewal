#include "StdAfx.h"
#include "PythonPlayerEventHandler.h"
#include "PythonApplication.h"
#include "../eterPythonLib/PythonGraphic.h"
#include "PythonItem.h"
#include "PythonChat.h"
#include "PythonBackground.h"
#include "InstanceBase.h"
#include "../eterbase/Timer.h"
#include "AbstractPlayer.h"
#include "../gamelib/GameLibDefines.h"
#include "../PRTerrainLib/Terrain.h"
#include <algorithm>
#if defined(__GUILD_NAMECOLOR_SYSTEM__) || defined(ENABLE_SELL_ITEM)
#include "PythonNetworkStream.h"
#endif

#ifdef __AUTO_HUNT__
inline float GetDistanceNew(const Vector3& v1, const Vector3& v2)
{
	Vector3 vDiff = v1 - v2;
	return Vec3Length(&vDiff);
}

inline void split_argument(const char* c_szString, std::vector<std::string>& vecArgs, const char* c_szDelimiter)
{
	vecArgs.clear();
	std::string strData(c_szString);
	size_t pos = 0;
	std::string token;
	while ((pos = strData.find(c_szDelimiter)) != std::string::npos)
	{
		token = strData.substr(0, pos);
		vecArgs.push_back(token);
		strData.erase(0, pos + strlen(c_szDelimiter));
	}
	if (!strData.empty())
		vecArgs.push_back(strData);
}
#endif

const long long POINT_MAGIC_NUMBER = 0xe73ac1da;

void CPythonPlayer::SPlayerStatus::SetPoint(UINT ePoint, long long lPoint)
{
	m_alPoint[ePoint]=lPoint ^ POINT_MAGIC_NUMBER;
}

long long CPythonPlayer::SPlayerStatus::GetPoint(UINT ePoint)
{
	return m_alPoint[ePoint] ^ POINT_MAGIC_NUMBER;
}

bool CPythonPlayer::AffectIndexToSkillIndex(DWORD dwAffectIndex, DWORD * pdwSkillIndex)
{
	if (m_kMap_dwAffectIndexToSkillIndex.end() == m_kMap_dwAffectIndexToSkillIndex.find(dwAffectIndex))
		return false;

	*pdwSkillIndex = m_kMap_dwAffectIndexToSkillIndex[dwAffectIndex];
	return true;
}

bool CPythonPlayer::SkillIndexToAffectIndex(UINT uSkillIndex, UINT* puAffectIndex)
{
	if (!puAffectIndex)
		return false;

	static const DWORD s_ExcludeAffects[] = {
		CInstanceBase::AFFECT_JEONGWI,			// skill 3: reseteaza efectul in preview
		CInstanceBase::AFFECT_GONGPO,			// skill 64
		CInstanceBase::AFFECT_PABEOP,
		CInstanceBase::AFFECT_FALLEN_CHEONGEUN,
	};

	UINT uAffect = CInstanceBase::AFFECT_NUM;
	UINT uPerfectAffect = CInstanceBase::AFFECT_NUM;

	for (const auto& it : m_kMap_dwAffectIndexToSkillIndex)
	{
		if (it.second != uSkillIndex)
			continue;

		bool bExcluded = false;
		for (const DWORD dwExclude : s_ExcludeAffects)
		{
			if (it.first == dwExclude)
			{
				bExcluded = true;
				break;
			}
		}
		if (bExcluded)
			continue;

#ifdef ENABLE_PERFECT_BUFF
		const DWORD dwAffect = it.first;
		if (dwAffect == CInstanceBase::AFFECT_HOSIN_PERFECT
			|| dwAffect == CInstanceBase::AFFECT_BOHO_PERFECT
			|| dwAffect == CInstanceBase::AFFECT_KWAESOK_PERFECT
			|| dwAffect == CInstanceBase::AFFECT_GICHEON_PERFECT
			|| dwAffect == CInstanceBase::AFFECT_JEUNGRYEOK_PERFECT)
		{
			uPerfectAffect = static_cast<UINT>(dwAffect);
			continue;
		}
#endif

		uAffect = static_cast<UINT>(it.first);
	}

	if (uAffect < CInstanceBase::AFFECT_NUM)
	{
		*puAffectIndex = uAffect;
		return true;
	}

#ifdef ENABLE_PERFECT_BUFF
	if (uPerfectAffect < CInstanceBase::AFFECT_NUM)
	{
		*puAffectIndex = uPerfectAffect;
		return true;
	}
#endif

	return false;
}

namespace SkillPreviewKeepOnCharacter
{
	// Skill color preview: efect ramane pe model (aura/buff pe corp), fara re-play motion.
	// Keep Python SKILL_PREVIEW_KEEP_ON_CHARACTER in uiskillcolor.py in sync.
	static const UINT s_HardcodedSkillIdsStorage[] = {
		4, 19, 49, 63, 65,
		94, 95, 96, 110, 111,
		164, 165, 166, 167,
	};
	static const UINT* const s_pHardcodedSkillIds = s_HardcodedSkillIdsStorage;
	static const size_t s_HardcodedSkillIdsCount = sizeof(s_HardcodedSkillIdsStorage) / sizeof(UINT);

	bool IsListed(UINT uSkillIndex)
	{
		if (!s_pHardcodedSkillIds || s_HardcodedSkillIdsCount == 0)
			return false;

		for (size_t i = 0; i < s_HardcodedSkillIdsCount; ++i)
		{
			if (s_pHardcodedSkillIds[i] == uSkillIndex)
				return true;
		}
		return false;
	}
}

bool CPythonPlayer::SkillIndexNeedsKeepOnCharacterPreview(UINT uSkillIndex)
{
	UINT uAffect = CInstanceBase::AFFECT_NUM;
	if (SkillIndexToAffectIndex(uSkillIndex, &uAffect))
		return true;

	return SkillPreviewKeepOnCharacter::IsListed(uSkillIndex);
}

bool CPythonPlayer::AffectIndexToSkillSlotIndex(UINT uAffect, DWORD* pdwSkillSlotIndex)
{
	DWORD dwSkillIndex=m_kMap_dwAffectIndexToSkillIndex[uAffect];

	return GetSkillSlotIndex(dwSkillIndex, pdwSkillSlotIndex);
}

bool CPythonPlayer::__GetPickedActorPtr(CInstanceBase** ppkInstPicked)
{
	CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();
	CInstanceBase* pkInstPicked=rkChrMgr.OLD_GetPickedInstancePtr();
	if (!pkInstPicked)
		return false;

	*ppkInstPicked=pkInstPicked;
	return true;
}

bool CPythonPlayer::__GetPickedActorID(DWORD* pdwActorID)
{
	CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();
	return rkChrMgr.OLD_GetPickedInstanceVID(pdwActorID);
}

bool CPythonPlayer::__GetPickedItemID(DWORD* pdwItemID)
{
	CPythonItem& rkItemMgr=CPythonItem::Instance();
	return rkItemMgr.GetPickedItemID(pdwItemID);
}

bool CPythonPlayer::__GetPickedGroundPos(TPixelPosition* pkPPosPicked)
{
	CPythonBackground& rkBG=CPythonBackground::Instance();

	TPixelPosition kPPosPicked;
	if (rkBG.GetPickingPoint(pkPPosPicked))
	{
		pkPPosPicked->y=-pkPPosPicked->y;
		return true;
	}

	return false;
}

void CPythonPlayer::NEW_GetMainActorPosition(TPixelPosition* pkPPosActor)
{
	TPixelPosition kPPosMainActor;

	IAbstractPlayer& rkPlayer=IAbstractPlayer::GetSingleton();
	CInstanceBase * pInstance = rkPlayer.NEW_GetMainActorPtr();
	if (pInstance)
	{
		pInstance->NEW_GetPixelPosition(pkPPosActor);
	}
	else
	{
		CPythonApplication::Instance().GetCenterPosition(pkPPosActor);
	}
}



bool CPythonPlayer::RegisterEffect(DWORD dwEID, const char* c_szFileName, bool isCache)
{
	if (dwEID>=EFFECT_NUM)
		return false;

	CEffectManager& rkEftMgr=CEffectManager::Instance();
	rkEftMgr.RegisterEffect2(c_szFileName, &m_adwEffect[dwEID], isCache);
	return true;
}

void CPythonPlayer::NEW_ShowEffect(int dwEID, TPixelPosition kPPosDst)
{
	if (dwEID>=EFFECT_NUM)
		return;

	Vector3 kD3DVt3Pos(kPPosDst.x, -kPPosDst.y, kPPosDst.z);
	Vector3 kD3DVt3Dir(0.0f, 0.0f, 1.0f);

	CEffectManager& rkEftMgr=CEffectManager::Instance();
	rkEftMgr.CreateEffect(m_adwEffect[dwEID], kD3DVt3Pos, kD3DVt3Dir);
}

CInstanceBase* CPythonPlayer::NEW_FindActorPtr(DWORD dwVID)
{
	CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();
	return rkChrMgr.GetInstancePtr(dwVID);
}

CInstanceBase* CPythonPlayer::NEW_GetMainActorPtr()
{
	return NEW_FindActorPtr(m_dwMainCharacterIndex);
}

///////////////////////////////////////////////////////////////////////////////////////////

void CPythonPlayer::Update()
{
#ifdef __AUTO_HUNT__
	AutoHuntLoop();
#endif
	NEW_RefreshMouseWalkingDirection();
#ifdef __AUTO_QUQUE_ATTACK__
	AutoFarmLoop();
#endif
	CPythonPlayerEventHandler& rkPlayerEventHandler=CPythonPlayerEventHandler::GetSingleton();
	rkPlayerEventHandler.FlushVictimList();

	if (m_isDestPosition)
	{
		CInstanceBase * pInstance = NEW_GetMainActorPtr();
		if (pInstance)
		{
			TPixelPosition PixelPosition;
			pInstance->NEW_GetPixelPosition(&PixelPosition);

			if (abs(int(PixelPosition.x) - m_ixDestPos) + abs(int(PixelPosition.y) - m_iyDestPos) < 10000)
			{
				m_isDestPosition = FALSE;
			}
			else
			{
				if (CTimer::Instance().GetCurrentMillisecond() - m_iLastAlarmTime > 20000)
				{
					AlarmHaveToGo();
				}
			}
		}
	}

	if (m_isConsumingStamina)
	{
		float fElapsedTime = CTimer::Instance().GetElapsedSecond();
		m_fCurrentStamina -= (fElapsedTime * m_fConsumeStaminaPerSec);

		SetStatus(POINT_STAMINA, DWORD(m_fCurrentStamina));

		PyCallClassMemberFunc(m_ppyGameWindow, "RefreshStamina", Py_BuildValue("()"));
	}

	__Update_AutoAttack();
	__Update_NotifyGuildAreaEvent();
}

bool CPythonPlayer::__IsUsingChargeSkill()
{
	CInstanceBase * pkInstMain = NEW_GetMainActorPtr();
	if (!pkInstMain)
		return false;

	if (__CheckDashAffect(*pkInstMain))
		return true;

	if (MODE_USE_SKILL != m_eReservedMode)
		return false;

	if (m_dwSkillSlotIndexReserved >= SKILL_MAX_NUM)
		return false;

	TSkillInstance & rkSkillInst = m_playerStatus.aSkill[m_dwSkillSlotIndexReserved];

	CPythonSkill::TSkillData * pSkillData;
	if (!CPythonSkill::Instance().GetSkillData(rkSkillInst.dwIndex, &pSkillData))
		return false;

	return pSkillData->IsChargeSkill() ? true : false;
}

void CPythonPlayer::__Update_AutoAttack()
{
	if (0 == m_dwAutoAttackTargetVID)
		return;

	CInstanceBase * pkInstMain = NEW_GetMainActorPtr();
	if (!pkInstMain)
		return;

	// źȯ�� ���� �޷����� ���߿��� ��ŵ
	if (__IsUsingChargeSkill())
		return;

	CInstanceBase* pkInstVictim=NEW_FindActorPtr(m_dwAutoAttackTargetVID);
	if (!pkInstVictim)
	{
		__ClearAutoAttackTargetActorID();
	}
	else
	{
		if (pkInstVictim->IsDead())
		{
			__ClearAutoAttackTargetActorID();
		}
		else if (pkInstMain->IsMountingHorse() && !pkInstMain->CanAttackHorseLevel())
		{
			__ClearAutoAttackTargetActorID();
		}
		else if (pkInstMain->IsAttackableInstance(*pkInstVictim))
		{
			if (pkInstMain->IsSleep())
			{
				//TraceError("SKIP_AUTO_ATTACK_IN_SLEEPING");
			}
			else
			{
				__ReserveClickActor(m_dwAutoAttackTargetVID);
			}
		}
	}
}

void CPythonPlayer::__Update_NotifyGuildAreaEvent()
{
	CInstanceBase * pkInstMain = NEW_GetMainActorPtr();
	if (pkInstMain)
	{
		TPixelPosition kPixelPosition;
		pkInstMain->NEW_GetPixelPosition(&kPixelPosition);

		DWORD dwAreaID = CPythonMiniMap::Instance().GetGuildAreaID(
			ULONG(kPixelPosition.x), ULONG(kPixelPosition.y));

		if (dwAreaID != m_inGuildAreaID)
		{
			if (0xffffffff != dwAreaID)
			{
				PyCallClassMemberFunc(m_ppyGameWindow, "BINARY_Guild_EnterGuildArea", Py_BuildValue("(i)", dwAreaID));
			}
			else
			{
				PyCallClassMemberFunc(m_ppyGameWindow, "BINARY_Guild_ExitGuildArea", Py_BuildValue("(i)", dwAreaID));
			}

			m_inGuildAreaID = dwAreaID;
		}
	}
}

void CPythonPlayer::SetMainCharacterIndex(int iIndex)
{
	m_dwMainCharacterIndex = iIndex;

#ifdef ENABLE_PVP_CAMERA_MODE
	if (GetCameraMode())
		return;
#endif

	CInstanceBase* pkInstMain=NEW_GetMainActorPtr();
	if (pkInstMain)
	{
		CPythonPlayerEventHandler& rkPlayerEventHandler=CPythonPlayerEventHandler::GetSingleton();
		pkInstMain->SetEventHandler(&rkPlayerEventHandler);
	}
}

DWORD CPythonPlayer::GetMainCharacterIndex()
{
	return m_dwMainCharacterIndex;
}

bool CPythonPlayer::IsMainCharacterIndex(DWORD dwIndex)
{
	return (m_dwMainCharacterIndex == dwIndex);
}

DWORD CPythonPlayer::GetGuildID()
{
	CInstanceBase* pkInstMain=NEW_GetMainActorPtr();
	if (!pkInstMain)
		return 0xffffffff;

	return pkInstMain->GetGuildID();
}

void CPythonPlayer::SetWeaponPower(DWORD dwMinPower, DWORD dwMaxPower, DWORD dwMinMagicPower, DWORD dwMaxMagicPower, DWORD dwAddPower)
{
	m_dwWeaponMinPower=dwMinPower;
	m_dwWeaponMaxPower=dwMaxPower;
	m_dwWeaponMinMagicPower=dwMinMagicPower;
	m_dwWeaponMaxMagicPower=dwMaxMagicPower;
	m_dwWeaponAddPower=dwAddPower;

	__UpdateBattleStatus();
}

void CPythonPlayer::SetRace(DWORD dwRace)
{
	m_dwRace=dwRace;
}

DWORD CPythonPlayer::GetRace()
{
	return m_dwRace;
}

DWORD CPythonPlayer::__GetRaceStat()
{
	switch (GetRace())
	{
		case MAIN_RACE_WARRIOR_M:
		case MAIN_RACE_WARRIOR_W:
			return GetStatus(POINT_ST);
			break;
		case MAIN_RACE_ASSASSIN_M:
		case MAIN_RACE_ASSASSIN_W:
			return GetStatus(POINT_DX);
			break;
		case MAIN_RACE_SURA_M:
		case MAIN_RACE_SURA_W:
			return GetStatus(POINT_ST);
			break;
		case MAIN_RACE_SHAMAN_M:
		case MAIN_RACE_SHAMAN_W:
			return GetStatus(POINT_IQ);
			break;
#ifdef ENABLE_WOLFMAN_CHARACTER
		case MAIN_RACE_WOLFMAN_M:
			return GetStatus(POINT_DX);
			break;
#endif
	}
	return GetStatus(POINT_ST);
}

DWORD CPythonPlayer::__GetLevelAtk()
{
	return 2*GetStatus(POINT_LEVEL);
}

DWORD CPythonPlayer::__GetStatAtk()
{
	return (4*GetStatus(POINT_ST)+2*__GetRaceStat())/3;
}

DWORD CPythonPlayer::__GetWeaponAtk(DWORD dwWeaponPower)
{
	return 2*dwWeaponPower;
}

DWORD CPythonPlayer::__GetTotalAtk(DWORD dwWeaponPower, DWORD dwRefineBonus)
{
	DWORD dwLvAtk=__GetLevelAtk();
	DWORD dwStAtk=__GetStatAtk();

	/////

	DWORD dwWepAtk;
	DWORD dwTotalAtk;

	if (LocaleService_IsCHEONMA())
	{
		dwWepAtk = __GetWeaponAtk(dwWeaponPower+dwRefineBonus);
		dwTotalAtk = dwLvAtk+(dwStAtk+dwWepAtk)*(GetStatus(POINT_DX)+210)/300;
	}
	else
	{
		int hr = __GetHitRate();
		dwWepAtk = __GetWeaponAtk(dwWeaponPower+dwRefineBonus);
		dwTotalAtk = dwLvAtk+(dwStAtk+dwWepAtk)*hr/100;
	}

	return dwTotalAtk;
}

DWORD CPythonPlayer::__GetHitRate()
{
	int src = 0;

	if (LocaleService_IsCHEONMA())
	{
		src = GetStatus(POINT_DX);
	}
	else
	{
		src = (GetStatus(POINT_DX) * 4 + GetStatus(POINT_LEVEL) * 2)/6;
	}

	return 100*(min(150, src)+210)/300; //bug visual de stats
}

DWORD CPythonPlayer::__GetEvadeRate()
{
	return 30*(2*GetStatus(POINT_DX)+5)/(GetStatus(POINT_DX)+95);
}

void CPythonPlayer::__UpdateBattleStatus()
{
	m_playerStatus.SetPoint(POINT_NONE, 0);
	m_playerStatus.SetPoint(POINT_EVADE_RATE, __GetEvadeRate());
	m_playerStatus.SetPoint(POINT_HIT_RATE, __GetHitRate());
	m_playerStatus.SetPoint(POINT_MIN_WEP, m_dwWeaponMinPower+m_dwWeaponAddPower);
	m_playerStatus.SetPoint(POINT_MAX_WEP, m_dwWeaponMaxPower+m_dwWeaponAddPower);
	m_playerStatus.SetPoint(POINT_MIN_MAGIC_WEP, m_dwWeaponMinMagicPower+m_dwWeaponAddPower);
	m_playerStatus.SetPoint(POINT_MAX_MAGIC_WEP, m_dwWeaponMaxMagicPower+m_dwWeaponAddPower);
	m_playerStatus.SetPoint(POINT_MIN_ATK, __GetTotalAtk(m_dwWeaponMinPower, m_dwWeaponAddPower));
	m_playerStatus.SetPoint(POINT_MAX_ATK, __GetTotalAtk(m_dwWeaponMaxPower, m_dwWeaponAddPower));

#ifdef ENABLE_SASH_SYSTEM //change it with your sash define

	const TItemData * PItemData = GetItemData(TItemPos(INVENTORY, c_Costume_Slot_Sash));
	if (PItemData)
	{
		auto AbsorbedVnum = PItemData->alSockets[1];
		if (AbsorbedVnum != 0 && CItemManager::Instance().SelectItemData(AbsorbedVnum))
		{
			auto SelectedItemData = CItemManager::Instance().GetSelectedItemDataPointer();
			if (SelectedItemData->GetType() == CItemData::ITEM_TYPE_WEAPON || (SelectedItemData->GetType() == CItemData::ITEM_TYPE_COSTUME && SelectedItemData->GetSubType() == CItemData::COSTUME_WEAPON))
			{
				auto oldMinWep = m_playerStatus.GetPoint(POINT_MIN_WEP);
				auto oldMaxWep = m_playerStatus.GetPoint(POINT_MAX_WEP);

				auto oldMinMag = m_playerStatus.GetPoint(POINT_MIN_MAGIC_WEP);
				auto oldMaxMag = m_playerStatus.GetPoint(POINT_MAX_MAGIC_WEP);

				auto oldMinAtt = m_playerStatus.GetPoint(POINT_MIN_ATK);
				auto oldMaxAtt = m_playerStatus.GetPoint(POINT_MAX_ATK);

				double sashAbsorbPerc = static_cast<double>(PItemData->alSockets[0]);
				auto sashMinWep = static_cast<double>(SelectedItemData->GetValue(3) + SelectedItemData->GetValue(5)) * (sashAbsorbPerc/100.0) + 0.5;
				auto sashMaxWep = static_cast<double>(SelectedItemData->GetValue(4) + SelectedItemData->GetValue(5)) * (sashAbsorbPerc/100.0) + 0.5;
				auto sashMinMag = static_cast<double>(SelectedItemData->GetValue(1) + SelectedItemData->GetValue(5)) * (sashAbsorbPerc/100.0) + 0.5;
				auto sashMaxMag = static_cast<double>(SelectedItemData->GetValue(2) + SelectedItemData->GetValue(5)) * (sashAbsorbPerc/100.0) + 0.5;


				m_playerStatus.SetPoint(POINT_MIN_WEP, oldMinWep + sashMinWep);
				m_playerStatus.SetPoint(POINT_MAX_WEP, oldMaxWep + sashMaxWep);

				m_playerStatus.SetPoint(POINT_MIN_MAGIC_WEP, oldMinMag + sashMinMag);
				m_playerStatus.SetPoint(POINT_MAX_MAGIC_WEP, oldMaxMag + sashMaxMag);

				m_playerStatus.SetPoint(POINT_MIN_ATK, oldMinAtt + sashMinWep);
				m_playerStatus.SetPoint(POINT_MAX_ATK, oldMaxAtt + sashMaxWep);
			}
		}
	}
#endif

}

void CPythonPlayer::SetStatus(DWORD dwType, long long lValue)
{
	if (dwType >= POINT_MAX_NUM)
	{
		assert(!" CPythonPlayer::SetStatus - Strange Status Type!");
		Tracef("CPythonPlayer::SetStatus - Set Status Type Error\n");
		return;
	}

	if (dwType == POINT_LEVEL)
	{
		CInstanceBase* pkPlayer = NEW_GetMainActorPtr();

		if (pkPlayer)
		{
			pkPlayer->UpdateTextTailLevel(lValue);
#ifdef ENABLE_TEXT_LEVEL_REFRESH
			// basically, just for the /level command to refresh locally
			pkPlayer->SetLevel(lValue);
#endif
		}
	}
#ifdef ENABLE_YOHARA_SYSTEM
	else if (dwType == POINT_CONQUEROR_LEVEL)
	{
		CInstanceBase* pkPlayer = NEW_GetMainActorPtr();

		if (pkPlayer)
		{
			pkPlayer->UpdateTextTailConquerorLevel(lValue);
		}
	}
#endif
#ifdef USE_PREMIUM_AFFECT
	else if (dwType == POINT_PREMIUM_USER)
	{
		SetTotalAutoFarmCount(lValue > 0 ? 7 : 5);
	}
#endif
#ifdef __AUTO_QUQUE_ATTACK__
	else if (dwType == POINT_METIN_QUEUE)
	{
		SetTotalAutoFarmCount(lValue > 0 ? 5 : 3);
	}
#endif

	switch (dwType)
	{
		case POINT_MIN_WEP:
		case POINT_MAX_WEP:
		case POINT_MIN_ATK:
		case POINT_MAX_ATK:
		case POINT_HIT_RATE:
		case POINT_EVADE_RATE:
		case POINT_LEVEL:
		case POINT_ST:
		case POINT_DX:
		case POINT_IQ:
#ifdef ENABLE_YOHARA_SYSTEM
		case POINT_CONQUEROR_LEVEL:
		case POINT_SUNGMA_STR:
		case POINT_SUNGMA_HP:
		case POINT_SUNGMA_MOVE:
		case POINT_SUNGMA_IMMUNE:
#endif
			m_playerStatus.SetPoint(dwType, lValue);
			__UpdateBattleStatus();
			break;
		default:
			m_playerStatus.SetPoint(dwType, lValue);
			break;
	}
}

long long CPythonPlayer::GetStatus(DWORD dwType)
{
	if (dwType >= POINT_MAX_NUM)
	{
		assert(!" CPythonPlayer::GetStatus - Strange Status Type!");
		Tracef("CPythonPlayer::GetStatus - Get Status Type Error\n");
		return 0;
	}

	//TraceError("SUNGMA POINT : %d : %d", dwType, m_playerStatus.GetPoint(dwType));
	return m_playerStatus.GetPoint(dwType);
}

const char* CPythonPlayer::GetName()
{
	return m_stName.c_str();
}

void CPythonPlayer::SetName(const char *name)
{
m_stName = name;
}

void CPythonPlayer::NotifyDeletingCharacterInstance(DWORD dwVID)
{
	if (m_dwMainCharacterIndex == dwVID)
		m_dwMainCharacterIndex = 0;
}

void CPythonPlayer::NotifyCharacterDead(DWORD dwVID)
{
	if (__IsSameTargetVID(dwVID))
	{
		SetTarget(0);
		PyCallClassMemberFunc(m_ppyGameWindow, "CloseTargetBoard", Py_BuildValue("()"));
		CPythonGraphic::Instance().SetInterfaceRenderState();
	}
}

void CPythonPlayer::NotifyCharacterUpdate(DWORD dwVID)
{
	if (__IsSameTargetVID(dwVID))
	{
		CInstanceBase * pMainInstance = NEW_GetMainActorPtr();
		CInstanceBase * pTargetInstance = CPythonCharacterManager::Instance().GetInstancePtr(dwVID);
		if (pMainInstance && pTargetInstance)
		{
			if (!pMainInstance->IsTargetableInstance(*pTargetInstance))
			{
				SetTarget(0);
				PyCallClassMemberFunc(m_ppyGameWindow, "CloseTargetBoard", Py_BuildValue("()"));
			}
			else
			{
				PyCallClassMemberFunc(m_ppyGameWindow, "RefreshTargetBoardByVID", Py_BuildValue("(i)", dwVID));
			}
		}
	}
}

void CPythonPlayer::NotifyDeadMainCharacter()
{
	__ClearAutoAttackTargetActorID();
}

void CPythonPlayer::NotifyChangePKMode()
{
	PyCallClassMemberFunc(m_ppyGameWindow, "OnChangePKMode", Py_BuildValue("()"));
}

#ifdef ENABLE_AFK_SYSTEM
void CPythonPlayer::NotifyChangeAfkMode(bool bAfk)
{
	if (!m_ppyGameWindow)
		return;

	PyCallClassMemberFunc(m_ppyGameWindow, "AfkState", Py_BuildValue("(i)", bAfk ? 1 : 0));
}
#endif


void CPythonPlayer::MoveItemData(TItemPos SrcCell, TItemPos DstCell)
{
	if (!SrcCell.IsValidCell() || !DstCell.IsValidCell())
		return;

	TItemData src_item(*GetItemData(SrcCell));
	TItemData dst_item(*GetItemData(DstCell));
	SetItemData(DstCell, src_item);
	SetItemData(SrcCell, dst_item);
}

const TItemData * CPythonPlayer::GetItemData(TItemPos Cell) const
{
	if (!Cell.IsValidCell())
		return NULL;

	switch (Cell.window_type)
	{
	case INVENTORY:
	case EQUIPMENT:
		return &m_playerStatus.aItem[Cell.cell];
	case DRAGON_SOUL_INVENTORY:
		return &m_playerStatus.aDSItem[Cell.cell];
#ifdef ENABLE_SWITCHBOT
	case SWITCHBOT:
		return &m_playerStatus.aSwitchbotItem[Cell.cell];
#endif
#ifdef ENABLE_SPECIAL_STORAGE
	case UPGRADE_INVENTORY:
		return &m_playerStatus.aSSUItem[Cell.cell];
	case BOOK_INVENTORY:
		return &m_playerStatus.aSSBItem[Cell.cell];
	case STONE_INVENTORY:
		return &m_playerStatus.aSSSItem[Cell.cell];
	case CHANGE_INVENTORY:
		return &m_playerStatus.aSSCItem[Cell.cell];
	case COSTUME_INVENTORY:
		return &m_playerStatus.aCostumeItem[Cell.cell];
	case CHEST_INVENTORY:
		return &m_playerStatus.aChestItem[Cell.cell];
#endif
#ifdef ENABLE_SWITCHBOT_WORLDARD
	case SWITCHBOT:
		return &m_playerStatus.aSBItem[Cell.cell];
#endif

	default:
		return NULL;
	}
}

void CPythonPlayer::SetItemData(TItemPos Cell, const TItemData & c_rkItemInst)
{
	if (!Cell.IsValidCell())
		return;

	if (c_rkItemInst.vnum != 0)
	{
		CItemData * pItemData;
		if (!CItemManager::Instance().GetItemDataPointer(c_rkItemInst.vnum, &pItemData))
		{
			// Stale/missing item_proto entry — skip silently (was flooding syserr).
			return;
		}
	}

	switch (Cell.window_type)
	{
	case INVENTORY:
	case EQUIPMENT:
	{
#ifdef ENABLE_SELL_ITEM
		bool isNeedUpdate = false;
		if (CPythonNetworkStream::Instance().GetPhaseName() == "Game" &&
			m_playerStatus.aItem[Cell.cell].vnum != c_rkItemInst.vnum &&
			c_rkItemInst.vnum != 0)
			isNeedUpdate = true;
#endif
		m_playerStatus.aItem[Cell.cell] = c_rkItemInst;
#ifdef ENABLE_SELL_ITEM
		if (isNeedUpdate)
			PyCallClassMemberFunc(m_ppyGameWindow, "RefreshAutoSell", Py_BuildValue("(ii)", Cell.window_type, Cell.cell));
#endif
		break;
	}
	case DRAGON_SOUL_INVENTORY:
		m_playerStatus.aDSItem[Cell.cell] = c_rkItemInst;
		break;
#ifdef ENABLE_SWITCHBOT
	case SWITCHBOT:
		m_playerStatus.aSwitchbotItem[Cell.cell] = c_rkItemInst;
		break;
#endif
#ifdef ENABLE_SPECIAL_STORAGE
	case UPGRADE_INVENTORY:
	{
#ifdef ENABLE_SELL_ITEM
		bool isNeedUpdate = false;
		if (CPythonNetworkStream::Instance().GetPhaseName() == "Game" &&
			m_playerStatus.aSSUItem[Cell.cell].vnum != c_rkItemInst.vnum &&
			c_rkItemInst.vnum != 0)
			isNeedUpdate = true;
#endif
		m_playerStatus.aSSUItem[Cell.cell] = c_rkItemInst;
#ifdef ENABLE_SELL_ITEM
		if (isNeedUpdate)
			PyCallClassMemberFunc(m_ppyGameWindow, "RefreshAutoSell", Py_BuildValue("(ii)", Cell.window_type, Cell.cell));
#endif
		break;
	}
	case BOOK_INVENTORY:
	{
#ifdef ENABLE_SELL_ITEM
		bool isNeedUpdate = false;
		if (CPythonNetworkStream::Instance().GetPhaseName() == "Game" &&
			m_playerStatus.aSSBItem[Cell.cell].vnum != c_rkItemInst.vnum &&
			c_rkItemInst.vnum != 0)
			isNeedUpdate = true;
#endif
		m_playerStatus.aSSBItem[Cell.cell] = c_rkItemInst;
#ifdef ENABLE_SELL_ITEM
		if (isNeedUpdate)
			PyCallClassMemberFunc(m_ppyGameWindow, "RefreshAutoSell", Py_BuildValue("(ii)", Cell.window_type, Cell.cell));
#endif
		break;
	}
	case STONE_INVENTORY:
	{
#ifdef ENABLE_SELL_ITEM
		bool isNeedUpdate = false;
		if (CPythonNetworkStream::Instance().GetPhaseName() == "Game" &&
			m_playerStatus.aSSSItem[Cell.cell].vnum != c_rkItemInst.vnum &&
			c_rkItemInst.vnum != 0)
			isNeedUpdate = true;
#endif
		m_playerStatus.aSSSItem[Cell.cell] = c_rkItemInst;
#ifdef ENABLE_SELL_ITEM
		if (isNeedUpdate)
			PyCallClassMemberFunc(m_ppyGameWindow, "RefreshAutoSell", Py_BuildValue("(ii)", Cell.window_type, Cell.cell));
#endif
		break;
	}
	case CHANGE_INVENTORY:
	{
#ifdef ENABLE_SELL_ITEM
		bool isNeedUpdate = false;
		if (CPythonNetworkStream::Instance().GetPhaseName() == "Game" &&
			m_playerStatus.aSSCItem[Cell.cell].vnum != c_rkItemInst.vnum &&
			c_rkItemInst.vnum != 0)
			isNeedUpdate = true;
#endif
		m_playerStatus.aSSCItem[Cell.cell] = c_rkItemInst;
#ifdef ENABLE_SELL_ITEM
		if (isNeedUpdate)
			PyCallClassMemberFunc(m_ppyGameWindow, "RefreshAutoSell", Py_BuildValue("(ii)", Cell.window_type, Cell.cell));
#endif
		break;
	}
	case COSTUME_INVENTORY:
	{
#ifdef ENABLE_SELL_ITEM
		bool isNeedUpdate = false;
		if (CPythonNetworkStream::Instance().GetPhaseName() == "Game" &&
			m_playerStatus.aCostumeItem[Cell.cell].vnum != c_rkItemInst.vnum &&
			c_rkItemInst.vnum != 0)
			isNeedUpdate = true;
#endif
		m_playerStatus.aCostumeItem[Cell.cell] = c_rkItemInst;
#ifdef ENABLE_SELL_ITEM
		if (isNeedUpdate)
			PyCallClassMemberFunc(m_ppyGameWindow, "RefreshAutoSell", Py_BuildValue("(ii)", Cell.window_type, Cell.cell));
#endif
		break;
	}
	case CHEST_INVENTORY:
	{
#ifdef ENABLE_SELL_ITEM
		bool isNeedUpdate = false;
		if (CPythonNetworkStream::Instance().GetPhaseName() == "Game" &&
			m_playerStatus.aChestItem[Cell.cell].vnum != c_rkItemInst.vnum &&
			c_rkItemInst.vnum != 0)
			isNeedUpdate = true;
#endif
		m_playerStatus.aChestItem[Cell.cell] = c_rkItemInst;
#ifdef ENABLE_SELL_ITEM
		if (isNeedUpdate)
			PyCallClassMemberFunc(m_ppyGameWindow, "RefreshAutoSell", Py_BuildValue("(ii)", Cell.window_type, Cell.cell));
#endif
		break;
	}
#endif
#ifdef ENABLE_SWITCHBOT_WORLDARD
	case SWITCHBOT:
		m_playerStatus.aSBItem[Cell.cell] = c_rkItemInst;
		break;
#endif
	}
}

DWORD CPythonPlayer::GetItemIndex(TItemPos Cell)
{
	if (!Cell.IsValidCell())
		return 0;

	return GetItemData(Cell)->vnum;
}

#ifdef ENABLE_ACCUMULATE_DAMAGE_DISPLAY
void CPythonPlayer::SetAccumulateDamage(uint32_t dwVid, uint32_t dwCount)
{
	bool bContain = false;

	if (!m_hitCount.empty())
	{
		for (uint32_t i = 0; i < m_hitCount.size(); i++)
		{
			if (m_hitCount[i].dwVid == dwVid)
			{
				bContain = true;
				m_hitCount[i].dwCount = dwCount;
				break;
			}
		}
	}

	if (!bContain)
	{
		m_hitCount.push_back(THitCountInfo(dwVid, dwCount));
	}
}

uint32_t CPythonPlayer::GetAccumulateDamage(uint32_t dwVid)
{
	uint32_t dwCount = 0;

	for (uint32_t i = 0; i < m_hitCount.size(); i++)
	{
		if (m_hitCount[i].dwVid == dwVid)
		{
			dwCount = m_hitCount[i].dwCount;
			break;
		}
	}

	return dwCount;
}
#endif

DWORD CPythonPlayer::GetItemFlags(TItemPos Cell)
{
	if (!Cell.IsValidCell())
		return 0;
	const TItemData * pItem = GetItemData(Cell);
	assert (pItem != NULL);
	return pItem->flags;
}

DWORD CPythonPlayer::GetItemAntiFlags(TItemPos Cell)
{
	if (!Cell.IsValidCell())
		return 0;

	const TItemData * pItem = GetItemData(Cell);
	assert(pItem != NULL);
	return pItem->anti_flags;
}

BYTE CPythonPlayer::GetItemTypeBySlot(TItemPos Cell)
{
	if (!Cell.IsValidCell())
		return 0;

	CItemData * pItemDataPtr = NULL;
	if (CItemManager::Instance().GetItemDataPointer(GetItemIndex(Cell), &pItemDataPtr))
		return pItemDataPtr->GetType();
	else
	{
		TraceError("FAILED\t\tCPythonPlayer::GetItemTypeBySlot()\t\tCell(%d, %d) item is null", Cell.window_type, Cell.cell);
		return 0;
	}
}

BYTE CPythonPlayer::GetItemSubTypeBySlot(TItemPos Cell)
{
	if (!Cell.IsValidCell())
		return 0;

	CItemData * pItemDataPtr = NULL;
	if (CItemManager::Instance().GetItemDataPointer(GetItemIndex(Cell), &pItemDataPtr))
		return pItemDataPtr->GetSubType();
	else
	{
		TraceError("FAILED\t\tCPythonPlayer::GetItemSubTypeBySlot()\t\tCell(%d, %d) item is null", Cell.window_type, Cell.cell);
		return 0;
	}
}

DWORD CPythonPlayer::GetItemCount(TItemPos Cell)
{
	if (!Cell.IsValidCell())
		return 0;
	const TItemData * pItem = GetItemData(Cell);
	if (pItem == NULL)
		return 0;
	else
		return pItem->count;
}

DWORD CPythonPlayer::GetItemCountByVnum(DWORD dwVnum)
{
	DWORD dwCount = 0;

	for (int i = 0; i < c_Inventory_Count; ++i)
	{
		auto& c_rItemData = m_playerStatus.aItem[i];
		if (c_rItemData.vnum == dwVnum)
		{
			dwCount += c_rItemData.count;
		}
	}

#ifdef ENABLE_SPECIAL_STORAGE
	for (int i = 0; i < c_Special_ItemSlot_Count; ++i)
	{
		auto& c_rItemData = m_playerStatus.aSSUItem[i];
		if (c_rItemData.vnum == dwVnum)
		{
			dwCount += c_rItemData.count;
		}
	}

	for (int i = 0; i < c_Special_ItemSlot_Count; ++i)
	{
		auto& c_rItemData = m_playerStatus.aSSBItem[i];
		if (c_rItemData.vnum == dwVnum)
		{
			dwCount += c_rItemData.count;
		}
	}

	for (int i = 0; i < c_Special_ItemSlot_Count; ++i)
	{
		auto& c_rItemData = m_playerStatus.aSSSItem[i];
		if (c_rItemData.vnum == dwVnum)
		{
			dwCount += c_rItemData.count;
		}
	}

	for (int i = 0; i < c_Special_ItemSlot_Count; ++i)
	{
		auto& c_rItemData = m_playerStatus.aSSCItem[i];
		if (c_rItemData.vnum == dwVnum)
		{
			dwCount += c_rItemData.count;
		}
	}

	for (int i = 0; i < c_Special_ItemSlot_Count; ++i)
	{
		auto& c_rItemData = m_playerStatus.aCostumeItem[i];
		if (c_rItemData.vnum == dwVnum)
		{
			dwCount += c_rItemData.count;
		}
	}

	for (int i = 0; i < c_Special_ItemSlot_Count; ++i)
	{
		auto& c_rItemData = m_playerStatus.aChestItem[i];
		if (c_rItemData.vnum == dwVnum)
		{
			dwCount += c_rItemData.count;
		}
	}
#endif

	return dwCount;
}

#ifdef __AUTO_SKILL_READER__
DWORD CPythonPlayer::GetItemCountByVnumNew(DWORD dwVnum, int socket0)
{
	DWORD dwCount = 0;
	for (int i = 0; i < c_Inventory_Count; ++i)
	{
		//const TItemData& c_rItemData = m_playerStatus.aItem[i];
		const TItemData& c_rItemData = m_playerStatus.aSSBItem[i];
		if (c_rItemData.vnum == dwVnum && c_rItemData.alSockets[0] == socket0)
			dwCount += c_rItemData.count;
	}
	return dwCount;
}
int CPythonPlayer::GetSkillLevelNew(DWORD dwSkillIndex)
{
	DWORD dwSlotIndex;
	if (!GetSkillSlotIndex(dwSkillIndex, &dwSlotIndex))
		return 0;

	if (dwSlotIndex >= SKILL_MAX_NUM)
		return 0;
	return m_playerStatus.aSkill[dwSlotIndex].iLevel;
}

int CPythonPlayer::GetSkillGradeNew(DWORD dwSkillIndex)
{
	DWORD dwSlotIndex;
	if (!GetSkillSlotIndex(dwSkillIndex, &dwSlotIndex))
		return 0;

	if (dwSlotIndex >= SKILL_MAX_NUM)
		return 0;
	return m_playerStatus.aSkill[dwSlotIndex].iGrade;
}
#endif

#ifdef ENABLE_SPECIAL_STORAGE
DWORD CPythonPlayer::GetItemCountByTT(DWORD dwVnum)
{
	DWORD dwCount = 0;

	for (int i = 0; i < c_Special_ItemSlot_Count; ++i)
	{
		const TItemData & c_rItemData = m_playerStatus.aSSUItem[i];
		if (c_rItemData.vnum == dwVnum)
		{
			dwCount += c_rItemData.count;
		}
	}

	return dwCount;
}

DWORD CPythonPlayer::GetSpecialBookItemCount(DWORD dwVnum)
{
	DWORD dwCount = 0;

	for (int i = 0; i < c_Special_ItemSlot_Count; ++i)
	{
		const TItemData& c_rItemData = m_playerStatus.aSSBItem[i];
		if (c_rItemData.vnum == dwVnum)
		{
			dwCount += c_rItemData.count;
		}
	}

	return dwCount;
}
DWORD CPythonPlayer::GetSpecialChestItemCount(DWORD dwVnum)
{
	DWORD dwCount = 0;

	for (int i = 0; i < c_Special_ItemSlot_Count; ++i)
	{
		const TItemData& c_rItemData = m_playerStatus.aChestItem[i];
		if (c_rItemData.vnum == dwVnum)
		{
			dwCount += c_rItemData.count;
		}
	}

	return dwCount;
}
#endif
DWORD CPythonPlayer::GetItemMetinSocket(TItemPos Cell, DWORD dwMetinSocketIndex)
{
	if (!Cell.IsValidCell())
		return 0;

	if (dwMetinSocketIndex >= ITEM_SOCKET_SLOT_MAX_NUM)
		return 0;

	return GetItemData(Cell)->alSockets[dwMetinSocketIndex];
}

#ifdef ENABLE_COLOR_SLOT_ITEM
DWORD CPythonPlayer::GetItemSlotColor(TItemPos Cell)
{
	if (!Cell.IsValidCell())
		return 0;

	const TItemData * pItemData = GetItemData(Cell);
	if (!pItemData)
		return 0;

	return pItemData->color;
}

void CPythonPlayer::SetItemColor(TItemPos Cell, DWORD dwColor)
{
	if (!Cell.IsValidCell())
		return;

	const TItemData * pItemData = GetItemData(Cell);
	if (!pItemData)
		return;

	const_cast<TItemData *>(pItemData)->color = dwColor;
}
#endif

#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
DWORD CPythonPlayer::GetItemWeaponTraceColor(TItemPos Cell)
{
	if (!Cell.IsValidCell())
		return 0;

	const TItemData * pItemData = GetItemData(Cell);
	if (!pItemData)
		return 0;

	return pItemData->weaponTraceColor;
}

void CPythonPlayer::SetItemWeaponTraceColor(TItemPos Cell, DWORD dwColor)
{
	if (!Cell.IsValidCell())
		return;

	const TItemData * pItemData = GetItemData(Cell);
	if (!pItemData)
		return;

	const_cast<TItemData *>(pItemData)->weaponTraceColor = dwColor;
}
#endif

#ifdef ENABLE_EFFECT_COLOR_SYSTEM
void CPythonPlayer::GetItemEffectColors(TItemPos Cell, DWORD* outCols) const
{
	if (!outCols)
		return;
	memset(outCols, 0, sizeof(DWORD) * EEffectColorLength::MAX_EFFECT_COLOR_LAYERS);

	if (!Cell.IsValidCell())
		return;

	const TItemData * pItemData = GetItemData(Cell);
	if (!pItemData)
		return;

	memcpy(outCols, pItemData->dwEffectColor, sizeof(DWORD) * EEffectColorLength::MAX_EFFECT_COLOR_LAYERS);
}

void CPythonPlayer::SetItemEffectColors(TItemPos Cell, const DWORD* cols)
{
	if (!Cell.IsValidCell() || !cols)
		return;

	const TItemData * pItemData = GetItemData(Cell);
	if (!pItemData)
		return;

	memcpy(const_cast<TItemData *>(pItemData)->dwEffectColor, cols,
		sizeof(DWORD) * EEffectColorLength::MAX_EFFECT_COLOR_LAYERS);
}
#endif

#ifdef ENABLE_ITEM_STICKER_SYSTEM
DWORD CPythonPlayer::GetItemStickerCount(TItemPos Cell)
{
	if (!Cell.IsValidCell())
		return 0;

	const TItemData* pItemData = GetItemData(Cell);
	if (!pItemData || !pItemData->sticker.HasSticker())
		return 0;

	return 1;
}

DWORD CPythonPlayer::GetItemStickerVnum(TItemPos Cell, int iIndex)
{
	if (iIndex != 0 || !Cell.IsValidCell())
		return 0;

	const TItemData* pItemData = GetItemData(Cell);
	if (!pItemData)
		return 0;

	return pItemData->sticker.dwStickerVnum;
}

void CPythonPlayer::GetItemStickerData(TItemPos Cell, int iIndex, TItemStickerData* pData)
{
	if (!pData)
		return;

	pData->Clear();

	if (iIndex != 0 || !Cell.IsValidCell())
		return;

	const TItemData* pItemData = GetItemData(Cell);
	if (!pItemData)
		return;

	*pData = pItemData->sticker;
}

void CPythonPlayer::SetItemStickerData(TItemPos Cell, const TItemStickerData& data)
{
	if (!Cell.IsValidCell())
		return;

	const TItemData* pItemData = GetItemData(Cell);
	if (!pItemData)
		return;

	const_cast<TItemData*>(pItemData)->sticker = data;
}
#endif

void CPythonPlayer::GetItemAttribute(TItemPos Cell, DWORD dwAttrSlotIndex, BYTE * pbyType, short * psValue)
{
	*pbyType = 0;
	*psValue = 0;

	if (!Cell.IsValidCell())
		return;

	if (dwAttrSlotIndex >= ITEM_ATTRIBUTE_SLOT_MAX_NUM)
		return;

	*pbyType = GetItemData(Cell)->aAttr[dwAttrSlotIndex].bType;
	*psValue = GetItemData(Cell)->aAttr[dwAttrSlotIndex].sValue;
}

#ifdef ENABLE_YOHARA_SYSTEM
void CPythonPlayer::SetSungmaAttribute(TItemPos Cell, DWORD dwSungmaAttrIndex, BYTE wType, short sValue)	//@fixme436
{
	if (!Cell.IsValidCell())
		return;
	if (dwSungmaAttrIndex >= APPLY_RANDOM_SLOT_MAX_NUM)
		return;

	(const_cast <TItemData*>(GetItemData(Cell)))->aApplyRandom[dwSungmaAttrIndex].bType = wType;
	(const_cast <TItemData*>(GetItemData(Cell)))->aApplyRandom[dwSungmaAttrIndex].sValue = sValue;
}

void CPythonPlayer::GetItemApplyRandom(TItemPos Cell, DWORD dwSungmaAttrIndex, BYTE* pwType, short* psValue)
{
	*pwType = 0;
	*psValue = 0;

	if (!Cell.IsValidCell())
		return;

	if (dwSungmaAttrIndex >= APPLY_RANDOM_SLOT_MAX_NUM)
		return;

	*pwType = GetItemData(Cell)->aApplyRandom[dwSungmaAttrIndex].bType;
	*psValue = GetItemData(Cell)->aApplyRandom[dwSungmaAttrIndex].sValue;
}
#endif

void CPythonPlayer::SetItemCount(TItemPos Cell, DWORD byCount)
{
	if (!Cell.IsValidCell())
		return;

	(const_cast <TItemData *>(GetItemData(Cell)))->count = byCount;
	PyCallClassMemberFunc(m_ppyGameWindow, "RefreshInventory", Py_BuildValue("()"));
}
#ifdef ENABLE_SOULBIND_SYSTEM
void CPythonPlayer::SetItemBind(TItemPos Cell, long lBindTime)
{
	if (!Cell.IsValidCell())
		return;
	
	(const_cast <TItemData *>(GetItemData(Cell)))->bind = lBindTime;
	PyCallClassMemberFunc(m_ppyGameWindow, "RefreshInventory", Py_BuildValue("()"));
}

long CPythonPlayer::GetItemBind(TItemPos Cell)
{
	if (!Cell.IsValidCell())
		return 0;
	
	const TItemData * pItem = GetItemData(Cell);
	if (pItem == NULL)
		return 0;
	else
		return pItem->bind;
}
#endif
void CPythonPlayer::SetItemMetinSocket(TItemPos Cell, DWORD dwMetinSocketIndex, DWORD dwMetinNumber)
{
	if (!Cell.IsValidCell())
		return;
	if (dwMetinSocketIndex >= ITEM_SOCKET_SLOT_MAX_NUM)
		return;

	(const_cast <TItemData *>(GetItemData(Cell)))->alSockets[dwMetinSocketIndex] = dwMetinNumber;
}

void CPythonPlayer::SetItemAttribute(TItemPos Cell, DWORD dwAttrIndex, BYTE byType, short sValue)
{
	if (!Cell.IsValidCell())
		return;
	if (dwAttrIndex >= ITEM_ATTRIBUTE_SLOT_MAX_NUM)
		return;

	(const_cast <TItemData *>(GetItemData(Cell)))->aAttr[dwAttrIndex].bType = byType;
	(const_cast <TItemData *>(GetItemData(Cell)))->aAttr[dwAttrIndex].sValue = sValue;
}

int CPythonPlayer::GetQuickPage()
{
	return m_playerStatus.lQuickPageIndex;
}

void CPythonPlayer::SetQuickPage(int nQuickPageIndex)
{
	if (nQuickPageIndex<0)
		m_playerStatus.lQuickPageIndex=QUICKSLOT_MAX_LINE+nQuickPageIndex;
	else if (nQuickPageIndex>=QUICKSLOT_MAX_LINE)
		m_playerStatus.lQuickPageIndex=nQuickPageIndex%QUICKSLOT_MAX_LINE;
	else
		m_playerStatus.lQuickPageIndex=nQuickPageIndex;

	PyCallClassMemberFunc(m_ppyGameWindow, "RefreshInventory", Py_BuildValue("()"));
}

DWORD	CPythonPlayer::LocalQuickSlotIndexToGlobalQuickSlotIndex(DWORD dwLocalSlotIndex)
{
	return m_playerStatus.lQuickPageIndex*QUICKSLOT_MAX_COUNT_PER_LINE+dwLocalSlotIndex;
}

void	CPythonPlayer::GetGlobalQuickSlotData(DWORD dwGlobalSlotIndex, DWORD* pdwWndType, DWORD* pdwWndItemPos)
{
	TQuickSlot& rkQuickSlot=__RefGlobalQuickSlot(dwGlobalSlotIndex);
	*pdwWndType=rkQuickSlot.Type;
	*pdwWndItemPos=rkQuickSlot.Position;
}

void	CPythonPlayer::GetLocalQuickSlotData(DWORD dwSlotPos, DWORD* pdwWndType, DWORD* pdwWndItemPos)
{
	TQuickSlot& rkQuickSlot=__RefLocalQuickSlot(dwSlotPos);
	*pdwWndType=rkQuickSlot.Type;
	*pdwWndItemPos=rkQuickSlot.Position;
}

TQuickSlot & CPythonPlayer::__RefLocalQuickSlot(int SlotIndex)
{
	return __RefGlobalQuickSlot(LocalQuickSlotIndexToGlobalQuickSlotIndex(SlotIndex));
}

TQuickSlot & CPythonPlayer::__RefGlobalQuickSlot(int SlotIndex)
{
	if (SlotIndex < 0 || SlotIndex >= QUICKSLOT_MAX_NUM)
	{
		static TQuickSlot s_kQuickSlot;
		s_kQuickSlot.Type = 0;
		s_kQuickSlot.Position = 0;
		return s_kQuickSlot;
	}

	return m_playerStatus.aQuickSlot[SlotIndex];
}

void CPythonPlayer::RemoveQuickSlotByValue(int iType, int iPosition)
{
	for (BYTE i = 0; i < QUICKSLOT_MAX_NUM; ++i)
	{
		if (iType == m_playerStatus.aQuickSlot[i].Type)
			if (iPosition == m_playerStatus.aQuickSlot[i].Position)
				CPythonNetworkStream::Instance().SendQuickSlotDelPacket(i);
	}
}

char CPythonPlayer::IsItem(TItemPos Cell)
{
	if (!Cell.IsValidCell())
		return 0;

	return 0 != GetItemData(Cell)->vnum;
}

void CPythonPlayer::RequestMoveGlobalQuickSlotToLocalQuickSlot(DWORD dwGlobalSrcSlotIndex, DWORD dwLocalDstSlotIndex)
{
	//DWORD dwGlobalSrcSlotIndex=LocalQuickSlotIndexToGlobalQuickSlotIndex(dwLocalSrcSlotIndex);
	DWORD dwGlobalDstSlotIndex=LocalQuickSlotIndexToGlobalQuickSlotIndex(dwLocalDstSlotIndex);

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendQuickSlotMovePacket((BYTE) dwGlobalSrcSlotIndex, (BYTE)dwGlobalDstSlotIndex);
}

void CPythonPlayer::RequestAddLocalQuickSlot(DWORD dwLocalSlotIndex, DWORD dwWndType, WORD wWndItemPos)
{
	if (dwLocalSlotIndex>=QUICKSLOT_MAX_COUNT_PER_LINE)
		return;

	DWORD dwGlobalSlotIndex=LocalQuickSlotIndexToGlobalQuickSlotIndex(dwLocalSlotIndex);

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendQuickSlotAddPacket((BYTE)dwGlobalSlotIndex, (BYTE)dwWndType, wWndItemPos);
}

void CPythonPlayer::RequestAddToEmptyLocalQuickSlot(DWORD dwWndType, WORD wWndItemPos)
{
	for (int i = 0; i < QUICKSLOT_MAX_COUNT_PER_LINE; ++i)
	{
		TQuickSlot& rkQuickSlot=__RefLocalQuickSlot(i);

		if (0 == rkQuickSlot.Type)
		{
			DWORD dwGlobalQuickSlotIndex=LocalQuickSlotIndexToGlobalQuickSlotIndex(i);
			CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
			rkNetStream.SendQuickSlotAddPacket((BYTE)dwGlobalQuickSlotIndex, (BYTE)dwWndType, wWndItemPos);
			return;
		}
	}

}

void CPythonPlayer::RequestDeleteGlobalQuickSlot(DWORD dwGlobalSlotIndex)
{
	if (dwGlobalSlotIndex>=QUICKSLOT_MAX_COUNT)
		return;

	//if (dwLocalSlotIndex>=QUICKSLOT_MAX_SLOT_PER_LINE)
	//	return;

	//DWORD dwGlobalSlotIndex=LocalQuickSlotIndexToGlobalQuickSlotIndex(dwLocalSlotIndex);

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendQuickSlotDelPacket((BYTE)dwGlobalSlotIndex);
}

void CPythonPlayer::RequestUseLocalQuickSlot(DWORD dwLocalSlotIndex)
{
	if (dwLocalSlotIndex>=QUICKSLOT_MAX_COUNT_PER_LINE)
		return;

	DWORD dwRegisteredType;
	DWORD dwRegisteredItemPos;
	GetLocalQuickSlotData(dwLocalSlotIndex, &dwRegisteredType, &dwRegisteredItemPos);

	switch (dwRegisteredType)
	{
		case SLOT_TYPE_INVENTORY:
		{
			CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
			rkNetStream.SendItemUsePacket(TItemPos(INVENTORY, (WORD)dwRegisteredItemPos));
			break;
		}
		case SLOT_TYPE_SKILL:
		{
			ClickSkillSlot(dwRegisteredItemPos);
			break;
		}
		case SLOT_TYPE_EMOTION:
		{
			PyCallClassMemberFunc(m_ppyGameWindow, "BINARY_ActEmotion", Py_BuildValue("(i)", dwRegisteredItemPos));
			break;
		}
	}
}

void CPythonPlayer::AddQuickSlot(int QuickSlotIndex, char IconType, char IconPosition)
{
	if (QuickSlotIndex < 0 || QuickSlotIndex >= QUICKSLOT_MAX_NUM)
		return;

	m_playerStatus.aQuickSlot[QuickSlotIndex].Type = IconType;
	m_playerStatus.aQuickSlot[QuickSlotIndex].Position = IconPosition;
}

void CPythonPlayer::DeleteQuickSlot(int QuickSlotIndex)
{
	if (QuickSlotIndex < 0 || QuickSlotIndex >= QUICKSLOT_MAX_NUM)
		return;

	m_playerStatus.aQuickSlot[QuickSlotIndex].Type = 0;
	m_playerStatus.aQuickSlot[QuickSlotIndex].Position = 0;
}

void CPythonPlayer::MoveQuickSlot(int Source, int Target)
{
	if (Source < 0 || Source >= QUICKSLOT_MAX_NUM)
		return;

	if (Target < 0 || Target >= QUICKSLOT_MAX_NUM)
		return;

	TQuickSlot& rkSrcSlot=__RefGlobalQuickSlot(Source);
	TQuickSlot& rkDstSlot=__RefGlobalQuickSlot(Target);

	std::swap(rkSrcSlot, rkDstSlot);
}

#ifdef ENABLE_NEW_EQUIPMENT_SYSTEM
bool CPythonPlayer::IsBeltInventorySlot(TItemPos Cell)
{
	return Cell.IsBeltInventoryCell();
}
#endif

bool CPythonPlayer::IsInventorySlot(TItemPos Cell)
{
	return !Cell.IsEquipCell() && Cell.IsValidCell();
}

bool CPythonPlayer::IsEquipmentSlot(TItemPos Cell)
{
	return Cell.IsEquipCell();
}

bool CPythonPlayer::IsEquipItemInSlot(TItemPos Cell)
{
	if (!Cell.IsEquipCell())
	{
		return false;
	}

	const TItemData * pData = GetItemData(Cell);

	if (NULL == pData)
	{
		return false;
	}

	DWORD dwItemIndex = pData->vnum;

	CItemManager::Instance().SelectItemData(dwItemIndex);
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
	{
		TraceError("Failed to find ItemData - CPythonPlayer::IsEquipItem(window_type=%d, iSlotindex=%d)\n", Cell.window_type, Cell.cell);
		return false;
	}

	return pItemData->IsEquipment() ? true : false;
}


void CPythonPlayer::SetSkill(DWORD dwSlotIndex, DWORD dwSkillIndex)
{
	if (dwSlotIndex >= SKILL_MAX_NUM)
		return;

	m_playerStatus.aSkill[dwSlotIndex].dwIndex = dwSkillIndex;
	m_skillSlotDict[dwSkillIndex] = dwSlotIndex;
}

int CPythonPlayer::GetSkillIndex(DWORD dwSlotIndex)
{
	if (dwSlotIndex >= SKILL_MAX_NUM)
		return 0;

	return m_playerStatus.aSkill[dwSlotIndex].dwIndex;
}

bool CPythonPlayer::GetSkillSlotIndex(DWORD dwSkillIndex, DWORD* pdwSlotIndex)
{
	std::map<DWORD, DWORD>::iterator f=m_skillSlotDict.find(dwSkillIndex);
	if (m_skillSlotDict.end()==f)
	{
		return false;
	}

	*pdwSlotIndex=f->second;

	return true;
}

int CPythonPlayer::GetSkillGrade(DWORD dwSlotIndex)
{
	if (dwSlotIndex >= SKILL_MAX_NUM)
		return 0;

	return m_playerStatus.aSkill[dwSlotIndex].iGrade;
}

int CPythonPlayer::GetSkillLevel(DWORD dwSlotIndex)
{
	if (dwSlotIndex >= SKILL_MAX_NUM)
		return 0;

	return m_playerStatus.aSkill[dwSlotIndex].iLevel;
}

float CPythonPlayer::GetSkillCurrentEfficientPercentage(DWORD dwSlotIndex)
{
	if (dwSlotIndex >= SKILL_MAX_NUM)
		return 0;

	return m_playerStatus.aSkill[dwSlotIndex].fcurEfficientPercentage;
}

float CPythonPlayer::GetSkillNextEfficientPercentage(DWORD dwSlotIndex)
{
	if (dwSlotIndex >= SKILL_MAX_NUM)
		return 0;

	return m_playerStatus.aSkill[dwSlotIndex].fnextEfficientPercentage;
}

void CPythonPlayer::SetSkillLevel(DWORD dwSlotIndex, DWORD dwSkillLevel)
{
	assert(!"CPythonPlayer::SetSkillLevel - Don't use this function");
	if (dwSlotIndex >= SKILL_MAX_NUM)
		return;

	m_playerStatus.aSkill[dwSlotIndex].iGrade = -1;
	m_playerStatus.aSkill[dwSlotIndex].iLevel = dwSkillLevel;
}

void CPythonPlayer::SetSkillLevel_(DWORD dwSkillIndex, DWORD dwSkillGrade, DWORD dwSkillLevel)
{
	DWORD dwSlotIndex;
	if (!GetSkillSlotIndex(dwSkillIndex, &dwSlotIndex))
		return;

	if (dwSlotIndex >= SKILL_MAX_NUM)
		return;

	// if (dwSkillIndex == 130 || dwSkillIndex == 131 || dwSkillIndex == 137 || dwSkillIndex == 138 || dwSkillIndex == 139)
	// 	Tracef("HORSEDBG CLIENT_SET_SKILL index=%u slot=%u grade=%u level_raw=%u\n", dwSkillIndex, dwSlotIndex, dwSkillGrade, dwSkillLevel);

	switch (dwSkillGrade)
	{
		case 0:
			m_playerStatus.aSkill[dwSlotIndex].iGrade = dwSkillGrade;
			m_playerStatus.aSkill[dwSlotIndex].iLevel = dwSkillLevel;
			break;
		case 1:
			m_playerStatus.aSkill[dwSlotIndex].iGrade = dwSkillGrade;
			m_playerStatus.aSkill[dwSlotIndex].iLevel = dwSkillLevel-20+1;
			break;
		case 2:
			m_playerStatus.aSkill[dwSlotIndex].iGrade = dwSkillGrade;
			m_playerStatus.aSkill[dwSlotIndex].iLevel = dwSkillLevel-30+1;
			break;
		case 3:
			m_playerStatus.aSkill[dwSlotIndex].iGrade = dwSkillGrade;
			m_playerStatus.aSkill[dwSlotIndex].iLevel = dwSkillLevel-40+1;
			break;
	}

	const DWORD SKILL_MAX_LEVEL = 40;





	if (dwSkillLevel>SKILL_MAX_LEVEL)
	{
		m_playerStatus.aSkill[dwSlotIndex].fcurEfficientPercentage = 0.0f;
		m_playerStatus.aSkill[dwSlotIndex].fnextEfficientPercentage = 0.0f;

		TraceError("CPythonPlayer::SetSkillLevel(SlotIndex=%d, SkillLevel=%d)", dwSlotIndex, dwSkillLevel);
		return;
	}

	m_playerStatus.aSkill[dwSlotIndex].fcurEfficientPercentage	= LocaleService_GetSkillPower(dwSkillLevel)/100.0f;
	m_playerStatus.aSkill[dwSlotIndex].fnextEfficientPercentage = LocaleService_GetSkillPower(dwSkillLevel+1)/100.0f;

	// if (dwSkillIndex == 130 || dwSkillIndex == 131 || dwSkillIndex == 137 || dwSkillIndex == 138 || dwSkillIndex == 139)
	// 	Tracef("HORSEDBG CLIENT_SET_SKILL_DONE index=%u slot=%u grade_ui=%d level_ui=%d\n", dwSkillIndex, dwSlotIndex, m_playerStatus.aSkill[dwSlotIndex].iGrade, m_playerStatus.aSkill[dwSlotIndex].iLevel);

}

void CPythonPlayer::SetSkillCoolTime(DWORD dwSkillIndex)
{
	DWORD dwSlotIndex;
	if (!GetSkillSlotIndex(dwSkillIndex, &dwSlotIndex))
	{
		Tracenf("CPythonPlayer::SetSkillCoolTime(dwSkillIndex=%d) - FIND SLOT ERROR", dwSkillIndex);
		return;
	}

	if (dwSlotIndex>=SKILL_MAX_NUM)
	{
		Tracenf("CPythonPlayer::SetSkillCoolTime(dwSkillIndex=%d) - dwSlotIndex=%d/%d OUT OF RANGE", dwSkillIndex, dwSlotIndex, SKILL_MAX_NUM);
		return;
	}

	m_playerStatus.aSkill[dwSlotIndex].isCoolTime=true;
}

void CPythonPlayer::EndSkillCoolTime(DWORD dwSkillIndex)
{
	DWORD dwSlotIndex;
	if (!GetSkillSlotIndex(dwSkillIndex, &dwSlotIndex))
	{
		Tracenf("CPythonPlayer::EndSkillCoolTime(dwSkillIndex=%d) - FIND SLOT ERROR", dwSkillIndex);
		return;
	}

	if (dwSlotIndex>=SKILL_MAX_NUM)
	{
		Tracenf("CPythonPlayer::EndSkillCoolTime(dwSkillIndex=%d) - dwSlotIndex=%d/%d OUT OF RANGE", dwSkillIndex, dwSlotIndex, SKILL_MAX_NUM);
		return;
	}

	m_playerStatus.aSkill[dwSlotIndex].isCoolTime=false;
}

float CPythonPlayer::GetSkillCoolTime(DWORD dwSlotIndex)
{
	if (dwSlotIndex >= SKILL_MAX_NUM)
		return 0.0f;

	return m_playerStatus.aSkill[dwSlotIndex].fCoolTime;
}

float CPythonPlayer::GetSkillElapsedCoolTime(DWORD dwSlotIndex)
{
	if (dwSlotIndex >= SKILL_MAX_NUM)
		return 0.0f;

	return CTimer::Instance().GetCurrentSecond() - m_playerStatus.aSkill[dwSlotIndex].fLastUsedTime;
}

void CPythonPlayer::__ActivateSkillSlot(DWORD dwSlotIndex)
{
	if (dwSlotIndex>=SKILL_MAX_NUM)
	{
		Tracenf("CPythonPlayer::ActivavteSkill(dwSlotIndex=%d/%d) - OUT OF RANGE", dwSlotIndex, SKILL_MAX_NUM);
		return;
	}

	m_playerStatus.aSkill[dwSlotIndex].bActive = TRUE;
	PyCallClassMemberFunc(m_ppyGameWindow, "ActivateSkillSlot", Py_BuildValue("(i)", dwSlotIndex));
}

void CPythonPlayer::__DeactivateSkillSlot(DWORD dwSlotIndex)
{
	if (dwSlotIndex>=SKILL_MAX_NUM)
	{
		Tracenf("CPythonPlayer::DeactivavteSkill(dwSlotIndex=%d/%d) - OUT OF RANGE", dwSlotIndex, SKILL_MAX_NUM);
		return;
	}

	m_playerStatus.aSkill[dwSlotIndex].bActive = FALSE;
	PyCallClassMemberFunc(m_ppyGameWindow, "DeactivateSkillSlot", Py_BuildValue("(i)", dwSlotIndex));
}

BOOL CPythonPlayer::IsSkillCoolTime(DWORD dwSlotIndex)
{
	if (!__CheckRestSkillCoolTime(dwSlotIndex))
		return FALSE;

	return TRUE;
}

BOOL CPythonPlayer::IsSkillActive(DWORD dwSlotIndex)
{
	if (dwSlotIndex >= SKILL_MAX_NUM)
		return FALSE;

	return m_playerStatus.aSkill[dwSlotIndex].bActive;
}

BOOL CPythonPlayer::IsToggleSkill(DWORD dwSlotIndex)
{
	if (dwSlotIndex >= SKILL_MAX_NUM)
		return FALSE;

	DWORD dwSkillIndex = m_playerStatus.aSkill[dwSlotIndex].dwIndex;

	CPythonSkill::TSkillData * pSkillData;
	if (!CPythonSkill::Instance().GetSkillData(dwSkillIndex, &pSkillData))
		return FALSE;

	return pSkillData->IsToggleSkill();
}

void CPythonPlayer::SetPlayTime(DWORD dwPlayTime)
{
	m_dwPlayTime = dwPlayTime;
}

DWORD CPythonPlayer::GetPlayTime()
{
	return m_dwPlayTime;
}

/*
void CPythonPlayer::SendClickItemPacket(DWORD dwIID)
{
	if (IsObserverMode())
		return;

	static DWORD s_dwNextTCPTime = 0;

	DWORD dwCurTime = ELTimer_GetMSec();

	if (dwCurTime >= s_dwNextTCPTime)
	{
		s_dwNextTCPTime = dwCurTime + 100;

		const char * c_szOwnerName;
		if (!CPythonItem::Instance().GetOwnership(dwIID, &c_szOwnerName))
			return;

		if (strlen(c_szOwnerName) > 0)
		if (0 != strcmp(c_szOwnerName, GetName()))
		{
			CItemData * pItemData;
			if (!CItemManager::Instance().GetItemDataPointer(CPythonItem::Instance().GetVirtualNumberOfGroundItem(dwIID), &pItemData))
			{
				Tracenf("CPythonPlayer::SendClickItemPacket(dwIID=%d) : Non-exist item.", dwIID);
				return;
			}
			if (!IsPartyMemberByName(c_szOwnerName) || pItemData->IsAntiFlag(ITEM_ANTIFLAG_DROP | ITEM_ANTIFLAG_GIVE))
			{
				PyCallClassMemberFunc(m_ppyGameWindow, "OnCannotPickItem", Py_BuildValue("()"));
				return;
			}
		}

		CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
		rkNetStream.SendItemPickUpPacket(dwIID);
	}
}
*/

void CPythonPlayer::SendClickItemPacket(const DWORD vid)
{
	static DWORD s_dwNextClickItemTime = 0;
	const auto timenow = CTimer::Instance().GetCurrentMillisecond();
	if (timenow < s_dwNextClickItemTime)
	{
		return;
	}

	s_dwNextClickItemTime = timenow + 100;

	if (IsObserverMode())
	{
		return;
	}

	auto pInstMain = NEW_GetMainActorPtr();
	if (!pInstMain || pInstMain->IsDead())
	{
		return;
	}

	auto& pyItemMgr = CPythonItem::Instance();

	const char* c_szOwnerName;
	if (!pyItemMgr.GetOwnership(vid, &c_szOwnerName))
	{
		return;
	}

	bool can = (strlen(c_szOwnerName) == 0) ? true : false;
	if (!can)
	{
		if (strcmp(c_szOwnerName, GetName()) == 0 || IsPartyMemberByName(c_szOwnerName))
		{
			can = true;
		}
		else
		{
			PyCallClassMemberFunc(m_ppyGameWindow, "OnCannotPickItem", Py_BuildValue("()"));
			return;
		}
	}

	if (can)
	{
		auto& itemMgr = CItemManager::Instance();

		CItemData* pItemData;
		if (!itemMgr.GetItemDataPointer(CPythonItem::Instance().GetVirtualNumberOfGroundItem(vid), &pItemData))
		{
			Tracenf("CPythonPlayer::SendClickItemPacket(vid = %u) : Non-exist item.", vid);
			return;
		}

/*
		if (pItemData->IsAntiFlag(ITEM_ANTIFLAG_GET))// pItemData->IsAntiFlag(ITEM_ANTIFLAG_DROP | ITEM_ANTIFLAG_GIVE))
		{
			PyCallClassMemberFunc(m_ppyGameWindow, "OnCannotPickItem", Py_BuildValue("()"));
			return;
		}
*/

		auto& netMgr = CPythonNetworkStream::Instance();
		netMgr.SendItemPickUpPacket(vid);

		s_dwNextClickItemTime = timenow + 100;
	}
}

#ifdef ENABLE_AUTOMATIC_PICK_UP_SYSTEM
void CPythonPlayer::SendPickUPItemPacket(std::vector<DWORD> itemVIDVector)
{
	if (IsObserverMode())
		return;

	static uint32_t s_dwNextTCPTime = 0;
	uint32_t dwCurTime = ELTimer_GetMSec();
	std::vector<DWORD> itemVector;
	if (dwCurTime >= s_dwNextTCPTime)
	{
		s_dwNextTCPTime = dwCurTime + 500;
		for (size_t i = 0; i < itemVIDVector.size(); i++)
		{
			DWORD dwIID = itemVIDVector[i];
			const char * c_szOwnerName;
			if (!CPythonItem::Instance().GetOwnership(dwIID, &c_szOwnerName))
				continue;

			if (strlen(c_szOwnerName) > 0)
			{
				if (0 != strcmp(c_szOwnerName, GetName()))
				{
					CItemData * pItemData;
					if (!CItemManager::Instance().GetItemDataPointer(CPythonItem::Instance().GetVirtualNumberOfGroundItem(dwIID), &pItemData)){
						continue;
					}
					if (!IsPartyMemberByName(c_szOwnerName) || pItemData->IsAntiFlag(ITEM_ANTIFLAG_DROP | ITEM_ANTIFLAG_GIVE)){
						continue;
					}
				}
			}
			itemVector.push_back(dwIID);
		}
		if (itemVector.empty())
			return;

		CPythonNetworkStream & rkNetStream = CPythonNetworkStream::Instance();
		rkNetStream.SendItemsPickUpPacket(itemVector);
	}
}
#endif

void CPythonPlayer::__SendClickActorPacket(CInstanceBase& rkInstVictim)
{
	// ���� Ÿ�� ������ ĳ�� �Ϳ� ���� ���� ó��
	CInstanceBase* pkInstMain=NEW_GetMainActorPtr();
	if (pkInstMain)
	if (pkInstMain->IsHoldingPickAxe())
	if (pkInstMain->IsMountingHorse())
	if (rkInstVictim.IsResource())
	{
		PyCallClassMemberFunc(m_ppyGameWindow, "OnCannotMining", Py_BuildValue("()"));
		return;
	}

	static DWORD s_dwNextTCPTime = 0;

	DWORD dwCurTime=CTimer::Instance().GetCurrentMillisecond();

	if (dwCurTime >= s_dwNextTCPTime)
	{
		s_dwNextTCPTime=dwCurTime+1000;

		CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();

		DWORD dwVictimVID=rkInstVictim.GetVirtualID();
		rkNetStream.SendOnClickPacket(dwVictimVID);
	}
}

void CPythonPlayer::ActEmotion(DWORD dwEmotionID)
{
	CInstanceBase * pkInstTarget = __GetAliveTargetInstancePtr();
	if (!pkInstTarget)
	{
		PyCallClassMemberFunc(m_ppyGameWindow, "OnCannotShotError", Py_BuildValue("(is)", GetMainCharacterIndex(), "NEED_TARGET"));
		return;
	}

	CPythonNetworkStream::Instance().SendChatPacket(_getf("/kiss %s", pkInstTarget->GetNameString()));
}

void CPythonPlayer::StartEmotionProcess()
{
	__ClearReservedAction();
	__ClearAutoAttackTargetActorID();

	m_bisProcessingEmotion = TRUE;
}

void CPythonPlayer::EndEmotionProcess()
{
	m_bisProcessingEmotion = FALSE;
}

BOOL CPythonPlayer::__IsProcessingEmotion()
{
	return m_bisProcessingEmotion;
}

// Dungeon
void CPythonPlayer::SetDungeonDestinationPosition(int ix, int iy)
{
	m_isDestPosition = TRUE;
	m_ixDestPos = ix;
	m_iyDestPos = iy;

	AlarmHaveToGo();
}

void CPythonPlayer::AlarmHaveToGo()
{
	m_iLastAlarmTime = CTimer::Instance().GetCurrentMillisecond();

	/////

	CInstanceBase * pInstance = NEW_GetMainActorPtr();
	if (!pInstance)
		return;

	TPixelPosition PixelPosition;
	pInstance->NEW_GetPixelPosition(&PixelPosition);

	float fAngle = GetDegreeFromPosition2(PixelPosition.x, PixelPosition.y, float(m_ixDestPos), float(m_iyDestPos));
	fAngle = fmod(540.0f - fAngle, 360.0f);
	Vector3 v3Rotation(0.0f, 0.0f, fAngle);

	PixelPosition.y *= -1.0f;

	CEffectManager::Instance().RegisterEffect("d:/ymir work/effect/etc/compass/appear_middle.mse");
	CEffectManager::Instance().CreateEffect("d:/ymir work/effect/etc/compass/appear_middle.mse", PixelPosition, v3Rotation);
}

// Party
void CPythonPlayer::ExitParty()
{
	m_PartyMemberMap.clear();

	CPythonCharacterManager::Instance().RefreshAllPCTextTail();
}

#ifdef ENABLE_GET_PARTY_LEVEL
void CPythonPlayer::AppendPartyMember(DWORD dwPID, const char * c_szName, DWORD dwLevel)
{
	m_PartyMemberMap.insert(std::make_pair(dwPID, TPartyMemberInfo(dwPID, c_szName, dwLevel)));
}
#else
void CPythonPlayer::AppendPartyMember(DWORD dwPID, const char * c_szName)
{
	m_PartyMemberMap.insert(std::make_pair(dwPID, TPartyMemberInfo(dwPID, c_szName)));
}
#endif

void CPythonPlayer::LinkPartyMember(DWORD dwPID, DWORD dwVID)
{
	TPartyMemberInfo * pPartyMemberInfo;
	if (!GetPartyMemberPtr(dwPID, &pPartyMemberInfo))
	{
		TraceError(" CPythonPlayer::LinkPartyMember(dwPID=%d, dwVID=%d) - Failed to find party member", dwPID, dwVID);
		return;
	}

	pPartyMemberInfo->dwVID = dwVID;

	CInstanceBase * pInstance = NEW_FindActorPtr(dwVID);
	if (pInstance)
		pInstance->RefreshTextTail();
}

void CPythonPlayer::UnlinkPartyMember(DWORD dwPID)
{
	TPartyMemberInfo * pPartyMemberInfo;
	if (!GetPartyMemberPtr(dwPID, &pPartyMemberInfo))
	{
		TraceError(" CPythonPlayer::UnlinkPartyMember(dwPID=%d) - Failed to find party member", dwPID);
		return;
	}

	pPartyMemberInfo->dwVID = 0;
}

void CPythonPlayer::UpdatePartyMemberInfo(DWORD dwPID, BYTE byState, BYTE byHPPercentage
#ifdef ENABLE_GET_PARTY_LEVEL
	, DWORD dwLevel
#endif
	)
{
	TPartyMemberInfo * pPartyMemberInfo;
	if (!GetPartyMemberPtr(dwPID, &pPartyMemberInfo))
	{
		TraceError(" CPythonPlayer::UpdatePartyMemberInfo(dwPID=%d, byState=%d, byHPPercentage=%d) - Failed to find character", dwPID, byState, byHPPercentage);
		return;
	}

	pPartyMemberInfo->byState = byState;
	pPartyMemberInfo->byHPPercentage = byHPPercentage;
#ifdef ENABLE_GET_PARTY_LEVEL
	pPartyMemberInfo->dwLevel = dwLevel;
#endif
}
void CPythonPlayer::UpdatePartyMemberAffect(DWORD dwPID, BYTE byAffectSlotIndex, short sAffectNumber)
{
	if (byAffectSlotIndex >= PARTY_AFFECT_SLOT_MAX_NUM)
	{
		TraceError(" CPythonPlayer::UpdatePartyMemberAffect(dwPID=%d, byAffectSlotIndex=%d, sAffectNumber=%d) - Strange affect slot index", dwPID, byAffectSlotIndex, sAffectNumber);
		return;
	}

	TPartyMemberInfo * pPartyMemberInfo;
	if (!GetPartyMemberPtr(dwPID, &pPartyMemberInfo))
	{
		TraceError(" CPythonPlayer::UpdatePartyMemberAffect(dwPID=%d, byAffectSlotIndex=%d, sAffectNumber=%d) - Failed to find character", dwPID, byAffectSlotIndex, sAffectNumber);
		return;
	}

	pPartyMemberInfo->sAffects[byAffectSlotIndex] = sAffectNumber;
}

void CPythonPlayer::RemovePartyMember(DWORD dwPID)
{
	DWORD dwVID = 0;
	TPartyMemberInfo * pPartyMemberInfo;
	if (GetPartyMemberPtr(dwPID, &pPartyMemberInfo))
	{
		dwVID = pPartyMemberInfo->dwVID;
	}

	m_PartyMemberMap.erase(dwPID);

	if (dwVID > 0)
	{
		CInstanceBase * pInstance = NEW_FindActorPtr(dwVID);
		if (pInstance)
			pInstance->RefreshTextTail();
	}
}

bool CPythonPlayer::IsPartyMemberByVID(DWORD dwVID)
{
	std::map<DWORD, TPartyMemberInfo>::iterator itor = m_PartyMemberMap.begin();
	for (; itor != m_PartyMemberMap.end(); ++itor)
	{
		TPartyMemberInfo & rPartyMemberInfo = itor->second;
		if (dwVID == rPartyMemberInfo.dwVID)
			return true;
	}

	return false;
}

bool CPythonPlayer::IsPartyMemberByName(const char * c_szName)
{
	std::map<DWORD, TPartyMemberInfo>::iterator itor = m_PartyMemberMap.begin();
	for (; itor != m_PartyMemberMap.end(); ++itor)
	{
		TPartyMemberInfo & rPartyMemberInfo = itor->second;
		if (0 == rPartyMemberInfo.strName.compare(c_szName))
			return true;
	}

	return false;
}

bool CPythonPlayer::GetPartyMemberPtr(DWORD dwPID, TPartyMemberInfo ** ppPartyMemberInfo)
{
	std::map<DWORD, TPartyMemberInfo>::iterator itor = m_PartyMemberMap.find(dwPID);

	if (m_PartyMemberMap.end() == itor)
		return false;

	*ppPartyMemberInfo = &(itor->second);

	return true;
}

bool CPythonPlayer::PartyMemberPIDToVID(DWORD dwPID, DWORD * pdwVID)
{
	std::map<DWORD, TPartyMemberInfo>::iterator itor = m_PartyMemberMap.find(dwPID);

	if (m_PartyMemberMap.end() == itor)
		return false;

	const TPartyMemberInfo & c_rPartyMemberInfo = itor->second;
	*pdwVID = c_rPartyMemberInfo.dwVID;

	return true;
}

bool CPythonPlayer::PartyMemberVIDToPID(DWORD dwVID, DWORD * pdwPID)
{
	std::map<DWORD, TPartyMemberInfo>::iterator itor = m_PartyMemberMap.begin();
	for (; itor != m_PartyMemberMap.end(); ++itor)
	{
		TPartyMemberInfo & rPartyMemberInfo = itor->second;
		if (dwVID == rPartyMemberInfo.dwVID)
		{
			*pdwPID = rPartyMemberInfo.dwPID;
			return true;
		}
	}

	return false;
}

bool CPythonPlayer::IsSamePartyMember(DWORD dwVID1, DWORD dwVID2)
{
	return (IsPartyMemberByVID(dwVID1) && IsPartyMemberByVID(dwVID2));
}

// PVP
void CPythonPlayer::RememberChallengeInstance(DWORD dwVID)
{
	m_RevengeInstanceSet.erase(dwVID);
	m_ChallengeInstanceSet.insert(dwVID);
}
void CPythonPlayer::RememberRevengeInstance(DWORD dwVID)
{
	m_ChallengeInstanceSet.erase(dwVID);
	m_RevengeInstanceSet.insert(dwVID);
}
void CPythonPlayer::RememberCantFightInstance(DWORD dwVID)
{
	m_CantFightInstanceSet.insert(dwVID);
}
void CPythonPlayer::ForgetInstance(DWORD dwVID)
{
	m_ChallengeInstanceSet.erase(dwVID);
	m_RevengeInstanceSet.erase(dwVID);
	m_CantFightInstanceSet.erase(dwVID);
}

bool CPythonPlayer::IsChallengeInstance(DWORD dwVID)
{
	return m_ChallengeInstanceSet.end() != m_ChallengeInstanceSet.find(dwVID);
}
bool CPythonPlayer::IsRevengeInstance(DWORD dwVID)
{
	return m_RevengeInstanceSet.end() != m_RevengeInstanceSet.find(dwVID);
}
bool CPythonPlayer::IsCantFightInstance(DWORD dwVID)
{
	return m_CantFightInstanceSet.end() != m_CantFightInstanceSet.find(dwVID);
}

void CPythonPlayer::OpenPrivateShop()
{
	m_isOpenPrivateShop = TRUE;
}
void CPythonPlayer::ClosePrivateShop()
{
	m_isOpenPrivateShop = FALSE;
}

bool CPythonPlayer::IsOpenPrivateShop()
{
	return m_isOpenPrivateShop;
}

bool CPythonPlayer::IsDead()
{
	CInstanceBase* pMainInstance = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (!pMainInstance)
		return false;

	return pMainInstance->IsDead();
}

bool CPythonPlayer::IsPoly()
{
	CInstanceBase* pMainInstance = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (!pMainInstance)
		return false;

	return pMainInstance->IsPoly();
}


void CPythonPlayer::SetObserverMode(bool isEnable)
{
	m_isObserverMode=isEnable;
}

bool CPythonPlayer::IsObserverMode()
{
	return m_isObserverMode;
}


BOOL CPythonPlayer::__ToggleCoolTime()
{
	m_sysIsCoolTime = 1 - m_sysIsCoolTime;
	return m_sysIsCoolTime;
}

BOOL CPythonPlayer::__ToggleLevelLimit()
{
	m_sysIsLevelLimit = 1 - m_sysIsLevelLimit;
	return m_sysIsLevelLimit;
}

void CPythonPlayer::StartStaminaConsume(DWORD dwConsumePerSec, DWORD dwCurrentStamina)
{
	m_isConsumingStamina = TRUE;
	m_fConsumeStaminaPerSec = float(dwConsumePerSec);
	m_fCurrentStamina = float(dwCurrentStamina);

	SetStatus(POINT_STAMINA, dwCurrentStamina);
}

void CPythonPlayer::StopStaminaConsume(DWORD dwCurrentStamina)
{
	m_isConsumingStamina = FALSE;
	m_fConsumeStaminaPerSec = 0.0f;
	m_fCurrentStamina = float(dwCurrentStamina);

	SetStatus(POINT_STAMINA, dwCurrentStamina);
}

DWORD CPythonPlayer::GetPKMode()
{
	CInstanceBase * pInstance = NEW_GetMainActorPtr();
	if (!pInstance)
		return 0;

	return pInstance->GetPKMode();
}

void CPythonPlayer::SetMobileFlag(BOOL bFlag)
{
	m_bMobileFlag = bFlag;
	PyCallClassMemberFunc(m_ppyGameWindow, "RefreshMobile", Py_BuildValue("()"));
}

BOOL CPythonPlayer::HasMobilePhoneNumber()
{
	return m_bMobileFlag;
}

#if defined(ENABLE_KEYCHANGE_SYSTEM)
void CPythonPlayer::OpenKeyChangeWindow()
{
	if (!m_isOpenKeySettingWindow)
		PyCallClassMemberFunc(m_ppyGameWindow, "OpenKeyChangeWindow", Py_BuildValue("()"));
}
#endif

void CPythonPlayer::SetGameWindow(PyObject * ppyObject)
{
	m_ppyGameWindow = ppyObject;
}

void CPythonPlayer::NEW_ClearSkillData(bool bAll)
{
	std::map<DWORD, DWORD>::iterator it;

	for (it = m_skillSlotDict.begin(); it != m_skillSlotDict.end();)
	{
		if (bAll || __GetSkillType(it->first) == CPythonSkill::SKILL_TYPE_ACTIVE)
			it = m_skillSlotDict.erase(it);
		else
			++it;
	}

	for (int i = 0; i < SKILL_MAX_NUM; ++i)
	{
		ZeroMemory(&m_playerStatus.aSkill[i], sizeof(TSkillInstance));
	}

	for (int j = 0; j < SKILL_MAX_NUM; ++j)
	{
		// 2004.09.30.myevan.��ų���Ž� ��ų ����Ʈ��[+] ��ư�� �ȳ��� ó��
		m_playerStatus.aSkill[j].iGrade = 0;
		m_playerStatus.aSkill[j].fcurEfficientPercentage=0.0f;
		m_playerStatus.aSkill[j].fnextEfficientPercentage=0.05f;
	}

	if (m_ppyGameWindow)
		PyCallClassMemberFunc(m_ppyGameWindow, "BINARY_CheckGameButton", Py_BuildNone());
}

void CPythonPlayer::ClearSkillDict()
{
	// ClearSkillDict
	m_skillSlotDict.clear();
#ifdef __AUTO_QUQUE_ATTACK__
	bTotalQuqueAutoAttack = 3;
	m_vecQuqueAutoAttack.clear();
#ifdef ENABLE_METIN_QUEUE_AREA_SELECTION
	m_vecMetinQueuePreviewVIDs.clear();
	m_bMetinQueuePreviewRemove = false;
#endif
	m_dwAutoFarmMountCoolTime = 0;
	m_bAutoFarmForceRemount = false;
#endif

	// Game End - Player Data Reset
	m_isOpenPrivateShop = false;
	m_isObserverMode = false;
#if defined(ENABLE_FISHING_GAME)
	m_bIsOpenFishingGameWindow = false;
#endif

	m_isConsumingStamina = FALSE;
	m_fConsumeStaminaPerSec = 0.0f;
	m_fCurrentStamina = 0.0f;

	m_bMobileFlag = FALSE;

	__ClearAutoAttackTargetActorID();

	m_vecAffectData.clear();
}

void CPythonPlayer::Clear()
{
	memset(&m_playerStatus, 0, sizeof(m_playerStatus));
	NEW_ClearSkillData(true);

	m_bisProcessingEmotion = FALSE;

	m_dwSendingTargetVID = 0;
	m_fTargetUpdateTime = 0.0f;
#ifdef ENABLE_AURA_SYSTEM
	m_AuraItemInstanceVector.clear();
	m_AuraItemInstanceVector.resize(AURA_SLOT_MAX);
	for (size_t i = 0; i < m_AuraItemInstanceVector.size(); ++i)
	{
		TItemData& rkAuraItemInstance = m_AuraItemInstanceVector[i];
		ZeroMemory(&rkAuraItemInstance, sizeof(TItemData));
	}

	m_bAuraWindowOpen = false;
	m_bOpenedAuraWindowType = AURA_WINDOW_TYPE_MAX;

	for (BYTE j = 0; j < AURA_SLOT_MAX; ++j)
		m_AuraRefineActivatedCell[j] = NPOS;

	ZeroMemory(&m_bAuraRefineInfo, sizeof(TAuraRefineInfo));
#endif

#if defined(__BL_BATTLE_ROYALE__)
	m_bIsBattleRoyaleEnabled = false;
#endif

#ifdef ENABLE_MOVIEMODE_CAMERA
	m_isFreeCameraMode = false;
#endif

	// Test Code for Status Interface
	m_stName = "";
	m_dwMainCharacterIndex = 0;
	m_dwRace = 0;
	m_dwWeaponMinPower = 0;
	m_dwWeaponMaxPower = 0;
	m_dwWeaponMinMagicPower = 0;
	m_dwWeaponMaxMagicPower = 0;
	m_dwWeaponAddPower = 0;

	/////
	m_MovingCursorPosition = TPixelPosition(0, 0, 0);
	m_fMovingCursorSettingTime = 0.0f;

	m_eReservedMode = MODE_NONE;
	m_fReservedDelayTime = 0.0f;
	m_kPPosReserved = TPixelPosition(0, 0, 0);
	m_dwVIDReserved = 0;
	m_dwIIDReserved = 0;
	m_dwSkillSlotIndexReserved = 0;
	m_dwSkillRangeReserved = 0;

	m_isUp = false;
	m_isDown = false;
	m_isLeft = false;
	m_isRight = false;
	m_isSmtMov = false;
	m_isDirMov = false;
	m_isDirKey = false;
	m_isAtkKey = false;

	m_isCmrRot = true;
	m_fCmrRotSpd = 20.0f;

	m_iComboOld = 0;

	m_dwVIDPicked=0;
	m_dwIIDPicked=0;

	m_dwcurSkillSlotIndex = DWORD(-1);

#ifdef ENABLE_ACCUMULATE_DAMAGE_DISPLAY
	m_hitCount.clear();
#endif

	m_dwTargetVID = 0;
	m_dwTargetEndTime = 0;

#ifdef ENABLE_PVP_CAMERA_MODE
	SetCameraMode(false);
#endif

	m_PartyMemberMap.clear();

	m_ChallengeInstanceSet.clear();
	m_RevengeInstanceSet.clear();

	m_isOpenPrivateShop = false;
	m_isObserverMode = false;

	m_isConsumingStamina = FALSE;
	m_fConsumeStaminaPerSec = 0.0f;
	m_fCurrentStamina = 0.0f;

	m_inGuildAreaID = 0xffffffff;

#if defined(ENABLE_KEYCHANGE_SYSTEM)
	m_isOpenKeySettingWindow = FALSE;
	m_keySettingMap.clear();
#endif

	m_bMobileFlag = FALSE;

	__ClearAutoAttackTargetActorID();
	AutoPathClear();
}

void CPythonPlayer::AddAffect(DWORD dwType, TPacketAffectElement kElem)
{
	int iAffIndex = GetAffectDataIndex(dwType, kElem.bApplyOn);
	if (iAffIndex != -1)
		m_vecAffectData.at(iAffIndex) = kElem;
	else
		m_vecAffectData.emplace_back(kElem);
}
#ifdef ENABLE_AURA_SYSTEM
void CPythonPlayer::__ClearAuraRefineWindow()
{
	for (BYTE i = 0; i < AURA_SLOT_MAX; ++i)
	{
		if (!m_AuraRefineActivatedCell[i].IsNPOS())
		{
			//PyCallClassMemberFunc(m_ppyGameWindow, "DeactivateSlot", Py_BuildValue("(iii)", m_AuraRefineActivatedCell[i].window_type, m_AuraRefineActivatedCell[i].cell, SLOT_HIGHLIGHT_AURA));
			m_AuraRefineActivatedCell[i] = NPOS;
		}
	}
}

void CPythonPlayer::SetAuraRefineWindowOpen(BYTE wndType)
{
	m_bOpenedAuraWindowType = wndType;
	m_bAuraWindowOpen = AURA_WINDOW_TYPE_MAX != wndType;
	if (!m_bAuraWindowOpen)
		__ClearAuraRefineWindow();
}

bool CPythonPlayer::IsAuraRefineWindowEmpty()
{
	for (size_t i = 0; i < m_AuraItemInstanceVector.size(); ++i)
	{
		if (m_AuraItemInstanceVector[i].vnum)
			return false;
	}

	return true;
}

void CPythonPlayer::SetAuraRefineInfo(BYTE bAuraRefineInfoSlot, BYTE bAuraRefineInfoLevel, BYTE bAuraRefineInfoExpPercent)
{
	if (bAuraRefineInfoSlot >= AURA_REFINE_INFO_SLOT_MAX)
		return;

	m_bAuraRefineInfo[bAuraRefineInfoSlot].bAuraRefineInfoLevel = bAuraRefineInfoLevel;
	m_bAuraRefineInfo[bAuraRefineInfoSlot].bAuraRefineInfoExpPercent = bAuraRefineInfoExpPercent;
}

BYTE CPythonPlayer::GetAuraRefineInfoLevel(BYTE bAuraRefineInfoSlot)
{
	if (bAuraRefineInfoSlot >= AURA_REFINE_INFO_SLOT_MAX)
		return 0;

	return m_bAuraRefineInfo[bAuraRefineInfoSlot].bAuraRefineInfoLevel;
}

BYTE CPythonPlayer::GetAuraRefineInfoExpPct(BYTE bAuraRefineInfoSlot)
{
	if (bAuraRefineInfoSlot >= AURA_REFINE_INFO_SLOT_MAX)
		return 0;

	return m_bAuraRefineInfo[bAuraRefineInfoSlot].bAuraRefineInfoExpPercent;
}

void CPythonPlayer::SetAuraItemData(BYTE bySlotIndex, const TItemData& rItemInstance)
{
	if (bySlotIndex >= m_AuraItemInstanceVector.size())
	{
		TraceError("CPythonPlayer::SetAuraItemData(bySlotIndex=%u) - Strange slot index", bySlotIndex);
		return;
	}

	m_AuraItemInstanceVector[bySlotIndex] = rItemInstance;

	//if (bySlotIndex != AURA_SLOT_RESULT)
	//	PyCallClassMemberFunc(m_ppyGameWindow, "ActivateSlot", Py_BuildValue("(iii)", m_AuraRefineActivatedCell[bySlotIndex].window_type, m_AuraRefineActivatedCell[bySlotIndex].cell, SLOT_HIGHLIGHT_AURA));
}

void CPythonPlayer::DelAuraItemData(BYTE bySlotIndex)
{
	if (bySlotIndex >= AURA_SLOT_MAX || bySlotIndex >= (BYTE)m_AuraItemInstanceVector.size())
	{
		TraceError("CPythonPlayer::DelAuraItemData(bySlotIndex=%u) - Strange slot index", bySlotIndex);
		return;
	}

	TItemData& rInstance = m_AuraItemInstanceVector[bySlotIndex];
	CItemData* pItemData;
	if (CItemManager::instance().GetItemDataPointer(rInstance.vnum, &pItemData))
	{
		if (bySlotIndex == AURA_SLOT_MAIN || bySlotIndex == AURA_SLOT_SUB)
			DelAuraItemData(AURA_SLOT_RESULT);

		if (bySlotIndex != AURA_SLOT_RESULT)
		{
			//PyCallClassMemberFunc(m_ppyGameWindow, "DeactivateSlot", Py_BuildValue("(iii)", m_AuraRefineActivatedCell[bySlotIndex].window_type, m_AuraRefineActivatedCell[bySlotIndex].cell, SLOT_HIGHLIGHT_AURA));
			m_AuraRefineActivatedCell[bySlotIndex] = NPOS;
		}

		ZeroMemory(&rInstance, sizeof(TItemData));
	}
}

BYTE CPythonPlayer::FineMoveAuraItemSlot()
{
	for (size_t i = 0; i < m_AuraItemInstanceVector.size(); ++i)
	{
		if (!m_AuraItemInstanceVector[i].vnum)
			return (BYTE)i;
	}

	return AURA_SLOT_MAX;
}

BYTE CPythonPlayer::GetAuraCurrentItemSlotCount()
{
	BYTE bCurCount = 0;
	for (BYTE i = 0; i < AURA_SLOT_MAX; ++i)
	{
		if (m_AuraItemInstanceVector[i].vnum)
			++bCurCount;
	}

	return bCurCount;
}

BOOL CPythonPlayer::GetAuraItemDataPtr(BYTE bySlotIndex, TItemData** ppInstance)
{
	if (bySlotIndex >= m_AuraItemInstanceVector.size())
	{
		TraceError("CPythonPlayer::GetAuraItemDataPtr(bySlotIndex=%u) - Strange slot index", bySlotIndex);
		return FALSE;
	}

	*ppInstance = &m_AuraItemInstanceVector[bySlotIndex];

	return TRUE;
}

void CPythonPlayer::SetActivatedAuraSlot(BYTE bySlotIndex, TItemPos ItemCell)
{
	if (bySlotIndex >= AURA_SLOT_MAX)
		return;

	m_AuraRefineActivatedCell[bySlotIndex] = ItemCell;
}

BYTE CPythonPlayer::FindActivatedAuraSlot(TItemPos ItemCell)
{
	for (BYTE i = AURA_SLOT_MAIN; i < AURA_SLOT_MAX; ++i)
	{
		if (m_AuraRefineActivatedCell[i] == ItemCell)
			return BYTE(i);
	}

	return AURA_SLOT_MAX;
}

TItemPos CPythonPlayer::FindUsingAuraSlot(BYTE bySlotIndex)
{
	if (bySlotIndex >= AURA_SLOT_MAX)
		return NPOS;

	return m_AuraRefineActivatedCell[bySlotIndex];
}
#endif

void CPythonPlayer::RemoveAffect(DWORD dwType, DWORD dwApplyOn)
{
	TAffectDataVector::iterator it = m_vecAffectData.begin();
	for (; it != m_vecAffectData.end(); ++it)
	{
		TPacketAffectElement kElem = *it;
		if (kElem.dwType == dwType && (dwApplyOn == 0 || dwApplyOn == kElem.bApplyOn))
		{
			m_vecAffectData.erase(it);
			break;
		}
	}
}

int CPythonPlayer::GetAffectDataIndex(DWORD dwType, DWORD dwApplyOn)
{
	int ret = -1, i = 0;
	TAffectDataVector::iterator it = m_vecAffectData.begin();
	for (; it != m_vecAffectData.end(); ++it, ++i)
	{
		TPacketAffectElement kElem = *it;
		if (kElem.dwType == dwType && (dwApplyOn == 0 || dwApplyOn == kElem.bApplyOn))
		{
			ret = i;
			break;
		}
	}
	return ret;
}

long CPythonPlayer::GetAffectDuration(DWORD dwType)
{
	TAffectDataVector::iterator it = m_vecAffectData.begin();
	for (; it != m_vecAffectData.end(); ++it)
	{
		TPacketAffectElement kElem = *it;
		if (kElem.dwType == dwType)
			return kElem.lDuration;
	}
	return 0;
}

TPacketAffectElement CPythonPlayer::GetAffectData(DWORD dwType, BYTE bApplyOn)
{
	TPacketAffectElement ret;
	memset(&ret, 0, sizeof(TPacketAffectElement));
	for (TAffectDataVector::iterator it = m_vecAffectData.begin(); it != m_vecAffectData.end(); ++it)
	{
		TPacketAffectElement elem = *it;
		if (elem.dwType == dwType && (bApplyOn == 0 || bApplyOn == elem.bApplyOn))
		{
			ret = elem;
			break;
		}
	}
	return ret;
}

CPythonPlayer::TAffectDataVector CPythonPlayer::GetAffectDataVector(DWORD dwType)
{
	TAffectDataVector vAffect;
	TAffectDataVector::iterator it = m_vecAffectData.begin();
	for (; it != m_vecAffectData.end(); ++it)
	{
		const TPacketAffectElement kElem = *it;
		if (kElem.dwType == dwType)
			vAffect.push_back(kElem);
	}
	return vAffect;
}


CPythonPlayer::CPythonPlayer(void)
{
	SetMovableGroundDistance(40.0f);

	// AffectIndex To SkillIndex
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_JEONGWI), 3));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_GEOMGYEONG), 4));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_CHEONGEUN), 19));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_GYEONGGONG), 49));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_EUNHYEONG), 34));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_GONGPO), 64));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_JUMAGAP), 65));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_HOSIN), 94));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_BOHO), 95));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_KWAESOK), 110));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_GICHEON), 96));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_JEUNGRYEOK), 111));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_PABEOP), 66));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_FALLEN_CHEONGEUN), 19));
	/////
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_GWIGEOM), 63));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_MUYEONG), 78));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_HEUKSIN), 79));

#ifdef __BUFFI_SUPPORT__
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_BUFFI_HOSIN), 164));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_BUFFI_GICHEON), 165));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_BUFFI_KWAESOK), 166));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_BUFFI_JEUNGRYEO), 167));
#endif

#ifdef ENABLE_WOLFMAN_CHARACTER
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_RED_POSSESSION), 174));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_BLUE_POSSESSION), 175));
#endif
#ifdef ENABLE_YOHARA_SYSTEM
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_CHEONUN), 182));
#endif
#ifdef ENABLE_PERFECT_BUFF
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_HOSIN_PERFECT), 94));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_BOHO_PERFECT), 95));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_KWAESOK_PERFECT), 110));
	
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_GICHEON_PERFECT), 96));
	m_kMap_dwAffectIndexToSkillIndex.insert(std::make_pair(int(CInstanceBase::AFFECT_JEUNGRYEOK_PERFECT), 111));
#endif

	m_ppyGameWindow = NULL;

#ifdef ENABLE_EQUIPMENT_CHANGER
	ClearEquipmentChangerInfo();
#endif

	m_sysIsCoolTime = TRUE;
	m_sysIsLevelLimit = TRUE;
	m_dwPlayTime = 0;

#if defined(ENABLE_WHISPER_COUNTER)
	m_iWhisperCounter = 0;
#endif

	m_aeMBFButton[MBT_LEFT]=CPythonPlayer::MBF_SMART;
	m_aeMBFButton[MBT_RIGHT]=CPythonPlayer::MBF_CAMERA;
	m_aeMBFButton[MBT_MIDDLE]=CPythonPlayer::MBF_CAMERA;
#ifdef __AUTO_QUQUE_ATTACK__
	m_dwAutoFarmMountCoolTime = 0;
	m_bAutoFarmForceRemount = false;
#ifdef ENABLE_METIN_QUEUE_AREA_SELECTION
	m_bMetinQueuePreviewRemove = false;
#endif
#endif
#ifdef __ORE_GAME_EVENT__
	m_wOreGameStatus = false;
	m_wOreGameKey = 0;
#endif
	memset(m_adwEffect, 0, sizeof(m_adwEffect));

	m_isDestPosition = FALSE;
	m_ixDestPos = 0;
	m_iyDestPos = 0;
	m_iLastAlarmTime = 0;

#if defined(ENABLE_KEYCHANGE_SYSTEM)
	m_bAutoRun = false;
#endif

	Clear();
}

CPythonPlayer::~CPythonPlayer(void)
{
}

#ifdef ENABLE_NEW_NAME_ITEM
void CPythonPlayer::SetItemNewName(TItemPos itemPos, const char* name)
{
	if (!itemPos.IsValidCell())
		return;
	sprintf((const_cast <TItemData*>(GetItemData(itemPos)))->name, "%s", name);
	PyCallClassMemberFunc(m_ppyGameWindow, "RefreshInventory", Py_BuildValue("()"));
}
const char* CPythonPlayer::GetItemNewName(TItemPos itemPos)
{
	if (itemPos.IsValidCell())
	{
		const TItemData* pkItem = GetItemData(itemPos);
		if (pkItem)
			return pkItem->name;
	}
	return "^";
}
#endif

#ifdef ENABLE_ULTIMATE_REGEN
#include "../eterPack/EterPackManager.h"
void localToGlobal(long& X, long& Y)
{
	CPythonBackground::Instance().LocalPositionToGlobalPosition(X, Y);
	X *= 100;
	Y *= 100;
}
void positionToGlobal(const float& eX, const float& eY, long& X, long& Y)
{
	PR_FLOAT_TO_INT(eX, X);
	PR_FLOAT_TO_INT(eY, Y);
	X /= 100;
	Y /= 100;
	localToGlobal(X, Y);
}
int DISTANCE_APPROX_SERVER(int dx, int dy)
{
	int min, max;
	if (dx < 0)
		dx = -dx;
	if (dy < 0)
		dy = -dy;
	if (dx < dy)
	{
		min = dx;
		max = dy;
	}
	else
	{
		min = dy;
		max = dx;
	}
	return (((max << 8) + (max << 3) - (max << 4) - (max << 1) +(min << 7) - (min << 5) + (min << 3) - (min << 1)) >> 8);
}
bool CPythonPlayer::CheckBossSafeRange()
{
	if (m_eventData.size())
	{
		auto mainInstance = NEW_GetMainActorPtr();
		if (mainInstance)
		{
			TPixelPosition kPPosCur;
			mainInstance->NEW_GetPixelPosition(&kPPosCur);
			long mainX, mainY;
			positionToGlobal(kPPosCur.x, kPPosCur.y, mainX, mainY);

			const time_t cur_Time = time(NULL);
			const struct tm vKey = *localtime(&cur_Time);
			int myear = vKey.tm_year;
			int mmon = vKey.tm_mon;
			int mday = vKey.tm_mday;
			int yday = vKey.tm_yday;
			int day = vKey.tm_wday;
			int hour = vKey.tm_hour;
			int minute = vKey.tm_min;
			int second = vKey.tm_sec;

			for (auto it = m_eventData.begin(); it != m_eventData.end(); ++it)
			{
				TNewRegen& newRegen = *it;
				if (newRegen.day != 0)
				{
					const int day = vKey.tm_wday + 1;
					if (day != newRegen.day)
						continue;
				}
				long posGlobalX = newRegen.x, posGlobalY = newRegen.y;
				localToGlobal(posGlobalX, posGlobalY);
				int fDist = DISTANCE_APPROX_SERVER(mainX - posGlobalX, mainY - posGlobalY);
				if (fDist <= newRegen.safeRange)
				{
					std::vector<CInstanceBase*> m_Data;
					CPythonCharacterManager::Instance().GetMobWithVnum(newRegen.mob_vnum, m_Data);
					if (m_Data.size())
					{
						for (auto itBoss = m_Data.begin(); itBoss != m_Data.end(); ++itBoss)
						{
							CInstanceBase* bossInstance = *itBoss;
							if (bossInstance)
							{
								TPixelPosition kPPosBoss;
								bossInstance->NEW_GetPixelPosition(&kPPosBoss);
								long bossX, bossY;
								positionToGlobal(kPPosBoss.x, kPPosBoss.y, bossX, bossY);
								fDist = DISTANCE_APPROX_SERVER(mainX - bossX, mainY - bossY);
								if (fDist <= newRegen.safeRange)
									return true;
							}
						}
					}
					else
					{
						const int nowTime = time(0);
						if (newRegen.leftTime < 0)
						{
							bool isSucces = false;
							const int now = time(0) + 2;
							const BYTE regenHour = newRegen.hour;
							const BYTE regenMinute = newRegen.minute;
							const BYTE regenSecond = newRegen.second;
							while (true)
							{
								++second;
								if (second == 60)
								{
									minute += 1;
									second = 0;
									if (minute == 60)
									{
										minute = 0;
										hour += 1;
										if (hour == 24)
										{
											hour = 0;
											day += 1;
											if (day == 7)
												day = 0;
											mday += 1;
											yday += 1;
											if (mday == 32)
											{
												mday = 1;
												mmon += 1;
												if (mmon == 12)
												{
													mmon = 0;
													myear += 1;
													yday = 0;
												}
											}
										}
									}
								}
								if (second == 0)
								{
									if (newRegen.hours_range)
									{
										if ((hour % newRegen.hours_range) == 0 && regenMinute == minute)
										{
											isSucces = true;
											break;
										}
									}
									if (newRegen.minute_range)
									{
										if ((minute % newRegen.minute_range) == 0)
										{
											isSucces = true;
											break;
										}
									}
								}
								if (regenHour == hour && regenMinute == minute && regenSecond == second)
								{
									if (newRegen.day)
									{
										if (newRegen.day - 1 == day)
										{
											isSucces = true;
											break;
										}
									}
									else
									{
										isSucces = true;
										break;
									}
								}
								if (time(0) > now)
									break;
							}
							if (isSucces)
							{
								std::tm tm{};
								tm.tm_year = myear;
								tm.tm_mon = mmon;
								tm.tm_mday = mday;
								tm.tm_isdst = 0;
								tm.tm_wday = day;
								tm.tm_hour = hour;
								tm.tm_min = minute;
								tm.tm_sec = second;
								tm.tm_yday = yday;
								const time_t t = mktime(&tm);
								newRegen.leftTime = t;

								if (newRegen.leftTime-nowTime >= 0 && newRegen.leftTime-nowTime <= 30)
									return true;
							}
							else
								return false;
						}
						else
						{
							if (newRegen.leftTime-nowTime >= 0 && newRegen.leftTime-nowTime <= 30)
								return true;
						}
					}
				}
			}
		}
	}
	return false;
}
bool CPythonPlayer::LoadNewRegen()
{
	m_eventData.clear();
	CMappedFile File;
	LPCVOID pData;
	if (!CEterPackManager::Instance().Get(File, "locale/newregen.txt", &pData, __FUNCTION__))
		return false;
	CMemoryTextFileLoader textFileLoader;
	textFileLoader.Bind(File.Size(), pData);
	const std::string mapName = CPythonBackground::Instance().GetWarpMapName();
	CTokenVector TokenVector;
	for (DWORD i = 0; i < textFileLoader.GetLineCount(); ++i)
	{
		if (!textFileLoader.SplitLine(i, &TokenVector, "\t"))
			continue;
		else if (TokenVector.size() != 16)
			continue;
		else if (mapName != TokenVector[2])
			continue;

		TNewRegen data;
		data.x = atoi(TokenVector[3].c_str());
		data.y = atoi(TokenVector[4].c_str());
		data.day = atoi(TokenVector[7].c_str());
		data.hour = atoi(TokenVector[8].c_str());
		data.minute = atoi(TokenVector[9].c_str());
		data.second = atoi(TokenVector[10].c_str());
		data.safeRange = atoi(TokenVector[12].c_str());
		if (data.safeRange == 0)
			continue;
		data.hours_range = atoi(TokenVector[13].c_str());
		data.minute_range = atoi(TokenVector[14].c_str());
		data.mob_vnum = atoi(TokenVector[15].c_str());
		data.leftTime = -1;
		m_eventData.emplace_back(data);
	}
	return true;
}
#endif

namespace
{
	const float AUTO_PATH_WAYPOINT_REACH = 200.0f;
	const float AUTO_PATH_STUCK_MOVE = 28.0f;
	const DWORD AUTO_PATH_STUCK_MS = 280;
	const DWORD AUTO_PATH_WALL_MS = 2200;
	const DWORD AUTO_PATH_CMD_MS = 90;

	inline float AutoPathDist(const TPixelPosition& kA, const TPixelPosition& kB)
	{
		const float fDX = kA.x - kB.x;
		const float fDY = kA.y - kB.y;
		return sqrtf(fDX * fDX + fDY * fDY);
	}
}

void CPythonPlayer::AutoPathClear()
{
	m_vecAutoPath.clear();
	m_dwAutoPathTargetVID = 0;
	m_dwAutoPathLastMoveTime = 0;
	m_dwAutoPathLastRebuildTime = 0;
	m_dwAutoPathLastCmdTime = 0;
	m_kAutoPathLastPos = TPixelPosition(0.0f, 0.0f, 0.0f);
	m_iAutoPathSide = 1;
}

bool CPythonPlayer::AutoPathIsCellBlocked(float fx, float fy) const
{
	CPythonBackground& rkBG = CPythonBackground::Instance();
	if (!rkBG.IsMapReady())
		return false;
	return rkBG.isAttrOn(fx, fy, CTerrainImpl::ATTRIBUTE_BLOCK);
}

bool CPythonPlayer::AutoPathIsLineClear(const TPixelPosition& kFrom, const TPixelPosition& kTo) const
{
	CPythonBackground& rkBG = CPythonBackground::Instance();
	if (!rkBG.IsMapReady())
		return true;

	const float fDist = AutoPathDist(kFrom, kTo);
	if (fDist < 1.0f)
		return true;

	const int iSteps = int(fDist / 150.0f) + 1;
	for (int i = 1; i <= iSteps; ++i)
	{
		const float fRatio = float(i) / float(iSteps);
		const float fx = kFrom.x + (kTo.x - kFrom.x) * fRatio;
		const float fy = kFrom.y + (kTo.y - kFrom.y) * fRatio;
		if (rkBG.isAttrOn(fx, fy, CTerrainImpl::ATTRIBUTE_BLOCK))
			return false;
	}

	return true;
}

void CPythonPlayer::AutoPathIssueMove(CInstanceBase* pkInstMain, const TPixelPosition& kDst)
{
	if (!pkInstMain)
		return;

	const DWORD dwNow = timeGetTime();
	if (pkInstMain->IsWalking())
	{
		const TPixelPosition& kCurDst = pkInstMain->NEW_GetDstPixelPositionRef();
		if (AutoPathDist(kCurDst, kDst) < 160.0f && dwNow - m_dwAutoPathLastCmdTime < AUTO_PATH_CMD_MS)
			return;
	}

	m_dwAutoPathLastCmdTime = dwNow;
	pkInstMain->NEW_MoveToDestPixelPositionDirection(kDst);
}

bool CPythonPlayer::AutoPathPickDetour(const TPixelPosition& kFrom, const TPixelPosition& kTo, TPixelPosition* pkOut, bool bAvoidForward)
{
	if (!pkOut)
		return false;

	float fDX = kTo.x - kFrom.x;
	float fDY = kTo.y - kFrom.y;
	const float fLen = sqrtf(fDX * fDX + fDY * fDY);
	if (fLen < 1.0f)
		return false;

	fDX /= fLen;
	fDY /= fLen;

	if (m_iAutoPathSide != 1 && m_iAutoPathSide != -1)
		m_iAutoPathSide = 1;

	const bool bFromBlocked = AutoPathIsCellBlocked(kFrom.x, kFrom.y);
	static const float s_afRad[] = { 280.0f, 450.0f, 700.0f, 1100.0f, 1600.0f, 2300.0f, 3200.0f };
	const int iAngles = 16;
	const float fPi2 = 6.2831853f;

	float fBestScore = 1e12f;
	bool bFound = false;

	for (int iRad = 0; iRad < 7; ++iRad)
	{
		for (int iAng = 0; iAng < iAngles; ++iAng)
		{
			const float fAng = fPi2 * float(iAng) / float(iAngles);
			const float fDirX = cosf(fAng);
			const float fDirY = sinf(fAng);
			const float fDot = fDirX * fDX + fDirY * fDY;
			if (bAvoidForward && fDot > 0.20f)
				continue;

			TPixelPosition kWp = kFrom;
			kWp.x += fDirX * s_afRad[iRad];
			kWp.y += fDirY * s_afRad[iRad];
			if (AutoPathIsCellBlocked(kWp.x, kWp.y))
				continue;
			if (!bFromBlocked && !AutoPathIsLineClear(kFrom, kWp))
				continue;

			float fScore = AutoPathDist(kWp, kTo);
			const float fSide = fDirX * (-fDY) + fDirY * fDX;
			if (fSide * float(m_iAutoPathSide) < 0.0f)
				fScore += 400.0f;
			fScore += float(iRad) * 20.0f;
			if (fScore < fBestScore)
			{
				fBestScore = fScore;
				*pkOut = kWp;
				bFound = true;
				if (fSide > 0.05f)
					m_iAutoPathSide = 1;
				else if (fSide < -0.05f)
					m_iAutoPathSide = -1;
			}
		}
	}

	if (bFound)
		return true;

	TPixelPosition kSlide = kFrom;
	kSlide.x += (-fDY) * float(m_iAutoPathSide) * 700.0f + fDX * 80.0f;
	kSlide.y += fDX * float(m_iAutoPathSide) * 700.0f + fDY * 80.0f;
	*pkOut = kSlide;
	return true;
}

bool CPythonPlayer::AutoPathMoveToPixelPosition(CInstanceBase* pkInstMain, const TPixelPosition& kDst, DWORD dwTargetVID)
{
	if (!pkInstMain)
		return false;

	TPixelPosition kCur;
	pkInstMain->NEW_GetPixelPosition(&kCur);
	if (AutoPathDist(kCur, kDst) < 150.0f)
	{
		m_vecAutoPath.clear();
		return false;
	}

	const DWORD dwNow = timeGetTime();
	bool bStuck = false;
	if (m_dwAutoPathLastMoveTime == 0 || dwTargetVID != m_dwAutoPathTargetVID)
	{
		m_kAutoPathLastPos = kCur;
		m_dwAutoPathLastMoveTime = dwNow;
		m_dwAutoPathTargetVID = dwTargetVID;
		m_dwAutoPathLastRebuildTime = 0;
		m_vecAutoPath.clear();
	}
	else
	{
		const float fMoved = AutoPathDist(kCur, m_kAutoPathLastPos);
		if (fMoved > AUTO_PATH_STUCK_MOVE)
		{
			m_kAutoPathLastPos = kCur;
			m_dwAutoPathLastMoveTime = dwNow;
		}
		else if (dwNow - m_dwAutoPathLastMoveTime > AUTO_PATH_STUCK_MS)
		{
			bStuck = true;
			m_kAutoPathLastPos = kCur;
			m_dwAutoPathLastMoveTime = dwNow;
			m_iAutoPathSide = -m_iAutoPathSide;
			if (m_iAutoPathSide == 0)
				m_iAutoPathSide = 1;
			m_vecAutoPath.clear();
			m_dwAutoPathLastRebuildTime = dwNow + AUTO_PATH_WALL_MS;
		}
	}

	const bool bWallMode = bStuck || (m_dwAutoPathLastRebuildTime != 0 && dwNow < m_dwAutoPathLastRebuildTime);

	if (!m_vecAutoPath.empty())
	{
		if (AutoPathDist(kCur, m_vecAutoPath[0]) <= AUTO_PATH_WAYPOINT_REACH)
			m_vecAutoPath.clear();
		else if (!bStuck)
		{
			AutoPathIssueMove(pkInstMain, m_vecAutoPath[0]);
			return true;
		}
	}

	float fDX = kDst.x - kCur.x;
	float fDY = kDst.y - kCur.y;
	const float fLen = sqrtf(fDX * fDX + fDY * fDY);
	bool bAheadBlocked = false;
	if (fLen > 1.0f)
	{
		TPixelPosition kAhead = kCur;
		const float fProbe = 380.0f < fLen ? 380.0f : fLen;
		kAhead.x += fDX / fLen * fProbe;
		kAhead.y += fDY / fLen * fProbe;
		bAheadBlocked = !AutoPathIsLineClear(kCur, kAhead);
	}

	if (!bWallMode && !bAheadBlocked && AutoPathIsLineClear(kCur, kDst))
	{
		AutoPathIssueMove(pkInstMain, kDst);
		return true;
	}

	TPixelPosition kWp;
	if (AutoPathPickDetour(kCur, kDst, &kWp, bWallMode || bAheadBlocked))
	{
		m_vecAutoPath.clear();
		m_vecAutoPath.push_back(kWp);
		AutoPathIssueMove(pkInstMain, kWp);
		return true;
	}

	TPixelPosition kSlide = kCur;
	if (fLen > 1.0f)
	{
		kSlide.x += (-fDY) / fLen * float(m_iAutoPathSide) * 600.0f;
		kSlide.y += fDX / fLen * float(m_iAutoPathSide) * 600.0f;
	}
	AutoPathIssueMove(pkInstMain, kSlide);
	return true;
}

#ifdef __AUTO_HUNT__
#include "PythonMiniMap.h"

void CPythonPlayer::AutoHuntStop()
{
	CInstanceBase* pkInstMain = NEW_GetMainActorPtr();
	if (pkInstMain && pkInstMain->GetGraphicThingInstance())
	{
		pkInstMain->GetGraphicThingInstance()->DisableSkipCollision();
#ifdef __AUTO_HUNT_DISABLE_COLLISION__
		if (CActorInstance* pkHorse = pkInstMain->GetHorseActorPtr())
			pkHorse->DisableSkipCollision();
#endif
	}

	NEW_Stop();
	__ClearAutoAttackTargetActorID();
	__ClearTarget();
	__ClearReservedAction();
	m_iAutoHuntEnemyTime = 0;
	AutoPathClear();
}

void CPythonPlayer::AutoHuntSyncSkipCollision()
{
#ifdef __AUTO_HUNT_DISABLE_COLLISION__
	CInstanceBase* pkInstMain = NEW_GetMainActorPtr();
	if (!pkInstMain)
		return;

	CActorInstance* pkActor = pkInstMain->GetGraphicThingInstance();
	if (!pkActor)
		return;

	if (m_bAutoHuntStatus)
	{
		const int iNow = CPythonApplication::Instance().GetServerTimeStamp();
		if (m_iAutoHuntCollisionGraceUntil > 0 && iNow < m_iAutoHuntCollisionGraceUntil)
		{
			pkActor->DisableSkipCollision();
			if (CActorInstance* pkHorse = pkInstMain->GetHorseActorPtr())
				pkHorse->DisableSkipCollision();
			return;
		}

		pkActor->EnableSkipCollision();
		if (CActorInstance* pkHorse = pkInstMain->GetHorseActorPtr())
			pkHorse->EnableSkipCollision();
	}
	else
	{
		pkActor->DisableSkipCollision();
		if (CActorInstance* pkHorse = pkInstMain->GetHorseActorPtr())
			pkHorse->DisableSkipCollision();
	}
#endif
}

void CPythonPlayer::ClearAutoHunt()
{
	memset(&m_dwAutoHuntSkills, 0, sizeof(m_dwAutoHuntSkills));
	m_iAutoHuntMobTime = 0;
	m_iAutoHuntStoneTime = 0;
	m_iAutoHuntEnemyTime = 0;
	m_iLastAutoHuntDieCheck = 0;
	m_iAutoHuntSleepTime = 0;
	m_bAutoHuntMob = false;
	m_bAutoHuntStatus = false;
	m_bAutoHuntStone = false;
	m_bAutoHuntAutoMount = false;
	m_iAutoHuntCollisionGraceUntil = 0;
	AutoPathClear();
}

bool CPythonPlayer::AutoHuntIsSkillBuffActive(CInstanceBase* pkInstMain, DWORD dwSlotIndex)
{
	if (IsSkillActive(dwSlotIndex))
		return true;

	if (!pkInstMain)
		return false;

	const DWORD dwSkillIndex = GetSkillIndex(dwSlotIndex);
	if (!dwSkillIndex)
		return false;

	for (std::map<DWORD, DWORD>::iterator it = m_kMap_dwAffectIndexToSkillIndex.begin(); it != m_kMap_dwAffectIndexToSkillIndex.end(); ++it)
	{
		if (it->second == dwSkillIndex && pkInstMain->HasAffect(it->first))
			return true;
	}

	return false;
}

bool CPythonPlayer::AutoHuntHasPendingFootBuffs(CInstanceBase* pkInstMain)
{
	if (!pkInstMain)
		return false;

	for (BYTE j = 0; j < 6; ++j)
	{
		const DWORD skillSlotNumber = m_dwAutoHuntSkills[j];
		if (!skillSlotNumber)
			continue;

		CPythonSkill::TSkillData* pSkillData = NULL;
		if (!CPythonSkill::Instance().GetSkillData(GetSkillIndex(skillSlotNumber), &pSkillData))
			continue;

		if (pSkillData->IsHorseSkill())
			continue;

		if (AutoHuntIsSkillBuffActive(pkInstMain, skillSlotNumber))
			continue;

		if (__CheckRestSkillCoolTime(skillSlotNumber))
			continue;

		const BYTE skillIdx = static_cast<BYTE>(GetSkillIndex(skillSlotNumber));
		if (skillIdx == 62 || skillIdx == 76 || skillIdx == 93 || skillIdx == 17)
			continue;

		if (pSkillData->IsAttackSkill() && pSkillData->IsNeedTarget() && !pSkillData->CanUseForMe())
			continue;

		return true;
	}

	return false;
}

void CPythonPlayer::SetAutoHuntAutoMountFromPython(bool bAutoMount)
{
	m_bAutoHuntAutoMount = bAutoMount;
}

	void CPythonPlayer::SetAutoHuntStatusFromPython(bool bStatus, bool bMob, bool bStone)
{
	if (bStatus)
	{
		if (!m_bAutoHuntStatus)
			AutoHuntStop();

		CInstanceBase* pkInstMain = NEW_GetMainActorPtr();
		if (pkInstMain)
		{
			pkInstMain->NEW_GetPixelPosition(&m_bAutoHuntStartPoint);
			pkInstMain->SCRIPT_SetAffect(CInstanceBase::AFFECT_AUTO_HUNT, true);
		}
		SetAutoHuntCollisionGrace(8);
		CPythonMiniMap::Instance().SetAutoHuntRange(true);
		AutoHuntSyncSkipCollision();
	}
	
	m_bAutoHuntStatus = bStatus;
	m_bAutoHuntMob = bMob;
	m_bAutoHuntStone = bStone;
	
	if (!bStatus)
	{
		CInstanceBase* pkInstMain = NEW_GetMainActorPtr();
		if (pkInstMain)
			pkInstMain->SCRIPT_SetAffect(CInstanceBase::AFFECT_AUTO_HUNT, false);
		AutoHuntStop();
	}
}

void CPythonPlayer::SetAutoHuntSkillsFromPython(const char* szSkills)
{
	if (!szSkills || strcmp(szSkills, "-") == 0)
		return;
	
	// Parse skills separated by "?"
	std::vector<std::string> vecSkills{};
	split_argument(szSkills, vecSkills, "?");
	
	for (BYTE j = 0; j < vecSkills.size() && j <= 5; ++j)
	{
		const int iSkillSlot = atoi(vecSkills[j].c_str());
		if (iSkillSlot <= 0 || iSkillSlot >= SKILL_MAX_NUM)
			continue;

		m_dwAutoHuntSkills[j] = iSkillSlot;
	}
}

void CPythonPlayer::AutoHuntSettings(const CTokenVector& tokenData)
{
	if (tokenData.size() != 11)
		return;

	const bool bNowActive = (tokenData[2] == "1");
	const bool bStarting = bNowActive && !m_bAutoHuntStatus;

	if (bStarting)
		AutoHuntStop();

	if (tokenData[1] != "-")
	{
		std::vector<std::string> vecSkills{};
		split_argument(tokenData[1].c_str(), vecSkills, "?");
		for (BYTE j = 0; j < vecSkills.size(); ++j)
		{
			if (j <= 5)
			{
				const int iSkillSlot = atoi(vecSkills[j].c_str());
				if (iSkillSlot <= 0 || iSkillSlot >= SKILL_MAX_NUM)
					continue;

				m_dwAutoHuntSkills[j] = iSkillSlot;
			}
		}
	}

	m_bAutoHuntStatus = bNowActive;
	m_bAutoHuntMob = tokenData[3] == "1" ? true : false;
	m_iAutoHuntMobTime = atoi(tokenData[4].c_str());
	const int iMobTimeMax = atoi(tokenData[5].c_str());
	m_bAutoHuntStone = tokenData[6] == "1" ? true : false;
	m_iAutoHuntStoneTime = atoi(tokenData[7].c_str());
	const int iStoneTimeMax = atoi(tokenData[8].c_str());

	CInstanceBase* pkInstMain = NEW_GetMainActorPtr();
	
	if (tokenData[10] == "1" || !m_bAutoHuntStatus)
	{
		if (pkInstMain)
			pkInstMain->SCRIPT_SetAffect(CInstanceBase::AFFECT_AUTO_HUNT, false);
		AutoHuntStop();
	}

	if (bStarting)
	{
		if (pkInstMain)
		{
			pkInstMain->NEW_GetPixelPosition(&m_bAutoHuntStartPoint);
			pkInstMain->SCRIPT_SetAffect(CInstanceBase::AFFECT_AUTO_HUNT, true);
		}
		SetAutoHuntCollisionGrace(8);
		CPythonMiniMap::Instance().SetAutoHuntRange(true);
		AutoHuntSyncSkipCollision();
	}
	PyCallClassMemberFunc(m_ppyGameWindow, "BINARY_AutoHuntUpdate", Py_BuildValue("(iiiiiiii)", m_bAutoHuntStatus, m_bAutoHuntMob, m_iAutoHuntMobTime, iMobTimeMax, m_bAutoHuntStone, m_iAutoHuntStoneTime, iStoneTimeMax, tokenData[9] == "1" ? 1 : 0));
}

void CPythonPlayer::SetAutoHuntSleep(const int iSec)
{
	m_iAutoHuntSleepTime = !iSec ? 0 : CPythonApplication::Instance().GetServerTimeStamp() + iSec;
}

void CPythonPlayer::SetAutoHuntDieCheck(const int iSec)
{
	m_iLastAutoHuntDieCheck = !iSec ? 0 : CPythonApplication::Instance().GetServerTimeStamp() + iSec;
}

void CPythonPlayer::SetAutoHuntCollisionGrace(const int iSec)
{
	m_iAutoHuntCollisionGraceUntil = !iSec ? 0 : CPythonApplication::Instance().GetServerTimeStamp() + iSec;
}

void CPythonPlayer::ClearAutoHuntTimer(int iTime)
{
	m_iAutoHuntEnemyTime = iTime;
}

bool IsClearPosition(const Vector3& c_v3Dst, const Vector3& c_rv3Src, IPhysicsWorld* pWorld, const int iWhileCount)
{
	Vector3 v3Movement(0.0, 0.0, 0.0);
	const Vector3 c_v3Delta = c_v3Dst - c_rv3Src;
	const Vector3 inc = c_v3Delta / iWhileCount;
	for (int i = 0; i < iWhileCount; ++i)
	{
		if (pWorld->isPhysicalCollision(c_rv3Src + v3Movement))
			return false;
		v3Movement += inc;
	}
	return true;
}

void CPythonPlayer::AutoHuntLoop()
{
	if (!m_bAutoHuntStatus)
		return;

	if (m_iLastAutoHuntDieCheck != 0)
	{
		if (m_iLastAutoHuntDieCheck > CPythonApplication::Instance().GetServerTimeStamp())
			return;

		CInstanceBase* pkInstDeadCheck = NEW_GetMainActorPtr();
		if (pkInstDeadCheck && !pkInstDeadCheck->IsDead())
		{
			SetAutoHuntDieCheck(0);
			SetAutoHuntSleep(2);
			return;
		}

		SetAutoHuntDieCheck(0);
		SetAutoHuntSleep(5);
		AutoHuntStop();
		CPythonNetworkStream::Instance().SendChatPacket("/restart_here", CHAT_TYPE_TALKING);
		return;
	}

	if (m_iAutoHuntSleepTime != 0)
	{
		if (m_iAutoHuntSleepTime > CPythonApplication::Instance().GetServerTimeStamp())
			return;
		SetAutoHuntSleep(0);
	}

	CInstanceBase* pkInstMain = NEW_GetMainActorPtr();
	if (pkInstMain)
	{
		if (!pkInstMain->HasAffect(CInstanceBase::AFFECT_AUTO_HUNT))
			pkInstMain->SCRIPT_SetAffect(CInstanceBase::AFFECT_AUTO_HUNT, true);

		AutoHuntSyncSkipCollision();

		// 1) Buff phase: unmount and cast all foot buffs before mount/attack
		if (AutoHuntHasPendingFootBuffs(pkInstMain))
		{
			if (pkInstMain->IsMountingHorse())
			{
				CPythonNetworkStream::Instance().SendChatPacket("/unmount", CHAT_TYPE_TALKING);
				SetAutoHuntSleep(2);
				return;
			}

			for (BYTE j = 0; j < 6; ++j)
			{
				const DWORD skillSlotNumber = m_dwAutoHuntSkills[j];
				if (!skillSlotNumber)
					continue;

				CPythonSkill::TSkillData* pSkillData = NULL;
				if (!CPythonSkill::Instance().GetSkillData(GetSkillIndex(skillSlotNumber), &pSkillData))
					continue;

				if (pSkillData->IsHorseSkill())
					continue;

				const BYTE skillIdx = static_cast<BYTE>(GetSkillIndex(skillSlotNumber));
				if (skillIdx == 62 || skillIdx == 76 || skillIdx == 93 || skillIdx == 17)
					continue;

				if (pSkillData->IsAttackSkill() && pSkillData->IsNeedTarget() && !pSkillData->CanUseForMe())
					continue;

				if (AutoHuntIsSkillBuffActive(pkInstMain, skillSlotNumber) || __CheckRestSkillCoolTime(skillSlotNumber))
					continue;

				if (!__CheckSkillUsable(skillSlotNumber))
					continue;

				if (__UseSkill(skillSlotNumber))
				{
					SetAutoHuntSleep(1);
					return;
				}
			}
		}

		// 2) Mount phase: only after all foot buffs are active
		if (m_bAutoHuntAutoMount && !pkInstMain->IsMountingHorse() && !AutoHuntHasPendingFootBuffs(pkInstMain))
		{
			CPythonNetworkStream::Instance().SendChatPacket("/ride", CHAT_TYPE_TALKING);
			SetAutoHuntSleep(2);
			return;
		}

		CInstanceBase* pkInstVictim = __GetTargetActorPtr();
		
		for (BYTE j = 0; j < 6; ++j)
		{
			const DWORD skillSlotNumber = m_dwAutoHuntSkills[j];
			if (!skillSlotNumber)
				continue;
			CPythonSkill::TSkillData* pSkillData = NULL;
			if (CPythonSkill::Instance().GetSkillData(GetSkillIndex(skillSlotNumber), &pSkillData))
			{
				const BYTE skillIdx = static_cast<BYTE>(GetSkillIndex(skillSlotNumber));
				if (pSkillData->IsStandingSkill() && skillIdx != 62 && skillIdx != 76 && skillIdx != 93 && skillIdx != 17)
				{
					if (!AutoHuntIsSkillBuffActive(pkInstMain, skillSlotNumber) && !__CheckRestSkillCoolTime(skillSlotNumber) && __CheckSkillUsable(skillSlotNumber))
					{
						__UseSkill(skillSlotNumber);
						return;
					}
					continue;
				}
				if (!pkInstVictim || __CheckRestSkillCoolTime(skillSlotNumber) || !__CheckSkillUsable(skillSlotNumber))
					continue;
				else if (__ProcessEnemySkillTargetRange(*pkInstMain, *pkInstVictim, *pSkillData, skillSlotNumber))
					if (__UseSkill(skillSlotNumber))
						return;
			}
		}

		if (pkInstMain->IsWalking())
		{
			if (pkInstVictim && CPythonCharacterManager::Instance().CanAttackToTarget(pkInstMain, pkInstVictim))
			{
				SetTarget(pkInstVictim->GetVirtualID(), true, true);
				__OnPressActor(*pkInstMain, m_dwTargetVID, true);
			}
			else if (pkInstVictim && pkInstMain->NEW_IsClickableDistanceDestInstance(*pkInstVictim))
			{
				SetTarget(pkInstVictim->GetVirtualID(), true, true);
				__OnPressActor(*pkInstMain, m_dwTargetVID, true);
			}
			return;
		}

		// DEBUG: Log victim search
		// static DWORD dwLastVictimDebug = 0;
		// if (dwNow - dwLastVictimDebug > 2000)
		// {
		// 	dwLastVictimDebug = dwNow;
		// 	char szVictimDebug[256];
		// 	snprintf(szVictimDebug, sizeof(szVictimDebug), "[DEBUG] AutoHuntLoop: HasVictim=%d, VictimDead=%d, MobSearch=%d, StoneSearch=%d", 
		// 		pkInstVictim ? 1 : 0, 
		// 		(pkInstVictim && pkInstVictim->IsDead()) ? 1 : 0,
		// 		m_bAutoHuntMob, m_bAutoHuntStone);
		// 	CPythonChat::Instance().AppendChat(CHAT_TYPE_INFO, szVictimDebug);
		// }

		if (!pkInstVictim || pkInstVictim->IsDead())
		{
		findnewvictim:
			// CPythonChat::Instance().AppendChat(CHAT_TYPE_INFO, "[DEBUG] AutoHuntLoop: Searching for victim...");
			pkInstVictim = CPythonCharacterManager::Instance().FindVictim(pkInstMain, (CPythonMiniMap::Instance().GetAutoHuntRadius() + 40.0) * (4000.0 / 100.0), &m_bAutoHuntStartPoint, m_bAutoHuntMob, m_bAutoHuntStone);
			if (!pkInstVictim)
			{
				TPixelPosition srcPos;
				pkInstMain->NEW_GetPixelPosition(&srcPos);
				const float fDistance = GetDistanceNew(srcPos, m_bAutoHuntStartPoint);
				if (fDistance > 200.0)
					AutoPathMoveToPixelPosition(pkInstMain, m_bAutoHuntStartPoint, 0);
				return;
			}

			// DEBUG: About to attack!
			// char szAttackDebug[128];
			// snprintf(szAttackDebug, sizeof(szAttackDebug), "[DEBUG] AutoHuntLoop: ATTACKING VID=%d!", pkInstVictim->GetVirtualID());
			// CPythonChat::Instance().AppendChat(CHAT_TYPE_INFO, szAttackDebug);
			
			SetTarget(pkInstVictim->GetVirtualID(), true, true);
			ClearAutoHuntTimer(time(0));
			__OnPressActor(*pkInstMain, m_dwTargetVID, true);
			
			// CPythonChat::Instance().AppendChat(CHAT_TYPE_INFO, "[DEBUG] AutoHuntLoop: __OnPressActor called!");
		}
		else
		{
			if (m_iAutoHuntEnemyTime != 0)
			{
				const int iLefTime = time(0) - m_iAutoHuntEnemyTime;
				if (iLefTime >= 8)
				{
					ClearAutoHuntTimer(0);
					__ClearTarget();
					goto findnewvictim;
				}
			}
		}
	}
}
#endif

#ifdef __ORE_GAME_EVENT__
void CPythonPlayer::SetOreGameStatus(bool bStatus, const WORD wGameKey)
{
	m_wOreGameStatus = bStatus;
	m_wOreGameKey = wGameKey;
	if (m_ppyGameWindow)
		PyCallClassMemberFunc(m_ppyGameWindow, "BINARY_OreGameStatus", Py_BuildValue("(i)", bStatus));
}
BYTE CPythonPlayer::CheckOreGame(const DWORD dwHoleType, const long lY)
{
	WORD returnVal = 255;
	if (!m_wOreGameKey || !m_wOreGameStatus)
		return returnVal;
	if (lY >= 31)
		return 255;
	std::string cmd("/ore_game ");
	if (dwHoleType == 0)
	{
		cmd += "bomb";
		returnVal = 0;
	}
	else if (dwHoleType == 1)
	{
		cmd += "down";
		returnVal = 1;
	}
	else if (dwHoleType == 2)
	{
		cmd += "up";
		returnVal = 2;
	}
	else if (dwHoleType >= 50602 && dwHoleType <= 50619)
	{
		if (lY >= 29)
			return 255;
		cmd += "hit";
		returnVal = 3;
	}
	cmd += " ";
	cmd += std::to_string(m_wOreGameKey);
	CPythonNetworkStream::Instance().SendChatPacket(cmd.c_str(), CHAT_TYPE_TALKING);
	return returnVal;
}
#endif

#ifdef __GUILD_NAMECOLOR_SYSTEM__
void CPythonPlayer::SetGuildNameColor(int enable, int r, int g, int b, int or, int og, int ob, int oa)
{
	// Use existing SendGuildSetNameColorPacket function
	BYTE bColorsText[3] = { (BYTE)r, (BYTE)g, (BYTE)b };
	BYTE bColorsOutline[4] = { (BYTE)or, (BYTE)og, (BYTE)ob, (BYTE)oa };
	
	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SendGuildSetNameColorPacket((BYTE)enable, bColorsText, bColorsOutline);
}
#endif

#ifdef ENABLE_MOVIEMODE_CAMERA
void CPythonPlayer::SetFreeCameraMode(bool isEnable)
{
	m_isFreeCameraMode = isEnable;
}

bool CPythonPlayer::IsFreeCameraMode()
{
	return m_isFreeCameraMode;
}
#endif

#ifdef ENABLE_PVP_TOURNAMENT
void CPythonPlayer::ClearTargetProcess()
{
	__ClearReservedAction();
	__ClearAutoAttackTargetActorID();
	auto mainPlayer = NEW_GetMainActorPtr();
	if(mainPlayer)
		mainPlayer->NEW_Stop();
}
#endif
