#pragma once

#include <cstdint>

namespace km {

enum BlockId : uint8_t {
    BLK_AIR            = 0,
    BLK_GRASS          = 1,
    BLK_DIRT           = 2,
    BLK_STONE          = 3,
    BLK_COBBLE         = 4,
    BLK_PLANKS         = 5,
    BLK_LOG            = 6,
    BLK_LEAVES         = 7,
    BLK_SAND           = 8,
    BLK_BRICKS         = 9,
    BLK_GLASS          = 10,
    BLK_WATER          = 11,
    BLK_BEDROCK        = 12,
    BLK_GOLD           = 13,
    BLK_DIAMOND_ORE    = 14,
    BLK_TORCH          = 15,
    BLK_GLOWSTONE      = 16,
    BLK_CRAFTING_TABLE = 17,
    BLK_STONE_BRICKS   = 18,
    BLK_BOOKSHELF      = 19,
    BLK_WOOL_RED       = 20,
    BLK_WOOL_BLUE      = 21,
    BLK_WOOL_YELLOW    = 22,
    BLK_WOOL_WHITE     = 23,
    BLK_DIAMOND_BLOCK  = 24,
    BLK_SNOW           = 25,
    BLK_TNT            = 26,
    BLK_COUNT          = 27
};

enum FaceDir : int {
    FACE_POS_Y = 0, // Atas
    FACE_NEG_Y = 1, // Bawah
    FACE_POS_Z = 2, // Depan
    FACE_NEG_Z = 3, // Belakang
    FACE_POS_X = 4, // Kanan
    FACE_NEG_X = 5  // Kiri
};

struct BlockDef {
    const char* name;
    uint8_t tileTop;
    uint8_t tileBottom;
    uint8_t tileSide;
    bool solid;
    bool transparent;       // Membenarkan muka jiran kelihatan & cahaya menembus
    bool translucent;       // Perlu pas adunan alpha (contoh: air)
    uint8_t lightEmission;  // 0..15 (obor=14, glowstone=15)
    uint8_t lightAtten;     // Pengurangan cahaya bila menembus blok lutsinar
    bool customProp;        // Model 3D khas (contoh: obor)
    uint8_t survivalDropId; // ID blok yang diperoleh bila dipecahkan dalam mod Survival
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
};

} // namespace km
