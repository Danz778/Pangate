/*
 * This file is part of mod_rndbot_sync for the Legends of Azeroth Pandaria
 * Project (MoP 5.4.8).
 *
 * Ported from Yuof/mod-rndbot-sync (AGPL-3.0), itself derived from
 * mod-player-bot-level-brackets.
 *
 * Differences from upstream, required by this core:
 *  - Configuration is read from worldserver.conf (RndBotSync.* keys). The
 *    module ships no conf file of its own.
 *  - PlayerbotFactory is BotFactory here; level changes go through
 *    BotFactory::Randomize, which re-rolls gear/spec at the new level.
 *  - Arena teams do not exist in 5.4.8 (ArenaTeamMgr was removed), so the
 *    arena-team exclusion is gone.
 *  - sPlayerbotAIConfig is a pointer, its members are lowerCamelCase, and
 *    there is no runtime-configurable gear-score cap: the item-level cap is
 *    applied by handing it to BotFactory when this module randomizes a bot.
 *  - Playerbots level brackets (RandomBotBacketManager) are the fork's own
 *    re-levelling system; while they are enabled this module stands down.
 */

#include "mod_rndbot_sync.h"
#include "ScriptMgr.h"
#include "Log.h"
#include "Config.h"
#include "Chat.h"
#include "Player.h"
#include "WorldSession.h"
#include "World.h"
#include "ObjectAccessor.h"
#include "DatabaseEnv.h"
#include "QueryResult.h"
#include "Random.h"

// mod-playerbots
#include "PlayerbotAI.h"
#include "PlayerbotMgr.h"
#include "RandomPlayerbotMgr.h"
#include "PlayerbotAIConfig.h"
#include "BotFactory.h"

#include "Bag.h"
#include "Item.h"
#include "ItemPrototype.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

using namespace Trinity::ChatCommands;

// ---- Configuration (worldserver.conf, RndBotSync.*) ---------------------------
static bool     g_Enabled = true;
static uint32   g_CheckFrequency = 300;             // seconds; 0 = events only
static uint32   g_TargetPercent = 30;               // % of eligible bots in band
static uint32   g_TargetBand = 3;                   // +/- levels around target
static uint32   g_ProcessLimit = 5;                 // max adjustments per pass; 0 = all
static bool     g_AllowDownleveling = true;
static bool     g_IgnoreGuildBotsWithRealPlayers = true;
static bool     g_IgnoreFriendListed = true;
static bool     g_IgnoreGroupedBots = true;
static std::vector<std::string> g_ExcludeBotNames;
static uint32   g_GuildCacheRefreshFrequency = 600;
static bool     g_DkProgressionEnabled = false;
static uint32   g_DkRequiredState = 13;
static bool     g_IlvlSyncEnabled = false;
static bool     g_OverrideBrackets = false;
static bool     g_FullDebug = false;
static bool     g_LiteDebug = false;

// Pulled from mod-playerbots configuration.
static uint32   g_RandomBotMinLevel = 1;
static uint32   g_RandomBotMaxLevel = 90;
static std::string g_RandomBotAccountPrefix = "rndbot";

