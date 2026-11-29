#include "StdAfx.h"
#include "InstanceBase.h"
#include "PythonTextTail.h"
#include "AbstractApplication.h"
#include "AbstractPlayer.h"
#include "PythonPlayer.h"
#include "PythonSystem.h"

#include "../EffectLib/EffectManager.h"
#include "../EffectLib/ParticleSystemData.h"
#include "../EterLib/Camera.h"
#include "../EterGrnLib/LODController.h"
#include "../EterGrnLib/ModelInstance.h"
#include "../GameLib/RaceManager.h"

#include "PythonApplication.h"
#include "PythonCharacterManager.h"
#ifdef ENABLE_DEBUG_OVERLAY
#include "MetinTraceDebug.h"
#endif

#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
#include "../EterPythonLib/PythonGraphic.h"
#endif

// Must use CreateDamageEffect (late Z-off pass) — CreateEffect puts digits in world
// particles where DX11 depth/batch often hides them on metin/mobs.
#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
#define DAMAGE_CREATE_EFFECT(mgr, crc, pos, rot, scale, color) (mgr).CreateDamageEffect((crc), (pos), (rot), (scale), (color))
#else
#define DAMAGE_CREATE_EFFECT(mgr, crc, pos, rot, scale, color) (mgr).CreateEffect((crc), (pos), (rot), (scale))
#endif

#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
static void CreateImproveDamageEffect(CEffectManager& rkEftMgr, DWORD dwEffectCRC, const Vector3& v3Pos, const Vector3& v3Rot, float scaleImg)
{
	if (dwEffectCRC == 0)
		return;

#ifdef __SCALE_DAMAGE__
	rkEftMgr.SetEffectParticleScale(dwEffectCRC, scaleImg, scaleImg);
#endif
	DAMAGE_CREATE_EFFECT(rkEftMgr, dwEffectCRC, v3Pos, v3Rot, scaleImg, 0);
}
#endif

#ifdef __ARENA_LEAGUE__
#include "PythonArenaLeague.h"
#endif

#if defined(__BL_BATTLE_ROYALE__)
#include "PythonBackground.h"
#include "PythonBattleRoyaleManager.h"
#endif

float CInstanceBase::ms_fDustGap;
float CInstanceBase::ms_fHorseDustGap;
DWORD CInstanceBase::ms_adwCRCAffectEffect[CInstanceBase::EFFECT_NUM];
std::string CInstanceBase::ms_astAffectEffectAttachBone[EFFECT_NUM];

#define BYTE_COLOR_TO_D3DX_COLOR(r, g, b) Color(float(r)/255.0f, float(g)/255.0f, float(b)/255.0f, 1.0f)

/*
Color CInstanceBase::ms_kD3DXClrPC(0xFFFFD84D);//1.0f, 0.8470f, 0.3f, 1.0f
Color CInstanceBase::ms_kD3DXClrNPC(0xFF7BE85E);//0.4823f, 0.9098f, 0.3686f, 1.0f
Color CInstanceBase::ms_kD3DXClrMOB(0xFFEC170a);//0.9254f, 0.0901f, 0.0392f, 1.0f
Color CInstanceBase::ms_kD3DXClrPVP(0xFF8532D9);
Color CInstanceBase::ms_kD3DXClrPVPSelf(0xFFEE36DF);
Color CInstanceBase::ms_kD3DXClrKiller = BYTE_COLOR_TO_D3DX_COLOR(180, 100, 0);
Color CInstanceBase::ms_kD3DXClrTitle[CInstanceBase::TITLE_MAX_NUM] =
{
	BYTE_COLOR_TO_D3DX_COLOR(  0, 204, 255),
	BYTE_COLOR_TO_D3DX_COLOR(  0, 144, 255),
	BYTE_COLOR_TO_D3DX_COLOR( 92, 110, 255),
	BYTE_COLOR_TO_D3DX_COLOR(155, 155, 255),
	0xFFFFFFFF, // None
	BYTE_COLOR_TO_D3DX_COLOR(207, 117,   0),
	BYTE_COLOR_TO_D3DX_COLOR(235,  83,   0),
	BYTE_COLOR_TO_D3DX_COLOR(227,   0,   0),
	BYTE_COLOR_TO_D3DX_COLOR(255,   0,   0),
};
*/

Color g_akD3DXClrTitle[CInstanceBase::TITLE_NUM];
Color g_akD3DXClrName[CInstanceBase::NAMECOLOR_NUM];

#ifdef __ACHIEVEMENT__
std::map<WORD, std::pair<std::string, DWORD>> g_AchievementTitleNameMap;
#endif

std::map<int, std::string> g_TitleNameMap;
std::set<DWORD> g_kSet_dwPVPReadyKey;
std::set<DWORD> g_kSet_dwPVPKey;
std::set<DWORD> g_kSet_dwGVGKey;
std::set<DWORD> g_kSet_dwDUELKey;

bool g_isEmpireNameMode=false;

void  CInstanceBase::SetEmpireNameMode(bool isEnable)
{
	g_isEmpireNameMode=isEnable;

	if (isEnable)
	{
		g_akD3DXClrName[NAMECOLOR_MOB]=g_akD3DXClrName[NAMECOLOR_EMPIRE_MOB];
		g_akD3DXClrName[NAMECOLOR_NPC]=g_akD3DXClrName[NAMECOLOR_EMPIRE_NPC];
		g_akD3DXClrName[NAMECOLOR_PC]=g_akD3DXClrName[NAMECOLOR_NORMAL_PC];

		for (UINT uEmpire=1; uEmpire<EMPIRE_NUM; ++uEmpire)
			g_akD3DXClrName[NAMECOLOR_PC+uEmpire]=g_akD3DXClrName[NAMECOLOR_EMPIRE_PC+uEmpire];

	}
	else
	{
		g_akD3DXClrName[NAMECOLOR_MOB]=g_akD3DXClrName[NAMECOLOR_NORMAL_MOB];
		g_akD3DXClrName[NAMECOLOR_NPC]=g_akD3DXClrName[NAMECOLOR_NORMAL_NPC];

		for (UINT uEmpire=0; uEmpire<EMPIRE_NUM; ++uEmpire)
			g_akD3DXClrName[NAMECOLOR_PC+uEmpire]=g_akD3DXClrName[NAMECOLOR_NORMAL_PC];
	}
}

#ifdef __AUTO_QUQUE_ATTACK__
void CInstanceBase::SetAutoFarmAffect(const bool bStatus)
{
	if (bStatus)
	{
		__EffectContainer_AttachEffect(EFFECT_METIN_QUEUE);
		// Force attaching matrix onto the stone immediately (VTF Transform skip).
		m_bMetinNeedXform = true;
		m_GraphicThingInstance.UpdateAttachingInstances();
	}
	else
		__EffectContainer_DetachEffect(EFFECT_METIN_QUEUE);
}
#endif

const Color& CInstanceBase::GetIndexedNameColor(UINT eNameColor)
{
	if (eNameColor>=NAMECOLOR_NUM)
	{
		static Color s_kD3DXClrNameDefault(0xffffffff);
		return s_kD3DXClrNameDefault;
	}

	return g_akD3DXClrName[eNameColor];
}

void CInstanceBase::AddDamageEffect(long long damage,BYTE flag,BOOL bSelf,BOOL bTarget, DWORD dwVictimVID, DWORD dwAttackerVID)
{
	if (CPythonSystem::Instance().IsShowDamage() && !CPythonApplication::Instance().IsMinimizedWnd())
	{
		static const size_t DAMAGE_QUEUE_MAX = 12;

		if (damage > 0)
		{
			flag &= ~(DAMAGE_BLOCK | DAMAGE_DODGE
#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
				| DAMAGE_MISS
#endif
				);
			for (CommandDamageQueue::iterator it = m_DamageQueue.begin(); it != m_DamageQueue.end(); )
			{
				if ((it->flag & (DAMAGE_BLOCK | DAMAGE_DODGE
#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
					| DAMAGE_MISS
#endif
					))
					&& it->dwVictimVID == dwVictimVID
					&& it->dwAttackerVID == dwAttackerVID)
				{
					it = m_DamageQueue.erase(it);
				}
				else
				{
					++it;
				}
			}
		}
		else if (!(flag & (DAMAGE_BLOCK | DAMAGE_DODGE
#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
			| DAMAGE_MISS
#endif
			)))
		{
			return;
		}

		while (m_DamageQueue.size() >= DAMAGE_QUEUE_MAX)
			m_DamageQueue.pop_front();

		SEffectDamage sDamage;
		sDamage.bSelf = bSelf;
		sDamage.bTarget = bTarget;
		sDamage.damage = damage;
		sDamage.flag = flag;
		sDamage.dwVictimVID = dwVictimVID;
		sDamage.dwAttackerVID = dwAttackerVID;
		m_DamageQueue.push_back(sDamage);
	}
}

