package mai_onsyn.open_rhythm.core.midi.device

import dev.atsushieno.ktmidi.MidiOutput

class UnsupportedError(msg: String): Throwable(msg)

actual fun openXSynthOutput(sf2: String): MidiOutput {
    throw UnsupportedError("XSynth is NOT Supported on iOS!")
}