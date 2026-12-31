package com.muz.kraftmini

object NativeBridge {
    init {
        System.loadLibrary("kraftmini")
    }

    external fun nativeInit()
    external fun nativeOnSurfaceCreated()
    external fun nativeOnSurfaceChanged(width: Int, height: Int)
    external fun nativeOnDrawFrame()
    external fun nativeOnPause()
    external fun nativeOnResume()
    external fun nativeOnDestroy()

    external fun nativeUploadTextureAtlas(rgba: ByteArray, width: Int, height: Int)
    external fun nativeSetMoveInput(forward: Float, strafe: Float, vertical: Float)
    external fun nativeAddLookDelta(deltaYaw: Float, deltaPitch: Float)
    external fun nativeResetCamera()
    external fun nativeSetRenderDistance(radiusChunks: Int)

    external fun nativeSetMenuOrbitMode(orbitActive: Boolean)
    external fun nativeSetCreativeMode(creative: Boolean)
    external fun nativeLoadWorld(
        seed: Int,
        flatWorld: Boolean,
        creativeMode: Boolean,
        chunksDir: String,
        hasSavedPose: Boolean,
        px: Float,
        py: Float,
        pz: Float,
        yaw: Float,
        pitch: Float,
        isFlying: Boolean,
        timeMode: Int,
        timeOfDay: Float
    )
    external fun nativeSaveWorldNow(): Int
    external fun nativeGetPlayerState(): FloatArray
    external fun nativeSetTimeMode(mode: Int)

    external fun nativeToggleFlyMode(): Boolean
    external fun nativeIsFlying(): Boolean
    external fun nativeSetSelectedBlock(blockId: Int)
    external fun nativeSetArmorTier(tier: Int)
    external fun nativeBreakTargetBlock()
    external fun nativePlaceTargetBlock()
    external fun nativeCycleTimeMode(): Int
    external fun nativeCycleCameraMode(): Int
    external fun nativeSetCameraMode(mode: Int)
    external fun nativeSetPeacefulMode(peaceful: Boolean)
    external fun nativeSetTargetFps(targetFps: Int)
    external fun nativeTrimMemory()
    external fun nativeDrainBlockEvents(): IntArray?
    external fun nativeDrainInteractionEvents(): IntArray?
    external fun nativeDrainSoundEvents(): IntArray?
    external fun nativeGetVitals(): IntArray

    external fun nativeGetGpuInfo(): String
    external fun nativeGetFps(): Float
    external fun nativeGetPlayerPos(): String
    external fun nativeGetWorldStats(): String
}
