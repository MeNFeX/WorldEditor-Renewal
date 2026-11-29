#include "StdAfx.h"
#include "NetworkActorManager.h"
#include "PythonCharacterManager.h"
#include "PythonItem.h"
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
#include "MobSkinnedInstancedRenderer.h"
#include "PlayerSkinnedInstancedRenderer.h"
#endif
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
#include "../EterLib/ShaderManager.h"
#endif

#include "AbstractPlayer.h"
#include "PythonApplication.h"


void SNetworkActorData::UpdatePosition()
{
	DWORD dwClientCurTime=ELTimer_GetMSec();
	DWORD dwElapsedTime=dwClientCurTime-m_dwClientSrcTime;

	if (dwElapsedTime<m_dwDuration)
	{
		float fRate=float(dwElapsedTime)/float(m_dwDuration);
		m_lCurX=long((m_lDstX-m_lSrcX)*fRate+m_lSrcX);
		m_lCurY=long((m_lDstY-m_lSrcY)*fRate+m_lSrcY);
	}
	else
	{
		m_lCurX=m_lDstX;
		m_lCurY=m_lDstY;
	}
}

void SNetworkActorData::SetDstPosition(DWORD dwServerTime, long lDstX, long lDstY, DWORD dwDuration)
{
	m_lSrcX=m_lCurX;
	m_lSrcY=m_lCurY;
	m_lDstX=lDstX;
	m_lDstY=lDstY;

	m_dwDuration=dwDuration;
	m_dwServerSrcTime=dwServerTime;
	m_dwClientSrcTime=ELTimer_GetMSec();
}

void SNetworkActorData::SetPosition(long lPosX, long lPosY)
{
	m_lDstX=m_lSrcX=m_lCurX=lPosX;
	m_lDstY=m_lSrcY=m_lCurY=lPosY;
}

// NETWORK_ACTOR_DATA_COPY
SNetworkActorData::SNetworkActorData(const SNetworkActorData& src)
{
	__copy__(src);
}

void SNetworkActorData::operator=(const SNetworkActorData& src)
{
	__copy__(src);
}

void SNetworkActorData::__copy__(const SNetworkActorData& src)
{
	m_bType = src.m_bType;
	m_dwVID = src.m_dwVID;
	m_dwStateFlags = src.m_dwStateFlags;
	m_dwEmpireID = src.m_dwEmpireID;
	m_dwRace = src.m_dwRace;
	m_dwMovSpd = src.m_dwMovSpd;
	m_dwAtkSpd = src.m_dwAtkSpd;
	m_fRot = src.m_fRot;
	m_lCurX = src.m_lCurX;
	m_lCurY = src.m_lCurY;
	m_lSrcX = src.m_lSrcX;
	m_lSrcY = src.m_lSrcY;
	m_lDstX = src.m_lDstX;
	m_lDstY = src.m_lDstY;
	m_kAffectFlags.CopyInstance(src.m_kAffectFlags);

	m_dwServerSrcTime = src.m_dwServerSrcTime;
	m_dwClientSrcTime = src.m_dwClientSrcTime;
	m_dwDuration = src.m_dwDuration;

	m_dwArmor = src.m_dwArmor;
	m_dwWeapon = src.m_dwWeapon;
	m_dwHair = src.m_dwHair;
	#ifdef ENABLE_SASH_SYSTEM
	m_dwSash = src.m_dwSash;
	#endif
	m_dwArrowType = src.m_dwArrowType;

	m_dwOwnerVID = src.m_dwOwnerVID;

	m_sAlignment = src.m_sAlignment;
	m_byPKMode = src.m_byPKMode;
#ifdef ENABLE_PLAYTIME_ICON
	m_dwPlayTime = src.m_dwPlayTime;
#endif
	m_dwMountVnum = src.m_dwMountVnum;

	m_dwGuildID = src.m_dwGuildID;
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
	m_dwNewIsGuildName = src.m_dwNewIsGuildName;
#endif
	m_dwLevel = src.m_dwLevel;
#ifdef ENABLE_YOHARA_SYSTEM
	m_dwConquerorLevel = src.m_dwConquerorLevel;
#endif
#ifdef __ACHIEVEMENT__
	m_wAchievementTitle = src.m_wAchievementTitle;
	m_bAchievementCustomTitleStatus = src.m_bAchievementCustomTitleStatus;
	strncpy(m_szAchievementCustomTitle, src.m_szAchievementCustomTitle, sizeof(m_szAchievementCustomTitle) - 1);
	m_szAchievementCustomTitle[sizeof(m_szAchievementCustomTitle) - 1] = '\0';
	memcpy(m_bAchievementCustomTitleText, src.m_bAchievementCustomTitleText, sizeof(m_bAchievementCustomTitleText));
	memcpy(m_bAchievementCustomTitleOutline, src.m_bAchievementCustomTitleOutline, sizeof(m_bAchievementCustomTitleOutline));
#endif
#ifdef ENABLE_GAME_STATISTICS
	m_bRankingTitleIndex = src.m_bRankingTitleIndex;
#endif

	m_stName = src.m_stName;
#if defined(WJ_COMBAT_ZONE)
	combat_zone_rank = src.combat_zone_rank;
	combat_zone_points = src.combat_zone_points;
#endif
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
	m_stLanguage = src.m_stLanguage;
#endif
#ifdef ENABLE_SHINING_SYSTEM
	for (int i = 0; i < CHR_SHINING_NUM; i++)
		m_dwShining[i] = src.m_dwShining[i];
#endif
#ifdef ENABLE_AURA_SYSTEM
	m_dwAura = src.m_dwAura;
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	memcpy(m_dwSkillColor, src.m_dwSkillColor, sizeof(m_dwSkillColor));
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	memcpy(m_dwEffectColor, src.m_dwEffectColor, sizeof(m_dwEffectColor));
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
	m_dwWeaponTraceColor = src.m_dwWeaponTraceColor;
#endif
#ifdef __SKILL_COSTUME__
	memcpy(m_bSkillMotion, src.m_bSkillMotion, sizeof(m_bSkillMotion));
#endif
#ifdef ENABLE_FLY_MOUNT
	FlyHeightData = src.FlyHeightData;
#endif
}
// END_OF_NETWORK_ACTOR_DATA_COPY

SNetworkActorData::SNetworkActorData()
{
	SetPosition(0, 0);

	m_bType=0;
	m_dwVID=0;
	m_dwStateFlags=0;
	m_dwRace=0;
	m_dwMovSpd=0;
	m_dwAtkSpd=0;
	m_fRot=0.0f;
	m_dwArmor=0;
	m_dwWeapon=0;
	m_dwHair=0;
	m_dwEmpireID=0;
	#ifdef ENABLE_SASH_SYSTEM
	m_dwSash = 0;
	#endif
	m_dwArrowType=0;

	m_dwOwnerVID=0;

	m_dwDuration=0;
	m_dwClientSrcTime=0;
	m_dwServerSrcTime=0;

	m_sAlignment=0;
	m_byPKMode=0;
#ifdef ENABLE_PLAYTIME_ICON
	m_dwPlayTime=0;
#endif
	m_dwMountVnum=0;
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
	m_dwNewIsGuildName = 0;
#endif
#ifdef ENABLE_FLY_MOUNT
	FlyHeightData = 0;
#endif
#ifdef NEW_PET_SYSTEM
	m_dwLevel=0;
#endif
	m_stName="";
#if defined(WJ_COMBAT_ZONE)
	combat_zone_rank = 0;
	combat_zone_points = 0;
#endif
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
	m_stLanguage=CPythonApplication::LOCALE_EN;
#endif
#ifdef ENABLE_SHINING_SYSTEM
	for (int i = 0; i < CHR_SHINING_NUM; i++)
		m_dwShining[i] = 0;
#endif
#ifdef ENABLE_YOHARA_SYSTEM
	m_dwConquerorLevel=0;
#endif
#ifdef ENABLE_AURA_SYSTEM
	m_dwAura=0;
#endif
#ifdef __ACHIEVEMENT__
	m_wAchievementTitle = 0;
	m_bAchievementCustomTitleStatus = 0;
	memset(m_szAchievementCustomTitle, 0, sizeof(m_szAchievementCustomTitle));
	m_bAchievementCustomTitleText[0] = 255;
	m_bAchievementCustomTitleText[1] = 255;
	m_bAchievementCustomTitleText[2] = 255;
	m_bAchievementCustomTitleOutline[0] = 0;
	m_bAchievementCustomTitleOutline[1] = 0;
	m_bAchievementCustomTitleOutline[2] = 0;
	m_bAchievementCustomTitleOutline[3] = 255;
#endif
#ifdef ENABLE_GAME_STATISTICS
	m_bRankingTitleIndex = 0;
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	memset(m_dwSkillColor, 0, sizeof(m_dwSkillColor));
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	memset(m_dwEffectColor, 0, sizeof(m_dwEffectColor));
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
	m_dwWeaponTraceColor = 0;
#endif
#ifdef __SKILL_COSTUME__
	memset(m_bSkillMotion, 0, sizeof(m_bSkillMotion));
#endif
	m_kAffectFlags.Clear();
}

