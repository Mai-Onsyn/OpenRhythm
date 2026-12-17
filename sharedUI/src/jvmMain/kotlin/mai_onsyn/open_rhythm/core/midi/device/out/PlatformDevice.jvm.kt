package mai_onsyn.open_rhythm.core.midi.device.out

import co.touchlab.kermit.Logger
import dev.atsushieno.ktmidi.MidiOutput
import java.io.File
import javax.sound.midi.MidiSystem
import javax.sound.midi.Synthesizer

fun getDeviceReflect(output: MidiOutput): Synthesizer? {
    val portField = output.javaClass.getDeclaredField("port").apply {
        isAccessible = true
    }
    val port = portField.get(output) ?: return null

    val deviceField = port.javaClass.getDeclaredField("device").apply {
        isAccessible = true
    }
    return deviceField.get(port) as? Synthesizer
}

actual fun setupGervill(output: MidiOutput, soundFonts: List<String>) {
    val device = getDeviceReflect(output) ?: throw IllegalArgumentException("Input midi output $output is NOT a Gervill synthesizer")

    val files = soundFonts.mapNotNull { path ->
        val file = File(path)
        if (!file.exists()) {
            Logger.w { "Soundfont $path does not exist" }
            return@mapNotNull null
        }
        file
    }
    if (files.isEmpty()) {
        Logger.e { "No available soundfonts to load" }
        return
    }
    if (!device.isOpen) device.open()

    device.defaultSoundbank?.let { defaultSb ->
        device.unloadAllInstruments(defaultSb)
    }

    val failed = mutableListOf<File>()
    files.forEach { file ->
        try {
            val soundbank = MidiSystem.getSoundbank(file)
            val success = device.loadAllInstruments(soundbank)
            Logger.i { "Soundfont \"${file.absolutePath}\" loaded: $success, internal instruments count: ${device.loadedInstruments.size}" }
            if (!success) failed.add(file)
        } catch (e: Exception) {
            Logger.e(e) { "Failed to load soundbank: ${file.absolutePath}" }
            failed.add(file)
        }
    }

    if (failed.isNotEmpty()) {
        Logger.w {
            StringBuilder("There has ${failed.size} files not loaded: ").apply {
                failed.forEach { append("\n${it.absolutePath}") }
            }.toString()
        }
    } else Logger.i { "Loaded ${files.size} soundfonts" }
}

actual fun unloadGervill(output: MidiOutput) {
    getDeviceReflect(output)?.let {
        it.unloadAllInstruments(it.defaultSoundbank)
        it.close()
    }
}