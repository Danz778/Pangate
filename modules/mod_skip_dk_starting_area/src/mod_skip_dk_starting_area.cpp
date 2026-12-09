// SPDX-License-Identifier: GPL-3.0-or-later
// mod_skip_dk_starting_area
//
// Port of the AzerothCore "Skip Death Knight Starting Area" module to the
// MoP 5.4.8 (TrinityCore based) core.
//
// A newly created Death Knight starts at level 55 inside Acherus (map 609,
// area 4342). On first login the whole Scarlet Enclave prologue is rewarded,
// the character reaches the configured level, receives the starter gear /
// talent quest rewards and is teleported to Stormwind or Orgrimmar, exactly
// where the last breadcrumb quest of the chain ("Where Kings Walk" /
// "Saurfang's Blessing", 13188 / 13189) would send it.
//
// Configuration: skip_dk_module.conf (copy the .dist beside worldserver).
//
// Note: this core refuses to teleport a Death Knight below level 80 off map
// 609 unless it knows Death Gate (50977), so the skip teaches Death Gate
// before moving the character.

#include "Chat.h"
#include "Common.h"
#include "Config.h"
#include "Item.h"
#include "Log.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "QuestDef.h"
#include "ScriptMgr.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "SharedDefines.h"
#include "WorldSession.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
    // Acherus: The Ebon Hold - the Death Knight starting area.
    constexpr uint32 AREA_ACHERUS = 4342;

    constexpr uint32 SPELL_DEATH_GATE = 50977;

    constexpr uint32 ITEM_HEARTHSTONE = 6948;
    constexpr uint32 ITEM_SKY_DARKENER_SHROUD = 38664;
    constexpr uint32 ITEM_SHROUD_OF_THE_NORTH_WIND = 39322;
    constexpr uint32 ITEM_GREATSWORD_OF_THE_EBON_BLADE = 38632;

    // The breadcrumb quests that send a finished Death Knight to the capital.
    constexpr uint32 QUEST_ALLIANCE_CAPITAL = 13188; // Where Kings Walk
    constexpr uint32 QUEST_HORDE_CAPITAL = 13189;    // Saurfang's Blessing

    char const* const SKIP_DK_CONFIG_FILE = "skip_dk_module.conf";

    struct SkipDkConfig
    {
        bool enabled = true;
        bool gmEnabled = false;
        bool announce = true;
        bool trainSpells = true;
        bool resetMoney = true;
        bool optionalGossip = false;
        uint8 level = 58;
        uint32 money = 2000;
        uint32 weaponEnchantment = 3369; // Rune of Cinderglacier
    };

    SkipDkConfig g_config;

    void SendPlayerMessage(Player* player, std::string const& message)
    {
        if (WorldSession* session = player->GetSession())
            ChatHandler(session).SendSysMessage(message.c_str());
    }

    uint32 GetSpecialSurpriseQuest(uint8 race)
    {
        switch (race)
        {
            case RACE_TAUREN:        return 12739;
            case RACE_HUMAN:         return 12742;
            case RACE_NIGHTELF:      return 12743;
            case RACE_DWARF:         return 12744;
            case RACE_GNOME:         return 12745;
            case RACE_DRAENEI:       return 12746;
            case RACE_BLOODELF:      return 12747;
            case RACE_ORC:           return 12748;
            case RACE_TROLL:         return 12749;
            case RACE_UNDEAD_PLAYER: return 12750;
            default:                 return 0;
        }
    }

    std::vector<uint32> BuildStarterQuests(Player* player)
    {
        // Same list as the AzerothCore module: every quest that awards a
        // talent point, a quest item or a class spell.
        std::vector<uint32> quests =
        {
            12593, 12619, 12842, 12848, 12636, 12641, 12657, 12678, 12679,
            12680, 12687, 12698, 12701, 12706, 12716, 12719, 12720, 12722,
            12724, 12725, 12727, 12733
        };

        if (uint32 specialSurprise = GetSpecialSurpriseQuest(player->GetRace()))
            quests.push_back(specialSurprise);

        quests.insert(quests.end(), { 12751, 12754, 12755, 12756, 12757, 12779, 12801, 13165, 13166 });

        quests.push_back(player->GetTeamId() == TEAM_ALLIANCE ? QUEST_ALLIANCE_CAPITAL : QUEST_HORDE_CAPITAL);
        return quests;
    }

    bool HasCompletedSkip(Player* player)
    {
        // 13166 and the capital breadcrumbs are rewarded by the skip and also
        // by a naturally finished prologue. Any of them means there is
        // nothing left to do and prevents a second item / money handout.
        static uint32 const completionQuests[] = { 13165, 13166, QUEST_ALLIANCE_CAPITAL, QUEST_HORDE_CAPITAL };

        for (uint32 questId : completionQuests)
            if (player->IsQuestRewarded(questId))
                return true;

        return false;
    }

    void RewardQuestIfNeeded(Player* player, uint32 questId, std::vector<uint32>& reportedMissing)
    {
        Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
        if (!quest)
        {
            if (std::find(reportedMissing.begin(), reportedMissing.end(), questId) == reportedMissing.end())
            {
                TC_LOG_ERROR("module", "Skip DK: quest %u is missing from the world database.", questId);
                reportedMissing.push_back(questId);
            }
            return;
        }

        if (player->GetQuestStatus(questId) != QUEST_STATUS_NONE)
            return;

        player->AddQuest(quest, nullptr);
        player->RewardQuest(quest, 0, player, false);
    }

    void ApplyWeaponEnchantment(Player* player)
    {
        if (!g_config.weaponEnchantment)
            return;

        for (uint32 itemId : { ITEM_GREATSWORD_OF_THE_EBON_BLADE, 38633u, 38707u })
        {
            Item* item = player->GetItemByEntry(itemId);
            if (!item)
                continue;

            item->SetEnchantment(PERM_ENCHANTMENT_SLOT, g_config.weaponEnchantment, 0, 0, player->GetGUID());
            item->SetState(ITEM_CHANGED, player);
        }
    }

    void HandleSkip(Player* player)
    {
        if (!player || player->GetClass() != CLASS_DEATH_KNIGHT)
            return;

        if (player->GetLevel() > g_config.level || HasCompletedSkip(player))
            return;

        std::vector<uint32> reportedMissing;
        for (uint32 questId : BuildStarterQuests(player))
            RewardQuestIfNeeded(player, questId, reportedMissing);

        // The level-up is done after the quests so quest rewards keep their
        // original value.
        if (player->GetLevel() < g_config.level)
            player->GiveLevel(g_config.level);

        if (g_config.trainSpells)
        {
            // Spells normally taught by the starting quests.
            static uint32 const starterSpells[] =
            {
                49998, // Death Strike (rank 1)
                47528, // Mind Freeze
                46584, // Raise Dead
                45524, // Chains of Ice
                48263, // Frost Presence
                50842, // Pestilence
                53342, // Rune of Spellshattering
                48721, // Blood Boil (rank 1)
                54447  // Rune of Spellbreaking
            };

            for (uint32 spellId : starterSpells)
                player->LearnSpell(spellId, false);
        }

        // Required to leave map 609 through Player::TeleportTo below level 80.
        player->LearnSpell(SPELL_DEATH_GATE, false);

        if (!player->HasItemCount(ITEM_HEARTHSTONE))
            player->AddItem(ITEM_HEARTHSTONE, 1);

        // Alternate rewards of quests 12679 and 12801, as in the original module.
        if (!player->HasItemCount(ITEM_SKY_DARKENER_SHROUD))
            player->AddItem(ITEM_SKY_DARKENER_SHROUD, 1);
        if (!player->HasItemCount(ITEM_SHROUD_OF_THE_NORTH_WIND))
            player->AddItem(ITEM_SHROUD_OF_THE_NORTH_WIND, 1);
        if (!player->HasItemCount(ITEM_GREATSWORD_OF_THE_EBON_BLADE))
            player->AddItem(ITEM_GREATSWORD_OF_THE_EBON_BLADE, 1);

        ApplyWeaponEnchantment(player);

        if (g_config.resetMoney)
            player->SetMoney(g_config.money);

        player->SaveToDB(false);

        bool teleported = false;
        if (player->GetTeamId() == TEAM_ALLIANCE)
        {
            teleported = player->TeleportTo(0, -8833.37f, 628.62f, 94.00f, 1.06f);   // Stormwind
            player->SetHomebind(WorldLocation(0, -8866.55f, 671.39f, 97.90f, 5.27f), 1519);
        }
        else
        {
            teleported = player->TeleportTo(1, 1569.59f, -4397.63f, 7.70f, 0.54f);   // Orgrimmar
            player->SetHomebind(WorldLocation(1, 1637.62f, -4440.22f, 15.78f, 2.42f), 1637);
        }

        if (!teleported)
        {
            TC_LOG_ERROR("module", "Skip DK: failed to teleport %s out of the starting area (Death Gate known: %d).",
                player->GetName().c_str(), player->HasSpell(SPELL_DEATH_GATE) ? 1 : 0);
            SendPlayerMessage(player, "Your starting area was skipped, but the teleport failed. Ask a GM for help.");
        }
        else
        {
            SendPlayerMessage(player, "Your Death Knight starting area has been skipped. Welcome to your faction's capital.");
        }

        TC_LOG_INFO("module", "Skip DK: %s (GUID %u, level %u) skipped the Scarlet Enclave.",
            player->GetName().c_str(), player->GetGUID().GetCounter(), uint32(player->GetLevel()));
    }
}