////////////////////////////////////////////////////////////////////////////////

CNetworkActorManager::CNetworkActorManager()
{
	m_dwMainVID=0;
}

CNetworkActorManager::~CNetworkActorManager()
{
}

void CNetworkActorManager::Destroy()
{
	m_kNetActorDict.clear();

	m_dwMainVID=0;
	m_lMainPosX=0;
	m_lMainPosY=0;
}

void CNetworkActorManager::SetMainActorVID(DWORD dwVID)
{
	m_dwMainVID=dwVID;
	m_lMainPosX=0;
	m_lMainPosY=0;

	m_kNetActorDict.clear();
}

void CNetworkActorManager::Update()
{
	__PurgeParkedActors(false);
	__OLD_Update();
}

#ifndef LOCAL_WARP_PARK_WINDOW_MS
#define LOCAL_WARP_PARK_WINDOW_MS 8000u   // after a same-map warp
#endif
#ifndef LOCAL_WARP_PARK_HOLD_MS
#define LOCAL_WARP_PARK_HOLD_MS 4500u     // wait for view re-ADD (was 1500 — too short under move+camera load)
#endif

bool CNetworkActorManager::__IsInLocalWarpWindow() const
{
	if (m_dwLocalWarpMs == 0)
		return false;
	return (ELTimer_GetMSec() - m_dwLocalWarpMs) < LOCAL_WARP_PARK_WINDOW_MS;
}

void CNetworkActorManager::__PurgeParkedActors(bool bAll)
{
	if (m_kParkedVID.empty())
		return;
	const DWORD now = ELTimer_GetMSec();
	const bool bWarpWindow = !bAll && __IsInLocalWarpWindow();
	CPythonCharacterManager& rkChrMgr = __GetCharacterManager();
	// Time-slice expired parks: /fake_player logout all expired 250-500 parks in
	// the same frame (one DeleteInstance each) -> long freeze. Parked actors are
	// still on screen, so finishing them over the next frames is invisible.
	// deadline==0 = force delete (local-warp leftovers) even inside the hold window.
	const LONGLONG qpcStart = CPythonCharacterManager::DeleteBudget_Now();
	unsigned nDeleted = 0;
	for (std::map<DWORD, DWORD>::iterator it = m_kParkedVID.begin(); it != m_kParkedVID.end(); )
	{
		const bool bReAdded = m_kNetActorDict.find(it->first) != m_kNetActorDict.end();
		if (bReAdded)
		{
			it = m_kParkedVID.erase(it);
			continue;
		}
		const bool bForce = bAll || (it->second == 0);
		// During the local-warp window keep parked instances on screen even past
		// their hold deadline — ViewReencode/DEL+ADD can lag while the player
		// holds W + rotates the camera (low FPS / busy net). Deleting here left
		// ChrMgr empty → no texttails, no minimap dots until a later sectree poke.
		// Force entries (deadline 0 / bAll) still drain — dungeon WARP_LOCAL leftovers.
		if (!bForce && bWarpWindow)
		{
			++it;
			continue;
		}
		// value = deadline (ms); 0 = force
		if (bForce || (long)(now - it->second) >= 0)
		{
			// Always budget — bAll used to wipe hundreds in one frame (Not Responding).
			if (nDeleted >= 2 && CPythonCharacterManager::DeleteBudget_Over(qpcStart, 2.0))
				break;
			if (rkChrMgr.GetInstancePtr(it->first))
			{
				rkChrMgr.DeleteInstance(it->first);
				++nDeleted;
			}
			it = m_kParkedVID.erase(it);
			continue;
		}
		++it;
	}
	CPythonCharacterManager::DeleteStats_NoteBatch(nDeleted);
}

void CNetworkActorManager::__OLD_Update()
{
	__UpdateMainActor();

	CPythonCharacterManager& rkChrMgr=__GetCharacterManager();

	// Split pending creates:
	//  - priority: PC/poly/horse/mounted
	//  - world: enemy/stone/npc/door/building/warp (must NEVER starve)
	//  - pets: everything else (hold behind PC wave — monkeys alone looked broken)
	// Old path put world into s_other and `return`ed while any PC/horse Create
	// failed → empty map (no mobs/metin/minimap dots) until logout.
	static std::vector<SNetworkActorData*> s_priority;
	static std::vector<SNetworkActorData*> s_world;
	static std::vector<SNetworkActorData*> s_pets;
	s_priority.clear();
	s_world.clear();
	s_pets.clear();
	s_priority.reserve(m_kNetActorDict.size());
	s_world.reserve(m_kNetActorDict.size());
	s_pets.reserve(m_kNetActorDict.size());

	for (std::map<DWORD, SNetworkActorData>::iterator i = m_kNetActorDict.begin();
		i != m_kNetActorDict.end(); ++i)
	{
		SNetworkActorData& rkNetActorData = i->second;
		rkNetActorData.UpdatePosition();

		if (rkChrMgr.GetInstancePtr(rkNetActorData.m_dwVID))
			continue;
		if (!__IsVisibleActor(rkNetActorData))
			continue;

		const BYTE bType = rkNetActorData.m_bType;
		const bool bPcOrMount =
			bType == CActorInstance::TYPE_PC
			|| bType == CActorInstance::TYPE_POLY
			|| bType == CActorInstance::TYPE_HORSE
			|| rkNetActorData.m_dwMountVnum != 0;
		if (bPcOrMount)
			s_priority.push_back(&rkNetActorData);
		else if (bType == CActorInstance::TYPE_ENEMY
			|| bType == CActorInstance::TYPE_STONE
			|| bType == CActorInstance::TYPE_NPC
			|| bType == CActorInstance::TYPE_DOOR
			|| bType == CActorInstance::TYPE_BUILDING
			|| bType == CActorInstance::TYPE_WARP
			|| bType == CActorInstance::TYPE_GOTO)
			s_world.push_back(&rkNetActorData);
		else
			s_pets.push_back(&rkNetActorData);
	}

	// Map join / local-warp: flush a larger wave so PC+pet+world pop together.
	const bool bMapJoin = CPythonApplication::Instance().IsInMapTransitionGracePeriod()
		|| __IsInLocalWarpWindow();
	const DWORD kMaxCreatesPerUpdate = bMapJoin ? 64u : 24u;
	const DWORD kCreateBudgetMs = bMapJoin ? 48u : 24u;
	DWORD dwCreated = 0;
	const DWORD dwCreateT0 = ELTimer_GetMSec();

	auto tryCreateOne = [&](SNetworkActorData* pData) -> bool
	{
		if (!pData)
			return false;
		if (dwCreated >= kMaxCreatesPerUpdate)
			return false;
		if ((ELTimer_GetMSec() - dwCreateT0) >= kCreateBudgetMs)
			return false;
		if (!__AppendCharacterManagerActor(*pData))
			return false;
		++dwCreated;
		return true;
	};

	auto drainList = [&](std::vector<SNetworkActorData*>& list)
	{
		for (size_t n = 0; n < list.size(); ++n)
		{
			if (dwCreated >= kMaxCreatesPerUpdate)
				break;
			if ((ELTimer_GetMSec() - dwCreateT0) >= kCreateBudgetMs)
				break;
			tryCreateOne(list[n]);
		}
	};

	auto anyPending = [&](const std::vector<SNetworkActorData*>& list) -> bool
	{
		for (size_t n = 0; n < list.size(); ++n)
		{
			SNetworkActorData* pData = list[n];
			if (pData && !rkChrMgr.GetInstancePtr(pData->m_dwVID))
				return true;
		}
		return false;
	};

	// 1) Exclusive PC/mount wave — never spend leftover budget on pets in the same frame
	// (old: 3 PC + 9 pets → "pets with level first, then characters").
	drainList(s_priority);
	if (anyPending(s_priority))
		return;

	// 2) World (mobs/stones/npc) only after all visible PCs/mounts exist.
	drainList(s_world);
	if (anyPending(s_world) && !bMapJoin)
		return;

	// 3) Pets with remaining budget (map-join: same burst after PC+world).
	drainList(s_pets);
}

