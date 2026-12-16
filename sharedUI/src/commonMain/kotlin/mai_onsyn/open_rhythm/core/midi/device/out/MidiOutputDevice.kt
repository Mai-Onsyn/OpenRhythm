package mai_onsyn.open_rhythm.core.midi.device.out

import dev.atsushieno.ktmidi.MidiOutput
import kotlinx.serialization.Serializable

@Serializable
abstract class MidiOutputDevice(
    val name: String,
    val id: String,
    val type: DeviceType,
    var enabled: Boolean,
    var config: OutputDeviceConfig
) {
    protected var output: MidiOutput? = null

    enum class DeviceType {
        INTERNAL, EXTERNAL
    }

    abstract suspend fun openOutputPort(): MidiOutput

    open fun closeOutputPort() {
        output?.close()
        output = null
    }

}