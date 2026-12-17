package mai_onsyn.open_rhythm.core.midi.device.out

import kotlinx.serialization.KSerializer
import kotlinx.serialization.Serializable
import kotlinx.serialization.builtins.MapSerializer
import kotlinx.serialization.builtins.serializer
import kotlinx.serialization.descriptors.SerialDescriptor
import kotlinx.serialization.encoding.Decoder
import kotlinx.serialization.encoding.Encoder

@Serializable
sealed interface OutputDeviceConfig {
    @Serializable
    data object None : OutputDeviceConfig

    @Serializable
    data class Gervill(
        val soundFonts: List<String> = emptyList(),
    ) : OutputDeviceConfig

    @Serializable
    data class XSynth(
        val soundFonts: List<String> = emptyList(),
    ) : OutputDeviceConfig

    companion object {
        fun mapSerializer(): KSerializer<Map<String, OutputDeviceConfig>> = MapSerializerImpl

        object MapSerializerImpl : KSerializer<Map<String, OutputDeviceConfig>> {
            private val delegate = MapSerializer(
                String.serializer(),
                serializer()
            )

            override val descriptor: SerialDescriptor = delegate.descriptor

            override fun serialize(
                encoder: Encoder,
                value: Map<String, OutputDeviceConfig>
            ) {
                delegate.serialize(
                    encoder,
                    value.filterValues { it != None }
                )
            }

            override fun deserialize(
                decoder: Decoder
            ): Map<String, OutputDeviceConfig> =
                delegate.deserialize(decoder)
                    .filterValues { it != None }
        }
    }
}