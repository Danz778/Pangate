// SPDX-License-Identifier: GPL-3.0-or-later
// mod_hunter_pet_vendor
// Simple hunter pet vendor module for Legends of Azeroth Pandaria 5.4.8
// Sells hunter pets for gold / battle coins via a gossip NPC. Spawn the NPC with .npc add 900001

#include "Chat.h"
#include "Creature.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Pet.h"
#include "PetDefines.h"
#include "Log.h"
#include "ObjectMgr.h"
#include "WorldSession.h"
#include "GossipDef.h"
#include "Config.h"

#include <string>
#include <vector>

// Gossip sender/action constants for this module
enum HunterPetVendorGossip
{
    GOSSIP_SENDER_PET_VENDOR        = 1000,
    GOSSIP_ACTION_BUY_PET_BASE      = 2000,
    GOSSIP_ACTION_CLOSE             = 2001,
    GOSSIP_ACTION_CONFIRM_BASE     = 3000
};

// Pet entry + price (gold / battle coins) table. Edit this list to change available pets.
// priceCopper: gold price in copper (1 gold = 10000); 0 = not for sale with gold.
// priceBattleCoins: battle coins price; 0 = not for sale with battle coins, >0 = expensive pet bought with battle coins.
// Adjust creature IDs to valid tameable NPC entries in your world DB.
struct HunterPetForSale
{
    uint32 creatureEntry;
    uint32 priceCopper;      // price in copper (1 gold = 10000 copper); 0 = not for sale with gold
    uint32 priceBattleCoins; // price in battle coins; 0 = not for sale with battle coins
    char const* name;
    bool needsBeastMastery = false; // exotic pets: require Beast Mastery spec
    bool needsTome = false;         // Primal Direhorn: requires Ancient Tome of Dinomancy (item 94232)
};

// Battle coins (the PvP currency, Conquest Points) used to buy expensive hunter pets.
static constexpr uint32 HUNTER_PET_BATTLE_COIN_CURRENCY = 390;

static std::vector<HunterPetForSale> const& GetHunterPetsForSale()
{
    static std::vector<HunterPetForSale> pets =
    {
        // Common rares - bought with gold (reduced cost)
        { 50850, 100000, 0, "Savage" },                // Cat - The Jade Forest - 10g
        { 50885, 120000, 0, "Patrannache" },          // Crane - Valley of the Four Winds - 12g
        { 50854, 150000, 0, "Bloodtooth" },           // Turtle - Krasarang Wilds - 15g
        { 50998, 180000, 0, "Stompy" },               // Goat - Kun-Lai Summit - 18g
        { 50944, 200000, 0, "Bristlespine" },        // Porcupine - Kun-Lai Summit - 20g
        { 51013, 250000, 0, "Rockhide the Immovable" }, // Basilisk - Townlong Steppes - 25g
        // Expensive pets - bought with battle coins
        { 50859, 0, 25, "Glimmer", true },                   // Water Strider - The Jade Forest - 25 BC (BM)
        { 50960, 0, 25, "Hexapos", true },                   // Water Strider - Dread Wastes - 25 BC (BM)
        { 67820, 0, 35, "Bombyx", true },                    // Worm (Silkworm) - Krasarang Wilds - 35 BC (BM)
        { 50843, 0, 50, "Portent", true },                  // Quilen - Vale of Eternal Blossoms - 50 BC (BM)
        { 69946, 0, 60, "Hutia", true },                   // Spirit Beast (Porcupine) - Green - 60 BC (BM)
        { 69947, 0, 60, "Degu", true },                    // Spirit Beast (Porcupine) - Red - 60 BC (BM)
        { 69943, 0, 60, "Gumi", true },                    // Spirit Beast (Porcupine) - Blue - 60 BC (BM)
        { 69992, 0, 70, "Primal Direhorn Hatchling", true, true }, // 70 BC (BM, needs Tome)
        { 69983, 0, 90, "Primal Direhorn", true, true },
        { 69993, 0, 80, "Young Primal Devilsaur", true },
        { 70008, 0, 100, "Primal Devilsaur", true },
    };
    return pets;
}

class npc_hunter_pet_vendor : public CreatureScript
{
public:
    npc_hunter_pet_vendor() : CreatureScript("npc_hunter_pet_vendor") {}

