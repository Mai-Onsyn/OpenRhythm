package mai_onsyn.open_rhythm.ui

import androidx.compose.ui.awt.ComposeWindow
import co.touchlab.kermit.Logger
import com.sun.jna.Pointer
import com.sun.jna.platform.win32.User32
import com.sun.jna.platform.win32.WinDef
import com.sun.jna.platform.win32.WinUser

/**
 * Borderless fullscreen for Windows, done directly on the existing HWND (Win32 via JNA).
 *
 * It removes the caption/frame styles and resizes the window to cover the whole monitor,
 * which is what browsers do on F11. The window is never recreated, so the rendering
 * surface (including the OpenGL one) is left untouched.
 *
 * Must be called on the UI thread, and only on Windows (callers check the OS).
 */
object BorderlessFullscreen {
    private var savedStyle: Int? = null
    private var savedRect: WinDef.RECT? = null

    fun enter(window: ComposeWindow) {
        if (isActive()) return

        val handle = window.windowHandle
        if (handle == 0L) {
            Logger.w { "Borderless fullscreen skipped: window has no native handle yet" }
            return
        }

        val u = User32.INSTANCE
        val hwnd = WinDef.HWND(Pointer(handle))

        val style = u.GetWindowLong(hwnd, WinUser.GWL_STYLE)
        if (style == 0) {
            Logger.w { "Borderless fullscreen skipped: could not read the window style" }
            return
        }
        val rect = WinDef.RECT()
        if (u.GetWindowRect(hwnd, rect).toString() != "true") {
            Logger.w { "Borderless fullscreen skipped: GetWindowRect failed" }
            return
        }
        val monitor = u.MonitorFromWindow(hwnd, WinUser.MONITOR_DEFAULTTONEAREST)
        val info = WinUser.MONITORINFO()
        info.cbSize = info.size()
        if (u.GetMonitorInfo(monitor, info).toString() != "true") {
            Logger.w { "Borderless fullscreen skipped: GetMonitorInfo failed" }
            return
        }
        val r = info.rcMonitor

        // Everything was read successfully: only now change the window.
        savedStyle = style
        savedRect = rect
        u.SetWindowLong(hwnd, WinUser.GWL_STYLE, style and (WinUser.WS_CAPTION or WinUser.WS_THICKFRAME).inv())
        u.SetWindowPos(
            hwnd,
            WinDef.HWND(Pointer.NULL), // HWND_TOP = 0
            r.left, r.top,
            r.right - r.left,
            r.bottom - r.top,
            WinUser.SWP_FRAMECHANGED or WinUser.SWP_SHOWWINDOW
        )
    }

    fun exit(window: ComposeWindow) {
        val savedStyleValue = savedStyle ?: return
        val savedRectValue = savedRect ?: return

        val handle = window.windowHandle
        if (handle == 0L) return

        val u = User32.INSTANCE
        val hwnd = WinDef.HWND(Pointer(handle))
        u.SetWindowLong(hwnd, WinUser.GWL_STYLE, savedStyleValue)
        u.SetWindowPos(
            hwnd,
            WinDef.HWND(Pointer.createConstant(-2)), // HWND_NOTOPMOST
            savedRectValue.left, savedRectValue.top,
            savedRectValue.right - savedRectValue.left,
            savedRectValue.bottom - savedRectValue.top,
            WinUser.SWP_FRAMECHANGED or WinUser.SWP_SHOWWINDOW
        )
        savedStyle = null
        savedRect = null
    }

    fun isActive(): Boolean = savedStyle != null
}