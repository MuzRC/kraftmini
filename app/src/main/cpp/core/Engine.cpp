#include "core/Engine.h"
#include "core/AndroidLog.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <thread>

namespace km {

namespace {
inline int floorDiv16(float v) {
    const int iv = static_cast<int>(std::floor(v));
    return World::floorDiv16(iv);
}
} // namespace

Engine::Engine()
    : renderer_(std::make_unique<GlRenderer>()),
      world_(std::make_unique<World>(20260401u, false, "")) {
    world_->setRenderDistance(4);
    world_->primeSpawnArea(0, 0);
    resetPlayerToSpawn();
    snapshotPlayerStateLocked();
    KM_LOGI("KraftMini Engine created (v1.0 Final Android 8 Tuning)");
}

Engine::~Engine() {
    std::lock_guard<std::mutex> lock(worldOpMutex_);
    if (world_) {
        world_->saveAllModifiedChunks();
    }
    KM_LOGI("KraftMini Engine destroyed");
}

void Engine::resetPlayerToSpawn() {
    const bool allowFly = creativeMode_.load() && desiredFlying_.load();
    desiredFlying_.store(allowFly);
    player_.setFlying(allowFly);
    player_.resetToSpawn(*world_);
    playerHp_ = 20;
    playerHunger_ = 20;
    damageFlashSec_ = 0.0f;
    playerWalkPhase_ = 0.0f;
    playerWalkAmount_ = 0.0f;
    playerBodyYaw_ = 0.0f;
    playerSwingSec_ = 0.0f;
    camera_.setPosition(player_.eyeX(), player_.eyeY(), player_.eyeZ(), 0.0f, -0.10f);
}

void Engine::snapshotPlayerStateLocked() {
    std::lock_guard<std::mutex> lock(statsMutex_);
    cachedPlayerState_[0] = player_.x();
    cachedPlayerState_[1] = player_.y();
    cachedPlayerState_[2] = player_.z();
    cachedPlayerState_[3] = camera_.yaw();
    cachedPlayerState_[4] = camera_.pitch();
    cachedPlayerState_[5] = player_.isFlying() ? 1.0f : 0.0f;
    cachedPlayerState_[6] = timeOfDay_;
}

void Engine::applyRenderDistanceLocked(int rd) {
    const int clamped = std::clamp(rd, 3, 6);
    activeRenderDistance_.store(clamped);
    if (world_) {
        world_->setRenderDistance(clamped);
    }
    const float farFog = static_cast<float>(clamped * kChunkSizeX) - 2.0f;
    const float nearFog = farFog * 0.56f;
    if (renderer_) {
        renderer_->setFogRange(nearFog, farFog);
    }
    camera_.setFarPlane(farFog + 48.0f);
}

void Engine::applyLoadWorldOnGlThread(const WorldLoadRequest& req) {
    KM_LOGI(
        "Loading world: seed=%u flat=%d creative=%d savedPose=%d dir=%s",
        req.seed, req.flatWorld ? 1 : 0, req.creativeMode ? 1 : 0,
        req.hasSavedPose ? 1 : 0, req.chunksDir.c_str()
    );

    if (world_) {
        world_->saveAllModifiedChunks();
    }
    if (renderer_) {
        renderer_->clearChunkMeshes();
    }
    mobManager_.clear();
    mobManager_.setPeacefulMode(peacefulMode_.load());
    world_.reset();
    player_.clearSpawnPoint();
    playerHp_ = 20;
    playerHunger_ = 20;
    damageFlashSec_ = 0.0f;

    creativeMode_.store(req.creativeMode);
    const bool allowFly = req.creativeMode && req.isFlying;
    desiredFlying_.store(allowFly);
    timeMode_.store(std::clamp(req.timeMode, 0, 3));
    timeOfDay_ = std::clamp(req.timeOfDay, 0.0f, 0.9999f);

    const uint32_t safeSeed = (req.seed == 0u) ? 20260401u : req.seed;
    const int rd = activeRenderDistance_.load();
    world_ = std::make_unique<World>(safeSeed, req.flatWorld, req.chunksDir);
    world_->setRenderDistance(rd);

    const int primeCx = req.hasSavedPose ? floorDiv16(req.playerX) : 0;
    const int primeCz = req.hasSavedPose ? floorDiv16(req.playerZ) : 0;
    world_->primeSpawnArea(primeCx, primeCz);

    if (req.hasSavedPose) {
        player_.setFlying(allowFly);
        player_.setPosition(req.playerX, req.playerY, req.playerZ);
        if (!allowFly) {
            player_.ensureNotStuck(*world_);
        }
        playerBodyYaw_ = req.playerYaw;
        playerWalkPhase_ = 0.0f;
        playerWalkAmount_ = 0.0f;
        playerSwingSec_ = 0.0f;
        camera_.setPosition(
            player_.eyeX(), player_.eyeY(), player_.eyeZ(),
            req.playerYaw, req.playerPitch
        );
    } else {
        resetPlayerToSpawn();
    }

    snapshotPlayerStateLocked();

    {
        std::lock_guard<std::mutex> lock(eventMutex_);
        pendingBlockEvents_.clear();
        pendingSoundEvents_.clear();
        pendingInteractions_.clear();
    }

    world_->markAllChunksDirty();
    world_->rebuildImmediateBudget(
        player_.x(),
        player_.z(),
        9,
        [this](const ChunkMeshData& mesh) {
            if (renderer_) renderer_->uploadChunkMesh(mesh);
        }
    );
}

void Engine::onSurfaceCreated() {
    std::lock_guard<std::mutex> lock(worldOpMutex_);
    hasLastFrame_ = false;
    fpsAccumSec_ = 0.0f;
    fpsFrames_ = 0;
    renderer_->init();

    applyRenderDistanceLocked(activeRenderDistance_.load());

    world_->markAllChunksDirty();
    world_->rebuildImmediateBudget(
        player_.x(),
        player_.z(),
        9,
        [this](const ChunkMeshData& mesh) {
            renderer_->uploadChunkMesh(mesh);
        }
    );
}

void Engine::onSurfaceChanged(int width, int height) {
    renderer_->resize(width, height);
    if (height > 0) {
        camera_.setAspect(static_cast<float>(width) / static_cast<float>(height));
    }
}

void Engine::uploadTextureAtlas(const uint8_t* rgba, int width, int height) {
    if (renderer_) {
        renderer_->uploadTextureAtlas(rgba, width, height);
    }
}

void Engine::setMoveInput(float forward, float strafe, float vertical) {
    std::lock_guard<std::mutex> lock(inputMutex_);
    moveForward_ = forward;
    moveStrafe_ = strafe;
    moveVertical_ = vertical;
}

void Engine::addLookDelta(float deltaYaw, float deltaPitch) {
    std::lock_guard<std::mutex> lock(inputMutex_);
    pendingYaw_ += deltaYaw;
    pendingPitch_ += deltaPitch;
}

void Engine::resetCamera() {
    std::lock_guard<std::mutex> lock(inputMutex_);
    resetRequested_ = true;
}

void Engine::setRenderDistance(int radiusChunks) {
    std::lock_guard<std::mutex> lock(inputMutex_);
    pendingRenderDistance_ = std::clamp(radiusChunks, 3, 6);
    renderDistanceDirty_ = true;
}

void Engine::setMenuOrbitMode(bool orbitActive) {
    menuOrbit_.store(orbitActive);
    if (!orbitActive) {
        std::lock_guard<std::mutex> lock(inputMutex_);
        pendingYaw_ = 0.0f;
        pendingPitch_ = 0.0f;
        pendingBreakCount_ = 0;
        pendingPlaceCount_ = 0;
    }
}

void Engine::setCreativeMode(bool creative) {
    creativeMode_.store(creative);
    if (!creative) {
        desiredFlying_.store(false);
    }
}

void Engine::requestLoadWorld(const WorldLoadRequest& req) {
    std::lock_guard<std::mutex> lock(inputMutex_);
    pendingLoadReq_ = req;
    loadWorldPending_ = true;
    pendingBreakCount_ = 0;
    pendingPlaceCount_ = 0;
    pendingYaw_ = 0.0f;
    pendingPitch_ = 0.0f;
}

void Engine::setTimeMode(int mode) {
    timeMode_.store(std::clamp(mode, 0, 3));
}

int Engine::cycleTimeMode() {
    const int next = (timeMode_.load() + 1) % 4;
    timeMode_.store(next);
    return next;
}

void Engine::setCameraMode(int mode) {
    cameraMode_.store(std::clamp(mode, 0, 2));
}

int Engine::cycleCameraMode() {
    const int next = (cameraMode_.load() + 1) % 3;
    cameraMode_.store(next);
    return next;
}

void Engine::setPeacefulMode(bool peaceful) {
    peacefulMode_.store(peaceful);
}

void Engine::setTargetFps(int targetFps) {
    const int snapped = (targetFps <= 32) ? 30 : ((targetFps <= 50) ? 45 : 60);
    targetFps_.store(snapped);
}

void Engine::requestTrimMemory() {
    trimMemoryRequested_.store(true);
}

int Engine::saveWorldNow() {
    std::lock_guard<std::mutex> lock(worldOpMutex_);
    if (!world_) return 0;
    snapshotPlayerStateLocked();
    return world_->saveAllModifiedChunks();
}

std::array<float, 7> Engine::getPlayerState() const {
    std::lock_guard<std::mutex> lock(statsMutex_);
    return cachedPlayerState_;
}

bool Engine::toggleFlyMode() {
    if (!creativeMode_.load()) {
        desiredFlying_.store(false);
        return false;
    }
    const bool next = !desiredFlying_.load();
    desiredFlying_.store(next);
    return next;
}

void Engine::setSelectedBlock(int blockId) {
    if (blockId == 0) {
        selectedBlockId_.store(0);
        return;
    }
    if (blockId > BLK_AIR && blockId < BLK_COUNT && blockId != BLK_BEDROCK && blockId != BLK_DOOR_OPEN) {
        selectedBlockId_.store(blockId);
    }
}

void Engine::setArmorTier(int tier) {
    armorTier_.store(std::clamp(tier, 0, 4));
}

void Engine::requestBreakBlock() {
    if (menuOrbit_.load()) return;
    std::lock_guard<std::mutex> lock(inputMutex_);
    if (pendingBreakCount_ < 4) {
        pendingBreakCount_++;
    }
}

void Engine::requestPlaceBlock() {
    if (menuOrbit_.load()) return;
    std::lock_guard<std::mutex> lock(inputMutex_);
    if (pendingPlaceCount_ < 4) {
        pendingPlaceCount_++;
    }
}

void Engine::pushBlockEvent(int code) {
    std::lock_guard<std::mutex> lock(eventMutex_);
    if (pendingBlockEvents_.size() < 64) {
        pendingBlockEvents_.push_back(code);
    }
}

void Engine::pushSoundEvent(int soundId) {
    if (soundId <= SFX_NONE) return;
    std::lock_guard<std::mutex> lock(eventMutex_);
    if (pendingSoundEvents_.size() < 24) {
        pendingSoundEvents_.push_back(soundId);
    }
}

std::vector<int> Engine::drainBlockEvents() {
    std::vector<int> out;
    std::lock_guard<std::mutex> lock(eventMutex_);
    out.swap(pendingBlockEvents_);
    return out;
}

void Engine::pushInteractionEvent(int type, int x, int y, int z) {
    std::lock_guard<std::mutex> lock(eventMutex_);
    if (pendingInteractions_.size() < 32) {
        pendingInteractions_.push_back(type);
        pendingInteractions_.push_back(x);
        pendingInteractions_.push_back(y);
        pendingInteractions_.push_back(z);
    }
}

std::vector<int> Engine::drainSoundEvents() {
    std::vector<int> out;
    std::lock_guard<std::mutex> lock(eventMutex_);
    out.swap(pendingSoundEvents_);
    return out;
}

std::vector<int> Engine::drainInteractionEvents() {
    std::vector<int> out;
    std::lock_guard<std::mutex> lock(eventMutex_);
    out.swap(pendingInteractions_);
    return out;
}

std::array<int, 4> Engine::getVitals() const {
    std::lock_guard<std::mutex> lock(statsMutex_);
    return cachedVitals_;
}

void Engine::applyPlayerDamageLocked(int amount) {
    if (creativeMode_.load() || amount <= 0) return;
    const int tier = armorTier_.load();
    static constexpr float kDmgMult[5] = {1.00f, 0.75f, 0.50f, 0.35f, 0.20f};
    const int reduced = std::max(1, static_cast<int>(std::round(static_cast<float>(amount) * kDmgMult[std::clamp(tier, 0, 4)])));
    playerHp_ = std::max(0, playerHp_ - reduced);
    damageFlashSec_ = 0.28f;
    pushSoundEvent(SFX_PLAYER_HURT);
    if (playerHp_ <= 0) {
        // Auto-respawn segera ke titik mula (dunia & isi beg kekal selamat)
        resetPlayerToSpawn();
    }
}

bool Engine::handleBlockBreak(const RaycastHit& hit) {
    if (!hit.hit) return false;
    if (hit.by <= 0 || hit.blockId == BLK_BEDROCK) {
        return false;
    }
    // Nyalakan fius TNT apabila blok TNT dipukul/dipecahkan!
    if (hit.blockId == BLK_TNT) {
        if (!world_->setBlockWorld(hit.bx, hit.by, hit.bz, BLK_AIR)) {
            return false;
        }
        mobManager_.igniteTnt(hit.bx, hit.by, hit.bz);
        pushSoundEvent(SFX_FUSE);
        return true;
    }
    const uint8_t dropId = BlockRegistry::survivalDrop(hit.blockId);
    if (!world_->setBlockWorld(hit.bx, hit.by, hit.bz, BLK_AIR)) {
        return false;
    }
    pushSoundEvent(SFX_BREAK);
    if (dropId > BLK_AIR && dropId < BLK_COUNT) {
        pushBlockEvent(static_cast<int>(dropId));
    }
    if (!creativeMode_.load() && hit.blockId == BLK_LEAVES) {
        const uint32_t appleHash = static_cast<uint32_t>(hit.bx * 73 ^ hit.by * 19 ^ hit.bz * 37);
        if ((appleHash & 3u) == 0u) {
            pushBlockEvent(static_cast<int>(ITEM_APPLE));
        }
    }
    if (hit.blockId == BLK_CHEST) {
        pushInteractionEvent(3, hit.bx, hit.by, hit.bz);
    }
    if (!creativeMode_.load() && selectedBlockId_.load() == static_cast<int>(ITEM_PICKAXE_DIAMOND)) {
        if (hit.blockId == BLK_STONE || hit.blockId == BLK_COBBLE ||
            hit.blockId == BLK_DIAMOND_ORE || hit.blockId == BLK_GOLD ||
            hit.blockId == BLK_COAL_ORE || hit.blockId == BLK_IRON_ORE) {
            if (dropId > BLK_AIR && dropId < BLK_COUNT) {
                pushBlockEvent(static_cast<int>(dropId));
            }
        }
    }
    return true;
}

bool Engine::handleBlockPlace(const RaycastHit& hit, uint8_t blockId) {
    if (hit.hit) {
        if (hit.blockId == BLK_DOOR_CLOSED) {
            if (world_->setBlockWorld(hit.bx, hit.by, hit.bz, BLK_DOOR_OPEN)) {
                pushSoundEvent(SFX_PLACE);
                return true;
            }
        } else if (hit.blockId == BLK_DOOR_OPEN) {
            if (!player_.intersectsBlock(hit.bx, hit.by, hit.bz) &&
                world_->setBlockWorld(hit.bx, hit.by, hit.bz, BLK_DOOR_CLOSED)) {
                pushSoundEvent(SFX_PLACE);
                return true;
            }
        } else if (hit.blockId == BLK_BED) {
            player_.setSpawnPoint(
                static_cast<float>(hit.bx) + 0.5f,
                static_cast<float>(hit.by) + 1.05f,
                static_cast<float>(hit.bz) + 0.5f
            );
            const float sunH = std::sin(timeOfDay_ * 6.2831853f);
            if (sunH < 0.25f || timeOfDay_ > 0.42f) {
                timeOfDay_ = 0.08f;
                const int tm = timeMode_.load();
                if (tm == 2 || tm == 3) {
                    timeMode_.store(0);
                }
            }
            if (!creativeMode_.load()) {
                playerHp_ = std::min(20, playerHp_ + 4);
            }
            pushSoundEvent(SFX_JUMP);
            return true;
        } else if (hit.blockId == BLK_CHEST) {
            pushInteractionEvent(1, hit.bx, hit.by, hit.bz);
            pushSoundEvent(SFX_PLACE);
            return true;
        } else if (hit.blockId == BLK_FURNACE) {
            pushInteractionEvent(2, hit.bx, hit.by, hit.bz);
            pushSoundEvent(SFX_PLACE);
            return true;
        }
    }

    if (BlockRegistry::isArmor(blockId)) {
        pushInteractionEvent(4, static_cast<int>(blockId), 0, 0);
        pushSoundEvent(SFX_PLACE);
        return true;
    }

    if (BlockRegistry::isFood(blockId)) {
        if (!creativeMode_.load() && playerHunger_ >= 20 && playerHp_ >= 20) {
            return false;
        }
        playerHunger_ = std::min(20, playerHunger_ + BlockRegistry::foodRestoreHunger(blockId));
        playerHp_ = std::min(20, playerHp_ + BlockRegistry::foodRestoreHp(blockId));
        pushSoundEvent(SFX_STEP);
        if (!creativeMode_.load()) {
            pushBlockEvent(-static_cast<int>(blockId));
        }
        return true;
    }

    if (blockId == ITEM_BUCKET_EMPTY) {
        float lookX = 0.0f, lookY = 0.0f, lookZ = -1.0f;
        camera_.getLookVector(lookX, lookY, lookZ);
        const RaycastHit wHit = Raycast::cast(
            *world_, camera_.x(), camera_.y(), camera_.z(),
            lookX, lookY, lookZ, 5.5f, true
        );
        if (wHit.hit && wHit.blockId == BLK_WATER && wHit.by > 0) {
            if (world_->setBlockWorld(wHit.bx, wHit.by, wHit.bz, BLK_AIR)) {
                pushSoundEvent(SFX_PLACE);
                if (!creativeMode_.load()) {
                    pushBlockEvent(-static_cast<int>(ITEM_BUCKET_EMPTY));
                    pushBlockEvent(static_cast<int>(ITEM_BUCKET_WATER));
                }
                return true;
            }
        }
        return false;
    }

    if (blockId == ITEM_BUCKET_WATER) {
        if (!hit.hit || (hit.nx == 0 && hit.ny == 0 && hit.nz == 0)) return false;
        const int tx = hit.bx + hit.nx;
        const int ty = hit.by + hit.ny;
        const int tz = hit.bz + hit.nz;
        if (ty <= 0 || ty >= kChunkSizeY - 1) return false;
        const uint8_t existing = world_->getBlockWorld(tx, ty, tz);
        if (existing != BLK_AIR && existing != BLK_WATER && !BlockRegistry::isCrossPlant(existing)) {
            return false;
        }
        if (world_->setBlockWorld(tx, ty, tz, BLK_WATER)) {
            pushSoundEvent(SFX_PLACE);
            if (!creativeMode_.load()) {
                pushBlockEvent(-static_cast<int>(ITEM_BUCKET_WATER));
                pushBlockEvent(static_cast<int>(ITEM_BUCKET_EMPTY));
            }
            return true;
        }
        return false;
    }

    if (!BlockRegistry::isPlaceableBlock(blockId)) {
        return false;
    }

    if (!hit.hit) return false;
    if (hit.nx == 0 && hit.ny == 0 && hit.nz == 0) return false;

    const int tx = hit.bx + hit.nx;
    const int ty = hit.by + hit.ny;
    const int tz = hit.bz + hit.nz;
    if (ty <= 0 || ty >= kChunkSizeY - 1) {
        return false;
    }

    const uint8_t existing = world_->getBlockWorld(tx, ty, tz);
    if (existing != BLK_AIR && existing != BLK_WATER && !BlockRegistry::isCrossPlant(existing)) {
        return false;
    }

    if (BlockRegistry::isSolid(blockId) && player_.intersectsBlock(tx, ty, tz)) {
        return false;
    }

    if (!world_->setBlockWorld(tx, ty, tz, blockId)) {
        return false;
    }
    pushSoundEvent(SFX_PLACE);
    pushBlockEvent(-static_cast<int>(blockId));
    return true;
}

void Engine::onDrawFrame() {
    const auto frameStart = std::chrono::steady_clock::now();
    {
        std::lock_guard<std::mutex> worldLock(worldOpMutex_);

        const auto now = frameStart;
    float dt = 0.016f;
    if (hasLastFrame_) {
        dt = std::chrono::duration<float>(now - lastFrameTime_).count();
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 0.08f) dt = 0.08f;
    }
    lastFrameTime_ = now;
    hasLastFrame_ = true;

    int breakReqs = 0;
    int placeReqs = 0;
    bool doLoadWorld = false;
    WorldLoadRequest loadReq{};

    if (!paused_) {
        float fwd = 0.0f, str = 0.0f, vert = 0.0f;
        float dYaw = 0.0f, dPitch = 0.0f;
        bool doReset = false;
        bool rdChanged = false;
        int newRd = 4;
        {
            std::lock_guard<std::mutex> lock(inputMutex_);
            fwd = moveForward_;
            str = moveStrafe_;
            vert = moveVertical_;
            dYaw = pendingYaw_;
            dPitch = pendingPitch_;
            pendingYaw_ = 0.0f;
            pendingPitch_ = 0.0f;
            doReset = resetRequested_;
            resetRequested_ = false;
            rdChanged = renderDistanceDirty_;
            newRd = pendingRenderDistance_;
            renderDistanceDirty_ = false;
            breakReqs = pendingBreakCount_;
            placeReqs = pendingPlaceCount_;
            pendingBreakCount_ = 0;
            pendingPlaceCount_ = 0;
            if (loadWorldPending_) {
                doLoadWorld = true;
                loadReq = pendingLoadReq_;
                loadWorldPending_ = false;
            }
        }

        if (trimMemoryRequested_.exchange(false)) {
            if (world_) {
                world_->trimMemory(
                    player_.x(),
                    player_.z(),
                    [this](int64_t unloadedKey) {
                        if (renderer_) renderer_->removeChunkMesh(unloadedKey);
                    }
                );
            }
            applyRenderDistanceLocked(3);
            rdChanged = false;
        }
        if (rdChanged) {
            applyRenderDistanceLocked(newRd);
        }
        if (doLoadWorld) {
            applyLoadWorldOnGlThread(loadReq);
        } else if (doReset) {
            resetPlayerToSpawn();
        }

        if (menuOrbit_.load()) {
            orbitAngle_ += dt * 0.14f;
            const float centerX = 2.5f;
            const float centerZ = 2.5f;
            const float radius = 17.5f;
            const float camX = centerX + std::sin(orbitAngle_) * radius;
            const float camZ = centerZ + std::cos(orbitAngle_) * radius;
            const float baseY = static_cast<float>(world_->surfaceHeightAt(2, 2));
            const float camY = baseY + 10.5f;
            const float yawToCenter = std::atan2(centerX - camX, -(centerZ - camZ));
            camera_.setPosition(camX, camY, camZ, yawToCenter, -0.34f);
            breakReqs = 0;
            placeReqs = 0;
        } else {
            if (dYaw != 0.0f || dPitch != 0.0f) {
                camera_.addLookDelta(dYaw, dPitch);
            }
            const bool wantFly = creativeMode_.load() && desiredFlying_.load();
            if (player_.isFlying() != wantFly) {
                player_.setFlying(wantFly);
            }
            const PlayerMotionEvents mev = player_.update(*world_, camera_.yaw(), fwd, str, vert, dt);
            camera_.setEyePosition(player_.eyeX(), player_.eyeY(), player_.eyeZ());
            snapshotPlayerStateLocked();

            if (mev.jumped) pushSoundEvent(SFX_JUMP);
            if (mev.stepped) pushSoundEvent(SFX_STEP);

            if (mev.movedHorizontalDist > 0.001f) {
                playerWalkPhase_ += mev.movedHorizontalDist * 3.1f;
                if (playerWalkPhase_ > 6.2831853f) playerWalkPhase_ -= 6.2831853f;
                playerWalkAmount_ = std::min(1.0f, playerWalkAmount_ + dt * 10.0f);
            } else {
                playerWalkAmount_ = std::max(0.0f, playerWalkAmount_ - dt * 8.5f);
            }
            const float yawDiff = std::atan2(
                std::sin(camera_.yaw() - playerBodyYaw_),
                std::cos(camera_.yaw() - playerBodyYaw_)
            );
            playerBodyYaw_ += yawDiff * std::min(1.0f, dt * 11.0f);
            if (playerSwingSec_ > 0.0f) {
                playerSwingSec_ = std::max(0.0f, playerSwingSec_ - dt);
            }

            // Kerosakan jatuh & penggunaan tenaga lapar dalam mod Survival
            if (!creativeMode_.load()) {
                if (mev.landedFallDistance > 4.2f) {
                    const int fallDmg = static_cast<int>(mev.landedFallDistance - 3.5f);
                    applyPlayerDamageLocked(fallDmg);
                }
                if (peacefulMode_.load()) {
                    playerHunger_ = 20;
                } else {
                    hungerDistanceAccum_ += mev.movedHorizontalDist;
                    if (hungerDistanceAccum_ >= 38.0f) {
                        hungerDistanceAccum_ = 0.0f;
                        if (playerHunger_ > 2) playerHunger_--;
                    }
                }
                // Pemulihan nyawa semula jadi bila cukup makan atau dalam Mod Aman
                if (playerHp_ < 20 && (peacefulMode_.load() || playerHunger_ >= 16)) {
                    regenTimerSec_ += dt;
                    if (regenTimerSec_ >= 3.0f) {
                        regenTimerSec_ = 0.0f;
                        playerHp_ = std::min(20, playerHp_ + 1);
                    }
                } else {
                    regenTimerSec_ = 0.0f;
                }
            } else {
                playerHp_ = 20;
                playerHunger_ = 20;
            }
        }
    }

    RaycastHit hit{};
    if (!menuOrbit_.load()) {
        float lookX = 0.0f, lookY = 0.0f, lookZ = -1.0f;
        camera_.getLookVector(lookX, lookY, lookZ);
        hit = Raycast::cast(
            *world_,
            camera_.x(), camera_.y(), camera_.z(),
            lookX, lookY, lookZ,
            5.5f
        );

        bool worldEdited = false;
        if (breakReqs > 0) {
            playerSwingSec_ = 0.26f;
            MobUpdateCallbacks hitCb{};
            hitCb.onSound = [this](int sid) { pushSoundEvent(sid); };
            hitCb.onMobRewardBlock = [this](int bid) { pushBlockEvent(bid); };
            hitCb.onRestoreHunger = [this](int amt) {
                playerHunger_ = std::min(20, playerHunger_ + amt);
                if (playerHp_ < 20) playerHp_ = std::min(20, playerHp_ + 2);
            };

            const uint8_t heldNow = static_cast<uint8_t>(std::clamp(selectedBlockId_.load(), 0, static_cast<int>(BLK_COUNT - 1)));
            const int dmg = BlockRegistry::attackDamage(heldNow, creativeMode_.load());
            const float mobMaxDist = hit.hit ? std::min(3.8f, hit.distance) : 3.8f;
            const bool hitMob = mobManager_.tryHitMob(
                camera_.x(), camera_.y(), camera_.z(),
                lookX, lookY, lookZ,
                mobMaxDist,
                dmg,
                hitCb
            );
            if (!hitMob && handleBlockBreak(hit)) {
                worldEdited = true;
                hit = Raycast::cast(
                    *world_,
                    camera_.x(), camera_.y(), camera_.z(),
                    lookX, lookY, lookZ,
                    5.5f
                );
            }
        }
        if (placeReqs > 0) {
            const uint8_t chosen = static_cast<uint8_t>(selectedBlockId_.load());
            if (handleBlockPlace(hit, chosen)) {
                playerSwingSec_ = 0.24f;
                worldEdited = true;
                hit = Raycast::cast(
                    *world_,
                    camera_.x(), camera_.y(), camera_.z(),
                    lookX, lookY, lookZ,
                    5.5f
                );
            }
        }

        if (worldEdited) {
            world_->rebuildImmediateBudget(
                player_.x(),
                player_.z(),
                5,
                [this](const ChunkMeshData& mesh) {
                    renderer_->uploadChunkMesh(mesh);
                }
            );
        }
    }

    const float streamX = menuOrbit_.load() ? 2.5f : player_.x();
    const float streamZ = menuOrbit_.load() ? 2.5f : player_.z();
    world_->updateStreaming(
        streamX,
        streamZ,
        [this](const ChunkMeshData& mesh) {
            renderer_->uploadChunkMesh(mesh);
        },
        [this](int64_t unloadedKey) {
            renderer_->removeChunkMesh(unloadedKey);
        }
    );

    TargetSelection sel{};
    if (!menuOrbit_.load() && hit.hit) {
        sel.active = true;
        sel.bx = hit.bx;
        sel.by = hit.by;
        sel.bz = hit.bz;
    }

    if (!paused_) {
        elapsedSec_ += dt;
        const int tm = timeMode_.load();
        if (tm == 0) {
            constexpr float kCycleDurationSec = 240.0f;
            timeOfDay_ += dt / kCycleDurationSec;
            if (timeOfDay_ >= 1.0f) timeOfDay_ -= 1.0f;
        } else if (tm == 1) {
            timeOfDay_ = 0.25f;
        } else if (tm == 2) {
            timeOfDay_ = 0.49f;
        } else {
            timeOfDay_ = 0.75f;
        }
    }

    if (!paused_) {
        if (damageFlashSec_ > 0.0f) {
            damageFlashSec_ = std::max(0.0f, damageFlashSec_ - dt);
        }
        const bool wantPeaceful = peacefulMode_.load();
        if (mobManager_.isPeacefulMode() != wantPeaceful) {
            mobManager_.setPeacefulMode(wantPeaceful);
        }

        const float sunHeight = std::sin(timeOfDay_ * 6.2831853f);
        bool exploded = false;
        MobUpdateCallbacks mobCb{};
        mobCb.onSound = [this](int sid) {
            if (!menuOrbit_.load()) pushSoundEvent(sid);
        };
        mobCb.onDamagePlayer = [this](int dmg) {
            if (!menuOrbit_.load()) applyPlayerDamageLocked(dmg);
        };
        mobCb.onWorldExploded = [&exploded]() { exploded = true; };

        mobManager_.update(
            *world_,
            player_.x(), player_.y(), player_.z(),
            creativeMode_.load(),
            sunHeight,
            dt,
            mobCb
        );

        if (exploded) {
            world_->rebuildImmediateBudget(
                player_.x(),
                player_.z(),
                9,
                [this](const ChunkMeshData& mesh) {
                    renderer_->uploadChunkMesh(mesh);
                }
            );
        }
    }

    {
        std::lock_guard<std::mutex> lock(statsMutex_);
        cachedVitals_[0] = playerHp_;
        cachedVitals_[1] = playerHunger_;
        cachedVitals_[2] = mobManager_.activeMobCount();
        cachedVitals_[3] = (damageFlashSec_ > 0.0f) ? 1 : 0;
    }

    const int camMode = menuOrbit_.load() ? 0 : cameraMode_.load();
    Camera renderCam = camera_;
    if (!menuOrbit_.load() && camMode != 0) {
        float lookX = 0.0f, lookY = 0.0f, lookZ = -1.0f;
        camera_.getLookVector(lookX, lookY, lookZ);
        const float dirSign = (camMode == 1) ? -1.0f : 1.0f;
        const float desiredDist = (camMode == 1) ? 3.6f : 3.3f;
        const float rx = lookX * dirSign;
        const float ry = lookY * dirSign;
        const float rz = lookZ * dirSign;

        const float eyeX = camera_.x();
        const float eyeY = camera_.y() + (camMode == 1 ? 0.16f : 0.04f);
        const float eyeZ = camera_.z();

        const RaycastHit camHit = Raycast::cast(*world_, eyeX, eyeY, eyeZ, rx, ry, rz, desiredDist);
        const float safeDist = camHit.hit
            ? std::max(0.55f, camHit.distance - 0.35f)
            : desiredDist;

        const float camYaw = (camMode == 1) ? camera_.yaw() : (camera_.yaw() + 3.14159265f);
        const float camPitch = (camMode == 1) ? camera_.pitch() : (-camera_.pitch());
        renderCam.setPosition(
            eyeX + rx * safeDist,
            std::clamp(eyeY + ry * safeDist, 1.2f, static_cast<float>(kChunkSizeY - 2)),
            eyeZ + rz * safeDist,
            camYaw,
            camPitch
        );
    }

    PlayerRenderState playerVisual{};
    if (!menuOrbit_.load()) {
        playerVisual.visibleFirstPerson = (camMode == 0);
        playerVisual.visibleThirdPerson = (camMode != 0);
        playerVisual.x = player_.x();
        playerVisual.y = player_.y();
        playerVisual.z = player_.z();
        playerVisual.bodyYaw = playerBodyYaw_;
        playerVisual.headYaw = camera_.yaw();
        playerVisual.headPitch = camera_.pitch();
        playerVisual.walkPhase = playerWalkPhase_;
        playerVisual.walkAmount = playerWalkAmount_;
        playerVisual.swingProgress = (playerSwingSec_ > 0.0f)
            ? std::clamp(1.0f - (playerSwingSec_ / 0.26f), 0.0f, 1.0f)
            : 0.0f;
        playerVisual.hurtFlash = (damageFlashSec_ > 0.0f);
        playerVisual.heldBlockId = static_cast<uint8_t>(std::clamp(selectedBlockId_.load(), 0, static_cast<int>(BLK_COUNT - 1)));
        playerVisual.armorTier = static_cast<uint8_t>(std::clamp(armorTier_.load(), 0, 4));

        const int px = static_cast<int>(std::floor(player_.x()));
        const int py = std::clamp(static_cast<int>(std::floor(player_.y() + 1.0f)), 0, kChunkSizeY - 1);
        const int pz = static_cast<int>(std::floor(player_.z()));
        const float sunHeight = std::sin(timeOfDay_ * 6.2831853f);
        const float dayScale = std::clamp((sunHeight + 0.25f) * 1.6f, 0.24f, 1.0f);
        if (const Chunk* ch = world_->findChunk(World::floorDiv16(px), World::floorDiv16(pz))) {
            const int lx = World::floorMod16(px);
            const int lz = World::floorMod16(pz);
            const float skyL = static_cast<float>(ch->getSkyLight(lx, py, lz)) / 15.0f;
            const float blkL = static_cast<float>(ch->getBlockLight(lx, py, lz)) / 15.0f;
            playerVisual.lightLevel = std::clamp(std::max(skyL * dayScale, blkL), 0.20f, 1.0f);
        } else {
            playerVisual.lightLevel = dayScale;
        }
    }

    const bool eyeUnderwater = !menuOrbit_.load() && (
        world_->getBlockWorld(
            static_cast<int>(std::floor(renderCam.x())),
            static_cast<int>(std::floor(renderCam.y())),
            static_cast<int>(std::floor(renderCam.z()))
        ) == BLK_WATER
    );

    float vp[16];
    float rotVp[16];
    renderCam.buildViewProjMatrix(vp);
    renderCam.buildRotationOnlyViewProjMatrix(rotVp);
    renderer_->render(
        vp, rotVp,
        renderCam.x(), renderCam.y(), renderCam.z(),
        timeOfDay_, elapsedSec_, sel,
        mobManager_.mobs(),
        mobManager_.primedTnts(),
        playerVisual,
        eyeUnderwater
    );

    fpsAccumSec_ += dt;
    fpsFrames_++;
    if (fpsAccumSec_ >= 0.35f) {
        currentFps_.store(static_cast<float>(fpsFrames_) / fpsAccumSec_);
        fpsAccumSec_ = 0.0f;
        fpsFrames_ = 0;

        const char* gmLabel = creativeMode_.load() ? "Creative" : "Survival";
        const char* moveLabel = player_.isFlying()
            ? "Terbang"
            : (player_.isInWater() ? "Berenang" : "Jalan");

        char posBuf[96];
        std::snprintf(
            posBuf, sizeof(posBuf), "XYZ: %.1f, %.1f, %.1f (%s | %s)",
            player_.x(), player_.y(), player_.z(), gmLabel, moveLabel
        );

        const RenderStats rs = renderer_->lastStats();
        const float ramMb = static_cast<float>(world_->activeChunkCount() * (kChunkTotalBytes / 1024)) / 1024.0f;
        const char* targetName = hit.hit ? BlockRegistry::get(hit.blockId).name : "-";
        int totalMin = static_cast<int>(timeOfDay_ * 1440.0f + 360.0f) % 1440;
        int hh = totalMin / 60;
        int mm = totalMin % 60;
        char statsBuf[160];
        std::snprintf(
            statsBuf, sizeof(statsBuf),
            "Chunk: %d (%d) | Mob: %d | %02d:%02d | Sasar: %s",
            world_->activeChunkCount(),
            rs.drawnChunks,
            mobManager_.activeMobCount(),
            hh, mm,
            targetName
        );
        (void)ramMb;

        std::lock_guard<std::mutex> lock(statsMutex_);
        posText_ = posBuf;
        worldStatsText_ = statsBuf;
    }
    } // Lepaskan worldOpMutex_ sebelum tidur had bingkai

    // Had bingkai pintar (30 / 45 FPS) untuk jimat bateri & kawal haba tablet Android 8
    const int capFps = targetFps_.load();
    if (capFps > 0 && capFps < 60 && !paused_) {
        const auto targetDur = std::chrono::microseconds(1000000 / capFps);
        const auto elapsed = std::chrono::steady_clock::now() - frameStart;
        if (elapsed + std::chrono::milliseconds(1) < targetDur) {
            std::this_thread::sleep_until(frameStart + targetDur);
        }
    }
}

void Engine::onPause() {
    paused_ = true;
    hasLastFrame_ = false;
}

void Engine::onResume() {
    paused_ = false;
    hasLastFrame_ = false;
}

std::string Engine::gpuInfo() const {
    return renderer_ ? renderer_->gpuInfo() : "Tiada renderer";
}

std::string Engine::playerPosString() const {
    std::lock_guard<std::mutex> lock(statsMutex_);
    return posText_;
}

std::string Engine::worldStatsString() const {
    std::lock_guard<std::mutex> lock(statsMutex_);
    return worldStatsText_;
}

} // namespace km
