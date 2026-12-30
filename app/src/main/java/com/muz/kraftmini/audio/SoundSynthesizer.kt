package com.muz.kraftmini.audio

import android.content.Context
import android.media.AudioAttributes
import android.media.SoundPool
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.FileOutputStream
import java.util.concurrent.Executors
import kotlin.math.PI
import kotlin.math.exp
import kotlin.math.sin
import kotlin.random.Random

/**
 * Penjana audio kesan bunyi sintetik ringan (0 bait aset tambahan dalam APK).
 * Menjana 12 fail WAV PCM 16-bit mono kecil ke cacheDir/sfx/ sekali di latar belakang
 * dan memainkannya dengan lengah rendah melalui Android SoundPool (mesra Android 8).
 */
class SoundSynthesizer(context: Context) {

    companion object {
        private const val SAMPLE_RATE = 22050

        const val SFX_STEP = 1
        const val SFX_BREAK = 2
        const val SFX_PLACE = 3
        const val SFX_JUMP = 4
        const val SFX_EXPLODE = 5
        const val SFX_FUSE = 6
        const val SFX_MOB_COW = 7
        const val SFX_MOB_SHEEP = 8
        const val SFX_MOB_CHICKEN = 9
        const val SFX_MOB_ZOMBIE = 10
        const val SFX_MOB_HURT = 11
        const val SFX_PLAYER_HURT = 12
    }

    @Volatile
    var enabled: Boolean = true

    private val appContext = context.applicationContext
    private val executor = Executors.newSingleThreadExecutor()
    private val soundIds = IntArray(16)
    private var soundPool: SoundPool? = null
    @Volatile
    private var released = false

    init {
        val attrs = AudioAttributes.Builder()
            .setUsage(AudioAttributes.USAGE_GAME)
            .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
            .build()

        soundPool = SoundPool.Builder()
            .setMaxStreams(6)
            .setAudioAttributes(attrs)
            .build()

        executor.execute { buildAndLoadAll() }
    }

    fun play(soundId: Int) {
        if (!enabled || released) return
        if (soundId !in soundIds.indices) return
        val loadedId = soundIds[soundId]
        if (loadedId <= 0) return

        val (vol, pitchJitter) = when (soundId) {
            SFX_STEP -> 0.34f to 0.14f
            SFX_BREAK -> 0.68f to 0.12f
            SFX_PLACE -> 0.62f to 0.10f
            SFX_JUMP -> 0.44f to 0.08f
            SFX_EXPLODE -> 0.95f to 0.06f
            SFX_FUSE -> 0.55f to 0.05f
            SFX_MOB_COW -> 0.52f to 0.10f
            SFX_MOB_SHEEP -> 0.48f to 0.10f
            SFX_MOB_CHICKEN -> 0.44f to 0.14f
            SFX_MOB_ZOMBIE -> 0.62f to 0.10f
            SFX_MOB_HURT -> 0.65f to 0.12f
            SFX_PLAYER_HURT -> 0.80f to 0.06f
            else -> 0.5f to 0.08f
        }
        val rate = 1.0f + (Random.nextFloat() * 2f - 1f) * pitchJitter
        try {
            soundPool?.play(loadedId, vol, vol, 1, 0, rate.coerceIn(0.75f, 1.35f))
        } catch (_: Exception) {
            // Elak crash jika peranti audio sedang sibuk
        }
    }

    fun pauseAll() {
        try {
            soundPool?.autoPause()
        } catch (_: Exception) {
        }
    }

    fun resumeAll() {
        try {
            soundPool?.autoResume()
        } catch (_: Exception) {
        }
    }

    fun release() {
        released = true
        executor.shutdownNow()
        try {
            soundPool?.release()
        } catch (_: Exception) {
        }
        soundPool = null
    }

    private fun buildAndLoadAll() {
        if (released) return
        val dir = File(appContext.cacheDir, "sfx_v1").apply { mkdirs() }
        val sp = soundPool ?: return

        fun load(id: Int, name: String, samples: ShortArray) {
            if (released) return
            try {
                val f = File(dir, "$name.wav")
                if (!f.exists() || f.length() < 64L) {
                    writeWav(f, samples)
                }
                val sid = sp.load(f.absolutePath, 1)
                soundIds[id] = sid
            } catch (_: Exception) {
            }
        }

        load(SFX_STEP, "step", synthStep())
        load(SFX_BREAK, "break", synthBreak())
        load(SFX_PLACE, "place", synthPlace())
        load(SFX_JUMP, "jump", synthJump())
        load(SFX_EXPLODE, "explode", synthExplode())
        load(SFX_FUSE, "fuse", synthFuse())
        load(SFX_MOB_COW, "cow", synthCow())
        load(SFX_MOB_SHEEP, "sheep", synthSheep())
        load(SFX_MOB_CHICKEN, "chicken", synthChicken())
        load(SFX_MOB_ZOMBIE, "zombie", synthZombie())
        load(SFX_MOB_HURT, "mob_hurt", synthMobHurt())
        load(SFX_PLAYER_HURT, "player_hurt", synthPlayerHurt())
    }

