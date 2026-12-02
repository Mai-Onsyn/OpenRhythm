import mai_onsyn.open_rhythm.natives.NativeUtils
import kotlin.test.Test

class JNITest {
    @Test
    fun test() {
        System.loadLibrary("../jni/cmake-build-release/open_rhythm_jni")

        val midi = NativeUtils.parseMidiNative(byteArrayOf(0xC0.toByte()))
        println(midi)
    }
}