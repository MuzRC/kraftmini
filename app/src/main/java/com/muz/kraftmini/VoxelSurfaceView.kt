package com.muz.kraftmini

import android.content.Context
import android.opengl.GLSurfaceView
import android.os.SystemClock
import android.util.AttributeSet
import android.view.MotionEvent
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10

class VoxelSurfaceView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : GLSurfaceView(context, attrs) {

    interface StatsListener {
        fun onStatsUpdated(fps: Float, posText: String, worldStats: String, gpuInfo: String)
    }

    private val renderer: VoxelRenderer
    var statsListener: StatsListener? = null

    private var lookPointerId: Int = MotionEvent.INVALID_POINTER_ID
    private var lastLookX: Float = 0f
    private var lastLookY: Float = 0f
    private val lookSensitivity: Float = 0.0042f

    init {
        // Sasaran wajib OpenGL ES 2.0 untuk keserasian tablet Android 8 (Mali-400/450 dsb.)
        setEGLContextClientVersion(2)
        // Depth 16-bit lebih selamat dan laju pada GPU lama
        setEGLConfigChooser(8, 8, 8, 8, 16, 0)
        preserveEGLContextOnPause = true

        renderer = VoxelRenderer(context.applicationContext) { fps, posText, worldStats, gpuInfo ->
            post { statsListener?.onStatsUpdated(fps, posText, worldStats, gpuInfo) }
        }
        setRenderer(renderer)
        renderMode = RENDERMODE_CONTINUOUSLY
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                if (lookPointerId == MotionEvent.INVALID_POINTER_ID) {
                    val idx = event.actionIndex
                    lookPointerId = event.getPointerId(idx)
                    lastLookX = event.getX(idx)
                    lastLookY = event.getY(idx)
                }
            }
            MotionEvent.ACTION_MOVE -> {
                if (lookPointerId != MotionEvent.INVALID_POINTER_ID) {
                    val idx = event.findPointerIndex(lookPointerId)
                    if (idx != -1) {
                        val x = event.getX(idx)
                        val y = event.getY(idx)
                        val dx = x - lastLookX
                        val dy = y - lastLookY
                        lastLookX = x
                        lastLookY = y
                        if (dx != 0f || dy != 0f) {
                            NativeBridge.nativeAddLookDelta(
                                dx * lookSensitivity,
                                -dy * lookSensitivity
                            )
                        }
                    }
                }
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> {
                val idx = event.actionIndex
                if (event.getPointerId(idx) == lookPointerId) {
                    lookPointerId = MotionEvent.INVALID_POINTER_ID
                }
            }
            MotionEvent.ACTION_CANCEL -> {
                lookPointerId = MotionEvent.INVALID_POINTER_ID
            }
        }
        return true
    }

    override fun onPause() {
        lookPointerId = MotionEvent.INVALID_POINTER_ID
        queueEvent { NativeBridge.nativeOnPause() }
        super.onPause()
    }

    override fun onResume() {
        super.onResume()
        queueEvent { NativeBridge.nativeOnResume() }
    }

    private class VoxelRenderer(
        private val appContext: Context,
        private val onStats: (Float, String, String, String) -> Unit
    ) : Renderer {
        private var lastStatsTimeMs: Long = 0L
        private var cachedGpuInfo: String = "Mengesan GPU..."

        override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
            NativeBridge.nativeOnSurfaceCreated()
            val atlas = AssetTextureLoader.loadRgbaFromAssets(appContext, "textures/atlas.png")
            if (atlas != null) {
                NativeBridge.nativeUploadTextureAtlas(atlas.rgbaBytes, atlas.width, atlas.height)
            }
            cachedGpuInfo = NativeBridge.nativeGetGpuInfo()
            onStats(
                0f,
                NativeBridge.nativeGetPlayerPos(),
                NativeBridge.nativeGetWorldStats(),
                cachedGpuInfo
            )
        }

        override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
            NativeBridge.nativeOnSurfaceChanged(width, height)
        }

        override fun onDrawFrame(gl: GL10?) {
            NativeBridge.nativeOnDrawFrame()
            val now = SystemClock.uptimeMillis()
            if (now - lastStatsTimeMs >= 350L) {
                lastStatsTimeMs = now
                val fps = NativeBridge.nativeGetFps()
                val pos = NativeBridge.nativeGetPlayerPos()
                val worldStats = NativeBridge.nativeGetWorldStats()
                onStats(fps, pos, worldStats, cachedGpuInfo)
            }
        }
    }
}