bool CInstanceBase::ProcessDamage()
{
	if (m_DamageQueue.empty())
		return false;

	SEffectDamage sDamage = m_DamageQueue.front();

	m_DamageQueue.pop_front();

	long long damage = sDamage.damage;
	BYTE flag = sDamage.flag;
	BOOL bSelf = sDamage.bSelf;
	BOOL bTarget = sDamage.bTarget;

	if (damage > 0)
		flag &= ~(DAMAGE_BLOCK | DAMAGE_DODGE
#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
			| DAMAGE_MISS
#endif
			);

	CCamera* pCamera = CCameraManager::Instance().GetCurrentCamera();
	float cameraAngle = GetDegreeFromPosition2(pCamera->GetTarget().x, pCamera->GetTarget().y, pCamera->GetEye().x, pCamera->GetEye().y);

	const float scaleImg = CPythonSystem::Instance().GetScaleDamage();
	const DWORD FONT_WIDTH = ceil(scaleImg * (30 / 0.5));
#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
	const float fIconOffset = ceil(45.0f * scaleImg / 0.5f);
#endif

	CEffectManager& rkEftMgr = CEffectManager::Instance();

	Vector3 v3Pos = m_GraphicThingInstance.GetPosition();
	v3Pos.z += float(m_GraphicThingInstance.GetHeight());

	Vector3 v3Rot = Vector3(0.0f, 0.0f, cameraAngle);

	const bool bHighPriorityDamage = (bSelf || bTarget) ? true : false;

#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
	if ((flag & DAMAGE_DODGE) || (flag & DAMAGE_BLOCK) || (flag & DAMAGE_MISS))
	{
#ifdef ENABLE_FIX_MOBS_LAG
		if (!rkEftMgr.AcquireCombatEffectSpawn(v3Pos, bHighPriorityDamage))
			return true;
#endif
		if (bSelf)
		{
			DWORD dwSpecialEffect = EFFECT_DAMAGE_MISS;
			if (flag == DAMAGE_DODGE)
				dwSpecialEffect = EFFECT_DAMAGE_DODGE;
			else if (flag == DAMAGE_BLOCK)
				dwSpecialEffect = EFFECT_DAMAGE_BLOCK;

			CInstanceBase* pInstAttacker = CPythonCharacterManager::Instance().GetInstancePtr(sDamage.dwAttackerVID);
			if (pInstAttacker && pInstAttacker->IsPC())
				dwSpecialEffect = EFFECT_DAMAGE_MISS;

			DWORD dwEffectCRC = ms_adwCRCAffectEffect[dwSpecialEffect];
			if (dwEffectCRC != 0)
				CreateImproveDamageEffect(rkEftMgr, dwEffectCRC, v3Pos, v3Rot, scaleImg);
			else
				CreateImproveDamageEffect(rkEftMgr, ms_adwCRCAffectEffect[EFFECT_DAMAGE_MISS], v3Pos, v3Rot, scaleImg);
		}
		else
		{
			CreateImproveDamageEffect(rkEftMgr, ms_adwCRCAffectEffect[EFFECT_DAMAGE_TARGETMISS], v3Pos, v3Rot, scaleImg);
		}
		return true;
	}
#else
	if ((flag & DAMAGE_DODGE) || (flag & DAMAGE_BLOCK))
	{
#ifdef ENABLE_FIX_MOBS_LAG
		if (!rkEftMgr.AcquireCombatEffectSpawn(v3Pos, bHighPriorityDamage))
			return true;
#endif
		if (bSelf)
			DAMAGE_CREATE_EFFECT(rkEftMgr, ms_adwCRCAffectEffect[EFFECT_DAMAGE_MISS], v3Pos, v3Rot, scaleImg, 0);
		else
			DAMAGE_CREATE_EFFECT(rkEftMgr, ms_adwCRCAffectEffect[EFFECT_DAMAGE_TARGETMISS], v3Pos, v3Rot, scaleImg, 0);
		return true;
	}
#endif

#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
	DWORD dwCritPenetrateEffect = 0;
#endif

	
	std::string strDamageType;
	DWORD rdwCRCEft = 0;
	/*
	if ((flag & DAMAGE_POISON))
	{
		strDamageType = "poison_";
		rdwCRCEft = EFFECT_DAMAGE_POISON;
	}
	else
	*/
	{
		if (bSelf)
		{
			strDamageType = "damage_";
			if (m_bDamageEffectType == 0)
				rdwCRCEft = EFFECT_DAMAGE_SELFDAMAGE;
			else
				rdwCRCEft = EFFECT_DAMAGE_SELFDAMAGE2;
			m_bDamageEffectType = !m_bDamageEffectType;
		}
		else if (bTarget == false)
		{
			return false; // ���� ���� �ȵ�.
		}
		else
		{
#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
			if (!IsPC())
			{
				const bool bCritical = (flag & DAMAGE_CRITICAL) != 0;
				const bool bPenetrate = (flag & DAMAGE_PENETRATE) != 0;
				if (bPenetrate && bCritical)
					dwCritPenetrateEffect = EFFECT_DAMAGE_MIX_CRITICAL_PENETRATE;
				else if (bCritical)
					dwCritPenetrateEffect = EFFECT_DAMAGE_CRITICAL;
				else if (bPenetrate)
					dwCritPenetrateEffect = EFFECT_DAMAGE_PENETRATE;
			}

			{
				float fHeight = float(m_GraphicThingInstance.GetHeight());
				float fScreenX, fScreenY, fScreenZ;
				CPythonGraphic::Instance().ProjectPosition(v3Pos.x, v3Pos.y, v3Pos.z, &fScreenX, &fScreenY, &fScreenZ);
				if (fScreenY < 100.0f)
					v3Pos.z -= fHeight * 0.25f;
			}

			if (flag & DAMAGE_DOUBLE)
				strDamageType = "target_blue_";
			else if (dwCritPenetrateEffect != 0)
				strDamageType = "target_";
			else if (flag & DAMAGE_CRITICAL)
				strDamageType = "target_crit_";
			else
				strDamageType = "target_";
#else
			if (flag & DAMAGE_DOUBLE)
				strDamageType = "target_blue_";
			else if (flag & DAMAGE_CRITICAL)
				strDamageType = "target_crit_";
			else
				strDamageType = "target_";
#endif
			rdwCRCEft = EFFECT_DAMAGE_TARGET;
		}
	}

	DWORD index = 0;
	DWORD num = 0;
	std::vector<std::string> textures;

#ifdef ENABLE_SELECT_DAMAGE_TYPE
	const auto selectedDamageType = CPythonSystem::Instance().GetDamageType();
	const auto selectedDamageTypeRenewal = CPythonSystem::Instance().GetDamageTypeRenewal();
	DWORD idxMultiplier = 0;
	DWORD valIdx = 0;
#endif

	while (damage > 0)
	{
		if (index > 18)
			break;
		num = (DWORD)(damage % 10);
		damage /= 10;
		char numBuf[MAX_PATH];

#ifdef ENABLE_SELECT_DAMAGE_TYPE
		if (selectedDamageTypeRenewal == 0)
		{
			sprintf(numBuf, "%d.dds", num);
			textures.push_back("d:/ymir work/effect/affect/damagevalue/" + strDamageType + numBuf);
		}
		else
		{
			sprintf(numBuf, "%d.png", num);
			textures.push_back("d:/ymir work/effect/affect/damagevalue2/" + strDamageType + numBuf);
		}
#else
		sprintf(numBuf, "%d.dds", num);
		textures.push_back("d:/ymir work/effect/affect/damagevalue/" + strDamageType + numBuf);
#endif

		rkEftMgr.SetEffectTextures(ms_adwCRCAffectEffect[rdwCRCEft], textures, scaleImg, scaleImg);
		Matrix matrix, matTrans;
		MatrixIdentity(&matrix);
		matrix._41 = v3Pos.x;
		matrix._42 = v3Pos.y;
		matrix._43 = v3Pos.z;
		MatrixTranslation(&matrix, v3Pos.x, v3Pos.y, v3Pos.z);
		MatrixMultiply(&matrix, &pCamera->GetInverseViewMatrix(), &matrix);

#ifdef ENABLE_SELECT_DAMAGE_TYPE
		if (selectedDamageType == 0)
		{
			MatrixTranslation(&matTrans, FONT_WIDTH * index, 0, 0);
		}
		else
		{
			MatrixTranslation(&matTrans, FONT_WIDTH * idxMultiplier, 0, 0);
		}
#else
		MatrixTranslation(&matTrans, FONT_WIDTH * index, 0, 0);
#endif

		matTrans._41 = -matTrans._41;
		matrix = matTrans * matrix;
		MatrixMultiply(&matrix, &pCamera->GetViewMatrix(), &matrix);

		DAMAGE_CREATE_EFFECT(rkEftMgr, ms_adwCRCAffectEffect[rdwCRCEft], Vector3(matrix._41, matrix._42, matrix._43), v3Rot, scaleImg, 0);

		textures.clear();

		index++;

#ifdef ENABLE_SELECT_DAMAGE_TYPE
		if (selectedDamageType >= 1)
		{
			idxMultiplier++;
			if (damage > 0 && (index % 3) == 0)
			{
				if (selectedDamageType == 2)
				{
					// K, M, B, T letters
					if (valIdx > 2)
					{
						textures.push_back("d:/ymir work/effect/affect/damagevalue/t.png");
					}
					else if (valIdx > 1)
					{
						textures.push_back("d:/ymir work/effect/affect/damagevalue/b.png");
					}
					else if (valIdx > 0)
					{
						textures.push_back("d:/ymir work/effect/affect/damagevalue/m.png");
					}
					else
					{
						textures.push_back("d:/ymir work/effect/affect/damagevalue/k.png");
					}
				}
				else if (selectedDamageType == 1)
				{
					// Dot separator (1.234.567)
					if (selectedDamageTypeRenewal == 0)
					{
						textures.push_back("d:/ymir work/effect/affect/damagevalue/" + strDamageType + "dot.png");
					}
					else
					{
						textures.push_back("d:/ymir work/effect/affect/damagevalue2/dot.png");
					}
				}

				rkEftMgr.SetEffectTextures(ms_adwCRCAffectEffect[rdwCRCEft], textures, scaleImg, scaleImg);
				Matrix matrix2, matTrans2;
				MatrixIdentity(&matrix2);
				matrix2._41 = v3Pos.x;
				matrix2._42 = v3Pos.y;
				matrix2._43 = v3Pos.z;
				MatrixTranslation(&matrix2, v3Pos.x, v3Pos.y, v3Pos.z);
				MatrixMultiply(&matrix2, &pCamera->GetInverseViewMatrix(), &matrix2);
				MatrixTranslation(&matTrans2, FONT_WIDTH * idxMultiplier, 0, 0);
				matTrans2._41 = -matTrans2._41;
				matrix2 = matTrans2 * matrix2;
				MatrixMultiply(&matrix2, &pCamera->GetViewMatrix(), &matrix2);
				DAMAGE_CREATE_EFFECT(rkEftMgr, ms_adwCRCAffectEffect[rdwCRCEft], Vector3(matrix2._41, matrix2._42, matrix2._43), v3Rot, scaleImg, 0);
				textures.clear();
				idxMultiplier++;
				if (selectedDamageType == 2)
					valIdx++;
			}
		}
#endif
	}

#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
	if (dwCritPenetrateEffect != 0 && !bSelf && bTarget)
	{
		DWORD iconCol = (index > 0) ? (index - 1) : 0;
#ifdef ENABLE_SELECT_DAMAGE_TYPE
		if (selectedDamageType >= 1)
			iconCol = (idxMultiplier > 0) ? (idxMultiplier - 1) : 0;
#endif
		Matrix matrix, matTrans;
		MatrixIdentity(&matrix);
		MatrixTranslation(&matrix, v3Pos.x, v3Pos.y, v3Pos.z);
		MatrixMultiply(&matrix, &pCamera->GetInverseViewMatrix(), &matrix);
		MatrixTranslation(&matTrans, FONT_WIDTH * iconCol + fIconOffset, 0, 0);
		matTrans._41 = -matTrans._41;
		matrix = matTrans * matrix;
		MatrixMultiply(&matrix, &pCamera->GetViewMatrix(), &matrix);

		DWORD dwIconCRC = ms_adwCRCAffectEffect[dwCritPenetrateEffect];
		if (dwIconCRC != 0)
			CreateImproveDamageEffect(rkEftMgr, dwIconCRC, Vector3(matrix._41, matrix._42, matrix._43), v3Rot, scaleImg);
	}
#endif

	return true;
}

