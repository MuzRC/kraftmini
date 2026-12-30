#include "core/Engine.h"
#include "core/AndroidLog.h"

#include <cmath>

namespace km {

Engine::Engine()
    : renderer_(std::make_unique<GlRenderer>()) {
    KM_LOGI("KraftMini Engine created (Phase 1)");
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
}

void Engine::onDrawFrame() {
    const auto now = std::chrono::steady_clock::now();
    float dt = 0.016f;
    if (hasLastFrame_) {
        dt = std::chrono::duration<float>(now - lastFrameTime_).count();
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 0.1f) dt = 0.1f; // Hadkan lonjakan masa selepas jeda
    }
    lastFrameTime_ = now;
    hasLastFrame_ = true;

    if (!paused_) {
        rotationRad_ += dt * 0.9f;
        if (rotationRad_ > 6.2831853f) {
            rotationRad_ -= 6.2831853f;
        }
    }

    renderer_->render(rotationRad_);

    fpsAccumSec_ += dt;
    fpsFrames_++;
    if (fpsAccumSec_ >= 0.5f) {
        currentFps_.store(static_cast<float>(fpsFrames_) / fpsAccumSec_);
        fpsAccumSec_ = 0.0f;
        fpsFrames_ = 0;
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

} // namespace km
