import androidx.compose.runtime.remember
import androidx.compose.ui.input.key.Key
import androidx.compose.ui.input.key.KeyEventType
import androidx.compose.ui.input.key.key
import androidx.compose.ui.input.key.type
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.Window
import androidx.compose.ui.window.WindowPlacement
import androidx.compose.ui.window.application
import androidx.compose.ui.window.rememberWindowState
import co.touchlab.kermit.Logger
import kotlinx.coroutines.runBlocking
import mai_onsyn.compose_gl.ComposeGL
import mai_onsyn.compose_gl.config.DesktopSurfaceMode
import mai_onsyn.open_rhythm.bridge.Global
import mai_onsyn.open_rhythm.bridge.keyEventDispatcher
import mai_onsyn.open_rhythm.core.log.LogManager
import mai_onsyn.open_rhythm.ui.App
import java.awt.Dimension

fun main() {
    LogManager.initialize()
    if (Global.settings.WaterfallRenderingMode == 2) {
        System.setProperty("skiko.renderApi", "OPENGL")
        ComposeGL.desktopSurfaceMode = DesktopSurfaceMode.SharedTexture
        Logger.i { "Using OpenGL rendering backend" }
    }

    runBlocking { Global.initializeOutputs() }

    application {
        val pressedKey = remember { mutableSetOf<Key>() }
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
                if (it.type == KeyEventType.KeyDown) {
                    if (!pressedKey.contains(it.key)) {
                        keyEventDispatcher?.push(it)
                        pressedKey.add(it.key)
                    }

                    if (it.key == Key.F11) {
                        if (windowState.placement != WindowPlacement.Fullscreen)
                            windowState.placement = WindowPlacement.Fullscreen
                        else windowState.placement = WindowPlacement.Floating
                    }
                } else if (it.type == KeyEventType.KeyUp) {
                    if (pressedKey.contains(it.key)) {
                        keyEventDispatcher?.push(it)
                        pressedKey.remove(it.key)
                    }
                }
                false
            }
        ) {
            window.minimumSize = Dimension(480, 320)
            App()
        }
    }
}