void CInstanceBase::ProcessRemoveOldDamage()
{
	if (m_DamageQueue.empty())
		return;

	// Cache the main actor dead state once (avoid repeated lookups)
	CInstanceBase* pMainActor = CPythonPlayer::Instance().NEW_GetMainActorPtr();
	if (!pMainActor)
		return;
	bool bMainDead = pMainActor->IsDead();

	m_DamageQueue.remove_if([bMainDead](const CInstanceBase::SEffectDamage& sed){
		if ((sed.flag == DAMAGE_POISON) || !sed.bSelf)
			return false;
		if (bMainDead)
			return true;
		// Use the alive map (hash map O(1)) instead of dead list (linear O(N))
		return !CPythonCharacterManager::instance().IsAliveVID(sed.dwAttackerVID);
	});
}

void CInstanceBase::AttachSpecialEffect(DWORD effect, float fScale)
{
	__AttachEffect(effect, fScale);
}

void CInstanceBase::LevelUp()
{
	__AttachEffect(EFFECT_LEVELUP);
}

void CInstanceBase::SkillUp()
{
	__AttachEffect(EFFECT_SKILLUP);
}

void CInstanceBase::CreateSpecialEffect(DWORD iEffectIndex, float fScale)
{
	const Matrix & c_rmatGlobal = m_GraphicThingInstance.GetTransform();

	DWORD dwEffectIndex = CEffectManager::Instance().GetEmptyIndex();
	DWORD dwEffectCRC = ms_adwCRCAffectEffect[iEffectIndex];
	CEffectManager::Instance().CreateEffectInstanceWithScale(dwEffectIndex, dwEffectCRC, fScale);
	CEffectManager::Instance().SelectEffectInstance(dwEffectIndex);
	CEffectManager::Instance().SetEffectInstanceGlobalMatrix(c_rmatGlobal);
}


void CInstanceBase::__EffectContainer_Destroy()
{
	SEffectContainer::Dict& rkDctEftID=__EffectContainer_GetDict();

	SEffectContainer::Dict::iterator i;
	for (i=rkDctEftID.begin(); i!=rkDctEftID.end(); ++i)
		__DetachEffect(i->second);

	rkDctEftID.clear();
}

void CInstanceBase::__EffectContainer_Initialize()
{
	SEffectContainer::Dict& rkDctEftID=__EffectContainer_GetDict();
	rkDctEftID.clear();
}

CInstanceBase::SEffectContainer::Dict& CInstanceBase::__EffectContainer_GetDict()
{
	return m_kEffectContainer.m_kDct_dwEftID;
}

// Return value �� boolean ���� ID �� �ٲߴϴ�
DWORD CInstanceBase::__EffectContainer_AttachEffect(DWORD dwEftKey)
{
	SEffectContainer::Dict& rkDctEftID=__EffectContainer_GetDict();
	SEffectContainer::Dict::iterator f=rkDctEftID.find(dwEftKey);
	if (rkDctEftID.end()!=f)
		return 0;

	DWORD dwEftID=__AttachEffect(dwEftKey, m_GraphicThingInstance.GetScale().x);
	rkDctEftID.insert(SEffectContainer::Dict::value_type(dwEftKey, dwEftID));
	return dwEftID;
}


void CInstanceBase::__EffectContainer_DetachEffect(DWORD dwEftKey)
{
	SEffectContainer::Dict& rkDctEftID=__EffectContainer_GetDict();
	SEffectContainer::Dict::iterator f=rkDctEftID.find(dwEftKey);
	if (rkDctEftID.end()==f)
		return;

	__DetachEffect(f->second);

	rkDctEftID.erase(f);
}

#ifdef ENABLE_NO_COLLISION
bool CInstanceBase::__EffectContainer_IsEffect(DWORD dwEftKey) {
	SEffectContainer::Dict& rkDctEftID = __EffectContainer_GetDict();
	return rkDctEftID.end() == rkDctEftID.find(dwEftKey) ? false : true;
}
#endif

void CInstanceBase::__AttachEmpireEffect(DWORD eEmpire)
{
	if (!__IsExistMainInstance())
		return;

#if defined(__BL_BATTLE_ROYALE__)
	if (CPythonBackground::Instance().IsBattleRoyaleMap() && PythonBattleRoyaleManager::Instance().IsPCTextTailHided())
		return;
#endif

    if (!IsPC())
    {
        return;
    }

#if defined(WJ_COMBAT_ZONE)
	if (IsCombatZoneMap())
		return;
#endif
#ifdef ENABLE_NEW_PET_SYSTEM
	else if (IsPet() || IsNewPet())
		return;
#endif
	CInstanceBase* pkInstMain=__GetMainInstancePtr();

	if (IsWarp())
		return;
	if (IsObject())
		return;
	if (IsFlag())
		return;
	if (IsResource())
		return;

	if (pkInstMain->IsGameMaster())
	{
	}
	else
	{
		if (pkInstMain->IsSameEmpire(*this))
			return;

		// HIDE_OTHER_EMPIRE_EUNHYEONG_ASSASSIN
		if (IsAffect(AFFECT_EUNHYEONG))
			return;
		// END_OF_HIDE_OTHER_EMPIRE_EUNHYEONG_ASSASSIN
	}

	if (IsGameMaster())
		return;

	__EffectContainer_AttachEffect(EFFECT_EMPIRE+eEmpire);
}

void CInstanceBase::__AttachSelectEffect()
{
#ifdef ENABLE_ENTITY_OUTLINE
	if (CPythonSystem::Instance().IsEntityOutline() && IsNPC())
		return;
#endif
	__EffectContainer_AttachEffect(EFFECT_SELECT);
}

void CInstanceBase::__DetachSelectEffect()
{
	__EffectContainer_DetachEffect(EFFECT_SELECT);
}

void CInstanceBase::__AttachTargetEffect()
{
	__EffectContainer_AttachEffect(EFFECT_TARGET);
}

void CInstanceBase::__DetachTargetEffect()
{
	__EffectContainer_DetachEffect(EFFECT_TARGET);
}


void CInstanceBase::__StoneSmoke_Inialize()
{
	m_kStoneSmoke.m_dwEftID=0;
}

void CInstanceBase::__StoneSmoke_Destroy()
{
	if (!m_kStoneSmoke.m_dwEftID)
		return;

	__DetachEffect(m_kStoneSmoke.m_dwEftID);
	m_kStoneSmoke.m_dwEftID=0;
}

void CInstanceBase::__StoneSmoke_Create(DWORD eSmoke)
{
	m_kStoneSmoke.m_dwEftID=m_GraphicThingInstance.AttachSmokeEffect(eSmoke);
}

void CInstanceBase::SetAlpha(float fAlpha)
{
	__SetBlendRenderingMode();
	__SetAlphaValue(fAlpha);
}

void CInstanceBase::BeginSmoothWarpAppear(float fDuration)
{
	if (IsWearingDress())
		return;

	if (fDuration < 0.35f)
		fDuration = 0.35f;

	__SetBlendRenderingMode();
	m_GraphicThingInstance.SetAlphaValue(0.0f);
	m_GraphicThingInstance.BlendAlphaValue(1.0f, fDuration);
}

