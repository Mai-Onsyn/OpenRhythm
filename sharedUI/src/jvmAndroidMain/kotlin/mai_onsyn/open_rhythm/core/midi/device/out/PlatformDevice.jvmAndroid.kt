package mai_onsyn.open_rhythm.core.midi.device.out

import dev.atsushieno.ktmidi.MidiOutput
import mai_onsyn.open_rhythm.natives.XSynthMidiOutput

actual fun openXSynthOutput(soundFonts: List<String>): MidiOutput {
    val output = XSynthMidiOutput()
    output.open()
    output.loadSoundFont(soundFonts)
    return output
}