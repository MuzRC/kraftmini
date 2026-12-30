#pragma once

#include "render/GlRenderer.h"
#include <atomic>
#include <chrono>
#include <memory>
#include <string>

namespace km {

class Engine {
public:
    Engine();
    ~Engine();

    void onSurfaceCreated();
    void onSurfaceChanged(int width, int height);
    void onDrawFrame();
    void onPause();
    void onResume();

    std::string gpuInfo() const;
    float fps() const { return currentFps_.load(); }

private:
    std::unique_ptr<GlRenderer> renderer_;
    std::chrono::steady_clock::time_point lastFrameTime_;
    bool hasLastFrame_ = false;
    bool paused_ = false;

    float rotationRad_ = 0.0f;
    float fpsAccumSec_ = 0.0f;
    int fpsFrames_ = 0;
    std::atomic<float> currentFps_{0.0f};
};

} // namespace km
