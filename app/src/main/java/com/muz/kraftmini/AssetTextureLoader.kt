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
}
