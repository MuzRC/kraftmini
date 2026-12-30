#pragma once

#include "world/Chunk.h"

#include <cstdint>

namespace km {

class WorldGen {
public:
    explicit WorldGen(uint32_t seed = 20260401u, bool flatWorld = false);

    uint32_t seed() const { return seed_; }
    bool isFlatWorld() const { return flatWorld_; }
    static constexpr int kSeaLevel = 26;

    // 100% thread-safe (const / tiada keadaan boleh ubah): selamat dipanggil dari worker thread
    void generateChunk(Chunk& chunk) const;
    int surfaceHeightAt(int wx, int wz) const;

private:
    enum BiomeType : uint8_t {
        BIOME_PLAINS = 0,
        BIOME_FOREST = 1,
        BIOME_DESERT = 2,
        BIOME_MOUNTAINS = 3
    };

    uint32_t hash2D(int x, int z, uint32_t salt) const;
    uint32_t hash3D(int x, int y, int z, uint32_t salt) const;

    float valueNoise2D(float x, float z, uint32_t salt) const;
    float fbm2D(float x, float z, int octaves, uint32_t salt) const;
    float valueNoise3D(float x, float y, float z, uint32_t salt) const;

    BiomeType biomeAt(int wx, int wz, float& outHeat, float& outMoisture) const;
    bool isCaveAt(int wx, int wy, int wz) const;

    void generateFlatChunk(Chunk& chunk) const;
    void stampTreesForChunk(Chunk& chunk) const;
    void stampSpawnCottageIfOverlaps(Chunk& chunk) const;

    uint32_t seed_;
    bool flatWorld_ = false;
};

} // namespace km
