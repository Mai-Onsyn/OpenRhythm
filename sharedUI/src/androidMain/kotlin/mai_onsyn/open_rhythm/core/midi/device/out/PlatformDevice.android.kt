package mai_onsyn.open_rhythm.core.midi.device.out

import dev.atsushieno.ktmidi.MidiOutput

actual fun setupGervill(output: MidiOutput, soundFonts: List<String>) {
    throw UnsupportedOperationException("Gervill is NOT support on Android!")
}

actual fun unloadGervill(output: MidiOutput) {
    throw UnsupportedOperationException("Gervill is NOT support on Android!")
}