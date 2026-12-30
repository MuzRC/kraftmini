package com.muz.kraftmini

import android.content.Context
import android.opengl.GLSurfaceView
import android.os.SystemClock
import android.util.AttributeSet
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10

class VoxelSurfaceView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : GLSurfaceView(context, attrs) {

    interface StatsListener {
        fun onStatsUpdated(fps: Float, gpuInfo: String)
    }

    private val renderer: VoxelRenderer
    var statsListener: StatsListener? = null

    init {
        // Sasaran wajib OpenGL ES 2.0 untuk keserasian tablet Android 8 (Mali-400/450 dsb.)
        setEGLContextClientVersion(2)
        // Depth 16-bit lebih selamat dan laju pada GPU lama
        setEGLConfigChooser(8, 8, 8, 8, 16, 0)
        preserveEGLContextOnPause = true

        renderer = VoxelRenderer { fps, gpuInfo ->
            post { statsListener?.onStatsUpdated(fps, gpuInfo) }
        }
        setRenderer(renderer)
        renderMode = RENDERMODE_CONTINUOUSLY
    }

    override fun onPause() {
        queueEvent { NativeBridge.nativeOnPause() }
        super.onPause()
    }

    override fun onResume() {
        super.onResume()
        queueEvent { NativeBridge.nativeOnResume() }
    }

    private class VoxelRenderer(
        private val onStats: (Float, String) -> Unit
    ) : Renderer {
        private var lastStatsTimeMs: Long = 0L
        private var cachedGpuInfo: String = "Mengesan GPU..."

        override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
            NativeBridge.nativeOnSurfaceCreated()
            cachedGpuInfo = NativeBridge.nativeGetGpuInfo()
            onStats(0f, cachedGpuInfo)
        }

        override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
            NativeBridge.nativeOnSurfaceChanged(width, height)
        }

        override fun onDrawFrame(gl: GL10?) {
            NativeBridge.nativeOnDrawFrame()
            val now = SystemClock.uptimeMillis()
            if (now - lastStatsTimeMs >= 500L) {
                lastStatsTimeMs = now
                val fps = NativeBridge.nativeGetFps()
                onStats(fps, cachedGpuInfo)
            }
        }
    }
}
