package mai_onsyn.open_rhythm.core.midi.device.out

import dev.atsushieno.ktmidi.MidiOutput

expect fun openXSynthOutput(soundFonts: List<String>): MidiOutput

expect fun setupGervill(output: MidiOutput, soundFonts: List<String>)

expect fun unloadGervill(output: MidiOutput)