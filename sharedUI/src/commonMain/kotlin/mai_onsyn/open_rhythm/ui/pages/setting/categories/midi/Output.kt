package mai_onsyn.open_rhythm.ui.pages.setting.categories.midi

import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.input.pointer.PointerIcon
import androidx.compose.ui.input.pointer.pointerHoverIcon
import androidx.compose.ui.unit.dp
import co.touchlab.kermit.Logger
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.IO
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import kotlinx.serialization.json.Json
import mai_onsyn.open_rhythm.bridge.Global
import mai_onsyn.open_rhythm.core.midi.device.out.MidiOutputDevice
import mai_onsyn.open_rhythm.core.midi.device.out.OutputDeviceConfig
import mai_onsyn.open_rhythm.ui.icons.ic_edit_square
import mai_onsyn.open_rhythm.ui.icons.ic_graphic_eq
import mai_onsyn.open_rhythm.ui.modules.CompactOutlinedTextField
import mai_onsyn.open_rhythm.ui.modules.PrimaryOperationButton
import mai_onsyn.open_rhythm.ui.modules.dialog.ConfirmDialog
import mai_onsyn.open_rhythm.ui.modules.dialog.DialogPopup
import mai_onsyn.open_rhythm.ui.pages.setting.SettingsCard
import mai_onsyn.open_rhythm.ui.pages.setting.SettingsCardScope
import mai_onsyn.open_rhythm.ui.utility.str
import openrhythm.sharedui.generated.resources.*

private data class OpenOutputFailure(
    val portId: String,
    val portName: String,
    val exceptionType: String,
    val exceptionMessage: String,
)

@Composable
fun MidiOutputSettings() {
    SettingsCard(
        title = str(Res.string.set_midiOutputTitle),
        icon = ic_graphic_eq,
        modifier = Modifier.widthIn(400.dp, 800.dp)
    ) {
        DeviceSettings()

        fold(str(Res.string.set_midiEventsSettingsTitle)) {
            itemWithSwitch(
                name = str(Res.string.set_midiSendNoteEvents),
                description = str(Res.string.set_midiNoteEventsDescription),
                initial = Global.settings.EnableOutputMidiNoteEvent,
                onToggled = {
                    Global.settings.EnableOutputMidiNoteEvent = it
                    Global.player.enableNote = it
                }
            )
            itemWithSwitch(
                name = str(Res.string.set_midiSendCCEvents),
                description = str(Res.string.set_midiCCEventsDescription),
                initial = Global.settings.EnableOutputMidiCCEvent,
                onToggled = {
                    Global.settings.EnableOutputMidiCCEvent = it
                    Global.player.enableCC = it
                }
            )
            itemWithSwitch(
                name = str(Res.string.set_midiSendPCEvents),
                description = str(Res.string.set_midiPCEventsDescription),
                initial = Global.settings.EnableOutputMidiPCEvent,
                onToggled = {
                    Global.settings.EnableOutputMidiPCEvent = it
                    Global.player.enablePC
                }
            )
            itemWithSwitch(
                name = str(Res.string.set_midiSendPBEvents),
                description = str(Res.string.set_midiPBEventsDescription),
                initial = Global.settings.EnableOutputMidiPBEvent,
                onToggled = {
                    Global.settings.EnableOutputMidiPBEvent = it
                    Global.player.enablePB = it
                }
            )
        }

        item(
            str(Res.string.set_midiMinVelocity),
            str(Res.string.set_midiMinVelocityDescription)
        ) {
            val callback: (Int) -> Unit = {
                if (it in 0..128) {
                    Global.settings.VelocityThreshold = it
                    Global.player.velocityThreshold = it
                }
            }
            CompactOutlinedTextField(
                modifier = Modifier.size(80.dp, 40.dp),
                value = Global.settings.VelocityThreshold,
                onValueChange = callback,
                onConfirm = { callback(Global.settings.VelocityThreshold) }
            )
        }
    }
}

data class UIDevice(
    val id: String,
    val name: String,
    val enabled: Boolean
)

fun MutableList<String>.syncBySet(newList: List<String>) {
    val newSet = newList.toSet()
    val oldSet = toSet()
    for (i in indices.reversed()) if (this[i] !in newSet) removeAt(i)
    for (e in newList) if (e !in oldSet) add(e)
}

