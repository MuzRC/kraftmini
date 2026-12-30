# Keep JNI bridge methods intact for C++ native calls
-keep class com.muz.kraftmini.NativeBridge {
    native <methods>;
}
