package mai_onsyn.open_rhythm.core.midi.device.out

import dev.atsushieno.ktmidi.MidiOutput

val X_SYNTH = object : MidiOutputDevice(
    name = "XSynth",
    id = "i.xsynth",
    type = DeviceType.INTERNAL,
    enabled = false,
    config = OutputDeviceConfig.None
) {
    override suspend fun openOutputPort(): MidiOutput {
        if (config !is OutputDeviceConfig.XSynth) throw IllegalArgumentException("No config specified for XSynth")
        val xSynthConfig = config as OutputDeviceConfig.XSynth
        output = openXSynthOutput(xSynthConfig.soundFonts)
        return output!!
    }
}