    bool OnGossipHello(Player* player, Creature* creature) override
    {
        // Only hunters can buy hunter pets
        if (player->GetClass() != CLASS_HUNTER)
        {
            ChatHandler(player->GetSession()).SendSysMessage("Only hunters can purchase hunter pets from me.");
            creature->MonsterWhisper("You are not a hunter. Come back when you are.", player->GetGUID());
            return true;
        }

        player->PlayerTalkClass->ClearMenus();

        uint32 action = GOSSIP_ACTION_BUY_PET_BASE;
        for (auto const& pet : GetHunterPetsForSale())
        {
            std::string text = "|cff00ff00" + std::string(pet.name) + "|r - ";
            if (pet.priceBattleCoins > 0)
                text += std::to_string(pet.priceBattleCoins) + " Battle Coins";
            else
            {
                uint32 gold = pet.priceCopper / 10000;
                uint32 silver = (pet.priceCopper % 10000) / 100;
                uint32 copper = pet.priceCopper % 100;
                text += std::to_string(gold) + "g " + std::to_string(silver) + "s " + std::to_string(copper) + "c";
            }
            if (pet.needsBeastMastery)
                text += " |cffff0000[Beast Mastery]|r";
            if (pet.needsTome)
                text += " |cffff0000[Needs Tome of Dinomancy]|r";
            player->ADD_GOSSIP_ITEM(pet.priceBattleCoins > 0 ? GOSSIP_ICON_BATTLE : GOSSIP_ICON_MONEY, text.c_str(), GOSSIP_SENDER_PET_VENDOR, action);
            ++action;
        }

        player->ADD_GOSSIP_ITEM(GOSSIP_ICON_TALK, "Nevermind.", GOSSIP_SENDER_PET_VENDOR, GOSSIP_ACTION_CLOSE);
        player->PlayerTalkClass->SendGossipMenu(1, creature->GetGUID());
        return true;
    }

