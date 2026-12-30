#include "world/BlockRegistry.h"

namespace km {

namespace {

// Peta indeks jubin berdasarkan assets/textures/atlas.png (16x16 grid):
// 0=grass_top, 1=grass_side, 2=dirt, 3=stone, 4=cobble, 5=planks,
// 6=log_side, 7=log_top, 8=leaves, 9=sand, 10=bricks, 11=glass,
// 12=water, 13=bedrock, 14=gold, 15=diamond_ore, 16=glowstone, 17=torch_icon,
// 18=crafting_top, 19=crafting_side, 20=stone_bricks, 21=bookshelf_side,
// 22=wool_red, 23=wool_blue, 24=wool_yellow, 25=wool_white,
// 26=diamond_block, 27=snow, 28=tnt_side, 29=tnt_top
const BlockDef kBlockDefs[BLK_COUNT] = {
    // name,          top, bot, side, solid, transp, transl, emit, atten, custom, dropId
    {"Udara",          0,   0,   0,   false, true,   false,  0,    1,     false,  BLK_AIR},            // 0
    {"Rumput",         0,   2,   1,   true,  false,  false,  0,    15,    false,  BLK_DIRT},           // 1
    {"Tanah",          2,   2,   2,   true,  false,  false,  0,    15,    false,  BLK_DIRT},           // 2
    {"Batu",           3,   3,   3,   true,  false,  false,  0,    15,    false,  BLK_COBBLE},         // 3
    {"Batu Buntar",    4,   4,   4,   true,  false,  false,  0,    15,    false,  BLK_COBBLE},         // 4
    {"Papan Kayu",     5,   5,   5,   true,  false,  false,  0,    15,    false,  BLK_PLANKS},         // 5
    {"Kayu Balak",     7,   7,   6,   true,  false,  false,  0,    15,    false,  BLK_LOG},            // 6
    {"Daun",           8,   8,   8,   true,  true,   false,  0,    1,     false,  BLK_LEAVES},         // 7
    {"Pasir",          9,   9,   9,   true,  false,  false,  0,    15,    false,  BLK_SAND},           // 8
    {"Bata Merah",    10,  10,  10,   true,  false,  false,  0,    15,    false,  BLK_BRICKS},         // 9
    {"Kaca",          11,  11,  11,   true,  true,   false,  0,    1,     false,  BLK_GLASS},          // 10
    {"Air",           12,  12,  12,   false, true,   true,   0,    2,     false,  BLK_AIR},            // 11
    {"Bedrock",       13,  13,  13,   true,  false,  false,  0,    15,    false,  BLK_AIR},            // 12
    {"Blok Emas",     14,  14,  14,   true,  false,  false,  0,    15,    false,  BLK_GOLD},           // 13
    {"Bijih Berlian", 15,  15,  15,   true,  false,  false,  0,    15,    false,  BLK_DIAMOND_BLOCK},  // 14
    {"Obor",          17,  17,  17,   false, true,   false,  14,   1,     true,   BLK_TORCH},          // 15
    {"Glowstone",     16,  16,  16,   true,  false,  false,  15,   15,    false,  BLK_GLOWSTONE},      // 16
    {"Meja Kerja",    18,   5,  19,   true,  false,  false,  0,    15,    false,  BLK_CRAFTING_TABLE}, // 17
    {"Batu Bata",     20,  20,  20,   true,  false,  false,  0,    15,    false,  BLK_STONE_BRICKS},   // 18
    {"Rak Buku",       5,   5,  21,   true,  false,  false,  0,    15,    false,  BLK_BOOKSHELF},      // 19
    {"Kain Merah",    22,  22,  22,   true,  false,  false,  0,    15,    false,  BLK_WOOL_RED},       // 20
    {"Kain Biru",     23,  23,  23,   true,  false,  false,  0,    15,    false,  BLK_WOOL_BLUE},      // 21
    {"Kain Kuning",   24,  24,  24,   true,  false,  false,  0,    15,    false,  BLK_WOOL_YELLOW},    // 22
    {"Kain Putih",    25,  25,  25,   true,  false,  false,  0,    15,    false,  BLK_WOOL_WHITE},     // 23
    {"Blok Berlian",  26,  26,  26,   true,  false,  false,  0,    15,    false,  BLK_DIAMOND_BLOCK},  // 24
    {"Salji",         27,  27,  27,   true,  false,  false,  0,    15,    false,  BLK_SNOW},           // 25
    {"TNT",           29,  29,  28,   true,  false,  false,  0,    15,    false,  BLK_TNT}             // 26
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

uint8_t BlockRegistry::survivalDrop(uint8_t blockId) {
    return get(blockId).survivalDropId;
}

} // namespace km
