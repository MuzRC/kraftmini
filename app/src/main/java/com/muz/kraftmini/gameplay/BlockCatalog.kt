package com.muz.kraftmini.gameplay

data class BlockMeta(
    val blockId: Int,
    val tileIndex: Int,
    val name: String
)

object BlockCatalog {
    // Selari 100% dengan enum BlockId dalam C++ BlockRegistry.h
    val allPlaceable: List<BlockMeta> = listOf(
        // Binaan & Alam Asas
        BlockMeta(5, 5, "Papan Kayu"),
        BlockMeta(39, 43, "Papan Gelap"),
        BlockMeta(1, 1, "Rumput"),
        BlockMeta(2, 2, "Tanah"),
        BlockMeta(3, 3, "Batu"),
        BlockMeta(4, 4, "Batu Buntar"),
        BlockMeta(40, 44, "Jubin Batu"),
        BlockMeta(6, 6, "Kayu Balak"),
        BlockMeta(7, 8, "Daun"),
        BlockMeta(8, 9, "Pasir"),
        BlockMeta(9, 10, "Bata Merah"),
        BlockMeta(18, 20, "Batu Bata"),

        // Utiliti Rumah, Storan & Relau
        BlockMeta(52, 57, "Peti Simpanan"),
        BlockMeta(53, 60, "Relau"),
        BlockMeta(17, 19, "Meja Kerja"),
        BlockMeta(27, 30, "Pintu Kayu"),
        BlockMeta(29, 32, "Tangga Panjat"),
        BlockMeta(30, 33, "Katil"),
        BlockMeta(31, 35, "Pagar Kayu"),
        BlockMeta(19, 21, "Rak Buku"),

        // Pencahayaan & Kaca
        BlockMeta(15, 17, "Obor"),
        BlockMeta(35, 39, "Tanglung"),
        BlockMeta(16, 16, "Glowstone"),
        BlockMeta(10, 11, "Kaca"),
        BlockMeta(36, 40, "Kaca Biru"),
        BlockMeta(37, 41, "Kaca Merah"),
        BlockMeta(38, 42, "Kaca Kuning"),

        // Baju Perisai (Armor)
        BlockMeta(58, 65, "Perisai Kulit"),
        BlockMeta(59, 66, "Perisai Besi"),
        BlockMeta(60, 67, "Perisai Emas"),
        BlockMeta(61, 68, "Perisai Berlian"),

        // Item Survival (Makanan, Senjata, Alatan, Baldi & Bahan Lebur)
        BlockMeta(43, 47, "Epal"),
        BlockMeta(44, 48, "Daging Panggang"),
        BlockMeta(45, 49, "Pedang Kayu"),
        BlockMeta(46, 50, "Pedang Batu"),
        BlockMeta(47, 51, "Pedang Berlian"),
        BlockMeta(48, 52, "Beliung Batu"),
        BlockMeta(49, 53, "Beliung Berlian"),
        BlockMeta(50, 54, "Baldi Kosong"),
        BlockMeta(51, 55, "Baldi Air"),
        BlockMeta(56, 63, "Arang"),
        BlockMeta(57, 64, "Jongkong Besi"),

        // Hiasan, Kain & Galian
        BlockMeta(32, 36, "Bunga Merah"),
        BlockMeta(33, 37, "Bunga Kuning"),
        BlockMeta(34, 38, "Rumput Liar"),
        BlockMeta(20, 22, "Kain Merah"),
        BlockMeta(21, 23, "Kain Biru"),
        BlockMeta(22, 24, "Kain Kuning"),
        BlockMeta(23, 25, "Kain Putih"),
        BlockMeta(41, 45, "Kain Hijau"),
        BlockMeta(42, 46, "Kain Hitam"),
        BlockMeta(25, 27, "Salji"),
        BlockMeta(54, 61, "Bijih Arang"),
        BlockMeta(55, 62, "Bijih Besi"),
        BlockMeta(13, 14, "Blok Emas"),
        BlockMeta(24, 26, "Blok Berlian"),
        BlockMeta(14, 15, "Bijih Berlian"),
        BlockMeta(26, 28, "TNT"),
        BlockMeta(11, 12, "Air")
    )

    private val byId: Map<Int, BlockMeta> = allPlaceable.associateBy { it.blockId }

    fun get(blockId: Int): BlockMeta? = byId[blockId]

    fun nameOf(blockId: Int): String = byId[blockId]?.name ?: "Kosong"

    fun isArmor(blockId: Int): Boolean = blockId in 58..61

    fun armorTier(blockId: Int): Int = when (blockId) {
        58 -> 1
        59 -> 2
        60 -> 3
        61 -> 4
        else -> 0
    }

    fun armorDefensePercent(blockId: Int): Int = when (blockId) {
        58 -> 25
        59 -> 50
        60 -> 65
        61 -> 80
        else -> 0
    }

    fun actionLabelOf(blockId: Int): String = when (blockId) {
        43, 44 -> "MAKAN"
        50 -> "CEDOK"
        51 -> "TUANG"
        58, 59, 60, 61 -> "PAKAI"
        else -> "LETAK"
    }

    fun breakIntervalMs(blockId: Int): Long = when (blockId) {
        49 -> 125L
        48 -> 175L
        else -> 240L
    }

    fun allTileIndices(): IntArray = allPlaceable.map { it.tileIndex }.distinct().toIntArray()
}
