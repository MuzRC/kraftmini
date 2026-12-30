package com.muz.kraftmini.gameplay

data class BlockMeta(
    val blockId: Int,
    val tileIndex: Int,
    val name: String
)

object BlockCatalog {
    // Selari 100% dengan enum BlockId dalam C++ BlockRegistry.h
    val allPlaceable: List<BlockMeta> = listOf(
        BlockMeta(5, 5, "Papan Kayu"),
        BlockMeta(1, 1, "Rumput"),
        BlockMeta(2, 2, "Tanah"),
        BlockMeta(3, 3, "Batu"),
        BlockMeta(4, 4, "Batu Buntar"),
        BlockMeta(6, 6, "Kayu Balak"),
        BlockMeta(7, 8, "Daun"),
        BlockMeta(8, 9, "Pasir"),
        BlockMeta(9, 10, "Bata Merah"),
        BlockMeta(18, 20, "Batu Bata"),
        BlockMeta(10, 11, "Kaca"),
        BlockMeta(15, 17, "Obor"),
        BlockMeta(16, 16, "Glowstone"),
        BlockMeta(17, 19, "Meja Kerja"),
        BlockMeta(19, 21, "Rak Buku"),
        BlockMeta(20, 22, "Kain Merah"),
        BlockMeta(21, 23, "Kain Biru"),
        BlockMeta(22, 24, "Kain Kuning"),
        BlockMeta(23, 25, "Kain Putih"),
        BlockMeta(25, 27, "Salji"),
        BlockMeta(13, 14, "Blok Emas"),
        BlockMeta(24, 26, "Blok Berlian"),
        BlockMeta(14, 15, "Bijih Berlian"),
        BlockMeta(26, 28, "TNT"),
        BlockMeta(11, 12, "Air")
    )

    private val byId: Map<Int, BlockMeta> = allPlaceable.associateBy { it.blockId }

    fun get(blockId: Int): BlockMeta? = byId[blockId]

    fun nameOf(blockId: Int): String = byId[blockId]?.name ?: "Kosong"

    fun allTileIndices(): IntArray = allPlaceable.map { it.tileIndex }.distinct().toIntArray()
}
