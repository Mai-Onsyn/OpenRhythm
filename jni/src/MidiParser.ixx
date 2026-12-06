module;
#include <algorithm>
#include <array>
#include <cstdint>
#include <jni.h>
#include <print>
#include <vector>
export module MidiParser;
import MidiReader;
import JNIApi;

using std::vector;
using std::array;
using std::string;

constexpr int CC_EVENT_SIZE = 6;    // tick[4] + controller[1] + value[1]
constexpr int PC_EVENT_SIZE = 5;    // tick[4] + value[1]
constexpr int PB_EVNET_SIZE = 6;    // tick[4] + value[2]
constexpr int NOTE_EVENT_SIZE = 6;  // tick[4] + pitch[1] + velocity[1](0 = note off)

struct TempoEvent {
    int64_t tick;   // 对齐用memcmp
    double value;
};

struct TimeSignatureEvent {
    int32_t tick;
    int16_t numerator;
    int16_t denominator;
};

struct NoteEvent {
    int32_t tick;
    int16_t pitch;
    int16_t velocity;    // 0 = Note OFF
};

struct CCEvent {
    int32_t tick;
    int16_t controller;
    int16_t value;
};

struct SimpleEvent {
    int32_t tick;
    int32_t value;
};

struct TrackRange {
    int32_t min;
    int32_t max;
    int32_t pcValue;
    int32_t originalTrackIdx;
    int32_t channel;
};

struct EventCounter {
    uint64_t pitchOnCount[128]{};
    vector<array<uint64_t, 16>> trackOnCount{};
    vector<array<uint64_t, 16>> trackOffCount{};
    vector<array<uint64_t, 16>> trackFirstTick{};
    vector<array<uint64_t, 16>> trackLastTick{};

    void reserve(const size_t size) {
        trackOnCount.resize(size);
        trackOffCount.resize(size);
        trackFirstTick.resize(size);
        trackLastTick.resize(size);
        for (size_t i = 0; i < size; i++) {
            trackOnCount.emplace_back(array<uint64_t, 16>{});
            trackOffCount.emplace_back(array<uint64_t, 16>{});
            trackFirstTick.emplace_back(array<uint64_t, 16>{});
            trackLastTick.emplace_back(array<uint64_t, 16>{});
        }
    }
};

template <typename T>
void sortAndSimplify(std::vector<T>& v) {
    std::ranges::sort(v, {}, &T::tick);

    const size_t n = v.size();
    if (n < 2) return;
    size_t w = 1;
    for (size_t r = 1; r < n; ++r) {
        if (v[r].tick == v[w - 1].tick &&
            std::memcmp(&v[r], &v[w - 1], sizeof(T)) == 0
        ) continue;
        if (w != r) v[w] = std::move(v[r]);
        w++;
    }
    v.resize(w);
}

vector<TrackRange> splitTrackByPC(const vector<SimpleEvent>& pcTimeline, const int32_t min, const int32_t max, const int32_t oc, const int32_t channel) {
    if (min >= max) return {};
    if (pcTimeline.empty()) return { { min, max, 0, oc, channel } };
    if (pcTimeline.size() == 1) return { { pcTimeline[0].tick, max, pcTimeline[0].value, oc, channel } };

    vector<TrackRange> result{};
    result.reserve(pcTimeline.size() + 1);

    int32_t start = min;
    int32_t pc = 0;
    for (const auto& [tick, value] : pcTimeline) {
        if (tick <= min) {
            pc = value;
            continue;
        }
        if (tick >= max) break;
        result.emplace_back(start, tick, pc, oc, channel);

        start = tick;
        pc = value;
    }
    result.emplace_back(start, max, pc, oc, channel);
    return result;
}

// EventCounter countMidiEvents(MidiReader& reader) {
//     EventCounter counter;
//     MidiEventView ev;
//     while (reader.hasNextTrack()) {
//         if (!reader.nextTrack()) break;
//
//         while (reader.hasNextEvent()) {
//             if (!reader.nextEvent(ev)) break;
//
//             const uint8_t evType = ev.status & 0xF0;
//             const uint8_t channel = ev.status & 0x0F;
//             if (evType == 0x80 || evType == 0x90) counter.noteEventCount[channel]++;
//             else if (evType == 0xB0) counter.ccCount[channel]++;
//             else if (evType == 0xC0) counter.pcCount[channel]++;
//             else if (evType == 0xE0) counter.pbCount[channel]++;
//             else if (ev.isMeta()) {
//                 if (ev.metaType == 0x51) counter.tempoCount++;
//                 else if (ev.metaType == 0x58) counter.timeSignatureCount++;
//             }
//         }
//     }
//     return counter;
// }

