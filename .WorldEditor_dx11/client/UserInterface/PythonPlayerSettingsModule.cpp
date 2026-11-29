#include "StdAfx.h"

#include "PythonNetworkStream.h"
#include "PythonPlayer.h"
#include "PythonPlayerSettingsModule.h"
#include "PythonApplication.h"

#include "PythonCharacterManager.h"
#include "PythonPlayerSettingsConstants.h"

#ifdef __SKILL_COSTUME__
#include "PythonSkillCostume.h"
#endif

#include "../EterLib/ResourceManager.h"
#include "../EterPack/EterPackManager.h"
#include "../GameLib/RaceManager.h"
#include "../eterBase/StartupClientLog.h"

extern const DWORD c_iSkillIndex_Language1;
extern const DWORD c_iSkillIndex_Language2;
extern const DWORD c_iSkillIndex_Language3;

CPythonPlayerSettingsModule::CPythonPlayerSettingsModule()
= default;

CPythonPlayerSettingsModule::~CPythonPlayerSettingsModule()
= default;

auto CPythonPlayerSettingsModule::__SetIntroMotions(CRaceData * pRaceData, const std::string & c_rstrFolderName) -> void
{
    static auto& race_manager = CRaceManager::Instance();
    race_manager.SetPathName(string_path({ c_rstrFolderName, "intro/" }).c_str());
    pRaceData->RegisterMotionMode(CRaceMotionData::MODE_GENERAL);
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_GENERAL, CRaceMotionData::NAME_INTRO_WAIT, "wait.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_GENERAL, CRaceMotionData::NAME_INTRO_SELECTED, "selected.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_GENERAL, CRaceMotionData::NAME_INTRO_NOT_SELECTED, "not_selected.msa");
}

auto CPythonPlayerSettingsModule::__SetGeneralMotions(CRaceData * pRaceData, const uint16_t wMotionMode, const std::string & c_rstrFolderName) -> void
{
    static auto& race_manager = CRaceManager::Instance();
    race_manager.SetPathName(c_rstrFolderName.c_str());
    pRaceData->RegisterMotionMode(wMotionMode);

    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_WAIT, "wait.msa");
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_WALK, "walk.msa");
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_RUN, "run.msa");
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE, "damage.msa", 50);
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE, "damage_1.msa", 50);
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE_BACK, "damage_2.msa", 50);
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE_BACK, "damage_3.msa", 50);
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE_FLYING, "damage_flying.msa");
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_STAND_UP, "falling_stand.msa");
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE_FLYING_BACK, "back_damage_flying.msa");
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_STAND_UP_BACK, "back_falling_stand.msa");
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DEAD, "dead.msa");
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DIG, "dig.msa");
}

auto CPythonPlayerSettingsModule::__LoadFishing(CRaceData * pRaceData, const std::string & c_rstrFolderName) -> void
{
    static auto& race_manager = CRaceManager::Instance();
    race_manager.SetPathName(string_path({ c_rstrFolderName, "fishing/" }).c_str());
    pRaceData->RegisterMotionMode(CRaceMotionData::MODE_FISHING);

    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_FISHING, CRaceMotionData::NAME_WAIT, "wait.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_FISHING, CRaceMotionData::NAME_WALK, "walk.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_FISHING, CRaceMotionData::NAME_RUN, "run.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_FISHING, CRaceMotionData::NAME_FISHING_THROW, "throw.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_FISHING, CRaceMotionData::NAME_FISHING_WAIT, "fishing_wait.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_FISHING, CRaceMotionData::NAME_FISHING_STOP, "fishing_cancel.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_FISHING, CRaceMotionData::NAME_FISHING_REACT, "fishing_react.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_FISHING, CRaceMotionData::NAME_FISHING_CATCH, "fishing_catch.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_FISHING, CRaceMotionData::NAME_FISHING_FAIL, "fishing_fail.msa");
}

auto CPythonPlayerSettingsModule::__LoadCombo(CRaceData * pRaceData, const uint16_t wMotionMode) -> void
{
    if (wMotionMode == CRaceMotionData::MODE_BOW || wMotionMode == CRaceMotionData::MODE_BOW_SPECIAL)
    {
        pRaceData->ReserveComboAttack(wMotionMode, COMBO_TYPE_1, 1);
        pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_1, COMBO_INDEX_1, CRaceMotionData::NAME_COMBO_ATTACK_1);
        return;
    }

    // Combo Type 1
    pRaceData->ReserveComboAttack(wMotionMode, COMBO_TYPE_1, 4);
    pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_1, COMBO_INDEX_1, CRaceMotionData::NAME_COMBO_ATTACK_1);
    pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_1, COMBO_INDEX_2, CRaceMotionData::NAME_COMBO_ATTACK_2);
    pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_1, COMBO_INDEX_3, CRaceMotionData::NAME_COMBO_ATTACK_3);
    pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_1, COMBO_INDEX_4, CRaceMotionData::NAME_COMBO_ATTACK_4);

    // Combo Type 2
    pRaceData->ReserveComboAttack(wMotionMode, COMBO_TYPE_2, 5);
    pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_2, COMBO_INDEX_1, CRaceMotionData::NAME_COMBO_ATTACK_1);
    pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_2, COMBO_INDEX_2, CRaceMotionData::NAME_COMBO_ATTACK_2);
    pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_2, COMBO_INDEX_3, CRaceMotionData::NAME_COMBO_ATTACK_3);
    pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_2, COMBO_INDEX_4, CRaceMotionData::NAME_COMBO_ATTACK_5);
    pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_2, COMBO_INDEX_5, CRaceMotionData::NAME_COMBO_ATTACK_7);

    // Combo Type 3
    pRaceData->ReserveComboAttack(wMotionMode, COMBO_TYPE_3, 6);
    pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_3, COMBO_INDEX_1, CRaceMotionData::NAME_COMBO_ATTACK_1);
    pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_3, COMBO_INDEX_2, CRaceMotionData::NAME_COMBO_ATTACK_2);
    pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_3, COMBO_INDEX_3, CRaceMotionData::NAME_COMBO_ATTACK_3);
    pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_3, COMBO_INDEX_4, CRaceMotionData::NAME_COMBO_ATTACK_5);
    pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_3, COMBO_INDEX_5, CRaceMotionData::NAME_COMBO_ATTACK_6);

    if (wMotionMode == CRaceMotionData::MODE_DUALHAND_SWORD)
    {
        pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_3, COMBO_INDEX_6, CRaceMotionData::NAME_COMBO_ATTACK_8);
    }
    else
    {
        pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_3, COMBO_INDEX_6, CRaceMotionData::NAME_COMBO_ATTACK_4);
    }
}

auto CPythonPlayerSettingsModule::__LoadWeaponMotion(CRaceData * pRaceData, const uint16_t wMotionMode, const std::string & c_rstrFolderName) -> void
{
    static auto& race_manager = CRaceManager::Instance();
    const auto& bJobIndex = RaceToJob(pRaceData->GetRaceIndex());

    // Set path name
    race_manager.SetPathName(c_rstrFolderName.c_str());

    // Register motion mode
    pRaceData->RegisterMotionMode(wMotionMode);

    switch (bJobIndex)
    {
        case NRaceData::JOB_WARRIOR:
        {
            const auto one_hand = wMotionMode == CRaceMotionData::MODE_ONEHAND_SWORD;
            __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_WAIT, "wait.msa", one_hand ? 50 : 70);
            __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_WAIT, "wait_1.msa", one_hand ? 50 : 30);
            break;
        }
        case NRaceData::JOB_ASSASSIN:
        {
            __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_WAIT, "wait.msa", 70);
            __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_WAIT, "wait_1.msa", 30);
            break;
        }
        case NRaceData::JOB_SURA:
        {
            __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_WAIT, "wait.msa");
            __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE, "damage.msa");
            break;
        }
        case NRaceData::JOB_SHAMAN:
        {
            __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_WAIT, "wait.msa");
            break;
        }
        default:
        {
            break;
        }
    }

    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_WALK, "walk.msa");
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_RUN, "run.msa");

    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE, "damage.msa", 50);
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE, "damage_1.msa", 50);
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE_BACK, "damage_2.msa", 50);
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE_BACK, "damage_3.msa", 50);

    if (wMotionMode == CRaceMotionData::MODE_BOW || wMotionMode == CRaceMotionData::MODE_BOW_SPECIAL
#ifdef ENABLE_STANDING_MOUNT
        || wMotionMode == CRaceMotionData::MODE_HORSE_STAND_BOW || wMotionMode == CRaceMotionData::MODE_HORSE_STAND_BOW_SPECIAL
#endif
    )
    {
        __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_COMBO_ATTACK_1, "attack.msa");
    }
    else
    {
        __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_COMBO_ATTACK_1, "combo_01.msa");
        __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_COMBO_ATTACK_2, "combo_02.msa");
        __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_COMBO_ATTACK_3, "combo_03.msa");
        __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_COMBO_ATTACK_4, "combo_04.msa");
        __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_COMBO_ATTACK_5, "combo_05.msa");
        __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_COMBO_ATTACK_6, "combo_06.msa");
        __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_COMBO_ATTACK_7, "combo_07.msa");

        if (bJobIndex == NRaceData::JOB_ASSASSIN && wMotionMode == CRaceMotionData::MODE_DUALHAND_SWORD)
        {
            __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_COMBO_ATTACK_8, "combo_08.msa");
        }
    }

    // Load combo
    __LoadCombo(pRaceData, wMotionMode);
}