CInstanceBase* CNetworkActorManager::__FindActor(SNetworkActorData& rkNetActorData, long lDstX, long lDstY)
{
	CPythonCharacterManager& rkChrMgr=__GetCharacterManager();
	// Lookup only. Creating here on Move/Update bypassed the PC-first budget and
	// materialized cheap pets first while PC meshes waited seconds in Update().
	(void)lDstX;
	(void)lDstY;
	return rkChrMgr.GetInstancePtr(rkNetActorData.m_dwVID);
}

CInstanceBase* CNetworkActorManager::__FindActor(SNetworkActorData& rkNetActorData)
{
	CPythonCharacterManager& rkChrMgr=__GetCharacterManager();
	return rkChrMgr.GetInstancePtr(rkNetActorData.m_dwVID);
}

void CNetworkActorManager::__RemoveAllGroundItems()
{
	CPythonItem& rkItemMgr=CPythonItem::Instance();
	rkItemMgr.DeleteAllItems();
}

void CNetworkActorManager::__RemoveAllActors()
{
	m_kNetActorDict.clear();

	CPythonCharacterManager & rkChrMgr = CPythonCharacterManager::Instance();
	rkChrMgr.DeleteAllInstances();
}

void CNetworkActorManager::__RemoveDynamicActors()
{
	//copy it
	std::vector<DWORD> dwCharacterVIDList;

	CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();
	for(CPythonCharacterManager::CharacterIterator i = rkChrMgr.CharacterInstanceBegin(); i!=rkChrMgr.CharacterInstanceEnd(); ++i)
	{
		dwCharacterVIDList.push_back( (*i)->GetVirtualID() );
	}

	for( int i = 0; i < dwCharacterVIDList.size(); ++i )
	{
		const DWORD dwVID = dwCharacterVIDList[i];
		// Never delete main — WarpLocal syncs coords before re-ADD; deleting main
		// caused use-after-free and left remote actors when purge was skipped.
		if (__IsMainActorVID(dwVID))
			continue;

		CInstanceBase*  pkInstEach = rkChrMgr.GetInstancePtr( dwVID );
		if( !pkInstEach )
			continue;

		CActorInstance* rkActorEach=pkInstEach->GetGraphicThingInstancePtr();
		if (!rkActorEach)
			continue;

		// Drop everything remote that can linger as "floating" after local warp.
		if (rkActorEach->IsPC() || rkActorEach->IsNPC() || rkActorEach->IsEnemy()
			|| rkActorEach->IsPet() || rkActorEach->IsStone() || rkActorEach->IsBuilding()
			|| rkActorEach->IsDoor() || rkActorEach->IsPoly())
		{
			rkChrMgr.DeleteInstance(dwVID);
			// Keep m_kNetActorDict. Erasing here after a false main-pos purge
			// (mount recreate / coord sync) left the map empty forever — server
			// does not re-ADD entities it still considers alive. Update() will
			// rematerialize; RemoveActor / SetMainActorVID clear the dict.
		}
	}

	rkChrMgr.DestroyDeadInstanceList();
}

void CNetworkActorManager::RemoveRemoteActorsAndGroundItems()
{
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	// WarpLocal: drop VS_INST trackers before mass remote DeleteInstance.
	CMobSkinnedInstancedRenderer::Instance().AbandonAllTracked();
	CPlayerSkinnedInstancedRenderer::Instance().AbandonAllTracked();
#endif
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	SHADERMANAGER.BeginMeshDeformBatchFrame();
#endif
	__RemoveDynamicActors();
	__RemoveAllGroundItems();
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	// Second pass: DeleteInstance Forget can race Collect; wipe leftovers + ResetFrame.
	CMobSkinnedInstancedRenderer::Instance().AbandonAllTracked();
	CPlayerSkinnedInstancedRenderer::Instance().AbandonAllTracked();
	CMobSkinnedInstancedRenderer::Instance().ResetFrame();
	CPlayerSkinnedInstancedRenderer::Instance().ResetFrame();
#endif
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	SHADERMANAGER.BeginMeshDeformBatchFrame();
#endif
}

void CNetworkActorManager::ResetRemotesForLocalWarp(bool sameMap)
{
	m_dwLocalWarpMs = ELTimer_GetMSec();
	if (m_dwLocalWarpMs == 0)
		m_dwLocalWarpMs = 1;

	// Show updates the existing server view after WARP_LOCAL. Entities and
	// drops in the intersection of both views will receive no second ADD.
	if (sameMap)
		return;

	// The server inserts the character into the destination sector (and sends
	// the CHARACTER_ADDs of the new view) BEFORE the WarpLocal packet arrives.
	// Wiping every remote here threw those fresh ADDs away: after a minimap warp
	// the plaza stayed empty (PCs/NPCs missing, render_cost_log pc=1 npc=0 for
	// 14 s) until walking made the server resend them.
	// Main position is already synced to the destination (SyncMainActorPosition)
	// → keep everything inside the new view, drop only the old-area leftovers.
	// Mark parks for forced drain (deadline 0) and time-slice — sync bAll wipe
	// of 250-500 DeleteInstance after dungeon floor hops caused Not Responding.
	for (std::map<DWORD, DWORD>::iterator it = m_kParkedVID.begin(); it != m_kParkedVID.end(); ++it)
	{
		if (m_kNetActorDict.find(it->first) == m_kNetActorDict.end())
			it->second = 0;
	}
	__PurgeParkedActors(false);

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	CMobSkinnedInstancedRenderer::Instance().AbandonAllTracked();
	CPlayerSkinnedInstancedRenderer::Instance().AbandonAllTracked();
#endif
	{
		std::vector<DWORD> kFar;
		CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();
		for (CPythonCharacterManager::CharacterIterator i = rkChrMgr.CharacterInstanceBegin(); i != rkChrMgr.CharacterInstanceEnd(); ++i)
		{
			CInstanceBase* pInst = *i;
			if (!pInst)
				continue;
			const DWORD dwVID = pInst->GetVirtualID();
			if (__IsMainActorVID(dwVID))
				continue;
			TPixelPosition kPos;
			pInst->NEW_GetPixelPosition(&kPos);
			if (!__IsVisiblePos(long(kPos.x), long(kPos.y)))
				kFar.push_back(dwVID);
		}
		const LONGLONG qpcStart = CPythonCharacterManager::DeleteBudget_Now();
		unsigned nDeleted = 0;
		for (size_t k = 0; k < kFar.size(); ++k)
		{
			if (nDeleted >= 2 && CPythonCharacterManager::DeleteBudget_Over(qpcStart, 2.0))
			{
				// Finish over next Update frames (force park, drains in warp window).
				for (; k < kFar.size(); ++k)
					m_kParkedVID[kFar[k]] = 0;
				break;
			}
			rkChrMgr.DeleteInstance(kFar[k]);
			m_kParkedVID.erase(kFar[k]);
			++nDeleted;
		}
		CPythonCharacterManager::DeleteStats_NoteBatch(nDeleted);
		rkChrMgr.DestroyDeadInstanceList();
	}
	__RemoveAllGroundItems();
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	CMobSkinnedInstancedRenderer::Instance().AbandonAllTracked();
	CPlayerSkinnedInstancedRenderer::Instance().AbandonAllTracked();
	CMobSkinnedInstancedRenderer::Instance().ResetFrame();
	CPlayerSkinnedInstancedRenderer::Instance().ResetFrame();
#endif
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	SHADERMANAGER.BeginMeshDeformBatchFrame();
#endif

	// Net entries: keep the destination view (fresh ADDs), drop old-area ones.
	for (std::map<DWORD, SNetworkActorData>::iterator it = m_kNetActorDict.begin();
		it != m_kNetActorDict.end(); )
	{
		if (__IsMainActorVID(it->first)
			|| it->second.m_kAffectFlags.IsSet(CInstanceBase::AFFECT_SHOW_ALWAYS)
			|| __IsVisiblePos(it->second.m_lCurX, it->second.m_lCurY))
			++it;
		else
			it = m_kNetActorDict.erase(it);
	}
}

