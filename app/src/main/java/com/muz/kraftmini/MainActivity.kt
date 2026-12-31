package com.muz.kraftmini

import android.Manifest
import android.annotation.SuppressLint
import android.app.AlertDialog
import android.content.ComponentCallbacks2
import android.content.Context
import android.content.pm.PackageManager
import android.graphics.Bitmap
import android.graphics.Color
import android.graphics.Typeface
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.widget.Button
import android.widget.EditText
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.TextView
import android.widget.Toast
import androidx.appcompat.app.AppCompatActivity
import androidx.core.app.ActivityCompat
import androidx.core.content.ContextCompat
import com.muz.kraftmini.audio.SoundSynthesizer
import com.muz.kraftmini.gameplay.BlockCatalog
import com.muz.kraftmini.gameplay.InventoryManager
import com.muz.kraftmini.storage.WorldMetadata
import com.muz.kraftmini.storage.WorldExtrasStorage
import com.muz.kraftmini.storage.WorldStorageManager
import com.muz.kraftmini.ui.ChestDialog
import com.muz.kraftmini.ui.FurnaceDialog
import com.muz.kraftmini.ui.InventoryDialog
import com.muz.kraftmini.ui.VirtualJoystickView
import com.muz.kraftmini.ui.VitalsBarView
import kotlin.math.atan2
import kotlin.math.hypot
import kotlin.math.min
import com.muz.kraftmini.updater.ApkInstaller
import com.muz.kraftmini.updater.ReleaseInfo
import com.muz.kraftmini.updater.UpdateBus
import com.muz.kraftmini.updater.UpdateChecker
import com.muz.kraftmini.updater.UpdateDownloadService
import com.muz.kraftmini.updater.UpdateState
import java.io.File
import java.util.Locale
import kotlin.random.Random

class MainActivity : AppCompatActivity() {

    private data class HotbarSlotHolder(
        val container: FrameLayout,
        val icon: ImageView,
        val countBadge: TextView
    )

    private data class ControlSizeSpec(
        val joyDp: Int,
        val dpadDp: Int,
        val gapDp: Int,
        val actW: Int,
        val actH: Int,
        val jumpH: Int,
        val marginL: Int,
        val marginR: Int,
        val label: String
    )

    private lateinit var surfaceView: VoxelSurfaceView
    private lateinit var gameHudLayer: FrameLayout
    private lateinit var damageFlashOverlay: View
    private lateinit var vitalsBarView: VitalsBarView
    private lateinit var debugStatsPanel: LinearLayout
    private lateinit var tvTitleVersion: TextView
    private lateinit var tvFps: TextView
    private lateinit var tvWorldStats: TextView
    private lateinit var tvDeviceInfo: TextView

    // Kawalan HUD permainan
    private lateinit var btnCameraMode: Button
    private lateinit var btnTimeCycle: Button
    private lateinit var btnFlyToggle: Button
    private lateinit var btnPauseGame: Button
    private lateinit var virtualJoystickView: VirtualJoystickView
    private lateinit var dpadContainer: LinearLayout
    private lateinit var btnMoveForward: Button
    private lateinit var btnMoveBack: Button
    private lateinit var btnMoveLeft: Button
    private lateinit var btnMoveRight: Button
    private lateinit var dpadCenterGap: View
    private lateinit var hotbarBottomBox: LinearLayout
    private lateinit var btnFlyUp: Button
    private lateinit var btnFlyDown: Button
    private lateinit var btnBreakBlock: Button
    private lateinit var btnPlaceBlock: Button
    private lateinit var btnOpenBag: Button
    private lateinit var tvSelectedBlockName: TextView
    private lateinit var quickHotbarContainer: LinearLayout

    // Menu Utama, Senarai Dunia & Dunia Baharu
    private lateinit var mainMenuOverlay: FrameLayout
    private lateinit var cardMainMenu: LinearLayout
    private lateinit var cardWorldList: LinearLayout
    private lateinit var worldListContainer: LinearLayout
    private lateinit var cardNewWorld: LinearLayout
    private lateinit var tvMenuVersion: TextView
    private lateinit var btnMenuPlay: Button
    private lateinit var etWorldName: EditText
    private lateinit var btnModeCreative: Button
    private lateinit var btnModeSurvival: Button
    private lateinit var btnMapHills: Button
    private lateinit var btnMapFlat: Button
    private lateinit var tvNewWorldSeed: TextView

    // Menu Jeda & Tetapan
    private lateinit var pauseOverlay: FrameLayout
    private lateinit var cardPauseMenu: LinearLayout
    private lateinit var cardSettings: LinearLayout
    private lateinit var btnPauseSwitchMode: Button
    private lateinit var btnSetRenderDist: Button
    private lateinit var btnSetFpsCap: Button
    private lateinit var btnSetCameraMode: Button
    private lateinit var btnSetControlStyle: Button
    private lateinit var btnSetTouchWorldEdit: Button
    private lateinit var btnSetControlSize: Button
    private lateinit var btnSetSensitivity: Button
    private lateinit var btnSetTimeMode: Button
    private lateinit var btnSetPeaceful: Button
    private lateinit var btnSetSound: Button
    private lateinit var btnSetDebugHud: Button

    // Kad Kemas Kini Manual
    private lateinit var updateStatusCard: LinearLayout
    private lateinit var tvUpdateStatus: TextView
    private lateinit var progressUpdate: ProgressBar
    private lateinit var btnUpdateAction: Button
    private lateinit var btnUpdateCancel: Button

    private lateinit var worldStorage: WorldStorageManager
    private lateinit var soundSfx: SoundSynthesizer
    private lateinit var inventory: InventoryManager
    private var tileBitmaps: Map<Int, Bitmap> = emptyMap()
    private val hotbarSlots = mutableListOf<HotbarSlotHolder>()
    private val worldExtras = WorldExtrasStorage()
    private var inventoryDialog: InventoryDialog? = null
    private var chestDialog: ChestDialog? = null
    private var furnaceDialog: FurnaceDialog? = null

    private var activeWorld: WorldMetadata? = null
    private var worldLoadedInNative = false

    // Keadaan permainan & tetapan
    private var inGame = false
    private var settingsReturnToMainMenu = true
    private var newWorldCreative = true
    private var newWorldFlat = false
    private var newWorldSeed = 20260401
    private var currentRenderDist = 4
    private var currentTargetFps = 60
    private var currentCameraMode = 0 // 0=1st Person, 1=3rd Belakang, 2=3rd Depan
    private var currentControlStyle = 0 // 0=Joystick 360°, 1=D-Pad Leret
    private var touchWorldEditEnabled = false // false=Kamera Sahaja, true=Kamera + Bina
    private var currentControlSize = 1 // 0=Kecil, 1=Sederhana, 2=Besar
    private var currentSensLevel = 1
    private var currentTimeMode = 0
    private var showDebugHud = true
    private var peacefulMode = true
    private var soundEnabled = true

    // Status kawalan sentuh (Joystick analog + D-Pad Leret + lompat/terbang)
    private var joyForward = 0f
    private var joyStrafe = 0f
    private var dpadPointerId = MotionEvent.INVALID_POINTER_ID
    private var holdForward = false
    private var holdBack = false
    private var holdLeft = false
    private var holdRight = false
    private var holdUp = false
    private var holdDown = false
    private var isFlyUiActive = false
    private var lastJumpTapMs = 0L

    private val mainHandler = Handler(Looper.getMainLooper())
    private var breakButtonHeld = false
    private val breakButtonRepeater = object : Runnable {
        override fun run() {
            if (breakButtonHeld && inGame) {
                NativeBridge.nativeBreakTargetBlock()
                val delayMs = BlockCatalog.breakIntervalMs(inventory.selectedBlockId())
                mainHandler.postDelayed(this, delayMs)
            }
        }
    }
    private var placeButtonHeld = false
    private val placeButtonRepeater = object : Runnable {
        override fun run() {
            if (placeButtonHeld && inGame) {
                NativeBridge.nativePlaceTargetBlock()
                mainHandler.postDelayed(this, 240L)
            }
        }
    }

    // Auto-simpan senyap setiap 60 saat semasa sedang bermain
    private val periodicAutoSave = object : Runnable {
        override fun run() {
            if (inGame && worldLoadedInNative) {
                saveActiveWorld(showToast = false)
                mainHandler.postDelayed(this, 60_000L)
            }
        }
    }

    private var pendingAutoInstallFile: File? = null
    private var awaitingInstallPermission = false
    private var autoInstallTriggeredForPath: String? = null
    private var availableRelease: ReleaseInfo? = null

