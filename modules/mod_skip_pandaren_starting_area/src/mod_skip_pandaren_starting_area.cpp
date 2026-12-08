// SPDX-License-Identifier: GPL-3.0-or-later
// mod_skip_pandaren_starting_area
//
// Bypasses the Wandering Isle prologue for neutral Pandaren: once the
// character reaches the configured level, the faction choice quest
// "A New Fate" (31450) is granted directly, without requiring the intro
// quest chain, and the Pandaren faction select window is offered.
//
// The Alliance/Horde decision stays manual and is handled by the core
// (WorldSession::HandleSelectFactionOpcode), which sets the race/team,
// learns the faction language, binds the hearthstone and teleports the
// character to Stormwind or Orgrimmar.
//
// Configuration: skip_pandaren_module.conf (copy the .dist beside
// worldserver, like any other module config).

#include "Chat.h"
#include "Config.h"
#include "Log.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "QuestDef.h"
#include "ScriptMgr.h"
#include "SharedDefines.h"
#include "WorldSession.h"

#include <string>

namespace
{
    // "A New Fate" - last quest of the Wandering Isle storyline. Completing
    // (or, in this core, progressing) it opens the Pandaren faction choice.
    constexpr uint32 QUEST_A_NEW_FATE = 31450;

    char const* const SKIP_PANDAREN_CONFIG_FILE = "skip_pandaren_module.conf";

    struct SkipPandarenConfig
    {
        bool enabled = true;
        bool announce = true;
        bool autoShowChoice = true;
        uint8 level = 20;
    };

    SkipPandarenConfig g_config;

    bool IsNeutralPandaren(Player const* player)
    {
        return player->GetRace() == RACE_PANDAREN_NEUTRAL;
    }

    void SendPlayerMessage(Player* player, std::string const& message)
    {
        if (WorldSession* session = player->GetSession())
            ChatHandler(session).SendSysMessage(message.c_str());
    }

    // The faction window is a SMSG; opening it a moment after the level-up
    // (or after the login packet burst) keeps it from being lost.
    void ScheduleFactionChoiceUi(Player* player, uint32 delayMs)
    {
        ObjectGuid guid = player->GetGUID();
        player->m_Events.AddLambdaEventAtOffset([guid]()
        {
            if (!g_config.enabled)
                return;

            Player* current = ObjectAccessor::FindPlayer(guid);
            if (!current || !current->IsInWorld() || !IsNeutralPandaren(current))
                return;

            if (current->IsQuestRewarded(QUEST_A_NEW_FATE))
                return;

            QuestStatus status = current->GetQuestStatus(QUEST_A_NEW_FATE);
            if (status != QUEST_STATUS_INCOMPLETE && status != QUEST_STATUS_COMPLETE)
                return;

            current->ShowNeutralPlayerFactionSelectUI();
        }, delayMs);
    }

    void TryProvideFactionChoice(Player* player, uint32 choiceUiDelay)
    {
        if (!g_config.enabled || !IsNeutralPandaren(player) || player->GetLevel() < g_config.level)
            return;

        if (player->IsQuestRewarded(QUEST_A_NEW_FATE))
            return;

        static bool missingQuestLogged = false;
        Quest const* quest = sObjectMgr->GetQuestTemplate(QUEST_A_NEW_FATE);
        if (!quest)
        {
            if (!missingQuestLogged)
            {
                TC_LOG_ERROR("module", "Skip Pandaren: quest %u is missing from the world database; the skip cannot work.", QUEST_A_NEW_FATE);
                missingQuestLogged = true;
            }
            return;
        }

        bool granted = false;
        if (player->GetQuestStatus(QUEST_A_NEW_FATE) == QUEST_STATUS_NONE)
        {
            // AddQuest skips the intro chain and the quest's level/prerequisite
            // checks on purpose: this is the whole point of the skip.
            player->AddQuest(quest, nullptr);
            granted = player->GetQuestStatus(QUEST_A_NEW_FATE) != QUEST_STATUS_NONE;
        }

        if (player->GetQuestStatus(QUEST_A_NEW_FATE) == QUEST_STATUS_NONE)
        {
            TC_LOG_ERROR("module", "Skip Pandaren: could not grant quest %u to player %s (level %u, quest log full?).",
                QUEST_A_NEW_FATE, player->GetName().c_str(), uint32(player->GetLevel()));
            return;
        }

        if (granted)
        {
            SendPlayerMessage(player, "You have reached level " + std::to_string(player->GetLevel()) +
                ". You can now choose your faction: Alliance or Horde.");
            if (!g_config.autoShowChoice)
                SendPlayerMessage(player, "Talk to the Spirit of Master Shang Xi to make your choice.");
        }

        if (g_config.autoShowChoice)
            ScheduleFactionChoiceUi(player, choiceUiDelay);
    }
}

class SkipPandarenWorldScript : public WorldScript
{
public:
    SkipPandarenWorldScript() : WorldScript("SkipPandarenWorldScript") { }

    void OnConfigLoad(bool reloaded) override
    {
        // The module file is loaded once; ConfigMgr reloads it on demand
        // because it is registered with keepOnReload = true.
        if (!reloaded)
        {
            std::string error;
            if (!sConfigMgr->LoadAdditionalFile(SKIP_PANDAREN_CONFIG_FILE, true, error))
                TC_LOG_ERROR("module", "Skip Pandaren: unable to load %s (%s); using built-in defaults.",
                    SKIP_PANDAREN_CONFIG_FILE, error.c_str());
        }

        g_config.enabled = sConfigMgr->GetBoolDefault("Skip.Pandaren.Start.Enable", true);
        g_config.announce = sConfigMgr->GetBoolDefault("Skip.Pandaren.Start.Announce.Enable", true);
        g_config.autoShowChoice = sConfigMgr->GetBoolDefault("Skip.Pandaren.Start.AutoShowChoice", true);

        int level = sConfigMgr->GetIntDefault("Skip.Pandaren.Start.Level", 20);
        if (level < 1)
            level = 1;
        if (level > 100)
            level = 100;
        g_config.level = uint8(level);

        TC_LOG_INFO("server.loading", "Skip Pandaren: enabled=%d level=%u autoShowChoice=%d",
            g_config.enabled ? 1 : 0, uint32(g_config.level), g_config.autoShowChoice ? 1 : 0);
    }
};

class SkipPandarenPlayerScript : public PlayerScript
{
public:
    SkipPandarenPlayerScript() : PlayerScript("SkipPandarenPlayerScript") { }

    void OnLogin(Player* player) override
    {
        if (!g_config.enabled || !IsNeutralPandaren(player))
            return;

        if (g_config.announce && player->GetLevel() < g_config.level)
            SendPlayerMessage(player, "This server runs the |cff4CFF00Pandaren skip|r module: you may choose your faction at level " +
                std::to_string(g_config.level) + ".");

        TryProvideFactionChoice(player, 1000);
    }

    void OnLevelChanged(Player* player, uint8 oldLevel) override
    {
        if (!g_config.enabled || !player)
            return;

        if (oldLevel >= g_config.level || player->GetLevel() < g_config.level)
            return;

        TryProvideFactionChoice(player, 500);
    }
};

void AddSC_mod_skip_pandaren_starting_area()
{
    new SkipPandarenWorldScript();
    new SkipPandarenPlayerScript();
}