auto CPythonPlayerSettingsModule::__RegisterCacheMotionData(CRaceData * pRaceData, const uint16_t wMotionMode, const uint16_t wMotionIndex, const char * c_szFileName, const uint8_t byPercentage) -> void
{
    static auto& race_manager = CRaceManager::Instance();
    pRaceData->RegisterMotionData(wMotionMode, wMotionIndex, race_manager.GetFullPathFileName(c_szFileName), byPercentage);
}

auto CPythonPlayerSettingsModule::__LoadGuildSkill(CRaceData * pRaceData, const std::string & c_rstrFolderName) -> void
{
    static auto& race_manager = CRaceManager::Instance();
    race_manager.SetPathName(string_path({ c_rstrFolderName, "skill/" }).c_str());
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_GENERAL, GUILD_SKILL_DRAGONBLOOD, "guild_yongsinuipi.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_GENERAL, GUILD_SKILL_DRAGONBLESS, "guild_yongsinuichukbok.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_GENERAL, GUILD_SKILL_BLESSARMOR, "guild_seonghwigap.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_GENERAL, GUILD_SKILL_SPPEDUP, "guild_gasokhwa.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_GENERAL, GUILD_SKILL_DRAGONWRATH, "guild_yongsinuibunno.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_GENERAL, GUILD_SKILL_MAGICUP, "guild_jumunsul.msa");
}

auto CPythonPlayerSettingsModule::__LoadHorse(CRaceData * pRaceData, const std::string & c_rstrFolderName) -> void
{
    static auto& race_manager = CRaceManager::Instance();
    const auto& bJobIndex = RaceToJob(pRaceData->GetRaceIndex());

    race_manager.SetPathName(string_path({ c_rstrFolderName, "horse/" }).c_str());
    pRaceData->RegisterMotionMode(CRaceMotionData::MODE_HORSE);
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE, CRaceMotionData::NAME_WAIT, "wait.msa", 90);
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE, CRaceMotionData::NAME_WALK, "walk.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE, CRaceMotionData::NAME_RUN, "run.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE, CRaceMotionData::NAME_DEAD, "dead.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE, HORSE_SKILL_CHARGE, "skill_charge.msa");

    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE, CRaceMotionData::NAME_WAIT, "wait_1.msa", 9);
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE, CRaceMotionData::NAME_WAIT, "wait_2.msa", 1);
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE, CRaceMotionData::NAME_DAMAGE, "damage.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE, CRaceMotionData::NAME_DAMAGE_BACK, "damage.msa");

    if (bJobIndex == NRaceData::JOB_SHAMAN || bJobIndex == NRaceData::JOB_SURA)
    {
        __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE, HORSE_SKILL_SPLASH, "skill_splash.msa");
    }

    for (const auto & info : m_vecHorse)
    {
        if (info.bJobIndex == bJobIndex)
        {
            for (const auto & motion : info.vecMotions)
            {
                race_manager.SetPathName(string_path({ c_rstrFolderName, GetHorsePathNameByMode(motion) }).c_str());
                pRaceData->RegisterMotionMode(motion);

                __RegisterCacheMotionData(pRaceData, motion, CRaceMotionData::NAME_COMBO_ATTACK_1, "combo_01.msa");
                __RegisterCacheMotionData(pRaceData, motion, CRaceMotionData::NAME_COMBO_ATTACK_2, "combo_02.msa");
                __RegisterCacheMotionData(pRaceData, motion, CRaceMotionData::NAME_COMBO_ATTACK_3, "combo_03.msa");

                pRaceData->ReserveComboAttack(motion, COMBO_TYPE_1, 3);
                pRaceData->RegisterComboAttack(motion, COMBO_TYPE_1, COMBO_INDEX_1, CRaceMotionData::NAME_COMBO_ATTACK_1);
                pRaceData->RegisterComboAttack(motion, COMBO_TYPE_1, COMBO_INDEX_2, CRaceMotionData::NAME_COMBO_ATTACK_2);
                pRaceData->RegisterComboAttack(motion, COMBO_TYPE_1, COMBO_INDEX_3, CRaceMotionData::NAME_COMBO_ATTACK_3);

                __RegisterCacheMotionData(pRaceData, motion, HORSE_SKILL_WILDATTACK, "skill_wildattack.msa");

                if (bJobIndex == NRaceData::JOB_WARRIOR
                    || bJobIndex == NRaceData::JOB_ASSASSIN
                )
                {
                    __RegisterCacheMotionData(pRaceData, motion, HORSE_SKILL_SPLASH, "skill_splash.msa");
                }
            }

            break;
        }
    }

    if (bJobIndex == NRaceData::JOB_ASSASSIN)
    {
        race_manager.SetPathName(string_path({ c_rstrFolderName, "horse_bow/" }).c_str());
        pRaceData->RegisterMotionMode(CRaceMotionData::MODE_HORSE_BOW);

        __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE_BOW, CRaceMotionData::NAME_WAIT, "wait.msa", 90);
        __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE_BOW, CRaceMotionData::NAME_WAIT, "wait_1.msa", 9);
        __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE_BOW, CRaceMotionData::NAME_WAIT, "wait_2.msa", 1);
        __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE_BOW, CRaceMotionData::NAME_RUN, "run.msa");
        __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE_BOW, CRaceMotionData::NAME_DAMAGE, "damage.msa");
        __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE_BOW, CRaceMotionData::NAME_DEAD, "dead.msa");
        __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE_BOW, CRaceMotionData::NAME_COMBO_ATTACK_1, "attack.msa");
        __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE_BOW, HORSE_SKILL_WILDATTACK, "skill_wildattack.msa");
        __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE_BOW, HORSE_SKILL_SPLASH, "skill_splash.msa");

        pRaceData->ReserveComboAttack(CRaceMotionData::MODE_HORSE_BOW, COMBO_TYPE_1, 1);
        pRaceData->RegisterComboAttack(CRaceMotionData::MODE_HORSE_BOW, COMBO_TYPE_1, COMBO_INDEX_1, CRaceMotionData::NAME_COMBO_ATTACK_1);
    }
}

#ifdef ENABLE_STANDING_MOUNT
auto CPythonPlayerSettingsModule::__SetGeneralMotionsHorseStand(CRaceData * pRaceData, const uint16_t wMotionMode, const std::string & c_rstrFolderName) -> void
{
    static auto& race_manager = CRaceManager::Instance();
    race_manager.SetPathName(c_rstrFolderName.c_str());
    pRaceData->RegisterMotionMode(wMotionMode);

    // For standing mount, character stays in wait pose while mount moves
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_WAIT, "wait.msa");
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_WALK, "wait.msa");  // Stay still while walking
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_RUN, "wait.msa");   // Stay still while running
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE, "damage.msa", 50);
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE, "damage_1.msa", 50);
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE_BACK, "damage_2.msa", 50);
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE_BACK, "damage_3.msa", 50);
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE_FLYING, "damage_flying.msa");
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_STAND_UP, "falling_stand.msa");
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE_FLYING_BACK, "back_damage_flying.msa");
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_STAND_UP_BACK, "back_falling_stand.msa");
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DEAD, "dead.msa");
}