void CNetworkActorManager::SyncMainActorPosition()
{
	__UpdateMainActor();
}

void CNetworkActorManager::__UpdateMainActor()
{
	CPythonCharacterManager & rkChrMgr = CPythonCharacterManager::Instance();
	CInstanceBase* pkInstMain=rkChrMgr.GetMainInstancePtr();
	if (!pkInstMain)
		return;

	TPixelPosition kPPosMain;
	pkInstMain->NEW_GetPixelPosition(&kPPosMain);

	m_lMainPosX=long(kPPosMain.x);
	m_lMainPosY=long(kPPosMain.y);
}

extern bool IsWall(unsigned race);

bool CNetworkActorManager::__IsVisibleActor(const SNetworkActorData& c_rkNetActorData)
{
	if (__IsMainActorVID(c_rkNetActorData.m_dwVID))
		return true;

	// 2004.08.02.myevan.�׻� ���̱� �÷���
	if (c_rkNetActorData.m_kAffectFlags.IsSet(CInstanceBase::AFFECT_SHOW_ALWAYS))
		return true;

	if (__IsVisiblePos(c_rkNetActorData.m_lCurX, c_rkNetActorData.m_lCurY))
		return true;

	if (IsWall(c_rkNetActorData.m_dwRace))
		return true;

 	return false;
}

bool CNetworkActorManager::__IsVisiblePos(long lPosX, long lPosY)
{
 	long dx = lPosX-m_lMainPosX;
	long dy = lPosY-m_lMainPosY;
#ifdef ENABLE_MINIMAP_TELEPORT
	long len = (long)sqrtf((float(dx) * float(dx) + float(dy) * float(dy)));
#else
	long len = (long)sqrt(double(dx * dx + dy * dy));
#endif

	extern int CHAR_STAGE_VIEW_BOUND;
	if (len < CHAR_STAGE_VIEW_BOUND
#ifdef ENABLE_MINIMAP_TELEPORT
		&& len > -CHAR_STAGE_VIEW_BOUND
#endif
	)
		return true;

	return false;
}

bool CNetworkActorManager::__IsMainActorVID(DWORD dwVID)
{
	if (dwVID == m_dwMainVID)
		return true;

	return false;
}

CPythonCharacterManager& CNetworkActorManager::__GetCharacterManager()
{
	return CPythonCharacterManager::Instance();
}

void CNetworkActorManager::__RemoveCharacterManagerActor(SNetworkActorData& rkNetActorData)
{
	CPythonCharacterManager & rkChrMgr = CPythonCharacterManager::Instance();

	if (__IsMainActorVID(rkNetActorData.m_dwVID))
	{
		rkChrMgr.DeleteInstance(rkNetActorData.m_dwVID);
		return;
	}

	// Metin stones: if already Dead (blow.msa shatter playing), park on fade list
	// so UpdateDeleting can finish the break FX. Alive stones (range purge) hard-delete.
	CInstanceBase* pkInst = rkChrMgr.GetInstancePtr(rkNetActorData.m_dwVID);
	if (pkInst && pkInst->IsStone())
	{
		if (pkInst->IsDead())
			rkChrMgr.DeleteInstanceByFade(rkNetActorData.m_dwVID);
		else
			rkChrMgr.DeleteInstance(rkNetActorData.m_dwVID);
		return;
	}

	// Ground summon horse: never fade. DeleteInstanceByFade left the NPC opaque
	// beside the ridden SHORSE for the whole fade (looked like a second horse).
	if (pkInst && pkInst->IsGroundMountEntity())
	{
		rkChrMgr.DeleteInstance(rkNetActorData.m_dwVID);
		return;
	}

	// Mass PC despawn (/fake_player logout all): fade queue + shared hair/weapon
	// poses caused SetBoneMatrices memcpy AV. Hard-delete when dead list is already busy.
	enum { FAKE_PLAYER_FADE_PRESSURE = 48 };
	if (pkInst && pkInst->IsPC() && !pkInst->IsPoly()
		&& rkChrMgr.GetDeadInstanceCount() >= (DWORD)FAKE_PLAYER_FADE_PRESSURE)
	{
		rkChrMgr.DeleteInstance(rkNetActorData.m_dwVID);
		return;
	}

	rkChrMgr.DeleteInstanceByFade(rkNetActorData.m_dwVID);
}

