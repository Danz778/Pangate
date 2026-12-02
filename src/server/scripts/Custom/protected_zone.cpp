// SPDX-License-Identifier: GPL-3.0-or-later
#include "ScriptPCH.h"
#include "Config.h"

#include <string>
#include <vector>
#include <cstdlib>

namespace
{
    // Zona/dev place terlarang untuk non-GM
    constexpr uint32 MAP_DEVELOPMENT = 451;   // Development Land / Testing Zone (map terpisah)
    constexpr uint32 ZONE_GM_ISLAND  = 876;   // GM Island (map 1)
    constexpr uint8  MIN_SECURITY    = SEC_MODERATOR; // >= 1 (GM) bebas masuk

    std::vector<uint32> ExtraMaps;
    std::vector<uint32> ExtraZones;

    void ParseIdList(std::string const& text, std::vector<uint32>& out)
    {
        out.clear();
        size_t start = 0;
        while (start < text.size())
        {
            size_t end = text.find(',', start);
            std::string token = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
            size_t first = token.find_first_not_of(" \t\r\n");
            size_t last = token.find_last_not_of(" \t\r\n");
            std::string value = (first == std::string::npos) ? std::string() : token.substr(first, last - first + 1);
            if (!value.empty())
                out.push_back((uint32)std::strtoul(value.c_str(), nullptr, 10));
            if (end == std::string::npos)
                break;
            start = end + 1;
        }
    }

    bool IsExtraMap(uint32 mapId)
    {
        for (uint32 const& m : ExtraMaps)
            if (m == mapId) return true;
        return false;
    }

    bool IsExtraZone(uint32 zone)
    {
        for (uint32 const& z : ExtraZones)
            if (z == zone) return true;
        return false;
    }

    void SendToHomebind(Player* player)
    {
        if (!player || player->IsBeingTeleported())
            return;

        // hindari loop kalau sudah di home base
        if (player->GetMapId() == player->m_homebindMapId &&
            player->GetDistance2d(player->m_homebindX, player->m_homebindY) < 5.0f)
            return;

        player->TeleportTo(player->m_homebindMapId, player->m_homebindX,
                           player->m_homebindY, player->m_homebindZ,
                           player->GetOrientation());
    }
}

class protected_zone : public PlayerScript
{
public:
    protected_zone() : PlayerScript("protected_zone") {}

    void OnMapChanged(Player* player) override
    {
        if (!player || !player->GetSession())
            return;
        if (player->GetSession()->GetSecurity() >= MIN_SECURITY)
            return;
        if (player->GetMapId() == MAP_DEVELOPMENT)
            SendToHomebind(player);
        else if (IsExtraMap(player->GetMapId()))
            SendToHomebind(player);
    }

    void OnUpdateZone(Player* player, uint32 newZone, uint32 newArea) override
    {
        if (!player || !player->GetSession())
            return;
        if (player->GetSession()->GetSecurity() >= MIN_SECURITY)
            return;
        if (IsExtraMap(player->GetMapId()) || IsExtraZone(newZone) || IsExtraZone(newArea) || newZone == ZONE_GM_ISLAND)
            SendToHomebind(player);
    }
};

class protected_zone_world : public WorldScript
{
public:
    protected_zone_world() : WorldScript("protected_zone_world") { }

    void OnStartup() override
    {
        ParseIdList(sConfigMgr->GetStringDefault("ProtectedZone.ExtraMaps", ""), ExtraMaps);
        ParseIdList(sConfigMgr->GetStringDefault("ProtectedZone.ExtraZones", ""), ExtraZones);

        for (uint32 const& m : ExtraMaps)
            TC_LOG_INFO("protected.zone", "Extra protected map: %u", m);
        for (uint32 const& z : ExtraZones)
            TC_LOG_INFO("protected.zone", "Extra protected zone: %u", z);
    }
};

void AddSC_protected_zone()
{
    new protected_zone();
    new protected_zone_world();
}
