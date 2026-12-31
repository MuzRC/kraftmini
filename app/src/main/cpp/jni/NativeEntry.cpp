#include <jni.h>
#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "core/Engine.h"

namespace {
std::mutex gLifecycleMutex;
std::shared_ptr<km::Engine> gEngine;

std::shared_ptr<km::Engine> getEngine() {
    std::lock_guard<std::mutex> lock(gLifecycleMutex);
    return gEngine;
}

std::shared_ptr<km::Engine> ensureEngine() {
    std::lock_guard<std::mutex> lock(gLifecycleMutex);
    if (!gEngine) {
        gEngine = std::make_shared<km::Engine>();
    }
    return gEngine;
}
} // namespace

extern "C" {

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeInit(JNIEnv*, jobject) {
    ensureEngine();
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeOnSurfaceCreated(JNIEnv*, jobject) {
    ensureEngine()->onSurfaceCreated();
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeOnSurfaceChanged(JNIEnv*, jobject, jint width, jint height) {
    if (auto eng = getEngine()) {
        eng->onSurfaceChanged(width, height);
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeOnDrawFrame(JNIEnv*, jobject) {
    if (auto eng = getEngine()) {
        eng->onDrawFrame();
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeOnPause(JNIEnv*, jobject) {
    if (auto eng = getEngine()) {
        eng->onPause();
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeOnResume(JNIEnv*, jobject) {
    if (auto eng = getEngine()) {
        eng->onResume();
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeOnDestroy(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(gLifecycleMutex);
    gEngine.reset();
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeUploadTextureAtlas(
    JNIEnv* env, jobject, jbyteArray rgbaArray, jint width, jint height
) {
    auto eng = getEngine();
    if (!eng || !rgbaArray || width <= 0 || height <= 0) return;

    jbyte* bytes = env->GetByteArrayElements(rgbaArray, nullptr);
    if (bytes) {
        eng->uploadTextureAtlas(reinterpret_cast<const uint8_t*>(bytes), width, height);
        env->ReleaseByteArrayElements(rgbaArray, bytes, JNI_ABORT);
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeSetMoveInput(
    JNIEnv*, jobject, jfloat forward, jfloat strafe, jfloat vertical
) {
    if (auto eng = getEngine()) {
        eng->setMoveInput(forward, strafe, vertical);
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeAddLookDelta(
    JNIEnv*, jobject, jfloat deltaYaw, jfloat deltaPitch
) {
    if (auto eng = getEngine()) {
        eng->addLookDelta(deltaYaw, deltaPitch);
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeResetCamera(JNIEnv*, jobject) {
    if (auto eng = getEngine()) {
        eng->resetCamera();
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeSetRenderDistance(JNIEnv*, jobject, jint radiusChunks) {
    if (auto eng = getEngine()) {
        eng->setRenderDistance(radiusChunks);
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeSetMenuOrbitMode(JNIEnv*, jobject, jboolean orbitActive) {
    if (auto eng = getEngine()) {
        eng->setMenuOrbitMode(orbitActive == JNI_TRUE);
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeSetCreativeMode(JNIEnv*, jobject, jboolean creative) {
    if (auto eng = getEngine()) {
        eng->setCreativeMode(creative == JNI_TRUE);
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeLoadWorld(
    JNIEnv* env, jobject,
    jint seed,
    jboolean flatWorld,
    jboolean creativeMode,
    jstring chunksDirJ,
    jboolean hasSavedPose,
    jfloat px, jfloat py, jfloat pz,
    jfloat yaw, jfloat pitch,
    jboolean isFlying,
    jint timeMode,
    jfloat timeOfDay
) {
    auto eng = getEngine();
    if (!eng) return;

    km::WorldLoadRequest req{};
    req.seed = static_cast<uint32_t>(seed);
    req.flatWorld = (flatWorld == JNI_TRUE);
    req.creativeMode = (creativeMode == JNI_TRUE);
    req.hasSavedPose = (hasSavedPose == JNI_TRUE);
    req.playerX = px;
    req.playerY = py;
    req.playerZ = pz;
    req.playerYaw = yaw;
    req.playerPitch = pitch;
    req.isFlying = (isFlying == JNI_TRUE);
    req.timeMode = timeMode;
    req.timeOfDay = timeOfDay;

    if (chunksDirJ != nullptr) {
        const char* chars = env->GetStringUTFChars(chunksDirJ, nullptr);
        if (chars) {
            req.chunksDir = chars;
            env->ReleaseStringUTFChars(chunksDirJ, chars);
        }
    }

    eng->requestLoadWorld(req);
}

JNIEXPORT jint JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeSaveWorldNow(JNIEnv*, jobject) {
    auto eng = getEngine();
    return eng ? static_cast<jint>(eng->saveWorldNow()) : 0;
}

JNIEXPORT jfloatArray JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeGetPlayerState(JNIEnv* env, jobject) {
    auto eng = getEngine();
    std::array<float, 7> st{2.5f, 33.0f, 9.5f, 0.0f, -0.10f, 0.0f, 0.18f};
    if (eng) {
        st = eng->getPlayerState();
    }
    jfloatArray arr = env->NewFloatArray(7);
    if (!arr) return nullptr;
    env->SetFloatArrayRegion(arr, 0, 7, st.data());
    return arr;
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeSetTimeMode(JNIEnv*, jobject, jint mode) {
    if (auto eng = getEngine()) {
        eng->setTimeMode(mode);
    }
}

JNIEXPORT jboolean JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeToggleFlyMode(JNIEnv*, jobject) {
    auto eng = getEngine();
    return eng && eng->toggleFlyMode() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeIsFlying(JNIEnv*, jobject) {
    auto eng = getEngine();
    return eng && eng->isFlying() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeSetSelectedBlock(JNIEnv*, jobject, jint blockId) {
    if (auto eng = getEngine()) {
        eng->setSelectedBlock(blockId);
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeSetArmorTier(JNIEnv*, jobject, jint tier) {
    if (auto eng = getEngine()) {
        eng->setArmorTier(tier);
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeBreakTargetBlock(JNIEnv*, jobject) {
    if (auto eng = getEngine()) {
        eng->requestBreakBlock();
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativePlaceTargetBlock(JNIEnv*, jobject) {
    if (auto eng = getEngine()) {
        eng->requestPlaceBlock();
    }
}

JNIEXPORT jint JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeCycleTimeMode(JNIEnv*, jobject) {
    auto eng = getEngine();
    return eng ? static_cast<jint>(eng->cycleTimeMode()) : 0;
}

JNIEXPORT jint JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeCycleCameraMode(JNIEnv*, jobject) {
    auto eng = getEngine();
    return eng ? static_cast<jint>(eng->cycleCameraMode()) : 0;
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeSetCameraMode(JNIEnv*, jobject, jint mode) {
    if (auto eng = getEngine()) {
        eng->setCameraMode(mode);
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeSetPeacefulMode(JNIEnv*, jobject, jboolean peaceful) {
    if (auto eng = getEngine()) {
        eng->setPeacefulMode(peaceful == JNI_TRUE);
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeSetTargetFps(JNIEnv*, jobject, jint targetFps) {
    if (auto eng = getEngine()) {
        eng->setTargetFps(targetFps);
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeTrimMemory(JNIEnv*, jobject) {
    if (auto eng = getEngine()) {
        eng->requestTrimMemory();
    }
}

JNIEXPORT jintArray JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeDrainSoundEvents(JNIEnv* env, jobject) {
    auto eng = getEngine();
    if (!eng) return nullptr;
    const std::vector<int> evs = eng->drainSoundEvents();
    if (evs.empty()) return nullptr;

    jintArray arr = env->NewIntArray(static_cast<jsize>(evs.size()));
    if (!arr) return nullptr;
    env->SetIntArrayRegion(arr, 0, static_cast<jsize>(evs.size()), reinterpret_cast<const jint*>(evs.data()));
    return arr;
}

JNIEXPORT jintArray JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeGetVitals(JNIEnv* env, jobject) {
    std::array<int, 4> vit{20, 20, 0, 0};
    if (auto eng = getEngine()) {
        vit = eng->getVitals();
    }
    jintArray arr = env->NewIntArray(4);
    if (!arr) return nullptr;
    env->SetIntArrayRegion(arr, 0, 4, reinterpret_cast<const jint*>(vit.data()));
    return arr;
}

JNIEXPORT jintArray JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeDrainInteractionEvents(JNIEnv* env, jobject) {
    auto eng = getEngine();
    if (!eng) return nullptr;
    const std::vector<int> evs = eng->drainInteractionEvents();
    if (evs.empty()) return nullptr;

    jintArray arr = env->NewIntArray(static_cast<jsize>(evs.size()));
    if (!arr) return nullptr;
    env->SetIntArrayRegion(arr, 0, static_cast<jsize>(evs.size()), reinterpret_cast<const jint*>(evs.data()));
    return arr;
}

JNIEXPORT jintArray JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeDrainBlockEvents(JNIEnv* env, jobject) {
    auto eng = getEngine();
    if (!eng) return nullptr;
    const std::vector<int> evs = eng->drainBlockEvents();
    if (evs.empty()) return nullptr;

    jintArray arr = env->NewIntArray(static_cast<jsize>(evs.size()));
    if (!arr) return nullptr;
    env->SetIntArrayRegion(arr, 0, static_cast<jsize>(evs.size()), reinterpret_cast<const jint*>(evs.data()));
    return arr;
}

JNIEXPORT jstring JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeGetGpuInfo(JNIEnv* env, jobject) {
    std::string info = "Tidak diketahui";
    if (auto eng = getEngine()) {
        info = eng->gpuInfo();
    }
    return env->NewStringUTF(info.c_str());
}

JNIEXPORT jfloat JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeGetFps(JNIEnv*, jobject) {
    auto eng = getEngine();
    return eng ? eng->fps() : 0.0f;
}

JNIEXPORT jstring JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeGetPlayerPos(JNIEnv* env, jobject) {
    std::string pos = "XYZ: 0.0, 0.0, 0.0";
    if (auto eng = getEngine()) {
        pos = eng->playerPosString();
    }
    return env->NewStringUTF(pos.c_str());
}

JNIEXPORT jstring JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeGetWorldStats(JNIEnv* env, jobject) {
    std::string stats = "Chunk: --";
    if (auto eng = getEngine()) {
        stats = eng->worldStatsString();
    }
    return env->NewStringUTF(stats.c_str());
}

} // extern "C"
