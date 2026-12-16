package mai_onsyn.open_rhythm.core.midi

import co.touchlab.kermit.Logger
import mai_onsyn.open_rhythm.bridge.Global
import mai_onsyn.open_rhythm.natives.JNIStatus
import mai_onsyn.open_rhythm.natives.NativeUtils

actual fun parseMidi(
    name: String,
    bytes: ByteArray,
    path: String?
): Midi {
//    return parseMidiKt(name, bytes, path)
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