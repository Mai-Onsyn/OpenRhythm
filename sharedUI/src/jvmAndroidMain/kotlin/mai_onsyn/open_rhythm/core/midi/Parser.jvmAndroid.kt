package mai_onsyn.open_rhythm.core.midi

import co.touchlab.kermit.Logger
import mai_onsyn.open_rhythm.bridge.Global
import mai_onsyn.open_rhythm.natives.NativeUtils

object JNIStatus {
    var loaded = false
        private set

    init {
        try {
            System.loadLibrary("../jni/binaries/windows-x64/open_rhythm_jni")
            loaded = true
            Logger.i { "Native JNI library loaded" }
        } catch (e: UnsatisfiedLinkError) {
            Logger.w(e) { "Could not load native library, use universal methods instead." }
        }
    }
}

actual fun parseMidi(
    name: String,
    bytes: ByteArray,
    path: String?
): Midi {
    return if (JNIStatus.loaded) NativeUtils.parseMidiNative(bytes, name, path ?: "", Global.settings.DrumNoteMiniumDuration, Global.settings.BasicNoteMiniumDuration) ?: parseMidiKt(name, bytes, path)
    else parseMidiKt(name, bytes, path)
}