bool CInstanceBase::UpdateDeleting()
{
	// v90 safety cap: a dead actor is gone after its shatter/die + fade (~1-2 s).
	// If its motion loops (GrannyControlIsComplete never true) it could stay in
	// m_kDeadInstList forever, updated/deformed/drawn every frame. Suspected cause of
	// FPS 540 -> 195 after a 500-metin farm with the same alive count (perf_bench dead=).
	const DWORD kDeleteCapMs = IsStone() ? 4000 : 6000;
	if (m_dwDeleteBlendOutStartMs && (ELTimer_GetMSec() - m_dwDeleteBlendOutStartMs) > kDeleteCapMs)
		return false;

	// Stones: advance blow.msa (shatter) to the end, then hard-remove (no alpha fade).
	if (IsStone())
	{
		bool bDiePlaying = false;
		CGrannyLODController* pLod = m_GraphicThingInstance.GetLODControllerPointer(0);
		if (pLod && pLod->isModelInstance())
		{
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (pMI)
				bDiePlaying = pMI->IsMotionPlaying();
		}
		if (bDiePlaying)
		{
			m_GraphicThingInstance.SetFreezeModelClock(false);
			m_GraphicThingInstance.MotionProcess(FALSE);
			Transform();
			Deform();
			return true;
		}
		return false;
	}

	// Advance DIE anim while playing; after it ends only fade alpha (FPS).
	bool bDiePlaying = false;
	CGrannyLODController* pLod = m_GraphicThingInstance.GetLODControllerPointer(0);
	if (pLod && pLod->isModelInstance())
	{
		CGrannyModelInstance* pMI = pLod->GetModelInstance();
		if (pMI)
			bDiePlaying = pMI->IsMotionPlaying();
	}
	if (bDiePlaying)
	{
		Update();
		Transform();
	}

	IAbstractApplication& rApp=IAbstractApplication::GetSingleton();

	float fAlpha = __GetAlphaValue() - (rApp.GetGlobalElapsedTime() * 1.5f);
	__SetAlphaValue(fAlpha);

	if (fAlpha < 0.0f)
		return false;

	return true;
}

void CInstanceBase::DeleteBlendOut()
{
	m_dwDeleteBlendOutStartMs = ELTimer_GetMSec();
	if (!m_dwDeleteBlendOutStartMs)
		m_dwDeleteBlendOutStartMs = 1;
	__SetBlendRenderingMode();
	__SetAlphaValue(1.0f);
	DetachTextTail();

	IAbstractPlayer& rkPlayer=IAbstractPlayer::GetSingleton();
	rkPlayer.NotifyDeletingCharacterInstance(GetVirtualID());
}

void CInstanceBase::ClearPVPKeySystem()
{
	g_kSet_dwPVPReadyKey.clear();
	g_kSet_dwPVPKey.clear();
	g_kSet_dwGVGKey.clear();
	g_kSet_dwDUELKey.clear();
}

void CInstanceBase::InsertPVPKey(DWORD dwVIDSrc, DWORD dwVIDDst)
{
	DWORD dwPVPKey=__GetPVPKey(dwVIDSrc, dwVIDDst);

	g_kSet_dwPVPKey.insert(dwPVPKey);
}

void CInstanceBase::InsertPVPReadyKey(DWORD dwVIDSrc, DWORD dwVIDDst)
{
	DWORD dwPVPReadyKey=__GetPVPKey(dwVIDSrc, dwVIDDst);

	g_kSet_dwPVPKey.insert(dwPVPReadyKey);
}

void CInstanceBase::RemovePVPKey(DWORD dwVIDSrc, DWORD dwVIDDst)
{
	DWORD dwPVPKey=__GetPVPKey(dwVIDSrc, dwVIDDst);

	g_kSet_dwPVPKey.erase(dwPVPKey);
}

void CInstanceBase::InsertGVGKey(DWORD dwSrcGuildVID, DWORD dwDstGuildVID)
{
	DWORD dwGVGKey = __GetPVPKey(dwSrcGuildVID, dwDstGuildVID);
	g_kSet_dwGVGKey.insert(dwGVGKey);
}

void CInstanceBase::RemoveGVGKey(DWORD dwSrcGuildVID, DWORD dwDstGuildVID)
{
	DWORD dwGVGKey = __GetPVPKey(dwSrcGuildVID, dwDstGuildVID);
	g_kSet_dwGVGKey.erase(dwGVGKey);
}

void CInstanceBase::InsertDUELKey(DWORD dwVIDSrc, DWORD dwVIDDst)
{
	DWORD dwPVPKey=__GetPVPKey(dwVIDSrc, dwVIDDst);

	g_kSet_dwDUELKey.insert(dwPVPKey);
}

DWORD CInstanceBase::__GetPVPKey(DWORD dwVIDSrc, DWORD dwVIDDst)
{
	if (dwVIDSrc>dwVIDDst)
		std::swap(dwVIDSrc, dwVIDDst);

	DWORD awSrc[2];
	awSrc[0]=dwVIDSrc;
	awSrc[1]=dwVIDDst;

    const BYTE * s = (const BYTE *) awSrc;
    const BYTE * end = s + sizeof(awSrc);
    unsigned long h = 0;

    while (s < end)
    {
        h *= 16777619;
        h ^= (BYTE) *(BYTE *) (s++);
    }

    return h;
}

bool CInstanceBase::__FindPVPKey(DWORD dwVIDSrc, DWORD dwVIDDst)
{
	DWORD dwPVPKey=__GetPVPKey(dwVIDSrc, dwVIDDst);

	if (g_kSet_dwPVPKey.end()==g_kSet_dwPVPKey.find(dwPVPKey))
		return false;

	return true;
}

bool CInstanceBase::__FindPVPReadyKey(DWORD dwVIDSrc, DWORD dwVIDDst)
{
	DWORD dwPVPKey=__GetPVPKey(dwVIDSrc, dwVIDDst);

	if (g_kSet_dwPVPReadyKey.end()==g_kSet_dwPVPReadyKey.find(dwPVPKey))
		return false;

	return true;
}
//������� ��� ������� Ȯ���Ҷ�.
bool CInstanceBase::__FindGVGKey(DWORD dwSrcGuildID, DWORD dwDstGuildID)
{
	DWORD dwGVGKey=__GetPVPKey(dwSrcGuildID, dwDstGuildID);

	if (g_kSet_dwGVGKey.end()==g_kSet_dwGVGKey.find(dwGVGKey))
		return false;

	return true;
}
//��� ��忡���� ��� ��븸 ������ �� �ִ�.
bool CInstanceBase::__FindDUELKey(DWORD dwVIDSrc, DWORD dwVIDDst)
{
	DWORD dwDUELKey=__GetPVPKey(dwVIDSrc, dwVIDDst);

	if (g_kSet_dwDUELKey.end()==g_kSet_dwDUELKey.find(dwDUELKey))
		return false;

	return true;
}

bool CInstanceBase::IsPVPInstance(CInstanceBase& rkInstSel)
{
	DWORD dwVIDSrc=GetVirtualID();
	DWORD dwVIDDst=rkInstSel.GetVirtualID();

	DWORD dwGuildIDSrc=GetGuildID();
	DWORD dwGuildIDDst=rkInstSel.GetGuildID();

	if (GetDuelMode())	//��� ����϶��� ~_~
		return true;

	return __FindPVPKey(dwVIDSrc, dwVIDDst) || __FindGVGKey(dwGuildIDSrc, dwGuildIDDst);
											//__FindDUELKey(dwVIDSrc, dwVIDDst);
}

const Color& CInstanceBase::GetNameColor()
{
	return GetIndexedNameColor(GetNameColorIndex());
}

UINT CInstanceBase::GetNameColorIndex()
{
	if (IsPC())
	{
#if defined(WJ_COMBAT_ZONE) && !defined(WJ_COMBAT_ZONE_HIDE_INFO_USER)
		if (IsCombatZoneMap())
			return NAMECOLOR_PVP;
#endif
		if (m_isKiller)
		{
			return NAMECOLOR_PK;
		}

#ifdef TOURNAMENT_PVP_SYSTEM		
		if (GetPKMode() == PK_MODE_TEAM_A) {
			return NAMECOLOR_TOURNAMENT_TEAM_A;
		}
		
		if (GetPKMode() == PK_MODE_TEAM_B) {
			return NAMECOLOR_TOURNAMENT_TEAM_B;
		}
#endif


		if (__IsExistMainInstance() && !__IsMainInstance())
		{
			CInstanceBase* pkInstMain=__GetMainInstancePtr();
			if (!pkInstMain)
			{
				TraceError("CInstanceBase::GetNameColorIndex - MainInstance is NULL");
				return NAMECOLOR_PC;
			}
			DWORD dwVIDMain=pkInstMain->GetVirtualID();
			DWORD dwVIDSelf=GetVirtualID();

			if (pkInstMain->GetDuelMode())
			{
				switch(pkInstMain->GetDuelMode())
				{
				case DUEL_CANNOTATTACK:
					return NAMECOLOR_PC + GetEmpireID();
				case DUEL_START:
					if(__FindDUELKey(dwVIDMain, dwVIDSelf))
						return NAMECOLOR_PVP;
					else
						return NAMECOLOR_PC + GetEmpireID();
				}
			}

#ifdef __ARENA_LEAGUE__
			// Arena League: party members should show party color regardless of empire
			{
				IAbstractPlayer& rPlayerCheck = IAbstractPlayer::GetSingleton();
				if (rPlayerCheck.IsPartyMemberByVID(GetVirtualID()))
					return NAMECOLOR_PARTY;
			}
#endif
			if (pkInstMain->IsSameEmpire(*this))
			{
				if (__FindPVPKey(dwVIDMain, dwVIDSelf))
				{
					return NAMECOLOR_PVP;
				}

				DWORD dwGuildIDMain=pkInstMain->GetGuildID();
				DWORD dwGuildIDSelf=GetGuildID();
				if (__FindGVGKey(dwGuildIDMain, dwGuildIDSelf))
				{
					return NAMECOLOR_PVP;
				}
				/*
				if (__FindDUELKey(dwVIDMain, dwVIDSelf))
				{
					return NAMECOLOR_PVP;
				}
				*/
			}
			else
			{
#ifdef TOURNAMENT_PVP_SYSTEM
				if (!IsTournamentMap())
					return NAMECOLOR_PVP;					
#else
				return NAMECOLOR_PVP;
#endif
			}
		}

		IAbstractPlayer& rPlayer=IAbstractPlayer::GetSingleton();
		if (rPlayer.IsPartyMemberByVID(GetVirtualID()))
			return NAMECOLOR_PARTY;

		return NAMECOLOR_PC + GetEmpireID();

	}
#ifdef ENABLE_NEW_PET_SYSTEM
	else if (IsPet())
	{
		return NAMECOLOR_NPC;
	}
#endif
	else if (IsNPC())
	{
		return NAMECOLOR_NPC;
	}
	else if (IsEnemy())
	{
#ifdef NAMECOLOR_BOSS_CLIENT
        if (IsBoss())
            return NAMECOLOR_BOSS;
#endif
		return NAMECOLOR_MOB;
	}
	else if (IsPoly())
	{
		return NAMECOLOR_MOB;
	}


	return Color(0xffffffff);
}