auto CPythonPlayerSettingsModule::__LoadWeaponMotionHorseStand(CRaceData * pRaceData, const uint16_t wMotionMode, const std::string & c_rstrFolderName) -> void
{
    static auto& race_manager = CRaceManager::Instance();
    const auto& bJobIndex = RaceToJob(pRaceData->GetRaceIndex());

    race_manager.SetPathName(c_rstrFolderName.c_str());
    pRaceData->RegisterMotionMode(wMotionMode);

    // Wait animation
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_WAIT, "wait.msa");
    
    // Walk/Run should be wait (character stands still on surfboard)
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_WALK, "wait.msa");
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_RUN, "wait.msa");

    // Damage
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE, "damage.msa", 50);
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE, "damage_1.msa", 50);
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE_BACK, "damage_2.msa", 50);
    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_DAMAGE_BACK, "damage_3.msa", 50);

    // Attacks - BOW uses attack.msa, others use combo
    if (wMotionMode == CRaceMotionData::MODE_HORSE_STAND_BOW || wMotionMode == CRaceMotionData::MODE_HORSE_STAND_BOW_SPECIAL)
    {
        __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_COMBO_ATTACK_1, "attack.msa");
        pRaceData->ReserveComboAttack(wMotionMode, COMBO_TYPE_1, 1);
        pRaceData->RegisterComboAttack(wMotionMode, COMBO_TYPE_1, COMBO_INDEX_1, CRaceMotionData::NAME_COMBO_ATTACK_1);
    }
    else
    {
        __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_COMBO_ATTACK_1, "combo_01.msa");
        __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_COMBO_ATTACK_2, "combo_02.msa");
        __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_COMBO_ATTACK_3, "combo_03.msa");
        __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_COMBO_ATTACK_4, "combo_04.msa");
        __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_COMBO_ATTACK_5, "combo_05.msa");
        __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_COMBO_ATTACK_6, "combo_06.msa");
        __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_COMBO_ATTACK_7, "combo_07.msa");

        __LoadCombo(pRaceData, wMotionMode);
    }
}

auto CPythonPlayerSettingsModule::__LoadSkillHorseStand(CRaceData * pRaceData, const uint16_t wMotionMode, const std::string & c_rstrFolderName) -> void
{
    static auto& race_manager = CRaceManager::Instance();
    const auto& bJobIndex = static_cast<uint8_t>(RaceToJob(pRaceData->GetRaceIndex()));
    const auto bSkillEffectCountStart = bJobIndex == NRaceData::JOB_SHAMAN ? 1 : 0;

    race_manager.SetPathName(string_path({ c_rstrFolderName, "skill/" }).c_str());

    for (const auto & skillData : m_vecSkillFileName)
    {
        if (skillData.bJobIndex == bJobIndex)
        {
            auto iRow = 1;
            for (const auto & skillName : skillData.vecExtraFileName)
            {
                if (iRow == 7)
                {
                    iRow += 9;
                }

                __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_SKILL + iRow, string_path({ skillName, ".msa" }).c_str());

                ++iRow;
            }

            for (auto bSkillEffectCount = bSkillEffectCountStart; bSkillEffectCount < CPythonSkill::SKILL_EFFECT_COUNT; ++bSkillEffectCount)
            {
                char szSuffixSkillName[8] = {};
                if (bSkillEffectCount != 0)
                {
                    snprintf(szSuffixSkillName, sizeof(szSuffixSkillName), "_%d", bSkillEffectCount + 1);
                }

                auto iSecondRow = 1;
                for (const auto & skillName : skillData.vecFileName)
                {
                    if (iSecondRow == 7)
                    {
                        iSecondRow += 9;
                    }

                    __RegisterCacheMotionData(pRaceData, wMotionMode, CRaceMotionData::NAME_SKILL + (bSkillEffectCount * CPythonSkill::SKILL_GRADEGAP) + iSecondRow, string_path({ skillName, szSuffixSkillName, ".msa" }).c_str());
                    ++iSecondRow;
                }
            }
            
            break;
        }
    }
}

auto CPythonPlayerSettingsModule::__LoadStandingMount(CRaceData * pRaceData, const std::string & c_rstrFolderName) -> void
{
    static auto& race_manager = CRaceManager::Instance();
    const auto& bJobIndex = RaceToJob(pRaceData->GetRaceIndex());

    // Load HORSE_STAND general mode - character stays still while surfboard moves
    __SetGeneralMotionsHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND, string_path({ c_rstrFolderName, "general/" }));

    // Combo for general mode
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_HORSE_STAND, CRaceMotionData::NAME_COMBO_ATTACK_1, "attack.msa");
    pRaceData->ReserveComboAttack(CRaceMotionData::MODE_HORSE_STAND, COMBO_TYPE_1, 1);
    pRaceData->RegisterComboAttack(CRaceMotionData::MODE_HORSE_STAND, COMBO_TYPE_1, COMBO_INDEX_1, CRaceMotionData::NAME_COMBO_ATTACK_1);

    // Load weapon modes and skills based on job
    switch (bJobIndex)
    {
        case NRaceData::JOB_WARRIOR:
        {
            __LoadWeaponMotionHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND_SWORD, string_path({ c_rstrFolderName, "onehand_sword/" }));
            __LoadSkillHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND_SWORD, c_rstrFolderName);
            __LoadWeaponMotionHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND_TWOHAND_SWORD, string_path({ c_rstrFolderName, "twohand_sword/" }));
            __LoadSkillHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND_TWOHAND_SWORD, c_rstrFolderName);
            break;
        }
        case NRaceData::JOB_ASSASSIN:
        {
            __LoadWeaponMotionHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND_SWORD, string_path({ c_rstrFolderName, "onehand_sword/" }));
            __LoadSkillHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND_SWORD, c_rstrFolderName);
            __LoadWeaponMotionHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND_DUALHAND_SWORD, string_path({ c_rstrFolderName, "dualhand_sword/" }));
            __LoadSkillHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND_DUALHAND_SWORD, c_rstrFolderName);
            __LoadWeaponMotionHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND_BOW, string_path({ c_rstrFolderName, "bow/" }));
            __LoadSkillHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND_BOW, c_rstrFolderName);
            __LoadWeaponMotionHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND_BOW_SPECIAL, string_path({ c_rstrFolderName, "bow/" }));
            break;
        }
        case NRaceData::JOB_SURA:
        {
            __LoadWeaponMotionHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND_SWORD, string_path({ c_rstrFolderName, "onehand_sword/" }));
            __LoadSkillHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND_SWORD, c_rstrFolderName);
            break;
        }
        case NRaceData::JOB_SHAMAN:
        {
            __LoadWeaponMotionHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND_FAN, string_path({ c_rstrFolderName, "fan/" }));
            __LoadSkillHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND_FAN, c_rstrFolderName);
            __LoadWeaponMotionHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND_BELL, string_path({ c_rstrFolderName, "Bell/" }));
            __LoadSkillHorseStand(pRaceData, CRaceMotionData::MODE_HORSE_STAND_BELL, c_rstrFolderName);
            break;
        }
        default:
            break;
    }
}
#endif

auto CPythonPlayerSettingsModule::__LoadGameWarriorEx(CRaceData * pRaceData, const std::string & c_rstrFolderName) -> void
{
    // ONEHAND_SWORD BATTLE
    __LoadWeaponMotion(pRaceData, CRaceMotionData::MODE_ONEHAND_SWORD, string_path({ c_rstrFolderName, "onehand_sword/" }));

    // TWOHAND_SWORD BATTLE
    __LoadWeaponMotion(pRaceData, CRaceMotionData::MODE_TWOHAND_SWORD, string_path({ c_rstrFolderName, "twohand_sword/" }));

    // Bone
    pRaceData->RegisterAttachingBoneName(CRaceData::EParts::PART_WEAPON, "equip_right_hand");
#ifdef ENABLE_SASH_COSTUME_SYSTEM
    pRaceData->RegisterAttachingBoneName(CRaceData::EParts::PART_SASH, "Bip01 Spine2");
#endif
}

auto CPythonPlayerSettingsModule::__LoadGameAssassinEx(CRaceData * pRaceData, const std::string & c_rstrFolderName) -> void
{
    // ONEHAND_SWORD BATTLE
    __LoadWeaponMotion(pRaceData, CRaceMotionData::MODE_ONEHAND_SWORD, string_path({ c_rstrFolderName, "onehand_sword/" }));

    // DUALHAND_SWORD BATTLE
    __LoadWeaponMotion(pRaceData, CRaceMotionData::MODE_DUALHAND_SWORD, string_path({ c_rstrFolderName, "dualhand_sword/" }));

    // BOW BATTLE
    __LoadWeaponMotion(pRaceData, CRaceMotionData::MODE_BOW, string_path({ c_rstrFolderName, "bow/" }));
    __LoadWeaponMotion(pRaceData, CRaceMotionData::MODE_BOW_SPECIAL, string_path({ c_rstrFolderName, "bow/" }));

    // Bone
    pRaceData->RegisterAttachingBoneName(CRaceData::EParts::PART_WEAPON, "equip_right");
    pRaceData->RegisterAttachingBoneName(CRaceData::EParts::PART_WEAPON_LEFT, "equip_left");
#ifdef ENABLE_SASH_COSTUME_SYSTEM
    pRaceData->RegisterAttachingBoneName(CRaceData::EParts::PART_SASH, "Bip01 Spine2");
#endif
}

