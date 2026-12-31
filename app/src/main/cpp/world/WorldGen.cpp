#include "world/WorldGen.h"
#include "world/BlockRegistry.h"
#include "world/Lighting.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace km {

namespace {

inline float fade(float t) {
    // Quintic smoothstep: tiada garis tajam pada sempadan grid noise
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

inline float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

inline int fastFloor(float v) {
    const int i = static_cast<int>(v);
    return (v < static_cast<float>(i)) ? (i - 1) : i;
}

} // namespace

WorldGen::WorldGen(uint32_t seed, bool flatWorld)
    : seed_(seed), flatWorld_(flatWorld) {}

uint32_t WorldGen::hash2D(int x, int z, uint32_t salt) const {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u +
                 static_cast<uint32_t>(z) * 668265263u +
                 (seed_ ^ salt) * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

uint32_t WorldGen::hash3D(int x, int y, int z, uint32_t salt) const {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u +
                 static_cast<uint32_t>(y) * 2246822519u +
                 static_cast<uint32_t>(z) * 668265263u +
                 (seed_ ^ salt) * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

float WorldGen::valueNoise2D(float x, float z, uint32_t salt) const {
    const int xi = fastFloor(x);
    const int zi = fastFloor(z);
    const float xf = fade(x - static_cast<float>(xi));
    const float zf = fade(z - static_cast<float>(zi));

    constexpr float kInv = 1.0f / 65535.0f;
    const float n00 = static_cast<float>(hash2D(xi,     zi,     salt) & 0xFFFFu) * kInv;
    const float n10 = static_cast<float>(hash2D(xi + 1, zi,     salt) & 0xFFFFu) * kInv;
    const float n01 = static_cast<float>(hash2D(xi,     zi + 1, salt) & 0xFFFFu) * kInv;
    const float n11 = static_cast<float>(hash2D(xi + 1, zi + 1, salt) & 0xFFFFu) * kInv;

    const float nx0 = lerp(n00, n10, xf);
    const float nx1 = lerp(n01, n11, xf);
    return lerp(nx0, nx1, zf) * 2.0f - 1.0f; // [-1, 1]
}

float WorldGen::fbm2D(float x, float z, int octaves, uint32_t salt) const {
    float sum = 0.0f;
    float amp = 0.5f;
    float freq = 1.0f;
    float norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += valueNoise2D(x * freq, z * freq, salt + static_cast<uint32_t>(i) * 97u) * amp;
        norm += amp;
        amp *= 0.5f;
        freq *= 2.03f;
    }
    return (norm > 0.0f) ? (sum / norm) : 0.0f;
}

float WorldGen::valueNoise3D(float x, float y, float z, uint32_t salt) const {
    const int xi = fastFloor(x);
    const int yi = fastFloor(y);
    const int zi = fastFloor(z);
    const float xf = fade(x - static_cast<float>(xi));
    const float yf = fade(y - static_cast<float>(yi));
    const float zf = fade(z - static_cast<float>(zi));

    constexpr float kInv = 1.0f / 65535.0f;
    auto s = [&](int dx, int dy, int dz) -> float {
        return static_cast<float>(hash3D(xi + dx, yi + dy, zi + dz, salt) & 0xFFFFu) * kInv;
    };

    const float c00 = lerp(s(0, 0, 0), s(1, 0, 0), xf);
    const float c10 = lerp(s(0, 1, 0), s(1, 1, 0), xf);
    const float c01 = lerp(s(0, 0, 1), s(1, 0, 1), xf);
    const float c11 = lerp(s(0, 1, 1), s(1, 1, 1), xf);

    const float cy0 = lerp(c00, c10, yf);
    const float cy1 = lerp(c01, c11, yf);
    return lerp(cy0, cy1, zf) * 2.0f - 1.0f; // [-1, 1]
}

WorldGen::BiomeType WorldGen::biomeAt(int wx, int wz, float& outHeat, float& outMoisture) const {
    const float fx = static_cast<float>(wx);
    const float fz = static_cast<float>(wz);

    outHeat = fbm2D(fx * 0.0042f, fz * 0.0042f, 2, 101u);
    outMoisture = fbm2D(fx * 0.0048f + 31.7f, fz * 0.0048f - 19.3f, 2, 202u);

    // Kekalkan kawasan asal (spawn) hijau subur supaya mesra pemain baru
    const float distOrigin = std::sqrt(fx * fx + fz * fz);
    if (distOrigin < 42.0f) {
        return BIOME_PLAINS;
    }

    if (outHeat > 0.26f && outMoisture < 0.05f) {
        return BIOME_DESERT;
    }
    if (outHeat < -0.22f && outMoisture < 0.18f) {
        return BIOME_MOUNTAINS;
    }
    if (outMoisture > 0.12f) {
        return BIOME_FOREST;
    }
    return BIOME_PLAINS;
}

int WorldGen::surfaceHeightAt(int wx, int wz) const {
    if (flatWorld_) return kSeaLevel;
    const float fx = static_cast<float>(wx);
    const float fz = static_cast<float>(wz);

    // Ketinggian benua + bukit lembut + puncak gunung
    const float continental = fbm2D(fx * 0.0075f, fz * 0.0075f, 3, 303u);
    const float hills = fbm2D(fx * 0.024f, fz * 0.024f, 3, 404u);
    const float ridgeRaw = 1.0f - std::abs(fbm2D(fx * 0.014f, fz * 0.014f, 2, 505u));
    const float mountainMask = std::clamp((continental - 0.14f) * 2.2f, 0.0f, 1.0f);
    const float mountains = (ridgeRaw * ridgeRaw) * 28.0f * mountainMask;

    // Lembah sungai sempit
    const float riverNoise = std::abs(fbm2D(fx * 0.009f + 12.0f, fz * 0.009f - 7.0f, 2, 606u));
    float riverCarve = 0.0f;
    if (riverNoise < 0.065f) {
        const float t = 1.0f - (riverNoise / 0.065f);
        riverCarve = t * t * 9.0f;
    }

    float h = 29.0f + continental * 13.0f + hills * 6.5f + mountains - riverCarve;

    // Datarkan sedikit tapak pondok permulaan di sekitar (2, 2)
    const float dx = fx - 2.0f;
    const float dz = fz - 2.0f;
    const float dSpawn = std::sqrt(dx * dx + dz * dz);
    if (dSpawn < 14.0f) {
        const float blend = std::clamp((dSpawn - 6.0f) / 8.0f, 0.0f, 1.0f);
        h = lerp(31.0f, h, fade(blend));
    }

    return std::clamp(static_cast<int>(std::round(h)), 8, 96);
}

bool WorldGen::isCaveAt(int wx, int wy, int wz) const {
    if (wy < 4 || wy > 48) {
        return false;
    }
    // Elak gua menembusi bawah tapak pondok permulaan
    if (wx >= -4 && wx <= 8 && wz >= -4 && wz <= 8 && wy > 18) {
        return false;
    }
    const float n1 = valueNoise3D(wx * 0.062f, wy * 0.088f, wz * 0.062f, 707u);
    if (n1 < 0.44f) {
        return false;
    }
    const float n2 = valueNoise3D(wx * 0.115f, wy * 0.140f, wz * 0.115f, 808u);
    return (n1 + n2 * 0.35f) > 0.56f;
}

void WorldGen::generateFlatChunk(Chunk& chunk) const {
    for (int lz = 0; lz < kChunkSizeZ; ++lz) {
        for (int lx = 0; lx < kChunkSizeX; ++lx) {
            chunk.setBlock(lx, 0, lz, BLK_BEDROCK);
            for (int y = 1; y <= kSeaLevel - 4; ++y) {
                chunk.setBlock(lx, y, lz, BLK_STONE);
            }
            for (int y = kSeaLevel - 3; y <= kSeaLevel - 1; ++y) {
                chunk.setBlock(lx, y, lz, BLK_DIRT);
            }
            chunk.setBlock(lx, kSeaLevel, lz, BLK_GRASS);
        }
    }
    // Letak satu Meja Kerja & 2 Obor penanda titik permulaan di (2, kSeaLevel+1, 2)
    const int ox = chunk.worldOriginX();
    const int oz = chunk.worldOriginZ();
    auto putLocal = [&](int wx, int wy, int wz, uint8_t b) {
        const int lx = wx - ox;
        const int lz = wz - oz;
        if (lx >= 0 && lx < kChunkSizeX && lz >= 0 && lz < kChunkSizeZ) {
            chunk.setBlock(lx, wy, lz, b);
        }
    };
    putLocal(2, kSeaLevel + 1, 2, BLK_CRAFTING_TABLE);
    putLocal(1, kSeaLevel + 1, 2, BLK_TORCH);
    putLocal(3, kSeaLevel + 1, 2, BLK_TORCH);
    Lighting::computeChunkLocalLight(chunk);
}

void WorldGen::generateChunk(Chunk& chunk) const {
    chunk.clear();
    if (flatWorld_) {
        generateFlatChunk(chunk);
        return;
    }

    const int originX = chunk.worldOriginX();
    const int originZ = chunk.worldOriginZ();

    for (int lz = 0; lz < kChunkSizeZ; ++lz) {
        for (int lx = 0; lx < kChunkSizeX; ++lx) {
            const int wx = originX + lx;
            const int wz = originZ + lz;

            float heat = 0.0f, moisture = 0.0f;
            const BiomeType biome = biomeAt(wx, wz, heat, moisture);
            const int surfaceY = surfaceHeightAt(wx, wz);

            chunk.setBlock(lx, 0, lz, BLK_BEDROCK);

            for (int y = 1; y <= surfaceY; ++y) {
                // Ukiran gua bawah tanah (tidak menembusi paras air atau permukaan)
                if (y < surfaceY - 3 && y < kSeaLevel - 2 && isCaveAt(wx, y, wz)) {
                    continue;
                }

                uint8_t blk = BLK_STONE;
                if (y == surfaceY) {
                    if (biome == BIOME_DESERT || surfaceY <= kSeaLevel + 1) {
                        blk = BLK_SAND;
                    } else if (surfaceY >= 60) {
                        blk = BLK_SNOW;
                    } else if (surfaceY >= 54) {
                        blk = BLK_STONE;
                    } else {
                        blk = BLK_GRASS;
                    }
                } else if (y >= surfaceY - 3) {
                    if (biome == BIOME_DESERT || surfaceY <= kSeaLevel + 1) {
                        blk = BLK_SAND;
                    } else if (surfaceY >= 54) {
                        blk = BLK_STONE;
                    } else {
                        blk = BLK_DIRT;
                    }
                } else {
                    const uint32_t oreHash = hash3D(wx, y, wz, 909u);
                    if (y <= 15 && (oreHash % 59u) == 0u) {
                        blk = BLK_DIAMOND_ORE;
                    } else if (y <= 22 && (oreHash % 73u) == 0u) {
                        blk = BLK_GOLD;
                    } else if (y <= 34 && (oreHash % 37u) == 0u) {
                        blk = BLK_IRON_ORE;
                    } else if (y <= 44 && (oreHash % 29u) == 0u) {
                        blk = BLK_COAL_ORE;
                    } else if (y <= 28 && (oreHash % 41u) == 0u) {
                        blk = BLK_COBBLE;
                    } else {
                        blk = BLK_STONE;
                    }
                }

                chunk.setBlock(lx, y, lz, blk);
            }

            // Isi tasik & sungai sehingga paras laut
            if (surfaceY < kSeaLevel) {
                for (int y = surfaceY + 1; y <= kSeaLevel; ++y) {
                    chunk.setBlock(lx, y, lz, BLK_WATER);
                }
            } else if (surfaceY > kSeaLevel + 1 && surfaceY < 52 && surfaceY + 1 < kChunkSizeY &&
                       chunk.getBlock(lx, surfaceY, lz) == BLK_GRASS &&
                       !(wx >= -5 && wx <= 9 && wz >= -5 && wz <= 9)) {
                const uint32_t fh = hash2D(wx, wz, 1501u);
                if ((fh % 19u) == 0u) {
                    chunk.setBlock(lx, surfaceY + 1, lz, BLK_TALL_GRASS);
                } else if ((fh % 67u) == 0u) {
                    chunk.setBlock(lx, surfaceY + 1, lz, BLK_FLOWER_RED);
                } else if ((fh % 71u) == 0u) {
                    chunk.setBlock(lx, surfaceY + 1, lz, BLK_FLOWER_YELLOW);
                }
            }
        }
    }

    // Tanam pokok secara deterministik merentas sempadan chunk (100% bebas perlumbaan data)
    stampTreesForChunk(chunk);

    // Pondok mercu tanda permulaan berhampiran (0..4, 0..4)
    stampSpawnCottageIfOverlaps(chunk);

    // Kira cahaya langit & obor/glowstone setempat terus di worker thread (0 ms beban render)
    Lighting::computeChunkLocalLight(chunk);
}

void WorldGen::stampTreesForChunk(Chunk& chunk) const {
    const int originX = chunk.worldOriginX();
    const int originZ = chunk.worldOriginZ();

    // Semak 2 blok lebih luas dari sempadan chunk supaya daun pokok jiran masuk dengan lancar
    const int minWx = originX - 2;
    const int maxWx = originX + kChunkSizeX + 1;
    const int minWz = originZ - 2;
    const int maxWz = originZ + kChunkSizeZ + 1;

    // Grid sel 4x4 blok: maks 1 pokok per sel supaya pokok tidak bertindih rapat
    const int cellMinX = (minWx >= 0) ? (minWx / 4) : ((minWx - 3) / 4);
    const int cellMaxX = (maxWx >= 0) ? (maxWx / 4) : ((maxWx - 3) / 4);
    const int cellMinZ = (minWz >= 0) ? (minWz / 4) : ((minWz - 3) / 4);
    const int cellMaxZ = (maxWz >= 0) ? (maxWz / 4) : ((maxWz - 3) / 4);

    for (int cz = cellMinZ; cz <= cellMaxZ; ++cz) {
        for (int cx = cellMinX; cx <= cellMaxX; ++cx) {
            const uint32_t h = hash2D(cx, cz, 1201u);
            const int tx = cx * 4 + static_cast<int>(h & 3u);
            const int tz = cz * 4 + static_cast<int>((h >> 2) & 3u);

            // Elak pokok di kawasan pondok permulaan
            if (tx >= -5 && tx <= 9 && tz >= -5 && tz <= 9) {
                continue;
            }

            float heat = 0.0f, moisture = 0.0f;
            const BiomeType biome = biomeAt(tx, tz, heat, moisture);
            if (biome == BIOME_DESERT) {
                continue;
            }

            const uint32_t chanceMod = (biome == BIOME_FOREST) ? 3u :
                                       (biome == BIOME_PLAINS) ? 9u : 13u;
            if (((h >> 5) % chanceMod) != 0u) {
                continue;
            }

            const int groundY = surfaceHeightAt(tx, tz);
            if (groundY <= kSeaLevel + 1 || groundY >= 52) {
                continue;
            }

            const int baseY = groundY + 1;
            const int trunkH = 4 + static_cast<int>((h >> 11) % 3u); // 4..6 blok tinggi
            const int canopyStart = baseY + trunkH - 2;

            // Lukis daun yang jatuh dalam sempadan chunk ini sahaja
            for (int dy = 0; dy <= 3; ++dy) {
                const int y = canopyStart + dy;
                if (y >= kChunkSizeY) continue;
                const int radius = (dy == 3) ? 0 : ((dy == 2) ? 1 : 2);
                for (int dz = -radius; dz <= radius; ++dz) {
                    const int lz = (tz + dz) - originZ;
                    if (lz < 0 || lz >= kChunkSizeZ) continue;
                    for (int dx = -radius; dx <= radius; ++dx) {
                        const int lx = (tx + dx) - originX;
                        if (lx < 0 || lx >= kChunkSizeX) continue;
                        if (radius == 2 && std::abs(dx) == 2 && std::abs(dz) == 2) continue;
                        if (chunk.getBlock(lx, y, lz) == BLK_AIR) {
                            chunk.setBlock(lx, y, lz, BLK_LEAVES);
                        }
                    }
                }
            }

            // Lukis batang kayu jika berada dalam chunk ini
            const int trunkLx = tx - originX;
            const int trunkLz = tz - originZ;
            if (trunkLx >= 0 && trunkLx < kChunkSizeX && trunkLz >= 0 && trunkLz < kChunkSizeZ) {
                for (int dy = 0; dy < trunkH; ++dy) {
                    if (baseY + dy < kChunkSizeY) {
                        chunk.setBlock(trunkLx, baseY + dy, trunkLz, BLK_LOG);
                    }
                }
            }
        }
    }
}

void WorldGen::stampSpawnCottageIfOverlaps(Chunk& chunk) const {
    const int ox = chunk.worldOriginX();
    const int oz = chunk.worldOriginZ();

    // Pondok berada dalam julat dunia X: [-1..5], Z: [-1..5]
    if (ox + kChunkSizeX - 1 < -1 || ox > 5 || oz + kChunkSizeZ - 1 < -1 || oz > 5) {
        return;
    }

    const int baseY = surfaceHeightAt(2, 2);
    auto setIfLocal = [&](int wx, int wy, int wz, uint8_t blk) {
        const int lx = wx - ox;
        const int lz = wz - oz;
        if (lx >= 0 && lx < kChunkSizeX && lz >= 0 && lz < kChunkSizeZ &&
            wy >= 1 && wy < kChunkSizeY) {
            chunk.setBlock(lx, wy, lz, blk);
        }
    };

    for (int wz = -1; wz <= 5; ++wz) {
        for (int wx = -1; wx <= 5; ++wx) {
            for (int y = baseY - 3; y <= baseY; ++y) {
                setIfLocal(wx, y, wz, (y == baseY) ? BLK_COBBLE : BLK_DIRT);
            }
            for (int y = baseY + 1; y <= baseY + 6; ++y) {
                setIfLocal(wx, y, wz, BLK_AIR);
            }
        }
    }

    for (int wz = 0; wz <= 4; ++wz) {
        for (int wx = 0; wx <= 4; ++wx) {
            const bool edge = (wx == 0 || wx == 4 || wz == 0 || wz == 4);
            if (edge) {
                setIfLocal(wx, baseY + 1, wz, BLK_BRICKS);
                const bool window = ((wx == 0 || wx == 4) && wz == 2) || (wz == 0 && wx == 2);
                setIfLocal(wx, baseY + 2, wz, window ? BLK_GLASS : BLK_BRICKS);
                setIfLocal(wx, baseY + 3, wz, BLK_PLANKS);
            }
            setIfLocal(wx, baseY + 4, wz, BLK_PLANKS);
        }
    }
    // Pintu masuk menghadap +Z, dua blok emas berobor & lampu glowstone bumbung
    setIfLocal(2, baseY + 1, 4, BLK_AIR);
    setIfLocal(2, baseY + 2, 4, BLK_AIR);
    setIfLocal(-1, baseY + 1, 5, BLK_GOLD);
    setIfLocal(5, baseY + 1, 5, BLK_GOLD);
    setIfLocal(-1, baseY + 2, 5, BLK_TORCH);
    setIfLocal(5, baseY + 2, 5, BLK_TORCH);
    setIfLocal(2, baseY + 4, 2, BLK_GLOWSTONE);
    setIfLocal(1, baseY + 1, 1, BLK_CRAFTING_TABLE);
    setIfLocal(2, baseY + 1, 1, BLK_FURNACE);
    setIfLocal(3, baseY + 1, 1, BLK_CHEST);
    setIfLocal(3, baseY + 2, 1, BLK_BOOKSHELF);
    setIfLocal(1, baseY + 2, 1, BLK_TORCH);
}

} // namespace km
