#include "world/BlockRegistry.h"

namespace km {

namespace {

// Peta indeks jubin berdasarkan assets/textures/atlas.png (16x16 grid):
// 0=grass_top, 1=grass_side, 2=dirt, 3=stone, 4=cobble, 5=planks,
// 6=log_side, 7=log_top, 8=leaves, 9=sand, 10=bricks, 11=glass,
// 12=water, 13=bedrock, 14=gold, 15=diamond_ore, 16=glowstone, 17=torch_icon
const BlockDef kBlockDefs[BLK_COUNT] = {
    // name,          top, bot, side, solid, transp, transl, emit, atten, custom
    {"Udara",          0,   0,   0,   false, true,   false,  0,    1,     false}, // 0  BLK_AIR
    {"Rumput",         0,   2,   1,   true,  false,  false,  0,    15,    false}, // 1  BLK_GRASS
    {"Tanah",          2,   2,   2,   true,  false,  false,  0,    15,    false}, // 2  BLK_DIRT
    {"Batu",           3,   3,   3,   true,  false,  false,  0,    15,    false}, // 3  BLK_STONE
    {"Batu Buntar",    4,   4,   4,   true,  false,  false,  0,    15,    false}, // 4  BLK_COBBLE
    {"Papan Kayu",     5,   5,   5,   true,  false,  false,  0,    15,    false}, // 5  BLK_PLANKS
    {"Kayu Balak",     7,   7,   6,   true,  false,  false,  0,    15,    false}, // 6  BLK_LOG
    {"Daun",           8,   8,   8,   true,  true,   false,  0,    1,     false}, // 7  BLK_LEAVES
    {"Pasir",          9,   9,   9,   true,  false,  false,  0,    15,    false}, // 8  BLK_SAND
    {"Bata Merah",    10,  10,  10,   true,  false,  false,  0,    15,    false}, // 9  BLK_BRICKS
    {"Kaca",          11,  11,  11,   true,  true,   false,  0,    1,     false}, // 10 BLK_GLASS
    {"Air",           12,  12,  12,   false, true,   true,   0,    2,     false}, // 11 BLK_WATER
    {"Bedrock",       13,  13,  13,   true,  false,  false,  0,    15,    false}, // 12 BLK_BEDROCK
    {"Blok Emas",     14,  14,  14,   true,  false,  false,  0,    15,    false}, // 13 BLK_GOLD
    {"Bijih Berlian", 15,  15,  15,   true,  false,  false,  0,    15,    false}, // 14 BLK_DIAMOND_ORE
    {"Obor",          17,  17,  17,   false, true,   false,  14,   1,     true }, // 15 BLK_TORCH
    {"Glowstone",     16,  16,  16,   true,  false,  false,  15,   15,    false}  // 16 BLK_GLOWSTONE
};

} // namespace

const BlockDef& BlockRegistry::get(uint8_t blockId) {
    if (blockId >= BLK_COUNT) {
        return kBlockDefs[BLK_STONE];
    }
    return kBlockDefs[blockId];
}

uint8_t BlockRegistry::tileForFace(uint8_t blockId, int faceDir) {
    const BlockDef& def = get(blockId);
    if (faceDir == FACE_POS_Y) return def.tileTop;
    if (faceDir == FACE_NEG_Y) return def.tileBottom;
    return def.tileSide;
}

bool BlockRegistry::isSolid(uint8_t blockId) {
    return get(blockId).solid;
}

bool BlockRegistry::isTransparent(uint8_t blockId) {
    return get(blockId).transparent;
}

bool BlockRegistry::isTranslucent(uint8_t blockId) {
    return get(blockId).translucent;
}

uint8_t BlockRegistry::lightEmission(uint8_t blockId) {
    return get(blockId).lightEmission;
}

uint8_t BlockRegistry::lightAttenuation(uint8_t blockId) {
    return get(blockId).lightAtten;
}

bool BlockRegistry::isCustomProp(uint8_t blockId) {
    return get(blockId).customProp;
}

} // namespace km
