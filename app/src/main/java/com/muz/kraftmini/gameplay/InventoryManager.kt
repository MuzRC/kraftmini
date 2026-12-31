package com.muz.kraftmini.gameplay

import android.content.Context
import org.json.JSONObject

data class ItemStack(
    var blockId: Int = 0,
    var count: Int = 0
) {
    fun isEmpty(): Boolean = blockId <= 0 || count <= 0
    fun clear() {
        blockId = 0
        count = 0
    }
}

data class RecipeIngredient(
    val blockId: Int,
    val count: Int
)

data class CraftingRecipe(
    val id: String,
    val name: String,
    val outputBlockId: Int,
    val outputCount: Int,
    val needsTable: Boolean,
    val ingredients: List<RecipeIngredient>
)

class InventoryManager(context: Context) {

    companion object {
        const val HOTBAR_SIZE = 9
        const val TOTAL_SLOTS = 27 // 0..8 = Hotbar, 9..26 = Beg
        const val MAX_STACK = 64
    }

    var isCreative: Boolean = true
    var selectedHotbarIndex: Int = 0
        private set

    val slots: Array<ItemStack> = Array(TOTAL_SLOTS) { ItemStack() }
    val recipes: List<CraftingRecipe>

    init {
        recipes = loadRecipes(context)
        resetForMode(creative = true)
    }

    fun resetForMode(creative: Boolean) {
        isCreative = creative
        selectedHotbarIndex = 0
        for (s in slots) s.clear()

        if (creative) {
            val defaultHotbar = intArrayOf(5, 1, 4, 9, 10, 15, 16, 18, 20)
            for (i in 0 until HOTBAR_SIZE) {
                slots[i].blockId = defaultHotbar[i]
                slots[i].count = MAX_STACK
            }
        } else {
            // Bekalan permulaan Survival mesra budak: Papan Kayu, Obor & Meja Kerja
            slots[0] = ItemStack(5, 12)  // Papan Kayu
            slots[1] = ItemStack(15, 6)  // Obor
            slots[2] = ItemStack(17, 1)  // Meja Kerja
            slots[3] = ItemStack(4, 8)   // Batu Buntar
        }
    }

    fun exportSlots(): IntArray {
        val out = IntArray(TOTAL_SLOTS * 2)
        for (i in 0 until TOTAL_SLOTS) {
            out[i * 2] = slots[i].blockId
            out[i * 2 + 1] = slots[i].count
        }
        return out
    }

    fun importSlots(flat: IntArray, selectedIdx: Int, creative: Boolean) {
        isCreative = creative
        if (flat.size < TOTAL_SLOTS * 2) {
            resetForMode(creative)
            return
        }
        for (i in 0 until TOTAL_SLOTS) {
            val bid = flat[i * 2]
            val cnt = flat[i * 2 + 1]
            if (bid > 0 && cnt > 0) {
                slots[i].blockId = bid
                slots[i].count = cnt.coerceAtMost(MAX_STACK)
            } else {
                slots[i].clear()
            }
        }
        selectedHotbarIndex = selectedIdx.coerceIn(0, HOTBAR_SIZE - 1)
    }

    fun selectHotbar(index: Int) {
        selectedHotbarIndex = index.coerceIn(0, HOTBAR_SIZE - 1)
    }

    fun selectedBlockId(): Int {
        val stack = slots[selectedHotbarIndex]
        return if (stack.isEmpty()) 0 else stack.blockId
    }

    fun selectedLabel(): String {
        val stack = slots[selectedHotbarIndex]
        if (stack.isEmpty()) return "Tangan Kosong"
        val base = BlockCatalog.nameOf(stack.blockId)
        return if (isCreative) base else "$base (x${stack.count})"
    }

    fun equipCreativeBlock(blockId: Int) {
        if (blockId <= 0) return
        slots[selectedHotbarIndex].blockId = blockId
        slots[selectedHotbarIndex].count = MAX_STACK
    }

    fun swapWithActiveHotbar(slotIndex: Int) {
        if (slotIndex !in 0 until TOTAL_SLOTS || slotIndex == selectedHotbarIndex) return
        val a = slots[selectedHotbarIndex]
        val b = slots[slotIndex]
        val tmpId = a.blockId
        val tmpCount = a.count
        a.blockId = b.blockId
        a.count = b.count
        b.blockId = tmpId
        b.count = tmpCount
    }

