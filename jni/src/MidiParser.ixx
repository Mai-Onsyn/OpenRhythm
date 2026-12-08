module;
#include <algorithm>
#include <array>
#include <cstdint>
#include <jni.h>
#include <map>
#include <print>
#include <ranges>
#include <vector>
export module MidiParser;
import MidiReader;
import JNIApi;
import ByteQueue;

using std::vector;
using std::map;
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
    uint32_t onCount = 0; // 被pc拆轨道的时候扫描填充，一般路径是复用第一次扫描的统计
    int32_t trackID = -1;
};

struct EventCounter {
    int32_t pitchOnCount[128]{};
    vector<array<int32_t, 16>> trackOnCount{};
    vector<array<int32_t, 16>> trackOffCount{};
    vector<array<int32_t, 16>> trackFirstTick{};
    vector<array<int32_t, 16>> trackLastTick{};

    void reserve(const size_t size) {
        trackOnCount.resize(size);
        trackOffCount.resize(size);
        trackFirstTick.resize(size);
        trackLastTick.resize(size);
        for (size_t i = 0; i < size; i++) {
            trackOnCount.emplace_back(array<int32_t, 16>{});
            trackOffCount.emplace_back(array<int32_t, 16>{});
            trackFirstTick.emplace_back(array<int32_t, 16>{});
            trackLastTick.emplace_back(array<int32_t, 16>{});
        }
    }
};

int32_t findRange(const std::vector<TrackRange>& ranges, int32_t tick) {
    int32_t lo = 0;
    int32_t hi = static_cast<int32_t>(ranges.size()) - 1;
    int32_t found = -1;
    while (lo <= hi) {
        const int32_t mid = lo + ((hi - lo) >> 1);
        if (ranges[mid].min <= tick) {
            found = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    if (found < 0) return -1;
    return tick <= ranges[found].max ? found : -1;
}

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

    // 方便配对查询
    map<uint32_t, vector<TrackRange>> outTrackRangesMap{};
    {
        // 轨道拆分
        vector<TrackRange> outTrackRanges{};
        vector<size_t> needRescanRangeIndexes{};
        for (int trackIdx; trackIdx < header.numberOfTracks; trackIdx++) {
            for (int channel = 0; channel < 16; channel++) {
                auto thisRange = splitTrackByPC(
                    pcTimeline[channel],
                    counter.trackFirstTick[trackIdx][channel],
                    counter.trackLastTick[trackIdx][channel],
                    trackIdx, channel
                );
                if (thisRange.size() == 1) {
                    outTrackRanges.push_back(thisRange[0]);
                    outTrackRanges.back().onCount = counter.trackOnCount[trackIdx][channel];
                }
                else if (thisRange.size() > 1) {
                    for (auto r : thisRange) {
                        outTrackRanges.push_back(r);
                        needRescanRangeIndexes.push_back(outTrackRanges.size() - 1);
                    }
                }
            }
        }

        // 只有轨道被PC拆掉的时候才再完整遍历一遍找每个区间的实际Note on数量
        if (!needRescanRangeIndexes.empty()) {
            (void)reader.readHeader(header);
            forEachEvent(reader, ev, [&](int32_t trackIndex, uint32_t currentTick) {
                if (ev.isChannelMessage() && (ev.status & 0xF0) == 0x80) {
                    uint8_t channel = ev.status & 0x0F;
                    for (const auto i : needRescanRangeIndexes) {
                        auto& range = outTrackRanges[i];
                        if (range.min < currentTick &&
                            currentTick < range.max &&
                            range.channel == channel &&
                            range.originalTrackIdx == trackIndex
                        ) {
                            range.onCount++;
                            break;
                        }
                    }
                }
            });
        }

        int32_t id = 0;
        for (auto& range : outTrackRanges) {
            range.trackID = id++;
            uint32_t key = range.originalTrackIdx << 8 | range.channel;
            if (outTrackRangesMap.contains(key)) {
                outTrackRangesMap[key].emplace_back(range);
            } else {
                outTrackRangesMap[key] = vector{ range };
            }
        }
    }
    const size_t resultTrackCount = outTrackRangesMap.size();
    uint32_t resultTrackWriteIndexes[resultTrackCount]{};

    // 输出缓冲 外层为Track, 用TrackRange的trackID寻址
    auto** outBuffer = new int32_t*[resultTrackCount];
    for (auto& value: outTrackRangesMap | std::views::values) {
        for (const auto& range : value) {
            outBuffer[range.trackID] = new int32_t[range.onCount << 2];
        }
    }

    // FIFO配对
    struct { int32_t tick; uint8_t velocity; } noe{};    // 队列操作对象
    alignas(32) uint8_t fifoQueueMemory[sizeof(ByteQueue) * 2048];
    auto* fifoQueue = reinterpret_cast<ByteQueue*>(fifoQueueMemory);
    for (int i = 0; i < 2048; i++)
        new (&fifoQueue[i]) ByteQueue(5, 16);

    (void)reader.readHeader(header);
    while (reader.hasNextTrack()) {
        if (!reader.nextTrack()) break;
        const int32_t trackIndex = reader.currentTrackIndex();
        int32_t currentTick = 0;
        while (reader.hasNextEvent()) {
            if (!reader.nextEvent(ev)) break;
            currentTick += ev.deltaTime;

            const uint8_t opCode = ev.status & 0xF0;
            if (!ev.isChannelMessage() && (opCode != 0x80 || opCode != 0x90)) continue;

            const uint8_t channel = ev.status & 0x0F;
            const uint8_t pitch = ev.data1 & 0x7F;
            const uint8_t velocity = ev.data2 & 0x7F;

            ByteQueue& q = fifoQueue[channel * 128 + pitch];
            if (opCode == 0x80 || velocity == 0) {  // Note OFF
                noe.tick = currentTick;
                noe.velocity = velocity;
                if (!q.enqueue(reinterpret_cast<const uint8_t*>(&noe))) {
                    printf("JNI Midi parser: FIFO queue overflow!\n");
                    return nullptr;
                }
            } else if (opCode == 0x90) {    // Note ON
                if (fifoQueue->dequeue(reinterpret_cast<uint8_t*>(&noe))) {
                    int32_t tick = noe.tick;
                    int32_t duration = currentTick - tick;
                    if (duration <= 0) continue;

                    if (channel == 10) duration = std::min(duration, drumNoteMiniumDuration);
                    else duration = std::min(duration, basicNoteMiniumDuration);

                    uint32_t key = trackIndex << 8 | channel;
                    if (outTrackRangesMap.contains(key)) {
                        int idx = findRange(outTrackRangesMap[key], tick);
                        if (idx < 0) continue;

                        const auto& range = outTrackRangesMap[key][idx];
                        int32_t pvc = (pitch << 13) | (velocity << 4) | channel;
                        auto* p = outBuffer[range.trackID];
                        p[resultTrackWriteIndexes[range.trackID]++] = pvc;
                        p[resultTrackWriteIndexes[range.trackID]++] = tick;
                        p[resultTrackWriteIndexes[range.trackID]++] = channel;
                        p[resultTrackWriteIndexes[range.trackID]++] = 0;
                    }
                }
            }
        }
        for (int i = 0; i < 2048; i++) fifoQueue[i].clear();
    }

    for (int i = 0; i < 2048; i++)
        fifoQueue[i].~ByteQueue();

    return nullptr;
}