class SkipDkWorldScript : public WorldScript
{
public:
    SkipDkWorldScript() : WorldScript("SkipDkWorldScript") { }

    void OnConfigLoad(bool reloaded) override
    {
        if (!reloaded)
        {
            std::string error;
            if (!sConfigMgr->LoadAdditionalFile(SKIP_DK_CONFIG_FILE, true, error))
                TC_LOG_ERROR("module", "Skip DK: unable to load %s (%s); using built-in defaults.",
                    SKIP_DK_CONFIG_FILE, error.c_str());
        }

        g_config.enabled = sConfigMgr->GetBoolDefault("Skip.Deathknight.Starter.Enable", true);
        g_config.gmEnabled = sConfigMgr->GetBoolDefault("GM.Skip.Deathknight.Starter.Enable", false);
        g_config.announce = sConfigMgr->GetBoolDefault("Skip.Deathknight.Starter.Announce.Enable", true);
        g_config.trainSpells = sConfigMgr->GetBoolDefault("Skip.Deathknight.Start.Trained", true);
        g_config.resetMoney = sConfigMgr->GetBoolDefault("Skip.Deathknight.Start.ResetMoney", true);
        g_config.optionalGossip = sConfigMgr->GetBoolDefault("Skip.Deathknight.Optional.Enable", false);

        int level = sConfigMgr->GetIntDefault("Skip.Deathknight.Start.Level", 58);
        if (level < 1)
            level = 1;
        if (level > 100)
            level = 100;
        g_config.level = uint8(level);

        int money = sConfigMgr->GetIntDefault("Skip.Deathknight.Start.Money", 2000);
        g_config.money = money < 0 ? 0 : uint32(money);

        int enchantId = sConfigMgr->GetIntDefault("Skip.Deathknight.Start.WeaponEnchantment", 3369);
        g_config.weaponEnchantment = enchantId < 0 ? 0 : uint32(enchantId);

        TC_LOG_INFO("server.loading",
            "Skip DK: enabled=%d gmEnabled=%d level=%u optionalGossip=%d",
            g_config.enabled ? 1 : 0, g_config.gmEnabled ? 1 : 0,
            uint32(g_config.level), g_config.optionalGossip ? 1 : 0);
    }
};

