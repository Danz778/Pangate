// SPDX-License-Identifier: GPL-3.0-or-later
// mod_hunter_pet_vendor
// Simple hunter pet vendor module for Legends of Azeroth Pandaria 5.4.8
// Sells hunter pets for gold / battle coins via a gossip NPC. Spawn the NPC with .npc add 900001

#include "Chat.h"
#include "Creature.h"
#include "DatabaseEnv.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Pet.h"
#include "PetDefines.h"
#include "ObjectMgr.h"
#include "WorldSession.h"
#include "GossipDef.h"
#include "ScriptedGossip.h"
#include "Map.h"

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
// priceBattleCoins: battle coins (account.dp donation coins) price; 0 = not for sale with coins,
// >0 = expensive pet bought with battle coins.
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

// Battle coins are the account-wide donation coins (account.dp in the auth DB),
// the same currency the in-game shop charges. They are deliberately not a PvP
// currency: buying a pet must never spend Conquest/Honor Points.
namespace
{
    uint32 GetAccountBattleCoins(Player* player)
    {
        WorldSession* session = player->GetSession();
        if (!session)
            return 0;

        QueryResult result = LoginDatabase.PQuery("SELECT dp FROM account WHERE id = %u", session->GetAccountId());
        if (!result)
            return 0;

        return result->Fetch()[0].GetUInt32();
    }

    bool HasAccountBattleCoins(Player* player, uint32 cost)
    {
        return GetAccountBattleCoins(player) >= cost;
    }

    void AddAccountBattleCoins(Player* player, uint32 amount)
    {
        WorldSession* session = player->GetSession();
        if (!session || !amount)
            return;

        LoginDatabase.DirectPExecute("UPDATE account SET dp = dp + %u WHERE id = %u", amount, session->GetAccountId());
    }

    // The guarded UPDATE keeps the balance from going negative even if the
    // balance changed after the menu was built. A failure is refunded so the
    // purchase is all-or-nothing.
    bool TakeAccountBattleCoins(Player* player, uint32 cost)
    {
        WorldSession* session = player->GetSession();
        if (!session)
            return false;

        uint32 before = GetAccountBattleCoins(player);
        if (before < cost)
            return false;

        LoginDatabase.DirectPExecute("UPDATE account SET dp = dp - %u WHERE id = %u AND dp >= %u",
            cost, session->GetAccountId(), cost);

        if (GetAccountBattleCoins(player) != before - cost)
        {
            AddAccountBattleCoins(player, cost);
            return false;
        }

        return true;
    }
}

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

// Sizes the active pet slots from the Call Pet spells, then falls back to the
// first empty active slot when the spellbook is missing them.
static int8 FindFreePetSlot(Player* player)
{
    // GetSlotForNewPet() sizes the active slots from the Call Pet spells
    // (883, 83242-83245). Custom realms do not always teach those spells, so
    // it returns -1 even when every slot is empty and the purchase was refused.
    int8 slot = player->GetSlotForNewPet();
    if (slot != -1)
        return slot;

    for (int8 i = PET_SLOT_ACTIVE_FIRST; i <= PET_SLOT_ACTIVE_LAST; ++i)
        if (!player->GetPetIdBySlot(uint8(i)))
            return i;

    return -1;
}

