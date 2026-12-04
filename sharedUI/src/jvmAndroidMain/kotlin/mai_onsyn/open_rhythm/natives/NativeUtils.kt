package mai_onsyn.open_rhythm.natives

import mai_onsyn.open_rhythm.core.midi.Midi

object NativeUtils {
    @JvmStatic
    external fun parseMidiNative(fileBytes: ByteArray, name: String, path: String, dnmd: Int, bnmd: Int): Midi?
}