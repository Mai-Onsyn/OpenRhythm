package mai_onsyn.open_rhythm.natives

import co.touchlab.kermit.Logger
import mai_onsyn.open_rhythm.bridge.Platform
import mai_onsyn.open_rhythm.bridge.PlatformInfos
import java.io.File

object JNIStatus {
    var loaded = false
        private set

    private var loadError: Throwable? = null

    init {
        loaded = true

        if (PlatformInfos.platform == Platform.Android) {
            if (!loadForRelease()) {
                loaded = false
            }
        } else {
            Logger.i { "Loading libraries for release." }
            if (!loadForRelease()) {
                Logger.i { "Failed to load jni library in release environment, trying development" }
                if (!loadForDev()) {
                    loaded = false
                }
            }
        }

        if (loaded) {
            Logger.i { "Native JNI library loaded" }
        } else {
            Logger.w(loadError) { "Could not load native library, use universal methods instead." }
        }
    }

    private fun loadForDev(): Boolean {
        val dir = when (PlatformInfos.platform) {
            Platform.Windows -> "windows-x64"
            Platform.Linux -> "linux-x64"
            Platform.macOS -> "macos-x86"
            else -> "UNKNOWN"
        }
        try {
            System.loadLibrary("../jni/binaries/$dir/xsynth")
            System.loadLibrary("../jni/binaries/$dir/open_rhythm_jni")
            return true
        } catch (e: Throwable) {
            loadError = e
        }
        return false
    }

    private fun loadForRelease(): Boolean {
        return try {
            val resourcesDir = System.getProperty("compose.application.resources.dir")
            if (resourcesDir != null) {
                System.load(File(resourcesDir, System.mapLibraryName("xsynth")).absolutePath)
                System.load(File(resourcesDir, System.mapLibraryName("open_rhythm_jni")).absolutePath)
            } else {
                System.loadLibrary("xsynth")
                System.loadLibrary("open_rhythm_jni")
            }
            true
        } catch (t: Throwable) {
            loadError = t
            false
        }
    }
}