    private fun synthStep(): ShortArray {
        val n = (SAMPLE_RATE * 0.085).toInt()
        val out = ShortArray(n)
        val rng = Random(101)
        var lp = 0.0
        for (i in 0 until n) {
            val t = i.toDouble() / SAMPLE_RATE
            val env = exp(-t * 42.0)
            val noise = rng.nextDouble(-1.0, 1.0)
            lp = lp * 0.72 + noise * 0.28
            val thump = sin(2.0 * PI * (120.0 - 50.0 * t / 0.085) * t) * 0.55
            out[i] = clampSample((lp * 0.65 + thump) * env * 0.75)
        }
        return out
    }

    private fun synthBreak(): ShortArray {
        val n = (SAMPLE_RATE * 0.13).toInt()
        val out = ShortArray(n)
        val rng = Random(202)
        var lp = 0.0
        for (i in 0 until n) {
            val t = i.toDouble() / SAMPLE_RATE
            val env = exp(-t * 28.0)
            val noise = rng.nextDouble(-1.0, 1.0)
            lp = lp * 0.45 + noise * 0.55
            val pop = sin(2.0 * PI * (240.0 + 180.0 * (t / 0.13)) * t) * 0.45
            out[i] = clampSample((lp * 0.70 + pop) * env * 0.90)
        }
        return out
    }

    private fun synthPlace(): ShortArray {
        val n = (SAMPLE_RATE * 0.09).toInt()
        val out = ShortArray(n)
        val rng = Random(303)
        for (i in 0 until n) {
            val t = i.toDouble() / SAMPLE_RATE
            val env = exp(-t * 38.0)
            val freq = 190.0 - 80.0 * (t / 0.09)
            val knock = sin(2.0 * PI * freq * t) * 0.78 + rng.nextDouble(-0.22, 0.22)
            out[i] = clampSample(knock * env * 0.85)
        }
        return out
    }

    private fun synthJump(): ShortArray {
        val n = (SAMPLE_RATE * 0.12).toInt()
        val out = ShortArray(n)
        var phase = 0.0
        for (i in 0 until n) {
            val u = i.toDouble() / n
            val freq = 200.0 + 260.0 * u
            phase += 2.0 * PI * freq / SAMPLE_RATE
            val env = sin(PI * u) * exp(-u * 1.4)
            out[i] = clampSample(sin(phase) * env * 0.65)
        }
        return out
    }

    private fun synthExplode(): ShortArray {
        val n = (SAMPLE_RATE * 0.55).toInt()
        val out = ShortArray(n)
        val rng = Random(505)
        var lp = 0.0
        for (i in 0 until n) {
            val t = i.toDouble() / SAMPLE_RATE
            val env = exp(-t * 5.2)
            val raw = rng.nextDouble(-1.0, 1.0)
            lp = lp * 0.86 + raw * 0.14
            val sub = sin(2.0 * PI * (68.0 - 38.0 * (t / 0.55)) * t) * 0.65
            out[i] = clampSample((lp * 1.4 + sub) * env * 0.92)
        }
        return out
    }

    private fun synthFuse(): ShortArray {
        val n = (SAMPLE_RATE * 0.35).toInt()
        val out = ShortArray(n)
        val rng = Random(606)
        var prev = 0.0
        for (i in 0 until n) {
            val u = i.toDouble() / n
            val raw = rng.nextDouble(-1.0, 1.0)
            val hp = raw - prev * 0.82
            prev = raw
            val env = (1.0 - 0.3 * u) * sin(PI * u.coerceIn(0.0, 1.0))
            out[i] = clampSample(hp * env * 0.48)
        }
        return out
    }

    private fun synthCow(): ShortArray {
        val n = (SAMPLE_RATE * 0.42).toInt()
        val out = ShortArray(n)
        var phase = 0.0
        for (i in 0 until n) {
            val u = i.toDouble() / n
            val freq = 135.0 - 38.0 * u + 6.0 * sin(2.0 * PI * 5.0 * u)
            phase += 2.0 * PI * freq / SAMPLE_RATE
            val env = sin(PI * u) * 0.72
            val wave = sin(phase) * 0.65 + sin(phase * 2.0) * 0.25 + sin(phase * 3.0) * 0.10
            out[i] = clampSample(wave * env)
        }
        return out
    }

