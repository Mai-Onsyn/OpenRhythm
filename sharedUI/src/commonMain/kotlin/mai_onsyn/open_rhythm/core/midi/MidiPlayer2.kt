package mai_onsyn.open_rhythm.core.midi

import co.touchlab.kermit.Logger
import dev.atsushieno.ktmidi.MidiOutput
import kotlinx.coroutines.*
import kotlinx.coroutines.channels.BufferOverflow
import kotlinx.coroutines.channels.Channel
import mai_onsyn.open_rhythm.bridge.Global
import mai_onsyn.open_rhythm.bridge.loadSf2Lazy
import mai_onsyn.open_rhythm.core.settings.MidiFileSettings
import mai_onsyn.open_rhythm.core.util.NoteBlocker
import mai_onsyn.open_rhythm.core.util.Time
import mai_onsyn.open_rhythm.core.util.nanoAtTick
import mai_onsyn.open_rhythm.core.util.tickAtNanoOffset

class MidiPlayer2(
    var midiOutput: MidiOutput? = null
) {
    enum class State { PLAYING, STOPPED, PAUSED, WAITING }

    private val scope = CoroutineScope(Dispatchers.IO)
    private var senderThread: Job? = null
    private var playbackThread: Job? = null
    private var eventChannel = Channel<ByteArray>(512, BufferOverflow.SUSPEND)

    private var midi: Midi? = null
    private var config: MidiFileSettings? = null
    private var state: State = State.STOPPED
    private val eventList = mutableListOf<MidiEvent>()
    private var playingIndex = 0
    private var offsetTick = 0.0
    private var offsetNanos = 0L
    private var speed = 1.0f
    var enableNote = true
    var enableCC = true
    var enablePC = true
    var enablePB = true
    var interactChannel = 0
    var velocityThreshold = -1

    var practiceMode = false
    var blocker = NoteBlocker()
        private set

    var onCompletion: (() -> Unit)? = null

    // LAZY-LOAD SF2: cargar soundfont solo en primera nota/play para arranque rápido
    private var sf2Loaded = false
    private val sf2LoadLock = Any()

    private fun ensureSf2Loaded() {
        if (!sf2Loaded && Global.settings.SelectedOutputDeviceName == "Gervill") {
            synchronized(sf2LoadLock) {
                if (!sf2Loaded) {
                    val sf2Path = Global.settings.GervillSF2Path
                    if (sf2Path.isNotBlank()) {
                        midiOutput?.let { output ->
                            loadSf2Lazy(output, sf2Path)
                        }
                    }
                    sf2Loaded = true
                }
            }
        }
    }

    init { launchGuardThread() }

    fun setOutput(output: MidiOutput?) {
        stopPlayback()
        senderThread?.cancel()
        this.midiOutput = output
        launchGuardThread()
    }

    fun setMidi(midi: Midi?, config: MidiFileSettings? = null) {
        this.midi = midi
        this.config = config
        reset()
        buildEventSequence(midi)
    }

    fun setMaxChannelSize(size: Int) {
        senderThread?.cancel()
        eventChannel.close()
        eventChannel = Channel(size, BufferOverflow.SUSPEND)
        launchGuardThread()
    }

    val isPlaying: Boolean
        get() = state == State.PLAYING

    val preciseTick: Double
        get() = when (state) {
            State.PLAYING -> lerpTick()
            State.STOPPED, State.PAUSED, State.WAITING -> offsetTick
        }

    fun play() {
        ensureSf2Loaded()
        val pMidi = midi ?: return
        playbackThread?.cancel()
        launchPlaybackThread(pMidi)
        Logger.i { "Player playing: midi name=${pMidi.name}, offset tick=$offsetTick, event count=${eventList.size}" }
    }

    fun pause() {
        stopPlayback()
        if (state == State.PLAYING) {
            offsetTick = preciseTick
        }
        releaseAllNotes()
        state = State.PAUSED
    }

    fun stop() {
        stopPlayback()
        reset()
        state = State.STOPPED
    }

    fun seek(value: Double, percentage: Boolean = true) {
        if (percentage) {
            val totalTicks = midi?.totalTicks ?: return
            seek((totalTicks * value.coerceIn(0.0, 1.0)), false)
        } else {
            if (midi == null) return

            var shouldReplay = false
            if (state == State.PLAYING) {
                shouldReplay = true
                pause()
            }
            this.offsetTick = value
            if (shouldReplay) play()
        }
    }

    fun seek(tick: Long) {
        if (midi == null) return

        var shouldReplay = false
        if (state == State.PLAYING) {
            shouldReplay = true
            pause()
        }
        this.offsetTick = tick.toDouble()
        if (shouldReplay) play()
    }

    fun setSpeed(speed: Float) {
        if (speed <= 0f || this.speed == speed) return
        if (state == State.PLAYING) {
            offsetTick = lerpTick()
            offsetNanos = Time.nanos
            stopPlayback()
            midi?.let { launchPlaybackThread(it, false) }
        }
        this.speed = speed
    }

    fun getSpeed(): Float = speed

    fun noteOn(key: Int, velocity: Int, channel: Int = interactChannel) {
        ensureSf2Loaded()
        if (enableNote) eventChannel.trySend(createMidiMessage(0x90, channel, key, velocity))
    }

    fun noteOff(key: Int, channel: Int = interactChannel) {
        ensureSf2Loaded()
        if (enableNote) eventChannel.trySend(createMidiMessage(0x80, channel, key))
    }

    fun cc(controller: Int, value: Int, channel: Int = interactChannel) {
        ensureSf2Loaded()
        if (enableCC) eventChannel.trySend(createMidiMessage(0xB0, channel, controller, value))
    }

    fun pc(value: Int, channel: Int = interactChannel) {
        ensureSf2Loaded()
        if (enablePC) eventChannel.trySend(createMidiMessage(0xC0, channel, value))
    }

    fun pb(value: Int, channel: Int = interactChannel) {
        ensureSf2Loaded()
        if (enablePB) eventChannel.trySend(createMidiMessage(0xE0, channel, (value and 0x7F), (value shr 7 and 0x7F)))
    }

    fun sendShortEvent(bytes: ByteArray) {
        ensureSf2Loaded()
        eventChannel.trySend(bytes)
    }

    private fun lerpTick(): Double {
        if (midi == null) return 0.0

        // 在offsetTick时 从tick0开始已经过的播放器内时间为
        val baseNano = midi!!.nanoAtTick(offsetTick)
        // 从记录时刻到当前时刻 现实时间差为
        val realDelta = Time.nanos - offsetNanos
        // speed为时间倍率 意味着播放器内时间流逝速度是现实的speed倍 因此这段时间内播放器内增加的时间为
        val playerDelta = (speed * realDelta).toDouble()
        // 当前时刻 从tick0起总共经过的播放器内时间为
        val totalNano = baseNano + playerDelta
        // 用nanoAtTick的反函数tickAtNanoOffset得到当前tick
        val currentTick = midi!!.tickAtNanoOffset(totalNano)

        return currentTick
    }

    private fun buildEventSequence(midi: Midi?) {
        eventList.clear()
        if (midi == null) {
            return
        }

        val velocityCount = HashMap<Int, Int>()
        var noteCount = 0
        var filteredCount = 0

        for ((i, track) in midi.tracks.withIndex()) {
            if (!(config?.trackSettings[i]?.audible ?: true)) continue
            if (enableNote) for (n in track.notes) {
                velocityCount[n.velocity] = (velocityCount[n.velocity] ?: 0) + 1
                noteCount++
                if (n.velocity >= velocityThreshold) {
                    eventList.add(NoteEvent.noteOn(n.tick.toLong(), n.pitch, n.velocity, n.channel))
                    eventList.add(NoteEvent.noteOff(n.tick + n.duration.toLong(), n.pitch, n.velocity, n.channel))
                } else filteredCount++
            }
            val volume = config?.trackSettings[i]?.volume
            if (enableCC) for (event in track.controllerEvents) {
                if (event is MidiCCEvent && event.controller == 7 && volume != null) {
                    eventList.add(MidiCCEvent.of(event.tick, event.channel, event.controller, (event.value + volume).coerceIn(0, 127)))
                }
                else eventList.add(event)
            }
        }

        val topN = 10
        val velocityDist = velocityCount.entries
            .sortedByDescending { it.value }
            .take(topN)
            .joinToString(", ") { "${it.key}:${it.value}" }
        if (noteCount != 0) {
            Logger.d { "Velocity distribution (top $topN) [$velocityDist]" }
            Logger.i { "Filtered $filteredCount of $noteCount (${filteredCount.toFloat() / noteCount * 100}%) notes which's velocity less than $velocityThreshold" }
        }

        Logger.i { "Built ${eventList.size} events for MIDI ${midi.name}" }
        eventList.sortWith(compareBy({ it.tick }, { it.order }))
    }

    private fun launchGuardThread() {
        senderThread = scope.launch {
//            var count = 0L
//            var sendTotalNs = 0L
//            var slowSendCount = 0L
//            var lastReport = Time.nanos

            for (msg in eventChannel) {
//                val t0 = Time.nanos
                try {
                    midiOutput?.send(msg, 0, msg.size, 0)
                } catch (e: Exception) {
                    Logger.e { "Error while sending message: ${e.message}" }
                }
//                val dt = Time.nanos - t0
//
//                sendTotalNs += dt
//                if (dt > 5_000_000L) slowSendCount++
//                count++
//
//                val now = Time.nanos
//                if (now - lastReport >= 1_000_000_000L) {
//                    Logger.i {
//                        "sent=${count}/s, avgSend=${sendTotalNs / count / 1000}us, " +
//                                "slow(>5ms)=$slowSendCount, channelEmpty=${count == 0L}"
//                    }
//                    count = 0; sendTotalNs = 0; slowSendCount = 0; lastReport = now
//                }
            }
        }
    }

    private fun launchPlaybackThread(midi: Midi, doClearTask: Boolean = true) {
        playbackThread = scope.launch {
            if (doClearTask) sendPreplayStatus(midi, offsetTick)
            state = State.PLAYING

            var startNanos = Time.nanos
            var startMidiNanos = midi.nanoAtTick(offsetTick)

            offsetNanos = startNanos
            playingIndex = eventList.indexOfFirst { it.tick >= offsetTick }.coerceAtLeast(0)

            val currTickEvents = mutableListOf<MidiEvent>()
            while (isActive && state == State.PLAYING) {
                ensureActive()
                if (playingIndex >= eventList.size) {
                    state = State.PAUSED
                    onCompletion?.invoke()
                    break
                }
                currTickEvents.clear()
                currTickEvents.add(eventList[playingIndex])
                val eventTick = currTickEvents.first().tick
                while (++playingIndex < eventList.size && eventList[playingIndex].tick == eventTick) {
                    currTickEvents.add(eventList[playingIndex])
                }

                val targetMidiDelta = midi.nanoAtTick(eventTick) - startMidiNanos
                val targetRealDelta = (targetMidiDelta / speed).toLong()

                val remainingNanos = targetRealDelta - (Time.nanos - startNanos)

                if (remainingNanos > 0 && !wait(remainingNanos)) {
                    break
                }

                offsetTick = eventTick.toDouble()
                offsetNanos = Time.nanos
                if (practiceMode) {
                    val notes = currTickEvents.filter { it is NoteEvent && it.on }
                    if (notes.isNotEmpty()) {
                        offsetTick++
                        state = State.WAITING
                        blocker.await(notes.mapTo(mutableSetOf()) { (it as NoteEvent).pitch })

                        startNanos = Time.nanos
                        startMidiNanos = midi.nanoAtTick(offsetTick)
                        offsetNanos = Time.nanos
                        state = State.PLAYING
                        blocker.clear()
                    }
                } else {
                    currTickEvents.forEach {
                        ensureActive()
                        try {
                            eventChannel.send(it.event)
                        } catch (e: Exception) {
                            Logger.w { "Failed to send MIDI event: ${e.message}" }
                            break
                        }
                    }
                }
            }
        }
    }

    private suspend fun wait(nanos: Long): Boolean {
        var shouldContinue = true
        Time.waitNanos(nanos) { shouldContinue = false }
        return shouldContinue
    }

    private fun stopPlayback() {
        playbackThread?.cancel()
        playbackThread = null
    }

    private fun createMidiMessage(status: Int, channel: Int, data1: Int, data2: Int? = null): ByteArray {
        val byte1 = (status or channel).toByte()
        val byte2 = data1.toByte()
        return if (data2 != null) byteArrayOf(byte1, byte2, data2.toByte()) else byteArrayOf(byte1, byte2)
    }

    /**
     * 释放所有音符并松开踏板
     */
    private fun releaseAllNotes() {
        for (i in 0..15) {
            cc(123, 0, i)
            cc(64, 0, i)
        }
    }

    /**
     * 释放所有音符
     * 同时重置所有通道的乐器为钢琴 重置PB 重置CC
     */
    private fun reset() {
        for (i in 0..15) {
            pc(0, i)
            pb(8192, i)
            cc(123, 0, i)
            cc(121, 0, i)
        }
    }

    private fun sendPreplayStatus(midi: Midi, tick: Double) {
        val range = tick.toInt()..tick.toInt()
        reset()
        midi.tracks.forEachIndexed { index, track ->
            pc(config?.trackSettings[index]?.inst ?: track.trackInst, track.trackChannel)
        }
        for (i in 0..15) {
            midi.ccChangeTimeline[i].getInterval(range).forEach {
                if (it.controller == 7) cc(it.controller, (it.value + (config?.trackSettings[i]?.volume ?:0)).coerceIn(0, 127), i)
                else cc(it.controller, it.value, i)
            }
//            midi.pcChangeTimeline[i].getInterval(range).forEach {
//                pc(it.value, i)
//            }
            midi.pbChangeTimeline[i].getInterval(range).forEach {
                pb(it.value, i)
            }
//            cc(7, 127, i)
        }
    }
}