auto CPythonPlayerSettingsModule::__LoadGameSuraEx(CRaceData * pRaceData, const std::string & c_rstrFolderName) -> void
{
    // ONEHAND_SWORD BATTLE
    __LoadWeaponMotion(pRaceData, CRaceMotionData::MODE_ONEHAND_SWORD, string_path({ c_rstrFolderName, "onehand_sword/" }));

    // Bone
    pRaceData->RegisterAttachingBoneName(CRaceData::EParts::PART_WEAPON, "equip_right");
#ifdef ENABLE_SASH_COSTUME_SYSTEM
    pRaceData->RegisterAttachingBoneName(CRaceData::EParts::PART_SASH, "Bip01 Spine2");
#endif
}

auto CPythonPlayerSettingsModule::__LoadGameShamanEx(CRaceData * pRaceData, const std::string & c_rstrFolderName) -> void
{
    // Fan
    __LoadWeaponMotion(pRaceData, CRaceMotionData::MODE_FAN, string_path({ c_rstrFolderName, "fan/" }));

    // Bell
    __LoadWeaponMotion(pRaceData, CRaceMotionData::MODE_BELL, string_path({ c_rstrFolderName, "Bell/" }));

    // Bone
    pRaceData->RegisterAttachingBoneName(CRaceData::EParts::PART_WEAPON, "equip_right");
    pRaceData->RegisterAttachingBoneName(CRaceData::EParts::PART_WEAPON_LEFT, "equip_left");
#ifdef ENABLE_SASH_COSTUME_SYSTEM
    pRaceData->RegisterAttachingBoneName(CRaceData::EParts::PART_SASH, "Bip01 Spine2");
#endif
}

auto CPythonPlayerSettingsModule::__LoadGameRace(CRaceData * pRaceData, const std::string & c_rstrFolderName) -> void
{
    const auto& bJobIndex = RaceToJob(pRaceData->GetRaceIndex());

    __SetGeneralMotions(pRaceData, CRaceMotionData::MODE_GENERAL, string_path({ c_rstrFolderName, "general/" }));

    if (bJobIndex == NRaceData::JOB_WARRIOR || bJobIndex == NRaceData::JOB_ASSASSIN)
    {
        pRaceData->SetMotionRandomWeight(CRaceMotionData::MODE_GENERAL, CRaceMotionData::NAME_WAIT, 0, 70);
        __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_GENERAL, CRaceMotionData::NAME_WAIT, "wait_1.msa", 30);
    }

    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_GENERAL, CRaceMotionData::NAME_COMBO_ATTACK_1, "attack.msa", 50);
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_GENERAL, CRaceMotionData::NAME_COMBO_ATTACK_1, "attack_1.msa", 50);

    pRaceData->ReserveComboAttack(CRaceMotionData::MODE_GENERAL, COMBO_TYPE_1, 1);
    pRaceData->RegisterComboAttack(CRaceMotionData::MODE_GENERAL, COMBO_TYPE_1, COMBO_INDEX_1, CRaceMotionData::NAME_COMBO_ATTACK_1);

    switch (pRaceData->GetRaceIndex())
    {
        case MAIN_RACE_WARRIOR_M:
        case MAIN_RACE_WARRIOR_W:
        {
            __LoadGameWarriorEx(pRaceData, c_rstrFolderName);
            break;
        }
        case MAIN_RACE_ASSASSIN_M:
        case MAIN_RACE_ASSASSIN_W:
        {
            __LoadGameAssassinEx(pRaceData, c_rstrFolderName);
            break;
        }
        case MAIN_RACE_SURA_M:
        case MAIN_RACE_SURA_W:
        {
            __LoadGameSuraEx(pRaceData, c_rstrFolderName);
            break;
        }
        case MAIN_RACE_SHAMAN_M:
        case MAIN_RACE_SHAMAN_W:
        {
            __LoadGameShamanEx(pRaceData, c_rstrFolderName);
            break;
        }
        default:
        {
            break;
        }
    }
}

auto CPythonPlayerSettingsModule::__RegisterSharedEmotionAnis(CRaceData* pRaceData, const uint16_t wMotionMode, const std::string& c_rstrFolderName) -> void
{
    static auto& race_manager = CRaceManager::Instance();
    race_manager.SetPathName(c_rstrFolderName.c_str());
    pRaceData->RegisterMotionMode(wMotionMode);

    for (const auto& it : m_vecEmotions)
    {
        __RegisterCacheMotionData(pRaceData, wMotionMode, it.motion_id, it.file_name);
    }
}

auto CPythonPlayerSettingsModule::__LoadEmotions(CRaceData* pRaceData, const std::string& c_rstrFolderName) -> void
{
    static auto& race_manager = CRaceManager::Instance();
    race_manager.SetPathName(c_rstrFolderName.c_str());
    
    const auto& actionPath = c_rstrFolderName + "action/";
    const auto& weddingPath = c_rstrFolderName + "wedding/";

    __RegisterSharedEmotionAnis(pRaceData, CRaceMotionData::MODE_GENERAL, actionPath);
    __RegisterSharedEmotionAnis(pRaceData, CRaceMotionData::MODE_WEDDING_DRESS, actionPath);

    race_manager.SetPathName(weddingPath.c_str());
    pRaceData->RegisterMotionMode(CRaceMotionData::MODE_WEDDING_DRESS);
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_WEDDING_DRESS, CRaceMotionData::NAME_WAIT, "wait.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_WEDDING_DRESS, CRaceMotionData::NAME_WALK, "walk.msa");
    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_WEDDING_DRESS, CRaceMotionData::NAME_RUN, "walk.msa");
}

auto CPythonPlayerSettingsModule::__LoadSkill(CRaceData * pRaceData, const std::string & c_rstrFolderName) -> void
{
    static auto& race_manager = CRaceManager::Instance();
    const auto& bJobIndex = static_cast<uint8_t>(RaceToJob(pRaceData->GetRaceIndex()));
    const auto bSkillEffectCountStart = bJobIndex == NRaceData::JOB_SHAMAN ? 1 : 0;

    race_manager.SetPathName(string_path({ c_rstrFolderName, "skill/" }).c_str());

    for (const auto & skillData : m_vecSkillFileName)
    {
        if (skillData.bJobIndex == bJobIndex)
        {
            auto iRow = 1;
            for (const auto & skillName : skillData.vecExtraFileName)
            {
                if (iRow == 7)
                {
                    iRow += 9;
                }

                __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_GENERAL, CRaceMotionData::NAME_SKILL + iRow, string_path({ skillName, ".msa" }).c_str());

                ++iRow;
            }

            for (auto bSkillEffectCount = bSkillEffectCountStart; bSkillEffectCount < CPythonSkill::SKILL_EFFECT_COUNT; ++bSkillEffectCount)
            {
                char szSuffixSkillName[8] = {};
                if (bSkillEffectCount != 0)
                {
                    snprintf(szSuffixSkillName, sizeof(szSuffixSkillName), "_%d", bSkillEffectCount + 1);
                }

                auto iSecondRow = 1;
                for (const auto & skillName : skillData.vecFileName)
                {
                    if (iSecondRow == 7)
                    {
                        iSecondRow += 9;
                    }

                    __RegisterCacheMotionData(pRaceData, CRaceMotionData::MODE_GENERAL, CRaceMotionData::NAME_SKILL + (bSkillEffectCount * CPythonSkill::SKILL_GRADEGAP) + iSecondRow, string_path({ skillName, szSuffixSkillName, ".msa" }).c_str());
                    ++iSecondRow;
                }
            }
            
            break;
        }
    }
}