static void LoadConfig()
{
    g_Enabled = sConfigMgr->GetBoolDefault("RndBotSync.Enabled", false);
    g_CheckFrequency = uint32(sConfigMgr->GetIntDefault("RndBotSync.CheckFrequency", 300));
    g_TargetPercent = uint32(sConfigMgr->GetIntDefault("RndBotSync.TargetPercent", 30));
    g_TargetBand = uint32(sConfigMgr->GetIntDefault("RndBotSync.TargetBand", 3));
    g_ProcessLimit = uint32(sConfigMgr->GetIntDefault("RndBotSync.ProcessLimit", 5));
    g_AllowDownleveling = sConfigMgr->GetBoolDefault("RndBotSync.AllowDownleveling", true);
    g_IgnoreGuildBotsWithRealPlayers = sConfigMgr->GetBoolDefault("RndBotSync.IgnoreGuildBotsWithRealPlayers", true);
    g_IgnoreFriendListed = sConfigMgr->GetBoolDefault("RndBotSync.IgnoreFriendListed", true);
    g_IgnoreGroupedBots = sConfigMgr->GetBoolDefault("RndBotSync.IgnoreGroupedBots", true);
    g_GuildCacheRefreshFrequency = uint32(sConfigMgr->GetIntDefault("RndBotSync.GuildCacheRefreshFrequency", 600));
    g_DkProgressionEnabled = sConfigMgr->GetBoolDefault("RndBotSync.DeathKnightProgression.Enabled", false);
    g_DkRequiredState = uint32(sConfigMgr->GetIntDefault("RndBotSync.DeathKnightProgression.RequiredState", 13));
    g_IlvlSyncEnabled = sConfigMgr->GetBoolDefault("RndBotSync.IlvlSync.Enabled", false);
    g_OverrideBrackets = sConfigMgr->GetBoolDefault("RndBotSync.OverridePlayerbotsBrackets", false);
    g_FullDebug = sConfigMgr->GetBoolDefault("RndBotSync.FullDebugMode", false);
    g_LiteDebug = sConfigMgr->GetBoolDefault("RndBotSync.LiteDebugMode", false);

    g_RandomBotMinLevel = uint32(sConfigMgr->GetIntDefault("AiPlayerbot.RandomBotMinLevel", 1));
    g_RandomBotMaxLevel = uint32(sConfigMgr->GetIntDefault("AiPlayerbot.RandomBotMaxLevel", 90));
    g_RandomBotAccountPrefix = sConfigMgr->GetStringDefault("AiPlayerbot.RandomBotAccountPrefix", "rndbot");

    if (g_RandomBotMinLevel < 1)
    {
        g_RandomBotMinLevel = 1;
    }
    if (g_RandomBotMaxLevel < g_RandomBotMinLevel)
    {
        g_RandomBotMaxLevel = g_RandomBotMinLevel;
    }

    // Playerbots' own bracket manager re-levels random bots every few seconds.
    // Running both means two systems fighting over the same levels, so stand
    // down while "AiPlayerbot.DisableRandomLevels = 0" keeps it alive.
    if (g_Enabled && !sConfigMgr->GetBoolDefault("AiPlayerbot.DisableRandomLevels", false))
    {
        if (g_OverrideBrackets)
        {
            sPlayerbotAIConfig->disableRandomLevels = true;
            TC_LOG_INFO("server.loading",
                        "[RndBotSync] Overriding the playerbots level bracket manager for this session "
                        "(RndBotSync.OverridePlayerbotsBrackets = 1).");
        }
        else
        {
            TC_LOG_ERROR("server.loading",
                         "[RndBotSync] Disabled: AiPlayerbot.DisableRandomLevels = 0, so the playerbots level "
                         "bracket manager owns bot levels. Set it to 1 (or RndBotSync.OverridePlayerbotsBrackets "
                         "= 1) to hand level control to this module.");
            g_Enabled = false;
        }
    }

    std::string excludeNames = sConfigMgr->GetStringDefault("RndBotSync.ExcludeNames", "");
    g_ExcludeBotNames.clear();
    std::istringstream stream(excludeNames);
    std::string name;
    while (std::getline(stream, name, ','))
    {
        name.erase(std::remove_if(name.begin(), name.end(), [](char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }),
                   name.end());
        if (!name.empty())
        {
            std::transform(name.begin(), name.end(), name.begin(),
                           [](char c) { return char(std::tolower(static_cast<unsigned char>(c))); });
            g_ExcludeBotNames.push_back(name);
        }
    }
}

// ---- Identity ----------------------------------------------------------------
static bool IsPlayerRandomBot(Player* player)
{
    return player && sRandomPlayerbotMgr->IsRandomBot(player);
}

// A human player: neither a random bot nor any other player-owned bot (alt
// bots have a PlayerbotAI registered, random bots are flagged by the manager).
static bool IsHumanPlayer(Player* player)
{
    return player && player->GetSession() && !IsPlayerRandomBot(player) &&
           !sPlayerbotsMgr->GetPlayerbotAI(player);
}

// ---- Exclusions --------------------------------------------------------------
static std::vector<uint64> g_SocialFriendsList;

static void LoadSocialFriendList()
{
    g_SocialFriendsList.clear();
    QueryResult result = CharacterDatabase.Query("SELECT friend FROM character_social WHERE flags = 1");
    if (!result)
    {
        return;
    }
    do
    {
        g_SocialFriendsList.push_back(result->Fetch()[0].GetUInt64());
    } while (result->NextRow());
}

static bool BotInFriendList(Player* bot)
{
    if (!bot)
    {
        return false;
    }
    uint64 raw = bot->GetGUID().GetRawValue();
    return std::find(g_SocialFriendsList.begin(), g_SocialFriendsList.end(), raw) != g_SocialFriendsList.end();
}

