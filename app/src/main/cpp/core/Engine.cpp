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
    resetCameraToSpawn();
    KM_LOGI("KraftMini Engine created (Phase 4 Infinite World + Worker Thread)");
}

Engine::~Engine() {
    KM_LOGI("KraftMini Engine destroyed");
}

void Engine::resetCameraToSpawn() {
    const int groundY = world_ ? world_->surfaceHeightAt(2, 16) : 31;
    camera_.setPosition(2.5f, static_cast<float>(groundY + 7), 16.5f, 0.0f, -0.25f);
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

    // Muat naik segera 9 chunk terdekat supaya skrin terus terisi selepas konteks EGL sedia
    world_->markAllChunksDirty();
    world_->rebuildImmediateBudget(
        camera_.x(),
        camera_.z(),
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

void Engine::onDrawFrame() {
    const auto now = std::chrono::steady_clock::now();
    float dt = 0.016f;
    if (hasLastFrame_) {
        dt = std::chrono::duration<float>(now - lastFrameTime_).count();
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 0.1f) dt = 0.1f;
    }
    lastFrameTime_ = now;
    hasLastFrame_ = true;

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
        }

        if (rdChanged) {
            applyRenderDistanceLocked(newRd);
        }
        if (doReset) {
            resetCameraToSpawn();
        }
        if (dYaw != 0.0f || dPitch != 0.0f) {
            camera_.addLookDelta(dYaw, dPitch);
        }
        if (fwd != 0.0f || str != 0.0f || vert != 0.0f) {
            constexpr float kFlySpeed = 11.5f;
            camera_.moveLocal(fwd, str, vert, kFlySpeed, dt);
        }
    }

    // Penstriman chunk dinamik + buang chunk jauh + bina mesh ikut bajet bingkai
    world_->updateStreaming(
        camera_.x(),
        camera_.z(),
        [this](const ChunkMeshData& mesh) {
            renderer_->uploadChunkMesh(mesh);
        },
        [this](int64_t unloadedKey) {
            renderer_->removeChunkMesh(unloadedKey);
        }
    );

    float vp[16];
    camera_.buildViewProjMatrix(vp);
    renderer_->render(vp, camera_.x(), camera_.y(), camera_.z());

    fpsAccumSec_ += dt;
    fpsFrames_++;
    if (fpsAccumSec_ >= 0.35f) {
        currentFps_.store(static_cast<float>(fpsFrames_) / fpsAccumSec_);
        fpsAccumSec_ = 0.0f;
        fpsFrames_ = 0;

        char posBuf[64];
        std::snprintf(
            posBuf, sizeof(posBuf), "XYZ: %.1f, %.1f, %.1f",
            camera_.x(), camera_.y(), camera_.z()
        );

        const RenderStats rs = renderer_->lastStats();
        const float ramMb = static_cast<float>(world_->chunkMemoryKB()) / 1024.0f;
        char statsBuf[128];
        std::snprintf(
            statsBuf, sizeof(statsBuf),
            "Chunk: %d (Lukis: %d | Jana: %d) | RD: %d | RAM: %.1f MB",
            world_->activeChunkCount(),
            rs.drawnChunks,
            world_->pendingGenCount(),
            activeRenderDistance_.load(),
            ramMb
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
