package com.muz.kraftmini.storage

import android.content.Context
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

data class WorldMetadata(
    val id: String,
    var name: String,
    val seed: Int,
    val flatWorld: Boolean,
    var creativeMode: Boolean,
    var timeMode: Int = 0,
    var timeOfDay: Float = 0.18f,
    var hasSavedPose: Boolean = false,
    var playerX: Float = 2.5f,
    var playerY: Float = 33.0f,
    var playerZ: Float = 9.5f,
    var playerYaw: Float = 0.0f,
    var playerPitch: Float = -0.10f,
    var isFlying: Boolean = false,
    var selectedHotbarIndex: Int = 0,
    var inventoryFlat: IntArray = IntArray(0),
    val createdAtMs: Long = System.currentTimeMillis(),
    var lastPlayedMs: Long = System.currentTimeMillis()
)

class WorldStorageManager(context: Context) {

    private val worldsRoot: File = File(context.filesDir, "worlds").apply { mkdirs() }

    fun worldDir(worldId: String): File = File(worldsRoot, worldId)

    fun chunksDir(worldId: String): File = File(worldDir(worldId), "chunks").apply { mkdirs() }

    fun countSavedChunks(worldId: String): Int {
        val dir = File(worldDir(worldId), "chunks")
        if (!dir.exists() || !dir.isDirectory) return 0
        return dir.listFiles { _, name -> name.endsWith(".kmc") }?.size ?: 0
    }

    fun listWorlds(): List<WorldMetadata> {
        val dirs = worldsRoot.listFiles { f -> f.isDirectory } ?: return emptyList()
        val list = mutableListOf<WorldMetadata>()
        for (dir in dirs) {
            val metaFile = File(dir, "meta.json")
            if (metaFile.exists()) {
                readMetadata(metaFile)?.let { list.add(it) }
            }
        }
        return list.sortedByDescending { it.lastPlayedMs }
    }

    fun ensureDefaultWorld(): WorldMetadata {
        val existing = listWorlds()
        if (existing.isNotEmpty()) {
            return existing.first()
        }
        return createWorld(
            name = "Dunia Utama",
            seed = 20260401,
            flatWorld = false,
            creativeMode = true
        )
    }

    fun createWorld(
        name: String,
        seed: Int,
        flatWorld: Boolean,
        creativeMode: Boolean
    ): WorldMetadata {
        val now = System.currentTimeMillis()
        val cleanName = name.trim().ifBlank { "Dunia ${listWorlds().size + 1}" }
        val worldId = "w_$now"
        worldDir(worldId).mkdirs()
        chunksDir(worldId).mkdirs()

        val meta = WorldMetadata(
            id = worldId,
            name = cleanName,
            seed = if (seed == 0) 20260401 else seed,
            flatWorld = flatWorld,
            creativeMode = creativeMode,
            createdAtMs = now,
            lastPlayedMs = now
        )
        saveMetadata(meta)
        return meta
    }

    fun saveMetadata(meta: WorldMetadata): Boolean {
        return try {
            val dir = worldDir(meta.id).apply { mkdirs() }
            val json = JSONObject().apply {
                put("version", 1)
                put("id", meta.id)
                put("name", meta.name)
                put("seed", meta.seed)
                put("flatWorld", meta.flatWorld)
                put("creativeMode", meta.creativeMode)
                put("timeMode", meta.timeMode)
                put("timeOfDay", meta.timeOfDay.toDouble())
                put("hasSavedPose", meta.hasSavedPose)
                put("playerX", meta.playerX.toDouble())
                put("playerY", meta.playerY.toDouble())
                put("playerZ", meta.playerZ.toDouble())
                put("playerYaw", meta.playerYaw.toDouble())
                put("playerPitch", meta.playerPitch.toDouble())
                put("isFlying", meta.isFlying)
                put("selectedHotbarIndex", meta.selectedHotbarIndex)
                val invArr = JSONArray()
                for (v in meta.inventoryFlat) {
                    invArr.put(v)
                }
                put("inventoryFlat", invArr)
                put("createdAtMs", meta.createdAtMs)
                put("lastPlayedMs", meta.lastPlayedMs)
            }

            val tmp = File(dir, "meta.json.tmp")
            val target = File(dir, "meta.json")
            tmp.writeText(json.toString(2), Charsets.UTF_8)
            if (target.exists()) target.delete()
            if (!tmp.renameTo(target)) {
                tmp.copyTo(target, overwrite = true)
                tmp.delete()
            }
            true
        } catch (_: Exception) {
            false
        }
    }

    fun deleteWorld(worldId: String): Boolean {
        val dir = worldDir(worldId)
        return if (dir.exists()) dir.deleteRecursively() else false
    }

    private fun readMetadata(file: File): WorldMetadata? {
        return try {
            val j = JSONObject(file.readText(Charsets.UTF_8))
            val invJson = j.optJSONArray("inventoryFlat")
            val invFlat = if (invJson != null) {
                IntArray(invJson.length()) { idx -> invJson.optInt(idx, 0) }
            } else {
                IntArray(0)
            }
            WorldMetadata(
                id = j.optString("id", file.parentFile?.name ?: "dunia"),
                name = j.optString("name", "Dunia"),
                seed = j.optInt("seed", 20260401),
                flatWorld = j.optBoolean("flatWorld", false),
                creativeMode = j.optBoolean("creativeMode", true),
                timeMode = j.optInt("timeMode", 0),
                timeOfDay = j.optDouble("timeOfDay", 0.18).toFloat(),
                hasSavedPose = j.optBoolean("hasSavedPose", false),
                playerX = j.optDouble("playerX", 2.5).toFloat(),
                playerY = j.optDouble("playerY", 33.0).toFloat(),
                playerZ = j.optDouble("playerZ", 9.5).toFloat(),
                playerYaw = j.optDouble("playerYaw", 0.0).toFloat(),
                playerPitch = j.optDouble("playerPitch", -0.10).toFloat(),
                isFlying = j.optBoolean("isFlying", false),
                selectedHotbarIndex = j.optInt("selectedHotbarIndex", 0),
                inventoryFlat = invFlat,
                createdAtMs = j.optLong("createdAtMs", System.currentTimeMillis()),
                lastPlayedMs = j.optLong("lastPlayedMs", System.currentTimeMillis())
            )
        } catch (_: Exception) {
            null
        }
    }

    companion object {
        fun formatLastPlayed(timestampMs: Long): String {
            return try {
                val fmt = SimpleDateFormat("dd/MM HH:mm", Locale.getDefault())
                fmt.format(Date(timestampMs))
            } catch (_: Exception) {
                ""
            }
        }
    }
}