private val json = Json

@Composable
private fun SettingsCardScope.DeviceSettings() {
    item(str(Res.string.set_midiOutputDevice)) {
        fun List<MidiOutputDevice>.mapToUI(): List<UIDevice> = this.map {
            UIDevice(it.id, it.name, it.enabled)
        }
        var deviceList by remember { mutableStateOf(Global.outputManager.getAllDevices().mapToUI()) }

        var showDialog by remember { mutableStateOf(false) }
        PrimaryOperationButton("Configure") { showDialog = true }

        val scope = rememberCoroutineScope()

        var showErrorDialog by remember { mutableStateOf(false) }
        var errorMessage by remember { mutableStateOf<String?>(null) }

        var isLoading by remember { mutableStateOf(false) }
        DialogPopup(
            visible = showDialog,
            onDismissRequest = { if (!isLoading) showDialog = false },
        ) {
            val portConfigs = remember {
                json.decodeFromString<Map<String, OutputDeviceConfig>>(Global.settings.OutputDeviceConfigs).toMutableMap()
            }

            MidiDeviceConfigDialog(
                devices = deviceList,
                loading = isLoading,
                onToggle = { d, e ->
                    deviceList = deviceList.map {
                        if (it.id == d.id) it.copy(enabled = e) else it
                    }
                    scope.launch {
                        isLoading = true
                        val failure: Exception? = withContext(Dispatchers.IO) {
                            try {
                                Global.outputManager.setDeviceEnabled(d.name, e)
                                null
                            } catch (ex: Exception) {
                                Logger.e(ex) { "Failed to ${if (e) "open" else "close"} device: ${d.name}" }
                                runCatching { if (e) Global.outputManager.setDeviceEnabled(d.name, false) }
                                ex
                            }
                        }

                        if (failure != null) {
                            showErrorDialog = true
                            errorMessage = "Failed to ${if (e) "open" else "close"} device \"${d.name}\"\n${failure.message}"
                        }
                        val refreshed = withContext(Dispatchers.IO) {
                            Global.settings.outputDeviceIDs.syncBySet(Global.outputManager.serializeEnabled())
                            Global.outputManager.getAllDevices().mapToUI()
                        }
                        deviceList = refreshed
                        isLoading = false
                    }
                },
                title = "MIDI output device",
                onConfirm = { showDialog = false },
                onRefresh = {
                    scope.launch(Dispatchers.IO) {
                        isLoading = true
                        try {
                            Global.outputManager.refreshDeviceList(
                                Global.settings.outputDeviceIDs,
                                Global.settings.OutputDeviceConfigs
                            )
                        } catch (ex: Exception) {
                            Logger.e(ex) { "Failed to refresh device list!" }
                        }
                        Global.settings.outputDeviceIDs.syncBySet(Global.outputManager.serializeEnabled())
                        deviceList = Global.outputManager.getAllDevices().mapToUI()
                        isLoading = false
                    }
                },
                editor = { device ->
                    if (device.name == "XSynth") {
                        var showEditor by remember { mutableStateOf(false) }
                        IconButton(
                            onClick = { showEditor = true },
                            shape = CircleShape,
                            modifier = Modifier.pointerHoverIcon(PointerIcon.Hand)
                        ) {
                            Icon(
                                imageVector = ic_edit_square,
                                contentDescription = "Edit XSynth",
                                tint = MaterialTheme.colorScheme.onSurfaceVariant,
                                modifier = Modifier.size(16.dp)
                            )
                        }

                        DialogPopup(
                            visible = showEditor,
                            onDismissRequest = { showEditor = false }
                        ) {
                            SoundFontEditor(
                                initial = (portConfigs["XSynth"] as? OutputDeviceConfig.XSynth)?.soundFonts ?: listOf(),
                                onApply = {
                                    scope.launch(Dispatchers.IO) {
                                        isLoading = true
                                        try {
                                            val cfg = OutputDeviceConfig.XSynth(it)
                                            portConfigs["XSynth"] = cfg
                                            Global.outputManager.setDeviceConfig("XSynth", cfg)
                                            Global.settings.OutputDeviceConfigs = Global.outputManager.serializeConfigs()
                                        } catch (ex: Exception) {
                                            Logger.e(ex) { "Failed to reload XSynth configuration!" }
                                            showErrorDialog = true
                                            errorMessage = "Failed to reload XSynth configuration!"
                                        }
                                        isLoading = false
                                    }
                                    showEditor = false
                                },
                                onCancel = { showEditor = false },
                                title = "Soundfonts for XSynth"
                            )
                        }
                    }
                }
            )
        }

        ConfirmDialog(
            visible = showErrorDialog,
            onDismissRequest = { showErrorDialog = false },
            onConfirm = { showErrorDialog = false },
            title = "Error",
            message = errorMessage ?: "No error message",
            isDangerous = true,
            showCancel = false
        )
    }
}

