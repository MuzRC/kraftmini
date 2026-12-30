package com.muz.kraftmini

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import java.nio.ByteBuffer

object AssetTextureLoader {
    data class RawTexture(
        val width: Int,
        val height: Int,
        val rgbaBytes: ByteArray
    )

    fun loadRgbaFromAssets(context: Context, assetPath: String): RawTexture? {
        return try {
            val opts = BitmapFactory.Options().apply {
                inScaled = false
                inPreferredConfig = Bitmap.Config.ARGB_8888
                inPremultiplied = false
            }
            val decoded = context.assets.open(assetPath).use { stream ->
                BitmapFactory.decodeStream(stream, null, opts)
            } ?: return null

            val bitmap = if (decoded.config != Bitmap.Config.ARGB_8888) {
                val converted = decoded.copy(Bitmap.Config.ARGB_8888, false)
                decoded.recycle()
                converted
            } else {
                decoded
            }

            val width = bitmap.width
            val height = bitmap.height
            val buffer = ByteBuffer.allocate(width * height * 4)
            bitmap.copyPixelsToBuffer(buffer)
            bitmap.recycle()

            RawTexture(width, height, buffer.array())
        } catch (_: Exception) {
            null
        }
    }

    /**
     * Potong jubin piksel 16x16 dari atlas.png untuk ikon bar blok bawah
     * dengan penskalaan tajam (nearest-neighbor) tanpa perlukan fail PNG tambahan.
     */
    fun loadAtlasTiles(context: Context, tileIndices: IntArray, targetPx: Int = 64): Map<Int, Bitmap> {
        val result = HashMap<Int, Bitmap>()
        try {
            val opts = BitmapFactory.Options().apply {
                inScaled = false
                inPreferredConfig = Bitmap.Config.ARGB_8888
            }
            val atlas = context.assets.open("textures/atlas.png").use { stream ->
                BitmapFactory.decodeStream(stream, null, opts)
            } ?: return result

            for (tileIdx in tileIndices) {
                val tx = (tileIdx % 16) * 16
                val ty = (tileIdx / 16) * 16
                if (tx + 16 <= atlas.width && ty + 16 <= atlas.height) {
                    val crop = Bitmap.createBitmap(atlas, tx, ty, 16, 16)
                    val scaled = Bitmap.createScaledBitmap(crop, targetPx, targetPx, false)
                    crop.recycle()
                    result[tileIdx] = scaled
                }
            }
            atlas.recycle()
        } catch (_: Exception) {
            // Biarkan kosong jika gagal baca aset
        }
        return result
    }
}