static bool BotNameExcluded(Player* bot)
{
    if (g_ExcludeBotNames.empty() || !bot)
    {
        return false;
    }
    std::string name = bot->GetName();
    std::transform(name.begin(), name.end(), name.begin(),
                   [](char c) { return char(std::tolower(static_cast<unsigned char>(c))); });
    return std::find(g_ExcludeBotNames.begin(), g_ExcludeBotNames.end(), name) != g_ExcludeBotNames.end();
}

// ---- Real-player accounts / guild cache --------------------------------------
static std::unordered_set<uint32> g_RealPlayerGuildIds;

static bool GetRealPlayerAccountIds(std::string& accountIdsOut)
{
    accountIdsOut.clear();
    if (g_RandomBotAccountPrefix.empty())
    {
        TC_LOG_WARN("server.loading", "[RndBotSync] AiPlayerbot.RandomBotAccountPrefix is empty; cannot identify real accounts.");
        return false;
    }

    // The prefix goes into a SQL literal; keep it to safe characters so a bad
    // configuration cannot inject anything.
    std::string prefix = g_RandomBotAccountPrefix;
    prefix.erase(std::remove_if(prefix.begin(), prefix.end(),
                                [](char c) { return std::isalnum(static_cast<unsigned char>(c)) == 0 && c != '_' && c != '-'; }),
                 prefix.end());
    if (prefix.empty())
    {
        TC_LOG_WARN("server.loading", "[RndBotSync] AiPlayerbot.RandomBotAccountPrefix has no usable characters; skipping.");
        return false;
    }

    uint32 prefixLength = uint32(prefix.size());

    QueryResult result = LoginDatabase.PQuery("SELECT id FROM account WHERE LEFT(username, {}) <> '{}'", prefixLength, prefix);
    if (!result)
    {
        return false;
    }
    do
    {
        if (!accountIdsOut.empty())
        {
            accountIdsOut += ',';
        }
        accountIdsOut += std::to_string(result->Fetch()[0].GetUInt32());
    } while (result->NextRow());

    return !accountIdsOut.empty();
}

static void RefreshRealPlayerGuildCache()
{
    g_RealPlayerGuildIds.clear();

    std::string accountIds;
    if (!GetRealPlayerAccountIds(accountIds))
    {
        return;
    }

    QueryResult result = CharacterDatabase.PQuery(
        "SELECT DISTINCT gm.guildid FROM guild_member gm "
        "JOIN characters c ON c.guid = gm.guid WHERE c.account IN ({})",
        accountIds);
    if (!result)
    {
        return;
    }
    do
    {
        g_RealPlayerGuildIds.insert(result->Fetch()[0].GetUInt32());
    } while (result->NextRow());

    if (g_FullDebug || g_LiteDebug)
    {
        TC_LOG_INFO("server.loading", "[RndBotSync] Real-player guild cache: %u guild(s).", uint32(g_RealPlayerGuildIds.size()));
    }
}

static bool BotInRealPlayerGuild(Player* bot)
{
    if (!bot)
    {
        return false;
    }
    uint32 guildId = bot->GetGuildId();
    return guildId != 0 && g_RealPlayerGuildIds.count(guildId) > 0;
}

// ---- Death Knight progression gate ------------------------------------------
static bool g_DkUnlocked = false;

static void EvaluateDeathKnightGate()
{
    if (!g_DkProgressionEnabled)
    {
        return; // Leave the playerbots setting alone.
    }

    if (g_DkUnlocked)
    {
        sPlayerbotAIConfig->disableDeathKnightLogin = false;
        return;
    }

    std::string accountIds;
    if (!GetRealPlayerAccountIds(accountIds))
    {
        sPlayerbotAIConfig->disableDeathKnightLogin = true;
        return;
    }

    uint32 requiredQuest = 66000 + g_DkRequiredState;
    QueryResult result = CharacterDatabase.PQuery(
        "SELECT 1 FROM character_queststatus_rewarded qr "
        "JOIN characters c ON c.guid = qr.guid "
        "WHERE qr.quest = {} AND c.account IN ({}) LIMIT 1",
        requiredQuest, accountIds);

    if (result)
    {
        g_DkUnlocked = true;
        sPlayerbotAIConfig->disableDeathKnightLogin = false;
        if (g_FullDebug || g_LiteDebug)
        {
            TC_LOG_INFO("server.loading", "[RndBotSync] DK gate met (state %u); Death Knight bots unlocked.", g_DkRequiredState);
        }
    }
    else
    {
        sPlayerbotAIConfig->disableDeathKnightLogin = true;
        if (g_FullDebug)
        {
            TC_LOG_INFO("server.loading", "[RndBotSync] DK gate not met (state %u); Death Knight bots blocked.", g_DkRequiredState);
        }
    }
}