#ifdef __SKILL_COSTUME__
auto CPythonPlayerSettingsModule::__LoadSkillCostume(CRaceData * pRaceData, const std::string & c_rstrFolderName) -> void
{
    const auto& bJobIndex = static_cast<uint8_t>(RaceToJob(pRaceData->GetRaceIndex()));
    const DWORD dwRaceIndex = pRaceData->GetRaceIndex();

    // Verificăm CPythonSkillCostume pentru a încărca motion-uri custom din skill_costume.txt
    auto& skillCostume = CPythonSkillCostume::Instance();
    
    // Determinăm job string pentru a verifica în calea motion-ului
    std::string strJobFolder;
    switch (bJobIndex)
    {
        case 0: strJobFolder = "warrior"; break;
        case 1: strJobFolder = "assassin"; break;
        case 2: strJobFolder = "sura"; break;
        case 3: strJobFolder = "shaman"; break;
        default: strJobFolder = ""; break;
    }
    
    if (strJobFolder.empty() || skillCostume.GetCount() == 0)
    {
        return;
    }

    // Încărcăm DOAR din skill_costume.txt - fără fallback la folder skill_1/
    for (auto it = skillCostume.Begin(); it != skillCostume.End(); ++it)
    {
        const auto& data = it->second;
        
        // Verifică dacă calea conține job-ul corect
        if (data.strMotionPath.find(strJobFolder) == std::string::npos)
            continue;
        
        if (data.bSkillSlot < 1 || data.bSkillSlot > 6)
            continue;
        
        if (data.strMotionPath.empty())
            continue;
        
        // Calculăm motion index pentru acest slot
        // Slot 1-6 din TXT corespunde cu index 0-5 în m_bSkillMotion
        // Motion offset pentru skill N la grad maxim = 75 + N (unde N = 1-6)
        // Dar GetIndexBySkillMotion mapează uMot 76->0, 77->1, etc.
        // Deci Slot 1 trebuie să înregistreze motion-ul care va fi căutat de uMot=76
        BYTE bSlotIndex = data.bSkillSlot;
        
        // iRow corespunde cu offset-ul în motion data
        // Pentru slot 1, căutăm uMot=76 care e offset 1 (76-75=1)
        // Pentru slot 2, căutăm uMot=77 care e offset 2 (77-75=2)
        // Deci iRow = bSlotIndex
        int iRow = bSlotIndex;
        
        // Set index din skill_costume.txt (1=primul skin, 2=al doilea, etc.)
        BYTE bSkinIndex = (data.bSetIndex > 0) ? (data.bSetIndex - 1) : 0;
        
        UINT skinMotionIndex = (CRaceMotionData::NAME_SKILL
            + (CPythonSkill::SKILL_GRADE_COUNT * CPythonSkill::SKILL_GRADEGAP)
            + iRow)
            + CInstanceBase::SKILL_COSTUME_EFFECT_END
            + (100 * bSkinIndex);

        // Înregistrează motion-ul custom direct folosind calea completă
        pRaceData->RegisterMotionData(CRaceMotionData::MODE_GENERAL, static_cast<WORD>(skinMotionIndex), data.strMotionPath.c_str(), 100);
    }
}
#endif

auto CPythonPlayerSettingsModule::__LoadGameNPC() -> void
{
    CMappedFile file;
    const VOID * pvData;
    static auto& pack_manager = CEterPackManager::Instance();
    if (!pack_manager.Get(file, NPC_LIST_FILE_NAME, &pvData, __FUNCTION__))
    {
        TraceError("CPythonPlayerSettingsModule::LoadGameNPC(fileName=%s) - Load Error", NPC_LIST_FILE_NAME);
        return;
    }

    CMemoryTextFileLoader fileLoader;
    fileLoader.Bind(file.Size(), pvData);

    // IMPORTANT: register here with tab-split. Do NOT call DLL LoadGameNPC —
    // that parser splits on spaces and turns "d:/ymir work/..." into "d:/ymir".
    static auto& race_manager = CRaceManager::Instance();
    CTokenVector kTokenVector;

    for (auto i = 0; i < fileLoader.GetLineCount(); ++i)
    {
        if (!fileLoader.SplitLineByTab(i, &kTokenVector))
            continue;

        if (kTokenVector.size() < 2)
            continue;

        const DWORD dwRaceIndex = atoi(kTokenVector[0].c_str());
        std::string stName = kTokenVector[1];

        // Trim only ends — keep spaces inside path (ymir work).
        while (!stName.empty() && (stName[0] == ' ' || stName[0] == '\t' || stName[0] == '\r'))
            stName.erase(0, 1);
        while (!stName.empty() && (stName.back() == ' ' || stName.back() == '\t' || stName.back() == '\r'))
            stName.pop_back();

        if (stName.empty())
            continue;

        if (kTokenVector.size() >= 3)
        {
            std::string stSrc = kTokenVector[2];
            while (!stSrc.empty() && (stSrc[0] == ' ' || stSrc[0] == '\t' || stSrc[0] == '\r'))
                stSrc.erase(0, 1);
            while (!stSrc.empty() && (stSrc.back() == ' ' || stSrc.back() == '\t' || stSrc.back() == '\r'))
                stSrc.pop_back();

            if (!stSrc.empty())
                race_manager.RegisterRaceSrcName(stName.c_str(), stSrc.c_str());
        }

        // vnum 0 = only alias (RegisterRaceSrcName), like pony lines
        if (dwRaceIndex == 0)
            continue;

        race_manager.RegisterRaceName(dwRaceIndex, stName.c_str());
    }
}