// Creates a real, persistent hunter pet in a free active slot.
// Mirrors Spell::EffectTameCreature (SpellEffects.cpp) and BotFactory's taming flow.
static Pet* CreateHunterPet(Player* player, uint32 creatureEntry)
{
    int8 newPetSlot = FindFreePetSlot(player);
    if (newPetSlot == -1)
        return nullptr;

    Pet* pet = player->CreateTamedPetFrom(creatureEntry, 0);
    if (!pet)
        return nullptr;

    float x, y, z;
    player->GetClosePoint(x, y, z, pet->GetObjectSize(), PET_FOLLOW_DIST, pet->GetFollowAngle());
    pet->Relocate(x, y, z, player->GetOrientation());

    pet->GetMap()->AddToMap(pet->ToCreature());
    player->SetMinion(pet, true);
    pet->InitTalentForLevel();

    player->AddNewPet(newPetSlot, pet);
    player->SetCurrentPetId(pet->GetCharmInfo()->GetPetNumber());
    pet->SavePetToDB();
    player->PetSpellInitialize();
    player->GetSession()->SendPetList(ObjectGuid::Empty, PET_SLOT_ACTIVE_FIRST, PET_SLOT_ACTIVE_LAST);

    return pet;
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
            creature->Whisper("You are not a hunter. Come back when you are.", LANG_UNIVERSAL, player);
            return true;
        }

        ClearGossipMenuFor(player);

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
            AddGossipItemFor(player, pet.priceBattleCoins > 0 ? GOSSIP_ICON_BATTLE : GOSSIP_ICON_MONEY_BAG, text, GOSSIP_SENDER_PET_VENDOR, action);
            ++action;
        }

        AddGossipItemFor(player, GOSSIP_ICON_TALK, "Nevermind.", GOSSIP_SENDER_PET_VENDOR, GOSSIP_ACTION_CLOSE);
        SendGossipMenuFor(player, 1, creature);
        return true;
    }

    bool OnGossipSelect(Player* player, Creature* creature, uint32 sender, uint32 action) override
    {
        if (sender != GOSSIP_SENDER_PET_VENDOR)
            return false;

        if (action == GOSSIP_ACTION_CLOSE)
        {
            CloseGossipMenuFor(player);
            return true;
        }

        // Pet actions use GOSSIP_ACTION_BUY_PET_BASE + index; battle coin confirmations use GOSSIP_ACTION_CONFIRM_BASE + index
        uint32 index;
        bool confirmed = false;
        if (action >= GOSSIP_ACTION_CONFIRM_BASE)
        {
            index = action - GOSSIP_ACTION_CONFIRM_BASE;
            confirmed = true;
        }
        else
        {
            index = action - GOSSIP_ACTION_BUY_PET_BASE;
        }

        auto const& pets = GetHunterPetsForSale();
        if (index >= pets.size())
            return false;

        HunterPetForSale const& petInfo = pets[index];

        // Re-check class (in case something changed)
        if (player->GetClass() != CLASS_HUNTER)
        {
            ChatHandler(player->GetSession()).SendSysMessage("Only hunters can buy hunter pets.");
            CloseGossipMenuFor(player);
            return true;
        }

        // Expensive pets are bought with battle coins after confirmation
        if (petInfo.priceBattleCoins > 0)
        {
            // Battle coin purchases require an explicit confirmation first
            if (!confirmed)
            {
                ClearGossipMenuFor(player);
                std::string confirmText = std::string("Confirm purchase of \"") + petInfo.name + "\" for " + std::to_string(petInfo.priceBattleCoins) + " Battle Coins?";
                AddGossipItemFor(player, GOSSIP_ICON_MONEY_BAG, confirmText, GOSSIP_SENDER_PET_VENDOR, GOSSIP_ACTION_CONFIRM_BASE + index);
                SendGossipMenuFor(player, 1, creature);
                return true;
            }

            // Exotic pets require Beast Mastery spec
            if (petInfo.needsBeastMastery && player->GetSpecialization() != SPEC_HUNTER_BEAST_MASTERY)
            {
                ChatHandler(player->GetSession()).SendSysMessage("Only Beast Mastery hunters can tame exotic pets like this one.");
                CloseGossipMenuFor(player);
                return true;
            }

            // Primal Direhorn requires the Ancient Tome of Dinomancy
            if (petInfo.needsTome && !player->HasItemCount(94232))
            {
                ChatHandler(player->GetSession()).SendSysMessage("You need the Ancient Tome of Dinomancy to buy this pet.");
                CloseGossipMenuFor(player);
                return true;
            }

            // Check battle coins balance (account.dp donation coins, not Conquest)
            if (!HasAccountBattleCoins(player, petInfo.priceBattleCoins))
            {
                ChatHandler(player->GetSession()).SendSysMessage("You do not have enough Battle Coins for this pet.");
                CloseGossipMenuFor(player);
                return true;
            }

            // Check if player already has a pet out
            if (player->GetPet())
            {
                ChatHandler(player->GetSession()).SendSysMessage("You already have an active pet. Dismiss it first.");
                CloseGossipMenuFor(player);
                return true;
            }

            // Make sure there is a free active pet slot before taking payment
            if (FindFreePetSlot(player) == -1)
            {
                ChatHandler(player->GetSession()).SendSysMessage("You have no free stable slot for another pet.");
                CloseGossipMenuFor(player);
                return true;
            }

            if (!TakeAccountBattleCoins(player, petInfo.priceBattleCoins))
            {
                ChatHandler(player->GetSession()).SendSysMessage("You do not have enough Battle Coins for this pet.");
                CloseGossipMenuFor(player);
                return true;
            }

            if (!CreateHunterPet(player, petInfo.creatureEntry))
            {
                AddAccountBattleCoins(player, petInfo.priceBattleCoins);
                ChatHandler(player->GetSession()).SendSysMessage("Failed to create pet. Please try again.");
                CloseGossipMenuFor(player);
                return true;
            }

            ChatHandler(player->GetSession()).SendSysMessage("You have purchased a new hunter pet with Battle Coins!");
            CloseGossipMenuFor(player);
            return true;
        }

        // Check gold
        if (player->GetMoney() < petInfo.priceCopper)
        {
            ChatHandler(player->GetSession()).SendSysMessage("You do not have enough gold for this pet.");
            CloseGossipMenuFor(player);
            return true;
        }

        // Check if player already has a pet out
        if (player->GetPet())
        {
            ChatHandler(player->GetSession()).SendSysMessage("You already have an active pet. Dismiss it first.");
            CloseGossipMenuFor(player);
            return true;
        }

        // Make sure there is a free active pet slot before taking payment
        if (FindFreePetSlot(player) == -1)
        {
            ChatHandler(player->GetSession()).SendSysMessage("You have no free stable slot for another pet.");
            CloseGossipMenuFor(player);
            return true;
        }

        // Deduct gold
        player->ModifyMoney(-int32(petInfo.priceCopper));

        // Create and summon the tamed pet
        if (!CreateHunterPet(player, petInfo.creatureEntry))
        {
            // Refund if pet creation failed
            player->ModifyMoney(int32(petInfo.priceCopper));
            ChatHandler(player->GetSession()).SendSysMessage("Failed to create pet. Please try again.");
            CloseGossipMenuFor(player);
            return true;
        }

        ChatHandler(player->GetSession()).SendSysMessage("You have purchased a new hunter pet!");
        CloseGossipMenuFor(player);
        return true;
    }
};

void AddSC_mod_hunter_pet_vendor()
{
    new npc_hunter_pet_vendor();
}
