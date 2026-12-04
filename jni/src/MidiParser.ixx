module;
#include <cstdint>
#include <print>
#include <jni.h>
export module MidiParser;
import MidiReader;

constexpr int CC_EVENT_SIZE = 6;    // tick[4] + controller[1] + value[1]
constexpr int PC_EVENT_SIZE = 5;    // tick[4] + value[1]
constexpr int PB_EVNET_SIZE = 6;    // tick[4] + value[2]
constexpr int NOTE_EVENT_SIZE = 6;  // tick[4] + pitch[1] + velocity[1](0 = note off)

struct EventCounter {
    uint32_t ccCount[16]{};
    uint32_t pcCount[16]{};
    uint32_t pbCount[16]{};
    uint64_t noteEventCount[16]{};
    uint32_t tempoCount = 0;
    uint32_t timeSignatureCount = 0;
};

EventCounter countMidiEvents(MidiReader& reader) {
    EventCounter counter;
    MidiEventView ev;
    while (reader.hasNextTrack()) {
        if (!reader.nextTrack()) break;

        while (reader.hasNextEvent()) {
            if (!reader.nextEvent(ev)) break;

            const uint8_t evType = ev.status & 0xF0;
            const uint8_t channel = ev.status & 0x0F;
            if (evType == 0x80 || evType == 0x90) counter.noteEventCount[channel]++;
            else if (evType == 0xB0) counter.ccCount[channel]++;
            else if (evType == 0xC0) counter.pcCount[channel]++;
            else if (evType == 0xE0) counter.pbCount[channel]++;
            else if (ev.isMeta()) {
                if (ev.metaType == 0x51) counter.tempoCount++;
                else if (ev.metaType == 0x58) counter.timeSignatureCount++;
            }
        }
    }
    return counter;
}

export jobject parseMidi(JNIEnv* env, const uint8_t* bytes, const size_t size, const int drumNoteMiniumDuration, const int basicNoteMiniumDuration, const std::string name, const std::string path) {
    MidiReader reader(bytes, size);

    MidiHeader header;
    if (!reader.readHeader(header)) return nullptr;

    const EventCounter counter = countMidiEvents(reader);

    // uint8_t** ccEvents = new uint8_t*[16]();
    // uint8_t** pcEvents = new uint8_t*[16]();
    // uint8_t** pbEvents = new uint8_t*[16]();
    // uint8_t** noteEvents = new uint8_t*[16]();
    // uint8_t* tempoEvents = new uint8_t;
    // uint8_t* timeSignatureEvents = new uint8_t;

    for (int i = 0; i < 16; ++i) {
        printf("channel %u, cc=%u, pc=%u, pb=%u, ne=%llu\n", i, counter.ccCount[i], counter.pcCount[i], counter.pbCount[i], counter.noteEventCount[i]);
    }
    printf("tempos=%u, ts=%u\n", counter.tempoCount, counter.timeSignatureCount);
    return nullptr;
}