namespace
{
    void PumpStartupMessages()
    {
        MSG msg;
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    bool s_bInitDataLoaded = false;
    bool s_bInitEffectsDone = false;
    size_t s_initRaceIndex = 0;
    bool s_bSelectDataLoaded = false;
    bool s_bLibraryLoaded = false;
    bool s_bGameDataLoaded = false;
    bool s_bPreloadStarted = false;
    bool s_bPreloadNPCDone = false;
    size_t s_preloadRaceIndex = 0;
    bool s_racePreloaded[16] = {};
    bool s_bPriorityRacePreloaded = false;
    // v68: per-race game-data sub-step progress (resumable; never re-registers a done step).
    enum { RACE_GAME_SUBSTEP_COUNT = 7 };
    BYTE s_raceGameSubStep[16] = {};
    size_t s_idlePreloadRaceIndex = 0;

    auto IsRacePreloaded(const size_t raceIndex) -> bool
    {
        if (raceIndex >= sizeof(s_racePreloaded) / sizeof(s_racePreloaded[0]))
            return false;
        // No lock needed for bool read if Mark uses Interlocked — use plain + memory barrier via lock on write only.
        return s_racePreloaded[raceIndex] != false;
    }

    auto MarkRacePreloaded(const size_t raceIndex) -> void
    {
        if (raceIndex < sizeof(s_racePreloaded) / sizeof(s_racePreloaded[0]))
        {
            // Release-store: other threads see true after full race load completes.
            MemoryBarrier();
            s_racePreloaded[raceIndex] = true;
        }
    }

    auto AreAllRacesPreloaded() -> bool
    {
        for (size_t i = 0; i < m_vecRaceData.size(); ++i)
        {
            if (!IsRacePreloaded(i))
                return false;
        }
        return true;
    }

    auto GetDirectEnterRaceIndex() -> DWORD
    {
        auto& net = CPythonNetworkStream::Instance();
        if (!net.IsDirectEnterModeSet())
            return DWORD(-1);

        const DWORD slot = net.GetDirectEnterCharacterSlot();
        const DWORD race = net.GetAccountCharacterSlotDatau(
            slot, CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_RACE);

        if (race >= m_vecRaceData.size())
            return DWORD(-1);

        return race;
    }

    auto LoadLibraryIfNeeded() -> void
    {
        if (s_bLibraryLoaded)
            return;

        STARTUP_LOG_SCOPE("LoadPythonPlayerSettingsModuleLibrary");
        s_bLibraryLoaded = true;
        LoadPythonPlayerSettingsModuleLibrary("Metin2Release.exe");
    }

    auto FinishPreloadGrannyFiles() -> void
    {
        STARTUP_LOG_SCOPE("FinishPreloadGrannyFiles");
        static auto& resource_manager = CResourceManager::Instance();
        for (const auto& granny_file : m_vecGrannyFiles)
        {
            resource_manager.LoadMotionFile(granny_file);
        }
        STARTUP_LOG("FinishPreloadGrannyFiles count=%u", (unsigned)m_vecGrannyFiles.size());
    }
}

auto CPythonPlayerSettingsModule::EnsureLibraryLoaded() -> void
{
    LoadLibraryIfNeeded();
}

auto CPythonPlayerSettingsModule::__LoadRaceFullData(const DWORD dwRaceIndex) -> bool
{
    if (dwRaceIndex >= m_vecRaceData.size())
        return false;

    const DWORD t0 = GetTickCount();
    static auto& race_manager = CRaceManager::Instance();
    CRaceData* pRaceData = nullptr;

    race_manager.CreateRace(dwRaceIndex);
    if (!race_manager.GetRaceDataPointer(dwRaceIndex, &pRaceData) || !pRaceData)
        return false;

    const auto& raceInfo = m_vecRaceData[dwRaceIndex];

    pRaceData->LoadRaceData(raceInfo.stFileName.c_str());
    __SetIntroMotions(pRaceData, raceInfo.stFolderName);
    __LoadEmotions(pRaceData, raceInfo.stFolderName);
    __LoadGameRace(pRaceData, raceInfo.stFolderName);
    __LoadHorse(pRaceData, raceInfo.stFolderName);
#ifdef ENABLE_STANDING_MOUNT
    __LoadStandingMount(pRaceData, raceInfo.stFolderName);
#endif
    __LoadFishing(pRaceData, raceInfo.stFolderName);
    __LoadGuildSkill(pRaceData, raceInfo.stFolderName);
    __LoadSkill(pRaceData, raceInfo.stFolderName);
#ifdef __SKILL_COSTUME__
    __LoadSkillCostume(pRaceData, raceInfo.stFolderName);
#endif
    pRaceData->LoadAllMotions();
    if (dwRaceIndex < (sizeof(s_raceGameSubStep) / sizeof(s_raceGameSubStep[0])))
        s_raceGameSubStep[dwRaceIndex] = RACE_GAME_SUBSTEP_COUNT;
    MarkRacePreloaded(dwRaceIndex);
    STARTUP_LOG("LoadRaceFullData race=%u folder=%s (+%ums)",
        dwRaceIndex, raceInfo.stFolderName.c_str(), GetTickCount() - t0);
    return true;
}

auto CPythonPlayerSettingsModule::__LoadRaceGameData(const DWORD dwRaceIndex) -> bool
{
    return __LoadRaceGameDataSteps(dwRaceIndex, RACE_GAME_SUBSTEP_COUNT, true);
}

// v68: same work as the old monolithic __LoadRaceGameData, split in resumable sub-steps
// so login/select idle frames can preload races without a ~110ms hitch per frame.
// Returns true when the race game data is complete.
auto CPythonPlayerSettingsModule::__LoadRaceGameDataSteps(const DWORD dwRaceIndex, const size_t maxSteps, const bool bPumpMessages) -> bool
{
    if (dwRaceIndex >= m_vecRaceData.size())
        return false;

    static auto& race_manager = CRaceManager::Instance();
    CRaceData* pRaceData = nullptr;
    if (!race_manager.GetRaceDataPointer(dwRaceIndex, &pRaceData) || !pRaceData)
        return false;

    const bool bTracked = dwRaceIndex < (sizeof(s_raceGameSubStep) / sizeof(s_raceGameSubStep[0]));
    BYTE localStep = 0;
    BYTE& step = bTracked ? s_raceGameSubStep[dwRaceIndex] : localStep;
    if (step >= RACE_GAME_SUBSTEP_COUNT)
        return true;

    const DWORD t0 = GetTickCount();
    const auto& raceInfo = m_vecRaceData[dwRaceIndex];
    size_t done = 0;
    const size_t limit = bTracked ? (maxSteps == 0 ? 1 : maxSteps) : RACE_GAME_SUBSTEP_COUNT;

    while (step < RACE_GAME_SUBSTEP_COUNT && done < limit)
    {
        switch (step)
        {
        case 0: __LoadEmotions(pRaceData, raceInfo.stFolderName); break;
        case 1: __LoadGameRace(pRaceData, raceInfo.stFolderName); break;
        case 2: __LoadHorse(pRaceData, raceInfo.stFolderName); break;
        case 3:
#ifdef ENABLE_STANDING_MOUNT
            __LoadStandingMount(pRaceData, raceInfo.stFolderName);
#endif
            break;
        case 4:
            __LoadFishing(pRaceData, raceInfo.stFolderName);
            __LoadGuildSkill(pRaceData, raceInfo.stFolderName);
            break;
        case 5:
            __LoadSkill(pRaceData, raceInfo.stFolderName);
#ifdef __SKILL_COSTUME__
            __LoadSkillCostume(pRaceData, raceInfo.stFolderName);
#endif
            break;
        case 6:
            // v69: idle (login/select) path opens the GR2 motions in ~6ms slices —
            // this was the 94-125ms hitch per race on the login screen.
            if (bTracked && limit < RACE_GAME_SUBSTEP_COUNT)
            {
                if (!pRaceData->LoadAllMotionsBudget(6))
                    return false; // stay on step 6, resume next frame (no log spam)
            }
            else
            {
                pRaceData->LoadAllMotions();
            }
            break;
        }
        ++step;
        ++done;
        if (bPumpMessages)
            PumpStartupMessages();
    }

    const bool bComplete = step >= RACE_GAME_SUBSTEP_COUNT;
    if (bComplete && limit >= RACE_GAME_SUBSTEP_COUNT)
        STARTUP_LOG("LoadRaceGameData race=%u folder=%s (+%ums)",
            dwRaceIndex, raceInfo.stFolderName.c_str(), GetTickCount() - t0);
    else
        STARTUP_LOG("LoadRaceGameData idle race=%u sub=%u/%u (+%ums)",
            dwRaceIndex, (unsigned)step, (unsigned)RACE_GAME_SUBSTEP_COUNT, GetTickCount() - t0);
    return bComplete;
}

// v68: called every frame from CPythonApplication::Process while the user sits on
// login / select (network phase not Loading/Game). One sub-step per frame, same main
// thread as before (Granny is not thread-safe), identical data — only earlier.
auto CPythonPlayerSettingsModule::ProcessIdlePreloadStep() -> bool
{
    if (s_bGameDataLoaded)
        return true;
    if (!s_bInitDataLoaded || !s_bSelectDataLoaded)
        return false;
    if (!s_bPreloadStarted)
    {
        BeginPreloadGameData();
        return false;
    }
    if (!s_bPreloadNPCDone)
        return false; // NPC table: let the normal path do it (startup already does).

    while (s_idlePreloadRaceIndex < m_vecRaceData.size() && IsRacePreloaded(s_idlePreloadRaceIndex))
        ++s_idlePreloadRaceIndex;

    if (s_idlePreloadRaceIndex >= m_vecRaceData.size())
    {
        // All races done; let ProcessPreloadGameData finish bookkeeping (Granny, flags).
        return ProcessPreloadGameData(1, false);
    }

    if (__LoadRaceGameDataSteps(static_cast<DWORD>(s_idlePreloadRaceIndex), 1, false))
    {
        MarkRacePreloaded(s_idlePreloadRaceIndex);
        ++s_idlePreloadRaceIndex;
    }
    return false;
}

auto CPythonPlayerSettingsModule::ProcessInitData(const size_t maxRacesPerStep) -> bool
{
    if (s_bInitDataLoaded)
        return true;

    if (!s_bInitEffectsDone)
    {
        CPythonPlayer::Instance().RegisterEffect(
            CPythonPlayer::EFFECT_PICK,
            "d:/ymir work/effect/etc/click/click.mse",
            true
        );

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_BLOOD_EFFECT)
        CPythonPlayer::Instance().RegisterEffect(CPythonPlayer::EFFECT_BLOOD, "d:/ymir work/zone/plechi_env/halloween/effects/blood.mse", true);
        CPythonPlayer::Instance().RegisterEffect(CPythonPlayer::EFFECT_BLOOD2, "d:/ymir work/zone/plechi_env/halloween/effects/bloodjtx.mse", true);
        CPythonPlayer::Instance().RegisterEffect(CPythonPlayer::EFFECT_BLOODICE, "d:/ymir work/zone/plechi_env/halloween/effects/bloodIce/blood.mse", true);
        CPythonPlayer::Instance().RegisterEffect(CPythonPlayer::EFFECT_BLOODICE2, "d:/ymir work/zone/plechi_env/halloween/effects/bloodIce/bloodjtx.mse", true);
        CPythonPlayer::Instance().RegisterEffect(CPythonPlayer::EFFECT_BLOODTREE, "d:/ymir work/zone/plechi_env/halloween/effects/bloodTree/blood.mse", true);
        CPythonPlayer::Instance().RegisterEffect(CPythonPlayer::EFFECT_BLOODTREE2, "d:/ymir work/zone/plechi_env/halloween/effects/bloodTree/bloodjtx.mse", true);
#endif
        s_bInitEffectsDone = true;
        return false;
    }

