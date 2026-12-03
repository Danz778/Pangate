// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Server Guardian
 *
 * Automatic action on players that exceed the anticheat report threshold.
 * Distinguishes system-initiated kicks (logged here) from manual GM kicks
 * (not logged here unless hooked separately).
 *
 * Requires: sql/updates/world/2026_12_02_00_guardian_log.sql
 * Config (worldserver.conf): Guardian.Enable, .CheckInterval, .MaxReports,
 *   .Action (0=log,1=kick,2=kick+banIP), .BanDuration, .NotifyGMs,
 *   .LogPeakStats, .PeakStatsInterval
 */

#include "ScriptMgr.h"
#include "Chat.h"
#include "Config.h"
#include "DatabaseEnv.h"
#include "World.h"
#include "ObjectAccessor.h"
#include "AnticheatMgr.h"
#include "Player.h"

namespace GuardianState
{
    bool Enabled = false;
    uint32 CheckInterval = 10;      // detik
    uint32 MaxReports = 70;
    uint8  Action = 1;              // 0 = log only, 1 = kick, 2 = kick + IP ban
    uint32 BanDuration = 3600;      // detik (hanya Action = 2)
    bool   NotifyGMs = true;
    bool   LogPeakStats = false;
    uint32 PeakStatsInterval = 60;  // detik

    uint32 CheckTimer = 0;
    uint32 PeakTimer = 0;

    std::mutex Mutex;
    std::unordered_set<ObjectGuid> ActionedGuids;
}

class server_guardian : public WorldScript
{
public:
    server_guardian() : WorldScript("server_guardian") { }

    void OnStartup() override
    {
        GuardianState::Enabled = sConfigMgr->GetBoolDefault("Guardian.Enable", false);
        GuardianState::CheckInterval = sConfigMgr->GetIntDefault("Guardian.CheckInterval", 10);
        GuardianState::MaxReports = sConfigMgr->GetIntDefault("Guardian.MaxReports", 70);
        GuardianState::Action = sConfigMgr->GetIntDefault("Guardian.Action", 1);
        GuardianState::BanDuration = sConfigMgr->GetIntDefault("Guardian.BanDuration", 3600);
        GuardianState::NotifyGMs = sConfigMgr->GetBoolDefault("Guardian.NotifyGMs", true);
        GuardianState::LogPeakStats = sConfigMgr->GetBoolDefault("Guardian.LogPeakStats", false);
        GuardianState::PeakStatsInterval = sConfigMgr->GetIntDefault("Guardian.PeakStatsInterval", 60);

        if (GuardianState::Enabled)
        {
            TC_LOG_INFO("server.guardian", "Server Guardian enabled: check every %u s, max reports %u, action %u",
                GuardianState::CheckInterval, GuardianState::MaxReports, GuardianState::Action);
        }
    }

    void OnUpdate(uint32 diff) override
    {
        if (!GuardianState::Enabled)
            return;

        GuardianState::CheckTimer += diff;
        if (GuardianState::CheckTimer < GuardianState::CheckInterval * 1000)
            return;
        GuardianState::CheckTimer = 0;

        CheckPlayers();

        GuardianState::PeakTimer += diff;
        if (GuardianState::PeakTimer >= GuardianState::PeakStatsInterval * 1000)
        {
            GuardianState::PeakTimer = 0;
            if (GuardianState::LogPeakStats)
            {
                TC_LOG_INFO("server.guardian", "Players online: %u / %u, sessions: %u / %u",
                    sWorld->GetPlayerCount(), sWorld->GetMaxPlayerCount(),
                    sWorld->GetActiveSessionCount(), sWorld->GetMaxPlayerCount());
            }
        }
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

            // GM / staff tidak pernah di-aksi oleh Guardian
            if (player->GetSession()->GetSecurity() >= SEC_MODERATOR || player->IsGameMaster())
                continue;

            ObjectGuid guid = player->GetGUID();

            {
                std::lock_guard<std::mutex> alock(GuardianState::Mutex);
                if (GuardianState::ActionedGuids.find(guid) != GuardianState::ActionedGuids.end())
                    continue;
            }

            uint32 reports = sAnticheatMgr->GetTotalReports(guid);
            if (reports < GuardianState::MaxReports)
                continue;

            TakeAction(player, reports);
        }
    }

    static void TakeAction(Player* player, uint32 reports)
    {
        ObjectGuid guid = player->GetGUID();
        std::string name = player->GetName();
        uint32 accountId = player->GetSession()->GetAccountId();
        std::string ip = player->GetSession()->GetRemoteAddress();

        // tandai sudah di-aksi supaya tidak spam log / kick berulang
        {
            std::lock_guard<std::mutex> alock(GuardianState::Mutex);
            GuardianState::ActionedGuids.insert(guid);
        }

        // audit ke world DB (guardian_log). source = SYSTEM karena ini otomatis dari core.
        std::string reason = "Anticheat reports: " + std::to_string(reports);
        std::string escapedName = name;
        std::string escapedReason = reason;
        CharacterDatabase.EscapeString(escapedName);
        CharacterDatabase.EscapeString(escapedReason);
        CharacterDatabase.PExecute(
            "INSERT INTO `guardian_log` (`guid`,`name`,`account`,`action`,`source`,`reports`,`reason`) "
            "VALUES (%u, '%s', %u, %u, 'SYSTEM', %u, '%s')",
            guid.GetCounter(),
            escapedName.c_str(),
            accountId,
            GuardianState::Action,
            reports,
            escapedReason.c_str());

        // notifikasi GM online
        if (GuardianState::NotifyGMs)
            NotifyGMs(name, accountId, reports, ip);

        // eksekusi aksi
        if (GuardianState::Action >= 1)
        {
            TC_LOG_ERROR("server.guardian", "Kicking player %s (guid=%u, account=%u, ip=%s) due %u anticheat reports",
                name.c_str(), guid.GetCounter(), accountId, ip.c_str(), reports);
            player->GetSession()->KickPlayer();
        }

        if (GuardianState::Action == 2)
        {
            sWorld->BanAccount(BAN_IP, ip, GuardianState::BanDuration, reason, "Server Guardian");
            TC_LOG_ERROR("server.guardian", "Banned IP %s for %u s due player %s (%u reports)",
                ip.c_str(), GuardianState::BanDuration, name.c_str(), reports);
        }
    }

    static void NotifyGMs(std::string const& name, uint32 accountId, uint32 reports, std::string const& ip)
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
                    "|cFFFF0000[Guardian]|r Auto-action on |cFFFFAA00%s|r (account %u, IP %s): %u anticheat reports.",
                    name.c_str(), accountId, ip.c_str(), reports);
            }
        }
    }
};

class guardian_player_script : public PlayerScript
{
public:
    guardian_player_script() : PlayerScript("guardian_player_script") { }

    void OnLogout(Player* player) override
    {
        // hapus tanda aksi saat logout biar relog bisa dicek ulang
        // (anticheat data biasanya sudah dihapus oleh AnticheatMgr di logout)
        std::lock_guard<std::mutex> lock(GuardianState::Mutex);
        GuardianState::ActionedGuids.erase(player->GetGUID());
    }
};

void AddSC_server_guardian()
{
    new server_guardian();
    new guardian_player_script();
}