    fun addItem(blockId: Int, amount: Int): Boolean {
        if (blockId <= 0 || amount <= 0) return false
        var remaining = amount

        // 1. Tambah pada slot sedia ada yang masih ada ruang
        for (slot in slots) {
            if (slot.blockId == blockId && slot.count < MAX_STACK) {
                val space = MAX_STACK - slot.count
                val put = minOf(space, remaining)
                slot.count += put
                remaining -= put
                if (remaining == 0) return true
            }
        }
        // 2. Utamakan slot aktif jika kosong (supaya Baldi Kosong <-> Baldi Air kekal di tangan)
        val activeSlot = slots[selectedHotbarIndex]
        if (activeSlot.isEmpty()) {
            val put = minOf(MAX_STACK, remaining)
            activeSlot.blockId = blockId
            activeSlot.count = put
            remaining -= put
            if (remaining == 0) return true
        }
        // 3. Isi slot kosong lain (utamakan Hotbar 0..8 dahulu)
        for (slot in slots) {
            if (slot.isEmpty()) {
                val put = minOf(MAX_STACK, remaining)
                slot.blockId = blockId
                slot.count = put
                remaining -= put
                if (remaining == 0) return true
            }
        }
        return remaining < amount
    }

    fun consumePlacedBlock(placedBlockId: Int) {
        if (isCreative || placedBlockId <= 0) return
        val active = slots[selectedHotbarIndex]
        if (active.blockId == placedBlockId && active.count > 0) {
            active.count -= 1
            if (active.count <= 0) active.clear()
            return
        }
        for (slot in slots) {
            if (slot.blockId == placedBlockId && slot.count > 0) {
                slot.count -= 1
                if (slot.count <= 0) slot.clear()
                return
            }
        }
    }

    fun countOf(blockId: Int): Int {
        if (isCreative) return 999
        var total = 0
        for (s in slots) {
            if (s.blockId == blockId) total += s.count
        }
        return total
    }

    fun hasCraftingTableUnlocked(): Boolean {
        return isCreative || countOf(17) > 0
    }

    fun canCraft(recipe: CraftingRecipe): Boolean {
        if (isCreative) return true
        if (recipe.needsTable && !hasCraftingTableUnlocked()) return false
        return recipe.ingredients.all { countOf(it.blockId) >= it.count }
    }

    fun craft(recipe: CraftingRecipe): Boolean {
        if (!canCraft(recipe)) return false
        if (isCreative) {
            equipCreativeBlock(recipe.outputBlockId)
            return true
        }
        // Tolak bahan daripada beg
        for (ing in recipe.ingredients) {
            var rem = ing.count
            for (slot in slots) {
                if (slot.blockId == ing.blockId && slot.count > 0) {
                    val take = minOf(slot.count, rem)
                    slot.count -= take
                    rem -= take
                    if (slot.count <= 0) slot.clear()
                    if (rem == 0) break
                }
            }
        }
        addItem(recipe.outputBlockId, recipe.outputCount)
        return true
    }

    private fun loadRecipes(context: Context): List<CraftingRecipe> {
        val out = mutableListOf<CraftingRecipe>()
        try {
            val raw = context.assets.open("data/recipes.json").bufferedReader().use { it.readText() }
            val root = JSONObject(raw)
            val arr = root.optJSONArray("recipes") ?: return out
            for (i in 0 until arr.length()) {
                val obj = arr.getJSONObject(i)
                val ingArr = obj.optJSONArray("ingredients")
                val ings = mutableListOf<RecipeIngredient>()
                if (ingArr != null) {
                    for (j in 0 until ingArr.length()) {
                        val ingObj = ingArr.getJSONObject(j)
                        ings.add(
                            RecipeIngredient(
                                blockId = ingObj.optInt("blockId", 0),
                                count = ingObj.optInt("count", 1)
                            )
                        )
                    }
                }
                out.add(
                    CraftingRecipe(
                        id = obj.optString("id", "r_$i"),
                        name = obj.optString("name", "Blok"),
                        outputBlockId = obj.optInt("outputBlockId", 5),
                        outputCount = obj.optInt("outputCount", 1),
                        needsTable = obj.optBoolean("needsTable", false),
                        ingredients = ings
                    )
                )
            }
        } catch (_: Exception) {
            // Resipi sandaran minimum jika gagal baca fail
            out.add(CraftingRecipe("oak_planks", "Papan Kayu", 5, 4, false, listOf(RecipeIngredient(6, 1))))
        }
        return out
    }
}
