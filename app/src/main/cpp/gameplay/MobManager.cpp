#include "gameplay/MobManager.h"
#include "world/BlockRegistry.h"

#include <algorithm>
#include <cmath>

namespace km {

namespace {

constexpr float kTwoPi = 6.2831853f;
constexpr float kGravity = 22.0f;

inline int fastFloor(float v) {
    const int i = static_cast<int>(v);
    return (v < static_cast<float>(i)) ? (i - 1) : i;
}

inline int chunkCoord(int w) {
    return World::floorDiv16(w);
}

bool isAreaFree(const World& world, float x, float y, float z, float hw, float h) {
    const int minX = fastFloor(x - hw);
    const int maxX = fastFloor(x + hw);
    const int minY = fastFloor(y + 0.05f);
    const int maxY = fastFloor(y + h - 0.05f);
    const int minZ = fastFloor(z - hw);
    const int maxZ = fastFloor(z + hw);

    for (int by = minY; by <= maxY; ++by) {
        for (int bz = minZ; bz <= maxZ; ++bz) {
            for (int bx = minX; bx <= maxX; ++bx) {
                if (BlockRegistry::isSolid(world.getBlockWorld(bx, by, bz))) {
                    return false;
                }
            }
        }
    }
    return true;
}

} // namespace

void MobManager::clear() {
    mobs_.clear();
    tnts_.clear();
    spawnCooldown_ = 0.8f;
}

void MobManager::setPeacefulMode(bool peaceful) {
    peacefulMode_ = peaceful;
    if (peacefulMode_) {
        mobs_.erase(
            std::remove_if(mobs_.begin(), mobs_.end(), [](const MobEntity& m) {
                return m.type == MOB_ZOMBIE;
            }),
            mobs_.end()
        );
    }
}

float MobManager::randFloat01() {
    rngState_ = rngState_ * 1664525u + 1013904223u;
    return static_cast<float>((rngState_ >> 8) & 0xFFFFu) / 65535.0f;
}

int MobManager::randInt(int minVal, int maxVal) {
    if (maxVal <= minVal) return minVal;
    const float r = randFloat01();
    const int span = maxVal - minVal + 1;
    return std::min(maxVal, minVal + static_cast<int>(r * static_cast<float>(span)));
}

void MobManager::igniteTnt(int bx, int by, int bz) {
    if (tnts_.size() >= 8) return;
    tnts_.push_back({
        static_cast<float>(bx) + 0.5f,
        static_cast<float>(by),
        static_cast<float>(bz) + 0.5f,
        1.25f
    });
}

bool MobManager::tryHitMob(
    float eyeX, float eyeY, float eyeZ,
    float dirX, float dirY, float dirZ,
    float maxDist,
    int attackDamage,
    const MobUpdateCallbacks& cb
) {
    const float len = std::sqrt(dirX * dirX + dirY * dirY + dirZ * dirZ);
    if (len < 1e-5f) return false;
    dirX /= len;
    dirY /= len;
    dirZ /= len;

    int bestIdx = -1;
    float bestT = maxDist;

    for (size_t i = 0; i < mobs_.size(); ++i) {
        const MobEntity& m = mobs_[i];
        const float minX = m.x - m.halfWidth - 0.15f;
        const float maxX = m.x + m.halfWidth + 0.15f;
        const float minY = m.y;
        const float maxY = m.y + m.height + 0.10f;
        const float minZ = m.z - m.halfWidth - 0.15f;
        const float maxZ = m.z + m.halfWidth + 0.15f;

        // Ujian sinar-kotak (slab intersection) pantas
        auto slab = [](float o, float d, float bMin, float bMax, float& tNear, float& tFar) -> bool {
            if (std::fabs(d) < 1e-6f) {
                return (o >= bMin && o <= bMax);
            }
            float t1 = (bMin - o) / d;
            float t2 = (bMax - o) / d;
            if (t1 > t2) std::swap(t1, t2);
            if (t1 > tNear) tNear = t1;
            if (t2 < tFar) tFar = t2;
            return tNear <= tFar;
        };

        float tNear = 0.0f;
        float tFar = bestT;
        if (slab(eyeX, dirX, minX, maxX, tNear, tFar) &&
            slab(eyeY, dirY, minY, maxY, tNear, tFar) &&
            slab(eyeZ, dirZ, minZ, maxZ, tNear, tFar) &&
            tFar >= 0.0f && tNear <= bestT) {
            bestT = std::max(0.0f, tNear);
            bestIdx = static_cast<int>(i);
        }
    }

    if (bestIdx < 0) return false;

    MobEntity& m = mobs_[static_cast<size_t>(bestIdx)];
    m.hp -= std::max(1, attackDamage);
    m.hurtTimer = 0.28f;
    m.vx = dirX * 5.2f;
    m.vz = dirZ * 5.2f;
    m.vy = 4.6f;
    m.onGround = false;

    // Haiwan jinak melarikan diri seketika selepas dipukul
    if (m.type != MOB_ZOMBIE) {
        m.yaw = std::atan2(dirX, -dirZ);
        m.moving = true;
        m.aiTimer = 2.6f;
    }

    if (cb.onSound) cb.onSound(SFX_MOB_HURT);

    if (m.hp <= 0) {
        if (m.type == MOB_SHEEP && cb.onMobRewardBlock) {
            cb.onMobRewardBlock(BLK_WOOL_WHITE);
        } else if (m.type == MOB_ZOMBIE && cb.onMobRewardBlock) {
            cb.onMobRewardBlock(BLK_COBBLE);
        }
        if (m.type == MOB_COW || m.type == MOB_CHICKEN) {
            if (cb.onMobRewardBlock) {
                cb.onMobRewardBlock(ITEM_COOKED_MEAT);
            }
            if (cb.onRestoreHunger) {
                cb.onRestoreHunger(2);
            }
        }
        mobs_.erase(mobs_.begin() + bestIdx);
    }
    return true;
}

bool MobManager::trySpawnMob(const World& world, MobType type, float playerX, float playerZ) {
    const float angle = randFloat01() * kTwoPi;
    const float dist = 10.0f + randFloat01() * 18.0f;
    const int wx = fastFloor(playerX + std::cos(angle) * dist);
    const int wz = fastFloor(playerZ + std::sin(angle) * dist);

    // Pastikan chunk sasaran sudah wujud dalam RAM
    if (!world.findChunk(chunkCoord(wx), chunkCoord(wz))) {
        return false;
    }

    // Cari permukaan tanah pepejal dari atas ke bawah
    int groundY = -1;
    for (int y = 90; y >= 4; --y) {
        const uint8_t b = world.getBlockWorld(wx, y, wz);
        if (b == BLK_AIR) continue;
        if (b == BLK_WATER || b == BLK_LEAVES || b == BLK_TORCH) return false;
        if (BlockRegistry::isSolid(b)) {
            groundY = y;
            break;
        }
    }
    if (groundY < 4 || groundY > 86) return false;

    const uint8_t topBlk = world.getBlockWorld(wx, groundY, wz);
    if (type != MOB_ZOMBIE && topBlk != BLK_GRASS && topBlk != BLK_SAND && topBlk != BLK_SNOW) {
        return false;
    }

    // Pastikan 2 blok ruang udara di atas tanah
    if (BlockRegistry::isSolid(world.getBlockWorld(wx, groundY + 1, wz)) ||
        BlockRegistry::isSolid(world.getBlockWorld(wx, groundY + 2, wz))) {
        return false;
    }

    MobEntity mob{};
    mob.type = type;
    mob.x = static_cast<float>(wx) + 0.5f;
    mob.y = static_cast<float>(groundY + 1) + 0.02f;
    mob.z = static_cast<float>(wz) + 0.5f;
    mob.yaw = randFloat01() * kTwoPi;
    mob.aiTimer = 1.0f + randFloat01() * 3.0f;
    mob.soundTimer = 4.0f + randFloat01() * 9.0f;
    mob.onGround = true;

    switch (type) {
        case MOB_COW:
            mob.halfWidth = 0.42f;
            mob.height = 1.32f;
            mob.hp = mob.maxHp = 10;
            mob.moveSpeed = 1.55f;
            break;
        case MOB_SHEEP:
            mob.halfWidth = 0.38f;
            mob.height = 1.22f;
            mob.hp = mob.maxHp = 8;
            mob.moveSpeed = 1.65f;
            break;
        case MOB_CHICKEN:
            mob.halfWidth = 0.25f;
            mob.height = 0.72f;
            mob.hp = mob.maxHp = 4;
            mob.moveSpeed = 1.95f;
            break;
        case MOB_ZOMBIE:
            mob.halfWidth = 0.32f;
            mob.height = 1.80f;
            mob.hp = mob.maxHp = 14;
            mob.moveSpeed = 2.45f;
            break;
    }

    mobs_.push_back(mob);
    return true;
}

void MobManager::spawnInitialOrNearby(const World& world, float playerX, float playerZ, float sunHeight) {
    int passiveCount = 0;
    int hostileCount = 0;
    for (const MobEntity& m : mobs_) {
        if (m.type == MOB_ZOMBIE) ++hostileCount;
        else ++passiveCount;
    }

    if (passiveCount < kMaxPassiveMobs) {
        const int r = randInt(0, 2);
        const MobType passiveType = (r == 0) ? MOB_COW : ((r == 1) ? MOB_SHEEP : MOB_CHICKEN);
        trySpawnMob(world, passiveType, playerX, playerZ);
    }

    const bool isNight = (sunHeight < 0.02f);
    if (!peacefulMode_ && isNight && hostileCount < kMaxHostileMobs) {
        trySpawnMob(world, MOB_ZOMBIE, playerX, playerZ);
    }
}

void MobManager::updateSingleMob(
    MobEntity& mob,
    const World& world,
    float playerX, float playerY, float playerZ,
    bool isCreative,
    float sunHeight,
    float dt,
    const MobUpdateCallbacks& cb
) {
    if (mob.hurtTimer > 0.0f) {
        mob.hurtTimer = std::max(0.0f, mob.hurtTimer - dt);
    }
    if (mob.attackCooldown > 0.0f) {
        mob.attackCooldown = std::max(0.0f, mob.attackCooldown - dt);
    }

    // Zombi terbakar bila matahari naik terang
    if (mob.type == MOB_ZOMBIE && sunHeight > 0.20f) {
        mob.aiTimer -= dt;
        if (mob.aiTimer <= 0.0f) {
            mob.aiTimer = 0.75f;
            mob.hp -= 3;
            mob.hurtTimer = 0.22f;
        }
    }

    const float dxP = playerX - mob.x;
    const float dzP = playerZ - mob.z;
    const float distPSq = dxP * dxP + dzP * dzP;

    // Bunyi ambien berkala bila berdekatan pemain (< 18 blok)
    mob.soundTimer -= dt;
    if (mob.soundTimer <= 0.0f) {
        mob.soundTimer = 7.0f + randFloat01() * 11.0f;
        if (distPSq < 18.0f * 18.0f && cb.onSound) {
            if (mob.type == MOB_COW) cb.onSound(SFX_MOB_COW);
            else if (mob.type == MOB_SHEEP) cb.onSound(SFX_MOB_SHEEP);
            else if (mob.type == MOB_CHICKEN) cb.onSound(SFX_MOB_CHICKEN);
            else cb.onSound(SFX_MOB_ZOMBIE);
        }
    }

    // AI arah & kelajuan
    float desiredVx = 0.0f;
    float desiredVz = 0.0f;

    if (mob.type == MOB_ZOMBIE && !isCreative && !peacefulMode_ && distPSq < 15.0f * 15.0f) {
        // Zombi mengejar pemain dalam mod Survival
        mob.yaw = std::atan2(dxP, -dzP);
        mob.moving = true;
        desiredVx = std::sin(mob.yaw) * mob.moveSpeed;
        desiredVz = -std::cos(mob.yaw) * mob.moveSpeed;

        const float dyP = std::fabs((playerY + 0.8f) - (mob.y + 0.9f));
        if (distPSq < 1.35f * 1.35f && dyP < 1.6f && mob.attackCooldown <= 0.0f) {
            mob.attackCooldown = 1.15f;
            if (cb.onDamagePlayer) {
                cb.onDamagePlayer(3);
            }
        }
    } else {
        mob.aiTimer -= dt;
        if (mob.aiTimer <= 0.0f) {
            if (mob.moving && randFloat01() < 0.45f) {
                mob.moving = false;
                mob.aiTimer = 1.5f + randFloat01() * 3.0f;
            } else {
                mob.moving = true;
                mob.yaw = randFloat01() * kTwoPi;
                mob.aiTimer = 2.0f + randFloat01() * 4.0f;
            }
        }
        if (mob.moving) {
            desiredVx = std::sin(mob.yaw) * mob.moveSpeed;
            desiredVz = -std::cos(mob.yaw) * mob.moveSpeed;
        }
    }

    // Adun kelajuan (membenarkan knockback mereda secara semula jadi)
    const float blend = std::min(1.0f, dt * 6.5f);
    mob.vx += (desiredVx - mob.vx) * blend;
    mob.vz += (desiredVz - mob.vz) * blend;

    // Semak chunk sedia di bawah mob
    if (!world.findChunk(chunkCoord(fastFloor(mob.x)), chunkCoord(fastFloor(mob.z)))) {
        return;
    }

    const uint8_t feetBlk = world.getBlockWorld(fastFloor(mob.x), fastFloor(mob.y + 0.1f), fastFloor(mob.z));
    const bool inWater = (feetBlk == BLK_WATER);
    if (inWater) {
        mob.vy = 2.6f; // Terapung dalam air
    } else {
        mob.vy -= kGravity * dt;
        if (mob.vy < -22.0f) mob.vy = -22.0f;
    }

    // Gerak mendatar X & Z dengan auto-lompat naik 1 blok jika terhalang
    const float nextX = mob.x + mob.vx * dt;
    const float nextZ = mob.z + mob.vz * dt;
    bool blockedHoriz = false;

    if (isAreaFree(world, nextX, mob.y, mob.z, mob.halfWidth, mob.height)) {
        mob.x = nextX;
    } else {
        blockedHoriz = true;
    }

    if (isAreaFree(world, mob.x, mob.y, nextZ, mob.halfWidth, mob.height)) {
        mob.z = nextZ;
    } else {
        blockedHoriz = true;
    }

    if (blockedHoriz && mob.onGround) {
        const uint8_t frontBlk = world.getBlockWorld(
            fastFloor(nextX + (mob.vx > 0.0f ? mob.halfWidth : -mob.halfWidth)),
            fastFloor(mob.y + 0.35f),
            fastFloor(nextZ + (mob.vz > 0.0f ? mob.halfWidth : -mob.halfWidth))
        );
        if (!BlockRegistry::isFence(frontBlk) &&
            isAreaFree(world, nextX, mob.y + 1.05f, nextZ, mob.halfWidth, mob.height)) {
            mob.vy = 7.4f;
            mob.onGround = false;
        } else {
            // Tukar arah jika dinding terlalu tinggi
            mob.yaw += 1.6f + randFloat01() * 2.0f;
        }
    }

    // Gerak menegak Y
    const float nextY = mob.y + mob.vy * dt;
    if (isAreaFree(world, mob.x, nextY, mob.z, mob.halfWidth, mob.height)) {
        mob.y = nextY;
        mob.onGround = false;
    } else {
        if (mob.vy < 0.0f) {
            mob.y = std::floor(mob.y) + 0.01f;
            mob.onGround = true;
        }
        mob.vy = 0.0f;
    }

    if (mob.y < 1.5f) {
        mob.y = 1.5f;
        mob.vy = 0.0f;
        mob.onGround = true;
    }

    // Animasi ayunan kaki berkadar dengan kelajuan mendatar
    const float speedSq = mob.vx * mob.vx + mob.vz * mob.vz;
    if (speedSq > 0.08f) {
        mob.walkPhase += dt * std::sqrt(speedSq) * 4.5f;
        if (mob.walkPhase > kTwoPi) mob.walkPhase -= kTwoPi;
    } else {
        mob.walkPhase *= std::max(0.0f, 1.0f - dt * 8.0f);
    }

    // Sampel tahap cahaya dunia pada kedudukan mob
    const int mx = fastFloor(mob.x);
    const int my = std::clamp(fastFloor(mob.y + 0.6f), 0, kChunkSizeY - 1);
    const int mz = fastFloor(mob.z);
    if (const Chunk* ch = world.findChunk(chunkCoord(mx), chunkCoord(mz))) {
        const int mlx = World::floorMod16(mx);
        const int mlz = World::floorMod16(mz);
        const float skyL = static_cast<float>(ch->getSkyLight(mlx, my, mlz)) / 15.0f;
        const float blkL = static_cast<float>(ch->getBlockLight(mlx, my, mlz)) / 15.0f;
        const float dayScale = std::clamp((sunHeight + 0.25f) * 1.6f, 0.22f, 1.0f);
        mob.lightLevel = std::clamp(std::max(skyL * dayScale, blkL), 0.16f, 1.0f);
    }
}

void MobManager::detonateTnt(
    World& world,
    const PrimedTnt& tnt,
    float playerX, float playerY, float playerZ,
    bool isCreative,
    const MobUpdateCallbacks& cb
) {
    const int cx = fastFloor(tnt.x);
    const int cy = fastFloor(tnt.y);
    const int cz = fastFloor(tnt.z);
    constexpr int kRadius = 2;

    for (int dy = -kRadius; dy <= kRadius; ++dy) {
        const int wy = cy + dy;
        if (wy <= 0 || wy >= kChunkSizeY - 1) continue;
        for (int dz = -kRadius; dz <= kRadius; ++dz) {
            for (int dx = -kRadius; dx <= kRadius; ++dx) {
                const float distSq = static_cast<float>(dx * dx + dy * dy + dz * dz);
                if (distSq > 6.5f) continue;
                const int wx = cx + dx;
                const int wz = cz + dz;
                const uint8_t blk = world.getBlockWorld(wx, wy, wz);
                if (blk == BLK_AIR || blk == BLK_BEDROCK) continue;
                if (blk == BLK_TNT) {
                    world.setBlockWorld(wx, wy, wz, BLK_AIR);
                    igniteTnt(wx, wy, wz); // Tindak balas berantai TNT!
                } else {
                    world.setBlockWorld(wx, wy, wz, BLK_AIR);
                }
            }
        }
    }

    if (cb.onSound) cb.onSound(SFX_EXPLODE);
    if (cb.onWorldExploded) cb.onWorldExploded();

    // Kerosakan letupan jika pemain berdiri terlalu dekat dalam Survival
    if (!isCreative && !peacefulMode_) {
        const float dx = playerX - tnt.x;
        const float dy = playerY - tnt.y;
        const float dz = playerZ - tnt.z;
        const float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 < 4.5f * 4.5f && cb.onDamagePlayer) {
            cb.onDamagePlayer(6);
        }
    }
}

