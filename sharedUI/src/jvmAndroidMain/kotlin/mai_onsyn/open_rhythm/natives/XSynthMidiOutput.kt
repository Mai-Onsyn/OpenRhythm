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
        if (mevent.size == 3)
            sendEvent(handle, (mevent[0].toUInt() + (mevent[1].toUInt() shl 8) + (mevent[2].toUInt() shl 16)).toInt())
        else if (mevent.size == 2)
            sendEvent(handle, (mevent[0].toUInt() + mevent[1].toUInt() shl 8).toInt())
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

    private external fun create(): Long     // -1 if failed

    private external fun destroy(handle: Long): Boolean

    private external fun loadSoundFont(handle: Long, path: String): Boolean

    private external fun sendEvent(handle: Long, raw: Int): Boolean
}