    static auto& race_manager = CRaceManager::Instance();
    const size_t stepLimit = maxRacesPerStep == 0 ? 1 : maxRacesPerStep;
    auto loaded = size_t{0};

    while (s_initRaceIndex < m_vecRaceData.size() && loaded < stepLimit)
    {
        const auto& it = m_vecRaceData[s_initRaceIndex];
        CRaceData* pRaceData = nullptr;
        race_manager.CreateRace(static_cast<DWORD>(s_initRaceIndex));
        if (race_manager.GetRaceDataPointer(static_cast<DWORD>(s_initRaceIndex), &pRaceData) && pRaceData)
        {
            const DWORD tRace = GetTickCount();
            pRaceData->LoadRaceData(it.stFileName.c_str());
            __SetIntroMotions(pRaceData, it.stFolderName);
            pRaceData->LoadAllMotions();
            STARTUP_LOG("LoadRaceIntro race=%u (+%ums)", (unsigned)s_initRaceIndex, GetTickCount() - tRace);
        }
        ++s_initRaceIndex;
        ++loaded;
        PumpStartupMessages();
    }

    if (s_initRaceIndex >= m_vecRaceData.size())
        s_bInitDataLoaded = true;

    return s_bInitDataLoaded;
}

auto CPythonPlayerSettingsModule::IsInitDataLoaded() -> bool
{
    return s_bInitDataLoaded;
}

auto CPythonPlayerSettingsModule::LoadInitData() -> void
{
    while (!ProcessInitData(1))
        PumpStartupMessages();
}

auto CPythonPlayerSettingsModule::ProcessStartupLoadStep(const size_t maxRacesPerStep) -> bool
{
    // Open is ready when intro races + select + NPC are done.
    // Full game race motions continue on login/loading frames (no Not Responding at click).
    if (s_bSelectDataLoaded && s_bPreloadNPCDone && s_bInitDataLoaded)
        return true;

    if (!s_bInitEffectsDone)
    {
        STARTUP_LOG("StartupLoadStep: RegisterEffect (init effects)");
        const DWORD t0 = GetTickCount();
        CPythonPlayer::Instance().RegisterEffect(
            CPythonPlayer::EFFECT_PICK,
            "d:/ymir work/effect/etc/click/click.mse",
            true
        );

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_BLOOD_EFFECT)
        CPythonPlayer::Instance().RegisterEffect(CPythonPlayer::EFFECT_BLOOD, "d:/ymir work/zone/plechi_env/halloween/effects/blood.mse", true);
        CPythonPlayer::Instance().RegisterEffect(CPythonPlayer::EFFECT_BLOOD2, "d:/ymir work/zone/plechi_env/halloween/effects/bloodjtx.mse", true);
        CPythonPlayer::Instance().RegisterEffect(CPythonPlayer::EFFECT_BLOODICE, "d:/ymir work/zone/plechi_env/halloween/effects/bloodIce/blood.mse", true);
        CPythonPlayer::Instance().RegisterEffect(CPythonPlayer::EFFECT_BLOODICE2, "d:/ymir work/zone/plechi_env/halloween/effects/bloodIce/bloodjtx.mse", true);
        CPythonPlayer::Instance().RegisterEffect(CPythonPlayer::EFFECT_BLOODTREE, "d:/ymir work/zone/plechi_env/halloween/effects/bloodTree/blood.mse", true);
        CPythonPlayer::Instance().RegisterEffect(CPythonPlayer::EFFECT_BLOODTREE2, "d:/ymir work/zone/plechi_env/halloween/effects/bloodTree/bloodjtx.mse", true);
#endif
        s_bInitEffectsDone = true;
        STARTUP_LOG("StartupLoadStep: init effects done (+%ums)", GetTickCount() - t0);
        PumpStartupMessages();
        return false;
    }

    if (!s_bSelectDataLoaded)
    {
        STARTUP_LOG("StartupLoadStep: LoadSelectData (introloading) BEGIN");
        const DWORD t0 = GetTickCount();
        LoadSelectData();
        STARTUP_LOG("StartupLoadStep: LoadSelectData DONE (+%ums)", GetTickCount() - t0);
        PumpStartupMessages();
        return false;
    }

    if (!s_bPreloadNPCDone)
    {
        STARTUP_LOG("StartupLoadStep: LoadGameNPC BEGIN");
        const DWORD t0 = GetTickCount();
        __LoadGameNPC();

#ifdef __SKILL_COSTUME__
        CPythonSkillCostume::Instance().LoadSkillCostumeTable("locale/common/skill_costume.txt");
#endif

        s_bPreloadNPCDone = true;
        s_bPreloadStarted = true;
        STARTUP_LOG_METRICS("StartupLoadStep: LoadGameNPC DONE (+%ums)", GetTickCount() - t0);
        PumpStartupMessages();
        return false;
    }

    // Intro-only races for select screen (NOT full game/horse/skill — that was ~1.8s blocking open).
    if (!s_bInitDataLoaded)
    {
        const size_t step = maxRacesPerStep == 0 ? 2 : maxRacesPerStep;
        const DWORD t0 = GetTickCount();
        ProcessInitData(step);
        STARTUP_LOG("StartupLoadStep: INTRO race step (+%ums) initDone=%d",
            GetTickCount() - t0, s_bInitDataLoaded ? 1 : 0);
        PumpStartupMessages();
        if (s_bInitDataLoaded)
        {
            STARTUP_LOG_METRICS("StartupLoadStep: OPEN READY (intro races) — Show/login; game races on login frames");
            return true;
        }
        return false;
    }

    return true;
}

auto CPythonPlayerSettingsModule::LoadSelectData() -> void
{
    if (s_bSelectDataLoaded)
        return;

    LoadLibraryIfNeeded();
    s_bSelectDataLoaded = true;

    PyObject_CallObject(PyObject_GetAttrString(PyImport_ImportModule("introloading"), "__main__"), nullptr);
    PumpStartupMessages();
}

auto CPythonPlayerSettingsModule::BeginPreloadGameData() -> void
{
    if (s_bGameDataLoaded || s_bPreloadStarted)
        return;

    // Nu bloca pe LoadInitData sync aici - se face incremental pe login.
    if (!s_bInitDataLoaded)
        ProcessInitData(1);

    LoadLibraryIfNeeded();
    s_bPreloadStarted = true;
    s_bPreloadNPCDone = false;
    s_preloadRaceIndex = 0;
}

auto CPythonPlayerSettingsModule::ProcessPreloadGameData(const size_t maxRacesPerStep, const bool bPumpMessages) -> bool
{
    if (s_bGameDataLoaded)
        return true;

    // Intai termina intro races (necesare pe select), incremental.
    if (!s_bInitDataLoaded)
    {
        ProcessInitData(1);
        return false;
    }

    if (!s_bPreloadStarted)
        return false;

#ifdef ENABLE_FIX_MOBS_LAG
    // Skip doar pe preload incremental (background). EnsureGameDataLoaded()
    // trece maxRacesPerStep mare si trebuie sa poata termina sync.
    // Worker during SetGamePhase uses maxRacesPerStep>=2 so it is not paused by grace.
    if (maxRacesPerStep <= 1 && CPythonApplication::Instance().IsInMapTransitionGracePeriod())
        return false;
#endif

    if (!s_bPreloadNPCDone)
    {
        __LoadGameNPC();

#ifdef __SKILL_COSTUME__
        CPythonSkillCostume::Instance().LoadSkillCostumeTable("locale/common/skill_costume.txt");
#endif

        s_bPreloadNPCDone = true;
        return false;
    }

    if (!s_bPriorityRacePreloaded)
    {
        s_bPriorityRacePreloaded = true;
        const DWORD priorityRace = GetDirectEnterRaceIndex();
        if (priorityRace != DWORD(-1) && !IsRacePreloaded(priorityRace))
        {
            if (__LoadRaceGameData(priorityRace))
                MarkRacePreloaded(priorityRace);
        }
        // Un singur race greu pe frame - nu incarca restul in acelasi step.
        return false;
    }

    const size_t stepLimit = maxRacesPerStep == 0 ? 1 : maxRacesPerStep;
    auto racesLoadedThisStep = size_t{0};
    while (s_preloadRaceIndex < m_vecRaceData.size() && racesLoadedThisStep < stepLimit)
    {
        if (!IsRacePreloaded(s_preloadRaceIndex))
        {
            if (__LoadRaceGameData(static_cast<DWORD>(s_preloadRaceIndex)))
                MarkRacePreloaded(s_preloadRaceIndex);
            ++racesLoadedThisStep;
            if (bPumpMessages)
                PumpStartupMessages();
        }

        ++s_preloadRaceIndex;
    }

    if (s_preloadRaceIndex >= m_vecRaceData.size())
    {
        FinishPreloadGrannyFiles();
        s_bGameDataLoaded = true;
    }

    return s_bGameDataLoaded;
}

