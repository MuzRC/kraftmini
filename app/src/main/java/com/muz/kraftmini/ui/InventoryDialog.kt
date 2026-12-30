package com.muz.kraftmini.ui

import android.app.Dialog
import android.content.Context
import android.graphics.Bitmap
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.ColorDrawable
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
    private val onInventoryChanged: () -> Unit
) {
    private var dialog: Dialog? = null
    private var activeTab = 0 // 0 = Beg/Blok, 1 = Crafting
    private lateinit var btnTabBag: Button
    private lateinit var btnTabCraft: Button
    private lateinit var tvSubtitle: TextView
    private lateinit var contentHolder: LinearLayout

    fun show() {
        dismiss()
        val d = Dialog(context).apply {
            requestWindowFeature(Window.FEATURE_NO_TITLE)
            window?.setBackgroundDrawable(ColorDrawable(Color.TRANSPARENT))
        }
        val density = context.resources.displayMetrics.density
        fun dp(v: Int): Int = (v * density).toInt()

        val root = LinearLayout(context).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundResource(R.drawable.bg_menu_card)
            setPadding(dp(14), dp(12), dp(14), dp(12))
        }

        // Bar atas: Tab BEG, Tab CRAFTING & Butang TUTUP
        val header = LinearLayout(context).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }

        btnTabBag = Button(context).apply {
            text = if (inventory.isCreative) "Semua Blok" else "Beg & Hotbar"
            isAllCaps = false
            setTextColor(Color.WHITE)
            textSize = 13f
            setTypeface(null, Typeface.BOLD)
            setOnClickListener {
                activeTab = 0
                refreshContent()
            }
        }
        btnTabCraft = Button(context).apply {
            text = "Crafting"
            isAllCaps = false
            setTextColor(Color.WHITE)
            textSize = 13f
            setTypeface(null, Typeface.BOLD)
            setOnClickListener {
                activeTab = 1
                refreshContent()
            }
        }
        val spacer = View(context).apply {
            layoutParams = LinearLayout.LayoutParams(0, 1, 1f)
        }
        val btnClose = Button(context).apply {
            text = "Tutup"
            isAllCaps = false
            setTextColor(Color.WHITE)
            textSize = 12f
            setTypeface(null, Typeface.BOLD)
            setBackgroundResource(R.drawable.bg_action_break)
            setPadding(dp(12), 0, dp(12), 0)
            setOnClickListener { d.dismiss() }
        }

        header.addView(btnTabBag, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(38)).apply {
            marginEnd = dp(6)
        })
        header.addView(btnTabCraft, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(38)))
        header.addView(spacer)
        header.addView(btnClose, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(36)))
        root.addView(header)

        tvSubtitle = TextView(context).apply {
            setTextColor(Color.parseColor("#FFE082"))
            textSize = 11f
            setPadding(0, dp(6), 0, dp(6))
        }
        root.addView(tvSubtitle)

        val scroll = ScrollView(context).apply {
            isVerticalScrollBarEnabled = true
        }
        contentHolder = LinearLayout(context).apply {
            orientation = LinearLayout.VERTICAL
        }
        scroll.addView(contentHolder)
        root.addView(scroll, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))

        d.setContentView(root)
        val dm = context.resources.displayMetrics
        val dialogW = (dm.widthPixels * 0.86f).toInt().coerceAtMost(dp(640))
        val dialogH = (dm.heightPixels * 0.84f).toInt().coerceAtMost(dp(420))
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
            if (activeTab == 0) R.drawable.bg_hud_button else R.drawable.bg_hud_button_secondary
        )
        btnTabCraft.setBackgroundResource(
            if (activeTab == 1) R.drawable.bg_hud_button else R.drawable.bg_hud_button_secondary
        )

        contentHolder.removeAllViews()
        if (activeTab == 0) {
            buildBagOrCreativeView()
        } else {
            buildCraftingView()
        }
    }

    private fun buildBagOrCreativeView() {
        val density = context.resources.displayMetrics.density
        fun dp(v: Int): Int = (v * density).toInt()

        if (inventory.isCreative) {
            tvSubtitle.text = "Mod Creative: Ketuk mana-mana blok untuk masukkan ke slot aktif (#${inventory.selectedHotbarIndex + 1})."
            val grid = GridLayout(context).apply {
                columnCount = 5
            }
            for (meta in BlockCatalog.allPlaceable) {
                val cell = LinearLayout(context).apply {
                    orientation = LinearLayout.VERTICAL
                    gravity = Gravity.CENTER_HORIZONTAL
                    setBackgroundResource(R.drawable.bg_hotbar_slot)
                    setPadding(dp(6), dp(6), dp(6), dp(6))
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
                    setTextColor(Color.WHITE)
                    textSize = 10f
                    gravity = Gravity.CENTER
                    maxLines = 1
                }
                cell.addView(iv, LinearLayout.LayoutParams(dp(36), dp(36)))
                cell.addView(tv, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply {
                    topMargin = dp(3)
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
            tvSubtitle.text = "Mod Survival: Ketuk slot untuk tukar dengan slot aktif (#${inventory.selectedHotbarIndex + 1})."
            val grid = GridLayout(context).apply {
                columnCount = 9
            }
            for (i in 0 until InventoryManager.TOTAL_SLOTS) {
                val stack = inventory.slots[i]
                val cell = FrameLayout(context).apply {
                    setBackgroundResource(
                        if (i == inventory.selectedHotbarIndex) R.drawable.bg_hotbar_slot_selected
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
                        setShadowLayer(2f, 1f, 1f, Color.BLACK)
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
            contentHolder.addView(grid)
        }
    }

    private fun buildCraftingView() {
        val density = context.resources.displayMetrics.density
        fun dp(v: Int): Int = (v * density).toInt()

        val hasTable = inventory.hasCraftingTableUnlocked()
        tvSubtitle.text = if (inventory.isCreative) {
            "Buku Resipi (Creative): Semua resipi terbuka."
        } else if (hasTable) {
            "Meja Kerja aktif: Semua 14 resipi boleh dibuat!"
        } else {
            "Buat Meja Kerja dahulu (4 Papan Kayu) untuk buka resipi tambahan."
        }

        for (recipe in inventory.recipes) {
            val canMake = inventory.canCraft(recipe)
            val outMeta = BlockCatalog.get(recipe.outputBlockId)

            val row = LinearLayout(context).apply {
                orientation = LinearLayout.HORIZONTAL
                gravity = Gravity.CENTER_VERTICAL
                setBackgroundResource(R.drawable.bg_hotbar_slot)
                setPadding(dp(8), dp(6), dp(8), dp(6))
            }

            val ivOut = ImageView(context).apply {
                scaleType = ImageView.ScaleType.FIT_CENTER
                outMeta?.let { tileBitmaps[it.tileIndex]?.let { bmp -> setImageBitmap(bmp) } }
            }
            row.addView(ivOut, LinearLayout.LayoutParams(dp(36), dp(36)).apply {
                marginEnd = dp(10)
            })

            val infoCol = LinearLayout(context).apply {
                orientation = LinearLayout.VERTICAL
            }
            val tvTitle = TextView(context).apply {
                val tag = if (recipe.needsTable) " [Meja Kerja]" else ""
                text = "${recipe.name} x${recipe.outputCount}$tag"
                setTextColor(Color.WHITE)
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
                setTextColor(if (canMake) Color.parseColor("#A5D6A7") else Color.parseColor("#FFAB91"))
                textSize = 11f
            }
            infoCol.addView(tvTitle)
            infoCol.addView(tvIng)
            row.addView(infoCol, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))

            val btnCraft = Button(context).apply {
                text = if (canMake) "BUAT" else "KURANG"
                isAllCaps = false
                isEnabled = canMake
                alpha = if (canMake) 1.0f else 0.45f
                setTextColor(Color.WHITE)
                textSize = 12f
                setTypeface(null, Typeface.BOLD)
                setBackgroundResource(if (canMake) R.drawable.bg_hud_button else R.drawable.bg_hud_button_secondary)
                setPadding(dp(12), 0, dp(12), 0)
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
            row.addView(btnCraft, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(36)))

            contentHolder.addView(row, LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply {
                bottomMargin = dp(6)
            })
        }
    }
}
