package mai_onsyn.open_rhythm.core.midi.device.out

import dev.atsushieno.ktmidi.MidiAccess
import dev.atsushieno.ktmidi.MidiOutput
import kotlinx.serialization.json.Json
import mai_onsyn.open_rhythm.bridge.getMidiAccess
import mai_onsyn.open_rhythm.core.midi.MidiPlayer2

class OutputDeviceManager(private val player: MidiPlayer2) {
    private val json = Json
    private var access: MidiAccess = getMidiAccess()

    private val devices: MutableList<MidiOutputDevice> = mutableListOf()
    private val openedPort: MutableList<MidiOutput> = mutableListOf()

    suspend fun refreshDevices(enableList: List<String>, deviceConfigJsons: String) {
        closeAllDevices()
        devices.clear()

        devices.add(X_SYNTH.also { it.enabled = enableList.contains(it.id) })

        val configs = json.decodeFromString<Map<String, OutputDeviceConfig>>(deviceConfigJsons)

        access = getMidiAccess()
        access.outputs.forEach { ktOut ->
            devices.add(object : MidiOutputDevice(
                name = ktOut.name ?: "Unnamed Device(${ktOut.id})",
                id = ktOut.id,
                type = DeviceType.EXTERNAL,
                enabled = enableList.contains(ktOut.id),
                config = if (configs.contains(ktOut.id)) configs[ktOut.id]!! else OutputDeviceConfig.None
            ) {
                override suspend fun openOutputPort(): MidiOutput {
                    output = access.openOutput(id)
                    if (name == "Gervill") {
                        if (config is OutputDeviceConfig.Gervill) {
                            setupGervill(output!!, (config as OutputDeviceConfig.Gervill).soundFonts)
                        }
                    }
                    openedPort.add(output!!)
                    return output!!
                }

                override fun closeOutputPort() {
                    if (name == "Gervill") {
                        output?.let { unloadGervill(it) }
                    }
                    super.closeOutputPort()
                }
            })
        }

        openEnabledDevices()
    }

    suspend fun enableDefaultCandidates() {
        val candidates = listOf(
            "Microsoft MIDI Mapper",
            "Gervill",
            "FluidSynth MIDI",
            "XSynth"
        )

        val selected = candidates.firstNotNullOfOrNull { candidate ->
            devices.firstOrNull { it.name == candidate }
        } ?: devices.first()

        closeAllDevices()
        selected.enabled = true
        openEnabledDevices()
    }

    suspend fun openEnabledDevices() {
        devices.forEach {
            if (it.enabled) {
                it.openOutputPort()
            }
        }
        player.setOutput(openedPort)
    }

    fun closeAllDevices() {
        devices.forEach {
            if (it.enabled) {
                it.closeOutputPort()
            }
        }
        openedPort.clear()
        player.setOutput(openedPort)
    }

    fun getAllDevices(): List<MidiOutputDevice> { return devices }

    fun serializeEnabled(): List<String> {
        return devices.mapNotNull { device ->
            return@mapNotNull if (device.enabled) device.id else null
        }
    }
}