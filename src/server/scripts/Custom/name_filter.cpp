// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Name Filter
 *
 * On login, checks the character name against NameFilter.Words (comma
 * separated). If a word matches, the player is kicked (or logged) and the
 * situation is reported to the online GM staff.
 *
 * Note: full auto-rename needs DB writes; here the enforcement is a kick
 * because it keeps the change lightweight and script-side only.
 */

#include "ScriptMgr.h"
#include "Chat.h"
#include "Config.h"
#include "Player.h"
#include "World.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace NameFilter
{
    bool Enabled = false;
    uint32 Action = 0; // 0 = log only, 1 = kick

    std::vector<std::string> Words;

    void NotifyGMs(std::string const& message)
    {
        SessionMap const& sessions = sWorld->GetAllSessions();
        for (auto const& pair : sessions)
        {
            WorldSession* session = pair.second;
            if (!session || !session->GetPlayer())
                continue;
            if (session->GetSecurity() >= SEC_MODERATOR)
                ChatHandler(session).SendSysMessage(message.c_str());
        }
    }
}

class name_filter_world : public WorldScript
{
public:
    name_filter_world() : WorldScript("name_filter_world") { }

    void OnStartup() override
    {
        NameFilter::Enabled = sConfigMgr->GetBoolDefault("NameFilter.Enable", false);
        NameFilter::Action = sConfigMgr->GetIntDefault("NameFilter.Action", 0);

        std::string words = sConfigMgr->GetStringDefault("NameFilter.Words", "gm,admin,rat,anjing,anj", true);
        size_t start = 0;
        while (start < words.size())
        {
            size_t end = words.find(',', start);
            std::string token = words.substr(start, end == std::string::npos ? std::string::npos : end - start);
            size_t first = token.find_first_not_of(" \t\r\n");
            size_t last = token.find_last_not_of(" \t\r\n");
            std::string value = (first == std::string::npos) ? std::string() : token.substr(first, last - first + 1);
            if (!value.empty())
            {
                std::string lowered = value;
                std::transform(lowered.begin(), lowered.end(), lowered.begin(),
                    [](unsigned char c) { return std::tolower(c); });
                NameFilter::Words.push_back(lowered);
            }
            if (end == std::string::npos)
                break;
            start = end + 1;
        }

        if (NameFilter::Enabled)
        {
            TC_LOG_INFO("name.filter", "Name Filter enabled: %u word(s), action %u",
                (uint32)NameFilter::Words.size(), NameFilter::Action);
        }
    }
};

class name_filter_player : public PlayerScript
{
public:
    name_filter_player() : PlayerScript("name_filter_player") { }

    void OnLogin(Player* player) override
    {
        if (!NameFilter::Enabled || !player || NameFilter::Words.empty())
            return;

        std::string lower = player->GetName();
        std::transform(lower.begin(), lower.end(), lower.begin(),
            [](unsigned char c) { return std::tolower(c); });

        for (auto const& word : NameFilter::Words)
        {
            if (lower.find(word) == std::string::npos)
                continue;

            TC_LOG_WARN("name.filter", "Player name '%s' (guid=%u) rejected.",
                player->GetName().c_str(), player->GetGUID().GetCounter());

            if (NameFilter::Action >= 1)
            {
                ChatHandler(player->GetSession()).SendSysMessage("|cFFFF0000[NameFilter]|r Your character name is not allowed. Please choose another.");
                player->GetSession()->KickPlayer();
            }
            else
                NameFilter::NotifyGMs("|cFFFF0000[NameFilter]|r Player '" + player->GetName() + "' has an invalid name.");

            return;
        }
    }
};

void AddSC_name_filter()
{
    new name_filter_world();
    new name_filter_player();
}
