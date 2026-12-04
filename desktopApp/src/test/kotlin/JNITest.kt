import mai_onsyn.open_rhythm.natives.NativeUtils
import java.nio.file.Files
import java.nio.file.Paths
import kotlin.test.Test

class JNITest {
    @Test
    fun test() {
        System.loadLibrary("../jni/binaries/windows-x64/open_rhythm_jni")

        val bytes = Files.readAllBytes(Paths.get("../sharedUI/src/commonMain/composeResources/files/The sea reflecting my hometown star.mid"))
        val midi = NativeUtils.parseMidiNative(bytes)
        println(midi)
    }
}