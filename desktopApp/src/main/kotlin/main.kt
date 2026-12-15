import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.remember
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.setValue
import androidx.compose.ui.input.key.Key
import androidx.compose.ui.input.key.KeyEventType
import androidx.compose.ui.input.key.key
import androidx.compose.ui.input.key.type
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.DpSize
import androidx.compose.ui.window.Window
import androidx.compose.ui.window.WindowPlacement
import androidx.compose.ui.window.WindowPosition
import androidx.compose.ui.window.application
import androidx.compose.ui.window.rememberWindowState
import co.touchlab.kermit.Logger
import mai_onsyn.compose_gl.ComposeGL
import mai_onsyn.compose_gl.config.DesktopSurfaceMode
import mai_onsyn.open_rhythm.bridge.Global
import mai_onsyn.open_rhythm.bridge.keyEventDispatcher
import mai_onsyn.open_rhythm.core.log.LogManager
import mai_onsyn.open_rhythm.ui.App
import mai_onsyn.open_rhythm.ui.BorderlessFullscreen
import java.awt.Dimension
import java.awt.Toolkit

fun main() {
    LogManager.initialize()
    if (Global.settings.WaterfallRenderingMode == 2) {
        System.setProperty("skiko.renderApi", "OPENGL")
        ComposeGL.desktopSurfaceMode = DesktopSurfaceMode.SharedTexture
        Logger.i { "Using OpenGL rendering backend" }
    }

    application {
        val pressedKey = remember { mutableSetOf<Key>() }
        val lastKeyTime = remember { mutableStateOf(0L) }

        // Borderless fullscreen state
        val isFullscreen = remember { mutableStateOf(false) }

        // Saved window state for restore
        val savedX = remember { mutableStateOf(0) }
        val savedY = remember { mutableStateOf(0) }
        val savedWidth = remember { mutableStateOf(800) }
        val savedHeight = remember { mutableStateOf(600) }
        val savedPlacement = remember { mutableStateOf(WindowPlacement.Floating) }

        // Store reference to the ComposeWindow for fullscreen toggle
        val composeWindowRef = remember { mutableStateOf<androidx.compose.ui.awt.ComposeWindow?>(null) }

        val windowState = rememberWindowState(width = 800.dp, height = 600.dp)

        Window(
            title = "Open Rhythm",
            state = windowState,
            onCloseRequest = {
                Thread.sleep(10)
                exitApplication()
            },
            icon = painterResource("icons/OpenRhythm.png"),
            onPreviewKeyEvent = {
                val now = System.currentTimeMillis()
                val isRepeat = (now - lastKeyTime.value) < 100
                lastKeyTime.value = now

                // Handle F11 on KeyDown (ignore auto-repeat)
                if (it.type == KeyEventType.KeyDown && it.key == Key.F11 && !isRepeat) {
                    if (!isFullscreen.value) {
                        // ENTER FULLSCREEN: save state, then use JNA for borderless fullscreen
                        savedX.value = windowState.position.x.value.toInt()
                        savedY.value = windowState.position.y.value.toInt()
                        savedWidth.value = windowState.size.width.value.toInt()
                        savedHeight.value = windowState.size.height.value.toInt()
                        savedPlacement.value = windowState.placement

                        // Use BorderlessFullscreen utility
                        composeWindowRef.value?.let { BorderlessFullscreen.enter(it) }
                        isFullscreen.value = true
                        Global.settings.WindowFullscreen = true
                    } else {
                        // EXIT FULLSCREEN: restore everything
                        composeWindowRef.value?.let { BorderlessFullscreen.exit(it) }
                        windowState.placement = savedPlacement.value
                        windowState.position = WindowPosition(savedX.value.dp, savedY.value.dp)
                        windowState.size = DpSize(savedWidth.value.dp, savedHeight.value.dp)
                        isFullscreen.value = false
                        Global.settings.WindowFullscreen = false
                    }
                    true
                } else if (it.type == KeyEventType.KeyDown) {
                    if (!pressedKey.contains(it.key)) {
                        keyEventDispatcher?.push(it)
                        pressedKey.add(it.key)
                    }
                    false
                } else if (it.type == KeyEventType.KeyUp) {
                    if (pressedKey.contains(it.key)) {
                        keyEventDispatcher?.push(it)
                        pressedKey.remove(it.key)
                    }
                    false
                } else {
                    false
                }
            }
        ) {
            // Capture ComposeWindow reference for fullscreen toggle
            val composeWindow = window as? androidx.compose.ui.awt.ComposeWindow
            composeWindowRef.value = composeWindow

            // Restore fullscreen state from settings
            LaunchedEffect(Unit) {
                if (Global.settings.WindowFullscreen) {
                    composeWindowRef.value?.let { BorderlessFullscreen.enter(it) }
                    isFullscreen.value = true
                }
            }

            window.minimumSize = Dimension(480, 320)
            App()
        }
    }
}