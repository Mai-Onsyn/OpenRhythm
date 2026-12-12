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
    var midi: Midi? = null
    if (JNIStatus.loaded) midi = NativeUtils.parseMidiNative(
        bytes, name, path ?: "",
        Global.settings.DrumNoteMiniumDuration,
        Global.settings.BasicNoteMiniumDuration
    )
    if (midi != null) return midi
    else {
        if (JNIStatus.loaded) {
            Logger.w { "Native JNI library loaded, but failed to parse the midi file: $name, use universal methods instead." }
        }
        return parseMidiKt(name, bytes, path)
    }
}