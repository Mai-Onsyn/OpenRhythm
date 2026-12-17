package mai_onsyn.open_rhythm.natives

import dev.atsushieno.ktmidi.MidiOutput
import dev.atsushieno.ktmidi.MidiPortConnectionState
import dev.atsushieno.ktmidi.MidiPortDetails
import javax.sound.midi.MidiUnavailableException

class XSynthMidiOutput : MidiOutput {
    private var state = MidiPortConnectionState.CLOSED

    private var handle: Long = -1

    fun open() {
        handle = create()

        if (handle != -1L) {
            state = MidiPortConnectionState.OPEN
        } else {
            throw MidiUnavailableException("Failed to create XSynth output")
        }
    }

    override fun send(
        mevent: ByteArray,
        offset: Int,
        length: Int,
        timestampInNanoseconds: Long
    ) {
        val status = mevent[offset].toInt() and 0xFF
        val data1 = if (length > 1) mevent[offset + 1].toInt() and 0xFF else 0
        val data2 = if (length > 2) mevent[offset + 2].toInt() and 0xFF else 0
        sendEvent(handle, status or (data1 shl 8) or (data2 shl 16))
    }

    override val details: MidiPortDetails
        get() = object : MidiPortDetails {
            override val id: String
                get() = "Internal"
            override val manufacturer: String
                get() = ""
            override val name: String
                get() = "XSynth"
            override val version: String
                get() = "0.4"
            override val midiTransportProtocol: Int
                get() = 0
        }

    override val connectionState: MidiPortConnectionState
        get() = state

    override fun close() {
        destroy(handle)
        state = MidiPortConnectionState.CLOSED
    }

    fun loadSoundFont(path: String) = loadSoundFont(handle, path)

    fun loadSoundFonts(paths: List<String>) = loadSoundFonts(handle, paths.toTypedArray())

    private external fun create(): Long     // -1 if failed

    private external fun destroy(handle: Long): Boolean

    private external fun loadSoundFont(handle: Long, path: String): Boolean

    private external fun loadSoundFonts(handle: Long, paths: Array<String>): Boolean

    private external fun sendEvent(handle: Long, raw: Int): Boolean
}