auto CPythonPlayerSettingsModule::IsGameDataLoaded() -> bool
{
    return s_bGameDataLoaded;
}

auto CPythonPlayerSettingsModule::EnsureGameDataLoaded() -> void
{
    if (s_bGameDataLoaded)
        return;

    BeginPreloadGameData();

    while (!ProcessPreloadGameData(1))
        PumpStartupMessages();
}

auto CPythonPlayerSettingsModule::EnsureRaceGameDataLoaded(const DWORD dwRaceIndex) -> void
{
    if (dwRaceIndex >= m_vecRaceData.size())
        return;

    if (IsRacePreloaded(dwRaceIndex))
        return;

    static auto& race_manager = CRaceManager::Instance();
    CRaceData* pRaceData = nullptr;

    // Select / early login: intro races load incrementally. If this race is not
    // created yet, load full data (intro + game) so SetRace/PushOnceMotion never
    // see a null CRaceData.
    if (!race_manager.GetRaceDataPointer(dwRaceIndex, &pRaceData) || !pRaceData)
    {
        __LoadRaceFullData(dwRaceIndex);
        return;
    }

#if !defined(ENABLE_CLIENT_OPTIMIZATION)
    LoadInitData();
#endif

    if (__LoadRaceGameData(dwRaceIndex))
        MarkRacePreloaded(dwRaceIndex);
}

auto CPythonPlayerSettingsModule::LoadGameData() -> void
{
    EnsureGameDataLoaded();
}

auto CPythonPlayerSettingsModule::Load() -> void
{
#if defined(ENABLE_CLIENT_OPTIMIZATION)
    while (!ProcessStartupLoadStep(1))
        PumpStartupMessages();
#else
    LoadInitData();
    LoadSelectData();
    EnsureGameDataLoaded();
#endif
}

auto CPythonPlayerSettingsModule::IsVisibleInstance(uint32_t dwVID, const uint8_t bType, const uint32_t dwVnum, const uint32_t dwDistance) -> bool
{
    static constexpr auto SHOP_VIEW_DISTANCE = 1200;
    static constexpr auto PET_VIEW_DISTANCE = 2500;
    static constexpr auto MOUNT_VIEW_DISTANCE = 2500;

    if ((dwVnum >= 30000 && dwVnum <= 30009) && dwDistance > SHOP_VIEW_DISTANCE)
    {
        return true;
    }

    // if ((bType == CActorInstance::TYPE_PET_PAY || bType == CActorInstance::TYPE_PET) && dwDistance > PET_VIEW_DISTANCE)
    //     return true;
    //
    // if ((bType == CActorInstance::TYPE_HORSE || (dwVnum >= 20029 && dwVnum <= 21220)) && dwDistance > MOUNT_VIEW_DISTANCE)
    //     return true;

    return false;
}

auto appRegisterSkill(PyObject* poSelf, PyObject* poArgs)
{
    uint8_t bRaceIndex = 0, bSkillGroupIndex = 0, bEmpireIndex = 0;
    if (!PyTuple_GetByte(poArgs, 0, &bRaceIndex)
        || !PyTuple_GetByte(poArgs, 1, &bSkillGroupIndex)
        || !PyTuple_GetByte(poArgs, 2, &bEmpireIndex))
    {
        return Py_BuildException();
    }

    RegisterSkill(bRaceIndex, bSkillGroupIndex, bEmpireIndex);
	
#ifdef __BUFFI_SUPPORT__
	for(BYTE j=0;j<4;++j)
		CPythonPlayer::Instance().SetSkill(16 + j, 164 + j);
#endif

    return Py_BuildNone();
}

PyObject * appGetEmotionPath(PyObject* poSelf, PyObject* poArgs)
{
    const auto & poList = PyList_New(0);
    for (const auto & it : m_vecRaceData)
    {
        PyList_Append(poList, PyString_FromString(it.stFolderName.c_str()));
    }

    return poList;
}

void TraceErrorHandler(const char* c_szFormat)
{
    TraceError(c_szFormat);
}

void initPlayerSettingsModule()
{
    auto* pkPlayer      = &CPythonPlayer::Instance();
    auto* pkItem        = &CPythonItem::Instance();
    auto* pkFlying      = &CFlyingManager::Instance();
    auto* pkNetStream   = &CPythonNetworkStream::Instance();
    auto* pkResource    = &CResourceManager::Instance();
    auto* pkRaceManager = &CRaceManager::Instance();

    PythonPlayerSettingsModuleLibRegisterFunctions(
        // 1) Use sound
        [pkItem](const DWORD eItemType, const std::string& c_rstFileName)
        {
            pkItem->SetUseSoundFileName(eItemType, c_rstFileName);
        },

        // 2) Drop sound
        [pkItem](const DWORD eItemType, const std::string& c_rstFileName)
        {
            pkItem->SetDropSoundFileName(eItemType, c_rstFileName);
        },

        // 3) Fly data
        [pkFlying](const DWORD dwIndex, const BYTE byType, const char* c_szFileName)
        {
            pkFlying->RegisterIndexedFlyData(dwIndex, byType, c_szFileName);
        },

        // 4) Emoticon string
        [pkNetStream](const char* pcEmoticonString)
        {
            pkNetStream->RegisterEmoticonString(pcEmoticonString);
        },

        // 5) Skill slot -> skill index
        [pkPlayer](const DWORD dwSlotIndex, const DWORD dwSkillIndex)
        {
            pkPlayer->SetSkill(dwSlotIndex, dwSkillIndex);
        },

        // 6) Player effect register – CPythonPlayer::RegisterEffect (3 parametri)
        [pkPlayer](const DWORD dwEID, const char * c_szEftFileName, bool isCache)
        {
            pkPlayer->RegisterEffect(dwEID, c_szEftFileName, isCache);
        },

        // 7) Load motion
        [pkResource](const std::string& stMotionFileName)
        {
            pkResource->LoadMotionFile(stMotionFileName);
        },

        // 8) Race name
        [pkRaceManager](const DWORD dwRaceIndex, const char* c_szName)
        {
            pkRaceManager->RegisterRaceName(dwRaceIndex, c_szName);
        },

        // 9) Race src name
        [pkRaceManager](const char* c_szName, const char* c_szSrcName)
        {
            pkRaceManager->RegisterRaceSrcName(c_szName, c_szSrcName);
        },

        // 10) Dust gap
        CInstanceBase::SetDustGap,

        // 11) Horse dust gap
        CInstanceBase::SetHorseDustGap,

        // 12) Effect register – wrapper pe CInstanceBase::RegisterEffect
        [](UINT eEftType, const char* c_szEftAttachBone, const char* c_szEftName, bool isCache) -> bool
        {
        #ifdef ENABLE_SKILL_COLOR_SYSTEM
            return CInstanceBase::RegisterEffect(
                eEftType,
                c_szEftAttachBone,
                c_szEftName,
                isCache,
                nullptr
            );
        #else
            return CInstanceBase::RegisterEffect(
                eEftType,
                c_szEftAttachBone,
                c_szEftName,
                isCache
            );
        #endif
        },

        // 13) Trace error handler
        TraceErrorHandler
    );

    PythonPlayerSettingsModuleLibRegisterVariables(
        m_vecPassiveGuildSkillIndex,
        m_vecActiveGuildSkillIndex,
        m_vecSkillIndex,
        m_vecHorse,
        m_vecSkillFileName,
        m_vecEffects,
        m_vecEmoticons,
        m_vecRaceData,
        m_vecUseSoundFileName,
        m_vecDropSoundFileName,
        m_vecFlyEffects,
        c_iSkillIndex_Language1
    );

    static struct PyMethodDef s_methods[] =
    {
        {
            "RegisterSkill",
            appRegisterSkill,
            METH_VARARGS
        },
        {
            nullptr,
            nullptr,
            0
        },
    };

    Py_InitModule("playerLoad", s_methods);
}

