package com.muz.kraftmini.storage

import com.muz.kraftmini.gameplay.InventoryManager
import com.muz.kraftmini.gameplay.ItemStack
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

/**
 * Storan tambahan ringan per-dunia (world_extras.json) untuk menyimpan:
 * - Baju Perisai yang sedang dipakai pemain (equippedArmorId)
 * - Isi semua Peti Simpanan (18 slot per koordinat "x,y,z")
 * 100% serasi dengan dunia lama tanpa mengubah format fail chunk .kmc.
 */
class WorldExtrasStorage {
    companion object {
        const val CHEST_SLOTS = 18
        private const val FILE_NAME = "world_extras.json"
    }

    var equippedArmorId: Int = 0
    private val chests = LinkedHashMap<String, Array<ItemStack>>()
    private var storageFile: File? = null

    private fun keyOf(x: Int, y: Int, z: Int): String = "$x,$y,$z"

    fun loadForWorldDir(worldDir: File?) {
        equippedArmorId = 0
        chests.clear()
        if (worldDir == null) {
            storageFile = null
            return
        }
        val f = File(worldDir, FILE_NAME)
        storageFile = f
        if (!f.exists()) return

        try {
            val root = JSONObject(f.readText())
            equippedArmorId = root.optInt("equippedArmorId", 0)
            val obj = root.optJSONObject("chests") ?: return
            val keys = obj.keys()
            while (keys.hasNext()) {
                val k = keys.next()
                val arr = obj.optJSONArray(k) ?: continue
                val slots = Array(CHEST_SLOTS) { ItemStack() }
                val limit = minOf(CHEST_SLOTS, arr.length() / 2)
                for (i in 0 until limit) {
                    val bid = arr.optInt(i * 2, 0)
                    val cnt = arr.optInt(i * 2 + 1, 0)
                    if (bid > 0 && cnt > 0) {
                        slots[i].blockId = bid
                        slots[i].count = cnt.coerceAtMost(InventoryManager.MAX_STACK)
                    }
                }
                chests[k] = slots
            }
        } catch (_: Exception) {
            // Abaikan jika fail kosong/rosak supaya dunia tetap boleh dibuka
        }
    }

    fun getOrCreateChest(x: Int, y: Int, z: Int): Array<ItemStack> {
        val k = keyOf(x, y, z)
        return chests.getOrPut(k) { Array(CHEST_SLOTS) { ItemStack() } }
    }

    fun removeChest(x: Int, y: Int, z: Int): Array<ItemStack>? {
        val removed = chests.remove(keyOf(x, y, z))
        if (removed != null) saveNow()
        return removed
    }

    fun addToChest(slots: Array<ItemStack>, blockId: Int, amount: Int): Int {
        if (blockId <= 0 || amount <= 0) return 0
        var rem = amount
        for (s in slots) {
            if (s.blockId == blockId && s.count < InventoryManager.MAX_STACK) {
                val put = minOf(InventoryManager.MAX_STACK - s.count, rem)
                s.count += put
                rem -= put
                if (rem == 0) return amount
            }
        }
        for (s in slots) {
            if (s.isEmpty()) {
                val put = minOf(InventoryManager.MAX_STACK, rem)
                s.blockId = blockId
                s.count = put
                rem -= put
                if (rem == 0) return amount
            }
        }
        return amount - rem
    }

    fun saveNow() {
        val f = storageFile ?: return
        try {
            f.parentFile?.mkdirs()
            val root = JSONObject()
            root.put("version", 1)
            root.put("equippedArmorId", equippedArmorId)

            val chestsObj = JSONObject()
            for ((k, slots) in chests) {
                var hasAny = false
                for (s in slots) {
                    if (!s.isEmpty()) {
                        hasAny = true
                        break
                    }
                }
                if (!hasAny) continue
                val arr = JSONArray()
                for (s in slots) {
                    arr.put(if (s.isEmpty()) 0 else s.blockId)
                    arr.put(if (s.isEmpty()) 0 else s.count)
                }
                chestsObj.put(k, arr)
            }
            root.put("chests", chestsObj)

            val tmp = File(f.parentFile, "$FILE_NAME.tmp")
            tmp.writeText(root.toString())
            if (!tmp.renameTo(f)) {
                f.writeText(root.toString())
                tmp.delete()
            }
        } catch (_: Exception) {
            // Selamat jika storan penuh
        }
    }
}