    private fun synthSheep(): ShortArray {
        val n = (SAMPLE_RATE * 0.32).toInt()
        val out = ShortArray(n)
        var phase = 0.0
        for (i in 0 until n) {
            val u = i.toDouble() / n
            val vib = 18.0 * sin(2.0 * PI * 16.0 * u)
            val freq = 310.0 - 45.0 * u + vib
            phase += 2.0 * PI * freq / SAMPLE_RATE
            val env = sin(PI * u) * 0.62
            val wave = sin(phase) * 0.7 + sin(phase * 2.0) * 0.3
            out[i] = clampSample(wave * env)
        }
        return out
    }

    private fun synthChicken(): ShortArray {
        val n = (SAMPLE_RATE * 0.22).toInt()
        val out = ShortArray(n)
        var phase = 0.0
        for (i in 0 until n) {
            val u = i.toDouble() / n
            val burst = if (u < 0.45) sin(PI * (u / 0.45)) else if (u > 0.55) sin(PI * ((u - 0.55) / 0.45)) else 0.0
            val freq = 680.0 + 180.0 * sin(PI * u * 2.0)
            phase += 2.0 * PI * freq / SAMPLE_RATE
            out[i] = clampSample(sin(phase) * burst * 0.55)
        }
        return out
    }

    private fun synthZombie(): ShortArray {
        val n = (SAMPLE_RATE * 0.46).toInt()
        val out = ShortArray(n)
        var phase = 0.0
        for (i in 0 until n) {
            val u = i.toDouble() / n
            val freq = 108.0 - 28.0 * u + 10.0 * sin(2.0 * PI * 9.0 * u)
            phase += 2.0 * PI * freq / SAMPLE_RATE
            val env = sin(PI * u) * 0.78
            val growl = sin(phase) * 0.55 + sin(phase * 1.5) * 0.30 + sin(phase * 3.0) * 0.15
            out[i] = clampSample(growl * env)
        }
        return out
    }

    private fun synthMobHurt(): ShortArray {
        val n = (SAMPLE_RATE * 0.11).toInt()
        val out = ShortArray(n)
        val rng = Random(1111)
        for (i in 0 until n) {
            val t = i.toDouble() / SAMPLE_RATE
            val env = exp(-t * 32.0)
            val freq = 340.0 - 180.0 * (t / 0.11)
            val w = sin(2.0 * PI * freq * t) * 0.65 + rng.nextDouble(-0.35, 0.35)
            out[i] = clampSample(w * env * 0.85)
        }
        return out
    }

    private fun synthPlayerHurt(): ShortArray {
        val n = (SAMPLE_RATE * 0.18).toInt()
        val out = ShortArray(n)
        val rng = Random(1212)
        for (i in 0 until n) {
            val t = i.toDouble() / SAMPLE_RATE
            val env = exp(-t * 18.0)
            val freq = 180.0 - 95.0 * (t / 0.18)
            val w = sin(2.0 * PI * freq * t) * 0.70 + rng.nextDouble(-0.30, 0.30)
            out[i] = clampSample(w * env * 0.92)
        }
        return out
    }

    private fun clampSample(v: Double): Short {
        return (v.coerceIn(-1.0, 1.0) * 32767.0).toInt().toShort()
    }

    private fun writeWav(file: File, pcm: ShortArray) {
        val dataBytes = pcm.size * 2
        val byteRate = SAMPLE_RATE * 2
        val baos = ByteArrayOutputStream(44 + dataBytes)

        fun writeStr(s: String) = baos.write(s.toByteArray(Charsets.US_ASCII))
        fun writeIntLE(v: Int) {
            baos.write(v and 0xFF)
            baos.write((v shr 8) and 0xFF)
            baos.write((v shr 16) and 0xFF)
            baos.write((v shr 24) and 0xFF)
        }
        fun writeShortLE(v: Int) {
            baos.write(v and 0xFF)
            baos.write((v shr 8) and 0xFF)
        }

        writeStr("RIFF")
        writeIntLE(36 + dataBytes)
        writeStr("WAVE")
        writeStr("fmt ")
        writeIntLE(16)
        writeShortLE(1)          // PCM
        writeShortLE(1)          // Mono
        writeIntLE(SAMPLE_RATE)
        writeIntLE(byteRate)
        writeShortLE(2)          // Block align
        writeShortLE(16)         // Bits per sample
        writeStr("data")
        writeIntLE(dataBytes)

        for (s in pcm) {
            writeShortLE(s.toInt())
        }

        FileOutputStream(file).use { it.write(baos.toByteArray()) }
    }
}
