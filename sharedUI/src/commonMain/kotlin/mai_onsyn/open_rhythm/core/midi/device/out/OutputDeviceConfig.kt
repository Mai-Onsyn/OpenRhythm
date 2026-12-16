package mai_onsyn.open_rhythm.core.midi.device.out

import kotlinx.serialization.Serializable

@Serializable
sealed interface OutputDeviceConfig {
    data object None : OutputDeviceConfig

    @Serializable
    data class Gervill(
        val soundFonts: List<String> = emptyList(),
    ) : OutputDeviceConfig

    @Serializable
    data class XSynth(
        val soundFonts: List<String> = emptyList(),
    ) : OutputDeviceConfig
}