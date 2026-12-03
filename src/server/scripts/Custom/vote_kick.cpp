// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Vote Kick
 *
 * Player driven vote kick for open world moderation. Script side only, no
 * core edits. A single one-second WorldScript tick is used, and the online
 * player list is only walked while a vote is actually running.
 *
 * Rules:
 *  - Only real players can start or cast a vote. Playerbots never count as
 *    voters and are never valid targets.
 *  - A target that is in combat, or inside a dungeon / battleground / arena,
 *    cannot be voted on (checked when the vote starts and when it passes).
 *  - Only one vote runs at a time. A player (per account, so relogging does
 *    not help) may start at most one vote per VoteKick.CooldownMinutes, and
 *    the same target cannot be voted on again for
 *    VoteKick.TargetCooldownMinutes.
 *  - A vote passes when the yes votes reach VoteKick.YesPercent of the real
 *    players online, with at least VoteKick.MinYesVotes yes votes, before
 *    VoteKick.DurationSeconds elapse.
 *
 * Commands (.votekick / .voteyes / .voteno) use RBAC permission 1347, granted
 * to role 199 (Player Commands) by
 * sql/updates/master/auth/2026_12_02_00_votekick_rbac.sql.
 *
 * Config (worldserver.conf): VoteKick.Enable, VoteKick.MinOnlinePlayers,
 *   VoteKick.MinYesVotes, VoteKick.YesPercent, VoteKick.DurationSeconds,
 *   VoteKick.CooldownMinutes, VoteKick.TargetCooldownMinutes, VoteKick.NotifyGMs
 */

#include "ScriptMgr.h"
#include "Chat.h"
#include "Config.h"
#include "World.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Map.h"

