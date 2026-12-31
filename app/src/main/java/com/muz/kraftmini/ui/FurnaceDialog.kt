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
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import android.widget.Toast
import com.muz.kraftmini.R
import com.muz.kraftmini.gameplay.BlockCatalog
import com.muz.kraftmini.gameplay.InventoryManager

class FurnaceDialog(
    private val context: Context,
    private val inventory: InventoryManager,
    private val tileBitmaps: Map<Int, Bitmap>,
    private val onInventoryChanged: () -> Unit
) {
    private data class SmeltRecipe(
        val inputId: Int,
        val inputCount: Int,
        val outputId: Int,
        val outputCount: Int,
        val label: String
    )

    private val smeltRecipes = listOf(
        SmeltRecipe(55, 1, 57, 2, "Lebur Bijih Besi -> Jongkong Besi"),
        SmeltRecipe(6, 1, 56, 3, "Bakar Kayu Balak -> Arang"),
        SmeltRecipe(8, 2, 10, 4, "Lebur Pasir -> Kaca"),
        SmeltRecipe(4, 2, 3, 2, "Bakar Batu Buntar -> Batu"),
        SmeltRecipe(3, 2, 40, 4, "Licinkan Batu -> Jubin Batu"),
        SmeltRecipe(2, 2, 9, 4, "Bakar Tanah -> Bata Merah"),
        SmeltRecipe(43, 2, 44, 1, "Panggang Epal -> Daging Panggang")
    )

    private var dialog: Dialog? = null
    private lateinit var tvFuelInfo: TextView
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

        val header = LinearLayout(context).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }
        val tvTitle = TextView(context).apply {
            text = "Relau (Lebur & Bakar)"
            setTextColor(Color.parseColor("#FDBA74"))
            textSize = 16f
            setTypeface(null, Typeface.BOLD)
        }
        val spacer = View(context).apply {
            layoutParams = LinearLayout.LayoutParams(0, 1, 1f)
        }
        val btnClose = Button(context).apply {
            text = "✕"
            isAllCaps = false
            stateListAnimator = null
            setTextColor(Color.parseColor("#FECACA"))
            textSize = 14f
            setTypeface(null, Typeface.BOLD)
            setBackgroundResource(R.drawable.bg_action_break)
            setPadding(0, 0, 0, 0)
            setOnClickListener { d.dismiss() }
        }
        header.addView(tvTitle)
        header.addView(spacer)
        header.addView(btnClose, LinearLayout.LayoutParams(dp(36), dp(36)))
        root.addView(header)

        tvFuelInfo = TextView(context).apply {
            setTextColor(Color.parseColor("#94A3B8"))
            textSize = 11.5f
            setPadding(0, dp(6), 0, dp(8))
        }
        root.addView(tvFuelInfo)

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
        val dialogW = (dm.widthPixels * 0.86f).toInt().coerceAtMost(dp(620))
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

    private fun hasFuel(excludeBlockId: Int, reservedCount: Int): Boolean {
        if (inventory.isCreative) return true
        val coal = inventory.countOf(56) - if (excludeBlockId == 56) reservedCount else 0
        if (coal >= 1) return true
        val log = inventory.countOf(6) - if (excludeBlockId == 6) reservedCount else 0
        if (log >= 1) return true
        val planks = inventory.countOf(5) - if (excludeBlockId == 5) reservedCount else 0
        return planks >= 2
    }

    private fun consumeItems(blockId: Int, amount: Int) {
        var rem = amount
        for (slot in inventory.slots) {
            if (slot.blockId == blockId && slot.count > 0) {
                val take = minOf(slot.count, rem)
                slot.count -= take
                rem -= take
                if (slot.count <= 0) slot.clear()
                if (rem == 0) return
            }
        }
    }

    private fun consumeOneFuel() {
        when {
            inventory.countOf(56) >= 1 -> consumeItems(56, 1)
            inventory.countOf(6) >= 1 -> consumeItems(6, 1)
            inventory.countOf(5) >= 2 -> consumeItems(5, 2)
        }
    }

    private fun refreshContent() {
        val coalCnt = inventory.countOf(56)
        val logCnt = inventory.countOf(6)
        val plankCnt = inventory.countOf(5)
        tvFuelInfo.text = if (inventory.isCreative) {
            "Mod Creative • Semua bahan peleburan tanpa had."
        } else {
            "Bahan Api (1x per bakar): Arang ($coalCnt) • Kayu Balak ($logCnt) • Papan Kayu ($plankCnt, perlu 2)"
        }

        contentHolder.removeAllViews()
        for (r in smeltRecipes) {
            val ownedIn = inventory.countOf(r.inputId)
            val canSmelt = inventory.isCreative ||
                (ownedIn >= r.inputCount && hasFuel(r.inputId, r.inputCount))

            val row = LinearLayout(context).apply {
                orientation = LinearLayout.HORIZONTAL
                gravity = Gravity.CENTER_VERTICAL
                setBackgroundResource(if (canSmelt) R.drawable.bg_list_item_active else R.drawable.bg_list_item)
                setPadding(dp(10), dp(8), dp(10), dp(8))
                alpha = if (canSmelt) 1.0f else 0.76f
            }

            val outMeta = BlockCatalog.get(r.outputId)
            val iconBox = FrameLayout(context).apply {
                setBackgroundResource(R.drawable.bg_hotbar_slot)
                setPadding(dp(4), dp(4), dp(4), dp(4))
            }
            val ivOut = ImageView(context).apply {
                scaleType = ImageView.ScaleType.FIT_CENTER
                outMeta?.let { tileBitmaps[it.tileIndex]?.let { bmp -> setImageBitmap(bmp) } }
            }
            iconBox.addView(ivOut, FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT
            ))
            row.addView(iconBox, LinearLayout.LayoutParams(dp(40), dp(40)).apply { marginEnd = dp(10) })

            val infoCol = LinearLayout(context).apply { orientation = LinearLayout.VERTICAL }
            val tvTitle = TextView(context).apply {
                text = "${BlockCatalog.nameOf(r.outputId)} x${r.outputCount}"
                setTextColor(if (canSmelt) Color.parseColor("#F8FAFC") else Color.parseColor("#CBD5E1"))
                textSize = 13f
                setTypeface(null, Typeface.BOLD)
            }
            val inName = BlockCatalog.nameOf(r.inputId)
            val tvSub = TextView(context).apply {
                text = if (inventory.isCreative) {
                    "$inName x${r.inputCount} + Bahan Api"
                } else {
                    "$inName $ownedIn/${r.inputCount}  +  1 Bahan Api"
                }
                setTextColor(if (canSmelt) Color.parseColor("#6EE7B7") else Color.parseColor("#FCA5A5"))
                textSize = 11f
            }
            infoCol.addView(tvTitle)
            infoCol.addView(tvSub)
            row.addView(infoCol, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f).apply {
                marginEnd = dp(8)
            })

            val btnSmelt = Button(context).apply {
                text = if (canSmelt) "BAKAR" else "KURANG"
                isAllCaps = false
                isEnabled = canSmelt
                alpha = if (canSmelt) 1.0f else 0.55f
                stateListAnimator = null
                setTextColor(if (canSmelt) Color.WHITE else Color.parseColor("#94A3B8"))
                textSize = 12f
                setTypeface(null, Typeface.BOLD)
                setBackgroundResource(if (canSmelt) R.drawable.bg_hud_button else R.drawable.bg_hud_button_secondary)
                setPadding(dp(14), 0, dp(14), 0)
                setOnClickListener {
                    if (!inventory.isCreative) {
                        consumeItems(r.inputId, r.inputCount)
                        consumeOneFuel()
                    }
                    inventory.addItem(r.outputId, r.outputCount)
                    onInventoryChanged()
                    Toast.makeText(
                        context,
                        "Siap dibakar: ${BlockCatalog.nameOf(r.outputId)} x${r.outputCount}!",
                        Toast.LENGTH_SHORT
                    ).show()
                    refreshContent()
                }
            }
            row.addView(btnSmelt, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(38)))

            contentHolder.addView(row, LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply {
                bottomMargin = dp(6)
            })
        }
    }
}
