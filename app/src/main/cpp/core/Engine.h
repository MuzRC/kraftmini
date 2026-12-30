#pragma once

#include "render/Camera.h"
#include "render/GlRenderer.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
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

    void uploadTextureAtlas(const uint8_t* rgba, int width, int height);
    void setMoveInput(float forward, float strafe, float vertical);
    void addLookDelta(float deltaYaw, float deltaPitch);
    void resetCamera();

    std::string gpuInfo() const;
    std::string playerPosString() const;
    float fps() const { return currentFps_.load(); }

private:
    std::unique_ptr<GlRenderer> renderer_;
    Camera camera_;

    mutable std::mutex inputMutex_;
    float moveForward_ = 0.0f;
    float moveStrafe_ = 0.0f;
    float moveVertical_ = 0.0f;
    float pendingYaw_ = 0.0f;
    float pendingPitch_ = 0.0f;
    bool resetRequested_ = false;

    mutable std::mutex statsMutex_;
    std::string posText_ = "XYZ: 0.5, 4.2, 8.5";

    std::chrono::steady_clock::time_point lastFrameTime_;
    bool hasLastFrame_ = false;
    bool paused_ = false;

    float fpsAccumSec_ = 0.0f;
    int fpsFrames_ = 0;
    std::atomic<float> currentFps_{0.0f};
};

} // namespace km