static bool IsBotExcluded(Player* bot)
{
    if (g_IgnoreGuildBotsWithRealPlayers && BotInRealPlayerGuild(bot))
    {
        return true;
    }
    if (g_IgnoreFriendListed && BotInFriendList(bot))
    {
        return true;
    }
    if (g_IgnoreGroupedBots && bot && bot->GetGroup())
    {
        return true;
    }
    return BotNameExcluded(bot);
}

// ---- Item level sync ---------------------------------------------------------
static uint32 GetBestOwnedItemLevel(Player* player)
{
    if (!player)
    {
        return 0;
    }

    uint32 bestPerSlot[EQUIPMENT_SLOT_END] = { 0 };

    auto consider = [&](Item* item)
    {
        if (!item)
        {
            return;
        }
        ItemTemplate const* proto = item->GetTemplate();
        if (!proto)
        {
            return;
        }
        if (proto->Class != ITEM_CLASS_WEAPON && proto->Class != ITEM_CLASS_ARMOR)
        {
            return;
        }
        uint8 slot = player->FindEquipSlot(proto, NULL_SLOT, true);
        if (slot >= EQUIPMENT_SLOT_END)
        {
            return;
        }
        if (proto->ItemLevel > bestPerSlot[slot])
        {
            bestPerSlot[slot] = proto->ItemLevel;
        }
    };

    for (uint8 slot = EQUIPMENT_SLOT_START; slot < EQUIPMENT_SLOT_END; ++slot)
    {
        consider(player->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));
    }
    for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
    {
        consider(player->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));
    }
    for (uint8 bag = INVENTORY_SLOT_BAG_START; bag < INVENTORY_SLOT_BAG_END; ++bag)
    {
        Bag* pBag = player->GetBagByPos(bag);
        if (!pBag)
        {
            continue;
        }
        for (uint32 j = 0; j < pBag->GetBagSize(); ++j)
        {
            consider(player->GetItemByPos(bag, static_cast<uint8>(j)));
        }
    }

    uint32 sum = 0;
    uint32 count = 0;
    for (uint8 slot = 0; slot < EQUIPMENT_SLOT_END; ++slot)
    {
        if (bestPerSlot[slot] > 0)
        {
            sum += bestPerSlot[slot];
            ++count;
        }
    }
    return count ? sum / count : 0;
}

// Gear-score cap for BotFactory, derived from the target player's best owned
// item level. Returns 0 (unlimited / playerbots default) when disabled.
static uint32 GetGearScoreCap(Player* targetPlayer)
{
    if (!g_IlvlSyncEnabled || !targetPlayer)
    {
        return 0;
    }

    uint32 ilvl = GetBestOwnedItemLevel(targetPlayer);
    if (ilvl == 0)
    {
        return 0;
    }

    // Leveling gear of every quality sits at ilvl = required level + 5; floor
    // the cap at what a bot at the band ceiling needs so bots are not starved
    // into whites.
    uint32 capFloor = uint32(targetPlayer->GetLevel() + g_TargetBand) + 5;
    return std::max(capFloor, ilvl);
}

// ---- Adjustment pass ---------------------------------------------------------
static bool IsBotSafeToAdjust(Player* bot)
{
    if (!bot->IsAlive() || bot->IsInCombat())
    {
        return false;
    }
    if (bot->InBattleground() || bot->InArena() || bot->inRandomLfgDungeon() || bot->InBattlegroundQueue())
    {
        return false;
    }
    if (bot->IsInFlight())
    {
        return false;
    }
    return true;
}