CInstanceBase* CNetworkActorManager::__AppendCharacterManagerActor(SNetworkActorData& rkNetActorData)
{
	Lognf(0, "CNetworkActorManager::__AppendCharacterManagerActor(%d, %s)", rkNetActorData.m_dwVID, rkNetActorData.m_stName.c_str());

	DWORD dwVID=rkNetActorData.m_dwVID;

	CPythonCharacterManager & rkChrMgr = CPythonCharacterManager::Instance();


	CInstanceBase::SCreateData kCreateData;
	kCreateData.m_bType=rkNetActorData.m_bType;
	kCreateData.m_dwLevel=rkNetActorData.m_dwLevel;
#ifdef ENABLE_YOHARA_SYSTEM
	kCreateData.m_dwConquerorLevel=rkNetActorData.m_dwConquerorLevel;
#endif
	kCreateData.m_dwGuildID=rkNetActorData.m_dwGuildID;
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
	kCreateData.m_dwNewIsGuildName = rkNetActorData.m_dwNewIsGuildName;
#endif
	kCreateData.m_dwEmpireID=rkNetActorData.m_dwEmpireID;
	kCreateData.m_dwVID=rkNetActorData.m_dwVID;
	kCreateData.m_dwMountVnum=rkNetActorData.m_dwMountVnum;
	kCreateData.m_dwRace=rkNetActorData.m_dwRace;
	kCreateData.m_fRot=rkNetActorData.m_fRot;
 	kCreateData.m_lPosX=rkNetActorData.m_lCurX;
	kCreateData.m_lPosY=rkNetActorData.m_lCurY;
	kCreateData.m_stName=rkNetActorData.m_stName;
#if defined(WJ_COMBAT_ZONE)
	kCreateData.combat_zone_rank = rkNetActorData.combat_zone_rank;
	kCreateData.combat_zone_points = rkNetActorData.combat_zone_points;
#endif
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
	kCreateData.m_stLanguage=rkNetActorData.m_stLanguage;
#endif
	kCreateData.m_dwStateFlags=rkNetActorData.m_dwStateFlags;
	kCreateData.m_dwMovSpd=rkNetActorData.m_dwMovSpd;
	kCreateData.m_dwAtkSpd=rkNetActorData.m_dwAtkSpd;
	kCreateData.m_sAlignment=rkNetActorData.m_sAlignment;
	kCreateData.m_byPKMode=rkNetActorData.m_byPKMode;
#ifdef ENABLE_PLAYTIME_ICON
	kCreateData.m_dwPlayTime=rkNetActorData.m_dwPlayTime;
#endif
	kCreateData.m_kAffectFlags=rkNetActorData.m_kAffectFlags;
	kCreateData.m_dwArmor=rkNetActorData.m_dwArmor;
	kCreateData.m_dwWeapon=rkNetActorData.m_dwWeapon;
	kCreateData.m_dwHair=rkNetActorData.m_dwHair;
	#ifdef ENABLE_SASH_SYSTEM
	kCreateData.m_dwSash = rkNetActorData.m_dwSash;
	#endif
#ifdef ENABLE_SHINING_SYSTEM
	for (int i = 0; i < CHR_SHINING_NUM; i++)
		kCreateData.m_dwShining[i] = rkNetActorData.m_dwShining[i];
#endif
	kCreateData.m_isMain=__IsMainActorVID(dwVID);
#ifdef __ACHIEVEMENT__
	kCreateData.m_wAchievementTitle = rkNetActorData.m_wAchievementTitle;
	kCreateData.m_bAchievementCustomTitleStatus = rkNetActorData.m_bAchievementCustomTitleStatus;
	strncpy(kCreateData.m_szAchievementCustomTitle, rkNetActorData.m_szAchievementCustomTitle, sizeof(kCreateData.m_szAchievementCustomTitle) - 1);
	kCreateData.m_szAchievementCustomTitle[sizeof(kCreateData.m_szAchievementCustomTitle) - 1] = '\0';
	memcpy(kCreateData.m_bAchievementCustomTitleText, rkNetActorData.m_bAchievementCustomTitleText, sizeof(kCreateData.m_bAchievementCustomTitleText));
	memcpy(kCreateData.m_bAchievementCustomTitleOutline, rkNetActorData.m_bAchievementCustomTitleOutline, sizeof(kCreateData.m_bAchievementCustomTitleOutline));
#endif
#ifdef ENABLE_GAME_STATISTICS
	kCreateData.m_bRankingTitleIndex = rkNetActorData.m_bRankingTitleIndex;
#endif
#ifdef ENABLE_AURA_SYSTEM
	kCreateData.m_dwAura=rkNetActorData.m_dwAura;
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	memcpy(kCreateData.m_dwSkillColor, rkNetActorData.m_dwSkillColor, sizeof(kCreateData.m_dwSkillColor));
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	memcpy(kCreateData.m_dwEffectColor, rkNetActorData.m_dwEffectColor, sizeof(kCreateData.m_dwEffectColor));
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
	kCreateData.m_dwWeaponTraceColor = rkNetActorData.m_dwWeaponTraceColor;
#endif
#ifdef __SKILL_COSTUME__
	memcpy(kCreateData.m_bSkillMotion, rkNetActorData.m_bSkillMotion, sizeof(kCreateData.m_bSkillMotion));
#endif
	kCreateData.m_dwArrowType=rkNetActorData.m_dwArrowType;
#ifdef ENABLE_FLY_MOUNT
	kCreateData.FlyHeightData = rkNetActorData.FlyHeightData;
#endif

	CInstanceBase* pOldInstance = rkChrMgr.GetInstancePtr(dwVID);
	if (pOldInstance)
	{
		TPixelPosition oldPos;
		pOldInstance->GetGraphicThingInstancePtr()->GetPixelPosition( &oldPos );

		BOOL bIsMountingHorse = pOldInstance->IsMountingHorse();
		if( (bIsMountingHorse && kCreateData.m_dwMountVnum == 0) ||
			(!bIsMountingHorse && kCreateData.m_dwMountVnum != 0) )
		{
			//Override Pos
			kCreateData.m_lPosX = oldPos.x;
			kCreateData.m_lPosY = -oldPos.y;
		}

		rkChrMgr.DeleteInstance(dwVID);
	}


	CInstanceBase* pNewInstance = rkChrMgr.CreateInstance(kCreateData);
	if (!pNewInstance)
		return NULL;

	if (kCreateData.m_isMain)
	{
		IAbstractPlayer & rkPlayer = IAbstractPlayer::GetSingleton();
		rkPlayer.SetMainCharacterIndex(dwVID);


		m_lMainPosX=rkNetActorData.m_lCurX;
		m_lMainPosY=rkNetActorData.m_lCurY;
	}

	DWORD dwClientCurTime=ELTimer_GetMSec();
	DWORD dwElapsedTime=dwClientCurTime-rkNetActorData.m_dwClientSrcTime;

	if (dwElapsedTime<rkNetActorData.m_dwDuration)
	{
		TPixelPosition kPPosDst;
		kPPosDst.x=float(rkNetActorData.m_lDstX);
		kPPosDst.y=float(rkNetActorData.m_lDstY);
		kPPosDst.z=0;
		pNewInstance->PushTCPState(rkNetActorData.m_dwServerSrcTime+dwElapsedTime, kPPosDst, rkNetActorData.m_fRot, CInstanceBase::FUNC_MOVE, 0);
	}
	return pNewInstance;
}