const Color& CInstanceBase::GetTitleColor()
{
	UINT uGrade = GetAlignmentGrade();
	if ( uGrade >= TITLE_NUM)
	{
		static Color s_kD3DXClrTitleDefault(0xffffffff);
		return s_kD3DXClrTitleDefault;
	}

	return g_akD3DXClrTitle[uGrade];
}

void CInstanceBase::AttachTextTail()
{
	if (m_isTextTail)
		return;

	DWORD dwVID=GetVirtualID();
	
	// Default values like Valiant - simple and clean
	float fTextTailHeight = IsMountingHorse() ? 110.0f : 10.0f;
	
	// Metin stones need negative offset because GetHeight() returns scaled value
	if (IsStone())
	{
		fTextTailHeight = -110.0f;
	}
	
#ifdef RACE_HEIGHT
	// Check if this is a mount with custom height from mount_height.txt
	if (IsMount())
	{
		float fUnmounted, fMounted;
		if (CRaceManager::Instance().GetMountHeight(GetRace(), fUnmounted, fMounted))
		{
			fTextTailHeight = fUnmounted;
		}
	}
	else if (IsPC() && IsMountingHorse())
	{
		// Player is riding - check if mount has custom mounted height
		DWORD dwMountVnum = GetMountVnum();
		float fUnmounted, fMounted;
		if (CRaceManager::Instance().GetMountHeight(dwMountVnum, fUnmounted, fMounted))
		{
			fTextTailHeight = fMounted;
		}
	}
#endif

	static Color s_kD3DXClrTextTail=Color(1.0f, 1.0f, 1.0f, 1.0f);

	// Guild ID on buildings is only for Guild Insignia texture (14200) — never show guild name/mark texttail
	DWORD dwGuildIDForTextTail = m_dwGuildID;
	if (IsBuilding() || IsDoor() || IsObject())
		dwGuildIDForTextTail = 0;

	// Stones, mobs, bosses - all use the same simple system like Valiant
	// GetHeight() in RegisterCharacterTextTail automatically scales with the model
#ifdef ENABLE_DEBUG_OVERLAY
	if (CMetinTraceDebug::Instance().IsEnabled() && IsStone())
		CMetinTraceDebug::Instance().OnTextTailAttach(dwVID, fTextTailHeight, "InstanceBase::AttachTextTail");
#endif
	if (!CPythonTextTail::Instance().RegisterCharacterTextTail(dwGuildIDForTextTail,
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
		(dwGuildIDForTextTail != 0) ? m_dwNewIsGuildName : 0,
#endif
		dwVID, s_kD3DXClrTextTail, fTextTailHeight))
	{
		// Register may fail (VID not in map yet / combat-zone hide). Do not
		// leave m_isTextTail stuck true or Detach will spam Find VID Error.
		return;
	}

	m_isTextTail=true;

	// CHARACTER_LEVEL
#ifdef ENABLE_YOHARA_SYSTEM
	if (m_dwConquerorLevel)
	{
		UpdateTextTailConquerorLevel(m_dwConquerorLevel);
	}
	else if (m_dwLevel)
	{
		UpdateTextTailLevel(m_dwLevel);
	}
#else
	if (m_dwLevel)
	{
		UpdateTextTailLevel(m_dwLevel);
	}	
#endif
#ifdef ENABLE_GAME_STATISTICS
	if (m_bTitleIndex > 0)
		SetTitleIndex(m_bTitleIndex);
#endif
}

void CInstanceBase::DetachTextTail()
{
	if (!m_isTextTail)
		return;

	m_isTextTail=false;
#ifdef ENABLE_GAME_STATISTICS
	DetachTitleEffect();
	CPythonTextTail::Instance().DetachRankingNamePlate(GetVirtualID());
#endif
#ifdef ENABLE_DEBUG_OVERLAY
	if (CMetinTraceDebug::Instance().IsEnabled() && IsStone())
		CMetinTraceDebug::Instance().OnTextTailDetach(GetVirtualID());
#endif
	CPythonTextTail::Instance().DeleteCharacterTextTail(GetVirtualID());
}

void CInstanceBase::UpdateTextTailLevel(DWORD level)
{
#if defined(__BL_BATTLE_ROYALE__)
	if (CPythonBackground::Instance().IsBattleRoyaleMap() && PythonBattleRoyaleManager::Instance().IsPCTextTailHided() && IsPC())
		return;
#endif
	//static Color s_kLevelColor = Color(119.0f/255.0f, 246.0f/255.0f, 168.0f/255.0f, 1.0f);
	static Color s_kLevelColor = Color(152.0f/255.0f, 255.0f/255.0f, 51.0f/255.0f, 1.0f);

	char szText[256];
#ifdef NEW_PET_SYSTEM
	static Color s_kPetLevelColor = D3DCOLOR_XRGB(255, 255,   0);
	if(IsNewPet())
	{
		sprintf(szText, "Lv %d  ", level);
		CPythonTextTail::Instance().AttachLevel(GetVirtualID(), szText, s_kPetLevelColor);
	}
	else{
		sprintf(szText, "Lv %d  ", level);
		CPythonTextTail::Instance().AttachLevel(GetVirtualID(), szText, s_kLevelColor);		
	}
#else
	m_dwLevel = level;
	sprintf(szText, "Lv %d  ", level);
	CPythonTextTail::Instance().AttachLevel(GetVirtualID(), szText, s_kLevelColor);
#endif
}

#ifdef ENABLE_YOHARA_SYSTEM
void CInstanceBase::UpdateTextTailConquerorLevel(DWORD level)
{
	//static Color s_kLevelColor = Color(0.0f, 191.0f, 255.0f, 255.0f);
	if (level < 1)
		return;
	char szText[256];
	sprintf(szText, "Lv %d  ", level);
	CPythonTextTail::Instance().AttachConquerorLevel(GetVirtualID(), szText);
}
#endif

void CInstanceBase::RefreshTextTail()
{

	CPythonTextTail::Instance().SetCharacterTextTailColor(GetVirtualID(), GetNameColor());

#ifdef __GUILD_NAMECOLOR_SYSTEM__
	if (GetGuildID() != 0)
		CPythonTextTail::Instance().SetGuildNameColor(GetVirtualID());
#endif

#ifdef __ARENA_LEAGUE__
	// Restore arena league division emblem for main player
	CInstanceBase * pMainInstance = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (pMainInstance && pMainInstance->GetVirtualID() == GetVirtualID())
	{
		CPythonTextTail::Instance().UpdateArenaLeagueDivision(GetVirtualID());
	}
#endif

#ifdef __ACHIEVEMENT__
	if (GetAchievementTitle() != 0)
	{
		const char* c_szTitleName = NULL;
		Color kTitleColor(1.0f, 1.0f, 1.0f, 1.0f);
		Color kOutlineColor(0.0f, 0.0f, 0.0f, 1.0f);
		const Color* pOutlineColor = NULL;

		if (GetAchievementCustomTitleStatus() != 0 && GetAchievementCustomTitleName()[0] != '\0')
		{
			c_szTitleName = GetAchievementCustomTitleName();
			kTitleColor = Color(
				m_bAchievementCustomTitleText[0] / 255.0f,
				m_bAchievementCustomTitleText[1] / 255.0f,
				m_bAchievementCustomTitleText[2] / 255.0f,
				1.0f
			);
			kOutlineColor = Color(
				m_bAchievementCustomTitleOutline[0] / 255.0f,
				m_bAchievementCustomTitleOutline[1] / 255.0f,
				m_bAchievementCustomTitleOutline[2] / 255.0f,
				m_bAchievementCustomTitleOutline[3] / 255.0f
			);
			pOutlineColor = &kOutlineColor;
		}
		else
		{
			const auto itor = g_AchievementTitleNameMap.find(GetAchievementTitle());
			if (g_AchievementTitleNameMap.end() == itor)
			{
				CPythonTextTail::Instance().DetachAchievementTitle(GetVirtualID());
			}
			else
			{
				c_szTitleName = itor->second.first.c_str();
				const DWORD dwHexValue = itor->second.second;
				kTitleColor = Color(
					((dwHexValue >> 16) & 0xFF) / 255.0f,
					((dwHexValue >> 8) & 0xFF) / 255.0f,
					(dwHexValue & 0xFF) / 255.0f,
					1.0f
				);
			}
		}

		if (c_szTitleName)
			CPythonTextTail::Instance().AttachAchievementTitle(GetVirtualID(), c_szTitleName, kTitleColor, pOutlineColor);
		else
			CPythonTextTail::Instance().DetachAchievementTitle(GetVirtualID());
	}
	else
	{
		CPythonTextTail::Instance().DetachAchievementTitle(GetVirtualID());
	}
#endif

	int iAlignmentGrade = GetAlignmentGrade();
#ifdef ENABLE_ALIGNMENT_SYSTEM
	// Neutru (TITLE_NONE=4) must hide the title — same as classic.
	// Also never show alignment titles on non-PC (NPC/mob/stone/etc).
	if (!IsPC() || TITLE_NONE == iAlignmentGrade)
#else
	if (TITLE_NONE == iAlignmentGrade)
#endif
	{
		CPythonTextTail::Instance().DetachTitle(GetVirtualID());
	}
	else
	{
		std::map<int, std::string>::iterator itor = g_TitleNameMap.find(iAlignmentGrade);
		if (g_TitleNameMap.end() != itor)
		{
			const std::string& c_rstrTitleName = itor->second;
#ifdef ENABLE_ALIGNMENT_SYSTEM
			// Only Legenda (grade 12): forced outline like Origins (|Off990000).
			const DWORD dwOutlineColor = (12 == iAlignmentGrade) ? 0xFF990000 : 0;
			CPythonTextTail::Instance().AttachTitle(GetVirtualID(), c_rstrTitleName.c_str(), GetTitleColor(), dwOutlineColor);
#else
			CPythonTextTail::Instance().AttachTitle(GetVirtualID(), c_rstrTitleName.c_str(), GetTitleColor());
#endif
		}
	}

#ifdef ENABLE_AFK_SYSTEM
	if (m_isAfk)
		CPythonTextTail::Instance().AttachAfk(GetVirtualID());
	else
		CPythonTextTail::Instance().DetachAfk(GetVirtualID());
#endif
}

