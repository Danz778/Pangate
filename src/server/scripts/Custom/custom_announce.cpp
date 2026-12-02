// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Custom Announce
 *
 * - Announce.Welcome      : message sent to a player on login.
 * - Announce.Message.1..N : rotating world announcements, one per interval.
 * - Announce.IntervalMinutes : how often a world message is sent.
 * - Announce.Enable        : master switch.
 */

#include "ScriptMgr.h"
#include "Chat.h"
#include "Config.h"
#include "World.h"

#include <string>
#include <vector>

namespace Announce
{
    bool Enabled = true;
    uint32 IntervalMinutes = 15;
    std::string Welcome;
    std::vector<std::string> Messages;
    uint32 Timer = 0;
    uint32 Index = 0;

    void Broadcast(std::string const& message)
    {
        SessionMap const& sessions = sWorld->GetAllSessions();
        for (auto const& pair : sessions)
        {
            WorldSession* session = pair.second;
            if (!session || !session->GetPlayer() || session->IsBot())
                continue;
            ChatHandler(session).SendSysMessage(message.c_str());
        }
    }
}

class announce_world : public WorldScript
{
public:
    announce_world() : WorldScript("announce_world") { }

    void OnStartup() override
    {
        Announce::Enabled = sConfigMgr->GetBoolDefault("Announce.Enable", true);
        Announce::IntervalMinutes = sConfigMgr->GetIntDefault("Announce.IntervalMinutes", 15);
        Announce::Welcome = sConfigMgr->GetStringDefault("Announce.Welcome", "");

        for (uint32 i = 1; i <= 20; ++i)
        {
            std::string msg = sConfigMgr->GetStringDefault("Announce.Message." + std::to_string(i), "", true);
            if (!msg.empty())
                Announce::Messages.push_back(msg);
        }

        if (Announce::Enabled)
            TC_LOG_INFO("announce", "Custom announce enabled: %u message(s), every %u min, welcome '%s'",
                (uint32)Announce::Messages.size(), Announce::IntervalMinutes, Announce::Welcome.c_str());
    }

    void OnUpdate(uint32 diff) override
    {
        if (!Announce::Enabled || Announce::Messages.empty())
            return;

        Announce::Timer += diff;
        if (Announce::Timer < Announce::IntervalMinutes * 60 * 1000)
            return;

        Announce::Timer = 0;
        Announce::Broadcast(Announce::Messages[Announce::Index]);
        Announce::Index = (Announce::Index + 1) % (uint32)Announce::Messages.size();
    }
};

class announce_player : public PlayerScript
{
public:
    announce_player() : PlayerScript("announce_player") { }

    void OnLogin(Player* player) override
    {
        if (!Announce::Enabled || !player || Announce::Welcome.empty())
            return;

        ChatHandler(player->GetSession()).SendSysMessage(Announce::Welcome.c_str());
    }
};

void AddSC_announce()
{
    new announce_world();
    new announce_player();
}
