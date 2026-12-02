// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Auto AFK Kick
 *
 * Automatic kick of players that stayed in the AFK state (flagged through the
 * /afk chat command) for longer than the configured threshold.
 * Lightweight single-timer scan, same pattern as the Server Guardian.
 *
 * Config (worldserver.conf): AutoAFK.Enable, AutoAFK.CheckInterval,
 *   AutoAFK.KickAfterMinutes, AutoAFK.NotifyGMs
 */

#include "ScriptMgr.h"
#include "Chat.h"
#include "Config.h"
#include "World.h"
#include "ObjectAccessor.h"
#include "Player.h"

namespace AutoAFK
{
    bool Enabled = false;
    uint32 CheckInterval = 60;     // detik
    uint32 KickAfterMinutes = 30; // menit
    bool   NotifyGMs = true;
    uint32 CheckTimer = 0;
    uint32 Kicks = 0;

    std::mutex Mutex;
    std::unordered_map<ObjectGuid, uint32> AfkSince; // guid -> epoch detik saat AFK pertama terdeteksi
}

class auto_afk_kick : public WorldScript
{
public:
    auto_afk_kick() : WorldScript("auto_afk_kick") { }

    void OnStartup() override
    {
        AutoAFK::Enabled = sConfigMgr->GetBoolDefault("AutoAFK.Enable", false);
        AutoAFK::CheckInterval = sConfigMgr->GetIntDefault("AutoAFK.CheckInterval", 60);
        AutoAFK::KickAfterMinutes = sConfigMgr->GetIntDefault("AutoAFK.KickAfterMinutes", 30);
        AutoAFK::NotifyGMs = sConfigMgr->GetBoolDefault("AutoAFK.NotifyGMs", true);

        if (AutoAFK::Enabled)
        {
            TC_LOG_INFO("auto.afk", "Auto AFK Kick enabled: check every %u s, kick after %u min",
                AutoAFK::CheckInterval, AutoAFK::KickAfterMinutes);
        }
    }

    void OnUpdate(uint32 diff) override
    {
        if (!AutoAFK::Enabled)
            return;

        AutoAFK::CheckTimer += diff;
        if (AutoAFK::CheckTimer < AutoAFK::CheckInterval * 1000)
            return;
        AutoAFK::CheckTimer = 0;

        CheckPlayers();
    }

private:
    static void CheckPlayers()
    {
        std::shared_lock<std::shared_mutex> lock(*HashMapHolder<Player>::GetLock());
        HashMapHolder<Player>::MapType const& players = ObjectAccessor::GetPlayers();

        for (auto const& pair : players)
        {
            Player* player = pair.second;
            if (!player || !player->IsInWorld())
                continue;

            // skip GM / staff dan bot
            if (player->GetSession()->IsBot())
                continue;
            if (player->GetSession()->GetSecurity() >= SEC_MODERATOR || player->IsGameMaster())
                continue;

            if (!player->isAFK())
            {
                // reset timer AFK bila flag sudah dihapus (mis. pemain kembali ngobrol)
                {
                    std::lock_guard<std::mutex> alock(AutoAFK::Mutex);
                    AutoAFK::AfkSince.erase(player->GetGUID());
                }
                continue;
            }

            ObjectGuid guid = player->GetGUID();

            uint32 since = 0;
            {
                std::lock_guard<std::mutex> alock(AutoAFK::Mutex);
                auto it = AutoAFK::AfkSince.find(guid);
                if (it == AutoAFK::AfkSince.end())
                {
                    AutoAFK::AfkSince[guid] = (uint32)time(nullptr);
                    continue;
                }
                since = it->second;
            }

            uint32 elapsedSec = (uint32)time(nullptr) - since;
            if (elapsedSec < AutoAFK::KickAfterMinutes * 60)
                continue;

            Kick(player);
        }
    }

    static void Kick(Player* player)
    {
        ObjectGuid guid = player->GetGUID();
        std::string name = player->GetName();
        uint32 accountId = player->GetSession()->GetAccountId();
        std::string ip = player->GetSession()->GetRemoteAddress();

        AutoAFK::Kicks++;

        TC_LOG_ERROR("auto.afk", "Auto AFK Kick: player %s (guid=%u, account=%u, ip=%s) kicked after %u min AFK",
            name.c_str(), guid.GetCounter(), accountId, ip.c_str(), AutoAFK::KickAfterMinutes);

        if (AutoAFK::NotifyGMs)
            NotifyGMs(name, accountId, ip);

        player->GetSession()->KickPlayer();
    }

    static void NotifyGMs(std::string const& name, uint32 accountId, std::string const& ip)
    {
        SessionMap const& sessions = sWorld->GetAllSessions();
        for (auto const& pair : sessions)
        {
            WorldSession* session = pair.second;
            if (!session || !session->GetPlayer())
                continue;
            if (session->GetSecurity() >= SEC_MODERATOR)
            {
                ChatHandler(session).PSendSysMessage(
                    "|cFFFF0000[AutoAFK]|r Player |cFFFFAA00%s|r (account %u, IP %s) kicked for being AFK too long.",
                    name.c_str(), accountId, ip.c_str());
            }
        }
    }
};

class auto_afk_kick_player_script : public PlayerScript
{
public:
    auto_afk_kick_player_script() : PlayerScript("auto_afk_kick_player_script") { }

    void OnLogout(Player* player) override
    {
        // bersihkan penanda AFK saat logout biar relog bisa dipantau ulang
        std::lock_guard<std::mutex> lock(AutoAFK::Mutex);
        AutoAFK::AfkSince.erase(player->GetGUID());
    }
};

void AddSC_auto_afk_kick()
{
    new auto_afk_kick();
    new auto_afk_kick_player_script();
}
