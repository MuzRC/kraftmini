#pragma once

#include "physics/PlayerController.h"
#include "physics/Raycast.h"
#include "render/Camera.h"
#include "render/GlRenderer.h"
#include "world/BlockRegistry.h"
#include "world/World.h"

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
    void setRenderDistance(int radiusChunks);

    bool toggleFlyMode();
    bool isFlying() const { return desiredFlying_.load(); }
    void setSelectedBlock(int blockId);
    void requestBreakBlock();
    void requestPlaceBlock();
    int cycleTimeMode();

    std::string gpuInfo() const;
    std::string playerPosString() const;
    std::string worldStatsString() const;
    float fps() const { return currentFps_.load(); }
    int renderDistance() const { return activeRenderDistance_.load(); }

private:
    void applyRenderDistanceLocked(int rd);
    void resetPlayerToSpawn();
    bool handleBlockBreak(const RaycastHit& hit);
    bool handleBlockPlace(const RaycastHit& hit, uint8_t blockId);

    std::unique_ptr<GlRenderer> renderer_;
    std::unique_ptr<World> world_;
    Camera camera_;
    PlayerController player_;

    mutable std::mutex inputMutex_;
    float moveForward_ = 0.0f;
    float moveStrafe_ = 0.0f;
    float moveVertical_ = 0.0f;
    float pendingYaw_ = 0.0f;
    float pendingPitch_ = 0.0f;
    bool resetRequested_ = false;
    int pendingRenderDistance_ = 4;
    bool renderDistanceDirty_ = true;
    int pendingBreakCount_ = 0;
    int pendingPlaceCount_ = 0;

    std::atomic<bool> desiredFlying_{false};
    std::atomic<int> selectedBlockId_{static_cast<int>(BLK_PLANKS)};

    mutable std::mutex statsMutex_;
    std::string posText_ = "XYZ: 2.5, 33.0, 9.5";
    std::string worldStatsText_ = "Chunk: --";

    std::chrono::steady_clock::time_point lastFrameTime_;
    bool hasLastFrame_ = false;
    bool paused_ = false;

    float fpsAccumSec_ = 0.0f;
    int fpsFrames_ = 0;
    std::atomic<float> currentFps_{0.0f};
    std::atomic<int> activeRenderDistance_{4};
    std::atomic<int> timeMode_{0}; // 0=Auto, 1=Siang, 2=Senja, 3=Malam
    float timeOfDay_ = 0.18f;      // 0.0=fajar, 0.25=tengah hari, 0.5=senja, 0.75=malam
    float elapsedSec_ = 0.0f;
};

} // namespace km
