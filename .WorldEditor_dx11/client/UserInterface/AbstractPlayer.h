#pragma once

#include "AbstractSingleton.h"
#include "Locale_inc.h"

class CInstanceBase;

class IAbstractPlayer : public TAbstractSingleton<IAbstractPlayer>
{
	public:
		IAbstractPlayer() {}
		virtual ~IAbstractPlayer() {}

		virtual DWORD	GetMainCharacterIndex() = 0;
		virtual void	SetMainCharacterIndex(int iIndex) = 0;
		virtual bool	IsMainCharacterIndex(DWORD dwIndex) = 0;


		virtual long long	GetStatus(DWORD dwType) = 0;


		virtual const char *	GetName() = 0;

#if defined(GUILD_RANK_SYSTEM)
		virtual DWORD		GetGuildID() = 0;
#endif

		virtual void	SetRace(DWORD dwRace) = 0;

		virtual void	StartStaminaConsume(DWORD dwConsumePerSec, DWORD dwCurrentStamina) = 0;
		virtual void	StopStaminaConsume(DWORD dwCurrentStamina) = 0;

		virtual bool	IsPartyMemberByVID(DWORD dwVID) = 0;
		virtual bool	PartyMemberVIDToPID(DWORD dwVID, DWORD * pdwPID) = 0;
		virtual bool	IsSamePartyMember(DWORD dwVID1, DWORD dwVID2) = 0;

		virtual void	SetItemData(TItemPos itemPos, const TItemData & c_rkItemInst) = 0;
		virtual void	SetItemCount(TItemPos itemPos, DWORD byCount) = 0;
		virtual void	SetItemMetinSocket(TItemPos itemPos, DWORD dwMetinSocketIndex, DWORD dwMetinNumber) = 0;
		virtual void	SetItemAttribute(TItemPos itemPos, DWORD dwAttrIndex, BYTE byType, short sValue) = 0;
#ifdef ENABLE_NEW_NAME_ITEM
		virtual void	SetItemNewName(TItemPos itemPos, const char* name) = 0;
		virtual const char*	GetItemNewName(TItemPos itemPos) = 0;
#endif

#ifdef ENABLE_YOHARA_SYSTEM
		virtual void SetSungmaAttribute(TItemPos Cell, DWORD dwSungmaAttrIndex, BYTE byType, short sValue) = 0;
#endif
#if defined(GAIDEN)
		virtual void	SetItemUnbindTime(DWORD dwItemSlotIndex, DWORD dwUnbindSecondsLeft) = 0;
#endif
#ifdef ENABLE_SOULBIND_SYSTEM
		virtual void	SetItemBind(TItemPos itemPos, long lBindTime) = 0;
		virtual long	GetItemBind(TItemPos itemPos) = 0;
#endif
		virtual DWORD	GetItemIndex(TItemPos itemPos) = 0;
		virtual DWORD	GetItemFlags(TItemPos itemPos) = 0;
		virtual DWORD	GetItemCount(TItemPos itemPos) = 0;

		virtual bool	IsEquipItemInSlot(TItemPos itemPos) = 0;

		virtual void	AddQuickSlot(int QuickslotIndex, char IconType, char IconPosition) = 0;
		virtual void	DeleteQuickSlot(int QuickslotIndex) = 0;
		virtual void	MoveQuickSlot(int Source, int Target) = 0;

		virtual void	SetWeaponPower(DWORD dwMinPower, DWORD dwMaxPower, DWORD dwMinMagicPower, DWORD dwMaxMagicPower, DWORD dwAddPower) = 0;

#ifdef __AUTO_HUNT__
		virtual void	SetTarget(DWORD dwVID, BOOL bForceChange = TRUE, bool isAutoAttack = false) = 0;
#else
		virtual void	SetTarget(DWORD dwVID, BOOL bForceChange = TRUE) = 0;
#endif
		virtual void	NotifyCharacterUpdate(DWORD dwVID) = 0;
		virtual void	NotifyCharacterDead(DWORD dwVID) = 0;
		virtual void	NotifyDeletingCharacterInstance(DWORD dwVID) = 0;
		virtual void	NotifyChangePKMode() = 0;
#ifdef ENABLE_AFK_SYSTEM
		virtual void	NotifyChangeAfkMode(bool bAfk) = 0;
#endif

		virtual void	SetObserverMode(bool isEnable) = 0;
		virtual void	SetMobileFlag(BOOL bFlag) = 0;
		virtual void	SetComboSkillFlag(BOOL bFlag) = 0;

		virtual void	StartEmotionProcess() = 0;
		virtual void	EndEmotionProcess() = 0;

		virtual CInstanceBase* NEW_GetMainActorPtr() = 0;
};

