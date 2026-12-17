package mai_onsyn.open_rhythm.ui.pages.setting.categories.midi

import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Checkbox
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.rotate
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.pointer.PointerIcon
import androidx.compose.ui.input.pointer.pointerHoverIcon
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import co.touchlab.kermit.Logger
import kotlinx.coroutines.launch
import mai_onsyn.open_rhythm.bridge.Global
import mai_onsyn.open_rhythm.ui.icons.ic_refresh
import mai_onsyn.open_rhythm.ui.modules.PrimaryOperationButton
import mai_onsyn.open_rhythm.ui.modules.midi_flow.AppDefaultMidiKeyboard
import mai_onsyn.open_rhythm.ui.utility.BindInputDeviceEvents

const val UNKNOWN_DEVICE = "Unknown Device"

@Composable
fun MidiSettings() {
    Box(Modifier.fillMaxSize()) {
        Column(
            modifier = Modifier
                .align(Alignment.Center)
                .verticalScroll(rememberScrollState())
                .padding(8.dp),
            verticalArrangement = Arrangement.spacedBy(24.dp),
            horizontalAlignment = Alignment.CenterHorizontally
        ) {
            MidiInputSettings()
            MidiOutputSettings()
            TrackAndChannel()

            TestKeyboard()
        }
    }
}

@Composable
fun RefreshDeviceButton(
    onRefresh: () -> Unit,
) {
    var iconRotation by remember { mutableStateOf(0f) }
    val iconRotationValue by animateFloatAsState(iconRotation, tween(durationMillis = 1000))

    val scope = rememberCoroutineScope()
    IconButton(
        onClick = {
            iconRotation += 360
            scope.launch {
                onRefresh()
                Logger.d { "Refreshed device list" }
            }
        },
        shape = CircleShape,
        modifier = Modifier.pointerHoverIcon(PointerIcon.Hand)
    ) {
        Icon(
            imageVector = ic_refresh,
            contentDescription = "Refresh",
            tint = MaterialTheme.colorScheme.primary,
            modifier = Modifier
                .size(24.dp)
                .rotate(iconRotationValue)
        )
    }
}

@Composable
private fun TestKeyboard() {
    Surface(
        modifier = Modifier
            .padding(bottom = 4.dp)
            .fillMaxWidth()
            .aspectRatio(Global.settings.KeyboardAspectRatio),
        shadowElevation = 4.dp
    ) {
        val userActiveKeys = remember { mutableStateMapOf<Int, Color>() }
        AppDefaultMidiKeyboard(
            modifier = Modifier
                .fillMaxSize(),
            minPitch = 21,
            maxPitch = 108,
            userActiveKey = userActiveKeys,
            onPress = { pitch, velocity ->
                userActiveKeys[pitch] = Global.settings.MidiInteractionColor
                Global.player.noteOn(pitch, velocity)
            },
            onRelease = {
                userActiveKeys.remove(it)
                Global.player.noteOff(it)
            }
        )

        BindInputDeviceEvents(userActiveKeys)
    }
}


@Composable
fun MidiDeviceConfigDialog(
    devices: List<UIDevice>,
    onToggle: (UIDevice, Boolean) -> Unit,
    onConfirm: () -> Unit = {},
    title: String = "",
    modifier: Modifier = Modifier,
    loading: Boolean = false,
    onRefresh: () -> Unit,
    editor: @Composable (UIDevice) -> Unit
) {
    Box(modifier = modifier.widthIn(max = 580.dp)) {
        Column {
            Text(
                text = title,
                style = MaterialTheme.typography.titleLarge,
                modifier = Modifier.padding(horizontal = 24.dp, vertical = 16.dp)
            )

            HorizontalDivider()

            if (devices.isEmpty()) {
                Box(
                    modifier = Modifier.width(280.dp).height(120.dp),
                    contentAlignment = Alignment.Center
                ) {
                    Text(
                        text = "No $title found!",
                        style = MaterialTheme.typography.bodyMedium,
                        color = MaterialTheme.colorScheme.onSurfaceVariant
                    )
                }
            } else {
                LazyColumn(
                    modifier = Modifier
                        .fillMaxWidth()
                        .padding(vertical = 8.dp, horizontal = 16.dp)
                        .heightIn(max = 320.dp),
                    contentPadding = PaddingValues(vertical = 4.dp)
                ) {
                    items(items = devices, key = { it.id }) { device ->
                        DeviceRow(
                            id = device.id,
                            name = device.name,
                            editor = { editor(device) },
                            checked = device.enabled,
                            onCheckedChange = { onToggle(device, it) }
                        )
                    }
                }
            }

            HorizontalDivider()

            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(horizontal = 24.dp, vertical = 16.dp),
                horizontalArrangement = Arrangement.End
            ) {
                RefreshDeviceButton(onRefresh)
                Spacer(Modifier.width(8.dp))
                PrimaryOperationButton("Confirm") { onConfirm() }
            }
        }

        if (loading) {
            Box(
                modifier = Modifier
                    .matchParentSize()
                    .background(
                        MaterialTheme.colorScheme.surface.copy(alpha = 0.6f),
                        MaterialTheme.shapes.medium
                    )
                    .pointerInput(Unit) {
                        awaitPointerEventScope {
                            while (true) {
                                awaitPointerEvent().changes.forEach { it.consume() }
                            }
                        }
                    },
                contentAlignment = Alignment.Center
            ) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    CircularProgressIndicator(Modifier.size(32.dp))
                    Spacer(Modifier.width(16.dp))
                    Text(
                        text = "Loading...",
                        style = MaterialTheme.typography.titleMedium
                    )
                }
            }
        }
    }
}

@Composable
fun DeviceRow(
    id: String,
    name: String,
    editor: @Composable () -> Unit,
    checked: Boolean,
    onCheckedChange: (Boolean) -> Unit
) {
    Surface(
        onClick = {
            onCheckedChange(!checked)
        },
        color = Color.Transparent,
        shape = MaterialTheme.shapes.medium,
        modifier = Modifier.pointerHoverIcon(PointerIcon.Hand)
    ) {
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .padding(16.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.SpaceBetween
        ) {
            Column {
                Text(
                    text = name,
                    style = MaterialTheme.typography.bodyMedium,
                    fontWeight = if (checked) FontWeight.Bold else FontWeight.Normal,
                    color = if (checked) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.onSurface,
                    modifier = Modifier.padding(end = 16.dp)
                )
                Text(
                    text = id,
                    style = MaterialTheme.typography.labelMedium,
                    color = MaterialTheme.colorScheme.secondary
                )
            }
            Row(verticalAlignment = Alignment.CenterVertically) {
                editor()
                Spacer(Modifier.width(16.dp))
                Checkbox(
                    checked = checked,
                    onCheckedChange = {
                        onCheckedChange(!checked)
                    }
                )
            }
        }
    }
}