import mai_onsyn.open_rhythm.core.util.Time
import mai_onsyn.open_rhythm.natives.NativeUtils
import java.nio.file.Files
import java.nio.file.Paths
import kotlin.test.Test

class JNITest {
    @Test
    fun test() {
        System.loadLibrary("../jni/binaries/windows-x64/open_rhythm_jni")

//        val bytes = Files.readAllBytes(Paths.get("D:\\Users\\Desktop\\Files\\voice\\MIDI\\MIDI-Finished\\Black MIDI\\BadApple TU Ver 1.2.mid"))
        val bytes = Files.readAllBytes(Paths.get("../sharedUI/src/commonMain/composeResources/files/The sea reflecting my hometown star.mid"))
        val s = Time.nanos
        val midi = NativeUtils.parseMidiNative(bytes, "", "", 480, 720)
        println("cost ${(Time.nanos - s) / 1000000.0} ms")
        println(midi)
    }
}