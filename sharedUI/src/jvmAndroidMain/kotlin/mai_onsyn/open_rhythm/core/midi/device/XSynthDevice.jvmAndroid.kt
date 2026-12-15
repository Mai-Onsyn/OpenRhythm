package mai_onsyn.open_rhythm.core.midi.device

import dev.atsushieno.ktmidi.MidiOutput
import mai_onsyn.open_rhythm.natives.JNIStatus
import mai_onsyn.open_rhythm.natives.XSynthMidiOutput

actual fun openXSynthOutput(sf2: String): MidiOutput {
    if (!JNIStatus.loaded) throw Throwable("JNI not loaded!")
    val output = XSynthMidiOutput()
    output.open()
    output.loadSoundFont(sf2)
    return output
}