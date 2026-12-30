#include "core/Engine.h"
#include "core/AndroidLog.h"

#include <cstdio>

namespace km {

Engine::Engine()
    : renderer_(std::make_unique<GlRenderer>()) {
    KM_LOGI("KraftMini Engine created (Phase 2)");
}

Engine::~Engine() {
    KM_LOGI("KraftMini Engine destroyed");
}

void Engine::onSurfaceCreated() {
    hasLastFrame_ = false;
    fpsAccumSec_ = 0.0f;
    fpsFrames_ = 0;
    renderer_->init();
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
            constexpr float kFlySpeed = 6.2f;
            camera_.moveLocal(fwd, str, vert, kFlySpeed, dt);
        }
    }

    float vp[16];
    camera_.buildViewProjMatrix(vp);
    renderer_->render(vp);

    fpsAccumSec_ += dt;
    fpsFrames_++;
    if (fpsAccumSec_ >= 0.35f) {
        currentFps_.store(static_cast<float>(fpsFrames_) / fpsAccumSec_);
        fpsAccumSec_ = 0.0f;
        fpsFrames_ = 0;

        char buf[64];
        std::snprintf(
            buf, sizeof(buf), "XYZ: %.1f, %.1f, %.1f",
            camera_.x(), camera_.y(), camera_.z()
        );
        std::lock_guard<std::mutex> lock(statsMutex_);
        posText_ = buf;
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

} // namespace km
