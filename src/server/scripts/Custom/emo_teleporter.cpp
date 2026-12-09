// SPDX-License-Identifier: GPL-3.0-or-later
#include "ScriptPCH.h"
#include "SpellMgr.h"

struct struktura
{
    uint32 menu_id, next_menu_id;
    uint8 icon;
    std::string name;
    uint32 cost;
    uint8 level, faction; // 0 Both, 1 Horde, 2 Ally
    uint32 map;
    float x, y, z, o;
};
typedef struct struktura Lokacii;

// Menu ids. Entries sharing a menu_id must stay adjacent: Custom_GetMenu stops
// scanning as soon as it meets a different menu_id after it started matching.
enum eMenu : uint32
{
    MENU_MAIN               = 1,
    MENU_CITIES             = 10,

    MENU_DUNGEONS           = 4,
    MENU_DUNGEONS_VANILLA   = 11,
    MENU_DUNGEONS_TBC       = 12,
    MENU_DUNGEONS_WOTLK     = 13,
    MENU_DUNGEONS_CATA      = 14,
    MENU_DUNGEONS_MOP       = 15,

    MENU_RAIDS              = 5,
    MENU_RAIDS_VANILLA      = 16,
    MENU_RAIDS_TBC          = 17,
    MENU_RAIDS_WOTLK        = 18,
    MENU_RAIDS_CATA         = 19,
    MENU_RAIDS_MOP          = 20,

    MENU_WORLD_BOSSES       = 6,

    MENU_ZONES_EK           = 100,
    MENU_ZONES_KALIMDOR     = 101,
    MENU_ZONES_OUTLAND      = 102,
    MENU_ZONES_NORTHREND    = 103,
    MENU_ZONES_PANDARIA     = 104,
    MENU_ZONES_CATA         = 105,

    MENU_PVP                = 200,

    MENU_SERVICES           = 300,
    MENU_SERVICES_BUFFS     = 301,
    MENU_SERVICES_CONSUMABLES = 302,
    MENU_SERVICES_PROFESSIONS = 303,
};

static constexpr uint8 ICON_TELE    = 2; // faction crest, used for teleports
static constexpr uint8 ICON_MENU    = 3; // plain menu entry
static constexpr uint8 ICON_DUNGEON = 9; // dungeon/raid/pvp buttons
static constexpr uint8 ICON_BACK    = 7; // back arrow
static constexpr uint8 ICON_SERVICE = 6; // money bag, paid services

// A service row stores SVC_BASE + action in its map field. Actions below 100 are
// SVC_* codes; larger values are a spell id applied as one aura (consumables, food).
static constexpr uint32 SVC_BASE = 0x40000000;
enum eServiceAction : uint32
{
    SVC_REPAIR          = 1,
    SVC_HEAL            = 2,
    SVC_RESURRECT_SICK  = 3,
    SVC_MAX_SKILL       = 4,
    SVC_RIDING          = 5,
    SVC_RAID_BUFFS      = 6,
    SVC_OPEN_GLYPHS     = 7,
    SVC_FREE_MOUNT      = 8,
    SVC_TRIAL_FLASHS    = 11, // 9, 10 reserved
    SVC_TRIAL_RAID      = 12,
    SVC_TRIAL_XP        = 13,
    SVC_HUNTER_PET      = 14, // summon the hunter pet vendor (sells permanent pets)
    SVC_TRANSMOG        = 15, // summon the transmogrification NPC
};

// Profession submenu uses its own sender so its actions (indexes into
// profession_opening) never collide with the pandariq row indexes.
static constexpr uint32 GOSSIP_SENDER_PROFESSION_OPEN = 500;
static constexpr uint32 PROFESSION_OPEN_BACK = 999;

// Starter (apprentice) spells. These only open the profession; the boost
// tokens from boost_profession.cpp are what raise the skill to 600.
struct ProfessionOpening
{
    char const* name;
    uint32 spell;
    uint32 cost;
};

static const ProfessionOpening profession_opening[] =
{
    { "Alchemy",         2259,  0 },
    { "Blacksmithing",   2018,  0 },
    { "Cooking",         2550,  0 },
    { "Enchanting",      7411,  0 },
    { "Engineering",     4036,  0 },
    { "First Aid",       3273,  0 },
    { "Fishing",         7620,  0 },
    { "Herbalism",       2366,  0 },
    { "Inscription",     45357, 0 },
    { "Jewelcrafting",   25229, 0 },
    { "Leatherworking",  2108,  0 },
    { "Mining",          2575,  0 },
    { "Skinning",        8613,  0 },
    { "Tailoring",       3908,  0 },
    { "Archaeology",     78670, 0 },
};

static constexpr uint32 PROFESSION_OPEN_COUNT = sizeof(profession_opening) / sizeof(*profession_opening);

// Opening a profession costs 200 silver (2000 copper).
static constexpr uint32 PROFESSION_OPEN_COST = 2000;

