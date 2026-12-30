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
#include <vector>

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

    // Kawalan menu & mod permainan Fasa 7
    void setMenuOrbitMode(bool orbitActive);
    void setCreativeMode(bool creative);
    bool isCreativeMode() const { return creativeMode_.load(); }
    void requestNewWorld(uint32_t seed, bool flatWorld, bool creativeMode);
    void setTimeMode(int mode);
    int cycleTimeMode();

    bool toggleFlyMode();
    bool isFlying() const { return desiredFlying_.load(); }
    void setSelectedBlock(int blockId);
    void requestBreakBlock();
    void requestPlaceBlock();

    // Kod acara blok untuk sinkronisasi Beg Survival di Kotlin:
    //   +dropBlockId = blok berjaya dipecahkan (hasil tuaian)
    //   -placedBlockId = blok berjaya diletakkan (guna 1 item)
    std::vector<int> drainBlockEvents();

    std::string gpuInfo() const;
    std::string playerPosString() const;
    std::string worldStatsString() const;
    float fps() const { return currentFps_.load(); }
    int renderDistance() const { return activeRenderDistance_.load(); }

private:
    void applyRenderDistanceLocked(int rd);
    void applyNewWorldOnGlThread(uint32_t seed, bool flatWorld, bool creativeMode);
    void resetPlayerToSpawn();
    bool handleBlockBreak(const RaycastHit& hit);
    bool handleBlockPlace(const RaycastHit& hit, uint8_t blockId);
    void pushBlockEvent(int code);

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

    bool newWorldPending_ = false;
    uint32_t pendingWorldSeed_ = 20260401u;
    bool pendingWorldFlat_ = false;
    bool pendingWorldCreative_ = true;

    std::atomic<bool> menuOrbit_{true}; // Mula pada skrin Menu Utama dengan kamera orbit 3D
    std::atomic<bool> creativeMode_{true};
    std::atomic<bool> desiredFlying_{false};
    std::atomic<int> selectedBlockId_{static_cast<int>(BLK_PLANKS)};

    mutable std::mutex eventMutex_;
    std::vector<int> pendingBlockEvents_;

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
    float timeOfDay_ = 0.18f;
    float elapsedSec_ = 0.0f;
    float orbitAngle_ = 0.35f;
};

} // namespace km
