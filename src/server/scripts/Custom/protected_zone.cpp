// SPDX-License-Identifier: GPL-3.0-or-later
#include "ScriptPCH.h"

namespace
{
    // Zona/dev place terlarang untuk non-GM
    constexpr uint32 MAP_DEVELOPMENT = 451;   // Development Land / Testing Zone (map terpisah)
    constexpr uint32 ZONE_GM_ISLAND  = 876;   // GM Island (map 1)
    constexpr uint8  MIN_SECURITY    = SEC_MODERATOR; // >= 1 (GM) bebas masuk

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
    }

    void OnUpdateZone(Player* player, uint32 newZone, uint32 newArea) override
    {
        if (!player || !player->GetSession())
            return;
        if (player->GetSession()->GetSecurity() >= MIN_SECURITY)
            return;
        if (player->GetMapId() == MAP_DEVELOPMENT ||
            newZone == ZONE_GM_ISLAND || newArea == ZONE_GM_ISLAND)
            SendToHomebind(player);
    }
};

void AddSC_protected_zone()
{
    new protected_zone();
}
