import mai_onsyn.open_rhythm.natives.JNIStatus
import mai_onsyn.open_rhythm.natives.NativeUtils
import mai_onsyn.open_rhythm.natives.XSynthMidiOutput
import kotlin.test.Test

class XSynthTest {
    @Test
    fun testXSynth() {
//        if (!JNIStatus.loaded) return
        System.loadLibrary("../jni/binaries/windows-x64/xsynth")
        System.loadLibrary("../jni/binaries/windows-x64/open_rhythm_jni")
        val output = XSynthMidiOutput()
        output.open()
        output.loadSoundFont("E:/Library/SF2/SF2_SoundFonts-master/Roland_SC-88.sf2")

//        output.send(byteArrayOf(0x90 shl 4 and 0))
    }
}