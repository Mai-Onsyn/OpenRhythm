package mai_onsyn.open_rhythm.natives

import co.touchlab.kermit.Logger
import java.io.File

object JNIStatus {
    var loaded = false
        private set

    private var loadError: Throwable? = null

    init {
        loaded = true
        if (!loadForRelease()) {
            if (!loadForDev()) {
                loaded = false
            }
        }

        if (loaded) {
            Logger.i { "Native JNI library loaded" }
        } else {
            Logger.w(loadError) { "Could not load native library, use universal methods instead." }
        }
    }

    private fun loadForDev(): Boolean {
        val paths = listOf(
            "../jni/binaries/windows-x64/open_rhythm_jni",
            "../jni/binaries/linux-x64/open_rhythm_jni",
            "../jni/binaries/macos-x64/open_rhythm_jni"
        )
        paths.forEach {
            try {
                System.loadLibrary(it)
                return true
            } catch (e: Throwable) {
                loadError = e
            }
        }
        return false
    }

    private fun loadForRelease(): Boolean {
        return try {
            val resourcesDir = System.getProperty("compose.application.resources.dir")
            if (resourcesDir != null) {
                System.load(File(resourcesDir, System.mapLibraryName("open_rhythm_jni")).absolutePath)
            } else {
                System.loadLibrary("open_rhythm_jni")
            }
            true
        } catch (t: Throwable) {
            loadError = t
            false
        }
    }
}