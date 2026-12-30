package com.muz.kraftmini.updater

import java.io.File

data class ReleaseInfo(
    val tagName: String,
    val versionName: String,
    val apkName: String,
    val downloadUrl: String,
    val fileSizeBytes: Long,
    val releaseNotes: String
)

sealed class UpdateState {
    object Idle : UpdateState()
    object Checking : UpdateState()
    data class UpToDate(val currentVersion: String) : UpdateState()
    data class Available(val release: ReleaseInfo) : UpdateState()
    data class Downloading(
        val versionName: String,
        val percent: Int,
        val downloadedBytes: Long,
        val totalBytes: Long
    ) : UpdateState()
    data class ReadyToInstall(val versionName: String, val apkFile: File) : UpdateState()
    data class Error(val message: String) : UpdateState()
}