void CInstanceBase::RefreshTextTailTitle()
{
	RefreshTextTail();
}

// 2004.07.25.myevan.����Ʈ �� �ٴ� ���� �ذ�
/////////////////////////////////////////////////
void CInstanceBase::__ClearAffectFlagContainer()
{
	m_kAffectFlagContainer.Clear();
}

void CInstanceBase::__ClearAffects()
{
	#ifdef ENABLE_MELEY_LAIR_DUNGEON
	if ((IsStone()) && (GetVirtualNumber() != MELEY_LAIR_DUNGEON_STATUE))
	#else
	if (IsStone())
	#endif
	{
		__StoneSmoke_Destroy();
		// Drop STONE_SMOKE* flags so a late affect refresh cannot recreate smoke
		// while the shattered stone waits for GC Destroy.
		__ClearAffectFlagContainer();
	}
	else
	{
		for (int iAffect=0; iAffect<AFFECT_NUM; ++iAffect)
		{
			__DetachEffect(m_adwCRCAffectEffect[iAffect]);
			m_adwCRCAffectEffect[iAffect]=0;
		}

		__ClearAffectFlagContainer();
	}

	m_GraphicThingInstance.__OnClearAffects();
}

/////////////////////////////////////////////////

void CInstanceBase::__SetNormalAffectFlagContainer(const CAffectFlagContainer& c_rkAffectFlagContainer)
{
	for (int i = 0; i < AFFECT_NUM; ++i)
	{
		bool isOldSet = m_kAffectFlagContainer.IsSet(i);
		bool isNewSet = c_rkAffectFlagContainer.IsSet(i);

		if (isOldSet != isNewSet)
		{
			__SetAffect(i, isNewSet);

			if (isNewSet)
				m_GraphicThingInstance.__OnSetAffect(i);
			else
				m_GraphicThingInstance.__OnResetAffect(i);
		}
	}

	m_kAffectFlagContainer.CopyInstance(c_rkAffectFlagContainer);
}

void CInstanceBase::__SetStoneSmokeFlagContainer(const CAffectFlagContainer& c_rkAffectFlagContainer)
{
	m_kAffectFlagContainer.CopyInstance(c_rkAffectFlagContainer);

	DWORD eSmoke;
	if (m_kAffectFlagContainer.IsSet(STONE_SMOKE8))
		eSmoke=3;
	else if (m_kAffectFlagContainer.IsSet(STONE_SMOKE5)|m_kAffectFlagContainer.IsSet(STONE_SMOKE6)|m_kAffectFlagContainer.IsSet(STONE_SMOKE7))
		eSmoke=2;
	else if (m_kAffectFlagContainer.IsSet(STONE_SMOKE2)|m_kAffectFlagContainer.IsSet(STONE_SMOKE3)|m_kAffectFlagContainer.IsSet(STONE_SMOKE4))
		eSmoke=1;
	else
		eSmoke=0;

	__StoneSmoke_Destroy();
	__StoneSmoke_Create(eSmoke);
}

void CInstanceBase::SetAffectFlagContainer(const CAffectFlagContainer& c_rkAffectFlagContainer)
{
	if (IsBuilding())
	{
		return;
	}
	#ifdef ENABLE_MELEY_LAIR_DUNGEON
	else if ((IsStone()) && (GetVirtualNumber() != MELEY_LAIR_DUNGEON_STATUE))
	#else
	else if (IsStone())
	#endif
	{
		// Dead stones: never re-attach loop smoke after Die cleared it.
		if (IsDead())
		{
			__StoneSmoke_Destroy();
			return;
		}
		__SetStoneSmokeFlagContainer(c_rkAffectFlagContainer);
	}
	else
	{
		__SetNormalAffectFlagContainer(c_rkAffectFlagContainer);
#ifdef __ENABLE_STEALTH_FIX__
		if (!__MainCanSeeHiddenThing() &&
			(c_rkAffectFlagContainer.IsSet(AFFECT_INVISIBILITY)
				|| c_rkAffectFlagContainer.IsSet(AFFECT_REVIVE_INVISIBILITY)
				|| c_rkAffectFlagContainer.IsSet(AFFECT_EUNHYEONG))
			)
			m_GraphicThingInstance.HideAllAttachingEffect();
#endif
	}
}


void CInstanceBase::SCRIPT_SetAffect(UINT eAffect, bool isVisible)
{
	__SetAffect(eAffect, isVisible);
}

void CInstanceBase::__SetReviveInvisibilityAffect(bool isVisible)
{
	if (isVisible)
	{
		// NOTE : Dress �� �԰� ������ Alpha �� ���� �ʴ´�.
		if (IsWearingDress())
			return;

		m_GraphicThingInstance.BlendAlphaValue(0.5f, 1.0f);
	}
	else
	{
		m_GraphicThingInstance.BlendAlphaValue(1.0f, 1.0f);
	}
}

void CInstanceBase::__Assassin_SetEunhyeongAffect(bool isVisible)
{
	if (isVisible)
	{
		// NOTE : Dress �� �԰� ������ Alpha �� ���� �ʴ´�.
		if (IsWearingDress())
			return;

		if (__IsMainInstance() || __MainCanSeeHiddenThing())
		{
			m_GraphicThingInstance.BlendAlphaValue(0.5f, 1.0f);
		}
		else
		{
			// 2004.10.16.myevan.������ ���� ����
			m_GraphicThingInstance.BlendAlphaValue(0.0f, 1.0f);
			m_GraphicThingInstance.HideAllAttachingEffect();
		}
	}
	else
	{
#ifdef ENABLE_CANSEEHIDDENTHING_FOR_GM
		if (IsAffect(AFFECT_INVISIBILITY) && __MainCanSeeHiddenThing())
			return;
#endif
		m_GraphicThingInstance.BlendAlphaValue(1.0f, 1.0f);
		m_GraphicThingInstance.ShowAllAttachingEffect();
	}
}

void CInstanceBase::__Shaman_SetParalysis(bool isParalysis)
{
	m_GraphicThingInstance.SetParalysis(isParalysis);
}



void CInstanceBase::__Warrior_SetGeomgyeongAffect(bool isVisible)
{
	if (isVisible)
	{
		if (IsWearingDress())
			return;

		if (m_kWarrior.m_dwGeomgyeongEffect)
			__DetachEffect(m_kWarrior.m_dwGeomgyeongEffect);

		m_GraphicThingInstance.SetReachScale(1.5f);
		if (m_GraphicThingInstance.IsTwoHandMode())
			m_kWarrior.m_dwGeomgyeongEffect=__AttachEffect(EFFECT_WEAPON+WEAPON_TWOHAND);
		else
			m_kWarrior.m_dwGeomgyeongEffect=__AttachEffect(EFFECT_WEAPON+WEAPON_ONEHAND);
	}
	else
	{
		m_GraphicThingInstance.SetReachScale(1.0f);

		__DetachEffect(m_kWarrior.m_dwGeomgyeongEffect);
		m_kWarrior.m_dwGeomgyeongEffect=0;
	}
}

