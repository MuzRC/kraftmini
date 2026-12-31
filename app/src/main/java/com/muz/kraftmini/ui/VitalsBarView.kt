package com.muz.kraftmini.ui

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Rect
import android.graphics.RectF
import android.util.AttributeSet
import android.view.View

/**
 * Paparan bar Nyawa (10 Hati piksel) & Lapar (10 Ikon Makanan piksel) untuk mod Survival.
 * Gaya Gelap Moden (HUD Bersih): kapsul gelap separa lutsinar di belakang ikon supaya jelas
 * di atas mana-mana rupa bumi 3D, sambil mengekalkan 0-alokasi dalam onDraw().
 */
class VitalsBarView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : View(context, attrs) {

    private var hp: Int = 20
    private var hunger: Int = 20

    private val bmpPaint = Paint().apply {
        isFilterBitmap = false
        isAntiAlias = false
    }
    private val pillBgPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.FILL
        color = Color.argb(122, 10, 15, 23)
    }
    private val pillStrokePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        color = Color.argb(56, 226, 232, 240)
    }

    private val dstRect = Rect()
    private val pillRect = RectF()

    private val heartFull: Bitmap = createHeartBitmap(2)
    private val heartHalf: Bitmap = createHeartBitmap(1)
    private val heartEmpty: Bitmap = createHeartBitmap(0)

    private val foodFull: Bitmap = createFoodBitmap(2)
    private val foodHalf: Bitmap = createFoodBitmap(1)
    private val foodEmpty: Bitmap = createFoodBitmap(0)

    fun setVitals(newHp: Int, newHunger: Int) {
        val cHp = newHp.coerceIn(0, 20)
        val cHu = newHunger.coerceIn(0, 20)
        if (cHp != hp || cHu != hunger) {
            hp = cHp
            hunger = cHu
            invalidate()
        }
    }

    override fun onMeasure(widthMeasureSpec: Int, heightMeasureSpec: Int) {
        val d = resources.displayMetrics.density
        val desiredW = (264f * d).toInt()
        val desiredH = (18f * d).toInt()
        setMeasuredDimension(
            resolveSize(desiredW, widthMeasureSpec),
            resolveSize(desiredH, heightMeasureSpec)
        )
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        val d = resources.displayMetrics.density
        val iconPx = (11f * d).toInt().coerceAtLeast(10)
        val gapPx = (1f * d).toInt().coerceAtLeast(1)
        val padX = 4.5f * d
        val padY = 2.5f * d
        val radius = height * 0.5f
        val topY = (height - iconPx) / 2
        val groupW = 10 * iconPx + 9 * gapPx
        val strokeW = (0.8f * d).coerceAtLeast(1f)
        pillStrokePaint.strokeWidth = strokeW

        // Kapsul kiri (Nyawa)
        val leftStartX = padX.toInt()
        pillRect.set(
            strokeW * 0.5f,
            (topY - padY).coerceAtLeast(strokeW * 0.5f),
            leftStartX + groupW + padX,
            (topY + iconPx + padY).coerceAtMost(height - strokeW * 0.5f)
        )
        canvas.drawRoundRect(pillRect, radius, radius, pillBgPaint)
        canvas.drawRoundRect(pillRect, radius, radius, pillStrokePaint)

        for (i in 0 until 10) {
            val threshold = (i + 1) * 2
            val bmp = when {
                hp >= threshold -> heartFull
                hp == threshold - 1 -> heartHalf
                else -> heartEmpty
            }
            val x = leftStartX + i * (iconPx + gapPx)
            dstRect.set(x, topY, x + iconPx, topY + iconPx)
            canvas.drawBitmap(bmp, null, dstRect, bmpPaint)
        }

        // Kapsul kanan (Lapar — dari kanan ke kiri gaya Minecraft)
        val rightEndX = width - padX.toInt()
        val rightGroupLeft = rightEndX - groupW
        pillRect.set(
            rightGroupLeft - padX,
            (topY - padY).coerceAtLeast(strokeW * 0.5f),
            width - strokeW * 0.5f,
            (topY + iconPx + padY).coerceAtMost(height - strokeW * 0.5f)
        )
        canvas.drawRoundRect(pillRect, radius, radius, pillBgPaint)
        canvas.drawRoundRect(pillRect, radius, radius, pillStrokePaint)

        for (i in 0 until 10) {
            val threshold = (i + 1) * 2
            val bmp = when {
                hunger >= threshold -> foodFull
                hunger == threshold - 1 -> foodHalf
                else -> foodEmpty
            }
            val x = rightEndX - (i + 1) * iconPx - i * gapPx
            dstRect.set(x, topY, x + iconPx, topY + iconPx)
            canvas.drawBitmap(bmp, null, dstRect, bmpPaint)
        }
    }

    private fun createHeartBitmap(fillMode: Int): Bitmap {
        val shape = arrayOf(
            ".XX...XX.",
            "XXXX.XXXX",
            "XXXXXXXXX",
            "XXXXXXXXX",
            "XXXXXXXXX",
            ".XXXXXXX.",
            "..XXXXX..",
            "...XXX...",
            "....X...."
        )
        val bmp = Bitmap.createBitmap(9, 9, Bitmap.Config.ARGB_8888)
        val border = Color.rgb(24, 10, 16)
        val redHi = Color.rgb(253, 164, 175)
        val redFill = Color.rgb(244, 63, 94)
        val redShade = Color.rgb(190, 18, 60)
        val emptyFill = Color.argb(155, 51, 65, 85)

        for (y in 0 until 9) {
            for (x in 0 until 9) {
                if (shape[y][x] != 'X') continue
                val isEdge = (x == 0 || y == 0 || x == 8 || y == 8 ||
                    shape[y - 1][x] != 'X' || shape[y + 1][x] != 'X' ||
                    shape[y][x - 1] != 'X' || shape[y][x + 1] != 'X')
                if (isEdge) {
                    bmp.setPixel(x, y, border)
                } else {
                    val filled = (fillMode == 2) || (fillMode == 1 && x <= 4)
                    val col = when {
                        !filled -> emptyFill
                        (x == 2 && y == 2) -> redHi
                        (y >= 5 || x >= 6) -> redShade
                        else -> redFill
                    }
                    bmp.setPixel(x, y, col)
                }
            }
        }
        return bmp
    }

    private fun createFoodBitmap(fillMode: Int): Bitmap {
        val shape = arrayOf(
            "...XXXX..",
            "..XXXXXX.",
            ".XXXXXXX.",
            ".XXXXXX..",
            "..XXXX...",
            "...XX....",
            "..XX.....",
            ".XX......",
            "........."
        )
        val bmp = Bitmap.createBitmap(9, 9, Bitmap.Config.ARGB_8888)
        val border = Color.rgb(34, 20, 10)
        val meatHi = Color.rgb(253, 211, 102)
        val meatFill = Color.rgb(217, 119, 6)
        val meatShade = Color.rgb(161, 78, 12)
        val bone = Color.rgb(241, 245, 249)
        val emptyFill = Color.argb(155, 51, 65, 85)

        for (y in 0 until 9) {
            for (x in 0 until 9) {
                if (shape[y][x] != 'X') continue
                val isBone = (y >= 5)
                val isEdge = (x == 0 || y == 0 || x == 8 || y == 8 ||
                    shape[y - 1][x] != 'X' || shape[y + 1][x] != 'X' ||
                    shape[y][x - 1] != 'X' || shape[y][x + 1] != 'X')
                if (isEdge) {
                    bmp.setPixel(x, y, border)
                } else {
                    val filled = (fillMode == 2) || (fillMode == 1 && x >= 4)
                    val col = when {
                        !filled -> emptyFill
                        isBone -> bone
                        (x == 4 && y == 2) -> meatHi
                        (y == 4 && !isBone) -> meatShade
                        else -> meatFill
                    }
                    bmp.setPixel(x, y, col)
                }
            }
        }
        return bmp
    }
}