#include <algorithm>
#include <ctime>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace VoteKick
{
    // Local RBAC id, same approach as cs_playerbots.cpp (1346), so RBAC.h is not touched.
    static rbac::RBACPermissions const RBAC_PERM_COMMAND_VOTEKICK = static_cast<rbac::RBACPermissions>(1347);

    bool Enabled = true;
    uint32 MinOnlinePlayers = 5;
    uint32 MinYesVotes = 3;
    uint32 YesPercent = 60;
    uint32 DurationSeconds = 90;
    uint32 CooldownMinutes = 120;
    uint32 TargetCooldownMinutes = 30;
    uint32 MuteMinutes = 10;
    bool NotifyGMsEnabled = true;

    uint32 UpdateTimer = 0;

    enum class VoteAction { Kick, Mute };

    struct Vote
    {
        VoteAction action = VoteAction::Kick;
        ObjectGuid target;
        std::string targetName;
        ObjectGuid initiator;
        std::string initiatorName;
        std::unordered_set<ObjectGuid> yes;
        std::unordered_set<ObjectGuid> no;
        time_t startedAt = 0;
    };

    std::mutex Mutex;
    std::unique_ptr<Vote> Active;
    // Keyed by account id, not character guid: relogging must not reset the cooldown.
    std::unordered_map<uint32, time_t> LastStartedByAccount;
    // Each target can only be voted on once per TargetCooldownMinutes (anti harassment).
    std::unordered_map<ObjectGuid, time_t> LastVoteStartedOnTarget;

    bool IsRealPlayer(Player* player)
    {
        return player && player->GetSession() && !player->GetSession()->IsBot();
    }

    bool IsStaff(Player* player)
    {
        return player->GetSession()->GetSecurity() >= SEC_MODERATOR || player->IsGameMaster();
    }

    bool InRestrictedMap(Player* player)
    {
        Map* map = player->GetMap();
        return map && (map->IsDungeon() || map->IsBattlegroundOrArena());
    }

    bool IsVotableTarget(Player* player)
    {
        if (!IsRealPlayer(player) || IsStaff(player))
            return false;
        if (player->IsInCombat() || InRestrictedMap(player))
            return false;
        return true;
    }

    uint32 CountRealOnline()
    {
        uint32 count = 0;
        SessionMap const& sessions = sWorld->GetAllSessions();
        for (auto const& pair : sessions)
        {
            WorldSession* session = pair.second;
            if (session && session->GetPlayer() && !session->IsBot())
                ++count;
        }
        return count;
    }

    uint32 RequiredYes(uint32 realOnline)
    {
        uint32 percent = (realOnline * YesPercent + 99) / 100;
        return std::max(MinYesVotes, percent);
    }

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

    void ResolvePassed(ObjectGuid targetGuid, std::string const& targetName, VoteAction action)
    {
        Player* target = ObjectAccessor::FindPlayer(targetGuid);
        if (!target)
        {
            Broadcast("|cFFFF0000[VoteKick]|r Vote passed, but '" + targetName + "' already left. Cancelled.");
            return;
        }

        if (!IsVotableTarget(target))
        {
            Broadcast("|cFFFF0000[VoteKick]|r Vote passed, but '" + targetName + "' is no longer an eligible target (combat/instance). Cancelled.");
            return;
        }

        std::string ip = target->GetSession()->GetRemoteAddress();
        uint32 accountId = target->GetSession()->GetAccountId();

        if (action == VoteAction::Mute)
        {
            // Core mute enforcement (Player::CanSpeak + ChatHandler) blocks chat
            // for the next MuteMinutes. No custom chat script needed for this.
            target->GetSession()->m_muteTime = (time_t)(time(nullptr) + (time_t)MuteMinutes * 60);

            TC_LOG_ERROR("vote.kick", "Vote mute passed: %s (guid=%u, account=%u, ip=%s) for %u min",
                targetName.c_str(), target->GetGUID().GetCounter(), accountId, ip.c_str(), MuteMinutes);

            Broadcast("|cFFFF0000[VoteKick]|r Vote passed. '" + targetName + "' muted for " + std::to_string(MuteMinutes) + " minute(s).");

            if (NotifyGMsEnabled)
                NotifyGMs("|cFFFF0000[VoteKick]|r '" + targetName + "' (account " + std::to_string(accountId) + ", IP " + ip + ") muted by player vote.");

            return;
        }

        TC_LOG_ERROR("vote.kick", "Vote kick passed: %s (guid=%u, account=%u, ip=%s)",
            targetName.c_str(), target->GetGUID().GetCounter(), accountId, ip.c_str());

        Broadcast("|cFFFF0000[VoteKick]|r Vote passed. Kicking '" + targetName + "'.");

        if (NotifyGMsEnabled)
            NotifyGMs("|cFFFF0000[VoteKick]|r '" + targetName + "' (account " + std::to_string(accountId) + ", IP " + ip + ") kicked by player vote.");

        target->GetSession()->KickPlayer();
    }

    /// Single evaluation point, called once per second from the world update.
    /// Nothing is iterated or locked while there is no active vote.
    void CheckResolution()
    {
        ObjectGuid targetGuid;
        std::string targetName;
        VoteAction action = VoteAction::Kick;
        bool passed = false;
        bool failed = false;
        std::string failureMessage;

        {
            std::lock_guard<std::mutex> lock(Mutex);
            if (!Active)
                return;

            uint32 realOnline = CountRealOnline();
            uint32 required = RequiredYes(realOnline);
            time_t now = time(nullptr);

            if (now - Active->startedAt >= (time_t)DurationSeconds)
            {
                failed = true;
                failureMessage = "|cFFFF0000[VoteKick]|r Vote timed out for '" + Active->targetName + "'.";
            }
            else if (Active->yes.size() >= required)
            {
                passed = true;
                targetGuid = Active->target;
                targetName = Active->targetName;
                action = Active->action;
            }
            else
            {
                uint32 voters = (uint32)(Active->yes.size() + Active->no.size());
                uint32 remaining = realOnline > voters + 1 ? realOnline - voters - 1 : 0;
                if (Active->yes.size() + remaining < required)
                {
                    failed = true;
                    failureMessage = "|cFFFF0000[VoteKick]|r Vote failed. Not enough yes votes for '" + Active->targetName + "'.";
                }
            }

            if (passed || failed)
                Active.reset();
        }

        if (passed)
            ResolvePassed(targetGuid, targetName, action);
        else if (failed)
            Broadcast(failureMessage);
    }

    bool HandleStart(ChatHandler* handler, char const* args, VoteAction action)
    {
        if (!Enabled)
        {
            handler->SendSysMessage("|cFFFF0000[VoteKick]|r Vote kick is disabled.");
            return true;
        }

        Player* initiator = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        if (!IsRealPlayer(initiator))
            return true;

        if (IsStaff(initiator))
        {
            handler->SendSysMessage("|cFFFF0000[VoteKick]|r Staff cannot start a player vote. Use .kick.");
            return true;
        }

        std::string name = args ? args : "";
        if (name.empty())
        {
            handler->SendSysMessage(action == VoteAction::Mute ? "Usage: .votemute <player name>" : "Usage: .votekick <player name>");
            return true;
        }
        name = name.substr(0, name.find(' '));

        Player* target = ObjectAccessor::FindPlayerByName(name);
        if (!target)
        {
            handler->PSendSysMessage("|cFFFF0000[VoteKick]|r '%s' is not online.", name.c_str());
            return true;
        }

        if (target == initiator)
        {
            handler->SendSysMessage("|cFFFF0000[VoteKick]|r You cannot vote kick yourself.");
            return true;
        }

        if (!IsVotableTarget(target))
        {
            if (!IsRealPlayer(target) || IsStaff(target))
                handler->PSendSysMessage("|cFFFF0000[VoteKick]|r '%s' cannot be vote kicked.", target->GetName().c_str());
            else if (target->IsInCombat())
                handler->PSendSysMessage("|cFFFF0000[VoteKick]|r '%s' is in combat and cannot be vote kicked.", target->GetName().c_str());
            else
                handler->PSendSysMessage("|cFFFF0000[VoteKick]|r '%s' is inside a dungeon or battleground and cannot be vote kicked.", target->GetName().c_str());
            return true;
        }

        uint32 realOnline = CountRealOnline();
        if (realOnline < MinOnlinePlayers)
        {
            handler->PSendSysMessage("|cFFFF0000[VoteKick]|r Need at least %u players online.", MinOnlinePlayers);
            return true;
        }

        std::string startMessage;
        uint32 required = RequiredYes(realOnline);
        {
            std::lock_guard<std::mutex> lock(Mutex);

            if (Active)
            {
                handler->PSendSysMessage("|cFFFF0000[VoteKick]|r A vote on '%s' is already running.", Active->targetName.c_str());
                return true;
            }

            time_t now = time(nullptr);
            uint32 accountId = initiator->GetSession()->GetAccountId();
            auto it = LastStartedByAccount.find(accountId);
            if (it != LastStartedByAccount.end() && now - it->second < (time_t)CooldownMinutes * 60)
            {
                uint32 waitMin = (uint32)(((time_t)CooldownMinutes * 60 - (now - it->second) + 59) / 60);
                handler->PSendSysMessage("|cFFFF0000[VoteKick]|r You can start another vote in %u minute(s).", waitMin);
                return true;
            }

            auto targetIt = LastVoteStartedOnTarget.find(target->GetGUID());
            if (targetIt != LastVoteStartedOnTarget.end() && now - targetIt->second < (time_t)TargetCooldownMinutes * 60)
            {
                uint32 waitMin = (uint32)(((time_t)TargetCooldownMinutes * 60 - (now - targetIt->second) + 59) / 60);
                handler->PSendSysMessage("|cFFFF0000[VoteKick]|r '%s' was already voted on recently. Try again in %u minute(s).", target->GetName().c_str(), waitMin);
                return true;
            }

            LastStartedByAccount[accountId] = now;
            LastVoteStartedOnTarget[target->GetGUID()] = now;

            // Drop expired entries so the maps stay small on long uptimes.
            for (auto entry = LastStartedByAccount.begin(); entry != LastStartedByAccount.end(); )
            {
                if (now - entry->second >= (time_t)CooldownMinutes * 60)
                    entry = LastStartedByAccount.erase(entry);
                else
                    ++entry;
            }

            for (auto entry = LastVoteStartedOnTarget.begin(); entry != LastVoteStartedOnTarget.end(); )
            {
                if (now - entry->second >= (time_t)TargetCooldownMinutes * 60)
                    entry = LastVoteStartedOnTarget.erase(entry);
                else
                    ++entry;
            }

            Active = std::make_unique<Vote>();
            Active->action = action;
            Active->target = target->GetGUID();
            Active->targetName = target->GetName();
            Active->initiator = initiator->GetGUID();
            Active->initiatorName = initiator->GetName();
            Active->startedAt = now;

            startMessage = "|cFFFF0000[VoteKick]|r " + initiator->GetName() + " started a "
                + (action == VoteAction::Mute ? "vote mute" : "vote kick") + " on '" + target->GetName()
                + "'. Type .voteyes or .voteno. Need " + std::to_string(required) + " yes vote(s) of "
                + std::to_string(realOnline) + " player(s) within " + std::to_string(DurationSeconds) + "s.";
        }

        Broadcast(startMessage);
        return true;
    }

    bool HandleStartKick(ChatHandler* handler, char const* args)
    {
        return HandleStart(handler, args, VoteAction::Kick);
    }

    bool HandleStartMute(ChatHandler* handler, char const* args)
    {
        return HandleStart(handler, args, VoteAction::Mute);
    }

    bool HandleVote(ChatHandler* handler, bool yes)
    {
        if (!Enabled)
            return true;

        Player* voter = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        if (!IsRealPlayer(voter))
            return true;

        std::string voteMessage;
        {
            std::lock_guard<std::mutex> lock(Mutex);

            if (!Active)
            {
                handler->SendSysMessage("|cFFFF0000[VoteKick]|r There is no active vote.");
                return true;
            }

            if (Active->target == voter->GetGUID())
            {
                handler->SendSysMessage("|cFFFF0000[VoteKick]|r The target cannot vote.");
                return true;
            }

            if (Active->yes.count(voter->GetGUID()) || Active->no.count(voter->GetGUID()))
            {
                handler->SendSysMessage("|cFFFF0000[VoteKick]|r You already voted.");
                return true;
            }

            (yes ? Active->yes : Active->no).insert(voter->GetGUID());

            voteMessage = "|cFFFF0000[VoteKick]|r " + voter->GetName() + (yes ? " voted YES" : " voted NO")
                + " on '" + Active->targetName + "' (" + std::to_string(Active->yes.size()) + " yes / "
                + std::to_string(Active->no.size()) + " no).";
        }

        Broadcast(voteMessage);
        CheckResolution();
        return true;
    }

    bool HandleYes(ChatHandler* handler, char const* /*args*/)
    {
        return HandleVote(handler, true);
    }

    bool HandleNo(ChatHandler* handler, char const* /*args*/)
    {
        return HandleVote(handler, false);
    }
}