void CInstanceBase::__SetAffect(UINT eAffect, bool isVisible)
{
#ifdef ENABLE_MELEY_LAIR_DUNGEON
	if (IsPC() && eAffect >= AFFECT_STATUE1 && eAffect <= AFFECT_STATUE4)
		return;
#endif

	switch (eAffect)
	{
		case AFFECT_YMIR:
#ifdef ENABLE_CANSEEHIDDENTHING_FOR_GM
			if (IsAffect(AFFECT_INVISIBILITY) && !__MainCanSeeHiddenThing())
				return;
#else
			if (IsAffect(AFFECT_INVISIBILITY))
				return;
#endif
			break;
/*
		case AFFECT_GWIGEOM: // ���� �Ӽ� �������� �ٲ� ����
			if (isVisible)
			{
				m_GraphicThingInstance.SetBattleHitEffect(ms_adwCRCAffectEffect[EFFECT_ELECTRIC_HIT]);
				m_GraphicThingInstance.SetBattleAttachEffect(ms_adwCRCAffectEffect[EFFECT_ELECTRIC_ATTACH]);
			}
			else
			{
				m_GraphicThingInstance.SetBattleHitEffect(ms_adwCRCAffectEffect[EFFECT_HIT]);
				m_GraphicThingInstance.SetBattleAttachEffect(0);
			}
			return;
			break;
		case AFFECT_HWAYEOM: // ȭ�� �Ӽ� �������� �ٲ� ����
			if (isVisible)
			{
				m_GraphicThingInstance.SetBattleHitEffect(ms_adwCRCAffectEffect[EFFECT_FLAME_HIT]);
				m_GraphicThingInstance.SetBattleAttachEffect(ms_adwCRCAffectEffect[EFFECT_FLAME_ATTACH]);
			}
			else
			{
				m_GraphicThingInstance.SetBattleHitEffect(ms_adwCRCAffectEffect[EFFECT_HIT]);
				m_GraphicThingInstance.SetBattleAttachEffect(0);
			}
			// ȭ������ ������ ���� �Ͻ������� Visible �մϴ�.
			return;
			break;
*/
		case AFFECT_CHEONGEUN:
			m_GraphicThingInstance.SetResistFallen(isVisible);
			break;
		case AFFECT_GEOMGYEONG:
			__Warrior_SetGeomgyeongAffect(isVisible);
			return;
			break;
		case AFFECT_REVIVE_INVISIBILITY:
			__Assassin_SetEunhyeongAffect(isVisible);
			break;
		case AFFECT_EUNHYEONG:
			__Assassin_SetEunhyeongAffect(isVisible);
			break;
		case AFFECT_GYEONGGONG:
		case AFFECT_KWAESOK:
#ifdef ENABLE_PERFECT_BUFF
		case AFFECT_KWAESOK_PERFECT:
#endif	
			// �����, ����� �۶��� Attaching ��ŵ�ϴ�. - [levites]
			if (isVisible)
				if (!IsWalking())
					return;
			break;
		case AFFECT_INVISIBILITY:
#ifdef ENABLE_CANSEEHIDDENTHING_FOR_GM
			if (__MainCanSeeHiddenThing())
			{
				if (isVisible)
					m_GraphicThingInstance.BlendAlphaValue(0.5f, 1.0f);
				else
					m_GraphicThingInstance.BlendAlphaValue(1.0f, 1.0f);
				break;
			}
#endif
			// 2004.07.17.levites.isShow�� ViewFrustumCheck�� ����
			if (isVisible)
			{
#ifdef __ENABLE_STEALTH_FIX__
				m_GraphicThingInstance.HideAllAttachingEffect();
#else
				m_GraphicThingInstance.ClearAttachingEffect();
#endif
				__EffectContainer_Destroy();
				DetachTextTail();
			}
			else
			{
				m_GraphicThingInstance.BlendAlphaValue(1.0f, 1.0f);
#ifdef __ENABLE_STEALTH_FIX__
				m_GraphicThingInstance.ShowAllAttachingEffect();
#endif
				AttachTextTail();
				RefreshTextTail();
			}
			return;
			break;
//		case AFFECT_FAINT:
//			m_GraphicThingInstance.SetFaint(isVisible);
//			break;
//		case AFFECT_SLEEP:
//			m_GraphicThingInstance.SetSleep(isVisible);
//			break;
		case AFFECT_STUN:
			m_GraphicThingInstance.SetSleep(isVisible);
			break;
	}

	if (eAffect>=AFFECT_NUM)
	{
		TraceError("CInstanceBase[VID:%d]::SetAffect(eAffect:%d<AFFECT_NUM:%d, isVisible=%d)", GetVirtualID(), eAffect, isVisible);
		return;
	}

	if (isVisible)
	{
		if (!m_adwCRCAffectEffect[eAffect])
		{
			m_adwCRCAffectEffect[eAffect]=__AttachEffect(EFFECT_AFFECT+eAffect);
		}
	}
	else
	{
		if (m_adwCRCAffectEffect[eAffect])
		{
			__DetachEffect(m_adwCRCAffectEffect[eAffect]);
			m_adwCRCAffectEffect[eAffect]=0;
		}
	}
}

int CInstanceBase::HasAffect(DWORD dwIndex)
{
	if (dwIndex >= AFFECT_NUM)
		return 0;

	return m_adwCRCAffectEffect[dwIndex];
}

bool CInstanceBase::IsPossibleEmoticon()
{
	CEffectManager& rkEftMgr=CEffectManager::Instance();
	for(DWORD eEmoticon = 0; eEmoticon < EMOTICON_NUM; eEmoticon++)
	{
		DWORD effectID = ms_adwCRCAffectEffect[EFFECT_EMOTICON+eEmoticon];
		if( effectID &&	rkEftMgr.IsAliveEffect(effectID) )
			return false;
	}

	if(ELTimer_GetMSec() - m_dwEmoticonTime < 1000)
	{
		//TraceError("ELTimer_GetMSec() - m_dwEmoticonTime");
		return false;
	}

	return true;
}

void CInstanceBase::SetFishEmoticon()
{
	SetEmoticon(EMOTICON_FISH);
}

void CInstanceBase::SetEmoticon(UINT eEmoticon)
{
	if (eEmoticon>=EMOTICON_NUM)
	{
		TraceError("CInstanceBase[VID:%d]::SetEmoticon(eEmoticon:%d<EMOTICON_NUM:%d, isVisible=%d)",
			GetVirtualID(), eEmoticon);
		return;
	}

	if (IsPossibleEmoticon())
	{
		Vector3 v3Pos = m_GraphicThingInstance.GetPosition();
		
#ifdef RACE_HEIGHT
		v3Pos.z += float(GetBaseHeight() + m_GraphicThingInstance.GetHeight());
#else
		v3Pos.z += float(m_GraphicThingInstance.GetHeight());
#endif
		//CEffectManager& rkEftMgr=CEffectManager::Instance();
		CCamera * pCamera = CCameraManager::Instance().GetCurrentCamera();

		Vector3 v3Dir = (pCamera->GetEye()-v3Pos)*9/10;
		v3Pos = pCamera->GetEye()-v3Dir;

		v3Pos = Vector3(0,0,0);
#ifdef RACE_HEIGHT
		v3Pos.z += float(GetBaseHeight() + m_GraphicThingInstance.GetHeight());
#else
		v3Pos.z += float(m_GraphicThingInstance.GetHeight());
#endif

		//rkEftMgr.CreateEffect(ms_adwCRCAffectEffect[EFFECT_EMOTICON+eEmoticon],v3Pos,Vector3(0,0,0));
		m_GraphicThingInstance.AttachEffectByID(0, NULL, ms_adwCRCAffectEffect[EFFECT_EMOTICON+eEmoticon],&v3Pos);
		m_dwEmoticonTime = ELTimer_GetMSec();
	}
}


void CInstanceBase::__TrackDustEffect(DWORD dwEID)
{
	if (!dwEID)
		return;
	if (m_adwDustEffectIDs[m_bDustEffectCursor])
		__DetachEffect(m_adwDustEffectIDs[m_bDustEffectCursor]);
	m_adwDustEffectIDs[m_bDustEffectCursor] = dwEID;
	m_bDustEffectCursor = (BYTE)((m_bDustEffectCursor + 1) % 8);
}

void CInstanceBase::__ClearDustEffects()
{
	for (int i = 0; i < 8; ++i)
	{
		if (m_adwDustEffectIDs[i])
		{
			__DetachEffect(m_adwDustEffectIDs[i]);
			m_adwDustEffectIDs[i] = 0;
		}
	}
	m_bDustEffectCursor = 0;
}
void CInstanceBase::SetDustGap(float fDustGap)
{
	ms_fDustGap=fDustGap;
}

void CInstanceBase::SetHorseDustGap(float fDustGap)
{
	ms_fHorseDustGap=fDustGap;
}

void CInstanceBase::__DetachEffect(DWORD dwEID)
{
	m_GraphicThingInstance.DettachEffect(dwEID);
}