// Re-levels one bot and re-rolls gear/spec at the new level. Death Knights are
// floored at the heroic start level. Returns false when nothing was changed.
static bool SetBotLevelInRange(Player* bot, int lower, int upper, uint32 gearScoreCap)
{
    if (!bot || !bot->IsInWorld() || !bot->GetSession())
    {
        return false;
    }
    if (!IsBotSafeToAdjust(bot))
    {
        return false;
    }

    if (bot->GetClass() == CLASS_DEATH_KNIGHT)
    {
        int const dkMinLevel = int(sWorld->getIntConfig(CONFIG_START_HEROIC_PLAYER_LEVEL));
        if (upper < dkMinLevel)
        {
            return false;
        }
        if (lower < dkMinLevel)
        {
            lower = dkMinLevel;
        }
    }
    if (lower > upper)
    {
        return false;
    }
    if (upper > int(g_RandomBotMaxLevel))
    {
        upper = int(g_RandomBotMaxLevel);
    }
    if (lower > upper)
    {
        return false;
    }

    uint8 newLevel = uint8(urand(uint32(lower), uint32(upper)));

    if (bot->IsMounted())
    {
        bot->Dismount();
    }

    // BotFactory keeps the playerbots configured quality/score limits; when the
    // item level sync is on, hand it the derived gear-score cap instead.
    uint32 quality = uint32(sConfigMgr->GetIntDefault("AiPlayerbot.RandomGearQualityLimit", 3));
    uint32 configuredScore = uint32(sConfigMgr->GetIntDefault("AiPlayerbot.RandomGearScoreLimit", 0));
    uint32 scoreLimit = gearScoreCap ? gearScoreCap : configuredScore;
    uint32 scoreCap = scoreLimit ? BotFactory::CalcMixedGearScore(scoreLimit, quality) : 0;
    BotFactory factory(bot, newLevel, quality, scoreCap);
    factory.Randomize(false);

    // Persist the new level in the random-bot data store.
    sRandomPlayerbotMgr->SetValue(bot, "level", newLevel);

    if (g_FullDebug)
    {
        TC_LOG_INFO("server.loading", "[RndBotSync] Set bot '%s' to level %u.", bot->GetName().c_str(), uint32(newLevel));
    }
    return true;
}

static void RunAdjustmentPass(bool unlimitedBudget = false)
{
    if (!g_Enabled)
    {
        return;
    }

    int target = -1;
    Player* targetPlayer = nullptr;
    std::vector<Player*> eligible;

    auto const& players = ObjectAccessor::GetPlayers();
    for (auto const& itr : players)
    {
        Player* player = itr.second;
        if (!player || !player->IsInWorld())
        {
            continue;
        }

        if (IsHumanPlayer(player))
        {
            if (int(player->GetLevel()) > target)
            {
                target = int(player->GetLevel());
                targetPlayer = player;
            }
            continue;
        }

        if (!IsPlayerRandomBot(player) || IsBotExcluded(player))
        {
            continue;
        }
        eligible.push_back(player);
    }

    if (target < 0)
    {
        return; // No real player online: freeze.
    }
    if (g_TargetPercent == 0 && !g_AllowDownleveling)
    {
        return; // Level adjustment disabled.
    }
    if (eligible.empty())
    {
        return;
    }

    uint32 const gearScoreCap = GetGearScoreCap(targetPlayer);

    uint32 maxLevel = uint32(sWorld->getIntConfig(CONFIG_MAX_PLAYER_LEVEL));
    int bandLower = target - int(g_TargetBand);
    if (bandLower < int(g_RandomBotMinLevel))
    {
        bandLower = int(g_RandomBotMinLevel);
    }
    int ceiling = target + int(g_TargetBand);
    if (ceiling > int(maxLevel))
    {
        ceiling = int(maxLevel);
    }

    bool const unlimited = unlimitedBudget || (g_ProcessLimit == 0);
    uint32 budget = g_ProcessLimit;
    uint32 downleveled = 0;
    uint32 promoted = 0;

    // ---- Step 1: enforce the ceiling (downlevel bots above it) ----
    if (g_AllowDownleveling)
    {
        std::vector<Player*> aboveCeiling;
        aboveCeiling.reserve(eligible.size());
        for (Player* bot : eligible)
        {
            if (int(bot->GetLevel()) > ceiling)
            {
                aboveCeiling.push_back(bot);
            }
        }
        std::sort(aboveCeiling.begin(), aboveCeiling.end(), [](Player* a, Player* b)
        {
            return a->GetLevel() > b->GetLevel();
        });
        for (Player* bot : aboveCeiling)
        {
            if (!unlimited && budget == 0)
            {
                break;
            }
            int const lower = BotInRealPlayerGuild(bot) ? bandLower : int(g_RandomBotMinLevel);
            if (SetBotLevelInRange(bot, lower, ceiling, gearScoreCap))
            {
                ++downleveled;
                if (!unlimited)
                {
                    --budget;
                }
            }
        }
    }

    // ---- Step 2: concentrate TargetPercent% inside the band (promote up) ----
    if (g_TargetPercent > 0 && (unlimited || budget > 0))
    {
        uint32 desiredNear = uint32(std::lround(g_TargetPercent / 100.0 * double(eligible.size())));

        uint32 currentNear = 0;
        std::vector<Player*> belowBand;
        for (Player* bot : eligible)
        {
            int level = int(bot->GetLevel());
            if (level >= bandLower && level <= ceiling)
            {
                ++currentNear;
            }
            else if (level < bandLower)
            {
                belowBand.push_back(bot);
            }
        }

        if (currentNear < desiredNear)
        {
            uint32 need = desiredNear - currentNear;

            std::sort(belowBand.begin(), belowBand.end(), [](Player* a, Player* b)
            {
                return a->GetLevel() < b->GetLevel();
            });

            for (Player* bot : belowBand)
            {
                if (need == 0 || (!unlimited && budget == 0))
                {
                    break;
                }
                if (SetBotLevelInRange(bot, bandLower, ceiling, gearScoreCap))
                {
                    ++promoted;
                    --need;
                    if (!unlimited)
                    {
                        --budget;
                    }
                }
            }
        }
    }

    if ((g_FullDebug || g_LiteDebug) && (downleveled > 0 || promoted > 0))
    {
        TC_LOG_INFO("server.loading", "[RndBotSync] Target %d band [%d-%d], eligible %u, downleveled %u, promoted %u.",
                    target, bandLower, ceiling, uint32(eligible.size()), downleveled, promoted);
    }
}