//	{menu_id, next_menu_id, icon, name, cost, level, faction, map, x, y, z, o}
Lokacii pandariq [] = // key = i & Key
{
    // Main menu
    {MENU_MAIN, MENU_CITIES,            ICON_MENU,    "|TInterface/ICONS/Achievement_bg_masterofallbgs:32:32|t|r|cff040414 Cities",           0,  0,  0, 0, 0, 0, 0, 0},
    {MENU_MAIN, MENU_ZONES_EK,          ICON_MENU,    "|TInterface/ICONS/Achievement_Zone_EasternKingdoms_01:32:32|t|r|cff040414 Eastern Kingdoms", 0,  0,  0, 0, 0, 0, 0, 0},
    {MENU_MAIN, MENU_ZONES_KALIMDOR,    ICON_MENU,    "|TInterface/ICONS/Achievement_Zone_Kalimdor_01:32:32|t|r|cff040414 Kalimdor",         0,  0,  0, 0, 0, 0, 0, 0},
    {MENU_MAIN, MENU_ZONES_OUTLAND,     ICON_MENU,    "|TInterface/ICONS/Achievement_Zone_Outland_01:32:32|t|r|cff040414 Outland",          0, 58,  0, 0, 0, 0, 0, 0},
    {MENU_MAIN, MENU_ZONES_NORTHREND,   ICON_MENU,    "|TInterface/ICONS/Achievement_Zone_Northrend_01:32:32|t|r|cff040414 Northrend",        0, 68,  0, 0, 0, 0, 0, 0},
    {MENU_MAIN, MENU_ZONES_CATA,        ICON_MENU,    "|TInterface/ICONS/achievement_zone_cataclysm:32:32|t|r|cff040414 Cataclysm",        0, 80,  0, 0, 0, 0, 0, 0},
    {MENU_MAIN, MENU_ZONES_PANDARIA,    ICON_MENU,    "|TInterface/ICONS/achievement_zone_jadeforest:32:32|t|r|cff040414 Pandaria",         0, 85,  0, 0, 0, 0, 0, 0},
    {MENU_MAIN, MENU_DUNGEONS,          ICON_DUNGEON, "|TInterface/ICONS/INV_Misc_Key_02:32:32|t|r|cff040414 Dungeons",         0,  0,  0, 0, 0, 0, 0, 0},
    {MENU_MAIN, MENU_RAIDS,             ICON_DUNGEON, "|TInterface/ICONS/INV_Misc_Key_03:32:32|t|r|cff040414 Raids",            0,  0,  0, 0, 0, 0, 0, 0},
    {MENU_MAIN, MENU_WORLD_BOSSES,      ICON_DUNGEON, "|TInterface/ICONS/Achievement_Boss_Anubarak:32:32|t|r|cff040414 World Bosses",     0,  0,  0, 0, 0, 0, 0, 0},
    {MENU_MAIN, MENU_SERVICES,          ICON_SERVICE, "|TInterface/ICONS/INV_Misc_Coin_01:32:32|t|r|cff040414 Services",         0,  0,  0, 0, 0, 0, 0, 0},
    {MENU_MAIN, MENU_PVP,               ICON_DUNGEON, "|TInterface/ICONS/Achievement_PVP_A_A:32:32|t|r|cff040414 PvP",              0,  0,  0, 0, 0, 0, 0, 0},

    // Cities
    {MENU_CITIES, 0, ICON_TELE, "Darnassus",         0,  0, 2,   1,  9949.56f,   2284.21f,  1341.40f, 1.59587f},
    {MENU_CITIES, 0, ICON_TELE, "Dalaran",           0, 67, 0, 571,  5804.15f,    624.77f,   647.77f, 1.64000f},
    {MENU_CITIES, 0, ICON_TELE, "Exodar",            0,  0, 2, 530, -3864.92f, -11643.70f,  -137.64f, 5.50862f},
    {MENU_CITIES, 0, ICON_TELE, "Ironforge",         0,  0, 2,   0, -4918.88f,   -940.41f,   501.56f, 5.42347f},
    {MENU_CITIES, 0, ICON_TELE, "Orgrimmar",         0,  0, 1,   1,  1569.97f,  -4397.41f,    16.05f, 0.54303f},
    {MENU_CITIES, 0, ICON_TELE, "Shattrath",         0, 57, 0, 530, -1838.16f,   5301.79f,   -12.43f, 5.95170f},
    {MENU_CITIES, 0, ICON_TELE, "Shrine of Two Moons",   0, 85, 1, 870, 1678.71f,  931.31f,  471.42f, 0.16063f},
    {MENU_CITIES, 0, ICON_TELE, "Shrine of Seven Stars", 0, 85, 2, 870,  821.63f,  253.31f,  503.92f, 3.74204f},
    {MENU_CITIES, 0, ICON_TELE, "Silvermoon City",   0,  0, 1, 530,  9487.69f,  -7279.20f,    14.29f, 6.16478f},
    {MENU_CITIES, 0, ICON_TELE, "Stormwind",         0,  0, 2,   0, -8833.07f,    622.78f,    93.93f, 0.67710f},
    {MENU_CITIES, 0, ICON_TELE, "Thunder Bluff",     0,  0, 1,   1, -1277.37f,    124.80f,   131.29f, 5.22274f},
    {MENU_CITIES, 0, ICON_TELE, "Undercity",         0,  0, 1,   0,  1584.07f,    241.99f,   -52.15f, 0.04965f},
    {MENU_CITIES, MENU_MAIN, ICON_BACK, "Back",      0,  0, 0, 0, 0, 0, 0, 0},

    // Dungeons hub
    {MENU_DUNGEONS, MENU_DUNGEONS_VANILLA, ICON_DUNGEON, "Vanilla (1-60)",   0,  0, 0, 0, 0, 0, 0, 0},
    {MENU_DUNGEONS, MENU_DUNGEONS_TBC,     ICON_DUNGEON, "Burning Crusade",  0, 58, 0, 0, 0, 0, 0, 0},
    {MENU_DUNGEONS, MENU_DUNGEONS_WOTLK,   ICON_DUNGEON, "Wrath of the Lich King", 0, 68, 0, 0, 0, 0, 0, 0},
    {MENU_DUNGEONS, MENU_DUNGEONS_CATA,    ICON_DUNGEON, "Cataclysm",        0, 80, 0, 0, 0, 0, 0, 0},
    {MENU_DUNGEONS, MENU_DUNGEONS_MOP,     ICON_DUNGEON, "Mists of Pandaria", 0, 85, 0, 0, 0, 0, 0, 0},
    {MENU_DUNGEONS, MENU_MAIN,             ICON_BACK,    "Back",             0,  0, 0, 0, 0, 0, 0, 0},

    // Dungeons: vanilla
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "Blackfathom Deeps",   0, 21, 0,   1,  4249.99f,    740.10f,   -25.67f, 1.34062f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "Blackrock Depths",    0, 53, 0,   0, -7179.34f,   -921.21f,   165.82f, 5.09599f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "Blackrock Spire",     0, 57, 0,   0, -7527.05f,  -1226.77f,   285.73f, 5.29626f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "Dire Maul",           0, 55, 0,   1, -3520.14f,   1119.38f,   161.03f, 4.70454f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "Gnomeregan",          0, 25, 0,   0, -5163.54f,    925.42f,   257.18f, 1.57423f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "Maraudon",            0, 45, 0,   1, -1421.42f,   2907.83f,   137.42f, 1.70718f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "Ragefire Chasm",      0, 15, 0,   1,  1811.78f,  -4410.50f,   -18.47f, 5.20165f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "Razorfen Downs",      0, 34, 0,   1, -4657.30f,  -2519.35f,    81.05f, 4.54808f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "Razorfen Kraul",      0, 24, 0,   1, -4470.28f,  -1677.77f,    81.39f, 1.16302f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "Scarlet Monastery",   0, 32, 0,   0,  2873.15f,   -764.52f,   160.33f, 5.10447f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "Scholomance",         0, 55, 0,   0,  1269.64f,  -2556.21f,    93.61f, 0.62062f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "Shadowfang Keep",     0, 18, 0,   0,  -234.68f,   1561.63f,    76.89f, 1.24031f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "Stratholme",          0, 55, 0,   0,  3352.92f,  -3379.03f,   144.78f, 6.25978f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "Sunken Temple",       0, 47, 0,   0, -10177.90f, -3994.90f,  -111.24f, 6.01885f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "The Deadmines",       0, 17, 0,   0, -11209.60f,  1666.54f,    24.70f, 1.42053f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "The Stockade",        0, 22, 0,   0, -8799.15f,    832.72f,    97.63f, 6.04085f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "Uldaman",             0, 37, 0,   0, -6071.37f,  -2955.16f,   209.78f, 0.01571f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "Wailing Caverns",     0, 17, 0,   1,  -731.61f,  -2218.39f,    17.03f, 2.78486f},
    {MENU_DUNGEONS_VANILLA, 0, ICON_TELE, "Zul'Farrak",          0, 35, 0,   1, -6801.19f,  -2893.02f,     9.00f, 0.15864f},
    {MENU_DUNGEONS_VANILLA, MENU_DUNGEONS, ICON_BACK, "Back",    0,  0, 0, 0, 0, 0, 0, 0},

    // Dungeons: The Burning Crusade
    {MENU_DUNGEONS_TBC, 0, ICON_TELE, "Auchindoun",           0, 64, 0, 530, -3324.49f,  4943.45f, -101.24f, 4.63901f},
    {MENU_DUNGEONS_TBC, 0, ICON_TELE, "Caverns of Time",      0, 66, 0,   1, -8369.65f, -4253.11f, -204.27f, 3.57793f},
    {MENU_DUNGEONS_TBC, 0, ICON_TELE, "Coilfang Reservoir",   0, 62, 0, 530,   738.87f,  6865.77f,  -69.47f, 6.27655f},
    {MENU_DUNGEONS_TBC, 0, ICON_TELE, "Hellfire Citadel",     0, 59, 0, 530,  -347.29f,  3089.82f,   21.39f, 5.68114f},
    {MENU_DUNGEONS_TBC, 0, ICON_TELE, "Magisters' Terrace",   0, 70, 0, 530, 12884.60f, -7317.69f,   65.50f, 4.79900f},
    {MENU_DUNGEONS_TBC, 0, ICON_TELE, "Tempest Keep",         0, 70, 0, 530,  3099.36f,  1518.73f,  190.30f, 4.72592f},
    {MENU_DUNGEONS_TBC, MENU_DUNGEONS, ICON_BACK, "Back",     0,  0, 0, 0, 0, 0, 0, 0},

    // Dungeons: Wrath of the Lich King
    {MENU_DUNGEONS_WOTLK, 0, ICON_TELE, "Azjol-Nerub",                 0, 73, 0, 571,  3707.86f,  2150.23f,    36.76f, 3.22000f},
    {MENU_DUNGEONS_WOTLK, 0, ICON_TELE, "Drak'Tharon Keep",            0, 74, 0, 571,  4774.60f, -2032.92f,   229.15f, 1.59000f},
    {MENU_DUNGEONS_WOTLK, 0, ICON_TELE, "Gundrak",                     0, 71, 0, 571,  6898.72f, -4584.94f,   451.12f, 2.34455f},
    {MENU_DUNGEONS_WOTLK, 0, ICON_TELE, "Halls of Lightning",          0, 79, 0, 571,  9136.52f, -1311.81f,  1066.29f, 5.19113f},
    {MENU_DUNGEONS_WOTLK, 0, ICON_TELE, "Halls of Stone",              0, 77, 0, 571,  8922.12f, -1009.16f,  1039.56f, 1.57044f},
    {MENU_DUNGEONS_WOTLK, 0, ICON_TELE, "Icecrown Citadel Dungeons",   0, 79, 0, 571,  5643.16f,  2028.81f,   798.27f, 4.60242f},
    {MENU_DUNGEONS_WOTLK, 0, ICON_TELE, "The Culling of Stratholme",   0, 79, 0,   1, -8756.39f, -4440.68f,  -199.49f, 4.66289f},
    {MENU_DUNGEONS_WOTLK, 0, ICON_TELE, "The Nexus Dungeons",          0, 71, 0, 571,  3782.89f,  6965.23f,   105.09f, 6.14194f},
    {MENU_DUNGEONS_WOTLK, 0, ICON_TELE, "The Violet Hold",             0, 75, 0, 571,  5693.08f,   502.59f,   652.67f, 4.02290f},
    {MENU_DUNGEONS_WOTLK, 0, ICON_TELE, "Trial of the Champion",       0, 79, 0, 571,  8590.95f,   791.79f,   558.24f, 3.13127f},
    {MENU_DUNGEONS_WOTLK, 0, ICON_TELE, "Utgarde Keep",                0, 69, 0, 571,  1219.72f, -4865.28f,    41.25f, 0.31323f},
    {MENU_DUNGEONS_WOTLK, 0, ICON_TELE, "Utgarde Pinnacle",            0, 75, 0, 571,  1259.33f, -4852.02f,   215.76f, 3.48293f},
    {MENU_DUNGEONS_WOTLK, MENU_DUNGEONS, ICON_BACK, "Back",            0,  0, 0, 0, 0, 0, 0, 0},

    // Dungeons: Cataclysm
    {MENU_DUNGEONS_CATA, 0, ICON_TELE, "Blackrock Caverns",        0, 80, 0,   0, -7571.42f, -1320.84f,   245.54f, 4.82323f},
    {MENU_DUNGEONS_CATA, 0, ICON_TELE, "End Time",                 0, 85, 0,   1, -8296.45f, -4458.88f,  -208.44f, 0.37515f},
    {MENU_DUNGEONS_CATA, 0, ICON_TELE, "Grim Batol",               0, 80, 0,   0, -4053.51f, -3447.71f,   283.40f, 0.27850f},
    {MENU_DUNGEONS_CATA, 0, ICON_TELE, "Halls of Origination",     0, 83, 0,   1, -10210.50f, -1837.61f,   20.13f, 3.14945f},
    {MENU_DUNGEONS_CATA, 0, ICON_TELE, "Hour of Twilight",         0, 85, 0,   1, -8289.69f, -4580.73f,  -225.66f, 4.56163f},
    {MENU_DUNGEONS_CATA, 0, ICON_TELE, "Lost City of the Tol'vir", 0, 83, 0,   1, -10679.70f, -1307.10f,  17.34f, 3.40863f},
    {MENU_DUNGEONS_CATA, 0, ICON_TELE, "Shadowfang Keep (Heroic)", 0, 85, 0,   0,  -234.68f,   1561.63f,   76.89f, 1.24031f},
    {MENU_DUNGEONS_CATA, 0, ICON_TELE, "The Deadmines (Heroic)",   0, 85, 0,   0, -11209.60f,  1666.54f,   24.70f, 1.42053f},
    {MENU_DUNGEONS_CATA, 0, ICON_TELE, "The Stonecore",            0, 81, 0, 646,  1027.44f,   628.71f,   156.67f, 4.96118f},
    {MENU_DUNGEONS_CATA, 0, ICON_TELE, "The Vortex Pinnacle",      0, 81, 0,   1, -11513.30f, -2309.88f,  608.39f, 3.80963f},
    {MENU_DUNGEONS_CATA, 0, ICON_TELE, "Throne of the Tides",      0, 80, 0,   0, -5599.09f,  5412.06f, -1798.73f, 5.71500f},
    {MENU_DUNGEONS_CATA, 0, ICON_TELE, "Well of Eternity",         0, 85, 0,   1, -8596.36f, -4001.64f,  -205.55f, 1.36386f},
    {MENU_DUNGEONS_CATA, 0, ICON_TELE, "Zul'Aman (Heroic)",        0, 85, 0, 530,  6851.78f, -7972.57f,   179.24f, 4.64691f},
    {MENU_DUNGEONS_CATA, 0, ICON_TELE, "Zul'Gurub (Heroic)",       0, 85, 0,   0, -11916.70f, -1215.72f,   92.29f, 4.72454f},
    {MENU_DUNGEONS_CATA, MENU_DUNGEONS, ICON_BACK, "Back",         0,  0, 0, 0, 0, 0, 0, 0},

    // Dungeons: Mists of Pandaria
    {MENU_DUNGEONS_MOP, 0, ICON_TELE, "Gate of the Setting Sun",   0, 85, 0, 870,   685.091f, 2079.150f, 371.710f, 0.033510f},
    {MENU_DUNGEONS_MOP, 0, ICON_TELE, "Mogushan Palace",           0, 85, 0, 870,  1383.720f,  446.928f, 479.028f, 5.458140f},
    {MENU_DUNGEONS_MOP, 0, ICON_TELE, "Shado-Pan Monastery",       0, 85, 0, 870,  3595.630f, 2547.250f, 768.581f, 6.172070f},
    {MENU_DUNGEONS_MOP, 0, ICON_TELE, "Siege of Niuzao Temple",    0, 85, 0, 870,  1342.530f, 5005.280f, 116.351f, 0.800745f},
    {MENU_DUNGEONS_MOP, 0, ICON_TELE, "Stormstout Brewery",        0, 85, 0, 870,  -706.385f, 1265.210f, 136.023f, 3.399640f},
    {MENU_DUNGEONS_MOP, 0, ICON_TELE, "Temple of the Jade Serpent", 0, 85, 0, 870,  961.388f, -2463.320f, 180.581f, 4.355460f},
    {MENU_DUNGEONS_MOP, MENU_DUNGEONS, ICON_BACK, "Back",          0,  0, 0, 0, 0, 0, 0, 0},

    // Raids hub
    {MENU_RAIDS, MENU_RAIDS_VANILLA, ICON_DUNGEON, "Vanilla (1-60)",           0,  0, 0, 0, 0, 0, 0, 0},
    {MENU_RAIDS, MENU_RAIDS_TBC,     ICON_DUNGEON, "Burning Crusade",          0, 58, 0, 0, 0, 0, 0, 0},
    {MENU_RAIDS, MENU_RAIDS_WOTLK,   ICON_DUNGEON, "Wrath of the Lich King",   0, 68, 0, 0, 0, 0, 0, 0},
    {MENU_RAIDS, MENU_RAIDS_CATA,    ICON_DUNGEON, "Cataclysm",                0, 80, 0, 0, 0, 0, 0, 0},
    {MENU_RAIDS, MENU_RAIDS_MOP,     ICON_DUNGEON, "Mists of Pandaria",        0, 85, 0, 0, 0, 0, 0, 0},
    {MENU_RAIDS, MENU_MAIN,          ICON_BACK,    "Back",                     0,  0, 0, 0, 0, 0, 0, 0},

    // Raids: vanilla
    {MENU_RAIDS_VANILLA, 0, ICON_TELE, "Blackwing Lair",          0, 60, 0, 229,  164.79f,  -475.31f,  116.84f, 0.02271f},
    {MENU_RAIDS_VANILLA, 0, ICON_TELE, "Molten Core",             0, 60, 0, 230, 1126.64f,  -459.94f, -102.54f, 3.46095f},
    {MENU_RAIDS_VANILLA, 0, ICON_TELE, "Onyxia's Lair",           0, 60, 0,   1, -4708.27f, -3727.64f,   54.56f, 3.72786f},
    {MENU_RAIDS_VANILLA, 0, ICON_TELE, "Ruins of Ahn'Qiraj",      0, 60, 0, 509, -8437.74f,  1516.91f,   31.91f, 2.73319f},
    {MENU_RAIDS_VANILLA, 0, ICON_TELE, "Temple of Ahn'Qiraj",     0, 60, 0, 531, -8213.48f,  2016.00f,  129.07f, 1.28414f},
    {MENU_RAIDS_VANILLA, 0, ICON_TELE, "Zul'Gurub",               0, 57, 0,   0, -11916.70f, -1215.72f,  92.29f, 4.72454f},
    {MENU_RAIDS_VANILLA, MENU_RAIDS, ICON_BACK, "Back",           0,  0, 0, 0, 0, 0, 0, 0},

    // Raids: The Burning Crusade
    {MENU_RAIDS_TBC, 0, ICON_TELE, "Black Temple",          0, 70, 0, 530, -3649.92f,   317.47f,   35.28f, 2.94285f},
    {MENU_RAIDS_TBC, 0, ICON_TELE, "Gruul's Lair",          0, 70, 0, 530,  3530.06f,  5104.08f,    3.51f, 5.51117f},
    {MENU_RAIDS_TBC, 0, ICON_TELE, "Hyjal Summit",          0, 70, 0,   1, -8177.89f, -4181.23f, -167.55f, 0.91334f},
    {MENU_RAIDS_TBC, 0, ICON_TELE, "Karazhan",              0, 70, 0,   0, -11118.90f, -2010.33f,  47.08f, 0.64990f},
    {MENU_RAIDS_TBC, 0, ICON_TELE, "Magtheridon's Lair",    0, 70, 0, 530,  -312.70f,  3087.26f, -116.52f, 5.19026f},
    {MENU_RAIDS_TBC, 0, ICON_TELE, "Serpentshrine Cavern",  0, 70, 0, 530,   820.03f,  6864.93f,  -66.76f, 6.28127f},
    {MENU_RAIDS_TBC, 0, ICON_TELE, "Sunwell Plateau",       0, 70, 0, 530, 12574.10f, -6774.81f,  15.09f, 3.13788f},
    {MENU_RAIDS_TBC, 0, ICON_TELE, "Tempest Keep: The Eye", 0, 70, 0, 530, 3088.49f,  1381.57f,  184.86f, 4.61973f},
    {MENU_RAIDS_TBC, 0, ICON_TELE, "Zul'Aman",              0, 70, 0, 530,  6851.78f, -7972.57f, 179.24f, 4.64691f},
    {MENU_RAIDS_TBC, MENU_RAIDS, ICON_BACK, "Back",         0,  0, 0, 0, 0, 0, 0, 0},

    // Raids: Wrath of the Lich King
    {MENU_RAIDS_WOTLK, 0, ICON_TELE, "Icecrown Citadel",        0, 80, 0, 571,  5855.22f,  2102.03f,  635.99f, 3.57899f},
    {MENU_RAIDS_WOTLK, 0, ICON_TELE, "Naxxramas",               0, 80, 0, 571,  3668.72f, -1262.46f,  243.62f, 4.78500f},
    {MENU_RAIDS_WOTLK, 0, ICON_TELE, "The Eye of Eternity",     0, 80, 0, 571,  3784.17f,  7028.84f,  161.26f, 5.79993f},
    {MENU_RAIDS_WOTLK, 0, ICON_TELE, "The Obsidian Sanctum",    0, 80, 0, 571,  3472.43f,   264.92f, -120.15f, 3.27923f},
    {MENU_RAIDS_WOTLK, 0, ICON_TELE, "Trial of the Crusader",   0, 80, 0, 571,  8515.61f,   714.15f,  558.25f, 1.57753f},
    {MENU_RAIDS_WOTLK, 0, ICON_TELE, "Ulduar",                  0, 80, 0, 571,  9049.37f, -1282.35f, 1060.19f, 5.83950f},
    {MENU_RAIDS_WOTLK, 0, ICON_TELE, "Vault of Archavon",       0, 80, 0, 571,  5453.72f,  2840.79f,  421.28f, 0.00000f},
    {MENU_RAIDS_WOTLK, MENU_RAIDS, ICON_BACK, "Back",           0,  0, 0, 0, 0, 0, 0, 0},

    // Raids: Cataclysm
    {MENU_RAIDS_CATA, 0, ICON_TELE, "Baradin Hold",              0, 85, 0, 732, -1208.18f,   980.94f,  119.73f, 3.21604f},
    {MENU_RAIDS_CATA, 0, ICON_TELE, "Blackwing Descent",         0, 85, 0,   0, -7539.44f, -1196.08f,  477.77f, 1.94431f},
    {MENU_RAIDS_CATA, 0, ICON_TELE, "Dragon Soul",               0, 85, 0,   1, -8269.14f, -4514.72f, -219.44f, 0.21696f},
    {MENU_RAIDS_CATA, 0, ICON_TELE, "Firelands",                 0, 85, 0,   1,  3987.92f, -2945.83f, 1002.55f, 1.94685f},
    {MENU_RAIDS_CATA, 0, ICON_TELE, "The Bastion of Twilight",   0, 85, 0,   0, -4888.41f, -4239.17f,  827.76f, 2.14347f},
    {MENU_RAIDS_CATA, 0, ICON_TELE, "Throne of the Four Winds",  0, 85, 0,   1, -11355.00f,   58.16f,  723.88f, 1.88463f},
    {MENU_RAIDS_CATA, MENU_RAIDS, ICON_BACK, "Back",             0,  0, 0, 0, 0, 0, 0, 0},

    // Raids: Mists of Pandaria
    {MENU_RAIDS_MOP, 0, ICON_TELE, "Heart of Fear",            0, 90, 0,  870,   170.539f, 4042.160f, 255.912f, 1.757360f},
    {MENU_RAIDS_MOP, 0, ICON_TELE, "Mogushan Vaults",          0, 90, 0,  870,  3990.670f, 1101.010f, 497.156f, 2.231070f},
    {MENU_RAIDS_MOP, 0, ICON_TELE, "Siege of Orgrimmar",       0, 90, 0,  870,  1198.170f,  650.096f, 347.513f, 5.439460f},
    {MENU_RAIDS_MOP, 0, ICON_TELE, "Terrace of Endless Spring", 0, 90, 0, 870,  954.384f,  -56.931f, 511.163f, 0.973670f},
    {MENU_RAIDS_MOP, 0, ICON_TELE, "Throne of Thunder",        0, 90, 0, 1064, 7241.380f, 5038.150f,  76.220f, 5.494500f},
    {MENU_RAIDS_MOP, MENU_RAIDS, ICON_BACK, "Back",            0,  0, 0, 0, 0, 0, 0, 0},

    // World bosses (MoP)
    {MENU_WORLD_BOSSES, 0, ICON_TELE, "Galleon",                          0, 90, 0,  870,  -548.515991f, -132.459000f, 156.181000f, 2.025110f},
    {MENU_WORLD_BOSSES, 0, ICON_TELE, "Nalak, the Storm Lord",            0, 90, 0, 1064, 7046.131348f, 5232.626465f,  84.229630f, 5.451058f},
    {MENU_WORLD_BOSSES, 0, ICON_TELE, "Oondasta",                         0, 90, 0,  870, 5943.290039f, 1071.430054f,  59.731300f, 3.120010f},
    {MENU_WORLD_BOSSES, 0, ICON_TELE, "Ordos, Fire-God of the Yaungol",   0, 90, 0,  870,  -46.147598f, -5402.759766f, 150.113998f, 2.911080f},
    {MENU_WORLD_BOSSES, 0, ICON_TELE, "Sha of Anger",                     0, 90, 0,  870, 2008.109985f, 1212.219971f, 487.582001f, 0.693056f},
    {MENU_WORLD_BOSSES, 0, ICON_TELE, "Timeless Isle - Celestials",       0, 90, 0,  870, -1650.054016f, -4891.569824f, 2.056370f, 1.524070f},
    {MENU_WORLD_BOSSES, MENU_MAIN, ICON_BACK, "Back",                     0,  0, 0, 0, 0, 0, 0, 0},

    // Zones: Eastern Kingdoms
    {MENU_ZONES_EK, 0, ICON_TELE, "Alterac Mountains",      0, 30, 0,   0,   370.76f,  -491.36f,   175.36f, 5.37858f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Arathi Highlands",       0, 30, 0,   0, -1508.51f, -2732.06f,    32.50f, 3.35708f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Badlands",               0, 35, 0,   0, -6712.91f, -3350.91f,   241.25f, 1.01048f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Blasted Lands",          0, 45, 0,   0, -11182.50f, -3016.67f,    7.42f, 4.00040f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Burning Steppes",        0, 50, 0,   0, -8118.54f, -1633.83f,   133.00f, 0.08907f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Deadwind Pass",          0, 55, 0,   0, -10438.80f, -1932.75f,   104.62f, 4.77402f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Dun Morogh",             0,  0, 0,   0, -5451.55f,  -656.99f,   392.68f, 0.66789f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Duskwood",               0, 18, 0,   0, -10898.30f, -364.78f,    39.27f, 3.04614f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Eastern Plaguelands",    0, 53, 0,   0,  2300.97f, -4613.36f,    73.62f, 0.36772f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Elwynn Forest",          0,  0, 0,   0, -9617.06f,  -288.95f,    57.31f, 4.72687f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Eversong Woods",         0,  0, 0, 530,  9079.92f, -7193.23f,    55.60f, 5.94597f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Ghostlands",             0, 10, 0, 530,  7360.86f, -6803.30f,    44.29f, 5.83679f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Hillsbrad Foothills",    0, 20, 0,   0,  -436.66f,  -581.25f,    53.59f, 1.25917f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Isle of Quel'Danas",     0, 70, 0, 530, 12947.40f, -6893.31f,     5.68f, 3.09154f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Loch Modan",             0, 10, 0,   0, -5172.04f, -2952.93f,   336.99f, 6.20809f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Redridge Mountains",     0, 15, 0,   0, -9551.81f, -2204.73f,    93.47f, 5.47141f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Searing Gorge",          0, 43, 0,   0, -6686.33f, -1198.55f,   240.03f, 0.91689f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Silverpine Forest",      0, 10, 0,   0,   505.13f,  1504.63f,   124.81f, 1.77987f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Stranglethorn Vale",     0, 30, 0,   0, -11921.70f,  -59.54f,    39.73f, 3.73574f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Swamp of Sorrows",       0, 35, 0,   0, -10368.60f, -2731.30f,   21.65f, 5.29238f},
    {MENU_ZONES_EK, 0, ICON_TELE, "The Hinterlands",        0, 40, 0,   0,   112.41f, -3929.74f,   136.36f, 0.98190f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Tirisfal Glades",        0,  0, 0,   0,  2274.95f,   323.92f,    34.11f, 4.24367f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Western Plaguelands",    0, 51, 0,   0,  1743.69f, -1723.86f,    59.66f, 5.23722f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Westfall",               0, 10, 0,   0, -10684.90f, 1033.63f,    32.54f, 6.07384f},
    {MENU_ZONES_EK, 0, ICON_TELE, "Wetlands",               0, 20, 0,   0, -3517.75f,  -913.40f,     8.87f, 2.60705f},
    {MENU_ZONES_EK, MENU_MAIN, ICON_BACK, "Back",           0,  0, 0, 0, 0, 0, 0, 0},

    // Zones: Kalimdor
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Ashenvale",            0, 18, 0,   1,  1928.34f, -2165.95f,    93.79f, 0.20573f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Azshara",              0, 45, 0,   1,  4023.99f, -5888.25f,   114.12f, 2.98390f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Azuremyst Isle",       0,  0, 0, 530, -4216.87f, -12336.90f,   4.34f, 6.02008f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Bloodmyst Isle",       0, 15, 0, 530, -1993.62f, -11475.80f,  63.97f, 5.29437f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Darkshore",            0, 10, 0,   1,  5756.25f,    298.51f,   20.60f, 5.96504f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Desolace",             0, 30, 0,   1,  -606.40f,   2211.75f,   92.98f, 0.80975f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Durotar",              0,  0, 0,   1,  1007.78f, -4446.22f,    11.20f, 0.20797f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Dustwallow Marsh",     0, 35, 0,   1, -4043.65f, -2991.32f,    36.40f, 0.66522f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Felwood",              0, 48, 0,   1,  4102.25f, -1006.79f,   272.72f, 0.79005f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Feralas",              0, 40, 0,   1, -4841.19f,  1309.44f,    81.39f, 1.48501f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Mulgore",              0,  0, 0,   1, -2192.62f,  -736.32f,   -13.33f, 0.48757f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Silithus",             0, 55, 0,   1, -7426.87f,  1005.31f,     1.13f, 2.96086f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Stonetalon Mountains", 0, 15, 0,   1,  1570.92f,  1031.52f,   138.28f, 3.33006f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Tanaris",              0, 40, 0,   1, -7931.20f, -3414.28f,    80.74f, 0.66522f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Teldrassil",           0,  0, 0,   1,  9889.03f,   915.87f,  1307.43f, 1.93360f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "The Barrens",          0, 10, 0,   1,    48.99f, -2715.55f,    91.67f, 0.15861f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Thousand Needles",     0, 25, 0,   1, -5375.53f, -2509.20f,   -40.43f, 2.41885f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Un'Goro Crater",       0, 48, 0,   1, -6291.55f, -1158.62f,  -258.14f, 0.45710f},
    {MENU_ZONES_KALIMDOR, 0, ICON_TELE, "Winterspring",         0, 55, 0,   1,  6658.57f, -4553.48f,   718.02f, 5.18088f},
    {MENU_ZONES_KALIMDOR, MENU_MAIN, ICON_BACK, "Back",         0,  0, 0, 0, 0, 0, 0, 0},

    // Zones: Outland
    {MENU_ZONES_OUTLAND, 0, ICON_TELE, "Blade's Edge Mountains", 0, 65, 0, 530,  3037.67f, 5962.86f, 130.77f, 1.27253f},
    {MENU_ZONES_OUTLAND, 0, ICON_TELE, "Hellfire Peninsula",     0, 58, 0, 530,  -211.24f, 4278.54f,  86.57f, 4.59776f},
    {MENU_ZONES_OUTLAND, 0, ICON_TELE, "Nagrand",                0, 64, 0, 530, -1145.95f, 8182.35f,   3.60f, 6.13478f},
    {MENU_ZONES_OUTLAND, 0, ICON_TELE, "Netherstorm",            0, 67, 0, 530,  3830.23f, 3426.50f,  88.61f, 5.16677f},
    {MENU_ZONES_OUTLAND, 0, ICON_TELE, "Shadowmoon Valley",      0, 67, 0, 530, -3681.01f, 2350.76f,  76.59f, 4.25995f},
    {MENU_ZONES_OUTLAND, 0, ICON_TELE, "Terokkar Forest",        0, 62, 0, 530, -2266.23f, 4244.73f,   1.48f, 3.68426f},
    {MENU_ZONES_OUTLAND, 0, ICON_TELE, "Zangarmarsh",            0, 60, 0, 530,  -220.30f, 5378.58f,  23.32f, 1.61718f},
    {MENU_ZONES_OUTLAND, MENU_MAIN, ICON_BACK, "Back",           0,  0, 0, 0, 0, 0, 0, 0},

    // Zones: Northrend
    {MENU_ZONES_NORTHREND, 0, ICON_TELE, "Borean Tundra",       0, 68, 0, 571,  2954.24f,  5379.13f,   60.45f, 2.55544f},
    {MENU_ZONES_NORTHREND, 0, ICON_TELE, "Crystalsong Forest",  0, 77, 0, 571,  5411.17f,  -966.37f,  167.08f, 1.57167f},
    {MENU_ZONES_NORTHREND, 0, ICON_TELE, "Dragonblight",        0, 71, 0, 571,  4103.36f,   264.48f,   50.50f, 3.09349f},
    {MENU_ZONES_NORTHREND, 0, ICON_TELE, "Grizzly Hills",       0, 73, 0, 571,  4391.73f, -3587.92f,  238.53f, 3.57526f},
    {MENU_ZONES_NORTHREND, 0, ICON_TELE, "Howling Fjord",       0, 68, 0, 571,  1902.15f, -4883.91f,  171.36f, 3.11537f},
    {MENU_ZONES_NORTHREND, 0, ICON_TELE, "Icecrown",            0, 77, 0, 571,  8323.28f,  2763.50f,  655.09f, 2.87223f},
    {MENU_ZONES_NORTHREND, 0, ICON_TELE, "Sholazar Basin",      0, 76, 0, 571,  5323.00f,  4942.00f, -133.50f, 2.17000f},
    {MENU_ZONES_NORTHREND, 0, ICON_TELE, "Storm Peaks",         0, 77, 0, 571,  6120.46f, -1013.89f,  408.39f, 5.12322f},
    {MENU_ZONES_NORTHREND, 0, ICON_TELE, "Wintergrasp",         0, 77, 0, 571,  4522.23f,  2828.01f,  389.98f, 0.21501f},
    {MENU_ZONES_NORTHREND, 0, ICON_TELE, "Zul'Drak",            0, 74, 0, 571,  5560.23f, -3211.66f,  371.71f, 5.55055f},
    {MENU_ZONES_NORTHREND, MENU_MAIN, ICON_BACK, "Back",        0,  0, 0, 0, 0, 0, 0, 0},

    // Zones: Cataclysm
    {MENU_ZONES_CATA, 0, ICON_TELE, "Darkmoon Faire",                  0, 80, 0, 974, -4202.26f,  6346.80f,    9.71f, 3.25583f},
    {MENU_ZONES_CATA, 0, ICON_TELE, "Deepholm",                        0, 82, 0, 646,   915.00f,   503.84f,  -49.23f, 0.19692f},
    {MENU_ZONES_CATA, 0, ICON_TELE, "Gilneas",                         0, 80, 0,   0, -1703.84f,  1419.06f,   21.67f, 0.71959f},
    {MENU_ZONES_CATA, 0, ICON_TELE, "Kezan",                           0, 80, 0, 648, -8390.34f,  1342.36f,  101.99f, 1.28490f},
    {MENU_ZONES_CATA, 0, ICON_TELE, "Mount Hyjal",                     0, 80, 0,   1,  5534.08f, -3624.69f, 1567.04f, 5.20932f},
    {MENU_ZONES_CATA, 0, ICON_TELE, "Tol Barad",                       0, 85, 0, 732,  -281.60f,  1362.91f,   22.79f, 1.84159f},
    {MENU_ZONES_CATA, 0, ICON_TELE, "Twilight Highlands",              0, 84, 0,   0, -3493.13f, -4912.95f,   77.19f, 0.52243f},
    {MENU_ZONES_CATA, 0, ICON_TELE, "Uldum",                           0, 83, 0,   1, -9574.83f,  -924.95f,  100.27f, 3.13119f},
    {MENU_ZONES_CATA, 0, ICON_TELE, "Vashj'ir - Abyssal Depths",       0, 82, 0,   0, -6561.97f,  6140.03f, -671.06f, 3.60665f},
    {MENU_ZONES_CATA, 0, ICON_TELE, "Vashj'ir - Kelp'thar Forest",     0, 80, 0,   0, -5133.63f,  3281.02f, -118.45f, 2.38226f},
    {MENU_ZONES_CATA, 0, ICON_TELE, "Vashj'ir - Shimmering Expanse",   0, 81, 0,   0, -6114.38f,  4292.36f, -348.74f, 2.93992f},
    {MENU_ZONES_CATA, MENU_MAIN, ICON_BACK, "Back",                    0,  0, 0, 0, 0, 0, 0, 0},

    // Zones: Mists of Pandaria
    {MENU_ZONES_PANDARIA, 0, ICON_TELE, "Dread Wastes",               0, 89, 0,  870,   212.996f,   3303.640f,  215.269f, 4.76151f},
    {MENU_ZONES_PANDARIA, 0, ICON_TELE, "Isle of Giants",             0, 90, 0,  870,  5922.150f,  1122.890f,   56.337f, 6.22156f},
    {MENU_ZONES_PANDARIA, 0, ICON_TELE, "Isle of Thunder",            0, 90, 0, 1064, 6572.660f,   5708.670f,   16.377f, 5.49060f},
    {MENU_ZONES_PANDARIA, 0, ICON_TELE, "Krasarang Wilds",            0, 86, 0,  870, -1096.580f,    241.484f,   27.835f, 1.90518f},
    {MENU_ZONES_PANDARIA, 0, ICON_TELE, "Kun-Lai Summit",             0, 87, 0,  870,  2385.270f,   1009.000f,  501.170f, 5.17316f},
    {MENU_ZONES_PANDARIA, 0, ICON_TELE, "The Jade Forest",            0, 85, 0,  870,  1495.770f,  -1812.900f,  246.183f, 2.63049f},
    {MENU_ZONES_PANDARIA, 0, ICON_TELE, "The Veiled Stair",           0, 90, 0,  870,   772.650f,   -201.869f,  401.652f, 0.37285f},
    {MENU_ZONES_PANDARIA, 0, ICON_TELE, "The Wandering Isle",         0, 90, 0,  860,   921.130f,   3604.560f,  196.460f, 3.09950f},
    {MENU_ZONES_PANDARIA, 0, ICON_TELE, "Timeless Isle",              0, 90, 0,  870,  -649.392f,  -4898.130f,    2.057f, 4.71599f},
    {MENU_ZONES_PANDARIA, 0, ICON_TELE, "Townlong Steppes",           0, 88, 0,  870,  1791.210f,  4232.850f,  149.758f, 3.87165f},
    {MENU_ZONES_PANDARIA, 0, ICON_TELE, "Valley of the Four Winds",   0, 86, 0,  870,  -202.607f,    482.381f,  187.188f, 1.35382f},
    {MENU_ZONES_PANDARIA, 0, ICON_TELE, "Vale of Eternal Blossoms",   0, 89, 0,  870,  1217.730f,   993.060f,  418.062f, 4.74691f},
    {MENU_ZONES_PANDARIA, MENU_MAIN, ICON_BACK, "Back",               0,  0, 0, 0, 0, 0, 0, 0},

    // PvP
    {MENU_PVP, 0, ICON_TELE, "Gurubashi Arena", 0, 30, 0, 0, -13181.80f, 339.36f, 42.98f, 1.18013f},
    {MENU_PVP, MENU_MAIN, ICON_BACK, "Back",    0,  0, 0, 0, 0, 0, 0, 0},

    // Services (paid). map holds SVC_BASE + action; cost is in copper (10000 = 1 gold).
    {MENU_SERVICES, 0, ICON_SERVICE, "Repair all items",            0, 0, 0, SVC_BASE + SVC_REPAIR,          0, 0, 0, 0},
    {MENU_SERVICES, 0, ICON_SERVICE, "Full heal",                  10000, 0, 0, SVC_BASE + SVC_HEAL,        0, 0, 0, 0},
    {MENU_SERVICES, 0, ICON_SERVICE, "Remove resurrection sickness", 20000, 0, 0, SVC_BASE + SVC_RESURRECT_SICK, 0, 0, 0, 0},
    {MENU_SERVICES, 0, ICON_SERVICE, "Max weapon skills",          100000, 0, 0, SVC_BASE + SVC_MAX_SKILL, 0, 0, 0, 0},
    {MENU_SERVICES, 0, ICON_SERVICE, "Master Riding",               50000, 0, 0, SVC_BASE + SVC_RIDING,     0, 0, 0, 0},
    {MENU_SERVICES, 0, ICON_SERVICE, "Open glyphs",          0, 0, 0, SVC_BASE + SVC_OPEN_GLYPHS,    0, 0, 0, 0},
    {MENU_SERVICES, 0, ICON_SERVICE, "Free mount: Riding Apprentice", 0, 0, 0, SVC_BASE + SVC_FREE_MOUNT,   0, 0, 0, 0},
    {MENU_SERVICES, 0, ICON_SERVICE, "Trial Flasks & Well Fed (1h)", 0, 0, 0, SVC_BASE + SVC_TRIAL_FLASHS, 0, 0, 0, 0},
    {MENU_SERVICES, 0, ICON_SERVICE, "Trial Raid Buffs (1h)", 0, 0, 0, SVC_BASE + SVC_TRIAL_RAID,   0, 0, 0, 0},
    {MENU_SERVICES, 0, ICON_SERVICE, "Trial XP Boost (1h)",   0, 0, 0, SVC_BASE + SVC_TRIAL_XP,     0, 0, 0, 0},
    {MENU_SERVICES, 0, ICON_SERVICE, "Summon Hunter Pet Vendor", 0, 0, 0, SVC_BASE + SVC_HUNTER_PET, 0, 0, 0, 0},
    {MENU_SERVICES, 0, ICON_SERVICE, "Summon Transmogrifier", 0, 0, 0, SVC_BASE + SVC_TRANSMOG, 0, 0, 0, 0},
    {MENU_SERVICES, MENU_SERVICES_PROFESSIONS, ICON_MENU, "Open profession", 0, 0, 0, 0, 0, 0, 0, 0},
    {MENU_SERVICES, MENU_SERVICES_BUFFS, ICON_MENU, "Buffs",       0, 0, 0, 0, 0, 0, 0, 0},
    {MENU_SERVICES, MENU_SERVICES_CONSUMABLES, ICON_MENU, "Consumables", 0, 0, 0, 0, 0, 0, 0, 0},
    {MENU_SERVICES, MENU_MAIN, ICON_BACK, "Back",                  0, 0, 0, 0, 0, 0, 0, 0},

    {MENU_SERVICES_BUFFS, 0, ICON_SERVICE, "Raid buffs",           50000, 0, 0, SVC_BASE + SVC_RAID_BUFFS, 0, 0, 0, 0},
    {MENU_SERVICES_BUFFS, MENU_SERVICES, ICON_BACK, "Back",        0, 0, 0, 0, 0, 0, 0, 0},

    {MENU_SERVICES_CONSUMABLES, 0, ICON_SERVICE, "Flask of Spring Blossoms", 30000, 0, 0, SVC_BASE + 105689, 0, 0, 0, 0},
    {MENU_SERVICES_CONSUMABLES, 0, ICON_SERVICE, "Flask of the Warm Sun",    30000, 0, 0, SVC_BASE + 105691, 0, 0, 0, 0},
    {MENU_SERVICES_CONSUMABLES, 0, ICON_SERVICE, "Flask of Winter's Bite",   30000, 0, 0, SVC_BASE + 105696, 0, 0, 0, 0},
    {MENU_SERVICES_CONSUMABLES, 0, ICON_SERVICE, "Flask of the Earth",       30000, 0, 0, SVC_BASE + 105694, 0, 0, 0, 0},
    {MENU_SERVICES_CONSUMABLES, 0, ICON_SERVICE, "Well Fed",                 10000, 0, 0, SVC_BASE + 104273, 0, 0, 0, 0},
    {MENU_SERVICES_CONSUMABLES, MENU_SERVICES, ICON_BACK, "Back",            0, 0, 0, 0, 0, 0, 0, 0},
};

// TextIDs from npc_text (owned by this script, do not remove from the DB)
enum eEnums
{
    TEXT_MAIN_H		=	300000,			//Horde main menu text
    TEXT_MAIN_A		=	300001,			//Alliance main menu text
    TEXT_DUNGEON	=	300002,			//Dungeon teleport menu texts
    TEXT_RAID		=	300003,			//Raid teleport menu text
    TEXT_AREA		=	300004,			//Area teleport location menu texts
    TELEPORTER_PET_ENTRY	=	900010,		//Teleporter pet creature

    TELEPORT_COUNT	=	sizeof pandariq/sizeof(*pandariq),
};

constexpr uint32 TELEPORT_COST = 10000; // 1 gold in copper

// creature_template entry created by mod_hunter_pet_vendor (data/sql/hunter_pet_vendor.sql).
// Keep in sync if the module entry is changed.
static constexpr uint32 HUNTER_PET_VENDOR_ENTRY = 900001;

// Transmogrification NPC (src/server/scripts/World/transmog_scripts.cpp), created by
// sql/updates/world/2026_12_05_00_world_teleporter_services.sql.
static constexpr uint32 TRANSMOG_NPC_ENTRY = 190011;

#define ARE_YOU_SURE	"Are you sure, that you want to go to "
#define ERROR_COMBAT	"|cffff0000You are in combat|r"
#define ERROR_NO_GOLD	"|cffff0000Not enough gold|r"

bool Custom_FactCheck (Player* pPlayer, unsigned char Key)
{
    uint32 Fact = pPlayer->GetTeam();
    bool Show = false;
    switch (pandariq[Key].faction)
    {
    case 0:
        Show = true;
        break;
    case 1:
        if (Fact == HORDE)
            Show = true;
        break;
    case 2:
        if (Fact == ALLIANCE)
            Show = true;
        break;
    }

    // Pandaren that have not chosen a faction yet are team-neutral, so they must
    // only ever see faction-agnostic ("Both") teleport rows; once a faction is
    // chosen the team value switches to HORDE/ALLIANCE and the exact-side rows appear.
    if (pandariq[Key].faction != 0 && Fact != HORDE && Fact != ALLIANCE)
        Show = false;

    return Show;
}

uint32 Custom_GetText (uint32 menu, Player* pPlayer)
{
    switch (menu)
    {
    case MENU_MAIN:
        return pPlayer->GetTeam() == ALLIANCE ? TEXT_MAIN_A : TEXT_MAIN_H;
    case MENU_DUNGEONS:
    case MENU_DUNGEONS_VANILLA:
    case MENU_DUNGEONS_TBC:
    case MENU_DUNGEONS_WOTLK:
    case MENU_DUNGEONS_CATA:
    case MENU_DUNGEONS_MOP:
        return TEXT_DUNGEON;
    case MENU_RAIDS:
    case MENU_RAIDS_VANILLA:
    case MENU_RAIDS_TBC:
    case MENU_RAIDS_WOTLK:
    case MENU_RAIDS_CATA:
    case MENU_RAIDS_MOP:
        return TEXT_RAID;
    default:
        return TEXT_AREA;
    }
}

// Teleport rows keep cost 0 in the table and pay TELEPORT_COST; service rows carry their own cost.
uint32 Custom_LeafCost (uint32 i)
{
    return pandariq[i].map >= SVC_BASE ? pandariq[i].cost : TELEPORT_COST;
}

// Despawn the player's teleporter companion and any earlier copy of `entry`, then
// summon one fresh NPC for `duration`. Returns false if the summon failed.
static bool SummonServiceNpc(Player* player, uint32 entry, Milliseconds duration)
{
    std::list<TempSummon*> summons;
    player->GetSummons(summons, TELEPORTER_PET_ENTRY);
    for (TempSummon* summon : summons)
        summon->DespawnOrUnsummon();

    summons.clear();
    player->GetSummons(summons, entry);
    for (TempSummon* summon : summons)
        summon->DespawnOrUnsummon();

    float x, y, z;
    player->GetClosePoint(x, y, z, player->GetObjectSize(), 2.0f);
    return player->SummonCreature(entry, x, y, z, player->GetOrientation(),
        TEMPSUMMON_TIMED_OR_DEAD_DESPAWN, duration) != nullptr;
}

// Service rows: pay the row cost, then apply the action. Repair charges the game's own durability cost.
void Custom_DoService (Player* pPlayer, Creature* pCreature, uint32 i)
{
    uint32 action = pandariq[i].map - SVC_BASE;
    pPlayer->CLOSE_GOSSIP_MENU();

    if (pPlayer->IsInCombat())
    {
        pPlayer->GetSession()->SendNotification("%s", ERROR_COMBAT);
        return;
    }

    if (action == SVC_REPAIR)
    {
        if (pPlayer->DurabilityRepairAll(true, 1.0f, false))
            pPlayer->GetSession()->SendNotification("Repaired all items.");
        else
            pPlayer->GetSession()->SendNotification("Nothing to repair, or not enough gold.");
        return;
    }

    if (!pPlayer->HasEnoughMoney(static_cast<uint64>(pandariq[i].cost)))
    {
        pPlayer->GetSession()->SendNotification("%s", ERROR_NO_GOLD);
        return;
    }
    pPlayer->ModifyMoney(-static_cast<int64>(pandariq[i].cost));

    switch (action)
    {
        case SVC_HEAL:
            pPlayer->SetFullHealth();
            break;
        case SVC_RESURRECT_SICK:
            pPlayer->RemoveAurasDueToSpell(15007);
            break;
        case SVC_MAX_SKILL:
            pPlayer->UpdateSkillsToMaxSkillsForLevel();
            break;
        case SVC_RIDING:
            for (uint32 spell : { 33388u, 33391u, 34090u, 34091u, 90265u })
                pPlayer->LearnSpell(spell, false);
            break;
        case SVC_RAID_BUFFS:
            for (uint32 spell : { 21562u, 1126u, 1459u, 19740u, 6673u })
                pPlayer->AddAura(spell, pPlayer);
            break;
        case SVC_OPEN_GLYPHS:
        {
            if (auto glyphs = sSpellMgr->GetGlyphsForClass(pPlayer->GetClass()))
                for (uint32 spell : *glyphs)
                    if (!pPlayer->HasSpell(spell))
                        pPlayer->LearnSpell(spell, false);
            pPlayer->SaveToDB();
            pPlayer->GetSession()->SendNotification("All class glyphs learned.");
            break;
        }
        case SVC_FREE_MOUNT:
            // Riding Apprentice (33388) is the base mount-access spell tier, so a level 1
            // player can own and use a mount without buying riding from a trainer.
            if (!pPlayer->HasSpell(33388)) // Riding Apprentice
                pPlayer->LearnSpell(33388, false);
            pPlayer->SaveToDB();
            pPlayer->GetSession()->SendNotification("Free mount granted.");
            break;
        case SVC_TRIAL_FLASHS:
        {
            std::vector<uint32> spells = { 105689u, 105691u, 105696u, 105694u, 104273u };
            for (uint32 spell : spells)
            {
                if (pPlayer->HasAura(spell))
                    continue; // trial already active
                Aura* aura = pPlayer->AddAura(spell, pPlayer);
                aura->SetDuration(3600, false);
                aura->RefreshTimers(false);
            }
            pPlayer->SaveToDB();
            pPlayer->GetSession()->SendNotification("Trial buffs applied for 1 hour.");
            break;
        }
        case SVC_TRIAL_RAID:
        {
            std::vector<uint32> spells = { 21562u, 1126u, 1459u, 19740u, 6673u };
            for (uint32 spell : spells)
            {
                if (pPlayer->HasAura(spell))
                    continue; // trial already active
                Aura* aura = pPlayer->AddAura(spell, pPlayer);
                aura->SetDuration(3600, false);
                aura->RefreshTimers(false);
            }
            pPlayer->SaveToDB();
            pPlayer->GetSession()->SendNotification("Trial raid buffs applied for 1 hour.");
            break;
        }
        case SVC_TRIAL_XP:
        {
            // 127250 - Ancient Knowledge (SPELL_AURA_MOD_XP_PCT) = XP boost aura.
            if (!pPlayer->HasAura(127250))
            {
                Aura* aura = pPlayer->AddAura(127250, pPlayer);
                aura->SetDuration(3600, false);
                aura->RefreshTimers(false);
            }
            pPlayer->SaveToDB();
            pPlayer->GetSession()->SendNotification("Trial XP boost applied for 1 hour.");
            break;
        }
        case SVC_HUNTER_PET:
        {
            // Bring the hunter pet vendor to the player. The vendor's own gossip menu
            // handles pet selection and payment, and creates a permanent hunter pet.
            if (pPlayer->GetClass() != CLASS_HUNTER)
            {
                pPlayer->GetSession()->SendNotification("Only hunters can use the hunter pet vendor.");
                if (pandariq[i].cost)
                    pPlayer->ModifyMoney(static_cast<int64>(pandariq[i].cost));
                return;
            }

            // Free, 60 seconds only. The teleporter companion is dismissed while the
            // vendor is up, and the vendor replaces any earlier copy.
            if (SummonServiceNpc(pPlayer, HUNTER_PET_VENDOR_ENTRY, 60000ms))
                pPlayer->GetSession()->SendNotification("Hunter pet vendor summoned for 60 seconds. Talk to it to buy a permanent pet.");
            else
            {
                if (pandariq[i].cost)
                    pPlayer->ModifyMoney(static_cast<int64>(pandariq[i].cost));
                pPlayer->GetSession()->SendNotification("Failed to summon the hunter pet vendor.");
            }
            break;
        }
        case SVC_TRANSMOG:
        {
            // Same pattern as the pet vendor: free summon, teleporter companion dismissed,
            // and the NPC's own gossip menu handles the transmogrification.
            if (SummonServiceNpc(pPlayer, TRANSMOG_NPC_ENTRY, 300000ms))
                pPlayer->GetSession()->SendNotification("Transmogrifier summoned. Talk to it to change your gear appearance.");
            else
                pPlayer->GetSession()->SendNotification("Failed to summon the transmogrifier.");
            break;
        }
        default:
            // consumable: map holds SVC_BASE + spellId
            pPlayer->AddAura(action, pPlayer);
            break;
    }
}

void Custom_OpenProfession (Player* pPlayer, uint32 index)
{
    if (index >= PROFESSION_OPEN_COUNT)
        return;

    ProfessionOpening const& entry = profession_opening[index];
    if (pPlayer->HasSpell(entry.spell))
    {
        pPlayer->GetSession()->SendNotification("You already know that profession.");
        pPlayer->CLOSE_GOSSIP_MENU();
        return;
    }

    if (PROFESSION_OPEN_COST > 0 && !pPlayer->HasEnoughMoney(static_cast<uint64>(PROFESSION_OPEN_COST)))
    {
        pPlayer->GetSession()->SendNotification("%s", ERROR_NO_GOLD);
        pPlayer->CLOSE_GOSSIP_MENU();
        return;
    }

    if (PROFESSION_OPEN_COST > 0)
        pPlayer->ModifyMoney(-static_cast<int64>(PROFESSION_OPEN_COST));

    pPlayer->LearnSpell(entry.spell, false);
    pPlayer->SaveToDB();
    pPlayer->GetSession()->SendNotification("%s profession opened.", entry.name);
    pPlayer->CLOSE_GOSSIP_MENU();
}

void Custom_GetMenu (Player* pPlayer, Creature* pCreature, uint32 Key)
{
    if (Key == MENU_SERVICES_PROFESSIONS)
    {
        for (uint32 i = 0; i < PROFESSION_OPEN_COUNT; ++i)
            pPlayer->ADD_GOSSIP_ITEM_EXTENDED(ICON_SERVICE, profession_opening[i].name, GOSSIP_SENDER_PROFESSION_OPEN, i, "", PROFESSION_OPEN_COST, false);
        pPlayer->ADD_GOSSIP_ITEM_EXTENDED(ICON_BACK, "Back", GOSSIP_SENDER_PROFESSION_OPEN, PROFESSION_OPEN_BACK, "", 0, false);
        pPlayer->PlayerTalkClass->SendGossipMenu(Custom_GetText(Key, pPlayer), pCreature->GetGUID());
        return;
    }

    bool ENDMENU = false;
    for(uint32 i = 0; i < TELEPORT_COUNT; i++)
    {
        if (ENDMENU && pandariq[i].menu_id != Key)
            break;
        if (pandariq[i].menu_id == Key && pPlayer->GetLevel() >= pandariq[i].level && Custom_FactCheck(pPlayer, i))
        {
            uint32 cost = pandariq[i].next_menu_id != 0 ? 0 : Custom_LeafCost(i);
            if (pandariq[i].next_menu_id != 0)
                pPlayer->ADD_GOSSIP_ITEM_EXTENDED(pandariq[i].icon, pandariq[i].name, GOSSIP_SENDER_MAIN, i, "", cost, false);
            else
                pPlayer->ADD_GOSSIP_ITEM_EXTENDED(pandariq[i].icon, pandariq[i].name, GOSSIP_SENDER_MAIN, i, ARE_YOU_SURE+pandariq[i].name, cost, false);
            ENDMENU = true;
        }
    }
    pPlayer->PlayerTalkClass->SendGossipMenu(Custom_GetText(Key, pPlayer), pCreature->GetGUID());
}

// Summoned teleporter turtle: follows the owner only by proximity. Despawn as
// soon as the owner is gone (logout) or moves more than 100 yards away.
class npc_world_teleporter_ai : public ScriptedAI
{
public:
    npc_world_teleporter_ai(Creature* creature) : ScriptedAI(creature) { }

    void UpdateAI(uint32 /*diff*/) override
    {
        TempSummon* summon = me->ToTempSummon();
        if (!summon) // permanent teleporter NPC, not a summon
            return;

        Unit* summoner = summon->GetSummoner();
        if (!summoner || me->GetDistance(summoner) > 100.0f)
            me->DespawnOrUnsummon();
    }
};

class npc_world_teleporter : public CreatureScript
{
    public:
    npc_world_teleporter(): CreatureScript("npc_world_teleporter") { }

    CreatureAI* GetAI(Creature* creature) const override
    {
        return new npc_world_teleporter_ai(creature);
    }

    bool OnGossipHello(Player* pPlayer, Creature* pCreature)
    {
        Custom_GetMenu(pPlayer, pCreature, MENU_MAIN);
        return true;
    }

    bool OnGossipSelect(Player* pPlayer, Creature* pCreature, uint32 uiSender, uint32 uiAction)
    {
        pPlayer->PlayerTalkClass->ClearMenus(); // clear the menu

        if (uiSender == GOSSIP_SENDER_PROFESSION_OPEN)
        {
            if (uiAction == PROFESSION_OPEN_BACK)
                Custom_GetMenu(pPlayer, pCreature, MENU_SERVICES);
            else
                Custom_OpenProfession(pPlayer, uiAction);
            return true;
        }

        if (uiAction >= TELEPORT_COUNT)
            return true;

        uint32 Key = pandariq[uiAction].next_menu_id;

        // Re-validate the selected row before charging gold / teleporting or running
        // a paid service: the client can send any gossip action, so menu-time filtering
        // alone is not enough to keep out level/faction gated rows.
        if (pandariq[uiAction].level > pPlayer->GetLevel() || !Custom_FactCheck(pPlayer, uiAction))
        {
            Custom_GetMenu(pPlayer, pCreature, pandariq[uiAction].menu_id);
            return true;
        }

        if (Key == 0) // if no next_menu_id, then teleport to coords
        {
            if (pandariq[uiAction].map >= SVC_BASE)
            {
                Custom_DoService(pPlayer, pCreature, uiAction);
                return true;
            }
            if (pPlayer->IsInCombat())
            {
                pPlayer->GetSession()->SendNotification("%s", ERROR_COMBAT);
                Custom_GetMenu(pPlayer, pCreature, pandariq[uiAction].menu_id);
                return true;
            }
            uint32 cost = Custom_LeafCost(uiAction);
            if (!pPlayer->HasEnoughMoney(static_cast<uint64>(cost)))
            {
                pPlayer->GetSession()->SendNotification("%s", ERROR_NO_GOLD);
                pPlayer->CLOSE_GOSSIP_MENU();
                return true;
            }
            pPlayer->ModifyMoney(-static_cast<int64>(cost)); // take cash
            pPlayer->CLOSE_GOSSIP_MENU();
            pPlayer->TeleportTo(pandariq[uiAction].map, pandariq[uiAction].x, pandariq[uiAction].y, pandariq[uiAction].z, pandariq[uiAction].o);
            return true;
        }

        Custom_GetMenu(pPlayer, pCreature, Key);
        return true;
    }
};

class item_teleporter_pet : public ItemScript
{
public:
    item_teleporter_pet() : ItemScript("item_teleporter_pet") { }

    bool OnUse(Player* pPlayer, Item* /*pItem*/, SpellCastTargets const& /*targets*/) override
    {
        // Exactly one turtle per player: replace any existing one instead of
        // stacking summons when the player has moved away from the old one.
        std::list<TempSummon*> summons;
        pPlayer->GetSummons(summons, TELEPORTER_PET_ENTRY);
        for (TempSummon* summon : summons)
            summon->DespawnOrUnsummon();

        pPlayer->SummonCreature(TELEPORTER_PET_ENTRY, pPlayer->GetPositionX(), pPlayer->GetPositionY(), pPlayer->GetPositionZ(), pPlayer->GetOrientation(), TEMPSUMMON_TIMED_OR_DEAD_DESPAWN, 30000ms);
        return true;
    }
};

void AddSC_emo_teleporter()
{
    new npc_world_teleporter();
    new item_teleporter_pet();
}