DWORD CInstanceBase::__AttachEffect(UINT eEftType, float fScale, DWORD* dwOverrideColor)
{
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	switch (eEftType)
	{
	case EFFECT_AFFECT + AFFECT_GONGPO:
		RegisterEffect(eEftType, "", "d:/ymir work/pc/sura/effect/fear_loop.mse", false, GetNameString());
		break;
	case EFFECT_AFFECT + AFFECT_JUMAGAP:
		RegisterEffect(eEftType, "", "d:/ymir work/pc/sura/effect/jumagap_loop.mse", false, GetNameString());
		break;
	case EFFECT_AFFECT + AFFECT_HOSIN:
		RegisterEffect(eEftType, "", "d:/ymir work/pc/shaman/effect/3hosin_loop.mse", false, GetNameString());
		break;
	case EFFECT_AFFECT + AFFECT_BOHO:
		RegisterEffect(eEftType, "", "d:/ymir work/pc/shaman/effect/boho_loop.mse", false, GetNameString());
		break;
	case EFFECT_AFFECT + AFFECT_KWAESOK:
		RegisterEffect(eEftType, "", "d:/ymir work/pc/shaman/effect/10kwaesok_loop.mse", false, GetNameString());
		break;
	case EFFECT_AFFECT + AFFECT_HEUKSIN:
		RegisterEffect(eEftType, "", "d:/ymir work/pc/sura/effect/heuksin_loop.mse", false, GetNameString());
		break;
	case EFFECT_AFFECT + AFFECT_MUYEONG:
		RegisterEffect(eEftType, "", "d:/ymir work/pc/sura/effect/muyeong_loop.mse", false, GetNameString());
		break;
	case EFFECT_AFFECT + AFFECT_FIRE:
		RegisterEffect(eEftType, "Bip01", "d:/ymir work/effect/hit/blow_flame/flame_loop.mse", false, GetNameString());
		break;
	case EFFECT_AFFECT + AFFECT_GICHEON:
		RegisterEffect(eEftType, "Bip01 R Hand", "d:/ymir work/pc/shaman/effect/6gicheon_hand.mse", false, GetNameString());
		break;
	case EFFECT_AFFECT + AFFECT_JEUNGRYEOK:
		RegisterEffect(eEftType, "Bip01 L Hand", "d:/ymir work/pc/shaman/effect/jeungryeok_hand.mse", false, GetNameString());
		break;
	case EFFECT_AFFECT + AFFECT_PABEOP:
		RegisterEffect(eEftType, "Bip01 Head", "d:/ymir work/pc/sura/effect/pabeop_loop.mse", false, GetNameString());
		break;
	case EFFECT_AFFECT + AFFECT_CHEONGEUN:
	case EFFECT_AFFECT + AFFECT_FALLEN_CHEONGEUN:
		RegisterEffect(eEftType, "", "d:/ymir work/pc/warrior/effect/gyeokgongjang_loop.mse", false, GetNameString());
		break;
	case EFFECT_AFFECT + AFFECT_GWIGEOM:
		RegisterEffect(eEftType, "Bip01 R Finger2", "d:/ymir work/pc/sura/effect/gwigeom_loop.mse", false, GetNameString());
		break;
	case EFFECT_AFFECT + AFFECT_GYEONGGONG:
		RegisterEffect(eEftType, "", "d:/ymir work/pc/assassin/effect/gyeonggong_loop.mse", false, GetNameString());
		break;
	case EFFECT_AFFECT + AFFECT_AUTO_HUNT:
		RegisterEffect(eEftType, "Bip01", "d:/ymir work/effect/autohunt/autohunt.mse", false, GetNameString());
		break;
	case EFFECT_WEAPON + WEAPON_ONEHAND:
		RegisterEffect(eEftType, "equip_right_hand", "d:/ymir work/pc/warrior/effect/geom_sword_loop.mse", false, GetNameString());
		break;
	case EFFECT_WEAPON + WEAPON_TWOHAND:
		RegisterEffect(eEftType, "equip_right_hand", "d:/ymir work/pc/warrior/effect/geom_spear_loop.mse", false, GetNameString());
		break;
	case EFFECT_AFFECT + AFFECT_RED_POSSESSION:
		RegisterEffect(eEftType, "Bip01", "d:/ymir work/effect/hit/blow_flame/flame_loop_w.mse", false, GetNameString());
		break;
	case EFFECT_AFFECT + AFFECT_BLUE_POSSESSION:
		RegisterEffect(eEftType, "", "d:/ymir work/pc3/common/effect/gyeokgongjang_loop_w.mse", false, GetNameString());
		break;
	default:
		break;
	}
#endif

	// 2004.07.17.levites.isShow�� ViewFrustumCheck�� ����
#ifdef ENABLE_CANSEEHIDDENTHING_FOR_GM
	if (IsAffect(AFFECT_INVISIBILITY) && !__MainCanSeeHiddenThing())
		return 0;
#else

	if (IsAffect(AFFECT_INVISIBILITY))
		return 0;
#endif

	if (eEftType>=EFFECT_NUM)
		return 0;

	DWORD* dwSkillColor = NULL;
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	// Effect/shining tint uses op13 (max mask). Skill color keeps op12 (product).
	const bool bEffectColorMask = (dwOverrideColor != NULL);
	if (dwOverrideColor)
		dwSkillColor = dwOverrideColor;
#else
	const bool bEffectColorMask = false;
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	if (!dwSkillColor)
		dwSkillColor = m_GraphicThingInstance.GetSkillColorByEffectID(eEftType);
#endif


	if (ms_astAffectEffectAttachBone[eEftType].empty())
	{
#if defined(ENABLE_SKILL_COLOR_SYSTEM) || defined(ENABLE_EFFECT_COLOR_SYSTEM)
		return m_GraphicThingInstance.AttachEffectByID(0, NULL, ms_adwCRCAffectEffect[eEftType], NULL, 1.0f, NULL, dwSkillColor, bEffectColorMask);
#else
		return m_GraphicThingInstance.AttachEffectByID(0, NULL, ms_adwCRCAffectEffect[eEftType], (const Vector3*)NULL, fScale);
#endif

	}
	else
	{
		std::string & rstrBoneName = ms_astAffectEffectAttachBone[eEftType];
		const char * c_szBoneName;
		// ��տ� ���� �� ����Ѵ�.
		// �̷� ���� ���� ó���� �س��� ���� ĳ���� ���� Equip �� Bone Name �� �ٸ��� ����.
		if (0 == rstrBoneName.compare("PART_WEAPON"))
		{
			if (m_GraphicThingInstance.GetAttachingBoneName(CRaceData::PART_WEAPON, &c_szBoneName))
			{
#if defined(ENABLE_SKILL_COLOR_SYSTEM) || defined(ENABLE_EFFECT_COLOR_SYSTEM)
				return m_GraphicThingInstance.AttachEffectByID(0, c_szBoneName, ms_adwCRCAffectEffect[eEftType], NULL, 1.0f, NULL, dwSkillColor, bEffectColorMask);
#else
				return m_GraphicThingInstance.AttachEffectByID(0, c_szBoneName, ms_adwCRCAffectEffect[eEftType]);
#endif
			}
		}
		else if (0 == rstrBoneName.compare("PART_WEAPON_LEFT"))
		{
			if (m_GraphicThingInstance.GetAttachingBoneName(CRaceData::PART_WEAPON_LEFT, &c_szBoneName))
			{
#if defined(ENABLE_SKILL_COLOR_SYSTEM) || defined(ENABLE_EFFECT_COLOR_SYSTEM)
				return m_GraphicThingInstance.AttachEffectByID(0, c_szBoneName, ms_adwCRCAffectEffect[eEftType], NULL, 1.0f, NULL, dwSkillColor, bEffectColorMask);
#else
				return m_GraphicThingInstance.AttachEffectByID(0, c_szBoneName, ms_adwCRCAffectEffect[eEftType]);
#endif
			}
		}
		else
		{
#if defined(ENABLE_SKILL_COLOR_SYSTEM) || defined(ENABLE_EFFECT_COLOR_SYSTEM)
			return m_GraphicThingInstance.AttachEffectByID(0, rstrBoneName.c_str(), ms_adwCRCAffectEffect[eEftType], NULL, 1.0f, NULL, dwSkillColor, bEffectColorMask);
#else
			return m_GraphicThingInstance.AttachEffectByID(0, rstrBoneName.c_str(), ms_adwCRCAffectEffect[eEftType], (const Vector3*)NULL, fScale);
#endif
		}
	}

	return 0;
}

void CInstanceBase::__ComboProcess()
{
	/*
	DWORD dwcurComboIndex = m_GraphicThingInstance.GetComboIndex();

	if (0 != dwcurComboIndex)
	{
		if (m_dwLastComboIndex != m_GraphicThingInstance.GetComboIndex())
		{
			if (!m_GraphicThingInstance.IsHandMode() & IsAffect(AFFECT_HWAYEOM))
			{
				__AttachEffect(EFFECT_FLAME_ATTACK);
			}
		}
	}

	m_dwLastComboIndex = dwcurComboIndex;
	*/
}

#ifdef ENABLE_SKILL_COLOR_SYSTEM
bool CInstanceBase::RegisterEffect(UINT eEftType, const char* c_szEftAttachBone, const char* c_szEftName, bool isCache, const char* name)
#else
bool CInstanceBase::RegisterEffect(UINT eEftType, const char* c_szEftAttachBone, const char* c_szEftName, bool isCache)
#endif
{
	if (eEftType >= EFFECT_NUM)
		return false;

	ms_astAffectEffectAttachBone[eEftType] = c_szEftAttachBone;

	DWORD& rdwCRCEft = ms_adwCRCAffectEffect[eEftType];
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	if (!CEffectManager::Instance().RegisterEffect2(c_szEftName, &rdwCRCEft, isCache, name))
#else
	if (!CEffectManager::Instance().RegisterEffect2(c_szEftName, &rdwCRCEft, isCache))
#endif
	{
		TraceError("CInstanceBase::RegisterEffect(eEftType=%d, c_szEftAttachBone=%s, c_szEftName=%s, isCache=%d) - Error", eEftType, c_szEftAttachBone, c_szEftName, isCache);
		rdwCRCEft = 0;
		return false;
	}

	return true;
}

void CInstanceBase::RegisterTitleName(int iIndex, const char * c_szTitleName)
{
	g_TitleNameMap.insert(std::make_pair(iIndex, c_szTitleName));
}

#ifdef __ACHIEVEMENT__
void CInstanceBase::RegisterAchievementTitleName(WORD wIdx, const char* c_szTitleName, DWORD dwColor)
{
	g_AchievementTitleNameMap.emplace(wIdx, std::make_pair(c_szTitleName, dwColor));
}
#endif

Color __RGBToD3DXColoru(UINT r, UINT g, UINT b)
{
	DWORD dwColor=0xff;dwColor<<=8;
	dwColor|=r;dwColor<<=8;
	dwColor|=g;dwColor<<=8;
	dwColor|=b;

	return Color(dwColor);
}

bool CInstanceBase::RegisterNameColor(UINT uIndex, UINT r, UINT g, UINT b)
{
	if (uIndex>=NAMECOLOR_NUM)
		return false;

	g_akD3DXClrName[uIndex]=__RGBToD3DXColoru(r, g, b);
	return true;
}

bool CInstanceBase::RegisterTitleColor(UINT uIndex, UINT r, UINT g, UINT b)
{
	if (uIndex>=TITLE_NUM)
		return false;

	g_akD3DXClrTitle[uIndex]=__RGBToD3DXColoru(r, g, b);
	return true;
}