static void RefreshCaches()
{
    LoadSocialFriendList();
    RefreshRealPlayerGuildCache();
}

// ---- Scripts -----------------------------------------------------------------
class RndBotSyncWorldScript : public WorldScript
{
public:
    RndBotSyncWorldScript() : WorldScript("RndBotSyncWorldScript"), m_timer(0), m_guildTimer(0) { }

    void OnStartup() override
    {
        LoadConfig();
        if (!g_Enabled)
        {
            TC_LOG_INFO("server.loading", "[RndBotSync] Disabled via configuration.");
            return;
        }
        RefreshCaches();
        EvaluateDeathKnightGate();
        TC_LOG_INFO("server.loading", "[RndBotSync] Loaded. CheckFrequency %us, TargetPercent %u%%, TargetBand +/-%u.",
                    g_CheckFrequency, g_TargetPercent, g_TargetBand);
    }

    void OnUpdate(uint32 diff) override
    {
        if (!g_Enabled)
        {
            return;
        }

        m_guildTimer += diff;
        if (g_GuildCacheRefreshFrequency && m_guildTimer >= g_GuildCacheRefreshFrequency * 1000)
        {
            m_guildTimer = 0;
            RefreshCaches();
            if (g_DkProgressionEnabled && !g_DkUnlocked)
            {
                EvaluateDeathKnightGate();
            }
        }

        if (g_CheckFrequency == 0)
        {
            return; // Events-only mode.
        }
        m_timer += diff;
        if (m_timer >= g_CheckFrequency * 1000)
        {
            m_timer = 0;
            RunAdjustmentPass();
        }
    }

private:
    uint32 m_timer;
    uint32 m_guildTimer;
};

class RndBotSyncPlayerScript : public PlayerScript
{
public:
    RndBotSyncPlayerScript() : PlayerScript("RndBotSyncPlayerScript") { }

    void OnLogin(Player* player) override
    {
        if (!g_Enabled || !IsHumanPlayer(player))
        {
            return;
        }
        if (g_DkProgressionEnabled && !g_DkUnlocked)
        {
            EvaluateDeathKnightGate();
        }
        RunAdjustmentPass();
    }

    void OnLevelChanged(Player* player, uint8 /*oldLevel*/) override
    {
        if (!g_Enabled || !IsHumanPlayer(player))
        {
            return;
        }
        RunAdjustmentPass();
    }
};

