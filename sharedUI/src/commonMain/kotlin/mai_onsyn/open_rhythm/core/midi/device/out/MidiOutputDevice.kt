package mai_onsyn.open_rhythm.core.midi.device.out

import dev.atsushieno.ktmidi.MidiOutput
import kotlinx.serialization.Serializable

@Serializable
abstract class MidiOutputDevice(
    val name: String,
    val id: String,
    val type: DeviceType,
    var enabled: Boolean,
    var config: OutputDeviceConfig,
) {
    protected var output: MidiOutput? = null

    var opened: Boolean = false
        protected set

    enum class DeviceType {
        INTERNAL, EXTERNAL
    }

    abstract suspend fun openOutputPort(): MidiOutput

    open fun closeOutputPort() {
        output?.close()
        output = null
        opened = false
    }

}