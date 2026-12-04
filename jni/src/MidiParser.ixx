module;
#include <cstdint>
#include <print>
#include <jni.h>
export module MidiParser;
import MidiReader;

export jobject parseMidi(const uint8_t* bytes, const size_t size, int drumNoteMiniumDuration, int basicNoteMiniumDuration) {
    MidiReader reader(bytes, size);

    MidiHeader header{};
    if (!reader.readHeader(header)) return nullptr;

    std::printf("format=%u tracks=%u division=%u\n", header.format, header.numberOfTracks, header.division);

    while (reader.hasNextTrack()) {
        if (!reader.nextTrack()) break;

        MidiEventView ev{};
        uint64_t absTime = 0;

        while (reader.hasNextEvent()) {
            if (!reader.nextEvent(ev)) break;
            absTime += ev.deltaTime;

            if (ev.isMeta() && ev.metaType == 0x2F)
                break;

            printf("time=%llu type=%u %s\n", absTime, ev.type, ev.isMeta() ? "meta" : "data");
        }
    }
    return nullptr;
}