package com.muz.kraftmini.updater

import com.muz.kraftmini.BuildConfig
import org.json.JSONObject
import java.io.BufferedReader
import java.io.InputStreamReader
import java.net.HttpURLConnection
import java.net.URL
import java.util.concurrent.Executors

object UpdateChecker {
    private const val REPO_OWNER = "MuzRC"
    private const val REPO_NAME = "kraftmini"
    private const val LATEST_RELEASE_API =
        "https://api.github.com/repos/$REPO_OWNER/$REPO_NAME/releases/latest"

    private val executor = Executors.newSingleThreadExecutor()

    fun checkLatestRelease() {
        UpdateBus.publish(UpdateState.Checking)
        executor.execute {
            var conn: HttpURLConnection? = null
            try {
                val url = URL(LATEST_RELEASE_API)
                conn = (url.openConnection() as HttpURLConnection).apply {
                    requestMethod = "GET"
                    connectTimeout = 10_000
                    readTimeout = 15_000
                    setRequestProperty("Accept", "application/vnd.github+json")
                    setRequestProperty("User-Agent", "KraftMini-Android/${BuildConfig.VERSION_NAME}")
                }

                val code = conn.responseCode
                if (code == HttpURLConnection.HTTP_NOT_FOUND) {
                    UpdateBus.publish(UpdateState.Error("Belum ada keluaran (Release) di GitHub."))
                    return@execute
                }
                if (code !in 200..299) {
                    UpdateBus.publish(UpdateState.Error("Ralat pelayan GitHub (kod $code)."))
                    return@execute
                }

                val body = BufferedReader(InputStreamReader(conn.inputStream)).use { it.readText() }
                val json = JSONObject(body)
                val tagName = json.optString("tag_name", "").trim()
                val cleanRemoteVersion = tagName.removePrefix("v").removePrefix("V")
                val notes = json.optString("body", "")

                val assets = json.optJSONArray("assets")
                var apkUrl = ""
                var apkName = ""
                var apkSize = -1L

                if (assets != null) {
                    for (i in 0 until assets.length()) {
                        val asset = assets.getJSONObject(i)
                        val name = asset.optString("name", "")
                        if (name.endsWith(".apk", ignoreCase = true)) {
                            apkName = name
                            apkUrl = asset.optString("browser_download_url", "")
                            apkSize = asset.optLong("size", -1L)
                            break
                        }
                    }
                }

                if (apkUrl.isBlank()) {
                    UpdateBus.publish(UpdateState.Error("Fail APK tidak dijumpai pada keluaran $tagName."))
                    return@execute
                }

                val currentVersion = BuildConfig.VERSION_NAME
                if (isNewerVersion(cleanRemoteVersion, currentVersion)) {
                    UpdateBus.publish(
                        UpdateState.Available(
                            ReleaseInfo(
                                tagName = tagName,
                                versionName = cleanRemoteVersion,
                                apkName = apkName,
                                downloadUrl = apkUrl,
                                fileSizeBytes = apkSize,
                                releaseNotes = notes
                            )
                        )
                    )
                } else {
                    UpdateBus.publish(UpdateState.UpToDate(currentVersion))
                }
            } catch (e: Exception) {
                UpdateBus.publish(
                    UpdateState.Error("Gagal semak kemas kini: ${e.localizedMessage ?: "Tiada internet"}")
                )
            } finally {
                conn?.disconnect()
            }
        }
    }

    internal fun isNewerVersion(remote: String, local: String): Boolean {
        val rParts = remote.split(".").map { it.filter(Char::isDigit).toIntOrNull() ?: 0 }
        val lParts = local.split(".").map { it.filter(Char::isDigit).toIntOrNull() ?: 0 }
        val maxLen = maxOf(rParts.size, lParts.size)
        for (i in 0 until maxLen) {
            val r = rParts.getOrElse(i) { 0 }
            val l = lParts.getOrElse(i) { 0 }
            if (r != l) return r > l
        }
        return false
    }
}
