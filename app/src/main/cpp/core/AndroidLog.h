#pragma once

#include <android/log.h>

#define KM_LOG_TAG "KraftMiniNative"
#define KM_LOGI(...) __android_log_print(ANDROID_LOG_INFO, KM_LOG_TAG, __VA_ARGS__)
#define KM_LOGW(...) __android_log_print(ANDROID_LOG_WARN, KM_LOG_TAG, __VA_ARGS__)
#define KM_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, KM_LOG_TAG, __VA_ARGS__)
