package com.muz.kraftmini.ui

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Rect
import android.util.AttributeSet
import android.view.View

/**
 * Paparan bar Nyawa (10 Hati piksel) & Lapar (10 Ikon Makanan piksel) untuk mod Survival.
 * Dilukis terus dengan Bitmap piksel 9x9 tanpa bergantung pada fon emoji Android 8.
 */
class VitalsBarView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : View(context, attrs) {

    private var hp: Int = 20
    private var hunger: Int = 20

    private val paint = Paint().apply {
        isFilterBitmap = false
        isAntiAlias = false
    }
    private val dstRect = Rect()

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
        val desiredW = (260f * d).toInt()
        val desiredH = (16f * d).toInt()
        setMeasuredDimension(
            resolveSize(desiredW, widthMeasureSpec),
            resolveSize(desiredH, heightMeasureSpec)
        )
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        val d = resources.displayMetrics.density
        val iconPx = (11.5f * d).toInt().coerceAtLeast(10)
        val gapPx = (1f * d).toInt().coerceAtLeast(1)
        val topY = (height - iconPx) / 2

        // 10 Hati di sebelah kiri
        for (i in 0 until 10) {
            val threshold = (i + 1) * 2
            val bmp = when {
                hp >= threshold -> heartFull
                hp == threshold - 1 -> heartHalf
                else -> heartEmpty
            }
            val x = i * (iconPx + gapPx)
            dstRect.set(x, topY, x + iconPx, topY + iconPx)
            canvas.drawBitmap(bmp, null, dstRect, paint)
        }

        // 10 Ikon Makanan di sebelah kanan (dari kanan ke kiri gaya Minecraft)
        val rightEdge = width
        for (i in 0 until 10) {
            val threshold = (i + 1) * 2
            val bmp = when {
                hunger >= threshold -> foodFull
                hunger == threshold - 1 -> foodHalf
                else -> foodEmpty
            }
            val x = rightEdge - (i + 1) * (iconPx + gapPx)
            dstRect.set(x, topY, x + iconPx, topY + iconPx)
            canvas.drawBitmap(bmp, null, dstRect, paint)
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
        val border = Color.rgb(34, 10, 12)
        val redHi = Color.rgb(255, 88, 88)
        val redFill = Color.rgb(224, 34, 38)
        val emptyFill = Color.argb(175, 42, 44, 48)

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
        val border = Color.rgb(42, 24, 12)
        val meatHi = Color.rgb(232, 162, 74)
        val meatFill = Color.rgb(198, 114, 46)
        val bone = Color.rgb(236, 228, 206)
        val emptyFill = Color.argb(175, 46, 44, 42)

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
                        else -> meatFill
                    }
                    bmp.setPixel(x, y, col)
                }
            }
        }
        return bmp
    }
}
