#pragma once

#include "physics/PlayerController.h"
#include "physics/Raycast.h"
#include "render/Camera.h"
#include "render/GlRenderer.h"
#include "world/BlockRegistry.h"
#include "world/World.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace km {

struct WorldLoadRequest {
    uint32_t seed = 20260401u;
    bool flatWorld = false;
    bool creativeMode = true;
    std::string chunksDir;
    bool hasSavedPose = false;
    float playerX = 2.5f;
    float playerY = 33.0f;
    float playerZ = 9.5f;
    float playerYaw = 0.0f;
    float playerPitch = -0.10f;
    bool isFlying = false;
    int timeMode = 0;
    float timeOfDay = 0.18f;
};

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

    void setMenuOrbitMode(bool orbitActive);
    void setCreativeMode(bool creative);
    bool isCreativeMode() const { return creativeMode_.load(); }
    void requestLoadWorld(const WorldLoadRequest& req);
    void setTimeMode(int mode);
    int cycleTimeMode();

    // Simpan semua chunk terubah ke disk secara segerak & selamat thread
    int saveWorldNow();
    // Pulangkan [x, y, z, yaw, pitch, isFlying(0/1), timeOfDay]
    std::array<float, 7> getPlayerState() const;

    bool toggleFlyMode();
    bool isFlying() const { return desiredFlying_.load(); }
    void setSelectedBlock(int blockId);
    void requestBreakBlock();
    void requestPlaceBlock();

    std::vector<int> drainBlockEvents();

    std::string gpuInfo() const;
    std::string playerPosString() const;
    std::string worldStatsString() const;
    float fps() const { return currentFps_.load(); }
    int renderDistance() const { return activeRenderDistance_.load(); }

private:
    void applyRenderDistanceLocked(int rd);
    void applyLoadWorldOnGlThread(const WorldLoadRequest& req);
    void resetPlayerToSpawn();
    bool handleBlockBreak(const RaycastHit& hit);
    bool handleBlockPlace(const RaycastHit& hit, uint8_t blockId);
    void pushBlockEvent(int code);
    void snapshotPlayerStateLocked();

    std::unique_ptr<GlRenderer> renderer_;
    std::unique_ptr<World> world_;
    Camera camera_;
    PlayerController player_;

    mutable std::mutex worldOpMutex_;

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

    bool loadWorldPending_ = false;
    WorldLoadRequest pendingLoadReq_{};

    std::atomic<bool> menuOrbit_{true};
    std::atomic<bool> creativeMode_{true};
    std::atomic<bool> desiredFlying_{false};
    std::atomic<int> selectedBlockId_{static_cast<int>(BLK_PLANKS)};

    mutable std::mutex eventMutex_;
    std::vector<int> pendingBlockEvents_;

    mutable std::mutex statsMutex_;
    std::string posText_ = "XYZ: 2.5, 33.0, 9.5";
    std::string worldStatsText_ = "Chunk: --";
    std::array<float, 7> cachedPlayerState_{2.5f, 33.0f, 9.5f, 0.0f, -0.10f, 0.0f, 0.18f};

    std::chrono::steady_clock::time_point lastFrameTime_;
    bool hasLastFrame_ = false;
    bool paused_ = false;

    float fpsAccumSec_ = 0.0f;
    int fpsFrames_ = 0;
    std::atomic<float> currentFps_{0.0f};
    std::atomic<int> activeRenderDistance_{4};
    std::atomic<int> timeMode_{0};
    float timeOfDay_ = 0.18f;
    float elapsedSec_ = 0.0f;
    float orbitAngle_ = 0.35f;
};

} // namespace km
