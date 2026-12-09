module;
#include <algorithm>
#include <array>
#include <cstdint>
#include <jni.h>
#include <map>
#include <print>
#include <ranges>
#include <vector>
#include <cstring>
#include <climits>

export module MidiParser;
import MidiReader;
import JNIApi;
import ByteQueue;

using std::vector;
using std::map;
using std::array;
using std::string;
using std::print;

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
    int32_t noteCount = 0;
};

struct EventCounter {
    int32_t pitchOnCount[128]{};
    vector<array<int32_t, 16>> trackOnCount{};
    vector<array<int32_t, 16>> trackFirstTick{};
    vector<array<int32_t, 16>> trackLastTick{};

    void reserve(const size_t size) {
        trackOnCount.reserve(size);
        trackFirstTick.reserve(size);
        trackLastTick.reserve(size);
        for (size_t i = 0; i < size; i++) {
            trackOnCount.emplace_back(array<int32_t, 16>{});
            trackFirstTick.emplace_back(array<int32_t, 16>{});
            trackFirstTick.back().fill(INT_MAX);
            trackLastTick.emplace_back(array<int32_t, 16>{});
        }
    }
};

int32_t findRange(const vector<TrackRange*>& ranges, const int32_t tick) {
    int32_t lo = 0;
    int32_t hi = static_cast<int32_t>(ranges.size()) - 1;
    int32_t found = -1;
    while (lo <= hi) {
        const int32_t mid = lo + ((hi - lo) >> 1);
        if (ranges[mid]->min <= tick) {
            found = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    if (found < 0) return -1;
    return tick <= ranges[found]->max ? found : -1;
}

template <typename T>
void stableSortByTick(std::vector<T>& v) {
    std::ranges::stable_sort(v, {}, &T::tick);
}

void simplifyChange(std::vector<SimpleEvent>& v, const int32_t defaultValue) {
    size_t w = 0;
    int32_t last = defaultValue;
    for (size_t r = 0; r < v.size(); ++r) {
        if (v[r].value == last) continue;
        if (w != r) v[w] = v[r];
        last = v[w].value;
        ++w;
    }
    v.resize(w);
}

void sortAoS(int32_t* data, const size_t n) {
    auto* objs = reinterpret_cast<array<int32_t, 4>*>(data);

    sort(objs, objs + n, [](const auto& a, const auto& b) {
        const uint64_t ka = (static_cast<uint64_t>(a[1]) << 32) | a[3];
        const uint64_t kb = (static_cast<uint64_t>(b[1]) << 32) | b[3];
        return ka < kb;
    });
}

constexpr bool isBlackKey(const int pitch) noexcept {
    constexpr bool table[12] = {false, true, false, true, false, false, true, false, true, false, true, false};
    return table[pitch % 12];
}

int argMinTrack(const int32_t* headTick, const size_t size) {
    int32_t best = -1;
    int32_t bestTick = INT_MAX;
    for (int i = 0; i < size; i++) {
        const auto tick = headTick[i];
        if (tick < bestTick) {
            bestTick = tick;
            best = i;
        }
    }
    return best;
}

void assignDepth(
    const vector<TrackRange>& outTrackRanges,
    int32_t** buffers,
    const int32_t* pitchOnCounts
) {
    int32_t base[128]{};
    int32_t acc = 0;
    for (int p = 127; p >= 0; p--) {
        if (!isBlackKey(p)) {
            base[p] = acc;
            acc += pitchOnCounts[p];
        }
    }
    for (int p = 127; p >= 0; p--) {
        if (isBlackKey(p)) {
            base[p] = acc;
            acc += pitchOnCounts[p];
        }
    }
    const size_t trackCount = outTrackRanges.size();
    vector head(trackCount, 0);
    vector headTick(trackCount, 0);
    for (size_t i = 0; i < trackCount; ++i)
        headTick[i] = outTrackRanges[i].noteCount ? buffers[i][1] : INT_MAX;

    while (true) {
        const int32_t t = argMinTrack(headTick.data(), trackCount);
        if (t < 0) break;
        int32_t* trackBuffer = buffers[t];
        int32_t* note = trackBuffer + head[t] * 4;
        note[3] = base[note[0] >> 13]++;
        if (++head[t] < outTrackRanges[t].noteCount)
            headTick[t] = trackBuffer[head[t] * 4 + 1];
        else headTick[t] = INT_MAX;
    }
}

vector<TrackRange> splitTrackByPC(const vector<SimpleEvent>& pcTimeline, const int32_t min, const int32_t max, const int32_t oc, const int32_t channel) {
    if (min > max) return {};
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
        if (tick > max) break;
        result.emplace_back(start, tick - 1, pc, oc, channel);

        start = tick;
        pc = value;
    }
    result.emplace_back(start, max, pc, oc, channel);
    return result;
}

jobject buildNoteList(const JNIApi& api, uint32_t* buffer, const size_t size) {
    jintArray arr = api.env->NewIntArray(size);
    api.env->SetIntArrayRegion(arr, 0, size, reinterpret_cast<jint*>(buffer));
    jobject notes = api.env->NewObject(api.noteList, api.noteListCtor, arr);
    api.env->DeleteLocalRef(arr);
    return notes;
}

jobject buildMidi(
    const JNIApi& api
) {

}

export jobject parseMidi(JNIApi& api, const uint8_t* bytes, const size_t size, const int drumNoteMiniumDuration, const int basicNoteMiniumDuration, const string& name, const string& path) {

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
                    if (usPerQuarter <= 0) continue;
                    tempoEvents.emplace_back(currentTick, 60000000.0 / usPerQuarter);
                } else if (ev.metaType == 0x58 && ev.metaData.size() >= 2) {
                    uint8_t numerator = ev.metaData[0] & 0x7F;
                    uint8_t denominator = 1 << (ev.metaData[1] & 0x7F);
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
                    case 0xE0: pbTimeline[channel].emplace_back(currentTick, ev.data1 + (ev.data2 << 7)); break;
                    default: ;
                }
                const bool isOn  = opCode == 0x90 && (ev.data2 & 0x7F) != 0;
                const bool isOff = opCode == 0x80 || (opCode == 0x90 && (ev.data2 & 0x7F) == 0);

                if (isOn) {
                    counter.trackOnCount[trackIndex][channel]++;
                    counter.pitchOnCount[ev.data1 & 0x7F]++;
                }
                if (isOn || isOff) {
                    if (counter.trackFirstTick[trackIndex][channel] > currentTick)
                        counter.trackFirstTick[trackIndex][channel] = currentTick;
                    if (counter.trackLastTick[trackIndex][channel] < currentTick)
                        counter.trackLastTick[trackIndex][channel] = currentTick;
                }

            }
        }
    }

    stableSortByTick(tempoEvents);
    stableSortByTick(timeSignatureEvents);
    for (int i = 0; i < 16; i++) {
        stableSortByTick(ccTimeline[i]);
        stableSortByTick(pcTimeline[i]);
        simplifyChange(pcTimeline[i], 0);
        stableSortByTick(pbTimeline[i]);
        simplifyChange(pbTimeline[i], 8192);
    }

    // 方便配对查询
    map<uint32_t, vector<TrackRange*>> outTrackRangesMap{};
    vector<TrackRange> outTrackRanges{};
    {
        // 轨道拆分
        vector<size_t> needRescanRangeIndexes{};
        for (int trackIdx = 0; trackIdx < header.numberOfTracks; trackIdx++) {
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
                if (ev.isChannelMessage() && (ev.status & 0xF0) == 0x90 && (ev.data2 & 0x7F) > 0) {
                    uint8_t channel = ev.status & 0x0F;
                    for (const auto i : needRescanRangeIndexes) {
                        auto& range = outTrackRanges[i];
                        if (range.min <= currentTick &&
                            currentTick <= range.max &&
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
                outTrackRangesMap[key].emplace_back(&range);
            } else {
                outTrackRangesMap[key] = vector{ &range };
            }
        }
    }
    const size_t resultTrackCount = outTrackRanges.size();

    // 输出缓冲 外层为Track, 用TrackRange的trackID寻址
    auto** outBuffer = new int32_t*[resultTrackCount];
    for (int i = 0; i < outTrackRanges.size(); i++)
        outBuffer[i] = new int32_t[outTrackRanges[i].onCount << 2];

    // FIFO配对
    struct { int32_t tick; uint8_t velocity; } noe{};    // 队列操作对象
    alignas(32) uint8_t fifoQueueMemory[sizeof(ByteQueue) * 2048];
    auto* fifoQueue = reinterpret_cast<ByteQueue*>(fifoQueueMemory);
    for (int i = 0; i < 2048; i++)
        new (&fifoQueue[i]) ByteQueue(5, 16);

    int32_t noteSeq = 0;
    (void)reader.readHeader(header);
    while (reader.hasNextTrack()) {
        if (!reader.nextTrack()) break;
        const int32_t trackIndex = reader.currentTrackIndex();
        int32_t currentTick = 0;
        while (reader.hasNextEvent()) {
            if (!reader.nextEvent(ev)) break;
            currentTick += ev.deltaTime;

            const uint8_t opCode = ev.status & 0xF0;
            if (!ev.isChannelMessage() && (opCode != 0x80 && opCode != 0x90)) continue;

            const uint8_t channel = ev.status & 0x0F;
            const uint8_t pitch = ev.data1 & 0x7F;
            const uint8_t velocity = ev.data2 & 0x7F;

            ByteQueue& q = fifoQueue[channel * 128 + pitch];
            if (opCode == 0x90 && velocity != 0) {    // Note ON
                noe.tick = currentTick;
                noe.velocity = velocity;
                if (!q.enqueue(reinterpret_cast<const uint8_t*>(&noe))) {
                    print("JNI Midi parser: FIFO queue overflow!\n");
                    for (int i = 0; i < 2048; i++)
                        fifoQueue[i].~ByteQueue();
                    for (int i = 0; i < resultTrackCount; i++)
                        delete[] outBuffer[i];
                    delete[] outBuffer;
                    return nullptr;
                }
            } else if (opCode == 0x80 || (opCode == 0x90 && velocity == 0)) {  // Note OFF
                if (q.dequeue(reinterpret_cast<uint8_t*>(&noe))) {
                    int32_t tick = noe.tick;
                    int32_t duration = currentTick - tick;
                    if (duration <= 0) continue;

                    if (channel == 9) duration = std::max(duration, (header.division << 2) >> drumNoteMiniumDuration);
                    else duration = std::max(duration, (header.division << 2) >> basicNoteMiniumDuration);

                    uint32_t key = trackIndex << 8 | channel;
                    if (outTrackRangesMap.contains(key)) {
                        int idx = findRange(outTrackRangesMap[key], tick);
                        if (idx < 0) continue;

                        auto& range = outTrackRangesMap[key][idx];
                        if (range->noteCount >= static_cast<int32_t>(range->onCount)) continue;

                        int32_t pvc = (pitch << 13) | (noe.velocity << 4) | channel;
                        auto* p = outBuffer[range->trackID];
                        auto writeIdx = range->noteCount << 2;
                        p[writeIdx] = pvc;
                        p[writeIdx + 1] = tick;
                        p[writeIdx + 2] = duration;
                        p[writeIdx + 3] = noteSeq++;
                        range->noteCount++;
                    }
                }
            }
        }
        for (int i = 0; i < 2048; i++) fifoQueue[i].clear();
    }

    for (int i = 0; i < outTrackRanges.size(); i++)
        sortAoS(outBuffer[i], outTrackRanges[i].noteCount);

    assignDepth(outTrackRanges, outBuffer, counter.pitchOnCount);

    for (int i = 0; i < 2048; i++)
        fifoQueue[i].~ByteQueue();



    delete[] outBuffer; // 内层数组在构建返回轨道时已逐个释放

    return nullptr;
}