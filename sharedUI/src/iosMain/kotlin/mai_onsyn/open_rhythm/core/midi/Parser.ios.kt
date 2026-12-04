package mai_onsyn.open_rhythm.core.midi

actual fun parseMidi(
    name: String,
    bytes: ByteArray,
    path: String?
): Midi = parseMidiKt(name, bytes, path)