//@Composable
//fun MidiOutputSettings_() {
//    val colorScheme = MaterialTheme.colorScheme
//    var gervillSelected by remember { mutableStateOf(Global.settings.SelectedOutputDeviceName == "Gervill") }
//    SettingsCard(
//        title = str(Res.string.set_midiOutputTitle),
//        icon = ic_graphic_eq,
//        modifier = Modifier.widthIn(400.dp, 800.dp)
//    ) {
//        val coroutineScope = rememberCoroutineScope()
//
//        item(str(Res.string.set_midiOutputDevice)) {
//            var devices by remember {
//                mutableStateOf(Global.midiAccess.outputs.toList())
//            }
//            val deviceNames = remember(devices) { devices.map { it.name ?: UNKNOWN_DEVICE } }
//            var selectedDeviceIndex by remember { mutableStateOf(deviceNames.indexOf(Global.settings.SelectedOutputDeviceName)) }
//            val choices = remember(deviceNames, selectedDeviceIndex) {
//                deviceNames.map {
//                    ContextDropDownMenuItem(
//                        label = it,
//                        contentColor =  colorScheme.onSurface,
//                        selectedContentColor = colorScheme.primary
//                    )
//                }
//            }
//
//            var dropDownMenuExpanded by remember { mutableStateOf(false) }
//            var showErrorDialog by remember { mutableStateOf(false) }
//            var openOutputFailure by remember { mutableStateOf<OpenOutputFailure?>(null) }
//            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
//                RefreshDeviceButton(
//                    scope = coroutineScope,
//                    onRefresh = { devices = Global.midiAccess.outputs.toList() }
//                )
//                ContextDropdownMenu(
//                    expanded = dropDownMenuExpanded,
//                    onDismissRequest = { dropDownMenuExpanded = false },
//                    selectedIndex = selectedDeviceIndex,
//                    onSelect = {
//                        coroutineScope.launch {
//                            try {
//                                Global.player.midiOutput?.let { output -> closeMidiOutput(output) }
//                                Global.player.setOutput(Global.midiAccess.openOutput(devices[it].id).let { output ->
//                                    if (devices[it].name == "Gervill") {
//                                        setupMidiOutput(output, "Gervill", Global.settings.GervillSF2Path)
//                                        gervillSelected = true
//                                    } else gervillSelected = false
//                                    output
//                                })
//                                selectedDeviceIndex = it
//                                Global.settings.SelectedOutputDeviceName = deviceNames.getOrElse(selectedDeviceIndex) { UNKNOWN_DEVICE }
//                                Logger.i { "Switched midi output port to ${devices[it].id}: ${devices[it].name}" }
//                            } catch (e: Exception) {
//                                Logger.e(e) { "Cannot open output port ${devices[it].id}: ${devices[it].name}" }
//                                showErrorDialog = true
//                                openOutputFailure = OpenOutputFailure(
//                                    devices[it].id,
//                                    devices[it].name ?: UNKNOWN_DEVICE,
//                                    e::class.simpleName ?: "null",
//                                    e.message ?: "null"
//                                )
//                            }
//                        }
//                    },
//                    items = choices
//                ) {
//                    OutlinedButton(
//                        onClick = { dropDownMenuExpanded = true },
//                        shape = MaterialTheme.shapes.small,
//                        modifier = Modifier
//                            .pointerHoverIcon(PointerIcon.Hand)
//                            .widthIn(max = 240.dp),
//                        border = BorderStroke(0.25.dp, MaterialTheme.colorScheme.outlineVariant)
//                    ) {
//                        Text(
//                            text = deviceNames.getOrElse(selectedDeviceIndex) { "No Output" },
//                            style = MaterialTheme.typography.bodyMedium
//                        )
//                    }
//                }
//            }
//
//            val outputErrorMessage = openOutputFailure?.let { f ->
//                str(Res.string.set_midiCannotOpenOutput, f.portId, f.portName, f.exceptionType, f.exceptionMessage)
//            } ?: ""
//            ConfirmDialog(
//                visible = showErrorDialog,
//                onDismissRequest = { showErrorDialog = false },
//                title = str(Res.string.set_midiErrorTitle),
//                message = outputErrorMessage,
//                isDangerous = true,
//                showCancel = false,
//                onConfirm = { showErrorDialog = false },
//            )
//        }
//
//        animatedItem(
//            visible = gervillSelected,
//            name = str(Res.string.set_midiSF2Path),
//            description = str(Res.string.set_midiSF2PathDescription)
//        ) {
//            CompactOutlinedTextField(
//                modifier = Modifier
//                    .widthIn(max = 300.dp),
//                value = Global.settings.GervillSF2Path,
//                onValueChange = { Global.settings.GervillSF2Path = it },
//                onConfirm = {
//                    coroutineScope.launch {
//                        Global.player.midiOutput?.let { closeMidiOutput(it) }
//                        val portDetails = Global.midiAccess.outputs.toList().firstOrNull { it.name == "Gervill" } ?: return@launch
//                        Global.player.setOutput(Global.midiAccess.openOutput(portDetails.id).let { output ->
//                            setupMidiOutput(output, "Gervill", Global.settings.GervillSF2Path)
//                            output
//                        })
//                        Logger.d { "Reloaded Gervill sf2 from ${Global.settings.GervillSF2Path}" }
//                    }
//                }
//            )
//        }
//
//        fold(str(Res.string.set_midiEventsSettingsTitle)) {
//            itemWithSwitch(
//                name = str(Res.string.set_midiSendNoteEvents),
//                description = str(Res.string.set_midiNoteEventsDescription),
//                initial = Global.settings.EnableOutputMidiNoteEvent,
//                onToggled = {
//                    Global.settings.EnableOutputMidiNoteEvent = it
//                    Global.player.enableNote = it
//                }
//            )
//            itemWithSwitch(
//                name = str(Res.string.set_midiSendCCEvents),
//                description = str(Res.string.set_midiCCEventsDescription),
//                initial = Global.settings.EnableOutputMidiCCEvent,
//                onToggled = {
//                    Global.settings.EnableOutputMidiCCEvent = it
//                    Global.player.enableCC = it
//                }
//            )
//            itemWithSwitch(
//                name = str(Res.string.set_midiSendPCEvents),
//                description = str(Res.string.set_midiPCEventsDescription),
//                initial = Global.settings.EnableOutputMidiPCEvent,
//                onToggled = {
//                    Global.settings.EnableOutputMidiPCEvent = it
//                    Global.player.enablePC
//                }
//            )
//            itemWithSwitch(
//                name = str(Res.string.set_midiSendPBEvents),
//                description = str(Res.string.set_midiPBEventsDescription),
//                initial = Global.settings.EnableOutputMidiPBEvent,
//                onToggled = {
//                    Global.settings.EnableOutputMidiPBEvent = it
//                    Global.player.enablePB = it
//                }
//            )
//        }
//
//        item(
//            str(Res.string.set_midiMinVelocity),
//            str(Res.string.set_midiMinVelocityDescription)
//        ) {
//            val callback: (Int) -> Unit = {
//                if (it in 0..128) {
//                    Global.settings.VelocityThreshold = it
//                    Global.player.velocityThreshold = it
//                }
//            }
//            CompactOutlinedTextField(
//                modifier = Modifier.size(80.dp, 40.dp),
//                value = Global.settings.VelocityThreshold,
//                onValueChange = callback,
//                onConfirm = { callback(Global.settings.VelocityThreshold) }
//            )
//        }
//    }
//}