    bool OnGossipSelect(Player* player, Creature* creature, uint32 sender, uint32 action) override
    {
        if (sender != GOSSIP_SENDER_PET_VENDOR)
            return false;

        if (action == GOSSIP_ACTION_CLOSE)
        {
            player->PlayerTalkClass->CloseGossip();
            return true;
        }

        if (action < GOSSIP_ACTION_BUY_PET_BASE)
            return false;

        // Pet actions use GOSSIP_ACTION_BUY_PET_BASE + index; battle coin confirmations use GOSSIP_ACTION_CONFIRM_BASE + index
        uint32 index;
        if (action >= GOSSIP_ACTION_CONFIRM_BASE)
            index = action - GOSSIP_ACTION_CONFIRM_BASE;
        else
            index = action - GOSSIP_ACTION_BUY_PET_BASE;
        auto const& pets = GetHunterPetsForSale();
        if (index >= pets.size())
            return false;

        HunterPetForSale const& petInfo = pets[index];

        // Re-check class (in case something changed)
        if (player->GetClass() != CLASS_HUNTER)
        {
            ChatHandler(player->GetSession()).SendSysMessage("Only hunters can buy hunter pets.");
            player->PlayerTalkClass->CloseGossip();
            return true;
        }

        // Expensive pets are bought with battle coins after confirmation
        if (petInfo.priceBattleCoins > 0)
        {
            // Battle coin purchases require an explicit confirmation first
            if (action != GOSSIP_ACTION_CONFIRM_BASE + index)
            {
                std::string confirmText = "Confirm purchase of \"" + petInfo.name + "\" for " + std::to_string(petInfo.priceBattleCoins) + " Battle Coins?";
                player->ADD_GOSSIP_ITEM(GOSSIP_ICON_MONEY, confirmText.c_str(), GOSSIP_SENDER_PET_VENDOR, GOSSIP_ACTION_CONFIRM_BASE + index);
                player->PlayerTalkClass->SendGossipMenu(1, creature->GetGUID());
                return true;
            }

            // Exotic pets require Beast Mastery spec
            if (petInfo.needsBeastMastery && player->GetSpecialization() != SPEC_HUNTER_BEAST_MASTERY)
            {
                ChatHandler(player->GetSession()).SendSysMessage("Only Beast Mastery hunters can tame exotic pets like this one.");
                player->PlayerTalkClass->SendGossipMenu(1, creature->GetGUID());
                return true;
            }

            // Primal Direhorn requires the Ancient Tome of Dinomancy
            if (petInfo.needsTome && !player->HasItem(94232))
            {
                // refund battle coins since requirements are not met
                player->ModifyCurrency(HUNTER_PET_BATTLE_COIN_CURRENCY, (int32)petInfo.priceBattleCoins);
                ChatHandler(player->GetSession()).SendSysMessage("You need the Ancient Tome of Dinomancy to buy this pet.");
                player->PlayerTalkClass->SendGossipMenu(1, creature->GetGUID());
                return true;
            }

            // Check battle coins balance (Conquest Points as battle coins)
            if (!player->HasCurrency(HUNTER_PET_BATTLE_COIN_CURRENCY, petInfo.priceBattleCoins))
            {
                ChatHandler(player->GetSession()).SendSysMessage("You do not have enough Battle Coins for this pet.");
                player->PlayerTalkClass->SendGossipMenu(1, creature->GetGUID());
                return true;
            }
            player->ModifyCurrency(HUNTER_PET_BATTLE_COIN_CURRENCY, -(int32)petInfo.priceBattleCoins);

            // Check if player already has a pet out
            if (player->GetPet())
            {
                ChatHandler(player->GetSession()).SendSysMessage("You already have an active pet. Dismiss it first.");
                player->PlayerTalkClass->SendGossipMenu(1, creature->GetGUID());
                return true;
            }

            Pet* pet = player->CreateTamedPetFrom(petInfo.creatureEntry);
            if (!pet)
            {
                player->ModifyCurrency(HUNTER_PET_BATTLE_COIN_CURRENCY, (int32)petInfo.priceBattleCoins);
                ChatHandler(player->GetSession()).SendSysMessage("Failed to create pet. Please try again.");
                player->PlayerTalkClass->CloseGossip();
                return true;
            }

            float x, y, z;
            player->GetClosePoint(x, y, z, player->GetObjectSize(), PET_FOLLOW_DIST, M_PI);
            if (!pet->LoadPetFromDB(PET_LOAD_BY_ENTRY, petInfo.creatureEntry, nullptr))
            {
                pet = player->SummonPet(petInfo.creatureEntry, x, y, z, player->GetOrientation(), 0);
            }

            if (!pet)
            {
                player->ModifyCurrency(HUNTER_PET_BATTLE_COIN_CURRENCY, (int32)petInfo.priceBattleCoins);
                ChatHandler(player->GetSession()).SendSysMessage("Failed to summon pet. Please try again.");
                player->PlayerTalkClass->CloseGossip();
                return true;
            }

            ChatHandler(player->GetSession()).SendSysMessage("You have purchased a new hunter pet with Battle Coins!");
            player->PlayerTalkClass->CloseGossip();
            return true;
        }

        // Check gold
        if (player->GetMoney() < petInfo.priceCopper)
        {
            ChatHandler(player->GetSession()).SendSysMessage("You do not have enough gold for this pet.");
            player->PlayerTalkClass->SendGossipMenu(1, creature->GetGUID());
            return true;
        }

        // Check if player already has a pet out
        if (player->GetPet())
        {
            ChatHandler(player->GetSession()).SendSysMessage("You already have an active pet. Dismiss it first.");
            player->PlayerTalkClass->SendGossipMenu(1, creature->GetGUID());
            return true;
        }

        // Deduct gold
        player->ModifyMoney(-int32(petInfo.priceCopper));

        // Create and summon the tamed pet
        // Use CreateTamedPetFrom with the creature entry, then summon it
        Pet* pet = player->CreateTamedPetFrom(petInfo.creatureEntry);
        if (!pet)
        {
            // Refund if pet creation failed
            player->ModifyMoney(int32(petInfo.priceCopper));
            ChatHandler(player->GetSession()).SendSysMessage("Failed to create pet. Please try again.");
            player->PlayerTalkClass->CloseGossip();
            return true;
        }

        // Place pet near player and summon
        float x, y, z;
        player->GetClosePoint(x, y, z, player->GetObjectSize(), PET_FOLLOW_DIST, M_PI);
        if (!pet->LoadPetFromDB(PET_LOAD_BY_ENTRY, petInfo.creatureEntry, nullptr))
        {
            // Fallback: try to summon via player's SummonPet if LoadPetFromDB fails
            pet = player->SummonPet(petInfo.creatureEntry, x, y, z, player->GetOrientation(), 0);
        }

        if (!pet)
        {
            player->ModifyMoney(int32(petInfo.priceCopper));
            ChatHandler(player->GetSession()).SendSysMessage("Failed to summon pet. Please try again.");
            player->PlayerTalkClass->CloseGossip();
            return true;
        }

        ChatHandler(player->GetSession()).SendSysMessage("You have purchased a new hunter pet!");
        player->PlayerTalkClass->CloseGossip();
        return true;
    }
};

void AddSC_mod_hunter_pet_vendor()
{
    new npc_hunter_pet_vendor();
}
