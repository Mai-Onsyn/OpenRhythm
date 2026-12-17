package mai_onsyn.open_rhythm.bridge

import co.touchlab.kermit.Logger
import mai_onsyn.open_rhythm.core.midi.MidiFileLoader
import mai_onsyn.open_rhythm.core.midi.MidiPlayer2
import mai_onsyn.open_rhythm.core.midi.device.`in`.KeyboardVirtualMidiInputDevice
import mai_onsyn.open_rhythm.core.midi.device.`in`.KtMidiInputDevice
import mai_onsyn.open_rhythm.core.midi.device.`in`.MidiInputDevice
import mai_onsyn.open_rhythm.core.midi.device.out.OutputDeviceManager
import mai_onsyn.open_rhythm.core.settings.UserSetting
import mai_onsyn.open_rhythm.core.util.GlobalKeyEventDispatcher
import mai_onsyn.open_rhythm.ui.pages.setting.categories.key_map.toMappingMap

object Global {
    val settings: UserSetting = UserSetting(createSetting())
    var midiAccess = getMidiAccess()
    val player: MidiPlayer2 = MidiPlayer2().apply { this.init() }
    val outputManager: OutputDeviceManager = OutputDeviceManager(player)
    val globalKeyEventDispatcher: GlobalKeyEventDispatcher = GlobalKeyEventDispatcher()
    val fileLoader = MidiFileLoader()

    val midiInputDevices: MutableMap<String, MidiInputDevice> = mutableMapOf()

    init {
        registerGlobalKeyEventDispatcher(globalKeyEventDispatcher)

        val portList = midiAccess.inputs.toList()
        settings.enabledMidiInputDeviceList.toSet().let {   // 去重
            settings.enabledMidiInputDeviceList.clear()
            settings.enabledMidiInputDeviceList.addAll(it)
        }
        settings.enabledMidiInputDeviceList.forEach { name ->
            if (name == "Virtual Keyboard") midiInputDevices["Virtual Keyboard"] = KeyboardVirtualMidiInputDevice(
                globalKeyEventDispatcher,
                settings.userKeyMappings.toMappingMap()
            ).apply { targetChannel = settings.MidiInteractionChannel }.also { Logger.i { "Opened MIDI input device: Virtual Keyboard" } }
            else try {
                portList.find { it.name == name }?.let {
                    midiInputDevices[it.id] = KtMidiInputDevice(it, midiAccess)
                    Logger.i { "Opened MIDI input device: ${it.name}" }
                } ?: {
                    Logger.w { "No output device found for $name" }
                    settings.enabledMidiInputDeviceList.remove(name)
                }
            } catch (e: Exception) {
                Logger.e(e) { "Error while configure midi input: $name" }
                settings.enabledMidiInputDeviceList.remove(name)
            }
        }
    }

    suspend fun initializeOutputs() {
        outputManager.refreshDevices(
            settings.outputDeviceIDs,
            settings.OutputDeviceConfigs
        )
        if (settings.outputDeviceIDs.isEmpty()) {
            outputManager.openDefaultCandidates()
        }
    }

//    fun refreshMidiAccess() {
//        midiAccess = getMidiAccess()
//    }
}

//private fun createMidiPlayer(access: MidiAccess): MidiPlayer2 {
//    val outputs = access.outputs.toList()
//    if (outputs.isEmpty()) {
//        println("No available MIDI output device found")
//        return MidiPlayer2(null).also { it.init() }
//    }
//
//    val userSpecified = Global.settings.SelectedOutputDeviceName
//    val candidates = mutableListOf<String>()
//    if (userSpecified.isNotEmpty()) {
//        candidates.add(userSpecified)
//    }
//    candidates.add("Microsoft MIDI Mapper")
//    candidates.add("Gervill")
//    candidates.add("loopMIDI Port")
//    candidates.add("FluidSynth MIDI")
//
//    val selected = candidates.firstNotNullOfOrNull { candidate ->
//        outputs.firstOrNull { it.name == candidate }
//    } ?: outputs.first()
//
//    Global.settings.SelectedOutputDeviceName = selected.name ?: "Unknown Device"
//    return MidiPlayer2(runBlocking {
//        try {
//            val output = access.openOutput(selected.id)
//            if (selected.name == "Gervill") {
//                setupMidiOutput(output, "Gervill", Global.settings.GervillSF2Path)
//            }
//            Logger.i { "Opened MIDI output device: ${Global.settings.SelectedOutputDeviceName}" }
//            output
////            openXSynthOutput("E:/Program/FL VST/Edirol_SD-90_Pack/Newest Created/Touhou.sf2")
//        } catch (e: Exception) {
//            Logger.e(e) { "Cannot open MIDI output device: ${Global.settings.SelectedOutputDeviceName}" }
//            null
//        }
//    }).also { it.init() }
//}

private fun MidiPlayer2.init() {
    interactChannel = Global.settings.MidiInteractionChannel
    enableNote = Global.settings.EnableOutputMidiNoteEvent
    enableCC = Global.settings.EnableOutputMidiCCEvent
    enablePC = Global.settings.EnableOutputMidiPCEvent
    enablePB = Global.settings.EnableOutputMidiPBEvent
    setMaxChannelSize(Global.settings.MaxMidiChannelSize)
    velocityThreshold = Global.settings.VelocityThreshold
}