#include "core/Engine.h"
#include "core/AndroidLog.h"

#include <algorithm>
#include <cstdio>

namespace km {

Engine::Engine()
    : renderer_(std::make_unique<GlRenderer>()),
      world_(std::make_unique<World>(20260401u)) {
    world_->setRenderDistance(4);
    world_->primeSpawnArea(0, 0);
    resetPlayerToSpawn();
    KM_LOGI("KraftMini Engine created (Phase 6 Voxel Lighting + Day/Night)");
}

Engine::~Engine() {
    KM_LOGI("KraftMini Engine destroyed");
}

void Engine::resetPlayerToSpawn() {
    player_.setFlying(desiredFlying_.load());
    player_.resetToSpawn(*world_);
    camera_.setPosition(player_.eyeX(), player_.eyeY(), player_.eyeZ(), 0.0f, -0.10f);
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

void Engine::onSurfaceCreated() {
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

bool Engine::toggleFlyMode() {
    const bool next = !desiredFlying_.load();
    desiredFlying_.store(next);
    return next;
}

void Engine::setSelectedBlock(int blockId) {
    if (blockId > BLK_AIR && blockId < BLK_COUNT && blockId != BLK_BEDROCK) {
        selectedBlockId_.store(blockId);
    }
}

void Engine::requestBreakBlock() {
    std::lock_guard<std::mutex> lock(inputMutex_);
    if (pendingBreakCount_ < 4) {
        pendingBreakCount_++;
    }
}

void Engine::requestPlaceBlock() {
    std::lock_guard<std::mutex> lock(inputMutex_);
    if (pendingPlaceCount_ < 4) {
        pendingPlaceCount_++;
    }
}

int Engine::cycleTimeMode() {
    const int next = (timeMode_.load() + 1) % 4;
    timeMode_.store(next);
    return next;
}

bool Engine::handleBlockBreak(const RaycastHit& hit) {
    if (!hit.hit) return false;
    // Lindungi bedrock di dasar dunia supaya pemain tidak jatuh ke ruang kosong
    if (hit.by <= 0 || hit.blockId == BLK_BEDROCK) {
        return false;
    }
    world_->setBlockWorld(hit.bx, hit.by, hit.bz, BLK_AIR);
    return true;
}

bool Engine::handleBlockPlace(const RaycastHit& hit, uint8_t blockId) {
    if (!hit.hit) return false;
    if (hit.nx == 0 && hit.ny == 0 && hit.nz == 0) return false;

    const int tx = hit.bx + hit.nx;
    const int ty = hit.by + hit.ny;
    const int tz = hit.bz + hit.nz;
    if (ty <= 0 || ty >= kChunkSizeY - 1) {
        return false;
    }

    const uint8_t existing = world_->getBlockWorld(tx, ty, tz);
    if (existing != BLK_AIR && existing != BLK_WATER) {
        return false;
    }

    // Halang meletak blok pepejal tepat dalam kotak badan pemain
    if (BlockRegistry::isSolid(blockId) && player_.intersectsBlock(tx, ty, tz)) {
        return false;
    }

    world_->setBlockWorld(tx, ty, tz, blockId);
    return true;
}

void Engine::onDrawFrame() {
    const auto now = std::chrono::steady_clock::now();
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
        }

        if (rdChanged) {
            applyRenderDistanceLocked(newRd);
        }
        if (doReset) {
            resetPlayerToSpawn();
        }
        if (dYaw != 0.0f || dPitch != 0.0f) {
            camera_.addLookDelta(dYaw, dPitch);
        }

        const bool wantFly = desiredFlying_.load();
        if (player_.isFlying() != wantFly) {
            player_.setFlying(wantFly);
        }

        player_.update(*world_, camera_.yaw(), fwd, str, vert, dt);
        camera_.setEyePosition(player_.eyeX(), player_.eyeY(), player_.eyeZ());
    }

    // Raycast DDA daripada mata kamera untuk kesan blok disasar tanda +
    float lookX = 0.0f, lookY = 0.0f, lookZ = -1.0f;
    camera_.getLookVector(lookX, lookY, lookZ);
    RaycastHit hit = Raycast::cast(
        *world_,
        camera_.x(), camera_.y(), camera_.z(),
        lookX, lookY, lookZ,
        5.5f
    );

    bool worldEdited = false;
    if (breakReqs > 0) {
        if (handleBlockBreak(hit)) {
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
            worldEdited = true;
            hit = Raycast::cast(
                *world_,
                camera_.x(), camera_.y(), camera_.z(),
                lookX, lookY, lookZ,
                5.5f
            );
        }
    }

    // Jika blok baru diubah, bina semula mesh chunk terjejas (+ jiran sempadan) serta-merta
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

    world_->updateStreaming(
        player_.x(),
        player_.z(),
        [this](const ChunkMeshData& mesh) {
            renderer_->uploadChunkMesh(mesh);
        },
        [this](int64_t unloadedKey) {
            renderer_->removeChunkMesh(unloadedKey);
        }
    );

    TargetSelection sel{};
    if (hit.hit) {
        sel.active = true;
        sel.bx = hit.bx;
        sel.by = hit.by;
        sel.bz = hit.bz;
    }

    if (!paused_) {
        elapsedSec_ += dt;
        const int tm = timeMode_.load();
        if (tm == 0) {
            constexpr float kCycleDurationSec = 240.0f; // 4 minit penuh siang-malam
            timeOfDay_ += dt / kCycleDurationSec;
            if (timeOfDay_ >= 1.0f) timeOfDay_ -= 1.0f;
        } else if (tm == 1) {
            timeOfDay_ = 0.25f; // Tengah hari cerah
        } else if (tm == 2) {
            timeOfDay_ = 0.49f; // Senja jingga
        } else {
            timeOfDay_ = 0.75f; // Tengah malam (uji obor & glowstone)
        }
    }

    float vp[16];
    float rotVp[16];
    camera_.buildViewProjMatrix(vp);
    camera_.buildRotationOnlyViewProjMatrix(rotVp);
    renderer_->render(vp, rotVp, camera_.x(), camera_.y(), camera_.z(), timeOfDay_, elapsedSec_, sel);

    fpsAccumSec_ += dt;
    fpsFrames_++;
    if (fpsAccumSec_ >= 0.35f) {
        currentFps_.store(static_cast<float>(fpsFrames_) / fpsAccumSec_);
        fpsAccumSec_ = 0.0f;
        fpsFrames_ = 0;

        const char* modeLabel = player_.isFlying()
            ? "Terbang"
            : (player_.isInWater() ? "Berenang" : "Jalan");

        char posBuf[80];
        std::snprintf(
            posBuf, sizeof(posBuf), "XYZ: %.1f, %.1f, %.1f (%s)",
            player_.x(), player_.y(), player_.z(), modeLabel
        );

        const RenderStats rs = renderer_->lastStats();
        const float ramMb = static_cast<float>(world_->activeChunkCount() * (kChunkTotalBytes / 1024)) / 1024.0f;
        const char* targetName = hit.hit ? BlockRegistry::get(hit.blockId).name : "-";
        // Tukar timeOfDay (0.0=06:00, 0.25=12:00, 0.50=18:00, 0.75=00:00) ke jam HH:MM
        int totalMin = static_cast<int>(timeOfDay_ * 1440.0f + 360.0f) % 1440;
        int hh = totalMin / 60;
        int mm = totalMin % 60;
        char statsBuf[160];
        std::snprintf(
            statsBuf, sizeof(statsBuf),
            "Chunk: %d (%d) | %02d:%02d | RAM: %.1f MB | Sasar: %s",
            world_->activeChunkCount(),
            rs.drawnChunks,
            hh, mm,
            ramMb,
            targetName
        );

        std::lock_guard<std::mutex> lock(statsMutex_);
        posText_ = posBuf;
        worldStatsText_ = statsBuf;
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