export jobject parseMidi(JNIEnv* env, const uint8_t* bytes, const size_t size, const int drumNoteMiniumDuration, const int basicNoteMiniumDuration, const string& name, const string& path) {
    auto optApi = createJNIApi(env);
    if (optApi) return nullptr;
    JNIApi api = *optApi;

    MidiReader reader(bytes, size);
    MidiHeader header;
    if (!reader.readHeader(header)) return nullptr;

    EventCounter counter{};
    counter.reserve(header.numberOfTracks);

    // 小事件
    vector<TempoEvent> tempoEvents;
    vector<TimeSignatureEvent> timeSignatureEvents;
    vector<CCEvent> ccTimeline[16];
    vector<SimpleEvent> pcTimeline[16];
    vector<SimpleEvent> pbTimeline[16];

    MidiEventView ev;
    // 第一次遍历 创建时间线 统计音符事件数量
    while (reader.hasNextTrack()) {
        if (!reader.nextTrack()) break;
        int32_t trackIndex = reader.currentTrackIndex();

        uint32_t currentTick = 0;
        while (reader.hasNextEvent()) {
            if (!reader.nextEvent(ev)) break;
            currentTick += ev.deltaTime;

            if (ev.isMeta()) {
                if (ev.metaType == 0x51 && ev.metaData.size() >= 3) {
                    uint32_t usPerQuarter =
                        static_cast<uint32_t>(ev.metaData[0]) << 16 |
                        static_cast<uint32_t>(ev.metaData[1]) << 8  |
                        static_cast<uint32_t>(ev.metaData[2]);
                    tempoEvents.emplace_back(currentTick, 60000000.0 / usPerQuarter);
                } else if (ev.metaType == 0x58 && ev.metaData.size() >= 2) {
                    uint8_t numerator = ev.metaData[0];
                    uint8_t denominator = 1 << ev.metaData[1];
                    timeSignatureEvents.emplace_back(currentTick, numerator, denominator);
                } else if (ev.metaType == 0x2F) {
                    break;  // End of Track
                }
            } else if (ev.isChannelMessage()) {
                uint8_t opCode = ev.status & 0xF0;
                uint8_t channel = ev.status & 0x0F;
                switch (opCode) {
                    case 0xB0: ccTimeline[channel].emplace_back(currentTick, ev.data1, ev.data2); break;
                    case 0xC0: pcTimeline[channel].emplace_back(currentTick, ev.data1); break;
                    case 0xE0: pbTimeline[channel].emplace_back(currentTick, ev.data1 + (ev.data1 << 7)); break;
                    case 0x80:
                        counter.trackOnCount[trackIndex][channel]++;
                        if (counter.trackFirstTick[trackIndex][channel] > currentTick)
                            counter.trackFirstTick[trackIndex][channel] = currentTick;
                        counter.pitchOnCount[ev.data1]++;
                        break;
                    case 0x90:
                        counter.trackOffCount[trackIndex][channel]++;
                        if (counter.trackLastTick[trackIndex][channel] > currentTick)
                            counter.trackLastTick[trackIndex][channel] = currentTick;
                        break;
                    default: ;
                }
            }
        }
    }

    sortAndSimplify(tempoEvents);
    sortAndSimplify(timeSignatureEvents);
    for (int i = 0; i < 16; i++) {
        sortAndSimplify(ccTimeline[i]);
        sortAndSimplify(pcTimeline[i]);
        sortAndSimplify(pbTimeline[i]);
    }

    // 第二次遍历 音符操作 每条轨道一个缓冲区
    vector<TrackRange> tracks{};
    for (int trackIdx; trackIdx < header.numberOfTracks; trackIdx++) {
        for (int channel = 0; channel < 16; channel++) {
            auto thisRange = splitTrackByPC(
                pcTimeline[channel],
                counter.trackFirstTick[trackIdx][channel],
                counter.trackLastTick[trackIdx][channel],
                trackIdx, channel
            );
            for (auto r : thisRange) {
                tracks.push_back(r);
            }
        }
    }

    return nullptr;
}