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

    external fun nativeToggleFlyMode(): Boolean
    external fun nativeIsFlying(): Boolean
    external fun nativeSetSelectedBlock(blockId: Int)
    external fun nativeBreakTargetBlock()
    external fun nativePlaceTargetBlock()
    external fun nativeCycleTimeMode(): Int

    external fun nativeGetGpuInfo(): String
    external fun nativeGetFps(): Float
    external fun nativeGetPlayerPos(): String
    external fun nativeGetWorldStats(): String
}
