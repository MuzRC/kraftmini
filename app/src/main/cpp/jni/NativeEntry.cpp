#include <jni.h>
#include <memory>
#include <mutex>
#include <string>

#include "core/Engine.h"

namespace {
std::mutex gEngineMutex;
std::unique_ptr<km::Engine> gEngine;

km::Engine* ensureEngineLocked() {
    if (!gEngine) {
        gEngine = std::make_unique<km::Engine>();
    }
    return gEngine.get();
}
} // namespace

extern "C" {

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeInit(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(gEngineMutex);
    ensureEngineLocked();
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeOnSurfaceCreated(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(gEngineMutex);
    ensureEngineLocked()->onSurfaceCreated();
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeOnSurfaceChanged(JNIEnv*, jobject, jint width, jint height) {
    std::lock_guard<std::mutex> lock(gEngineMutex);
    if (gEngine) {
        gEngine->onSurfaceChanged(width, height);
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeOnDrawFrame(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(gEngineMutex);
    if (gEngine) {
        gEngine->onDrawFrame();
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeOnPause(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(gEngineMutex);
    if (gEngine) {
        gEngine->onPause();
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeOnResume(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(gEngineMutex);
    if (gEngine) {
        gEngine->onResume();
    }
}

JNIEXPORT void JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeOnDestroy(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(gEngineMutex);
    gEngine.reset();
}

JNIEXPORT jstring JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeGetGpuInfo(JNIEnv* env, jobject) {
    std::string info = "Tidak diketahui";
    {
        std::lock_guard<std::mutex> lock(gEngineMutex);
        if (gEngine) {
            info = gEngine->gpuInfo();
        }
    }
    return env->NewStringUTF(info.c_str());
}

JNIEXPORT jfloat JNICALL
Java_com_muz_kraftmini_NativeBridge_nativeGetFps(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(gEngineMutex);
    return gEngine ? gEngine->fps() : 0.0f;
}

} // extern "C"
