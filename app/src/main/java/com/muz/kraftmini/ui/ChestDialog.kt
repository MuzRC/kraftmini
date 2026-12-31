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
import com.muz.kraftmini.gameplay.ItemStack
import com.muz.kraftmini.storage.WorldExtrasStorage

class ChestDialog(
    private val context: Context,
    private val chestSlots: Array<ItemStack>,
    private val inventory: InventoryManager,
    private val extrasStorage: WorldExtrasStorage,
    private val tileBitmaps: Map<Int, Bitmap>,
    private val onChanged: () -> Unit
) {
    private var dialog: Dialog? = null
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
            text = "Peti Simpanan (18 Slot)"
            setTextColor(Color.parseColor("#FDE68A"))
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

        val tvHint = TextView(context).apply {
            text = "Ketuk item dalam Peti untuk ambil ke Beg, atau ketuk item dalam Beg untuk simpan ke Peti."
            setTextColor(Color.parseColor("#94A3B8"))
            textSize = 11f
            setPadding(0, dp(4), 0, dp(8))
        }
        root.addView(tvHint)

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

    private fun makeLabel(title: String, colorHex: String): TextView {
        return TextView(context).apply {
            text = title
            setTextColor(Color.parseColor(colorHex))
            textSize = 10.5f
            letterSpacing = 0.08f
            setTypeface(null, Typeface.BOLD)
            setPadding(dp(2), 0, 0, dp(4))
        }
    }

    private fun refreshContent() {
        contentHolder.removeAllViews()

        contentHolder.addView(makeLabel("ISI PETI SIMPANAN", "#FCD34D"))
        contentHolder.addView(buildSlotGrid(chestSlots, 0, chestSlots.size, isChest = true))

        val bagLabel = makeLabel("BEG & HOTBAR ANDA", "#6EE7B7")
        contentHolder.addView(bagLabel, LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT
        ).apply {
            topMargin = dp(10)
            bottomMargin = dp(4)
        })
        contentHolder.addView(buildSlotGrid(inventory.slots, 0, InventoryManager.TOTAL_SLOTS, isChest = false))
    }

    private fun buildSlotGrid(
        source: Array<ItemStack>,
        startIdx: Int,
        endExcl: Int,
        isChest: Boolean
    ): GridLayout {
        val grid = GridLayout(context).apply { columnCount = 9 }
        for (i in startIdx until endExcl) {
            val stack = source[i]
            val isActiveHotbar = (!isChest && i == inventory.selectedHotbarIndex)
            val cell = FrameLayout(context).apply {
                setBackgroundResource(
                    if (isActiveHotbar) R.drawable.bg_hotbar_slot_selected
                    else R.drawable.bg_hotbar_slot
                )
                setPadding(dp(4), dp(4), dp(4), dp(4))
                setOnClickListener {
                    if (stack.isEmpty()) return@setOnClickListener
                    if (isChest) {
                        val bid = stack.blockId
                        val cnt = stack.count
                        if (inventory.addItem(bid, cnt)) {
                            stack.clear()
                            extrasStorage.saveNow()
                            onChanged()
                            refreshContent()
                        } else {
                            Toast.makeText(context, "Beg anda sudah penuh!", Toast.LENGTH_SHORT).show()
                        }
                    } else {
                        val bid = stack.blockId
                        val cnt = stack.count
                        val moved = extrasStorage.addToChest(chestSlots, bid, cnt)
                        if (moved > 0) {
                            if (!inventory.isCreative) {
                                stack.count -= moved
                                if (stack.count <= 0) stack.clear()
                            }
                            extrasStorage.saveNow()
                            onChanged()
                            refreshContent()
                        } else {
                            Toast.makeText(context, "Peti simpanan sudah penuh!", Toast.LENGTH_SHORT).show()
                        }
                    }
                }
            }
            if (!stack.isEmpty()) {
                val meta = BlockCatalog.get(stack.blockId)
                val iv = ImageView(context).apply {
                    scaleType = ImageView.ScaleType.FIT_CENTER
                    meta?.let { tileBitmaps[it.tileIndex]?.let { bmp -> setImageBitmap(bmp) } }
                }
                cell.addView(iv, FrameLayout.LayoutParams(dp(32), dp(32), Gravity.CENTER))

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
                height = dp(44)
                columnSpec = GridLayout.spec(GridLayout.UNDEFINED, 1f)
                setMargins(dp(3), dp(3), dp(3), dp(3))
            }
            grid.addView(cell, lp)
        }
        return grid
    }
}