class RndBotSyncCommandScript : public CommandScript
{
public:
    RndBotSyncCommandScript() : CommandScript("RndBotSyncCommandScript") { }

    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable rndBotSyncTable =
        {
            { "reload", &HandleReload, rbac::RBAC_PERM_COMMAND_PMON, Console::Yes },
            { "status", &HandleStatus, rbac::RBAC_PERM_COMMAND_PMON, Console::Yes },
            { "resync", &HandleResync, rbac::RBAC_PERM_COMMAND_PMON, Console::Yes }
        };
        static ChatCommandTable commandTable =
        {
            { "rndbotsync", rndBotSyncTable, rbac::RBAC_PERM_COMMAND_PMON, Console::Yes }
        };
        return commandTable;
    }

    static bool HandleReload(ChatHandler* handler, char const* /*args*/)
    {
        LoadConfig();
        RefreshCaches();
        EvaluateDeathKnightGate();
        handler->SendSysMessage("[RndBotSync] Config reloaded.");
        return true;
    }

    static bool HandleStatus(ChatHandler* handler, char const* /*args*/)
    {
        int target = -1;
        Player* targetPlayer = nullptr;

        auto const& players = ObjectAccessor::GetPlayers();
        for (auto const& itr : players)
        {
            Player* player = itr.second;
            if (!player || !player->IsInWorld())
            {
                continue;
            }
            if (IsHumanPlayer(player) && int(player->GetLevel()) > target)
            {
                target = int(player->GetLevel());
                targetPlayer = player;
            }
        }

        handler->PSendSysMessage("[RndBotSync] Enabled: %d, CheckFrequency: %us, ProcessLimit: %u.",
                                 g_Enabled ? 1 : 0, g_CheckFrequency, g_ProcessLimit);

        if (target < 0)
        {
            handler->PSendSysMessage("  Target: none online (frozen).");
        }
        else
        {
            uint32 maxLevel = uint32(sWorld->getIntConfig(CONFIG_MAX_PLAYER_LEVEL));
            int bandLower = std::max(int(g_RandomBotMinLevel), target - int(g_TargetBand));
            int ceiling = std::min(int(maxLevel), target + int(g_TargetBand));

            uint32 eligible = 0, inBand = 0, aboveCeiling = 0, belowBand = 0;
            for (auto const& itr : players)
            {
                Player* bot = itr.second;
                if (!bot || !bot->IsInWorld() || IsHumanPlayer(bot))
                {
                    continue;
                }
                if (!IsPlayerRandomBot(bot) || IsBotExcluded(bot))
                {
                    continue;
                }
                ++eligible;
                int level = int(bot->GetLevel());
                if (level > ceiling)
                {
                    ++aboveCeiling;
                }
                else if (level < bandLower)
                {
                    ++belowBand;
                }
                else
                {
                    ++inBand;
                }
            }
            uint32 desiredNear = uint32(std::lround(g_TargetPercent / 100.0 * double(eligible)));

            handler->PSendSysMessage("  Target: %s (level %d).", targetPlayer->GetName().c_str(), target);
            handler->PSendSysMessage("  Band: [%d-%d], TargetPercent %u -> desired in-band %u.",
                                     bandLower, ceiling, g_TargetPercent, desiredNear);
            handler->PSendSysMessage("  Eligible: %u (in-band %u, above-ceiling %u, below-band %u), AllowDownleveling: %d.",
                                     eligible, inBand, aboveCeiling, belowBand, g_AllowDownleveling ? 1 : 0);
        }

        handler->PSendSysMessage("  IlvlSync: %d, gear cap: %u, target best item level: %u.",
                                 g_IlvlSyncEnabled ? 1 : 0, GetGearScoreCap(targetPlayer),
                                 targetPlayer ? GetBestOwnedItemLevel(targetPlayer) : 0);
        handler->PSendSysMessage("  DK gate: %d, %s (RequiredState %u).",
                                 g_DkProgressionEnabled ? 1 : 0, g_DkUnlocked ? "unlocked" : "locked", g_DkRequiredState);
        return true;
    }

    static bool HandleResync(ChatHandler* handler, char const* /*args*/)
    {
        RefreshCaches();
        EvaluateDeathKnightGate();
        RunAdjustmentPass(true);
        handler->SendSysMessage("[RndBotSync] Forced full resync complete.");
        return true;
    }
};

void AddSC_mod_rndbot_sync()
{
    new RndBotSyncWorldScript();
    new RndBotSyncPlayerScript();
    new RndBotSyncCommandScript();
}