void CNetworkActorManager::AppendActor(const SNetworkActorData& c_rkNetActorData)
{
	if (__IsMainActorVID(c_rkNetActorData.m_dwVID))
	{
		bool bChangeMountStatus = false;

		CInstanceBase* pMainInstance = CPythonCharacterManager::Instance().GetInstancePtr(c_rkNetActorData.m_dwVID);
		if( pMainInstance )
		{
			BOOL bIsMountingHorse = pMainInstance->IsMountingHorse();
			bChangeMountStatus = (bIsMountingHorse && c_rkNetActorData.m_dwMountVnum == 0) || (!bIsMountingHorse && c_rkNetActorData.m_dwMountVnum != 0);
#ifdef ENABLE_SKILL_COLOR_SYSTEM
			pMainInstance->ChangeSkillColor(*c_rkNetActorData.m_dwSkillColor);
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
			pMainInstance->ChangeEffectColor(*c_rkNetActorData.m_dwEffectColor);
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
			pMainInstance->ChangeWeaponTraceColor(c_rkNetActorData.m_dwWeaponTraceColor);
#endif
#ifdef __SKILL_COSTUME__
			pMainInstance->SetSkillMotion(c_rkNetActorData.m_bSkillMotion);
#endif
		}

		if( !bChangeMountStatus && pMainInstance )
		{
			TPixelPosition kPosMain;
			pMainInstance->NEW_GetPixelPosition(&kPosMain);
			const long ldx = labs(long(kPosMain.x) - c_rkNetActorData.m_lCurX);
			const long ldy = labs(long(kPosMain.y) - c_rkNetActorData.m_lCurY);
			// Purge stale entities only on a real position jump (channel/full warp).
			// Same-core LOCAL warp syncs coords before this duplicate main ADD arrives.
			// Never purge during the local-warp window — mount/coord races after
			// atlas goto wiped ChrMgr remotes (empty minimap + no texttails).
			static const long kMainActorPurgeDist = 10000L;
			if (!__IsInLocalWarpWindow()
				&& (ldx > kMainActorPurgeDist || ldy > kMainActorPurgeDist))
			{
				//__RemoveAllActors();
				__RemoveDynamicActors();
				__RemoveAllGroundItems();
			}
		}

	}

	SNetworkActorData& rkNetActorData=m_kNetActorDict[c_rkNetActorData.m_dwVID];
	rkNetActorData=c_rkNetActorData;

	// Always keep the net entry. Never erase on CreateInstance failure — Update
	// retries with a per-frame budget (old erase caused /m wave missing mobs).
	if (!__IsVisibleActor(rkNetActorData))
		return;

	CPythonCharacterManager& rkChrMgrAppend = __GetCharacterManager();
	CInstanceBase* pExist = rkChrMgrAppend.GetInstancePtr(rkNetActorData.m_dwVID);
	if (pExist)
	{
		// Parked by a local-warp DELETE: the re-ADD may carry a new spot.
		std::map<DWORD, DWORD>::iterator itPark = m_kParkedVID.find(rkNetActorData.m_dwVID);
		if (itPark != m_kParkedVID.end())
		{
			m_kParkedVID.erase(itPark);
			TPixelPosition kCur;
			pExist->NEW_GetPixelPosition(&kCur);
			const float fx = float(rkNetActorData.m_lCurX);
			const float fy = float(rkNetActorData.m_lCurY);
			if (fabsf(kCur.x - fx) > 50.0f || fabsf(kCur.y - fy) > 50.0f)
			{
				pExist->NEW_Stop();
				pExist->NEW_SetPixelPosition(TPixelPosition(fx, fy,
					CPythonBackground::Instance().GetHeight(fx, fy)));
			}
		}
		// Alive already (AdditionalInfo / Add without Delete): refresh in-place.
		// Full Delete+Create on every mount made ride/dismount lag several seconds.
		pExist->ChangeArmor(rkNetActorData.m_dwArmor);
		pExist->ChangeWeapon(rkNetActorData.m_dwWeapon, rkNetActorData.m_dwArrowType);
		pExist->ChangeHair(rkNetActorData.m_dwHair);
#ifdef ENABLE_SASH_SYSTEM
		pExist->ChangeSash(rkNetActorData.m_dwSash);
#endif
#ifdef ENABLE_AURA_SYSTEM
		pExist->ChangeAura(rkNetActorData.m_dwAura);
#endif
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
		pExist->ChangeGuild(rkNetActorData.m_dwGuildID, rkNetActorData.m_dwNewIsGuildName);
#else
		pExist->ChangeGuild(rkNetActorData.m_dwGuildID);
#endif
		pExist->SetAffectFlagContainer(rkNetActorData.m_kAffectFlags);
		pExist->SetMoveSpeed(rkNetActorData.m_dwMovSpd);
		pExist->SetAttackSpeed(rkNetActorData.m_dwAtkSpd);
		pExist->SetAlignment(rkNetActorData.m_sAlignment);
		pExist->SetPKMode(rkNetActorData.m_byPKMode);
		pExist->SetStateFlags(rkNetActorData.m_dwStateFlags);
		{
			const DWORD dwNewMount = rkNetActorData.m_dwMountVnum;
			const bool bMounted = pExist->IsMountingHorse() ? true : false;
			const UINT dwCurMount = pExist->GetMountVnum();
			if (dwNewMount != 0)
			{
				if (!bMounted || dwCurMount != dwNewMount)
					pExist->MountHorse(dwNewMount);
			}
			else if (bMounted)
			{
				pExist->DismountHorse();
			}
		}
		m_kRecentRemovedVID.erase(rkNetActorData.m_dwVID);
		return;
	}

	// Main always immediate. PC/mount that were just CharacterDelete'd (mount
	// re-ADD) must also recreate now — budget drip made mount/dismount lag seconds.
	const bool bMain = __IsMainActorVID(rkNetActorData.m_dwVID) ? true : false;
	bool bRecentPcRemount = false;
	{
		std::map<DWORD, DWORD>::iterator itRm = m_kRecentRemovedVID.find(rkNetActorData.m_dwVID);
		if (itRm != m_kRecentRemovedVID.end())
		{
			const DWORD dwAge = ELTimer_GetMSec() - itRm->second;
			const BYTE bType = rkNetActorData.m_bType;
			const bool bPcOrMount =
				bType == CActorInstance::TYPE_PC
				|| bType == CActorInstance::TYPE_POLY
				|| bType == CActorInstance::TYPE_HORSE
				|| rkNetActorData.m_dwMountVnum != 0;
			if (bPcOrMount && dwAge < 3000)
				bRecentPcRemount = true;
			m_kRecentRemovedVID.erase(itRm);
		}
	}
	// Local-warp view rebuild: create immediately (not budget drip) so mobs/stones
	// rematerialize in the same burst as the ADDs — drip left the field empty
	// while the player held W + rotated the camera.
	if (bMain || bRecentPcRemount || __IsInLocalWarpWindow())
		__AppendCharacterManagerActor(rkNetActorData);
}

void CNetworkActorManager::RemoveActor(DWORD dwVID)
{
	std::map<DWORD, SNetworkActorData>::iterator f=m_kNetActorDict.find(dwVID);
	if (m_kNetActorDict.end()==f)
	{
#ifdef _DEBUG
		TraceError("CNetworkActorManager::RemoveActor(dwVID=%d) - NOT EXIST VID", dwVID);
#endif
		return;
	}

	SNetworkActorData& rkNetActorData=f->second;
	// Park instead of destroy (see m_kParkedVID). Same-tree ViewReencode and
	// legacy RefreshWarpView DEL+ADD the whole view after minimap warp —
	// destroying made every mob/PC/stone vanish (no texttails / minimap dots).
	// A parked instance stays on screen; the re-ADD refreshes it in place.
	// A real removal disappears when the park hold expires (no re-ADD).
	const bool bWarpWindow = __IsInLocalWarpWindow();
#ifndef LOCAL_PARK_HOLD_MS
#define LOCAL_PARK_HOLD_MS 700u
#endif

	// Main: never destroy during local-warp view refresh. Server DELs+ADDs self
	// on ViewReencode; deleting main dropped the mount and main ptr and left the
	// world empty until recreate. Keep the instance; re-ADD refreshes in place.
	if (__IsMainActorVID(dwVID) && bWarpWindow)
	{
		m_kRecentRemovedVID[dwVID] = ELTimer_GetMSec();
		m_kNetActorDict.erase(f);
		return;
	}

	bool bParked = false;
	if (!__IsMainActorVID(dwVID))
	{
		CInstanceBase* pkPark = __GetCharacterManager().GetInstancePtr(dwVID);
		// Alive stones must park too during warp window — hard-delete cleared
		// metins from ChrMgr (and minimap) until a slow budget recreate.
		const bool bStoneOk = pkPark && pkPark->IsStone() && !pkPark->IsDead() && bWarpWindow;
		const bool bNormalOk = pkPark && !pkPark->IsStone() && !pkPark->IsDead()
			&& !pkPark->IsGroundMountEntity();
		if (bStoneOk || bNormalOk)
		{
			const DWORD now = ELTimer_GetMSec();
			m_kParkedVID[dwVID] = now + (bWarpWindow ? LOCAL_WARP_PARK_HOLD_MS : LOCAL_PARK_HOLD_MS);
			bParked = true;
		}
	}
	if (!bParked)
		__RemoveCharacterManagerActor(rkNetActorData);
	m_kRecentRemovedVID[dwVID] = ELTimer_GetMSec();

	m_kNetActorDict.erase(f);
}

