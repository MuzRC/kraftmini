package com.muz.kraftmini.updater

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.os.Build
import android.os.IBinder
import android.os.PowerManager
import androidx.core.app.NotificationCompat
import java.io.BufferedInputStream
import java.io.File
import java.io.FileOutputStream
import java.net.HttpURLConnection
import java.net.URL
import java.util.concurrent.atomic.AtomicBoolean

class UpdateDownloadService : Service() {

    private val isCancelled = AtomicBoolean(false)
    private var workerThread: Thread? = null
    private var wakeLock: PowerManager.WakeLock? = null

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        when (intent?.action) {
            ACTION_CANCEL -> {
                isCancelled.set(true)
                UpdateBus.publish(UpdateState.Idle)
                stopForegroundCompat()
                stopSelf()
                return START_NOT_STICKY
            }
            ACTION_DOWNLOAD -> {
                val url = intent.getStringExtra(EXTRA_URL).orEmpty()
                val version = intent.getStringExtra(EXTRA_VERSION).orEmpty()
                val expectedSize = intent.getLongExtra(EXTRA_SIZE, -1L)
                if (url.isBlank()) {
                    stopSelf()
                    return START_NOT_STICKY
                }
                startForegroundDownload(url, version, expectedSize)
            }
        }
        return START_NOT_STICKY
    }

    private fun startForegroundDownload(url: String, version: String, expectedSize: Long) {
        if (workerThread?.isAlive == true) return

        isCancelled.set(false)
        ensureNotificationChannel()
        val initialNotification = buildProgressNotification(
            title = "Memuat turun KraftMini v$version",
            text = "Menyambung ke pelayan...",
            percent = 0,
            indeterminate = true
        )
        startForegroundCompat(initialNotification)
        acquireWakeLock()

        workerThread = Thread {
            downloadApk(url, version, expectedSize)
        }.apply {
            name = "KraftMini-UpdateDownload"
            start()
        }
    }

    private fun downloadApk(urlStr: String, version: String, expectedSize: Long) {
        val updatesDir = File(getExternalFilesDir(null) ?: cacheDir, "updates").apply { mkdirs() }
        val partFile = File(updatesDir, "KraftMini-v$version.apk.part")
        val finalFile = File(updatesDir, "KraftMini-v$version.apk")

        var conn: HttpURLConnection? = null
        try {
            if (partFile.exists()) partFile.delete()
            if (finalFile.exists()) finalFile.delete()

            // Ikut redirect GitHub Releases secara eksplisit untuk kestabilan Android 8
            conn = openFollowingRedirects(urlStr)
            val statusCode = conn.responseCode
            if (statusCode !in 200..299) {
                throw IllegalStateException("Pelayan memulangkan kod $statusCode")
            }

            val contentLength = conn.contentLengthLong.takeIf { it > 0L } ?: expectedSize
            var downloaded = 0L
            var lastUiPercent = -1
            var lastUpdateMs = 0L

            BufferedInputStream(conn.inputStream, 16 * 1024).use { input ->
                FileOutputStream(partFile).use { output ->
                    val buffer = ByteArray(16 * 1024)
                    while (true) {
                        if (isCancelled.get()) {
                            partFile.delete()
                            return
                        }
                        val read = input.read(buffer)
                        if (read == -1) break
                        output.write(buffer, 0, read)
                        downloaded += read

                        val now = System.currentTimeMillis()
                        val percent = if (contentLength > 0L) {
                            ((downloaded * 100L) / contentLength).toInt().coerceIn(0, 100)
                        } else {
                            0
                        }

                        if (percent != lastUiPercent || (now - lastUpdateMs) >= 350L) {
                            lastUiPercent = percent
                            lastUpdateMs = now
                            UpdateBus.publish(
                                UpdateState.Downloading(
                                    versionName = version,
                                    percent = percent,
                                    downloadedBytes = downloaded,
                                    totalBytes = contentLength
                                )
                            )
                            val sizeText = formatBytes(downloaded) +
                                if (contentLength > 0L) " / ${formatBytes(contentLength)}" else ""
                            notifyProgress(
                                buildProgressNotification(
                                    title = "Memuat turun KraftMini v$version",
                                    text = "$percent% ($sizeText)",
                                    percent = percent,
                                    indeterminate = contentLength <= 0L
                                )
                            )
                        }
                    }
                    output.flush()
                }
            }

            if (isCancelled.get()) {
                partFile.delete()
                return
            }

            if (!partFile.renameTo(finalFile)) {
                partFile.copyTo(finalFile, overwrite = true)
                partFile.delete()
            }

            showReadyNotification(version, finalFile)
            UpdateBus.publish(UpdateState.ReadyToInstall(version, finalFile))
        } catch (e: Exception) {
            partFile.delete()
            if (!isCancelled.get()) {
                UpdateBus.publish(
                    UpdateState.Error("Muat turun gagal: ${e.localizedMessage ?: "Ralat rangkaian"}")
                )
            }
        } finally {
            conn?.disconnect()
            releaseWakeLock()
            stopForegroundCompat()
            stopSelf()
        }
    }

    private fun openFollowingRedirects(initialUrl: String): HttpURLConnection {
        var currentUrl = initialUrl
        var redirects = 0
        while (redirects < 6) {
            val conn = (URL(currentUrl).openConnection() as HttpURLConnection).apply {
                instanceFollowRedirects = false
                connectTimeout = 15_000
                readTimeout = 30_000
                setRequestProperty("User-Agent", "KraftMini-Updater")
            }
            val code = conn.responseCode
            if (code == HttpURLConnection.HTTP_MOVED_PERM ||
                code == HttpURLConnection.HTTP_MOVED_TEMP ||
                code == HttpURLConnection.HTTP_SEE_OTHER ||
                code == 307 || code == 308
            ) {
                val location = conn.getHeaderField("Location")
                conn.disconnect()
                if (location.isNullOrBlank()) {
                    throw IllegalStateException("Redirect kosong dari pelayan")
                }
                currentUrl = location
                redirects++
            } else {
                return conn
            }
        }
        throw IllegalStateException("Terlalu banyak redirect")
    }

    private fun ensureNotificationChannel() {
        val manager = getSystemService(Context.NOTIFICATION_SERVICE) as NotificationManager
        if (manager.getNotificationChannel(CHANNEL_ID) == null) {
            val channel = NotificationChannel(
                CHANNEL_ID,
                "Kemas Kini KraftMini",
                NotificationManager.IMPORTANCE_LOW
            ).apply {
                description = "Paparan kemajuan muat turun APK KraftMini di latar belakang"
                setShowBadge(false)
            }
            manager.createNotificationChannel(channel)
        }
    }

    private fun buildProgressNotification(
        title: String,
        text: String,
        percent: Int,
        indeterminate: Boolean
    ): Notification {
        return NotificationCompat.Builder(this, CHANNEL_ID)
            .setSmallIcon(android.R.drawable.stat_sys_download)
            .setContentTitle(title)
            .setContentText(text)
            .setOnlyAlertOnce(true)
            .setOngoing(true)
            .setProgress(100, percent, indeterminate)
            .build()
    }

    private fun notifyProgress(notification: Notification) {
        val manager = getSystemService(Context.NOTIFICATION_SERVICE) as NotificationManager
        manager.notify(NOTIFICATION_ID, notification)
    }

    private fun showReadyNotification(version: String, apkFile: File) {
        val manager = getSystemService(Context.NOTIFICATION_SERVICE) as NotificationManager
        val installIntent = ApkInstaller.buildInstallIntent(this, apkFile)
        val piFlags = PendingIntent.FLAG_UPDATE_CURRENT or
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M) PendingIntent.FLAG_IMMUTABLE else 0
        val pendingIntent = PendingIntent.getActivity(this, 1002, installIntent, piFlags)

        val readyNotification = NotificationCompat.Builder(this, CHANNEL_ID)
            .setSmallIcon(android.R.drawable.stat_sys_download_done)
            .setContentTitle("KraftMini v$version sedia dipasang")
            .setContentText("Ketuk untuk pasang kemas kini sekarang.")
            .setAutoCancel(true)
            .setContentIntent(pendingIntent)
            .build()
        manager.notify(READY_NOTIFICATION_ID, readyNotification)
    }

    private fun startForegroundCompat(notification: Notification) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            startForeground(
                NOTIFICATION_ID,
                notification,
                ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC
            )
        } else {
            startForeground(NOTIFICATION_ID, notification)
        }
    }

    private fun stopForegroundCompat() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.N) {
            stopForeground(STOP_FOREGROUND_REMOVE)
        } else {
            @Suppress("DEPRECATION")
            stopForeground(true)
        }
    }

    private fun acquireWakeLock() {
        val pm = getSystemService(Context.POWER_SERVICE) as PowerManager
        wakeLock = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "KraftMini:UpdateDownload").apply {
            setReferenceCounted(false)
            acquire(15 * 60 * 1000L)
        }
    }

    private fun releaseWakeLock() {
        wakeLock?.let {
            if (it.isHeld) it.release()
        }
        wakeLock = null
    }

    override fun onDestroy() {
        isCancelled.set(true)
        releaseWakeLock()
        super.onDestroy()
    }

    companion object {
        private const val CHANNEL_ID = "kraftmini_updates"
        private const val NOTIFICATION_ID = 7001
        private const val READY_NOTIFICATION_ID = 7002

        const val ACTION_DOWNLOAD = "com.muz.kraftmini.action.DOWNLOAD_UPDATE"
        const val ACTION_CANCEL = "com.muz.kraftmini.action.CANCEL_UPDATE"
        const val EXTRA_URL = "extra_url"
        const val EXTRA_VERSION = "extra_version"
        const val EXTRA_SIZE = "extra_size"

        fun startDownload(context: Context, release: ReleaseInfo) {
            val intent = Intent(context, UpdateDownloadService::class.java).apply {
                action = ACTION_DOWNLOAD
                putExtra(EXTRA_URL, release.downloadUrl)
                putExtra(EXTRA_VERSION, release.versionName)
                putExtra(EXTRA_SIZE, release.fileSizeBytes)
            }
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                context.startForegroundService(intent)
            } else {
                context.startService(intent)
            }
        }

        fun cancelDownload(context: Context) {
            val intent = Intent(context, UpdateDownloadService::class.java).apply {
                action = ACTION_CANCEL
            }
            context.startService(intent)
        }

        fun formatBytes(bytes: Long): String {
            if (bytes < 1024L) return "$bytes B"
            val kb = bytes / 1024.0
            if (kb < 1024.0) return String.format("%.1f KB", kb)
            return String.format("%.2f MB", kb / 1024.0)
        }
    }
}
