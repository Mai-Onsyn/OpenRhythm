package mai_onsyn.open_rhythm.core.midi.device.out

import dev.atsushieno.ktmidi.MidiOutput
import kotlinx.coroutines.CancellationException

actual fun openXSynthOutput(soundFonts: List<String>): MidiOutput {
    throw Throwable("XSynth is NOT support on iOS!")
}

actual fun setupGervill(output: MidiOutput, soundFonts: List<String>) {
    throw Throwable("Gervill is NOT support on iOS!")
}