class SkipDkPlayerScript : public PlayerScript
{
public:
    SkipDkPlayerScript() : PlayerScript("SkipDkPlayerScript") { }

    void OnLogin(Player* player) override
    {
        if (!player || player->GetClass() != CLASS_DEATH_KNIGHT)
            return;

        if (g_config.announce)
            SendPlayerMessage(player, "This server is running the |cff4CFF00Skip Death Knight Starter |rmodule.");

        if (player->GetAreaId() != AREA_ACHERUS)
            return;

        WorldSession* session = player->GetSession();
        if (!session)
            return;

        bool shouldSkip =
            (g_config.enabled && session->GetSecurity() == SEC_PLAYER) ||
            (g_config.gmEnabled && session->GetSecurity() >= SEC_MODERATOR);

        if (shouldSkip)
            HandleSkip(player);
    }
};

class npc_ac_skip_lich : public CreatureScript
{
public:
    npc_ac_skip_lich() : CreatureScript("npc_ac_skip_lich") { }

    bool OnGossipHello(Player* player, Creature* creature) override
    {
        if (creature->IsQuestGiver())
            player->PrepareQuestMenu(creature->GetGUID());

        if (g_config.optionalGossip && player->GetClass() == CLASS_DEATH_KNIGHT &&
            !HasCompletedSkip(player) && player->GetLevel() <= g_config.level)
        {
            AddGossipItemFor(player, GOSSIP_ICON_INTERACT_1,
                "I wish to skip the Death Knight starter questline.",
                GOSSIP_SENDER_MAIN, 1,
                "Are you sure you want to skip the starting zone?", 0, false);
        }

        player->TalkedToCreature(creature->GetEntry(), creature->GetGUID());
        SendGossipMenuFor(player, player->GetGossipTextId(creature), creature->GetGUID());
        return true;
    }

    bool OnGossipSelect(Player* player, Creature* /*creature*/, uint32 /*sender*/, uint32 action) override
    {
        if (action == 1 && g_config.optionalGossip)
        {
            HandleSkip(player);
            CloseGossipMenuFor(player);
        }

        return true;
    }
};

void AddSC_mod_skip_dk_starting_area()
{
    new SkipDkWorldScript();
    new SkipDkPlayerScript();
    new npc_ac_skip_lich();
}
