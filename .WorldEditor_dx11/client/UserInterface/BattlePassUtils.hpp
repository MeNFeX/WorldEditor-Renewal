#pragma once

#ifdef ENABLE_BATTLEPASS

enum EBattlePassMissions : uint8_t
{
    MISSION_NONE,
    MISSION_REACH_LEVEL,
    MISSION_COLLECT_GOLD,
    MISSION_COLLECT_EXP,
    MISSION_KILL_PLAYER,
    MISSION_KILL_MOB,
    MISSION_CATCH_FISH,
    MISSION_MINE,
    MISSION_SEND_SHOUT_MESSAGE,
    MISSION_UPGRADE_OBJECT,
    MISSION_USE_ITEM,
    MISSION_COMPLETE_DUNGEON,
    MISSION_BATTLEPASS_MAX,
};


struct BattlePassInfo
{
    uint8_t id;
    long long start_date;
    long long end_date;
    long long GetRemainingTime() const { return static_cast<long long>(std::difftime(end_date, start_date)); }
};

struct BattlePassEventConfig
{
    uint32_t id = 0;
    long long start_date = 0;
    long long end_date = 0;
};

    #define ENUM_ENTRY(enum_val)                                                                                       \
        {                                                                                                              \
            #enum_val, enum_val                                                                                        \
        }

inline int32_t GetBattlePassMissionIndex(const std::string& mission_text)
{
    static std::unordered_map<std::string, uint8_t> mission_index_map = {
        ENUM_ENTRY(MISSION_NONE),           ENUM_ENTRY(MISSION_REACH_LEVEL), ENUM_ENTRY(MISSION_COLLECT_GOLD),
        ENUM_ENTRY(MISSION_COLLECT_EXP),    ENUM_ENTRY(MISSION_KILL_PLAYER), ENUM_ENTRY(MISSION_KILL_MOB),
        ENUM_ENTRY(MISSION_CATCH_FISH),     ENUM_ENTRY(MISSION_MINE),        ENUM_ENTRY(MISSION_SEND_SHOUT_MESSAGE),
        ENUM_ENTRY(MISSION_UPGRADE_OBJECT), ENUM_ENTRY(MISSION_USE_ITEM),    ENUM_ENTRY(MISSION_COMPLETE_DUNGEON),
        ENUM_ENTRY(MISSION_BATTLEPASS_MAX)};

    auto it = mission_index_map.find(mission_text);

    if (it != mission_index_map.end())
        return it->second;

    return -1;
}

struct BattlePassMission
{
    int32_t mission_type;
    uint32_t target_object;
    uint64_t target_count;
    uint32_t exp_reward;
    uint16_t min_level;
    uint16_t max_level;
    bool is_event_mission;

    BattlePassMission(int32_t type, uint32_t object, uint64_t count, uint32_t reward, uint16_t level_min,
                      uint16_t level_max, bool event_mission = false)

        : mission_type(type)
        , target_object(object)
        , target_count(count)
        , exp_reward(reward)
        , min_level(level_min)
        , max_level(level_max)
        , is_event_mission(event_mission)
    {
    }
};
struct TierInfo
{
    uint32_t needed_exp;
    uint32_t reward_vnum;
    uint32_t reward_count;
    uint32_t reward_vnum_premium;
    uint32_t reward_premium_count;
    uint32_t reward_vnum_event;
    uint32_t reward_event_count;

    TierInfo(uint32_t exp, uint32_t vnum, uint32_t count, uint32_t vnum_premium, uint32_t premium_count,
             uint32_t vnum_event = 0, uint32_t event_count = 0)
        : needed_exp(exp)
        , reward_vnum(vnum)
        , reward_count(count)
        , reward_vnum_premium(vnum_premium)
        , reward_premium_count(premium_count)
        , reward_vnum_event(vnum_event)
        , reward_event_count(event_count)
    {
    }
};

inline namespace net_battlepass
{
#pragma pack(1)
struct packet_battlepass
{
    uint8_t header;
    uint16_t size;
    uint8_t subheader;
};

struct packet_battlepass_info
{
    uint32_t tier_count;
    uint32_t mission_count;
};

struct BattlePassCharacterInfo
{
    uint32_t current_level = 0;
    uint32_t current_exp = 0;
    bool premium_status = false;
    uint8_t event_active = 0;
    uint8_t event_unlocked = 0;
    uint32_t event_end_time = 0;
};

struct BattlePassCharacterMissionInfo
{
    uint32_t mission_index;
    uint32_t progress;
    bool completed;
    bool collected;
};

struct BattlePassCharacterTierInfo
{
    uint16_t mission_index;
    bool reward_collected;
    bool reward_premium_collected;
    bool reward_event_collected;
};
#pragma pack()

enum BattlePassPacket
{
    HEADER_GC_BATTLEPASS = 173
};

enum BattlePassSubPackets
{
    SUBHEADER_SEND_CHARACTER_DATA,            // tier level, tier exp, premium status etc
    SUBHEADER_SEND_CHARACTER_PROGRESS_UPDATE, // tier level, tier exp, premium status etc
    SUBHEADER_SEND_MISSION_PROGRESS_UPDATE,   // updating progess of a mission
    SUBHEADER_SEND_REWARD_UPDATE,             // updating progess of a rewards
};

enum BattlePassCommand
{
    REQUEST_CURRENT_PROGRESS_DATA = 1,
    REDEEM_MISSION_REWARD,
    REDEEM_MISSION_EXP,
};

enum BattlePassRewardTrack
{
    REWARD_TRACK_FREE = 0,
    REWARD_TRACK_PREMIUM = 1,
    REWARD_TRACK_EVENT = 2,
};

} // namespace net_battlepass
#endif
