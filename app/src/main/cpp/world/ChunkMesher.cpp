#include "world/ChunkMesher.h"
#include "world/BlockRegistry.h"

#include <algorithm>

namespace km {

namespace {

inline uint16_t normU16(float value) {
    const float clamped = std::clamp(value, 0.0f, 1.0f);
    return static_cast<uint16_t>(clamped * 65535.0f + 0.5f);
}

inline uint8_t lightToByte(int level0to15) {
    const int clamped = std::clamp(level0to15, 0, 15);
    return static_cast<uint8_t>(clamped * 17); // 0..15 -> 0..255 tepat
}

inline const Chunk* resolveChunk(
    const Chunk& chunk,
    const ChunkNeighbors& nb,
    int x, int z,
    int& outLx, int& outLz
) {
    int dx = 0;
    int dz = 0;
    if (x < 0) {
        dx = -1;
        outLx = x + kChunkSizeX;
    } else if (x >= kChunkSizeX) {
        dx = 1;
        outLx = x - kChunkSizeX;
    } else {
        outLx = x;
    }

    if (z < 0) {
        dz = -1;
        outLz = z + kChunkSizeZ;
    } else if (z >= kChunkSizeZ) {
        dz = 1;
        outLz = z - kChunkSizeZ;
    } else {
        outLz = z;
    }

    if (outLx < 0 || outLx >= kChunkSizeX || outLz < 0 || outLz >= kChunkSizeZ) {
        return nullptr;
    }

    if (dx == 0 && dz == 0) return &chunk;
    if (dx == 1 && dz == 0) return nb.posX;
    if (dx == -1 && dz == 0) return nb.negX;
    if (dx == 0 && dz == 1) return nb.posZ;
    if (dx == 0 && dz == -1) return nb.negZ;
    if (dx == 1 && dz == 1) return nb.posXPosZ;
    if (dx == 1 && dz == -1) return nb.posXNegZ;
    if (dx == -1 && dz == 1) return nb.negXPosZ;
    return nb.negXNegZ;
}

inline uint8_t sampleBlock(
    const Chunk& chunk,
    const ChunkNeighbors& nb,
    int x, int y, int z
) {
    if (y < 0 || y >= kChunkSizeY) {
        return BLK_AIR;
    }
    int lx = 0, lz = 0;
    const Chunk* c = resolveChunk(chunk, nb, x, z, lx, lz);
    return c ? c->getBlock(lx, y, lz) : static_cast<uint8_t>(BLK_AIR);
}

inline bool sampleLight(
    const Chunk& chunk,
    const ChunkNeighbors& nb,
    int x, int y, int z,
    int& outSky,
    int& outBlk
) {
    if (y >= kChunkSizeY) {
        outSky = 15;
        outBlk = 0;
        return true;
    }
    if (y < 0) {
        outSky = 0;
        outBlk = 0;
        return true;
    }
    int lx = 0, lz = 0;
    const Chunk* c = resolveChunk(chunk, nb, x, z, lx, lz);
    if (!c) {
        outSky = 0;
        outBlk = 0;
        return false;
    }
    outSky = static_cast<int>(c->getSkyLight(lx, y, lz));
    outBlk = static_cast<int>(c->getBlockLight(lx, y, lz));
    return true;
}

inline bool isOccludingForAo(
    const Chunk& chunk,
    const ChunkNeighbors& nb,
    int x, int y, int z
) {
    const uint8_t blk = sampleBlock(chunk, nb, x, y, z);
    return blk != BLK_AIR && BlockRegistry::isSolid(blk) && !BlockRegistry::isTransparent(blk);
}

inline int calcVertexAo(bool side1, bool side2, bool corner) {
    if (side1 && side2) return 0;
    return 3 - (static_cast<int>(side1) + static_cast<int>(side2) + static_cast<int>(corner));
}

// Perhatikan: penjuru v0..v3 sepadan dengan {vBL, vBR, vTR, vTL} dalam susunan CCW setiap muka
void pushLitQuad(
    std::vector<ChunkVertex>& out,
    const Chunk& chunk,
    const ChunkNeighbors& nb,
    int x, int y, int z,
    int faceDir,
    uint8_t tileIdx,
    uint8_t selfEmission
) {
    constexpr float kGrid = 16.0f;
    constexpr float kPad = 0.0012f;
    const int tx = tileIdx & 15;
    const int ty = tileIdx >> 4;

    const uint16_t u0 = normU16((static_cast<float>(tx) / kGrid) + kPad);
    const uint16_t u1 = normU16((static_cast<float>(tx + 1) / kGrid) - kPad);
    const uint16_t v0 = normU16((static_cast<float>(ty) / kGrid) + kPad);
    const uint16_t v1 = normU16((static_cast<float>(ty + 1) / kGrid) - kPad);

    const uint8_t bx = static_cast<uint8_t>(x);
    const uint8_t by = static_cast<uint8_t>(y);
    const uint8_t bz = static_cast<uint8_t>(z);
    const uint8_t x1 = static_cast<uint8_t>(x + 1);
    const uint8_t y1 = static_cast<uint8_t>(y + 1);
    const uint8_t z1 = static_cast<uint8_t>(z + 1);

    int nx = x, ny = y, nz = z;
    float dirShade = 1.0f;
    // Vektor offset untuk 4 bucu {vBL, vBR, vTR, vTL}: (side1, side2) pada satah muka jiran
    int s1[4][3]{};
    int s2[4][3]{};
    ChunkVertex verts[4]{};

    switch (faceDir) {
        case FACE_POS_Y: // Atas (+Y)
            ny = y + 1;
            dirShade = 1.00f;
            verts[0] = {bx, y1, z1, 255, 255, 0, u0, v1, 0};
            verts[1] = {x1, y1, z1, 255, 255, 0, u1, v1, 0};
            verts[2] = {x1, y1, bz, 255, 255, 0, u1, v0, 0};
            verts[3] = {bx, y1, bz, 255, 255, 0, u0, v0, 0};
            s1[0][0] = -1; s2[0][2] =  1;
            s1[1][0] =  1; s2[1][2] =  1;
            s1[2][0] =  1; s2[2][2] = -1;
            s1[3][0] = -1; s2[3][2] = -1;
            break;
        case FACE_NEG_Y: // Bawah (-Y)
            ny = y - 1;
            dirShade = 0.58f;
            verts[0] = {bx, by, bz, 255, 255, 0, u0, v1, 0};
            verts[1] = {x1, by, bz, 255, 255, 0, u1, v1, 0};
            verts[2] = {x1, by, z1, 255, 255, 0, u1, v0, 0};
            verts[3] = {bx, by, z1, 255, 255, 0, u0, v0, 0};
            s1[0][0] = -1; s2[0][2] = -1;
            s1[1][0] =  1; s2[1][2] = -1;
            s1[2][0] =  1; s2[2][2] =  1;
            s1[3][0] = -1; s2[3][2] =  1;
            break;
        case FACE_POS_Z: // Depan (+Z)
            nz = z + 1;
            dirShade = 0.86f;
            verts[0] = {bx, by, z1, 255, 255, 0, u0, v1, 0};
            verts[1] = {x1, by, z1, 255, 255, 0, u1, v1, 0};
            verts[2] = {x1, y1, z1, 255, 255, 0, u1, v0, 0};
            verts[3] = {bx, y1, z1, 255, 255, 0, u0, v0, 0};
            s1[0][0] = -1; s2[0][1] = -1;
            s1[1][0] =  1; s2[1][1] = -1;
            s1[2][0] =  1; s2[2][1] =  1;
            s1[3][0] = -1; s2[3][1] =  1;
            break;
        case FACE_NEG_Z: // Belakang (-Z)
            nz = z - 1;
            dirShade = 0.82f;
            verts[0] = {x1, by, bz, 255, 255, 0, u0, v1, 0};
            verts[1] = {bx, by, bz, 255, 255, 0, u1, v1, 0};
            verts[2] = {bx, y1, bz, 255, 255, 0, u1, v0, 0};
            verts[3] = {x1, y1, bz, 255, 255, 0, u0, v0, 0};
            s1[0][0] =  1; s2[0][1] = -1;
            s1[1][0] = -1; s2[1][1] = -1;
            s1[2][0] = -1; s2[2][1] =  1;
            s1[3][0] =  1; s2[3][1] =  1;
            break;
        case FACE_POS_X: // Kanan (+X)
            nx = x + 1;
            dirShade = 0.74f;
            verts[0] = {x1, by, z1, 255, 255, 0, u0, v1, 0};
            verts[1] = {x1, by, bz, 255, 255, 0, u1, v1, 0};
            verts[2] = {x1, y1, bz, 255, 255, 0, u1, v0, 0};
            verts[3] = {x1, y1, z1, 255, 255, 0, u0, v0, 0};
            s1[0][2] =  1; s2[0][1] = -1;
            s1[1][2] = -1; s2[1][1] = -1;
            s1[2][2] = -1; s2[2][1] =  1;
            s1[3][2] =  1; s2[3][1] =  1;
            break;
        case FACE_NEG_X: // Kiri (-X)
        default:
            nx = x - 1;
            dirShade = 0.70f;
            verts[0] = {bx, by, bz, 255, 255, 0, u0, v1, 0};
            verts[1] = {bx, by, z1, 255, 255, 0, u1, v1, 0};
            verts[2] = {bx, y1, z1, 255, 255, 0, u1, v0, 0};
            verts[3] = {bx, y1, bz, 255, 255, 0, u0, v0, 0};
            s1[0][2] = -1; s2[0][1] = -1;
            s1[1][2] =  1; s2[1][1] = -1;
            s1[2][2] =  1; s2[2][1] =  1;
            s1[3][2] = -1; s2[3][1] =  1;
            break;
    }

    static constexpr float kAoCurve[4] = {0.48f, 0.68f, 0.85f, 1.00f};

    int centerSky = (ny > 26) ? 15 : 0;
    int centerBlk = 0;
    if (!sampleLight(chunk, nb, nx, ny, nz, centerSky, centerBlk)) {
        centerSky = (ny > 26) ? 15 : 0;
        centerBlk = 0;
    }
    if (selfEmission > centerBlk) {
        centerBlk = static_cast<int>(selfEmission);
    }

    int aoVals[4]{3, 3, 3, 3};

    for (int i = 0; i < 4; ++i) {
        const int p1x = nx + s1[i][0];
        const int p1y = ny + s1[i][1];
        const int p1z = nz + s1[i][2];

        const int p2x = nx + s2[i][0];
        const int p2y = ny + s2[i][1];
        const int p2z = nz + s2[i][2];

        const int cx = nx + s1[i][0] + s2[i][0];
        const int cy = ny + s1[i][1] + s2[i][1];
        const int cz = nz + s1[i][2] + s2[i][2];

        const bool occ1 = isOccludingForAo(chunk, nb, p1x, p1y, p1z);
        const bool occ2 = isOccludingForAo(chunk, nb, p2x, p2y, p2z);
        const bool occC = isOccludingForAo(chunk, nb, cx, cy, cz);

        if (selfEmission > 0) {
            // Blok lampu (Glowstone) sentiasa bersinar terang tanpa bayang sudut gelap
            aoVals[i] = 3;
            verts[i].shade = static_cast<uint8_t>(235 + (dirShade > 0.9f ? 20 : 10));
            verts[i].skyLight = lightToByte(centerSky);
            verts[i].blockLight = lightToByte(static_cast<int>(selfEmission));
            continue;
        }

        const int ao = calcVertexAo(occ1, occ2, occC);
        aoVals[i] = ao;

        const float finalShade = std::clamp(dirShade * kAoCurve[ao], 0.0f, 1.0f);
        verts[i].shade = static_cast<uint8_t>(finalShade * 255.0f + 0.5f);

        // Licinkan cahaya langit & cahaya obor daripada 4 sel jiran yang tidak terhalang
        int skySum = centerSky;
        int blkSum = centerBlk;
        int weight = 1;

        if (!occ1) {
            int ls = 0, lb = 0;
            if (sampleLight(chunk, nb, p1x, p1y, p1z, ls, lb)) {
                skySum += ls; blkSum += lb; ++weight;
            }
        }
        if (!occ2) {
            int ls = 0, lb = 0;
            if (sampleLight(chunk, nb, p2x, p2y, p2z, ls, lb)) {
                skySum += ls; blkSum += lb; ++weight;
            }
        }
        if (!(occ1 && occ2) && !occC) {
            int ls = 0, lb = 0;
            if (sampleLight(chunk, nb, cx, cy, cz, ls, lb)) {
                skySum += ls; blkSum += lb; ++weight;
            }
        }

        const int avgSky = (skySum + (weight / 2)) / weight;
        const int avgBlk = (blkSum + (weight / 2)) / weight;
        verts[i].skyLight = lightToByte(avgSky);
        verts[i].blockLight = lightToByte(avgBlk);
    }

    // Putar susunan CCW satu langkah supaya pepenjuru quad selari dengan bayang AO
    if (aoVals[0] + aoVals[2] < aoVals[1] + aoVals[3]) {
        out.push_back(verts[1]);
        out.push_back(verts[2]);
        out.push_back(verts[3]);
        out.push_back(verts[0]);
    } else {
        out.push_back(verts[0]);
        out.push_back(verts[1]);
        out.push_back(verts[2]);
        out.push_back(verts[3]);
    }
}

void pushCrossQuads(
    std::vector<ChunkVertex>& out,
    const Chunk& chunk,
    const ChunkNeighbors& nb,
    int x, int y, int z,
    uint8_t tileIdx
) {
    constexpr float kGrid = 16.0f;
    constexpr float kPad = 0.0012f;
    const int tx = tileIdx & 15;
    const int ty = tileIdx >> 4;
    const uint16_t u0 = normU16((static_cast<float>(tx) / kGrid) + kPad);
    const uint16_t u1 = normU16((static_cast<float>(tx + 1) / kGrid) - kPad);
    const uint16_t v0 = normU16((static_cast<float>(ty) / kGrid) + kPad);
    const uint16_t v1 = normU16((static_cast<float>(ty + 1) / kGrid) - kPad);

    const uint8_t bx = static_cast<uint8_t>(x);
    const uint8_t by = static_cast<uint8_t>(y);
    const uint8_t bz = static_cast<uint8_t>(z);
    const uint8_t x1 = static_cast<uint8_t>(x + 1);
    const uint8_t y1 = static_cast<uint8_t>(y + 1);
    const uint8_t z1 = static_cast<uint8_t>(z + 1);

    int sky = 15, blk = 0;
    if (!sampleLight(chunk, nb, x, y, z, sky, blk)) {
        sky = 15;
        blk = 0;
    }
    const uint8_t sl = lightToByte(sky);
    const uint8_t bl = lightToByte(blk);
    const uint8_t shA = 235;
    const uint8_t shB = 220;

    out.push_back({bx, by, bz, shA, sl, bl, u0, v1, 0});
    out.push_back({x1, by, z1, shA, sl, bl, u1, v1, 0});
    out.push_back({x1, y1, z1, shA, sl, bl, u1, v0, 0});
    out.push_back({bx, y1, bz, shA, sl, bl, u0, v0, 0});

    out.push_back({x1, by, z1, shA, sl, bl, u0, v1, 0});
    out.push_back({bx, by, bz, shA, sl, bl, u1, v1, 0});
    out.push_back({bx, y1, bz, shA, sl, bl, u1, v0, 0});
    out.push_back({x1, y1, z1, shA, sl, bl, u0, v0, 0});

    out.push_back({x1, by, bz, shB, sl, bl, u0, v1, 0});
    out.push_back({bx, by, z1, shB, sl, bl, u1, v1, 0});
    out.push_back({bx, y1, z1, shB, sl, bl, u1, v0, 0});
    out.push_back({x1, y1, bz, shB, sl, bl, u0, v0, 0});

    out.push_back({bx, by, z1, shB, sl, bl, u0, v1, 0});
    out.push_back({x1, by, bz, shB, sl, bl, u1, v1, 0});
    out.push_back({x1, y1, bz, shB, sl, bl, u1, v0, 0});
    out.push_back({bx, y1, z1, shB, sl, bl, u0, v0, 0});
}

} // namespace

void ChunkMesher::buildMesh(
    const Chunk& chunk,
    const ChunkNeighbors& neighbors,
    ChunkMeshData& outMesh
) {
    outMesh.chunkKey = chunk.key();
    outMesh.cx = chunk.cx();
    outMesh.cz = chunk.cz();
    outMesh.maxY = std::min(chunk.maxNonAirY() + 1, kChunkSizeY);
    outMesh.opaqueVerts.clear();
    outMesh.transVerts.clear();
    outMesh.torches.clear();
    outMesh.lanterns.clear();

    const int maxY = std::min(chunk.maxNonAirY(), kChunkSizeY - 1);
    if (maxY < 0) {
        return;
    }

    outMesh.opaqueVerts.reserve(4096);
    outMesh.transVerts.reserve(512);

    static constexpr int kDirs[6][3] = {
        { 0,  1,  0}, // FACE_POS_Y
        { 0, -1,  0}, // FACE_NEG_Y
        { 0,  0,  1}, // FACE_POS_Z
        { 0,  0, -1}, // FACE_NEG_Z
        { 1,  0,  0}, // FACE_POS_X
        {-1,  0,  0}  // FACE_NEG_X
    };

    for (int y = 0; y <= maxY; ++y) {
        for (int z = 0; z < kChunkSizeZ; ++z) {
            for (int x = 0; x < kChunkSizeX; ++x) {
                const uint8_t blk = chunk.getBlock(x, y, z);
                if (blk == BLK_AIR) {
                    continue;
                }

                const BlockDef& def = BlockRegistry::get(blk);
                if (def.customProp) {
                    if (blk == BLK_TORCH) {
                        outMesh.torches.push_back({
                            static_cast<uint8_t>(x),
                            static_cast<uint8_t>(y),
                            static_cast<uint8_t>(z)
                        });
                    } else if (blk == BLK_LANTERN) {
                        outMesh.lanterns.push_back({
                            static_cast<uint8_t>(x),
                            static_cast<uint8_t>(y),
                            static_cast<uint8_t>(z)
                        });
                    }
                    continue;
                }

                if (BlockRegistry::isCrossPlant(blk)) {
                    pushCrossQuads(outMesh.opaqueVerts, chunk, neighbors, x, y, z, def.tileSide);
                    continue;
                }

                auto& target = def.translucent ? outMesh.transVerts : outMesh.opaqueVerts;

                for (int f = 0; f < 6; ++f) {
                    const int nx = x + kDirs[f][0];
                    const int ny = y + kDirs[f][1];
                    const int nz = z + kDirs[f][2];

                    if (ny < 0) {
                        continue;
                    }

                    if ((blk == BLK_LADDER || blk == BLK_FENCE) &&
                        (f == FACE_POS_Y || f == FACE_NEG_Y)) {
                        continue;
                    }
                    if (blk == BLK_DOOR_OPEN &&
                        (f == FACE_POS_Z || f == FACE_NEG_Z || f == FACE_NEG_Y)) {
                        continue;
                    }

                    const uint8_t nbBlk = sampleBlock(chunk, neighbors, nx, ny, nz);
                    bool visible = false;

                    if (def.translucent) {
                        visible = (nbBlk == BLK_AIR) ||
                                  (nbBlk != blk && BlockRegistry::isTransparent(nbBlk));
                    } else if (def.transparent) {
                        if (blk == BLK_GLASS || blk == BLK_FENCE) {
                            visible = (nbBlk != blk) && BlockRegistry::isTransparent(nbBlk);
                        } else {
                            visible = BlockRegistry::isTransparent(nbBlk);
                        }
                    } else {
                        visible = BlockRegistry::isTransparent(nbBlk);
                    }

                    if (visible) {
                        pushLitQuad(
                            target,
                            chunk,
                            neighbors,
                            x, y, z,
                            f,
                            BlockRegistry::tileForFace(blk, f),
                            def.lightEmission
                        );
                    }
                }
            }
        }
    }
}

} // namespace km
