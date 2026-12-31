package com.muz.kraftmini.ui

import android.app.Dialog
import android.content.Context
import android.graphics.Bitmap
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.ColorDrawable
import android.text.TextUtils
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.view.Window
import android.widget.Button
import android.widget.FrameLayout
import android.widget.GridLayout
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import android.widget.Toast
import com.muz.kraftmini.R
import com.muz.kraftmini.gameplay.BlockCatalog
import com.muz.kraftmini.gameplay.InventoryManager

class InventoryDialog(
    private val context: Context,
    private val inventory: InventoryManager,
    private val tileBitmaps: Map<Int, Bitmap>,
    private val getEquippedArmorId: () -> Int,
    private val onEquipArmor: (Int) -> Unit,
    private val onUnequipArmor: () -> Unit,
    private val onInventoryChanged: () -> Unit
) {
    private var dialog: Dialog? = null
    private var activeTab = 0 // 0 = Beg/Blok, 1 = Crafting
    private lateinit var btnTabBag: Button
    private lateinit var btnTabCraft: Button
    private lateinit var tvSubtitle: TextView
    private lateinit var contentHolder: LinearLayout

    private fun dp(v: Int): Int = (v * context.resources.displayMetrics.density).toInt()

    fun show() {
        dismiss()
        val d = Dialog(context).apply {
            requestWindowFeature(Window.FEATURE_NO_TITLE)
            window?.setBackgroundDrawable(ColorDrawable(Color.TRANSPARENT))
        }
        val root = LinearLayout(context).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundResource(R.drawable.bg_menu_card)
            setPadding(dp(16), dp(14), dp(16), dp(14))
        }

        // Bar atas: Tab BEG, Tab CRAFTING & Butang TUTUP gaya Gelap Moden
        val header = LinearLayout(context).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }

        btnTabBag = Button(context).apply {
            text = if (inventory.isCreative) "Semua Blok" else "Beg & Hotbar"
            isAllCaps = false
            setTextColor(Color.WHITE)
            textSize = 12.5f
            setTypeface(null, Typeface.BOLD)
            stateListAnimator = null
            setPadding(dp(14), 0, dp(14), 0)
            setOnClickListener {
                activeTab = 0
                refreshContent()
            }
        }
        btnTabCraft = Button(context).apply {
            text = "Crafting"
            isAllCaps = false
            setTextColor(Color.WHITE)
            textSize = 12.5f
            setTypeface(null, Typeface.BOLD)
            stateListAnimator = null
            setPadding(dp(14), 0, dp(14), 0)
            setOnClickListener {
                activeTab = 1
                refreshContent()
            }
        }
        val spacer = View(context).apply {
            layoutParams = LinearLayout.LayoutParams(0, 1, 1f)
        }
        val btnClose = Button(context).apply {
            text = "✕"
            isAllCaps = false
            setTextColor(Color.parseColor("#FECACA"))
            textSize = 14f
            setTypeface(null, Typeface.BOLD)
            stateListAnimator = null
            setBackgroundResource(R.drawable.bg_action_break)
            setPadding(0, 0, 0, 0)
            setOnClickListener { d.dismiss() }
        }

        header.addView(btnTabBag, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(36)).apply {
            marginEnd = dp(8)
        })
        header.addView(btnTabCraft, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(36)))
        header.addView(spacer)
        header.addView(btnClose, LinearLayout.LayoutParams(dp(36), dp(36)))
        root.addView(header)

        // Garis pemisah nipis
        val divider = View(context).apply {
            setBackgroundColor(Color.parseColor("#26FFFFFF"))
        }
        root.addView(divider, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, dp(1).coerceAtLeast(1)).apply {
            topMargin = dp(10)
            bottomMargin = dp(6)
        })

        tvSubtitle = TextView(context).apply {
            setTextColor(Color.parseColor("#94A3B8"))
            textSize = 11.5f
            setPadding(0, dp(2), 0, dp(8))
        }
        root.addView(tvSubtitle)

        val scroll = ScrollView(context).apply {
            isVerticalScrollBarEnabled = true
            isScrollbarFadingEnabled = false
        }
        contentHolder = LinearLayout(context).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(0, 0, dp(4), 0)
        }
        scroll.addView(contentHolder)
        root.addView(scroll, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))

        d.setContentView(root)
        val dm = context.resources.displayMetrics
        val dialogW = (dm.widthPixels * 0.88f).toInt().coerceAtMost(dp(660))
        val dialogH = (dm.heightPixels * 0.86f).toInt().coerceAtMost(dp(430))
        d.window?.setLayout(dialogW, dialogH)

        dialog = d
        refreshContent()
        d.show()
    }

    fun dismiss() {
        dialog?.dismiss()
        dialog = null
    }

    private fun refreshContent() {
        btnTabBag.setBackgroundResource(
            if (activeTab == 0) R.drawable.bg_tab_active else R.drawable.bg_tab_inactive
        )
        btnTabBag.setTextColor(
            if (activeTab == 0) Color.WHITE else Color.parseColor("#CBD5E1")
        )
        btnTabCraft.setBackgroundResource(
            if (activeTab == 1) R.drawable.bg_tab_active else R.drawable.bg_tab_inactive
        )
        btnTabCraft.setTextColor(
            if (activeTab == 1) Color.WHITE else Color.parseColor("#CBD5E1")
        )

        contentHolder.removeAllViews()
        if (activeTab == 0) {
            buildBagOrCreativeView()
        } else {
            buildCraftingView()
        }
    }

    private fun buildBagOrCreativeView() {
        // Paparan Baju Perisai aktif (untuk Creative & Survival)
        contentHolder.addView(buildArmorStatusRow())

        if (inventory.isCreative) {
            tvSubtitle.text = "Mod Creative • Ketuk blok/item untuk masukkan ke slot aktif (#${inventory.selectedHotbarIndex + 1})."
            val grid = GridLayout(context).apply {
                columnCount = 5
            }
            val currentBlockId = inventory.selectedBlockId()
            for (meta in BlockCatalog.allPlaceable) {
                val isCurrent = (meta.blockId == currentBlockId)
                val cell = LinearLayout(context).apply {
                    orientation = LinearLayout.VERTICAL
                    gravity = Gravity.CENTER_HORIZONTAL
                    setBackgroundResource(if (isCurrent) R.drawable.bg_hotbar_slot_selected else R.drawable.bg_list_item)
                    setPadding(dp(6), dp(8), dp(6), dp(7))
                    setOnClickListener {
                        inventory.equipCreativeBlock(meta.blockId)
                        onInventoryChanged()
                        Toast.makeText(context, "Dipilih: ${meta.name}", Toast.LENGTH_SHORT).show()
                        dialog?.dismiss()
                    }
                }
                val iv = ImageView(context).apply {
                    scaleType = ImageView.ScaleType.FIT_CENTER
                    tileBitmaps[meta.tileIndex]?.let { setImageBitmap(it) }
                }
                val tv = TextView(context).apply {
                    text = meta.name
                    setTextColor(if (isCurrent) Color.parseColor("#FDE68A") else Color.parseColor("#E2E8F0"))
                    textSize = 10f
                    gravity = Gravity.CENTER
                    maxLines = 1
                    ellipsize = TextUtils.TruncateAt.END
                }
                cell.addView(iv, LinearLayout.LayoutParams(dp(34), dp(34)))
                cell.addView(tv, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply {
                    topMargin = dp(4)
                })
                val lp = GridLayout.LayoutParams().apply {
                    width = 0
                    columnSpec = GridLayout.spec(GridLayout.UNDEFINED, 1f)
                    setMargins(dp(4), dp(4), dp(4), dp(4))
                }
                grid.addView(cell, lp)
            }
            contentHolder.addView(grid)
        } else {
            tvSubtitle.text = "Mod Survival • Ketuk slot untuk pilih atau tukar dengan slot aktif (#${inventory.selectedHotbarIndex + 1})."

            // Seksyen 1: Hotbar Aktif (Slot 0..8)
            contentHolder.addView(makeSectionLabel("HOTBAR AKTIF (SLOT 1 - 9)"))
            contentHolder.addView(buildSurvivalSlotGrid(0, InventoryManager.HOTBAR_SIZE))

            // Seksyen 2: Beg Simpanan (Slot 9..26)
            val bagLabel = makeSectionLabel("BEG SIMPANAN (SLOT 10 - 27)")
            contentHolder.addView(bagLabel, LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply {
                topMargin = dp(10)
                bottomMargin = dp(4)
            })
            contentHolder.addView(buildSurvivalSlotGrid(InventoryManager.HOTBAR_SIZE, InventoryManager.TOTAL_SLOTS))
        }
    }

    private fun buildArmorStatusRow(): LinearLayout {
        val armorId = getEquippedArmorId()
        val hasArmor = BlockCatalog.isArmor(armorId)
        val row = LinearLayout(context).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setBackgroundResource(if (hasArmor) R.drawable.bg_list_item_active else R.drawable.bg_list_item)
            setPadding(dp(10), dp(7), dp(10), dp(7))
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply { bottomMargin = dp(8) }
        }
        val iconBox = FrameLayout(context).apply {
            setBackgroundResource(R.drawable.bg_hotbar_slot)
            setPadding(dp(3), dp(3), dp(3), dp(3))
        }
        val iv = ImageView(context).apply {
            scaleType = ImageView.ScaleType.FIT_CENTER
            if (hasArmor) {
                BlockCatalog.get(armorId)?.let { tileBitmaps[it.tileIndex]?.let { bmp -> setImageBitmap(bmp) } }
            }
        }
        iconBox.addView(iv, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
        row.addView(iconBox, LinearLayout.LayoutParams(dp(34), dp(34)).apply { marginEnd = dp(10) })

        val tvInfo = TextView(context).apply {
            text = if (hasArmor) {
                "Perisai Aktif: ${BlockCatalog.nameOf(armorId)} (-${BlockCatalog.armorDefensePercent(armorId)}% kerosakan)"
            } else {
                "Perisai Aktif: Tiada (pegang Perisai & tekan PAKAI)"
            }
            setTextColor(if (hasArmor) Color.parseColor("#6EE7B7") else Color.parseColor("#94A3B8"))
            textSize = 11.5f
            setTypeface(null, Typeface.BOLD)
        }
        row.addView(tvInfo, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f).apply {
            marginEnd = dp(6)
        })

        if (hasArmor) {
            val btnOff = Button(context).apply {
                text = "Tanggal"
                isAllCaps = false
                stateListAnimator = null
                setTextColor(Color.parseColor("#FECACA"))
                textSize = 11f
                setTypeface(null, Typeface.BOLD)
                setBackgroundResource(R.drawable.bg_action_break)
                setPadding(dp(10), 0, dp(10), 0)
                setOnClickListener {
                    onUnequipArmor()
                    refreshContent()
                }
            }
            row.addView(btnOff, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(32)))
        } else {
            val selId = inventory.selectedBlockId()
            if (BlockCatalog.isArmor(selId)) {
                val btnWear = Button(context).apply {
                    text = "Pakai"
                    isAllCaps = false
                    stateListAnimator = null
                    setTextColor(Color.WHITE)
                    textSize = 11f
                    setTypeface(null, Typeface.BOLD)
                    setBackgroundResource(R.drawable.bg_hud_button)
                    setPadding(dp(10), 0, dp(10), 0)
                    setOnClickListener {
                        onEquipArmor(selId)
                        refreshContent()
                    }
                }
                row.addView(btnWear, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(32)))
            }
        }
        return row
    }

    private fun makeSectionLabel(title: String): TextView {
        return TextView(context).apply {
            text = title
            setTextColor(Color.parseColor("#6EE7B7"))
            textSize = 10.5f
            letterSpacing = 0.08f
            setTypeface(null, Typeface.BOLD)
            setPadding(dp(2), 0, 0, dp(4))
        }
    }

    private fun buildSurvivalSlotGrid(startIndex: Int, endExclusive: Int): GridLayout {
        val grid = GridLayout(context).apply {
            columnCount = 9
        }
        for (i in startIndex until endExclusive) {
            val stack = inventory.slots[i]
            val isSelected = (i == inventory.selectedHotbarIndex)
            val cell = FrameLayout(context).apply {
                setBackgroundResource(
                    if (isSelected) R.drawable.bg_hotbar_slot_selected
                    else R.drawable.bg_hotbar_slot
                )
                setPadding(dp(4), dp(4), dp(4), dp(4))
                setOnClickListener {
                    if (i < InventoryManager.HOTBAR_SIZE) {
                        inventory.selectHotbar(i)
                    } else {
                        inventory.swapWithActiveHotbar(i)
                    }
                    onInventoryChanged()
                    refreshContent()
                }
            }
            if (!stack.isEmpty()) {
                val meta = BlockCatalog.get(stack.blockId)
                val iv = ImageView(context).apply {
                    scaleType = ImageView.ScaleType.FIT_CENTER
                    meta?.let { tileBitmaps[it.tileIndex]?.let { bmp -> setImageBitmap(bmp) } }
                }
                cell.addView(iv, FrameLayout.LayoutParams(dp(34), dp(34), Gravity.CENTER))

                val badge = TextView(context).apply {
                    text = stack.count.toString()
                    setTextColor(Color.WHITE)
                    textSize = 10f
                    setTypeface(null, Typeface.BOLD)
                    setShadowLayer(2.5f, 1f, 1f, Color.BLACK)
                }
                cell.addView(badge, FrameLayout.LayoutParams(
                    ViewGroup.LayoutParams.WRAP_CONTENT,
                    ViewGroup.LayoutParams.WRAP_CONTENT,
                    Gravity.BOTTOM or Gravity.END
                ))
            }
            val lp = GridLayout.LayoutParams().apply {
                width = 0
                height = dp(48)
                columnSpec = GridLayout.spec(GridLayout.UNDEFINED, 1f)
                setMargins(dp(3), dp(3), dp(3), dp(3))
            }
            grid.addView(cell, lp)
        }
        return grid
    }

    private fun buildCraftingView() {
        val hasTable = inventory.hasCraftingTableUnlocked()
        tvSubtitle.text = if (inventory.isCreative) {
            "Buku Resipi (Creative) • Semua resipi terbuka."
        } else if (hasTable) {
            "Meja Kerja aktif • Semua ${inventory.recipes.size} resipi boleh dibuat!"
        } else {
            "Buat Meja Kerja dahulu (4 Papan Kayu) untuk buka resipi tambahan."
        }

        for (recipe in inventory.recipes) {
            val canMake = inventory.canCraft(recipe)
            val outMeta = BlockCatalog.get(recipe.outputBlockId)

            val row = LinearLayout(context).apply {
                orientation = LinearLayout.HORIZONTAL
                gravity = Gravity.CENTER_VERTICAL
                setBackgroundResource(if (canMake) R.drawable.bg_list_item_active else R.drawable.bg_list_item)
                setPadding(dp(10), dp(8), dp(10), dp(8))
                alpha = if (canMake) 1.0f else 0.78f
            }

            val iconBox = FrameLayout(context).apply {
                setBackgroundResource(R.drawable.bg_hotbar_slot)
                setPadding(dp(4), dp(4), dp(4), dp(4))
            }
            val ivOut = ImageView(context).apply {
                scaleType = ImageView.ScaleType.FIT_CENTER
                outMeta?.let { tileBitmaps[it.tileIndex]?.let { bmp -> setImageBitmap(bmp) } }
            }
            iconBox.addView(ivOut, FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT
            ))
            row.addView(iconBox, LinearLayout.LayoutParams(dp(40), dp(40)).apply {
                marginEnd = dp(10)
            })

            val infoCol = LinearLayout(context).apply {
                orientation = LinearLayout.VERTICAL
            }
            val tvTitle = TextView(context).apply {
                val tag = if (recipe.needsTable) "  •  Meja Kerja" else ""
                text = "${recipe.name} x${recipe.outputCount}$tag"
                setTextColor(if (canMake) Color.parseColor("#F8FAFC") else Color.parseColor("#CBD5E1"))
                textSize = 13f
                setTypeface(null, Typeface.BOLD)
            }
            val ingSummary = recipe.ingredients.joinToString("  +  ") { ing ->
                val owned = inventory.countOf(ing.blockId)
                val nm = BlockCatalog.nameOf(ing.blockId)
                if (inventory.isCreative) "$nm x${ing.count}" else "$nm $owned/${ing.count}"
            }
            val tvIng = TextView(context).apply {
                text = ingSummary
                setTextColor(if (canMake) Color.parseColor("#6EE7B7") else Color.parseColor("#FCA5A5"))
                textSize = 11f
            }
            infoCol.addView(tvTitle)
            infoCol.addView(tvIng)
            row.addView(infoCol, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f).apply {
                marginEnd = dp(8)
            })

            val btnCraft = Button(context).apply {
                text = if (canMake) "BUAT" else "KURANG"
                isAllCaps = false
                isEnabled = canMake
                alpha = if (canMake) 1.0f else 0.55f
                stateListAnimator = null
                setTextColor(if (canMake) Color.WHITE else Color.parseColor("#94A3B8"))
                textSize = 12f
                setTypeface(null, Typeface.BOLD)
                setBackgroundResource(if (canMake) R.drawable.bg_hud_button else R.drawable.bg_hud_button_secondary)
                setPadding(dp(14), 0, dp(14), 0)
                setOnClickListener {
                    if (inventory.craft(recipe)) {
                        onInventoryChanged()
                        Toast.makeText(
                            context,
                            "Berjaya buat ${recipe.name} x${recipe.outputCount}!",
                            Toast.LENGTH_SHORT
                        ).show()
                        refreshContent()
                    }
                }
            }
            row.addView(btnCraft, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(38)))

            contentHolder.addView(row, LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply {
                bottomMargin = dp(6)
            })
        }
    }
}