void CNetworkActorManager::UpdateActor(const SNetworkUpdateActorData& c_rkNetUpdateActorData)
{
	std::map<DWORD, SNetworkActorData>::iterator f=m_kNetActorDict.find(c_rkNetUpdateActorData.m_dwVID);
	if (m_kNetActorDict.end()==f)
	{
#ifdef _DEBUG
		TraceError("CNetworkActorManager::UpdateActor(dwVID=%d) - NOT EXIST VID", c_rkNetUpdateActorData.m_dwVID);
#endif
		return;
	}

	SNetworkActorData& rkNetActorData=f->second;

	CInstanceBase* pkInstFind=__FindActor(rkNetActorData);
	if (pkInstFind)
	{
		pkInstFind->ChangeArmor(c_rkNetUpdateActorData.m_dwArmor);
		pkInstFind->ChangeWeapon(c_rkNetUpdateActorData.m_dwWeapon, c_rkNetUpdateActorData.m_dwArrowType);
		//pkInstFind->ChangeWeapon(c_rkNetUpdateActorData.m_dwWeapon);
		pkInstFind->ChangeHair(c_rkNetUpdateActorData.m_dwHair);
		#ifdef ENABLE_SASH_SYSTEM
		pkInstFind->ChangeSash(c_rkNetUpdateActorData.m_dwSash);
		#endif
#ifdef ENABLE_AURA_SYSTEM
		pkInstFind->ChangeAura(c_rkNetUpdateActorData.m_dwAura);
#endif
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
		pkInstFind->ChangeGuild(c_rkNetUpdateActorData.m_dwGuildID, c_rkNetUpdateActorData.m_dwNewIsGuildName);
#else
		pkInstFind->ChangeGuild(c_rkNetUpdateActorData.m_dwGuildID);
#endif
		pkInstFind->SetAffectFlagContainer(c_rkNetUpdateActorData.m_kAffectFlags);
		pkInstFind->SetMoveSpeed(c_rkNetUpdateActorData.m_dwMovSpd);
		pkInstFind->SetAttackSpeed(c_rkNetUpdateActorData.m_dwAtkSpd);

#ifdef __ACHIEVEMENT__
		pkInstFind->SetAchievementTitle(c_rkNetUpdateActorData.m_wAchievementTitle);
		pkInstFind->SetAchievementCustomTitle(
			c_rkNetUpdateActorData.m_bAchievementCustomTitleStatus,
			c_rkNetUpdateActorData.m_szAchievementCustomTitle,
			c_rkNetUpdateActorData.m_bAchievementCustomTitleText,
			c_rkNetUpdateActorData.m_bAchievementCustomTitleOutline
		);
#endif
#ifdef ENABLE_GAME_STATISTICS
		pkInstFind->SetTitleIndex(c_rkNetUpdateActorData.m_bRankingTitleIndex);
#endif

		pkInstFind->SetAlignment(c_rkNetUpdateActorData.m_sAlignment);
#ifdef NEW_PET_SYSTEM
		pkInstFind->SetLevelText(c_rkNetUpdateActorData.m_dwLevel);
#endif
#ifdef ENABLE_YOHARA_SYSTEM
		if (c_rkNetUpdateActorData.m_dwConquerorLevel > 0)
			pkInstFind->SetConquerorLevelText(c_rkNetUpdateActorData.m_dwConquerorLevel);
#endif

		pkInstFind->SetPKMode(c_rkNetUpdateActorData.m_byPKMode);
#ifdef ENABLE_PLAYTIME_ICON
		pkInstFind->SetPlayTime(c_rkNetUpdateActorData.m_dwPlayTime);
#endif
		pkInstFind->SetStateFlags(c_rkNetUpdateActorData.m_dwStateFlags);
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		pkInstFind->ChangeSkillColor(*c_rkNetUpdateActorData.m_dwSkillColor);
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
		pkInstFind->ChangeEffectColor(*c_rkNetUpdateActorData.m_dwEffectColor);
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
		pkInstFind->ChangeWeaponTraceColor(c_rkNetUpdateActorData.m_dwWeaponTraceColor);
#endif
#ifdef __SKILL_COSTUME__
		pkInstFind->SetSkillMotion(c_rkNetUpdateActorData.m_bSkillMotion);
#endif
#if defined(WJ_COMBAT_ZONE)
		pkInstFind->SetCombatZoneRank(c_rkNetUpdateActorData.combat_zone_rank);
		pkInstFind->SetCombatZonePoints(c_rkNetUpdateActorData.combat_zone_points);
#endif
#ifdef ENABLE_SHINING_SYSTEM
		for (int i = 0; i < CHR_SHINING_NUM; i++)
			pkInstFind->SetShining(i, c_rkNetUpdateActorData.m_dwShining[i]);
		//pkInstFind->AttachShiningEffect();
#endif
		// CharacterUpdate carries dwMountVnum. Was commented out -> remotes kept
		// the rider visually mounted after dismount (empty horse could also linger).
		{
			const DWORD dwNewMount = c_rkNetUpdateActorData.m_dwMountVnum;
			const bool bMounted = pkInstFind->IsMountingHorse() ? true : false;
			const UINT dwCurMount = pkInstFind->GetMountVnum();
			if (dwNewMount != 0)
			{
				if (!bMounted || dwCurMount != dwNewMount)
					pkInstFind->MountHorse(dwNewMount);
			}
			else if (bMounted)
			{
				pkInstFind->DismountHorse();
			}
		}
	}
	rkNetActorData.m_dwMountVnum = c_rkNetUpdateActorData.m_dwMountVnum;
	rkNetActorData.m_kAffectFlags=c_rkNetUpdateActorData.m_kAffectFlags;
#if defined(WJ_COMBAT_ZONE)
	rkNetActorData.combat_zone_rank = c_rkNetUpdateActorData.combat_zone_rank;
	rkNetActorData.combat_zone_points = c_rkNetUpdateActorData.combat_zone_points;
#endif
#ifdef NEW_PET_SYSTEM
	rkNetActorData.m_dwLevel=c_rkNetUpdateActorData.m_dwLevel;
#endif
	rkNetActorData.m_dwGuildID=c_rkNetUpdateActorData.m_dwGuildID;
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
	rkNetActorData.m_dwNewIsGuildName = c_rkNetUpdateActorData.m_dwNewIsGuildName;
#endif
	//rkNetActorData.m_dwLevel=c_rkNetUpdateActorData.m_dwLevel;
#ifdef ENABLE_YOHARA_SYSTEM
	rkNetActorData.m_dwConquerorLevel=c_rkNetUpdateActorData.m_dwConquerorLevel;
#endif
	rkNetActorData.m_dwMovSpd=c_rkNetUpdateActorData.m_dwMovSpd;
	rkNetActorData.m_dwAtkSpd=c_rkNetUpdateActorData.m_dwAtkSpd;
	rkNetActorData.m_dwArmor=c_rkNetUpdateActorData.m_dwArmor;
	rkNetActorData.m_dwWeapon=c_rkNetUpdateActorData.m_dwWeapon;
	rkNetActorData.m_dwHair=c_rkNetUpdateActorData.m_dwHair;
	#ifdef ENABLE_SASH_SYSTEM
	rkNetActorData.m_dwSash = c_rkNetUpdateActorData.m_dwSash;
	#endif
	rkNetActorData.m_dwArrowType=c_rkNetUpdateActorData.m_dwArrowType;

	rkNetActorData.m_sAlignment=c_rkNetUpdateActorData.m_sAlignment;
	rkNetActorData.m_byPKMode=c_rkNetUpdateActorData.m_byPKMode;
#ifdef ENABLE_PLAYTIME_ICON
	rkNetActorData.m_dwPlayTime=c_rkNetUpdateActorData.m_dwPlayTime;
#endif
#ifdef __ACHIEVEMENT__
	rkNetActorData.m_wAchievementTitle = c_rkNetUpdateActorData.m_wAchievementTitle;
	rkNetActorData.m_bAchievementCustomTitleStatus = c_rkNetUpdateActorData.m_bAchievementCustomTitleStatus;
	strncpy(rkNetActorData.m_szAchievementCustomTitle, c_rkNetUpdateActorData.m_szAchievementCustomTitle, sizeof(rkNetActorData.m_szAchievementCustomTitle) - 1);
	rkNetActorData.m_szAchievementCustomTitle[sizeof(rkNetActorData.m_szAchievementCustomTitle) - 1] = '\0';
	memcpy(rkNetActorData.m_bAchievementCustomTitleText, c_rkNetUpdateActorData.m_bAchievementCustomTitleText, sizeof(rkNetActorData.m_bAchievementCustomTitleText));
	memcpy(rkNetActorData.m_bAchievementCustomTitleOutline, c_rkNetUpdateActorData.m_bAchievementCustomTitleOutline, sizeof(rkNetActorData.m_bAchievementCustomTitleOutline));
#endif
#ifdef ENABLE_GAME_STATISTICS
	rkNetActorData.m_bRankingTitleIndex = c_rkNetUpdateActorData.m_bRankingTitleIndex;
#endif
#ifdef ENABLE_AURA_SYSTEM
	rkNetActorData.m_dwAura=c_rkNetUpdateActorData.m_dwAura;
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	memcpy(rkNetActorData.m_dwSkillColor, c_rkNetUpdateActorData.m_dwSkillColor, sizeof(rkNetActorData.m_dwSkillColor));
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	memcpy(rkNetActorData.m_dwEffectColor, c_rkNetUpdateActorData.m_dwEffectColor, sizeof(rkNetActorData.m_dwEffectColor));
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
	rkNetActorData.m_dwWeaponTraceColor = c_rkNetUpdateActorData.m_dwWeaponTraceColor;
#endif
#ifdef __SKILL_COSTUME__
	memcpy(rkNetActorData.m_bSkillMotion, c_rkNetUpdateActorData.m_bSkillMotion, sizeof(rkNetActorData.m_bSkillMotion));
#endif
}

