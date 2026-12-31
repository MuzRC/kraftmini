package com.muz.kraftmini.ui

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.util.AttributeSet
import android.view.MotionEvent
import android.view.View
import kotlin.math.hypot
import kotlin.math.min

/**
 * Virtual Joystick 360 darjah gaya Gelap Moden (HUD Bersih).
 * Menyokong multi-sentuh serentak (gerak sambil pusing kamera/pecah/letak),
 * zon mati halus, dan 0-alokasi memori dalam onDraw() untuk tablet Android 8.
 */
class VirtualJoystickView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : View(context, attrs) {

    var onMoveListener: ((forward: Float, strafe: Float) -> Unit)? = null

    private var activePointerId: Int = MotionEvent.INVALID_POINTER_ID
    private var knobOffsetX: Float = 0f
    private var knobOffsetY: Float = 0f
    private var isActive: Boolean = false

    private var lastEmittedForward: Float = 0f
    private var lastEmittedStrafe: Float = 0f

    private val baseFillPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.FILL
    }
    private val baseStrokePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
    }
    private val guideRingPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        color = Color.argb(36, 226, 232, 240)
    }
    private val tickPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.FILL
        color = Color.argb(120, 226, 232, 240)
    }
    private val knobFillPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.FILL
    }
    private val knobStrokePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
    }
    private val knobCorePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.FILL
    }

    fun reset() {
        val hadInput = isActive || lastEmittedForward != 0f || lastEmittedStrafe != 0f ||
            knobOffsetX != 0f || knobOffsetY != 0f
        activePointerId = MotionEvent.INVALID_POINTER_ID
        knobOffsetX = 0f
        knobOffsetY = 0f
        isActive = false
        if (lastEmittedForward != 0f || lastEmittedStrafe != 0f) {
            lastEmittedForward = 0f
            lastEmittedStrafe = 0f
            onMoveListener?.invoke(0f, 0f)
        }
        if (hadInput) {
            invalidate()
        }
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        val w = width.toFloat()
        val h = height.toFloat()
        val minDim = min(w, h)
        if (minDim <= 4f) return

        val d = resources.displayMetrics.density
        val cx = w * 0.5f
        val cy = h * 0.5f
        val pad = 3f * d
        val baseRadius = (minDim * 0.5f) - pad
        val knobRadius = baseRadius * 0.36f

        // Tapak kaca gelap lutsinar
        baseFillPaint.color = if (isActive) {
            Color.argb(112, 10, 15, 23)
        } else {
            Color.argb(74, 10, 15, 23)
        }
        baseStrokePaint.strokeWidth = (if (isActive) 1.6f else 1.1f) * d
        baseStrokePaint.color = if (isActive) {
            Color.argb(175, 52, 211, 153)
        } else {
            Color.argb(85, 226, 232, 240)
        }
        canvas.drawCircle(cx, cy, baseRadius, baseFillPaint)
        canvas.drawCircle(cx, cy, baseRadius, baseStrokePaint)

        // Gelang panduan tengah
        guideRingPaint.strokeWidth = 1f * d
        canvas.drawCircle(cx, cy, baseRadius * 0.56f, guideRingPaint)

        // 4 titik penunjuk arah (atas, bawah, kiri, kanan)
        val tickDist = baseRadius * 0.78f
        val tickR = 2.1f * d
        canvas.drawCircle(cx, cy - tickDist, tickR, tickPaint)
        canvas.drawCircle(cx, cy + tickDist, tickR, tickPaint)
        canvas.drawCircle(cx - tickDist, cy, tickR, tickPaint)
        canvas.drawCircle(cx + tickDist, cy, tickR, tickPaint)

        // Tombol ibu jari (knob)
        val kx = cx + knobOffsetX
        val ky = cy + knobOffsetY

        knobFillPaint.color = if (isActive) {
            Color.argb(215, 16, 185, 129)
        } else {
            Color.argb(148, 30, 41, 59)
        }
        knobStrokePaint.strokeWidth = (if (isActive) 1.8f else 1.2f) * d
        knobStrokePaint.color = if (isActive) {
            Color.argb(235, 255, 255, 255)
        } else {
            Color.argb(145, 226, 232, 240)
        }
        knobCorePaint.color = if (isActive) {
            Color.argb(165, 209, 250, 229)
        } else {
            Color.argb(90, 226, 232, 240)
        }

        canvas.drawCircle(kx, ky, knobRadius, knobFillPaint)
        canvas.drawCircle(kx, ky, knobRadius, knobStrokePaint)
        canvas.drawCircle(kx, ky, knobRadius * 0.28f, knobCorePaint)
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                if (activePointerId == MotionEvent.INVALID_POINTER_ID) {
                    val idx = event.actionIndex
                    activePointerId = event.getPointerId(idx)
                    isActive = true
                    parent?.requestDisallowInterceptTouchEvent(true)
                    updateFromPointer(event.getX(idx), event.getY(idx))
                }
                return true
            }
            MotionEvent.ACTION_MOVE -> {
                if (activePointerId != MotionEvent.INVALID_POINTER_ID) {
                    val idx = event.findPointerIndex(activePointerId)
                    if (idx != -1) {
                        updateFromPointer(event.getX(idx), event.getY(idx))
                    }
                }
                return true
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> {
                val idx = event.actionIndex
                if (event.getPointerId(idx) == activePointerId) {
                    reset()
                }
                return true
            }
            MotionEvent.ACTION_CANCEL -> {
                reset()
                return true
            }
        }
        return super.onTouchEvent(event)
    }

    private fun updateFromPointer(px: Float, py: Float) {
        val w = width.toFloat()
        val h = height.toFloat()
        val minDim = min(w, h)
        if (minDim <= 4f) return

        val d = resources.displayMetrics.density
        val cx = w * 0.5f
        val cy = h * 0.5f
        val baseRadius = (minDim * 0.5f) - (3f * d)
        val knobRadius = baseRadius * 0.36f
        val maxTravel = (baseRadius - knobRadius * 0.65f).coerceAtLeast(8f)

        val dx = px - cx
        val dy = py - cy
        val dist = hypot(dx.toDouble(), dy.toDouble()).toFloat()

        if (dist > maxTravel && dist > 1e-4f) {
            val scale = maxTravel / dist
            knobOffsetX = dx * scale
            knobOffsetY = dy * scale
        } else {
            knobOffsetX = dx
            knobOffsetY = dy
        }

        // Lengkung respons: zon mati 14% dan kelajuan penuh dicapai pada 82% jarak maksimum
        val effectiveRadius = (maxTravel * 0.82f).coerceAtLeast(6f)
        val rawNorm = (dist / effectiveRadius).coerceIn(0f, 1f)
        val outForward: Float
        val outStrafe: Float
        if (rawNorm <= 0.14f || dist <= 1e-4f) {
            outForward = 0f
            outStrafe = 0f
        } else {
            val mag = ((rawNorm - 0.14f) / 0.86f).coerceIn(0f, 1f)
            outStrafe = (dx / dist) * mag
            outForward = (-dy / dist) * mag
        }

        if (kotlin.math.abs(outForward - lastEmittedForward) > 0.008f ||
            kotlin.math.abs(outStrafe - lastEmittedStrafe) > 0.008f ||
            (outForward == 0f && outStrafe == 0f && (lastEmittedForward != 0f || lastEmittedStrafe != 0f))
        ) {
            lastEmittedForward = outForward
            lastEmittedStrafe = outStrafe
            onMoveListener?.invoke(outForward, outStrafe)
        }
        invalidate()
    }
}