    private val updateListener: (UpdateState) -> Unit = { state ->
        renderUpdateState(state)
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        NativeBridge.nativeInit()
        setContentView(R.layout.activity_main)

        worldStorage = WorldStorageManager(this)
        soundSfx = SoundSynthesizer(this)
        inventory = InventoryManager(this)
        tileBitmaps = AssetTextureLoader.loadAtlasTiles(this, BlockCatalog.allTileIndices(), 64)

        loadAppPreferences()
        bindViews()
        setupListeners()
        setupMovementControls()
        setupBlockActionButtons()
        buildHotbarSlots()

        val primaryAbi = Build.SUPPORTED_ABIS.firstOrNull() ?: "unknown"
        tvTitleVersion.text = "KraftMini v${BuildConfig.VERSION_NAME} (ABI: $primaryAbi)"
        tvMenuVersion.text = "v${BuildConfig.VERSION_NAME} • Edisi Ringan Android 8"

        applyRenderDistance(currentRenderDist, savePref = false)
        applyTargetFps(currentTargetFps, savePref = false)
        applyCameraMode(currentCameraMode, savePref = false)
        applyControlStyle(currentControlStyle, savePref = false)
        applyTouchWorldEdit(touchWorldEditEnabled, savePref = false)
        applyControlSize(currentControlSize, savePref = false)
        applySensitivity(currentSensLevel, savePref = false)
        applyTimeModeUi(currentTimeMode)
        applyDebugHudVisibility(showDebugHud, savePref = false)
        applyPeacefulMode(peacefulMode, savePref = false)
        applySoundEnabled(soundEnabled, savePref = false)
        refreshNewWorldCardUi()

        // Muat dunia terakhir sebagai latar belakang orbit Menu Utama
        val latest = worldStorage.ensureDefaultWorld()
        loadWorldIntoNative(latest, enterPlayImmediately = false)
        showMainMenu()
    }