class vote_kick_commandscript : public CommandScript
{
public:
    vote_kick_commandscript() : CommandScript("vote_kick_commandscript") { }

    std::vector<ChatCommand> GetCommands() const override
    {
        static std::vector<ChatCommand> commandTable =
        {
            { "votekick", &VoteKick::HandleStartKick, VoteKick::RBAC_PERM_COMMAND_VOTEKICK, Trinity::ChatCommands::Console::No },
            { "votemute", &VoteKick::HandleStartMute, VoteKick::RBAC_PERM_COMMAND_VOTEKICK, Trinity::ChatCommands::Console::No },
            { "voteyes",  &VoteKick::HandleYes,   VoteKick::RBAC_PERM_COMMAND_VOTEKICK, Trinity::ChatCommands::Console::No },
            { "voteno",   &VoteKick::HandleNo,    VoteKick::RBAC_PERM_COMMAND_VOTEKICK, Trinity::ChatCommands::Console::No },
        };
        return commandTable;
    }
};

class vote_kick_world : public WorldScript
{
public:
    vote_kick_world() : WorldScript("vote_kick_world") { }

    void OnStartup() override
    {
        VoteKick::Enabled = sConfigMgr->GetBoolDefault("VoteKick.Enable", true);
        VoteKick::MinOnlinePlayers = sConfigMgr->GetIntDefault("VoteKick.MinOnlinePlayers", 5);
        VoteKick::MinYesVotes = sConfigMgr->GetIntDefault("VoteKick.MinYesVotes", 3);
        VoteKick::YesPercent = sConfigMgr->GetIntDefault("VoteKick.YesPercent", 60);
        VoteKick::DurationSeconds = sConfigMgr->GetIntDefault("VoteKick.DurationSeconds", 90);
        VoteKick::CooldownMinutes = sConfigMgr->GetIntDefault("VoteKick.CooldownMinutes", 120);
        VoteKick::TargetCooldownMinutes = sConfigMgr->GetIntDefault("VoteKick.TargetCooldownMinutes", 30);
        VoteKick::MuteMinutes = sConfigMgr->GetIntDefault("VoteKick.MuteMinutes", 10);
        VoteKick::NotifyGMsEnabled = sConfigMgr->GetBoolDefault("VoteKick.NotifyGMs", true);

        if (VoteKick::Enabled)
        {
            TC_LOG_INFO("vote.kick", "Vote Kick enabled: %u%% of real players, min %u yes, %u s, %u min cooldown",
                VoteKick::YesPercent, VoteKick::MinYesVotes, VoteKick::DurationSeconds, VoteKick::CooldownMinutes);
        }
    }

    void OnUpdate(uint32 diff) override
    {
        if (!VoteKick::Enabled)
            return;

        VoteKick::UpdateTimer += diff;
        if (VoteKick::UpdateTimer < 1000)
            return;
        VoteKick::UpdateTimer = 0;

        VoteKick::CheckResolution();
    }
};

class vote_kick_player_script : public PlayerScript
{
public:
    vote_kick_player_script() : PlayerScript("vote_kick_player_script") { }

    void OnLogout(Player* player) override
    {
        std::lock_guard<std::mutex> lock(VoteKick::Mutex);

        // The start cooldown is per account and intentionally survives logout, so
        // relogging to dodge the wait time does not work.

        if (VoteKick::Active)
        {
            VoteKick::Active->yes.erase(player->GetGUID());
            VoteKick::Active->no.erase(player->GetGUID());
            if (VoteKick::Active->target == player->GetGUID())
                VoteKick::Active.reset();
        }
    }
};

void AddSC_vote_kick()
{
    new vote_kick_commandscript();
    new vote_kick_world();
    new vote_kick_player_script();
}
