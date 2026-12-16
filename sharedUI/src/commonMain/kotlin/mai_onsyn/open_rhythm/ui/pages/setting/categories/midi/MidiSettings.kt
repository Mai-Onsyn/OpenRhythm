package mai_onsyn.open_rhythm.ui.pages.setting.categories.midi

import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.rotate
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.pointer.PointerIcon
import androidx.compose.ui.input.pointer.pointerHoverIcon
import androidx.compose.ui.unit.dp
import co.touchlab.kermit.Logger
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.launch
import mai_onsyn.open_rhythm.bridge.Global
import mai_onsyn.open_rhythm.ui.icons.ic_refresh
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
    scope: CoroutineScope,
    onRefresh: () -> Unit,
) {
    var iconRotation by remember { mutableStateOf(0f) }
    val iconRotationValue by animateFloatAsState(iconRotation, tween(durationMillis = 1000))
    IconButton(
        onClick = {
            iconRotation += 360
            scope.launch {
//                Global.refreshMidiAccess()
//                Global.outputManager.refreshDevices()
                onRefresh()
                Logger.d { "Refreshed device list" }
            }
        },
        shape = MaterialTheme.shapes.small,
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