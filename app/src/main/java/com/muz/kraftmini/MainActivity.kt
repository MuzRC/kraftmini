package com.muz.kraftmini

import android.Manifest
import android.annotation.SuppressLint
import android.content.ComponentCallbacks2
import android.content.pm.PackageManager
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.MotionEvent
import android.view.View
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.TextView
import androidx.appcompat.app.AppCompatActivity
import androidx.core.app.ActivityCompat
import androidx.core.content.ContextCompat
import com.muz.kraftmini.updater.ApkInstaller
import com.muz.kraftmini.updater.ReleaseInfo
import com.muz.kraftmini.updater.UpdateBus
import com.muz.kraftmini.updater.UpdateChecker
import com.muz.kraftmini.updater.UpdateDownloadService
import com.muz.kraftmini.updater.UpdateState
import java.io.File
import java.util.Locale

class MainActivity : AppCompatActivity() {

    private lateinit var surfaceView: VoxelSurfaceView
    private lateinit var tvTitleVersion: TextView
    private lateinit var tvFps: TextView
    private lateinit var tvWorldStats: TextView
    private lateinit var tvDeviceInfo: TextView

    private lateinit var btnRenderDist: Button
    private lateinit var btnResetCamera: Button
    private lateinit var btnCheckUpdate: Button
    private lateinit var updateStatusCard: LinearLayout
    private lateinit var tvUpdateStatus: TextView
    private lateinit var progressUpdate: ProgressBar
    private lateinit var btnUpdateAction: Button
    private lateinit var btnUpdateCancel: Button

    // Status kawalan sentuh D-Pad & terbang
    private var holdForward = false
    private var holdBack = false
    private var holdLeft = false
    private var holdRight = false
    private var holdUp = false
    private var holdDown = false
    private var currentRenderDist = 4

    private val mainHandler = Handler(Looper.getMainLooper())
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

        surfaceView = findViewById(R.id.voxelSurfaceView)
        tvTitleVersion = findViewById(R.id.tvTitleVersion)
        tvFps = findViewById(R.id.tvFps)
        tvWorldStats = findViewById(R.id.tvWorldStats)
        tvDeviceInfo = findViewById(R.id.tvDeviceInfo)

        btnRenderDist = findViewById(R.id.btnRenderDist)
        btnResetCamera = findViewById(R.id.btnResetCamera)
        btnCheckUpdate = findViewById(R.id.btnCheckUpdate)
        updateStatusCard = findViewById(R.id.updateStatusCard)
        tvUpdateStatus = findViewById(R.id.tvUpdateStatus)
        progressUpdate = findViewById(R.id.progressUpdate)
        btnUpdateAction = findViewById(R.id.btnUpdateAction)
        btnUpdateCancel = findViewById(R.id.btnUpdateCancel)

        val primaryAbi = Build.SUPPORTED_ABIS.firstOrNull() ?: "unknown"
        tvTitleVersion.text = "KraftMini v${BuildConfig.VERSION_NAME} (ABI: $primaryAbi)"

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

        setupMovementControls()
        updateRenderDistanceUi(currentRenderDist)

        btnRenderDist.setOnClickListener {
            val nextRd = if (currentRenderDist >= 6) 3 else currentRenderDist + 1
            applyRenderDistance(nextRd)
        }

        btnResetCamera.setOnClickListener {
            NativeBridge.nativeResetCamera()
        }

        btnCheckUpdate.setOnClickListener {
            ensureNotificationPermissionIfNeeded()
            autoInstallTriggeredForPath = null
            UpdateChecker.checkLatestRelease()
        }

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

    private fun applyRenderDistance(rd: Int) {
        currentRenderDist = rd.coerceIn(3, 6)
        updateRenderDistanceUi(currentRenderDist)
        NativeBridge.nativeSetRenderDistance(currentRenderDist)
    }

    private fun updateRenderDistanceUi(rd: Int) {
        btnRenderDist.text = "RD: $rd"
    }

    override fun onTrimMemory(level: Int) {
        super.onTrimMemory(level)
        // Perlindungan RAM automatik untuk tablet China Android 8 (1GB-2GB RAM)
        if (level >= ComponentCallbacks2.TRIM_MEMORY_RUNNING_LOW && currentRenderDist > 3) {
            applyRenderDistance(3)
        }
    }

    @SuppressLint("ClickableViewAccessibility")
    private fun setupMovementControls() {
        bindHoldButton(findViewById(R.id.btnMoveForward)) { holdForward = it }
        bindHoldButton(findViewById(R.id.btnMoveBack)) { holdBack = it }
        bindHoldButton(findViewById(R.id.btnMoveLeft)) { holdLeft = it }
        bindHoldButton(findViewById(R.id.btnMoveRight)) { holdRight = it }
        bindHoldButton(findViewById(R.id.btnFlyUp)) { holdUp = it }
        bindHoldButton(findViewById(R.id.btnFlyDown)) { holdDown = it }
    }

    @SuppressLint("ClickableViewAccessibility")
    private fun bindHoldButton(button: View, onStateChange: (Boolean) -> Unit) {
        button.setOnTouchListener { view, event ->
            when (event.actionMasked) {
                MotionEvent.ACTION_DOWN -> {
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
        val forward = (if (holdForward) 1f else 0f) - (if (holdBack) 1f else 0f)
        val strafe = (if (holdRight) 1f else 0f) - (if (holdLeft) 1f else 0f)
        val vertical = (if (holdUp) 1f else 0f) - (if (holdDown) 1f else 0f)
        NativeBridge.nativeSetMoveInput(forward, strafe, vertical)
    }

    private fun clearAllMoveInputs() {
        holdForward = false
        holdBack = false
        holdLeft = false
        holdRight = false
        holdUp = false
        holdDown = false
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
        clearAllMoveInputs()
        surfaceView.onPause()
        super.onPause()
    }

    override fun onDestroy() {
        if (isFinishing) {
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
                btnCheckUpdate.isEnabled = true
            }
            is UpdateState.Checking -> {
                updateStatusCard.visibility = View.VISIBLE
                btnCheckUpdate.isEnabled = false
                tvUpdateStatus.text = "Menyemak versi baharu di GitHub..."
                progressUpdate.visibility = View.VISIBLE
                progressUpdate.isIndeterminate = true
                btnUpdateAction.visibility = View.GONE
                btnUpdateCancel.visibility = View.GONE
            }
            is UpdateState.UpToDate -> {
                updateStatusCard.visibility = View.VISIBLE
                btnCheckUpdate.isEnabled = true
                tvUpdateStatus.text = "Versi v${state.currentVersion} sudah paling terkini."
                progressUpdate.visibility = View.GONE
                btnUpdateAction.visibility = View.GONE
                btnUpdateCancel.visibility = View.VISIBLE
                btnUpdateCancel.text = "Tutup"
            }
            is UpdateState.Available -> {
                updateStatusCard.visibility = View.VISIBLE
                btnCheckUpdate.isEnabled = true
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
                btnCheckUpdate.isEnabled = false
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
                btnCheckUpdate.isEnabled = true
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
                btnCheckUpdate.isEnabled = true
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
            surfaceView.onPause()
            mainHandler.postDelayed({
                ApkInstaller.openInstallPermissionSettings(this)
            }, 150L)
            return
        }

        surfaceView.onPause()
        mainHandler.postDelayed({
            val result = ApkInstaller.launchInstaller(this, apkFile)
            if (result != ApkInstaller.LaunchResult.LAUNCHED) {
                tvUpdateStatus.text = "Gagal buka pemasang APK ($result). Cuba tekan Pasang Sekarang."
                surfaceView.onResume()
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
    }
}
