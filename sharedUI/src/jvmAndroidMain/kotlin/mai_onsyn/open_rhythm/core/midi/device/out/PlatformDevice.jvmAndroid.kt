package mai_onsyn.open_rhythm.core.midi.device.out

import dev.atsushieno.ktmidi.MidiOutput
import mai_onsyn.open_rhythm.natives.JNIStatus
import mai_onsyn.open_rhythm.natives.XSynthMidiOutput

actual fun openXSynthOutput(soundFonts: List<String>): MidiOutput {
    if (!JNIStatus.loaded) throw RuntimeException("Native library is not loaded!")
    val output = XSynthMidiOutput()
    output.open()
    output.loadSoundFonts(soundFonts)
    return output
}