void MobManager::update(
    World& world,
    float playerX, float playerY, float playerZ,
    bool isCreative,
    float sunHeight,
    float dt,
    const MobUpdateCallbacks& cb
) {
    // 1. Kemas kini fius TNT
    for (size_t i = 0; i < tnts_.size(); ) {
        tnts_[i].fuseSec -= dt;
        if (tnts_[i].fuseSec <= 0.0f) {
            const PrimedTnt exploded = tnts_[i];
            tnts_.erase(tnts_.begin() + static_cast<ptrdiff_t>(i));
            detonateTnt(world, exploded, playerX, playerY, playerZ, isCreative, cb);
        } else {
            ++i;
        }
    }

    // 2. Spawn berkala mob berdekatan pemain
    spawnCooldown_ -= dt;
    if (spawnCooldown_ <= 0.0f) {
        spawnCooldown_ = 1.8f;
        spawnInitialOrNearby(world, playerX, playerZ, sunHeight);
    }

    // 3. Kemas kini setiap mob & despawn jika terlalu jauh (> 42 blok) atau mati
    for (size_t i = 0; i < mobs_.size(); ) {
        MobEntity& m = mobs_[i];
        const float dx = m.x - playerX;
        const float dz = m.z - playerZ;
        if (dx * dx + dz * dz > 42.0f * 42.0f || m.hp <= 0) {
            mobs_.erase(mobs_.begin() + static_cast<ptrdiff_t>(i));
            continue;
        }
        updateSingleMob(m, world, playerX, playerY, playerZ, isCreative, sunHeight, dt, cb);
        if (m.hp <= 0) {
            mobs_.erase(mobs_.begin() + static_cast<ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
}

} // namespace km