void CNetworkActorManager::MoveActor(const SNetworkMoveActorData& c_rkNetMoveActorData)
{
	std::map<DWORD, SNetworkActorData>::iterator f=m_kNetActorDict.find(c_rkNetMoveActorData.m_dwVID);
	if (m_kNetActorDict.end()==f)
	{
#ifdef _DEBUG
		TraceError("CNetworkActorManager::MoveActor(dwVID=%d) - NOT EXIST VID", c_rkNetMoveActorData.m_dwVID);
#endif
		return;
	}

	SNetworkActorData& rkNetActorData=f->second;

	const unsigned int moveSpeed = rkNetActorData.m_bType == CActorInstance::TYPE_ENEMY
		&& c_rkNetMoveActorData.m_dwFunc == CInstanceBase::FUNC_WAIT
		&& c_rkNetMoveActorData.m_dwArg != 0
		? 99u + c_rkNetMoveActorData.m_dwArg : 0;
	if (moveSpeed)
		rkNetActorData.m_dwMovSpd = moveSpeed;

	CInstanceBase* pkInstFind=__FindActor(rkNetActorData, c_rkNetMoveActorData.m_lPosX, c_rkNetMoveActorData.m_lPosY);
	if (pkInstFind)
	{
		if (moveSpeed)
			pkInstFind->SetMoveSpeed(moveSpeed);
		TPixelPosition kPPosDst;
		kPPosDst.x=float(c_rkNetMoveActorData.m_lPosX);
		kPPosDst.y=float(c_rkNetMoveActorData.m_lPosY);
		kPPosDst.z=0.0f;

		pkInstFind->PushTCPState(c_rkNetMoveActorData.m_dwTime, kPPosDst,
			c_rkNetMoveActorData.m_fRot, c_rkNetMoveActorData.m_dwFunc, c_rkNetMoveActorData.m_dwArg);
	}

	rkNetActorData.SetDstPosition(c_rkNetMoveActorData.m_dwTime,
		c_rkNetMoveActorData.m_lPosX, c_rkNetMoveActorData.m_lPosY, c_rkNetMoveActorData.m_dwDuration);
	rkNetActorData.m_fRot=c_rkNetMoveActorData.m_fRot;
}

void CNetworkActorManager::AttackActor(const SNetworkAttackActorData& c_rkNetAttackActorData)
{
	// Find attacker
	std::map<DWORD, SNetworkActorData>::iterator fAttacker = m_kNetActorDict.find(c_rkNetAttackActorData.m_dwAttackerVID);
	if (m_kNetActorDict.end() == fAttacker)
	{
#ifdef _DEBUG
		TraceError("CNetworkActorManager::AttackActor(dwAttackerVID=%d) - NOT EXIST VID", c_rkNetAttackActorData.m_dwAttackerVID);
#endif
		return;
	}

	SNetworkActorData& rkNetAttackerData = fAttacker->second;
	CInstanceBase* pkInstAttacker = __FindActor(rkNetAttackerData);
	if (!pkInstAttacker)
		return;

	// Skip if this is the main character (we already handled the local attack)
	if (__IsMainActorVID(c_rkNetAttackActorData.m_dwAttackerVID))
		return;

	// Mark that server confirmed the attack (for remote characters)
	pkInstAttacker->ServerAttack(c_rkNetAttackActorData.m_dwVictimVID);

	// Find victim to get blending position info for sync
	std::map<DWORD, SNetworkActorData>::iterator fVictim = m_kNetActorDict.find(c_rkNetAttackActorData.m_dwVictimVID);
	if (m_kNetActorDict.end() == fVictim)
		return;

	SNetworkActorData& rkNetVictimData = fVictim->second;
	CInstanceBase* pkInstVictim = __FindActor(rkNetVictimData);
	if (!pkInstVictim)
		return;

	// Apply blending position info if attacker is being pushed/synced
	if (c_rkNetAttackActorData.m_dwBlendDuration > 0)
	{
		TPixelPosition kSyncDest;
		kSyncDest.x = c_rkNetAttackActorData.m_fSyncDestX;
		kSyncDest.y = c_rkNetAttackActorData.m_fSyncDestY;
		kSyncDest.z = 0.0f;

		pkInstAttacker->SetBlendingPosition(kSyncDest);
	}

	// Update attacker position from packet
	rkNetAttackerData.SetPosition(c_rkNetAttackActorData.m_lX, c_rkNetAttackActorData.m_lY);
}

void CNetworkActorManager::SyncActor(DWORD dwVID, long lPosX, long lPosY)
{
	std::map<DWORD, SNetworkActorData>::iterator f=m_kNetActorDict.find(dwVID);
	if (m_kNetActorDict.end()==f)
	{
#ifdef _DEBUG
		TraceError("CNetworkActorManager::SyncActor(dwVID=%d) - NOT EXIST VID", dwVID);
#endif
		return;
	}

	SNetworkActorData& rkNetActorData=f->second;

	CInstanceBase* pkInstFind=__FindActor(rkNetActorData);
	if (pkInstFind)
	{
		pkInstFind->NEW_SyncPixelPosition(lPosX, lPosY);
	}

	rkNetActorData.SetPosition(lPosX, lPosY);
}

void CNetworkActorManager::SetActorOwner(DWORD dwOwnerVID, DWORD dwVictimVID)
{
	std::map<DWORD, SNetworkActorData>::iterator f=m_kNetActorDict.find(dwVictimVID);
	if (m_kNetActorDict.end()==f)
	{
#ifdef _DEBUG
		TraceError("CNetworkActorManager::SetActorOwner(dwOwnerVID=%d, dwVictimVID=%d) - NOT EXIST VID", dwOwnerVID, dwVictimVID);
#endif
		return;
	}

	SNetworkActorData& rkNetActorData=f->second;
	rkNetActorData.m_dwOwnerVID=dwOwnerVID;

	CInstanceBase* pkInstFind=__FindActor(rkNetActorData);
	if (pkInstFind)
	{
		pkInstFind->NEW_SetOwner(rkNetActorData.m_dwOwnerVID);
	}


}
