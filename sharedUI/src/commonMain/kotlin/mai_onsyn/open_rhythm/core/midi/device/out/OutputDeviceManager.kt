package mai_onsyn.open_rhythm.core.midi.device.out

import dev.atsushieno.ktmidi.MidiAccess
import dev.atsushieno.ktmidi.MidiOutput
import kotlinx.serialization.json.Json
import mai_onsyn.open_rhythm.bridge.Global
import mai_onsyn.open_rhythm.bridge.getMidiAccess
import mai_onsyn.open_rhythm.core.midi.MidiPlayer2

class OutputDeviceManager(private val player: MidiPlayer2) {
    private val json = Json
    private var access: MidiAccess = getMidiAccess()

    private val devices: MutableList<MidiOutputDevice> = mutableListOf()
    private val openedPort: MutableList<MidiOutput> = mutableListOf()


    private val INTERNAL_DEVICES = listOf(
        object : MidiOutputDevice(
            name = "XSynth",
            id = "i.xsynth",
            type = DeviceType.INTERNAL,
            enabled = false,
            config = Json.decodeFromString<Map<String, OutputDeviceConfig>>(Global.settings.OutputDeviceConfigs).let { map ->
                return@let if (map.containsKey("XSynth")) {
                    (map["XSynth"] as? OutputDeviceConfig.XSynth) ?: OutputDeviceConfig.XSynth()
                }
                else OutputDeviceConfig.XSynth()
            }
        ) {
            override suspend fun openOutputPort(): MidiOutput {
                if (config !is OutputDeviceConfig.XSynth) throw IllegalArgumentException("No config specified for XSynth")
                val xSynthConfig = config as OutputDeviceConfig.XSynth
                output = openXSynthOutput(xSynthConfig.soundFonts)
                opened = true
                openedPort.add(output!!)
                return output!!
            }

            override fun closeOutputPort() {
                output?.let { openedPort.remove(it) }
                super.closeOutputPort()
            }
        }
    )

    private fun isInternal(device: MidiOutputDevice): Boolean =
        INTERNAL_DEVICES.any { it === device }

    /**
     * 完全刷新
     * 会重新加载SoundFont
     */
    suspend fun refreshDevices(enableList: List<String>, deviceConfigJsons: String) {
        closeAllDevices()
        devices.clear()

        val configs = json.decodeFromString<Map<String, OutputDeviceConfig>>(deviceConfigJsons)

        INTERNAL_DEVICES.forEach { internal ->
            internal.enabled = enableList.contains(internal.name)
            devices.add(internal)
        }

        access = getMidiAccess()
        access.outputs.forEach { ktOut ->
            val dName = ktOut.name ?: "Unnamed Device(${ktOut.id})"
            devices.add(
                createExternalDevice(
                    deviceId = ktOut.id,
                    dName = dName,
                    config = configs[dName] ?: OutputDeviceConfig.None,
                    enabled = enableList.contains(dName)
                )
            )
        }

        openEnabledDevices()
    }

    /**
     * 仅刷新列表
     * 启用状态不变的不会重新打开
     * 已启用但刷新后不存在的会关闭
     * 刷新后被配置标记为已启用的会打开
     */
    suspend fun refreshDeviceList(enableList: List<String>, deviceConfigJsons: String) {
        val configs = json.decodeFromString<Map<String, OutputDeviceConfig>>(deviceConfigJsons)
        val oldDevices = devices.toList()

        access = getMidiAccess()
        val newKtOutputs = access.outputs
        val newNames = newKtOutputs.map { it.name ?: "Unnamed Device(${it.id})" }.toSet()

        val newDevices = mutableListOf<MidiOutputDevice>()
        val devicesToOpen = mutableListOf<MidiOutputDevice>()

        INTERNAL_DEVICES.forEach { internal ->
            if (oldDevices.none { it === internal }) {
                internal.enabled = enableList.contains(internal.name)
            }
            newDevices.add(internal)
        }

        newKtOutputs.forEach { ktOut ->
            val dName = ktOut.name ?: "Unnamed Device(${ktOut.id})"
            val existing = oldDevices.firstOrNull {
                it.name == dName && !isInternal(it)
            }
            if (existing != null) {
                newDevices.add(existing)
            } else {
                val device = createExternalDevice(
                    deviceId = ktOut.id,
                    dName = dName,
                    config = configs[dName] ?: OutputDeviceConfig.None,
                    enabled = enableList.contains(dName)
                )
                newDevices.add(device)
                if (device.enabled) devicesToOpen.add(device)
            }
        }

        oldDevices.forEach { old ->
            if (isInternal(old)) return@forEach
            if (old.name !in newNames && old.opened) {
                old.closeOutputPort()
            }
        }

        devices.clear()
        devices.addAll(newDevices)

        devicesToOpen.forEach {
            if (!it.opened) it.openOutputPort()
        }

        player.setOutput(openedPort)
    }

    suspend fun setDeviceConfig(name: String, config: OutputDeviceConfig) {
        val device = devices.firstOrNull { it.name == name } ?: return
        device.config = config
        if (device.opened) device.closeOutputPort()
        applyDeviceEnabled(device)
    }

    fun serializeConfigs(): String {
        val map = mutableMapOf<String, OutputDeviceConfig>()
        devices.forEach { d ->
            if (d.config !is OutputDeviceConfig.None) {
                map[d.name] = d.config
            }
        }
        return json.encodeToJsonElement(OutputDeviceConfig.mapSerializer(), map).toString()
    }

    suspend fun applyDeviceEnabled(device: MidiOutputDevice) {
        if (device.enabled) {
            if (!device.opened) device.openOutputPort()
        } else {
            if (device.opened) device.closeOutputPort()
        }
        player.setOutput(openedPort)
    }

    suspend fun setDeviceEnabled(name: String, enabled: Boolean) {
        val device = devices.firstOrNull { it.name == name } ?: return
        device.enabled = enabled
        applyDeviceEnabled(device)
    }

    suspend fun openDefaultCandidates() {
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
            if (it.enabled && !it.opened) {
                it.openOutputPort()
            }
        }
        player.setOutput(openedPort)
    }

    fun closeAllDevices() {
        devices.forEach {
            if (it.opened) {
                it.closeOutputPort()
            }
        }
        openedPort.clear()
        player.setOutput(openedPort)
    }

    fun getAllDevices(): List<MidiOutputDevice> = devices

    fun serializeEnabled(): List<String> {
        return devices.mapNotNull { device ->
            if (device.enabled) device.name else null
        }
    }

    private fun createExternalDevice(
        deviceId: String,
        dName: String,
        config: OutputDeviceConfig,
        enabled: Boolean
    ): MidiOutputDevice = object : MidiOutputDevice(
        name = dName,
        id = deviceId,
        type = DeviceType.EXTERNAL,
        enabled = enabled,
        config = config
    ) {
        override suspend fun openOutputPort(): MidiOutput {
            output = access.openOutput(id)
            if (name == "Gervill" && config is OutputDeviceConfig.Gervill) {
                setupGervill(output!!, config.soundFonts)
            }
            openedPort.add(output!!)
            opened = true
            return output!!
        }

        override fun closeOutputPort() {
            if (name == "Gervill") output?.let { unloadGervill(it) }
            output?.let { openedPort.remove(it) }
            super.closeOutputPort()
        }
    }
}