    private fun loadAppPreferences() {
        val prefs = getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)
        currentRenderDist = prefs.getInt(KEY_RD, 4).coerceIn(3, 6)
        currentTargetFps = prefs.getInt(KEY_FPS_CAP, 60)
        currentCameraMode = prefs.getInt(KEY_CAM_MODE, 0).coerceIn(0, 2)
        currentControlStyle = prefs.getInt(KEY_CTRL_STYLE, 0).coerceIn(0, 1)
        touchWorldEditEnabled = prefs.getBoolean(KEY_TOUCH_WORLD_EDIT, false)
        currentControlSize = prefs.getInt(KEY_CTRL_SIZE, 1).coerceIn(0, 2)
        currentSensLevel = prefs.getInt(KEY_SENS, 1).coerceIn(0, 2)
        showDebugHud = prefs.getBoolean(KEY_DEBUG_HUD, true)
        peacefulMode = prefs.getBoolean(KEY_PEACEFUL, true)
        soundEnabled = prefs.getBoolean(KEY_SOUND, true)
    }

    private fun saveAppPreferences() {
        getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE).edit()
            .putInt(KEY_RD, currentRenderDist)
            .putInt(KEY_FPS_CAP, currentTargetFps)
            .putInt(KEY_CAM_MODE, currentCameraMode)
            .putInt(KEY_CTRL_STYLE, currentControlStyle)
            .putBoolean(KEY_TOUCH_WORLD_EDIT, touchWorldEditEnabled)
            .putInt(KEY_CTRL_SIZE, currentControlSize)
            .putInt(KEY_SENS, currentSensLevel)
            .putBoolean(KEY_DEBUG_HUD, showDebugHud)
            .putBoolean(KEY_PEACEFUL, peacefulMode)
            .putBoolean(KEY_SOUND, soundEnabled)
            .apply()
    }

    private fun bindViews() {
        surfaceView = findViewById(R.id.voxelSurfaceView)
        gameHudLayer = findViewById(R.id.gameHudLayer)
        damageFlashOverlay = findViewById(R.id.damageFlashOverlay)
        vitalsBarView = findViewById(R.id.vitalsBarView)
        debugStatsPanel = findViewById(R.id.debugStatsPanel)
        tvTitleVersion = findViewById(R.id.tvTitleVersion)
        tvFps = findViewById(R.id.tvFps)
        tvWorldStats = findViewById(R.id.tvWorldStats)
        tvDeviceInfo = findViewById(R.id.tvDeviceInfo)

        btnCameraMode = findViewById(R.id.btnCameraMode)
        btnTimeCycle = findViewById(R.id.btnTimeCycle)
        btnFlyToggle = findViewById(R.id.btnFlyToggle)
        btnPauseGame = findViewById(R.id.btnPauseGame)
        virtualJoystickView = findViewById(R.id.virtualJoystickView)
        dpadContainer = findViewById(R.id.dpadContainer)
        btnMoveForward = findViewById(R.id.btnMoveForward)
        btnMoveBack = findViewById(R.id.btnMoveBack)
        btnMoveLeft = findViewById(R.id.btnMoveLeft)
        btnMoveRight = findViewById(R.id.btnMoveRight)
        dpadCenterGap = findViewById(R.id.dpadCenterGap)
        hotbarBottomBox = findViewById(R.id.hotbarBottomBox)
        btnFlyUp = findViewById(R.id.btnFlyUp)
        btnFlyDown = findViewById(R.id.btnFlyDown)
        btnBreakBlock = findViewById(R.id.btnBreakBlock)
        btnPlaceBlock = findViewById(R.id.btnPlaceBlock)
        btnOpenBag = findViewById(R.id.btnOpenBag)
        tvSelectedBlockName = findViewById(R.id.tvSelectedBlockName)
        quickHotbarContainer = findViewById(R.id.quickHotbarContainer)

        mainMenuOverlay = findViewById(R.id.mainMenuOverlay)
        cardMainMenu = findViewById(R.id.cardMainMenu)
        cardWorldList = findViewById(R.id.cardWorldList)
        worldListContainer = findViewById(R.id.worldListContainer)
        cardNewWorld = findViewById(R.id.cardNewWorld)
        tvMenuVersion = findViewById(R.id.tvMenuVersion)
        btnMenuPlay = findViewById(R.id.btnMenuPlay)
        etWorldName = findViewById(R.id.etWorldName)
        btnModeCreative = findViewById(R.id.btnModeCreative)
        btnModeSurvival = findViewById(R.id.btnModeSurvival)
        btnMapHills = findViewById(R.id.btnMapHills)
        btnMapFlat = findViewById(R.id.btnMapFlat)
        tvNewWorldSeed = findViewById(R.id.tvNewWorldSeed)

        pauseOverlay = findViewById(R.id.pauseOverlay)
        cardPauseMenu = findViewById(R.id.cardPauseMenu)
        cardSettings = findViewById(R.id.cardSettings)
        btnPauseSwitchMode = findViewById(R.id.btnPauseSwitchMode)
        btnSetRenderDist = findViewById(R.id.btnSetRenderDist)
        btnSetFpsCap = findViewById(R.id.btnSetFpsCap)
        btnSetCameraMode = findViewById(R.id.btnSetCameraMode)
        btnSetControlStyle = findViewById(R.id.btnSetControlStyle)
        btnSetTouchWorldEdit = findViewById(R.id.btnSetTouchWorldEdit)
        btnSetControlSize = findViewById(R.id.btnSetControlSize)
        btnSetSensitivity = findViewById(R.id.btnSetSensitivity)
        btnSetTimeMode = findViewById(R.id.btnSetTimeMode)
        btnSetPeaceful = findViewById(R.id.btnSetPeaceful)
        btnSetSound = findViewById(R.id.btnSetSound)
        btnSetDebugHud = findViewById(R.id.btnSetDebugHud)

        updateStatusCard = findViewById(R.id.updateStatusCard)
        tvUpdateStatus = findViewById(R.id.tvUpdateStatus)
        progressUpdate = findViewById(R.id.progressUpdate)
        btnUpdateAction = findViewById(R.id.btnUpdateAction)
        btnUpdateCancel = findViewById(R.id.btnUpdateCancel)
    }

    private fun setupListeners() {
        surfaceView.statsListener = object : VoxelSurfaceView.StatsListener {
            override fun onStatsUpdated(
                fps: Float,
                posText: String,
                worldStats: String,
                gpuInfo: String
            ) {
                tvFps.text = String.format(Locale.US, "FPS: %.1f | %s", fps, posText)
                tvWorldStats.text = worldStats
                tvDeviceInfo.text = "Android ${Build.VERSION.RELEASE} | $gpuInfo"
            }
        }

        surfaceView.feedbackListener = object : VoxelSurfaceView.GameFeedbackListener {
            override fun onSoundEvents(soundIds: IntArray) {
                for (sid in soundIds) {
                    soundSfx.play(sid)
                }
            }

            override fun onVitalsUpdated(hp: Int, hunger: Int, mobCount: Int, damageFlash: Boolean) {
                vitalsBarView.setVitals(hp, hunger)
                damageFlashOverlay.visibility = if (inGame && !inventory.isCreative && damageFlash) {
                    View.VISIBLE
                } else {
                    View.GONE
                }
            }
        }

        surfaceView.blockEventListener = object : VoxelSurfaceView.BlockEventListener {
            override fun onBlockEvents(events: IntArray) {
                if (inventory.isCreative) return
                var changed = false
                for (code in events) {
                    if (code > 0) {
                        if (inventory.addItem(code, 1)) changed = true
                    } else if (code < 0) {
                        inventory.consumePlacedBlock(-code)
                        changed = true
                    }
                }
                if (changed) {
                    refreshHotbarUi()
                }
            }
        }

        surfaceView.interactionEventListener = object : VoxelSurfaceView.InteractionEventListener {
            override fun onInteractionEvents(events: IntArray) {
                if (!inGame) return
                var idx = 0
                while (idx + 3 < events.size) {
                    val type = events[idx]
                    val bx = events[idx + 1]
                    val by = events[idx + 2]
                    val bz = events[idx + 3]
                    idx += 4
                    when (type) {
                        1 -> openChestDialog(bx, by, bz)
                        2 -> openFurnaceDialog()
                        3 -> handleChestBroken(bx, by, bz)
                        4 -> equipArmorItem(bx)
                    }
                }
            }
        }

        // Menu Utama
        btnMenuPlay.setOnClickListener {
            val target = activeWorld ?: worldStorage.ensureDefaultWorld()
            if (!worldLoadedInNative || activeWorld?.id != target.id) {
                loadWorldIntoNative(target, enterPlayImmediately = true)
            } else {
                enterGame()
            }
        }
        findViewById<Button>(R.id.btnMenuWorldList).setOnClickListener {
            openWorldListCard()
        }
        findViewById<Button>(R.id.btnMenuNewWorld).setOnClickListener {
            openNewWorldCard()
        }
        findViewById<Button>(R.id.btnMenuSettings).setOnClickListener {
            openSettings(fromMainMenu = true)
        }
        findViewById<Button>(R.id.btnMenuCheckUpdate).setOnClickListener {
            triggerManualUpdateCheck()
        }

        // Senarai Dunia
        findViewById<Button>(R.id.btnWorldListCreate).setOnClickListener {
            openNewWorldCard()
        }
        findViewById<Button>(R.id.btnWorldListBack).setOnClickListener {
            cardWorldList.visibility = View.GONE
            cardMainMenu.visibility = View.VISIBLE
            refreshMainMenuPlayLabel()
        }

        // Dunia Baharu
        btnModeCreative.setOnClickListener {
            newWorldCreative = true
            refreshNewWorldCardUi()
        }
        btnModeSurvival.setOnClickListener {
            newWorldCreative = false
            refreshNewWorldCardUi()
        }
        btnMapHills.setOnClickListener {
            newWorldFlat = false
            refreshNewWorldCardUi()
        }
        btnMapFlat.setOnClickListener {
            newWorldFlat = true
            refreshNewWorldCardUi()
        }
        findViewById<Button>(R.id.btnRandomSeed).setOnClickListener {
            newWorldSeed = Random.nextInt(100000, 99999999)
            refreshNewWorldCardUi()
        }
        findViewById<Button>(R.id.btnNewWorldBack).setOnClickListener {
            cardNewWorld.visibility = View.GONE
            cardMainMenu.visibility = View.VISIBLE
        }
        findViewById<Button>(R.id.btnCreateWorldGo).setOnClickListener {
            val typedName = etWorldName.text.toString().trim()
            val meta = worldStorage.createWorld(
                name = typedName,
                seed = newWorldSeed,
                flatWorld = newWorldFlat,
                creativeMode = newWorldCreative
            )
            loadWorldIntoNative(meta, enterPlayImmediately = true)
        }

        // HUD Permainan
        btnCameraMode.setOnClickListener {
            val nextMode = NativeBridge.nativeCycleCameraMode()
            applyCameraMode(nextMode, savePref = true)
        }
        btnTimeCycle.setOnClickListener {
            currentTimeMode = NativeBridge.nativeCycleTimeMode()
            applyTimeModeUi(currentTimeMode)
        }
        btnFlyToggle.setOnClickListener {
            toggleFlyModeAndRefreshUi()
        }
        btnPauseGame.setOnClickListener {
            showPauseMenu()
        }
        btnOpenBag.setOnClickListener {
            openInventoryDialog()
        }

        // Menu Jeda
        findViewById<Button>(R.id.btnPauseResume).setOnClickListener {
            resumeFromPause()
        }
        findViewById<Button>(R.id.btnPauseSaveNow).setOnClickListener {
            saveActiveWorld(showToast = true)
        }
        btnPauseSwitchMode.setOnClickListener {
            val nextCreative = !inventory.isCreative
            inventory.resetForMode(creative = nextCreative)
            activeWorld?.creativeMode = nextCreative
            NativeBridge.nativeSetCreativeMode(nextCreative)
            syncGameModeHud()
            refreshHotbarUi()
            btnPauseSwitchMode.text = if (nextCreative) "Tukar Mod: Creative" else "Tukar Mod: Survival"
        }
        findViewById<Button>(R.id.btnPauseSettings).setOnClickListener {
            openSettings(fromMainMenu = false)
        }
        findViewById<Button>(R.id.btnPauseRespawn).setOnClickListener {
            NativeBridge.nativeResetCamera()
            resumeFromPause()
        }
        findViewById<Button>(R.id.btnPauseUpdate).setOnClickListener {
            triggerManualUpdateCheck()
        }
        findViewById<Button>(R.id.btnPauseMainMenu).setOnClickListener {
            saveActiveWorld(showToast = true)
            showMainMenu()
        }

        // Tetapan
        btnSetRenderDist.setOnClickListener {
            val nextRd = if (currentRenderDist >= 6) 3 else currentRenderDist + 1
            applyRenderDistance(nextRd, savePref = true)
        }
        btnSetFpsCap.setOnClickListener {
            val nextFps = when (currentTargetFps) {
                60 -> 30
                30 -> 45
                else -> 60
            }
            applyTargetFps(nextFps, savePref = true)
        }
        btnSetCameraMode.setOnClickListener {
            applyCameraMode((currentCameraMode + 1) % 3, savePref = true)
        }
        btnSetControlStyle.setOnClickListener {
            applyControlStyle((currentControlStyle + 1) % 2, savePref = true)
        }
        btnSetTouchWorldEdit.setOnClickListener {
            applyTouchWorldEdit(!touchWorldEditEnabled, savePref = true)
        }
        btnSetControlSize.setOnClickListener {
            applyControlSize((currentControlSize + 1) % 3, savePref = true)
        }
        btnSetSensitivity.setOnClickListener {
            applySensitivity((currentSensLevel + 1) % 3, savePref = true)
        }
        btnSetTimeMode.setOnClickListener {
            currentTimeMode = (currentTimeMode + 1) % 4
            NativeBridge.nativeSetTimeMode(currentTimeMode)
            applyTimeModeUi(currentTimeMode)
        }
        btnSetPeaceful.setOnClickListener {
            applyPeacefulMode(!peacefulMode, savePref = true)
        }
        btnSetSound.setOnClickListener {
            applySoundEnabled(!soundEnabled, savePref = true)
        }
        btnSetDebugHud.setOnClickListener {
            applyDebugHudVisibility(!showDebugHud, savePref = true)
        }
        findViewById<Button>(R.id.btnSettingsClose).setOnClickListener {
            cardSettings.visibility = View.GONE
            if (settingsReturnToMainMenu) {
                pauseOverlay.visibility = View.GONE
                mainMenuOverlay.visibility = View.VISIBLE
            } else {
                cardPauseMenu.visibility = View.VISIBLE
            }
        }

        // Kemas Kini Manual
        btnUpdateCancel.setOnClickListener {
            when (UpdateBus.currentState) {
                is UpdateState.Downloading -> UpdateDownloadService.cancelDownload(this)
                else -> {
                    UpdateBus.publish(UpdateState.Idle)
                    updateStatusCard.visibility = View.GONE
                }
            }
        }
        btnUpdateAction.setOnClickListener {
            when (val st = UpdateBus.currentState) {
                is UpdateState.Available -> {
                    availableRelease = st.release
                    UpdateDownloadService.startDownload(this, st.release)
                }
                is UpdateState.ReadyToInstall -> {
                    triggerSafeApkInstall(st.apkFile)
                }
                else -> Unit
            }
        }
    }

    private fun loadWorldIntoNative(meta: WorldMetadata, enterPlayImmediately: Boolean) {
        if (worldLoadedInNative && activeWorld != null && activeWorld?.id != meta.id) {
            saveActiveWorld(showToast = false)
        }
        activeWorld = meta
        worldLoadedInNative = true

        if (meta.inventoryFlat.size >= InventoryManager.TOTAL_SLOTS * 2) {
            inventory.importSlots(meta.inventoryFlat, meta.selectedHotbarIndex, meta.creativeMode)
        } else {
            inventory.resetForMode(meta.creativeMode)
        }

        currentTimeMode = meta.timeMode.coerceIn(0, 3)
        applyTimeModeUi(currentTimeMode)

        val chunksDirFile = worldStorage.chunksDir(meta.id)
        val chunksPath = chunksDirFile.absolutePath
        worldExtras.loadForWorldDir(chunksDirFile.parentFile)
        syncArmorStateToEngine()
        NativeBridge.nativeLoadWorld(
            seed = meta.seed,
            flatWorld = meta.flatWorld,
            creativeMode = meta.creativeMode,
            chunksDir = chunksPath,
            hasSavedPose = meta.hasSavedPose,
            px = meta.playerX,
            py = meta.playerY,
            pz = meta.playerZ,
            yaw = meta.playerYaw,
            pitch = meta.playerPitch,
            isFlying = meta.isFlying,
            timeMode = currentTimeMode,
            timeOfDay = meta.timeOfDay
        )

        refreshHotbarUi()
        refreshMainMenuPlayLabel()

        if (enterPlayImmediately) {
            meta.lastPlayedMs = System.currentTimeMillis()
            worldStorage.saveMetadata(meta)
        worldExtras.saveNow()
            enterGame()
        }
    }

    private fun saveActiveWorld(showToast: Boolean) {
        val meta = activeWorld ?: return
        if (!worldLoadedInNative) return

        val savedChunks = NativeBridge.nativeSaveWorldNow()
        val st = NativeBridge.nativeGetPlayerState()
        if (st.size >= 7) {
            meta.hasSavedPose = true
            meta.playerX = st[0]
            meta.playerY = st[1]
            meta.playerZ = st[2]
            meta.playerYaw = st[3]
            meta.playerPitch = st[4]
            meta.isFlying = st[5] > 0.5f
            meta.timeOfDay = st[6]
        }
        meta.creativeMode = inventory.isCreative
        meta.timeMode = currentTimeMode
        meta.selectedHotbarIndex = inventory.selectedHotbarIndex
        meta.inventoryFlat = inventory.exportSlots()
        meta.lastPlayedMs = System.currentTimeMillis()
        worldStorage.saveMetadata(meta)
        worldExtras.saveNow()

        if (showToast) {
            val detail = if (savedChunks > 0) " ($savedChunks kawasan baharu)" else ""
            Toast.makeText(this, "Dunia '${meta.name}' disimpan!$detail", Toast.LENGTH_SHORT).show()
        }
    }

    private fun refreshMainMenuPlayLabel() {
        val latest = activeWorld ?: worldStorage.listWorlds().firstOrNull()
        btnMenuPlay.text = if (latest != null) "MAIN: ${latest.name}" else "MAIN"
    }

    private fun openNewWorldCard() {
        cardMainMenu.visibility = View.GONE
        cardWorldList.visibility = View.GONE
        cardNewWorld.visibility = View.VISIBLE
        etWorldName.setText("")
        newWorldSeed = Random.nextInt(100000, 99999999)
        refreshNewWorldCardUi()
    }

    private fun openWorldListCard() {
        cardMainMenu.visibility = View.GONE
        cardNewWorld.visibility = View.GONE
        cardWorldList.visibility = View.VISIBLE
        populateWorldListUi()
    }

    private fun populateWorldListUi() {
        worldListContainer.removeAllViews()
        val worlds = worldStorage.listWorlds()
        val density = resources.displayMetrics.density
        fun dp(v: Int): Int = (v * density).toInt()

        if (worlds.isEmpty()) {
            val emptyTv = TextView(this).apply {
                text = "Belum ada dunia tersimpan. Tekan '+ Baru' untuk cipta dunia pertama."
                setTextColor(Color.parseColor("#94A3B8"))
                textSize = 13f
                setPadding(dp(8), dp(16), dp(8), dp(16))
            }
            worldListContainer.addView(emptyTv)
            return
        }

        for (meta in worlds) {
            val isActive = (activeWorld?.id == meta.id)
            val row = LinearLayout(this).apply {
                orientation = LinearLayout.HORIZONTAL
                gravity = Gravity.CENTER_VERTICAL
                setBackgroundResource(
                    if (isActive) R.drawable.bg_list_item_active
                    else R.drawable.bg_list_item
                )
                setPadding(dp(12), dp(9), dp(10), dp(9))
                setOnClickListener {
                    loadWorldIntoNative(meta, enterPlayImmediately = true)
                }
            }

            val infoCol = LinearLayout(this).apply {
                orientation = LinearLayout.VERTICAL
            }
            val tvName = TextView(this).apply {
                text = if (isActive) "● ${meta.name}" else meta.name
                setTextColor(if (isActive) Color.parseColor("#6EE7B7") else Color.parseColor("#F8FAFC"))
                textSize = 13.5f
                setTypeface(null, Typeface.BOLD)
            }
            val modeStr = if (meta.creativeMode) "Creative" else "Survival"
            val mapStr = if (meta.flatWorld) "Tanah Rata" else "Bukit"
            val chunkCount = worldStorage.countSavedChunks(meta.id)
            val dateStr = WorldStorageManager.formatLastPlayed(meta.lastPlayedMs)
            val tvSub = TextView(this).apply {
                text = "$modeStr • $mapStr • $chunkCount binaan • $dateStr"
                setTextColor(Color.parseColor("#94A3B8"))
                textSize = 10.5f
            }
            infoCol.addView(tvName)
            infoCol.addView(tvSub)
            row.addView(infoCol, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f).apply {
                marginEnd = dp(8)
            })

            val btnPlayRow = Button(this).apply {
                text = "Main"
                isAllCaps = false
                stateListAnimator = null
                setTextColor(Color.WHITE)
                textSize = 12f
                setTypeface(null, Typeface.BOLD)
                setBackgroundResource(R.drawable.bg_hud_button)
                setPadding(dp(12), 0, dp(12), 0)
                setOnClickListener {
                    loadWorldIntoNative(meta, enterPlayImmediately = true)
                }
            }
            row.addView(btnPlayRow, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(34)).apply {
                marginEnd = dp(6)
            })

            val btnDel = Button(this).apply {
                text = "✕"
                stateListAnimator = null
                setTextColor(Color.parseColor("#FECACA"))
                textSize = 12f
                setTypeface(null, Typeface.BOLD)
                setBackgroundResource(R.drawable.bg_action_break)
                setOnClickListener {
                    confirmDeleteWorld(meta)
                }
            }
            row.addView(btnDel, LinearLayout.LayoutParams(dp(34), dp(34)))

            worldListContainer.addView(row, LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT
            ).apply {
                bottomMargin = dp(6)
            })
        }
    }

    private fun confirmDeleteWorld(meta: WorldMetadata) {
        AlertDialog.Builder(this)
            .setTitle("Padam '${meta.name}'?")
            .setMessage("Semua binaan dalam dunia ini akan dipadam secara kekal.")
            .setPositiveButton("Padam") { _, _ ->
                val wasActive = (activeWorld?.id == meta.id)
                worldStorage.deleteWorld(meta.id)
                if (wasActive) {
                    activeWorld = null
                    worldLoadedInNative = false
                    val next = worldStorage.ensureDefaultWorld()
                    loadWorldIntoNative(next, enterPlayImmediately = false)
                }
                populateWorldListUi()
                refreshMainMenuPlayLabel()
            }
            .setNegativeButton("Batal", null)
            .show()
    }

    private fun showMainMenu() {
        inGame = false
        mainHandler.removeCallbacks(periodicAutoSave)
        clearAllMoveInputs()
        inventoryDialog?.dismiss()
        chestDialog?.dismiss()
        furnaceDialog?.dismiss()
        soundSfx.release()
        surfaceView.inputEnabled = false
        surfaceView.cancelActiveTouch()
        NativeBridge.nativeSetMenuOrbitMode(true)

        gameHudLayer.visibility = View.GONE
        pauseOverlay.visibility = View.GONE
        cardSettings.visibility = View.GONE
        cardWorldList.visibility = View.GONE
        cardNewWorld.visibility = View.GONE
        cardMainMenu.visibility = View.VISIBLE
        mainMenuOverlay.visibility = View.VISIBLE
        refreshMainMenuPlayLabel()
    }

    private fun enterGame() {
        inGame = true
        NativeBridge.nativeSetCreativeMode(inventory.isCreative)
        NativeBridge.nativeSetMenuOrbitMode(false)
        mainMenuOverlay.visibility = View.GONE
        pauseOverlay.visibility = View.GONE
        gameHudLayer.visibility = View.VISIBLE
        debugStatsPanel.visibility = if (showDebugHud) View.VISIBLE else View.GONE
        surfaceView.inputEnabled = true
        syncGameModeHud()
        refreshHotbarUi()

        mainHandler.removeCallbacks(periodicAutoSave)
        mainHandler.postDelayed(periodicAutoSave, 60_000L)
    }

    private fun showPauseMenu() {
        if (!inGame) return
        clearAllMoveInputs()
        inventoryDialog?.dismiss()
        chestDialog?.dismiss()
        furnaceDialog?.dismiss()
        soundSfx.release()
        surfaceView.inputEnabled = false
        surfaceView.cancelActiveTouch()
        btnPauseSwitchMode.text = if (inventory.isCreative) "Tukar Mod: Creative" else "Tukar Mod: Survival"
        cardSettings.visibility = View.GONE
        cardPauseMenu.visibility = View.VISIBLE
        pauseOverlay.visibility = View.VISIBLE
    }

    private fun resumeFromPause() {
        pauseOverlay.visibility = View.GONE
        cardSettings.visibility = View.GONE
        if (inGame) {
            surfaceView.inputEnabled = true
        }
    }

    private fun openSettings(fromMainMenu: Boolean) {
        settingsReturnToMainMenu = fromMainMenu
        if (fromMainMenu) {
            mainMenuOverlay.visibility = View.GONE
        }
        cardPauseMenu.visibility = View.GONE
        cardSettings.visibility = View.VISIBLE
        pauseOverlay.visibility = View.VISIBLE
    }

    private fun syncArmorStateToEngine() {
        val tier = BlockCatalog.armorTier(worldExtras.equippedArmorId)
        NativeBridge.nativeSetArmorTier(tier)
        vitalsBarView.setArmorTier(tier)
    }

    private fun equipArmorItem(armorId: Int) {
        if (!BlockCatalog.isArmor(armorId)) return
        val previous = worldExtras.equippedArmorId
        if (previous == armorId) {
            Toast.makeText(this, "Anda sudah memakai ${BlockCatalog.nameOf(armorId)}.", Toast.LENGTH_SHORT).show()
            return
        }
        if (!inventory.isCreative) {
            inventory.consumePlacedBlock(armorId)
            if (BlockCatalog.isArmor(previous)) {
                inventory.addItem(previous, 1)
            }
        }
        worldExtras.equippedArmorId = armorId
        worldExtras.saveNow()
        syncArmorStateToEngine()
        refreshHotbarUi()
        val pct = BlockCatalog.armorDefensePercent(armorId)
        Toast.makeText(this, "Memakai ${BlockCatalog.nameOf(armorId)} (-$pct% kerosakan)!", Toast.LENGTH_SHORT).show()
    }

    private fun unequipArmorItem() {
        val previous = worldExtras.equippedArmorId
        if (!BlockCatalog.isArmor(previous)) return
        if (!inventory.isCreative) {
            if (!inventory.addItem(previous, 1)) {
                Toast.makeText(this, "Beg penuh! Kosongkan 1 slot dahulu.", Toast.LENGTH_SHORT).show()
                return
            }
        }
        worldExtras.equippedArmorId = 0
        worldExtras.saveNow()
        syncArmorStateToEngine()
        refreshHotbarUi()
        Toast.makeText(this, "${BlockCatalog.nameOf(previous)} ditanggalkan.", Toast.LENGTH_SHORT).show()
    }

    private fun openChestDialog(bx: Int, by: Int, bz: Int) {
        if (!inGame) return
        clearAllMoveInputs()
        surfaceView.cancelActiveTouch()
        chestDialog?.dismiss()
        val slots = worldExtras.getOrCreateChest(bx, by, bz)
        val dlg = ChestDialog(this, slots, inventory, worldExtras, tileBitmaps) {
            refreshHotbarUi()
        }
        chestDialog = dlg
        dlg.show()
    }

    private fun openFurnaceDialog() {
        if (!inGame) return
        clearAllMoveInputs()
        surfaceView.cancelActiveTouch()
        furnaceDialog?.dismiss()
        val dlg = FurnaceDialog(this, inventory, tileBitmaps) {
            refreshHotbarUi()
        }
        furnaceDialog = dlg
        dlg.show()
    }

    private fun handleChestBroken(bx: Int, by: Int, bz: Int) {
        val oldSlots = worldExtras.removeChest(bx, by, bz) ?: return
        if (inventory.isCreative) return
        var recovered = 0
        for (s in oldSlots) {
            if (!s.isEmpty()) {
                if (inventory.addItem(s.blockId, s.count)) {
                    recovered += s.count
                }
            }
        }
        if (recovered > 0) {
            refreshHotbarUi()
            Toast.makeText(this, "Isi peti ($recovered item) dipindahkan ke beg anda.", Toast.LENGTH_SHORT).show()
        }
    }

    private fun openInventoryDialog() {
        if (!inGame) return
        clearAllMoveInputs()
        surfaceView.cancelActiveTouch()
        val dlg = InventoryDialog(
            context = this,
            inventory = inventory,
            tileBitmaps = tileBitmaps,
            getEquippedArmorId = { worldExtras.equippedArmorId },
            onEquipArmor = { equipArmorItem(it) },
            onUnequipArmor = { unequipArmorItem() },
            onInventoryChanged = { refreshHotbarUi() }
        )
        inventoryDialog = dlg
        dlg.show()
    }

    private fun refreshNewWorldCardUi() {
        btnModeCreative.setBackgroundResource(
            if (newWorldCreative) R.drawable.bg_hud_button else R.drawable.bg_hud_button_secondary
        )
        btnModeSurvival.setBackgroundResource(
            if (!newWorldCreative) R.drawable.bg_hud_button else R.drawable.bg_hud_button_secondary
        )
        btnMapHills.setBackgroundResource(
            if (!newWorldFlat) R.drawable.bg_hud_button else R.drawable.bg_hud_button_secondary
        )
        btnMapFlat.setBackgroundResource(
            if (newWorldFlat) R.drawable.bg_hud_button else R.drawable.bg_hud_button_secondary
        )
        tvNewWorldSeed.text = "Seed: $newWorldSeed"
    }

    private fun buildHotbarSlots() {
        quickHotbarContainer.removeAllViews()
        hotbarSlots.clear()

        val density = resources.displayMetrics.density
        val slotPx = (34f * density).toInt()
        val padPx = (3.5f * density).toInt()
        val marginPx = (2f * density).toInt()

        for (i in 0 until InventoryManager.HOTBAR_SIZE) {
            val cell = FrameLayout(this).apply {
                layoutParams = LinearLayout.LayoutParams(slotPx, slotPx).apply {
                    setMargins(marginPx, 0, marginPx, 0)
                }
                setPadding(padPx, padPx, padPx, padPx)
                setOnClickListener {
                    inventory.selectHotbar(i)
                    refreshHotbarUi()
                }
            }
            val iv = ImageView(this).apply {
                scaleType = ImageView.ScaleType.FIT_CENTER
            }
            val badge = TextView(this).apply {
                setTextColor(Color.WHITE)
                textSize = 9f
                setTypeface(null, Typeface.BOLD)
                setShadowLayer(2f, 1f, 1f, Color.BLACK)
            }
            cell.addView(iv, FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT
            ))
            cell.addView(badge, FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT,
                Gravity.BOTTOM or Gravity.END
            ))
            hotbarSlots.add(HotbarSlotHolder(cell, iv, badge))
            quickHotbarContainer.addView(cell)
        }
    }

    private fun refreshHotbarUi() {
        val selId = inventory.selectedBlockId()
        NativeBridge.nativeSetSelectedBlock(selId)
        tvSelectedBlockName.text = inventory.selectedLabel()
        btnPlaceBlock.text = BlockCatalog.actionLabelOf(selId)

        for (i in 0 until InventoryManager.HOTBAR_SIZE) {
            val holder = hotbarSlots[i]
            val stack = inventory.slots[i]
            holder.container.setBackgroundResource(
                if (i == inventory.selectedHotbarIndex) R.drawable.bg_hotbar_slot_selected
                else R.drawable.bg_hotbar_slot
            )
            if (stack.isEmpty()) {
                holder.icon.setImageDrawable(null)
                holder.countBadge.text = ""
            } else {
                val meta = BlockCatalog.get(stack.blockId)
                holder.icon.setImageBitmap(meta?.let { tileBitmaps[it.tileIndex] })
                holder.countBadge.text = if (inventory.isCreative) "" else stack.count.toString()
            }
        }
    }

    private fun syncGameModeHud() {
        btnFlyToggle.visibility = if (inventory.isCreative) View.VISIBLE else View.GONE
        vitalsBarView.visibility = if (inventory.isCreative) View.GONE else View.VISIBLE
        if (inventory.isCreative) {
            damageFlashOverlay.visibility = View.GONE
        }
        syncFlyUi(inventory.isCreative && NativeBridge.nativeIsFlying())
    }

    private fun toggleFlyModeAndRefreshUi() {
        if (!inventory.isCreative) return
        val nowFlying = NativeBridge.nativeToggleFlyMode()
        syncFlyUi(nowFlying)
    }

    private fun syncFlyUi(flying: Boolean) {
        isFlyUiActive = flying
        btnFlyToggle.text = if (flying) "Terbang" else "Jalan"
        btnFlyUp.text = if (flying) "NAIK" else "LOMPAT"
        btnFlyDown.visibility = if (flying) View.VISIBLE else View.GONE
        updateJumpButtonWidth()
        if (!flying && holdDown) {
            holdDown = false
            pushMoveInputToNative()
        }
    }

    private fun currentControlSpec(): ControlSizeSpec = when (currentControlSize) {
        0 -> ControlSizeSpec(116, 42, 18, 56, 46, 46, 134, 140, "Kecil")
        2 -> ControlSizeSpec(156, 54, 26, 72, 58, 58, 178, 172, "Besar")
        else -> ControlSizeSpec(136, 48, 22, 64, 52, 52, 156, 156, "Sederhana")
    }

    private fun updateJumpButtonWidth() {
        val d = resources.displayMetrics.density
        val spec = currentControlSpec()
        val targetW = if (isFlyUiActive) spec.actW else (spec.actW * 2 + 8)
        val lp = btnFlyUp.layoutParams ?: return
        lp.width = (targetW * d).toInt()
        lp.height = (spec.jumpH * d).toInt()
        btnFlyUp.layoutParams = lp
    }

    private fun applyRenderDistance(rd: Int, savePref: Boolean) {
        currentRenderDist = rd.coerceIn(3, 6)
        btnSetRenderDist.text = "Jarak Pandangan: $currentRenderDist Chunk"
        NativeBridge.nativeSetRenderDistance(currentRenderDist)
        if (savePref) saveAppPreferences()
    }

    private fun applySensitivity(level: Int, savePref: Boolean) {
        currentSensLevel = level.coerceIn(0, 2)
        val (sens, label) = when (currentSensLevel) {
            0 -> 0.0028f to "Perlahan"
            2 -> 0.0062f to "Laju"
            else -> 0.0042f to "Sederhana"
        }
        surfaceView.lookSensitivity = sens
        btnSetSensitivity.text = "Sensitiviti Kamera: $label"
        if (savePref) saveAppPreferences()
    }

    private fun applyPeacefulMode(peaceful: Boolean, savePref: Boolean) {
        peacefulMode = peaceful
        btnSetPeaceful.text = if (peaceful) "Mod Aman (Tiada Zombi): Hidup" else "Mod Aman (Zombi Malam): Mati"
        NativeBridge.nativeSetPeacefulMode(peaceful)
        if (savePref) saveAppPreferences()
    }

    private fun applySoundEnabled(enabled: Boolean, savePref: Boolean) {
        soundEnabled = enabled
        soundSfx.enabled = enabled
        btnSetSound.text = if (enabled) "Bunyi Kesan (SFX): Hidup" else "Bunyi Kesan (SFX): Senyap"
        if (savePref) saveAppPreferences()
    }

    private fun applyTargetFps(fps: Int, savePref: Boolean) {
        currentTargetFps = when {
            fps <= 32 -> 30
            fps <= 50 -> 45
            else -> 60
        }
        val label = when (currentTargetFps) {
            30 -> "Had FPS: 30 (Jimat Bateri)"
            45 -> "Had FPS: 45 (Seimbang)"
            else -> "Had FPS: 60 (Lancar)"
        }
        btnSetFpsCap.text = label
        NativeBridge.nativeSetTargetFps(currentTargetFps)
        if (savePref) saveAppPreferences()
    }

    private fun applyCameraMode(mode: Int, savePref: Boolean) {
        currentCameraMode = mode.coerceIn(0, 2)
        NativeBridge.nativeSetCameraMode(currentCameraMode)
        val (hudLabel, setLabel) = when (currentCameraMode) {
            1 -> "3rd" to "Orang Ketiga (Belakang)"
            2 -> "Depan" to "Orang Ketiga (Depan)"
            else -> "1st" to "Orang Pertama (1st)"
        }
        btnCameraMode.text = hudLabel
        btnSetCameraMode.text = "Sudut Kamera: $setLabel"
        if (savePref) saveAppPreferences()
    }

    private fun applyControlStyle(style: Int, savePref: Boolean) {
        currentControlStyle = style.coerceIn(0, 1)
        clearAllMoveInputs()
        val useJoystick = (currentControlStyle == 0)
        virtualJoystickView.visibility = if (useJoystick) View.VISIBLE else View.GONE
        dpadContainer.visibility = if (useJoystick) View.GONE else View.VISIBLE
        btnSetControlStyle.text = if (useJoystick) {
            "Gaya Kawalan: Joystick 360°"
        } else {
            "Gaya Kawalan: D-Pad Leret"
        }
        if (savePref) saveAppPreferences()
    }

    private fun applyTouchWorldEdit(enabled: Boolean, savePref: Boolean) {
        touchWorldEditEnabled = enabled
        surfaceView.touchWorldEditEnabled = enabled
        btnSetTouchWorldEdit.text = if (enabled) {
            "Sentuh Skrin 3D: Kamera + Bina"
        } else {
            "Sentuh Skrin 3D: Kamera Sahaja"
        }
        if (savePref) saveAppPreferences()
    }

    private fun applyControlSize(level: Int, savePref: Boolean) {
        currentControlSize = level.coerceIn(0, 2)
        val d = resources.displayMetrics.density
        fun dp(v: Int): Int = (v * d).toInt()

        val spec = currentControlSpec()

        fun resize(v: View, wDp: Int, hDp: Int) {
            val lp = v.layoutParams ?: return
            lp.width = dp(wDp)
            lp.height = dp(hDp)
            v.layoutParams = lp
        }

        resize(virtualJoystickView, spec.joyDp, spec.joyDp)
        resize(btnMoveForward, spec.dpadDp, spec.dpadDp)
        resize(btnMoveBack, spec.dpadDp, spec.dpadDp)
        resize(btnMoveLeft, spec.dpadDp, spec.dpadDp)
        resize(btnMoveRight, spec.dpadDp, spec.dpadDp)
        resize(dpadCenterGap, spec.gapDp, spec.gapDp)
        resize(btnBreakBlock, spec.actW, spec.actH)
        resize(btnPlaceBlock, spec.actW, spec.actH)
        resize(btnFlyDown, spec.actW, spec.jumpH)
        updateJumpButtonWidth()

        (hotbarBottomBox.layoutParams as? FrameLayout.LayoutParams)?.let { lp ->
            lp.marginStart = dp(spec.marginL)
            lp.marginEnd = dp(spec.marginR)
            hotbarBottomBox.layoutParams = lp
        }

        btnSetControlSize.text = "Saiz Butang: ${spec.label}"
        if (savePref) saveAppPreferences()
    }

    private fun applyDebugHudVisibility(visible: Boolean, savePref: Boolean) {
        showDebugHud = visible
        surfaceView.statsEnabled = visible
        debugStatsPanel.visibility = if (visible) View.VISIBLE else View.GONE
        btnSetDebugHud.text = if (visible) "Paparan Info FPS: Hidup" else "Paparan Info FPS: Sorok"
        if (savePref) saveAppPreferences()
    }

    private fun applyTimeModeUi(mode: Int) {
        val label = when (mode) {
            1 -> "Siang"
            2 -> "Senja"
            3 -> "Malam"
            else -> "Auto"
        }
        btnTimeCycle.text = label
        btnSetTimeMode.text = "Kitaran Masa: $label"
    }

    private fun triggerManualUpdateCheck() {
        ensureNotificationPermissionIfNeeded()
        autoInstallTriggeredForPath = null
        UpdateChecker.checkLatestRelease()
    }

    override fun onTrimMemory(level: Int) {
        super.onTrimMemory(level)
        // Perlindungan RAM agresif khas tablet China Android 8 (1GB-2GB RAM)
        if (level >= ComponentCallbacks2.TRIM_MEMORY_RUNNING_LOW) {
            if (currentRenderDist > 3) {
                applyRenderDistance(3, savePref = false)
            }
            NativeBridge.nativeTrimMemory()
        }
    }

    @Suppress("DEPRECATION")
    override fun onBackPressed() {
        when {
            cardSettings.visibility == View.VISIBLE -> {
                findViewById<Button>(R.id.btnSettingsClose).performClick()
            }
            cardWorldList.visibility == View.VISIBLE -> {
                cardWorldList.visibility = View.GONE
                cardMainMenu.visibility = View.VISIBLE
            }
            cardNewWorld.visibility == View.VISIBLE -> {
                cardNewWorld.visibility = View.GONE
                cardMainMenu.visibility = View.VISIBLE
            }
            pauseOverlay.visibility == View.VISIBLE -> {
                resumeFromPause()
            }
            inGame -> {
                showPauseMenu()
            }
            else -> super.onBackPressed()
        }
    }

    @SuppressLint("ClickableViewAccessibility")
    private fun setupBlockActionButtons() {
        btnBreakBlock.setOnTouchListener { view, event ->
            when (event.actionMasked) {
                MotionEvent.ACTION_DOWN -> {
                    view.parent?.requestDisallowInterceptTouchEvent(true)
                    view.isPressed = true
                    breakButtonHeld = true
                    NativeBridge.nativeBreakTargetBlock()
                    mainHandler.removeCallbacks(breakButtonRepeater)
                    mainHandler.postDelayed(breakButtonRepeater, 280L)
                    true
                }
                MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                    view.isPressed = false
                    breakButtonHeld = false
                    mainHandler.removeCallbacks(breakButtonRepeater)
                    true
                }
                else -> true
            }
        }

        // Sentuhan segera ACTION_DOWN + tahan untuk ulang letak (serasi multi-sentuh)
        btnPlaceBlock.setOnTouchListener { view, event ->
            when (event.actionMasked) {
                MotionEvent.ACTION_DOWN -> {
                    view.parent?.requestDisallowInterceptTouchEvent(true)
                    view.isPressed = true
                    placeButtonHeld = true
                    NativeBridge.nativePlaceTargetBlock()
                    mainHandler.removeCallbacks(placeButtonRepeater)
                    mainHandler.postDelayed(placeButtonRepeater, 280L)
                    true
                }
                MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                    view.isPressed = false
                    placeButtonHeld = false
                    mainHandler.removeCallbacks(placeButtonRepeater)
                    true
                }
                else -> true
            }
        }
    }

    @SuppressLint("ClickableViewAccessibility")
    private fun setupMovementControls() {
        // Gaya 0: Virtual Joystick 360°
        virtualJoystickView.onMoveListener = { fwd, str ->
            joyForward = fwd
            joyStrafe = str
            pushMoveInputToNative()
        }

        // Gaya 1: D-Pad Leret bersepadu (boleh leret jari & jalan serong 8 arah)
        dpadContainer.setOnTouchListener { view, event ->
            when (event.actionMasked) {
                MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                    if (dpadPointerId == MotionEvent.INVALID_POINTER_ID) {
                        val idx = event.actionIndex
                        dpadPointerId = event.getPointerId(idx)
                        view.parent?.requestDisallowInterceptTouchEvent(true)
                        updateSlideDpadFromPointer(view, event.getX(idx), event.getY(idx))
                    }
                    true
                }
                MotionEvent.ACTION_MOVE -> {
                    if (dpadPointerId != MotionEvent.INVALID_POINTER_ID) {
                        val idx = event.findPointerIndex(dpadPointerId)
                        if (idx != -1) {
                            updateSlideDpadFromPointer(view, event.getX(idx), event.getY(idx))
                        }
                    }
                    true
                }
                MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> {
                    val idx = event.actionIndex
                    if (event.getPointerId(idx) == dpadPointerId) {
                        resetSlideDpad()
                    }
                    true
                }
                MotionEvent.ACTION_CANCEL -> {
                    resetSlideDpad()
                    true
                }
                else -> true
            }
        }

        bindHoldButton(btnFlyDown) { holdDown = it }

        btnFlyUp.setOnTouchListener { view, event ->
            when (event.actionMasked) {
                MotionEvent.ACTION_DOWN -> {
                    view.parent?.requestDisallowInterceptTouchEvent(true)
                    view.isPressed = true
                    if (inventory.isCreative) {
                        val now = SystemClock.uptimeMillis()
                        if (now - lastJumpTapMs <= 300L) {
                            lastJumpTapMs = 0L
                            toggleFlyModeAndRefreshUi()
                        } else {
                            lastJumpTapMs = now
                        }
                    }
                    holdUp = true
                    pushMoveInputToNative()
                    true
                }
                MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                    view.isPressed = false
                    holdUp = false
                    pushMoveInputToNative()
                    true
                }
                else -> true
            }
        }
    }

    private fun updateSlideDpadFromPointer(container: View, x: Float, y: Float) {
        val cx = container.width * 0.5f
        val cy = container.height * 0.5f
        val dx = x - cx
        val dy = y - cy
        val dist = hypot(dx.toDouble(), dy.toDouble()).toFloat()
        val deadzone = min(container.width, container.height) * 0.12f

        if (dist < deadzone) {
            setDpadDirections(fwd = false, back = false, left = false, right = false)
            return
        }

        // 0°=kanan, 90°=depan, 180°/-180°=kiri, -90°=belakang (sektor 8 arah)
        val angleDeg = Math.toDegrees(atan2((-dy).toDouble(), dx.toDouble()))
        val fwd = angleDeg in 22.5..157.5
        val back = angleDeg in -157.5..-22.5
        val right = angleDeg in -67.5..67.5
        val left = angleDeg >= 112.5 || angleDeg <= -112.5
        setDpadDirections(fwd = fwd, back = back, left = left, right = right)
    }

    private fun setDpadDirections(fwd: Boolean, back: Boolean, left: Boolean, right: Boolean) {
        val changed = (holdForward != fwd || holdBack != back || holdLeft != left || holdRight != right)
        holdForward = fwd
        holdBack = back
        holdLeft = left
        holdRight = right

        btnMoveForward.isPressed = fwd
        btnMoveBack.isPressed = back
        btnMoveLeft.isPressed = left
        btnMoveRight.isPressed = right

        if (changed) {
            pushMoveInputToNative()
        }
    }

    private fun resetSlideDpad() {
        dpadPointerId = MotionEvent.INVALID_POINTER_ID
        setDpadDirections(fwd = false, back = false, left = false, right = false)
    }

    @SuppressLint("ClickableViewAccessibility")
    private fun bindHoldButton(button: View, onStateChange: (Boolean) -> Unit) {
        button.setOnTouchListener { view, event ->
            when (event.actionMasked) {
                MotionEvent.ACTION_DOWN -> {
                    view.parent?.requestDisallowInterceptTouchEvent(true)
                    view.isPressed = true
                    onStateChange(true)
                    pushMoveInputToNative()
                    true
                }
                MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                    view.isPressed = false
                    onStateChange(false)
                    pushMoveInputToNative()
                    true
                }
                else -> true
            }
        }
    }

    private fun pushMoveInputToNative() {
        val forward: Float
        val strafe: Float
        if (currentControlStyle == 0) {
            forward = joyForward
            strafe = joyStrafe
        } else {
            var f = (if (holdForward) 1f else 0f) - (if (holdBack) 1f else 0f)
            var s = (if (holdRight) 1f else 0f) - (if (holdLeft) 1f else 0f)
            if (f != 0f && s != 0f) {
                f *= 0.70710677f
                s *= 0.70710677f
            }
            forward = f
            strafe = s
        }
        val vertical = (if (holdUp) 1f else 0f) - (if (holdDown) 1f else 0f)
        NativeBridge.nativeSetMoveInput(forward, strafe, vertical)
    }

    private fun clearAllMoveInputs() {
        joyForward = 0f
        joyStrafe = 0f
        virtualJoystickView.reset()
        dpadPointerId = MotionEvent.INVALID_POINTER_ID
        holdForward = false
        holdBack = false
        holdLeft = false
        holdRight = false
        btnMoveForward.isPressed = false
        btnMoveBack.isPressed = false
        btnMoveLeft.isPressed = false
        btnMoveRight.isPressed = false
        holdUp = false
        holdDown = false
        btnFlyUp.isPressed = false
        btnFlyDown.isPressed = false
        btnBreakBlock.isPressed = false
        btnPlaceBlock.isPressed = false
        breakButtonHeld = false
        placeButtonHeld = false
        mainHandler.removeCallbacks(breakButtonRepeater)
        mainHandler.removeCallbacks(placeButtonRepeater)
        NativeBridge.nativeSetMoveInput(0f, 0f, 0f)
    }

    override fun onStart() {
        super.onStart()
        UpdateBus.subscribe(updateListener)
    }

    override fun onStop() {
        UpdateBus.unsubscribe(updateListener)
        super.onStop()
    }

    override fun onResume() {
        super.onResume()
        enableImmersiveMode()
        surfaceView.onResume()
        soundSfx.resumeAll()
        if (inGame) {
            mainHandler.removeCallbacks(periodicAutoSave)
            mainHandler.postDelayed(periodicAutoSave, 60_000L)
        }

        if (awaitingInstallPermission) {
            awaitingInstallPermission = false
            val file = pendingAutoInstallFile
            if (file != null && file.exists() && ApkInstaller.canInstallPackages(this)) {
                pendingAutoInstallFile = null
                triggerSafeApkInstall(file)
            }
        }
    }

    override fun onPause() {
        mainHandler.removeCallbacks(periodicAutoSave)
        clearAllMoveInputs()
        // Auto-simpan segera sebelum Android 8 sempat menghentikan proses latar belakang
        if (inGame && worldLoadedInNative) {
            saveActiveWorld(showToast = false)
        }
        soundSfx.pauseAll()
        surfaceView.onPause()
        super.onPause()
    }

    override fun onDestroy() {
        inventoryDialog?.dismiss()
        chestDialog?.dismiss()
        furnaceDialog?.dismiss()
        soundSfx.release()
        if (isFinishing) {
            if (inGame && worldLoadedInNative) {
                saveActiveWorld(showToast = false)
            }
            NativeBridge.nativeOnDestroy()
        }
        super.onDestroy()
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) {
            enableImmersiveMode()
        }
    }

    private fun renderUpdateState(state: UpdateState) {
        when (state) {
            is UpdateState.Idle -> {
                updateStatusCard.visibility = View.GONE
            }
            is UpdateState.Checking -> {
                updateStatusCard.visibility = View.VISIBLE
                tvUpdateStatus.text = "Menyemak versi baharu di GitHub..."
                progressUpdate.visibility = View.VISIBLE
                progressUpdate.isIndeterminate = true
                btnUpdateAction.visibility = View.GONE
                btnUpdateCancel.visibility = View.GONE
            }
            is UpdateState.UpToDate -> {
                updateStatusCard.visibility = View.VISIBLE
                tvUpdateStatus.text = "Versi v${state.currentVersion} sudah paling terkini."
                progressUpdate.visibility = View.GONE
                btnUpdateAction.visibility = View.GONE
                btnUpdateCancel.visibility = View.VISIBLE
                btnUpdateCancel.text = "Tutup"
            }
            is UpdateState.Available -> {
                updateStatusCard.visibility = View.VISIBLE
                val sizeLabel = if (state.release.fileSizeBytes > 0L) {
                    " (${UpdateDownloadService.formatBytes(state.release.fileSizeBytes)})"
                } else {
                    ""
                }
                tvUpdateStatus.text = "Versi baharu v${state.release.versionName} tersedia$sizeLabel."
                progressUpdate.visibility = View.GONE
                btnUpdateAction.visibility = View.VISIBLE
                btnUpdateAction.text = "Muat Turun"
                btnUpdateCancel.visibility = View.VISIBLE
                btnUpdateCancel.text = "Tutup"
            }
            is UpdateState.Downloading -> {
                updateStatusCard.visibility = View.VISIBLE
                val totalTxt = if (state.totalBytes > 0L) {
                    " / ${UpdateDownloadService.formatBytes(state.totalBytes)}"
                } else {
                    ""
                }
                tvUpdateStatus.text =
                    "Memuat turun v${state.versionName}: ${state.percent}% (${UpdateDownloadService.formatBytes(state.downloadedBytes)}$totalTxt)"
                progressUpdate.visibility = View.VISIBLE
                progressUpdate.isIndeterminate = state.totalBytes <= 0L
                progressUpdate.progress = state.percent
                btnUpdateAction.visibility = View.GONE
                btnUpdateCancel.visibility = View.VISIBLE
                btnUpdateCancel.text = "Batal"
            }
            is UpdateState.ReadyToInstall -> {
                updateStatusCard.visibility = View.VISIBLE
                tvUpdateStatus.text = "Muat turun v${state.versionName} selesai. Memulakan pemasangan..."
                progressUpdate.visibility = View.GONE
                btnUpdateAction.visibility = View.VISIBLE
                btnUpdateAction.text = getString(R.string.btn_install_now)
                btnUpdateCancel.visibility = View.VISIBLE
                btnUpdateCancel.text = "Tutup"

                if (autoInstallTriggeredForPath != state.apkFile.absolutePath) {
                    autoInstallTriggeredForPath = state.apkFile.absolutePath
                    triggerSafeApkInstall(state.apkFile)
                }
            }
            is UpdateState.Error -> {
                updateStatusCard.visibility = View.VISIBLE
                tvUpdateStatus.text = state.message
                progressUpdate.visibility = View.GONE
                btnUpdateAction.visibility = View.GONE
                btnUpdateCancel.visibility = View.VISIBLE
                btnUpdateCancel.text = "Tutup"
            }
        }
    }

    private fun triggerSafeApkInstall(apkFile: File) {
        if (!ApkInstaller.canInstallPackages(this)) {
            pendingAutoInstallFile = apkFile
            awaitingInstallPermission = true
            tvUpdateStatus.text = "Benarkan 'Pasang aplikasi tidak diketahui' untuk KraftMini, kemudian kembali."
            soundSfx.pauseAll()
        surfaceView.onPause()
            mainHandler.postDelayed({
                ApkInstaller.openInstallPermissionSettings(this)
            }, 150L)
            return
        }

        if (inGame && worldLoadedInNative) {
            saveActiveWorld(showToast = false)
        }
        soundSfx.pauseAll()
        surfaceView.onPause()
        mainHandler.postDelayed({
            val result = ApkInstaller.launchInstaller(this, apkFile)
            if (result != ApkInstaller.LaunchResult.LAUNCHED) {
                tvUpdateStatus.text = "Gagal buka pemasang APK ($result). Cuba tekan Pasang Sekarang."
                surfaceView.onResume()
        soundSfx.resumeAll()
            }
        }, 150L)
    }

    private fun ensureNotificationPermissionIfNeeded() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            val granted = ContextCompat.checkSelfPermission(
                this,
                Manifest.permission.POST_NOTIFICATIONS
            ) == PackageManager.PERMISSION_GRANTED
            if (!granted) {
                ActivityCompat.requestPermissions(
                    this,
                    arrayOf(Manifest.permission.POST_NOTIFICATIONS),
                    REQ_NOTIF_PERMISSION
                )
            }
        }
    }

    @Suppress("DEPRECATION")
    private fun enableImmersiveMode() {
        window.decorView.systemUiVisibility = (
            View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                or View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                or View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                or View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                or View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                or View.SYSTEM_UI_FLAG_FULLSCREEN
            )
    }

    companion object {
        private const val REQ_NOTIF_PERMISSION = 4001
        private const val PREFS_NAME = "kraftmini_prefs"
        private const val KEY_RD = "render_distance"
        private const val KEY_SENS = "look_sensitivity"
        private const val KEY_DEBUG_HUD = "show_debug_hud"
        private const val KEY_PEACEFUL = "peaceful_mode"
        private const val KEY_SOUND = "sound_enabled"
        private const val KEY_FPS_CAP = "target_fps"
        private const val KEY_CTRL_SIZE = "control_size"
        private const val KEY_CAM_MODE = "camera_mode"
        private const val KEY_CTRL_STYLE = "control_style"
        private const val KEY_TOUCH_WORLD_EDIT = "touch_world_edit"
    }
}
