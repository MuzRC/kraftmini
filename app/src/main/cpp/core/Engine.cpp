#include "core/Engine.h"
#include "core/AndroidLog.h"

#include <cstdio>

namespace km {

Engine::Engine()
    : renderer_(std::make_unique<GlRenderer>()),
      world_(std::make_unique<World>()) {
    // Jana grid 5x5 chunk (radius = 2 -> 25 chunk = 80x80 blok)
    world_->generateInitialGrid(2);
    KM_LOGI("KraftMini Engine created (Phase 3 Chunk System)");
}

Engine::~Engine() {
    KM_LOGI("KraftMini Engine destroyed");
}

void Engine::onSurfaceCreated() {
    hasLastFrame_ = false;
    fpsAccumSec_ = 0.0f;
    fpsFrames_ = 0;
    renderer_->init();

    // Muat naik semula semua mesh chunk jika konteks EGL baru dicipta semula
    world_->markAllChunksDirty();
    world_->rebuildDirtyChunks([this](const ChunkMeshData& mesh) {
        renderer_->uploadChunkMesh(mesh);
    });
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
        }

        if (doReset) {
            camera_.reset();
        }
        if (dYaw != 0.0f || dPitch != 0.0f) {
            camera_.addLookDelta(dYaw, dPitch);
        }
        if (fwd != 0.0f || str != 0.0f || vert != 0.0f) {
            constexpr float kFlySpeed = 9.0f;
            camera_.moveLocal(fwd, str, vert, kFlySpeed, dt);
        }
    }

    // Kemas kini mana-mana chunk yang ditanda dirty sebelum melukis
    world_->rebuildDirtyChunks([this](const ChunkMeshData& mesh) {
        renderer_->uploadChunkMesh(mesh);
    });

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
        char statsBuf[96];
        std::snprintf(
            statsBuf, sizeof(statsBuf),
            "Chunk: %d (Lukis: %d) | Muka: %d | RAM: %d KB",
            world_->activeChunkCount(),
            rs.drawnChunks,
            rs.drawnQuads,
            world_->chunkMemoryKB()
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
