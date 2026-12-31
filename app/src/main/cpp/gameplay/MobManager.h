#pragma once

#include "gameplay/SoundIds.h"
#include "world/World.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace km {

enum MobType : uint8_t {
    MOB_COW     = 0,
    MOB_SHEEP   = 1,
    MOB_CHICKEN = 2,
    MOB_ZOMBIE  = 3
};

struct MobEntity {
    MobType type = MOB_COW;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float vz = 0.0f;
    float yaw = 0.0f;
    float walkPhase = 0.0f;
    float halfWidth = 0.40f;
    float height = 1.30f;
    int hp = 10;
    int maxHp = 10;
    float hurtTimer = 0.0f;
    float aiTimer = 1.5f;
    float moveSpeed = 1.6f;
    bool moving = false;
    bool onGround = false;
    float attackCooldown = 0.0f;
    float soundTimer = 6.0f;
    float lightLevel = 1.0f; // 0.15..1.0 disampel dari dunia
};

struct PrimedTnt {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float fuseSec = 1.25f;
};

struct MobUpdateCallbacks {
    std::function<void(int)> onSound;
    std::function<void(int)> onDamagePlayer;          // Kerosakan kepada pemain (Survival)
    std::function<void(int)> onMobRewardBlock;        // Blok ganjaran (contoh Kain Putih)
    std::function<void(int)> onRestoreHunger;         // Pulih lapar bila kalahkan haiwan
    std::function<void()> onWorldExploded;            // Isyarat bina semula mesh selepas TNT
};

class MobManager {
public:
    static constexpr int kMaxPassiveMobs = 8;
    static constexpr int kMaxHostileMobs = 4;

    MobManager() = default;

    void clear();
    void setPeacefulMode(bool peaceful);
    bool isPeacefulMode() const { return peacefulMode_; }

    void igniteTnt(int bx, int by, int bz);

    // Semak serangan pemain menghala ke mob dalam jarak capai; pulangkan true jika kena mob
    bool tryHitMob(
        float eyeX, float eyeY, float eyeZ,
        float dirX, float dirY, float dirZ,
        float maxDist,
        int attackDamage,
        const MobUpdateCallbacks& cb
    );

    void update(
        World& world,
        float playerX, float playerY, float playerZ,
        bool isCreative,
        float sunHeight,
        float dt,
        const MobUpdateCallbacks& cb
    );

    const std::vector<MobEntity>& mobs() const { return mobs_; }
    const std::vector<PrimedTnt>& primedTnts() const { return tnts_; }
    int activeMobCount() const { return static_cast<int>(mobs_.size()); }

private:
    float randFloat01();
    int randInt(int minVal, int maxVal);
    void spawnInitialOrNearby(const World& world, float playerX, float playerZ, float sunHeight);
    bool trySpawnMob(const World& world, MobType type, float playerX, float playerZ);
    void updateSingleMob(
        MobEntity& mob,
        const World& world,
        float playerX, float playerY, float playerZ,
        bool isCreative,
        float sunHeight,
        float dt,
        const MobUpdateCallbacks& cb
    );
    void detonateTnt(
        World& world,
        const PrimedTnt& tnt,
        float playerX, float playerY, float playerZ,
        bool isCreative,
        const MobUpdateCallbacks& cb
    );

    std::vector<MobEntity> mobs_;
    std::vector<PrimedTnt> tnts_;
    bool peacefulMode_ = true; // Lalai Mod Aman (mesra anak kecil)
    float spawnCooldown_ = 1.2f;
    uint32_t rngState_ = 0x51A7F3C9u;
};

} // namespace km
