package com.muz.kraftmini

import android.content.Context
import android.opengl.GLSurfaceView
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.util.AttributeSet
import android.view.MotionEvent
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10
import kotlin.math.hypot

class VoxelSurfaceView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : GLSurfaceView(context, attrs) {

    interface StatsListener {
        fun onStatsUpdated(fps: Float, posText: String, worldStats: String, gpuInfo: String)
    }

    interface BlockEventListener {
        fun onBlockEvents(events: IntArray)
    }

    interface InteractionEventListener {
        fun onInteractionEvents(events: IntArray)
    }

    interface GameFeedbackListener {
        fun onSoundEvents(soundIds: IntArray)
        fun onVitalsUpdated(hp: Int, hunger: Int, mobCount: Int, damageFlash: Boolean)
    }

    private val renderer: VoxelRenderer
    var statsListener: StatsListener? = null
    var blockEventListener: BlockEventListener? = null
    var interactionEventListener: InteractionEventListener? = null
    var feedbackListener: GameFeedbackListener? = null
    @Volatile var inputEnabled: Boolean = false
    @Volatile var statsEnabled: Boolean = true
    @Volatile var touchWorldEditEnabled: Boolean = false
    var lookSensitivity: Float = 0.0042f

    private val uiHandler = Handler(Looper.getMainLooper())
    private var lookPointerId: Int = MotionEvent.INVALID_POINTER_ID
    private var downX: Float = 0f
    private var downY: Float = 0f
    private var lastLookX: Float = 0f
    private var lastLookY: Float = 0f
    private var downTimeMs: Long = 0L
    private var hasDragged: Boolean = false
    private var longPressTriggered: Boolean = false

    private val touchSlopPx: Float = 18f * resources.displayMetrics.density

    private val repeatBreakRunnable = object : Runnable {
        override fun run() {
            if (inputEnabled && touchWorldEditEnabled && lookPointerId != MotionEvent.INVALID_POINTER_ID && !hasDragged) {
                longPressTriggered = true
                NativeBridge.nativeBreakTargetBlock()
                uiHandler.postDelayed(this, 260L)
            }
        }
    }

    init {
        setEGLContextClientVersion(2)
        setEGLConfigChooser(8, 8, 8, 8, 16, 0)
        preserveEGLContextOnPause = true

        renderer = VoxelRenderer(
            appContext = context.applicationContext,
            shouldPollStats = { statsEnabled },
            shouldPollVitals = { inputEnabled },
            onStats = { fps, posText, worldStats, gpuInfo ->
                post { statsListener?.onStatsUpdated(fps, posText, worldStats, gpuInfo) }
            },
            onBlockEvents = { evs ->
                post { blockEventListener?.onBlockEvents(evs) }
            },
            onInteractionEvents = { evs ->
                post { interactionEventListener?.onInteractionEvents(evs) }
            },
            onSoundEvents = { sfx ->
                post { feedbackListener?.onSoundEvents(sfx) }
            },
            onVitals = { hp, hunger, mobs, flash ->
                post { feedbackListener?.onVitalsUpdated(hp, hunger, mobs, flash) }
            }
        )
        setRenderer(renderer)
        renderMode = RENDERMODE_CONTINUOUSLY
    }

    fun cancelActiveTouch() {
        uiHandler.removeCallbacks(repeatBreakRunnable)
        lookPointerId = MotionEvent.INVALID_POINTER_ID
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        if (!inputEnabled) {
            return false
        }
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                if (lookPointerId == MotionEvent.INVALID_POINTER_ID) {
                    val idx = event.actionIndex
                    lookPointerId = event.getPointerId(idx)
                    downX = event.getX(idx)
                    downY = event.getY(idx)
                    lastLookX = downX
                    lastLookY = downY
                    downTimeMs = SystemClock.uptimeMillis()
                    hasDragged = false
                    longPressTriggered = false

                    uiHandler.removeCallbacks(repeatBreakRunnable)
                    if (touchWorldEditEnabled) {
                        uiHandler.postDelayed(repeatBreakRunnable, 340L)
                    }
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

                        if (!hasDragged && hypot((x - downX).toDouble(), (y - downY).toDouble()) > touchSlopPx) {
                            hasDragged = true
                            uiHandler.removeCallbacks(repeatBreakRunnable)
                        }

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
                    uiHandler.removeCallbacks(repeatBreakRunnable)
                    val elapsed = SystemClock.uptimeMillis() - downTimeMs
                    if (touchWorldEditEnabled && !hasDragged && !longPressTriggered && elapsed < 260L) {
                        NativeBridge.nativePlaceTargetBlock()
                    }
                    lookPointerId = MotionEvent.INVALID_POINTER_ID
                }
            }
            MotionEvent.ACTION_CANCEL -> {
                uiHandler.removeCallbacks(repeatBreakRunnable)
                lookPointerId = MotionEvent.INVALID_POINTER_ID
            }
        }
        return true
    }

    override fun onPause() {
        cancelActiveTouch()
        queueEvent { NativeBridge.nativeOnPause() }
        super.onPause()
    }

    override fun onResume() {
        super.onResume()
        queueEvent { NativeBridge.nativeOnResume() }
    }

    private class VoxelRenderer(
        private val appContext: Context,
        private val shouldPollStats: () -> Boolean,
        private val shouldPollVitals: () -> Boolean,
        private val onStats: (Float, String, String, String) -> Unit,
        private val onBlockEvents: (IntArray) -> Unit,
        private val onInteractionEvents: (IntArray) -> Unit,
        private val onSoundEvents: (IntArray) -> Unit,
        private val onVitals: (Int, Int, Int, Boolean) -> Unit
    ) : Renderer {
        private var lastStatsTimeMs: Long = 0L
        private var lastVitalsTimeMs: Long = 0L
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

            val evs = NativeBridge.nativeDrainBlockEvents()
            if (evs != null && evs.isNotEmpty()) {
                onBlockEvents(evs)
            }

            val ievs = NativeBridge.nativeDrainInteractionEvents()
            if (ievs != null && ievs.isNotEmpty()) {
                onInteractionEvents(ievs)
            }

            val sfx = NativeBridge.nativeDrainSoundEvents()
            if (sfx != null && sfx.isNotEmpty()) {
                onSoundEvents(sfx)
            }

            val now = SystemClock.uptimeMillis()
            if (shouldPollVitals() && now - lastVitalsTimeMs >= 140L) {
                lastVitalsTimeMs = now
                val vit = NativeBridge.nativeGetVitals()
                if (vit.size >= 4) {
                    onVitals(vit[0], vit[1], vit[2], vit[3] != 0)
                }
            }

            if (shouldPollStats() && now - lastStatsTimeMs >= 400L) {
                lastStatsTimeMs = now
                val fps = NativeBridge.nativeGetFps()
                val pos = NativeBridge.nativeGetPlayerPos()
                val worldStats = NativeBridge.nativeGetWorldStats()
                onStats(fps, pos, worldStats, cachedGpuInfo)
            }
        }
    }
}
