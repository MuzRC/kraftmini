#include "world/BlockRegistry.h"

namespace km {

namespace {

const BlockDef kBlockDefs[BLK_COUNT] = {
    {"Udara",             0,   0,   0,   false, true,   false,  0,    1,     false,  BLK_AIR},             // 0
    {"Rumput",            0,   2,   1,   true,  false,  false,  0,    15,    false,  BLK_DIRT},            // 1
    {"Tanah",             2,   2,   2,   true,  false,  false,  0,    15,    false,  BLK_DIRT},            // 2
    {"Batu",              3,   3,   3,   true,  false,  false,  0,    15,    false,  BLK_COBBLE},          // 3
    {"Batu Buntar",       4,   4,   4,   true,  false,  false,  0,    15,    false,  BLK_COBBLE},          // 4
    {"Papan Kayu",        5,   5,   5,   true,  false,  false,  0,    15,    false,  BLK_PLANKS},          // 5
    {"Kayu Balak",        7,   7,   6,   true,  false,  false,  0,    15,    false,  BLK_LOG},             // 6
    {"Daun",              8,   8,   8,   true,  true,   false,  0,    1,     false,  BLK_LEAVES},          // 7
    {"Pasir",             9,   9,   9,   true,  false,  false,  0,    15,    false,  BLK_SAND},            // 8
    {"Bata Merah",       10,  10,  10,   true,  false,  false,  0,    15,    false,  BLK_BRICKS},          // 9
    {"Kaca",             11,  11,  11,   true,  true,   false,  0,    1,     false,  BLK_GLASS},           // 10
    {"Air",              12,  12,  12,   false, true,   true,   0,    2,     false,  BLK_AIR},             // 11
    {"Bedrock",          13,  13,  13,   true,  false,  false,  0,    15,    false,  BLK_AIR},             // 12
    {"Blok Emas",        14,  14,  14,   true,  false,  false,  0,    15,    false,  BLK_GOLD},            // 13
    {"Bijih Berlian",    15,  15,  15,   true,  false,  false,  0,    15,    false,  BLK_DIAMOND_BLOCK},   // 14
    {"Obor",             17,  17,  17,   false, true,   false,  14,   1,     true,   BLK_TORCH},           // 15
    {"Glowstone",        16,  16,  16,   true,  false,  false,  15,   15,    false,  BLK_GLOWSTONE},       // 16
    {"Meja Kerja",       18,   5,  19,   true,  false,  false,  0,    15,    false,  BLK_CRAFTING_TABLE},  // 17
    {"Batu Bata",        20,  20,  20,   true,  false,  false,  0,    15,    false,  BLK_STONE_BRICKS},    // 18
    {"Rak Buku",          5,   5,  21,   true,  false,  false,  0,    15,    false,  BLK_BOOKSHELF},       // 19
    {"Kain Merah",       22,  22,  22,   true,  false,  false,  0,    15,    false,  BLK_WOOL_RED},        // 20
    {"Kain Biru",        23,  23,  23,   true,  false,  false,  0,    15,    false,  BLK_WOOL_BLUE},       // 21
    {"Kain Kuning",      24,  24,  24,   true,  false,  false,  0,    15,    false,  BLK_WOOL_YELLOW},     // 22
    {"Kain Putih",       25,  25,  25,   true,  false,  false,  0,    15,    false,  BLK_WOOL_WHITE},      // 23
    {"Blok Berlian",     26,  26,  26,   true,  false,  false,  0,    15,    false,  BLK_DIAMOND_BLOCK},   // 24
    {"Salji",            27,  27,  27,   true,  false,  false,  0,    15,    false,  BLK_SNOW},            // 25
    {"TNT",              29,  29,  28,   true,  false,  false,  0,    15,    false,  BLK_TNT},             // 26

    {"Pintu Kayu",       30,  30,  30,   true,  true,   false,  0,    1,     false,  BLK_DOOR_CLOSED},     // 27
    {"Pintu Terbuka",    31,  31,  31,   false, true,   false,  0,    1,     false,  BLK_DOOR_CLOSED},     // 28
    {"Tangga Panjat",    32,  32,  32,   false, true,   false,  0,    1,     false,  BLK_LADDER},          // 29
    {"Katil",            33,   5,  34,   true,  false,  false,  0,    15,    false,  BLK_BED},             // 30
    {"Pagar Kayu",       35,  35,  35,   true,  true,   false,  0,    1,     false,  BLK_FENCE},           // 31

    {"Bunga Merah",      36,  36,  36,   false, true,   false,  0,    1,     false,  BLK_FLOWER_RED},      // 32
    {"Bunga Kuning",     37,  37,  37,   false, true,   false,  0,    1,     false,  BLK_FLOWER_YELLOW},   // 33
    {"Rumput Liar",      38,  38,  38,   false, true,   false,  0,    1,     false,  BLK_TALL_GRASS},      // 34
    {"Tanglung",         39,  39,  39,   false, true,   false,  15,   1,     true,   BLK_LANTERN},         // 35
    {"Kaca Biru",        40,  40,  40,   true,  true,   true,   0,    1,     false,  BLK_GLASS_BLUE},      // 36
    {"Kaca Merah",       41,  41,  41,   true,  true,   true,   0,    1,     false,  BLK_GLASS_RED},       // 37
    {"Kaca Kuning",      42,  42,  42,   true,  true,   true,   0,    1,     false,  BLK_GLASS_YELLOW},    // 38
    {"Papan Gelap",      43,  43,  43,   true,  false,  false,  0,    15,    false,  BLK_DARK_PLANKS},     // 39
    {"Jubin Batu",       44,  44,  44,   true,  false,  false,  0,    15,    false,  BLK_SMOOTH_STONE},    // 40
    {"Kain Hijau",       45,  45,  45,   true,  false,  false,  0,    15,    false,  BLK_WOOL_GREEN},      // 41
    {"Kain Hitam",       46,  46,  46,   true,  false,  false,  0,    15,    false,  BLK_WOOL_BLACK},      // 42

    {"Epal",             47,  47,  47,   false, true,   false,  0,    1,     false,  ITEM_APPLE},          // 43
    {"Daging Panggang",  48,  48,  48,   false, true,   false,  0,    1,     false,  ITEM_COOKED_MEAT},    // 44
    {"Pedang Kayu",      49,  49,  49,   false, true,   false,  0,    1,     false,  ITEM_SWORD_WOOD},     // 45
    {"Pedang Batu",      50,  50,  50,   false, true,   false,  0,    1,     false,  ITEM_SWORD_STONE},    // 46
    {"Pedang Berlian",   51,  51,  51,   false, true,   false,  0,    1,     false,  ITEM_SWORD_DIAMOND},  // 47
    {"Beliung Batu",     52,  52,  52,   false, true,   false,  0,    1,     false,  ITEM_PICKAXE_STONE},  // 48
    {"Beliung Berlian",  53,  53,  53,   false, true,   false,  0,    1,     false,  ITEM_PICKAXE_DIAMOND},// 49
    {"Baldi Kosong",     54,  54,  54,   false, true,   false,  0,    1,     false,  ITEM_BUCKET_EMPTY},   // 50
    {"Baldi Air",        55,  55,  55,   false, true,   false,  0,    1,     false,  ITEM_BUCKET_WATER},   // 51

    // Pakej v1.5: Peti Simpanan, Relau, Bijih & Baju Perisai
    {"Peti Simpanan",    56,  56,  57,   true,  false,  false,  0,    15,    false,  BLK_CHEST},           // 52
    {"Relau",            59,  59,  60,   true,  false,  false,  12,   15,    false,  BLK_FURNACE},         // 53
    {"Bijih Arang",      61,  61,  61,   true,  false,  false,  0,    15,    false,  ITEM_COAL},           // 54
    {"Bijih Besi",       62,  62,  62,   true,  false,  false,  0,    15,    false,  BLK_IRON_ORE},        // 55
    {"Arang",            63,  63,  63,   false, true,   false,  0,    1,     false,  ITEM_COAL},           // 56
    {"Jongkong Besi",    64,  64,  64,   false, true,   false,  0,    1,     false,  ITEM_IRON_INGOT},     // 57
    {"Perisai Kulit",    65,  65,  65,   false, true,   false,  0,    1,     false,  ITEM_ARMOR_LEATHER},  // 58
    {"Perisai Besi",     66,  66,  66,   false, true,   false,  0,    1,     false,  ITEM_ARMOR_IRON},     // 59
    {"Perisai Emas",     67,  67,  67,   false, true,   false,  0,    1,     false,  ITEM_ARMOR_GOLD},     // 60
    {"Perisai Berlian",  68,  68,  68,   false, true,   false,  0,    1,     false,  ITEM_ARMOR_DIAMOND}   // 61
};

} // namespace

const BlockDef& BlockRegistry::get(uint8_t blockId) {
    if (blockId >= BLK_COUNT) return kBlockDefs[BLK_STONE];
    return kBlockDefs[blockId];
}
uint8_t BlockRegistry::tileForFace(uint8_t blockId, int faceDir) {
    const BlockDef& def = get(blockId);
    if (faceDir == FACE_POS_Y) return def.tileTop;
    if (faceDir == FACE_NEG_Y) return def.tileBottom;
    return def.tileSide;
}
bool BlockRegistry::isSolid(uint8_t blockId) { return get(blockId).solid; }
bool BlockRegistry::isTransparent(uint8_t blockId) { return get(blockId).transparent; }
bool BlockRegistry::isTranslucent(uint8_t blockId) { return get(blockId).translucent; }
uint8_t BlockRegistry::lightEmission(uint8_t blockId) { return get(blockId).lightEmission; }
uint8_t BlockRegistry::lightAttenuation(uint8_t blockId) { return get(blockId).lightAtten; }
bool BlockRegistry::isCustomProp(uint8_t blockId) { return get(blockId).customProp; }
uint8_t BlockRegistry::survivalDrop(uint8_t blockId) { return get(blockId).survivalDropId; }

bool BlockRegistry::isPlaceableBlock(uint8_t blockId) {
    if (blockId == BLK_AIR || blockId == BLK_BEDROCK || blockId == BLK_DOOR_OPEN || blockId >= BLK_COUNT) {
        return false;
    }
    return !isHandheldItem(blockId);
}

bool BlockRegistry::isHandheldItem(uint8_t blockId) {
    return (blockId >= ITEM_APPLE && blockId <= ITEM_BUCKET_WATER) ||
           (blockId >= ITEM_COAL && blockId < BLK_COUNT);
}

bool BlockRegistry::isCrossPlant(uint8_t blockId) {
    return blockId == BLK_FLOWER_RED || blockId == BLK_FLOWER_YELLOW || blockId == BLK_TALL_GRASS;
}
bool BlockRegistry::isClimbable(uint8_t blockId) { return blockId == BLK_LADDER; }
bool BlockRegistry::isFence(uint8_t blockId) { return blockId == BLK_FENCE; }
bool BlockRegistry::isDoor(uint8_t blockId) { return blockId == BLK_DOOR_CLOSED || blockId == BLK_DOOR_OPEN; }
bool BlockRegistry::isStainedGlass(uint8_t blockId) {
    return blockId == BLK_GLASS_BLUE || blockId == BLK_GLASS_RED || blockId == BLK_GLASS_YELLOW;
}
bool BlockRegistry::isFood(uint8_t blockId) { return blockId == ITEM_APPLE || blockId == ITEM_COOKED_MEAT; }
bool BlockRegistry::isSword(uint8_t blockId) {
    return blockId == ITEM_SWORD_WOOD || blockId == ITEM_SWORD_STONE || blockId == ITEM_SWORD_DIAMOND;
}
bool BlockRegistry::isPickaxe(uint8_t blockId) {
    return blockId == ITEM_PICKAXE_STONE || blockId == ITEM_PICKAXE_DIAMOND;
}
bool BlockRegistry::isArmor(uint8_t blockId) {
    return blockId >= ITEM_ARMOR_LEATHER && blockId <= ITEM_ARMOR_DIAMOND;
}
int BlockRegistry::armorTierOf(uint8_t itemId) {
    switch (itemId) {
        case ITEM_ARMOR_LEATHER: return 1;
        case ITEM_ARMOR_IRON:    return 2;
        case ITEM_ARMOR_GOLD:    return 3;
        case ITEM_ARMOR_DIAMOND: return 4;
        default:                 return 0;
    }
}
int BlockRegistry::attackDamage(uint8_t heldId, bool creative) {
    switch (heldId) {
        case ITEM_SWORD_DIAMOND:   return 14;
        case ITEM_SWORD_STONE:     return 9;
        case ITEM_SWORD_WOOD:      return 7;
        case ITEM_PICKAXE_DIAMOND: return 7;
        case ITEM_PICKAXE_STONE:   return 6;
        default:                   return creative ? 6 : 4;
    }
}
int BlockRegistry::foodRestoreHunger(uint8_t itemId) {
    if (itemId == ITEM_COOKED_MEAT) return 8;
    if (itemId == ITEM_APPLE) return 4;
    return 0;
}
int BlockRegistry::foodRestoreHp(uint8_t itemId) {
    if (itemId == ITEM_COOKED_MEAT) return 4;
    if (itemId == ITEM_APPLE) return 2;
    return 0;
}

} // namespace km
