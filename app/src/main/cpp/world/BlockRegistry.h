#pragma once

#include <cstdint>

namespace km {

enum BlockId : uint8_t {
    BLK_AIR              = 0,
    BLK_GRASS            = 1,
    BLK_DIRT             = 2,
    BLK_STONE            = 3,
    BLK_COBBLE           = 4,
    BLK_PLANKS           = 5,
    BLK_LOG              = 6,
    BLK_LEAVES           = 7,
    BLK_SAND             = 8,
    BLK_BRICKS           = 9,
    BLK_GLASS            = 10,
    BLK_WATER            = 11,
    BLK_BEDROCK          = 12,
    BLK_GOLD             = 13,
    BLK_DIAMOND_ORE      = 14,
    BLK_TORCH            = 15,
    BLK_GLOWSTONE        = 16,
    BLK_CRAFTING_TABLE   = 17,
    BLK_STONE_BRICKS     = 18,
    BLK_BOOKSHELF        = 19,
    BLK_WOOL_RED         = 20,
    BLK_WOOL_BLUE        = 21,
    BLK_WOOL_YELLOW      = 22,
    BLK_WOOL_WHITE       = 23,
    BLK_DIAMOND_BLOCK    = 24,
    BLK_SNOW             = 25,
    BLK_TNT              = 26,

    // Pakej 1: Utiliti Rumah & Teroka
    BLK_DOOR_CLOSED      = 27,
    BLK_DOOR_OPEN        = 28,
    BLK_LADDER           = 29,
    BLK_BED              = 30,
    BLK_FENCE            = 31,

    // Pakej 3: Hiasan, Alam & Binaan Tambahan
    BLK_FLOWER_RED       = 32,
    BLK_FLOWER_YELLOW    = 33,
    BLK_TALL_GRASS       = 34,
    BLK_LANTERN          = 35,
    BLK_GLASS_BLUE       = 36,
    BLK_GLASS_RED        = 37,
    BLK_GLASS_YELLOW     = 38,
    BLK_DARK_PLANKS      = 39,
    BLK_SMOOTH_STONE     = 40,
    BLK_WOOL_GREEN       = 41,
    BLK_WOOL_BLACK       = 42,

    // Pakej 2: Item Pegangan Survival
    ITEM_APPLE           = 43,
    ITEM_COOKED_MEAT     = 44,
    ITEM_SWORD_WOOD      = 45,
    ITEM_SWORD_STONE     = 46,
    ITEM_SWORD_DIAMOND   = 47,
    ITEM_PICKAXE_STONE   = 48,
    ITEM_PICKAXE_DIAMOND = 49,
    ITEM_BUCKET_EMPTY    = 50,
    ITEM_BUCKET_WATER    = 51,

    // Pakej v1.5: Peti Simpanan, Relau, Bijih/Bahan & Baju Perisai
    BLK_CHEST            = 52,
    BLK_FURNACE          = 53,
    BLK_COAL_ORE         = 54,
    BLK_IRON_ORE         = 55,
    ITEM_COAL            = 56,
    ITEM_IRON_INGOT      = 57,
    ITEM_ARMOR_LEATHER   = 58,
    ITEM_ARMOR_IRON      = 59,
    ITEM_ARMOR_GOLD      = 60,
    ITEM_ARMOR_DIAMOND   = 61,

    BLK_COUNT            = 62
};

enum FaceDir : int {
    FACE_POS_Y = 0,
    FACE_NEG_Y = 1,
    FACE_POS_Z = 2,
    FACE_NEG_Z = 3,
    FACE_POS_X = 4,
    FACE_NEG_X = 5
};

struct BlockDef {
    const char* name;
    uint8_t tileTop;
    uint8_t tileBottom;
    uint8_t tileSide;
    bool solid;
    bool transparent;
    bool translucent;
    uint8_t lightEmission;
    uint8_t lightAtten;
    bool customProp;
    uint8_t survivalDropId;
};

class BlockRegistry {
public:
    static const BlockDef& get(uint8_t blockId);
    static uint8_t tileForFace(uint8_t blockId, int faceDir);
    static bool isSolid(uint8_t blockId);
    static bool isTransparent(uint8_t blockId);
    static bool isTranslucent(uint8_t blockId);
    static uint8_t lightEmission(uint8_t blockId);
    static uint8_t lightAttenuation(uint8_t blockId);
    static bool isCustomProp(uint8_t blockId);
    static uint8_t survivalDrop(uint8_t blockId);

    static bool isPlaceableBlock(uint8_t blockId);
    static bool isHandheldItem(uint8_t blockId);
    static bool isCrossPlant(uint8_t blockId);
    static bool isClimbable(uint8_t blockId);
    static bool isFence(uint8_t blockId);
    static bool isDoor(uint8_t blockId);
    static bool isStainedGlass(uint8_t blockId);
    static bool isFood(uint8_t blockId);
    static bool isSword(uint8_t blockId);
    static bool isPickaxe(uint8_t blockId);
    static bool isArmor(uint8_t blockId);
    static int armorTierOf(uint8_t itemId);
    static int attackDamage(uint8_t heldId, bool creative);
    static int foodRestoreHunger(uint8_t itemId);
    static int foodRestoreHp(uint8_t itemId);
};

} // namespace km
