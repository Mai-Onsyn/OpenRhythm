// ============================================================================
//  Demo.ixx —— Parser.kt 的 JNI 原生实现（示例 / 可替换实现）
//
//  设计要点（内存优先）：
//   1. 完全没有 ktmidi 的事件对象图。输入字节被顺序扫描，不复制（直接读 pin 住的数组）。
//   2. 音符从头到尾只有一份 16 字节的表示 {pvc, tick, duration, depth}，正好是
//      FlattenedNoteList 的 IntArray 布局，最后一次性 SetIntArrayRegion 交出去。
//   3. 不保存 note 事件序列：FIFO 配对只需要"每个 (channel, pitch) 待闭合的 ON 队列"，
//      边扫边配对，边把成品音符写进目标轨道预留好的缓冲。
//   4. 每条输出轨道（PC 拆分后的逻辑轨道）按"该区间内 ON 数"精确预留，不做整文件大缓冲，
//      也不做 realloc 倍增。
//   5. 排序不额外分配：depth 槽在排序阶段临时当自增序号，(tick, seq) 构成全序，
//      std::sort 的结果与 Kotlin 稳定排序完全一致。
//   6. CC / PB / PC / tempo 这些小体量数据一次性收集。
//
//  扫描遍数：常规文件 2 遍（统计 + 填充）；只有当某通道在逻辑上被 PC 拆成多段时
//  额外 1 遍，用来精确统计每段 ON 数，避免过度预留。
//
//  ⚠ JNIMainInterface.cpp 目前在 GetPrimitiveArrayCritical 的临界区里调用本函数，
//  而临界区内调 JNI 是规范禁止的（HotSpot 上通常能跑，极端情况可能死锁/OOM）。
//  把那边换成 GetByteArrayRegion（多一次 memcpy 但彻底安全）即可，本实现两种方式都能用。
// ============================================================================
module;
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <queue>
#include <span>
#include <string>
#include <type_traits>
#include <vector>
#include <jni.h>
export module Demo;

import MidiReader;

namespace open_rhythm_jni {

// ---------------------------------------------------------------- 基础常量

constexpr int kChannelCount = 16;
constexpr int kPitchCount = 128;
constexpr int32_t kIntMax = 0x7FFFFFFF;

constexpr bool isBlackKey(int pitch) noexcept {
    // 与 ui/utility/MidiTrackUtility.kt 的 B_pref 完全一致
    constexpr bool table[12] = {false, true, false, true, false, false,
                                true, false, true, false, true, false};
    return table[pitch % 12];
}

// Kotlin 的 Int 是回绕语义；C++ 里签名溢出是 UB，这里统一走无符号再回转
constexpr int32_t addTicks(int32_t tick, uint32_t delta) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(tick) + delta);
}

constexpr int32_t subTicks(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

// Note.packValue(pitch, velocity, channel) = (pitch shl 13) + (velocity shl 4) + channel
constexpr int32_t packPVC(int pitch, int velocity, int channel) noexcept {
    return (pitch << 13) | ((velocity & 0x7F) << 4) | (channel & 0x0F);
}

constexpr int pitchOfPVC(int32_t pvc) noexcept {
    return (pvc >> 13) & 0x7F;
}

// ---------------------------------------------------------------- 数据布局

/// 一个音符 = 16 字节，与 FlattenedNoteList 内部的 IntArray 逐位对应，可整块拷过去
struct NoteRec {
    jint pvc;
    jint tick;
    jint duration;
    jint depth;   // 排序阶段临时保存全局自增序号
};
static_assert(sizeof(NoteRec) == 16, "note record must stay 16 bytes");
static_assert(std::is_standard_layout_v<NoteRec>, "note record must stay flat");

struct CcEv {
    int32_t tick;
    int32_t controller;
    int32_t value;
};

struct ChangeEv {   // PC / PB 共用
    int32_t tick;
    int32_t value;
};

struct TempoEv {
    int32_t tick;
    double bpm;
};

struct SignatureEv {
    int32_t tick;
    int32_t numerator;
    int32_t denominator;
};

/// 物化用的合成事件（CC 或 PB），两路按 tick 归并后交给 Kotlin
struct CtrlEv {
    int32_t tick;
    int32_t a;      // CC: controller
    int32_t b;      // CC: value / PB: value
    bool isPb;
};

/// 被 PC 拆出来的逻辑区间，闭区间 [first, last]
struct Range {
    int32_t first;
    int32_t last;
    int32_t instrument;
};

/// 一条原始轨道上某个通道的音符统计
struct GroupStat {
    int32_t track = 0;
    int32_t channel = 0;
    int32_t onCount = 0;
    int32_t offCount = 0;
    int32_t firstTick = 0;   // 该通道第一个 note 事件 tick
    int32_t lastTick = 0;    // 该通道最后一个 note 事件 tick
};

/// 一个最终交给 Kotlin 的 MidiTrack
struct TrackPlan {
    int32_t group = 0;
    int32_t first = 0;
    int32_t last = 0;
    int32_t instrument = 0;
    std::vector<NoteRec> notes;   // size = 预留量, count = 实际写入量
    int32_t count = 0;
};

struct ChannelTimeline {
    std::vector<CcEv> cc;        // 全量，按 tick 稳定排序
    std::vector<ChangeEv> pb;    // 排序 + simplify(8192)
    std::vector<ChangeEv> pc;    // 排序 + simplify(0)
};

struct Model {
    std::array<ChannelTimeline, kChannelCount> timelines{};
    std::vector<TempoEv> tempos;
    std::vector<SignatureEv> signatures;
    std::array<int32_t, kPitchCount> pitchOnCount{};   // 全文件 ON 计数（depth 基数）

    std::vector<GroupStat> groups;                    // 顺序 = (track, channel)
    std::vector<std::vector<Range>> groupRanges;      // 与 groups 对齐
    std::vector<std::vector<int32_t>> groupRangeOn;   // 每区间 ON 数 -> 预留量

    std::vector<TrackPlan> plans;                     // 顺序即 MidiTrack 顺序
    std::vector<int32_t> planBase;                    // 每 group 的首个 plan 下标

    int32_t trackCount = 0;
    int32_t ppq = 0;
    int32_t drumShift = 0;
    int32_t basicShift = 0;
    int32_t firstTick = kIntMax;
    int32_t lastTick = 0;
    int32_t noteSeq = 0;
};

// ---------------------------------------------------------------- 时间线工具

template <typename Ev>
void stableSortByTick(std::vector<Ev>& list) {
    std::stable_sort(list.begin(), list.end(),
                     [](const Ev& a, const Ev& b) { return a.tick < b.tick; });
}

/// 与 SingleChangeTimeline.simplify 一致：丢掉与"上一个保留值"相同的元素
void simplifyChange(std::vector<ChangeEv>& list, int32_t defaultValue) {
    if (list.empty()) return;
    int32_t last = defaultValue;
    size_t i = 0;
    while (i < list.size()) {
        if (list[i].value != last) {
            last = list[i].value;
            ++i;
        } else {
            list.erase(list.begin() + static_cast<ptrdiff_t>(i));
        }
    }
}

/// 最后一个 tick <= target 的下标，没有则 -1
template <typename Ev>
int32_t lastIndexAtMost(const std::vector<Ev>& list, int32_t target) {
    int32_t lo = 0;
    int32_t hi = static_cast<int32_t>(list.size()) - 1;
    int32_t found = -1;
    while (lo <= hi) {
        const int32_t mid = lo + ((hi - lo) >> 1);
        if (list[mid].tick <= target) {
            found = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return found;
}

/// SingleChangeTimeline.getInterval 的等价实现
std::vector<ChangeEv> queryChange(const std::vector<ChangeEv>& list, int32_t first, int32_t last) {
    std::vector<ChangeEv> out;
    if (list.empty()) return out;

    const int32_t end = lastIndexAtMost(list, last);
    if (end < 0) return out;

    const int32_t start = lastIndexAtMost(list, first);
    if (start < 0) {
        out.assign(list.begin(), list.begin() + end + 1);
        return out;
    }

    out.push_back(ChangeEv{first, list[start].value});
    if (start < end) {
        out.insert(out.end(), list.begin() + start + 1, list.begin() + end + 1);
    }
    return out;
}

/// CCTimeline.getInterval 的等价实现（tick == first 的事件会吸进状态、不单独输出）
void queryCc(const std::vector<CcEv>& list, int32_t first, int32_t last, std::vector<CtrlEv>& out) {
    int32_t state[128];
    for (auto& s : state) s = -1;

    int32_t searchIndex = 0;
    for (int32_t i = 0; i < static_cast<int32_t>(list.size()); ++i) {
        if (list[i].tick > first) {
            searchIndex = i;
            break;
        }
        state[list[i].controller & 0x7F] = list[i].value;
        if (i + 1 == static_cast<int32_t>(list.size())) searchIndex = i + 1;
    }

    for (int c = 0; c < 128; ++c) {
        if (state[c] != -1) out.push_back(CtrlEv{first, c, state[c], false});
    }
    for (int32_t i = searchIndex; i < static_cast<int32_t>(list.size()); ++i) {
        if (list[i].tick > last) break;
        out.push_back(CtrlEv{list[i].tick, list[i].controller, list[i].value, false});
    }
}

/// tick 落在哪个区间；落在缝隙里返回 -1（对应 takeRange 的空结果）
int32_t findRange(const std::vector<Range>& ranges, int32_t tick) {
    int32_t lo = 0;
    int32_t hi = static_cast<int32_t>(ranges.size()) - 1;
    int32_t found = -1;
    while (lo <= hi) {
        const int32_t mid = lo + ((hi - lo) >> 1);
        if (ranges[mid].first <= tick) {
            found = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    if (found < 0) return -1;
    return tick <= ranges[found].last ? found : -1;
}

/// 每 (track, channel) 对应的 group 下标表；查不到为 -1
std::vector<std::array<int32_t, kChannelCount>> buildGroupTable(const Model& model) {
    std::vector<std::array<int32_t, kChannelCount>> table(
        static_cast<size_t>(std::max(model.trackCount, 1)));
    for (auto& row : table) row.fill(-1);
    for (int32_t i = 0; i < static_cast<int32_t>(model.groups.size()); ++i) {
        const GroupStat& g = model.groups[i];
        if (g.track < static_cast<int32_t>(table.size())) table[g.track][g.channel] = i;
    }
    return table;
}

// ---------------------------------------------------------------- Pass 1：统计

void collectCounts(MidiReader& reader, Model& model) {
    std::array<GroupStat, kChannelCount> local{};
    int32_t currentTrack = -1;

    auto flush = [&]() {
        if (currentTrack < 0) return;
        for (int c = 0; c < kChannelCount; ++c) {
            if (local[c].onCount + local[c].offCount > 0) model.groups.push_back(local[c]);
            local[c] = GroupStat{};
        }
    };

    MidiEventView ev{};
    while (reader.hasNextTrack()) {
        if (!reader.nextTrack()) break;
        const int32_t track = reader.currentTrackIndex();

        flush();
        currentTrack = track;
        model.trackCount = std::max(model.trackCount, track + 1);
        for (int c = 0; c < kChannelCount; ++c) {
            local[c] = GroupStat{};
            local[c].channel = c;
            local[c].track = track;
        }

        int32_t tick = 0;
        while (reader.hasNextEvent()) {
            if (!reader.nextEvent(ev)) break;
            tick = addTicks(tick, ev.deltaTime);

            if (ev.isMeta()) {
                const auto data = ev.metaData;
                if (ev.metaType == 0x51 && data.size() >= 3) {
                    const int32_t usPerQuarter = (static_cast<int32_t>(data[0]) << 16) |
                                                 (static_cast<int32_t>(data[1]) << 8) |
                                                 static_cast<int32_t>(data[2]);
                    if (usPerQuarter > 0) {
                        model.tempos.push_back(
                            TempoEv{tick, 60000000.0 / static_cast<double>(usPerQuarter)});
                    }
                } else if (ev.metaType == 0x58 && data.size() >= 2) {
                    model.signatures.push_back(SignatureEv{
                        tick,
                        static_cast<int32_t>(data[0]),
                        1 << (static_cast<int32_t>(data[1]) & 31)
                    });
                }
                continue;
            }
            if (!ev.isChannelMessage()) continue;

            const int32_t opcode = ev.status & 0xF0;
            const int32_t channel = ev.status & 0x0F;

            switch (opcode) {
                case 0x80:
                case 0x90: {
                    auto& g = local[channel];
                    if (g.onCount + g.offCount == 0) g.firstTick = tick;
                    g.lastTick = tick;
                    if (opcode == 0x90 && ev.data2 > 0) {
                        ++g.onCount;
                        if (ev.data1 < kPitchCount) ++model.pitchOnCount[ev.data1];
                    } else {
                        ++g.offCount;
                    }
                    break;
                }
                case 0xB0: {
                    if (ev.data1 < 128) {
                        model.timelines[channel].cc.push_back(
                            CcEv{tick, static_cast<int32_t>(ev.data1), static_cast<int32_t>(ev.data2)});
                    }
                    break;
                }
                case 0xE0: {
                    model.timelines[channel].pb.push_back(
                        ChangeEv{tick, static_cast<int32_t>(ev.data1) + (static_cast<int32_t>(ev.data2) << 7)});
                    break;
                }
                case 0xC0: {
                    model.timelines[channel].pc.push_back(ChangeEv{tick, static_cast<int32_t>(ev.data1)});
                    break;
                }
                default:
                    break;
            }
        }
    }
    flush();
}

// ---------------------------------------------------------------- 区间拆分

std::vector<Range> splitRanges(const std::vector<ChangeEv>& pc, int32_t chunkStart, int32_t chunkEnd) {
    std::vector<Range> out;

    if (pc.size() < 2) {
        out.push_back(Range{chunkStart, chunkEnd, pc.empty() ? 0 : pc[0].value});
        return out;
    }

    const std::vector<ChangeEv> pcEvents = queryChange(pc, chunkStart, chunkEnd);
    if (pcEvents.size() < 2) {
        const int32_t inst = !pcEvents.empty() ? pcEvents[0].value
                                               : (pc.empty() ? 0 : pc[0].value);
        out.push_back(Range{chunkStart, chunkEnd, inst});
        return out;
    }

    out.reserve(pcEvents.size());
    for (size_t i = 0; i < pcEvents.size(); ++i) {
        const bool hasNext = (i + 1) < pcEvents.size();
        const int32_t last = hasNext ? subTicks(pcEvents[i + 1].tick, 1) : chunkEnd;
        out.push_back(Range{pcEvents[i].tick, last, pcEvents[i].value});
    }
    return out;
}

/// Pass 2（按需）：统计每区间 ON 数，作为预留量上界
void countRangeOns(MidiReader& reader, Model& model) {
    const auto groupOfTrack = buildGroupTable(model);

    MidiEventView ev{};
    while (reader.hasNextTrack()) {
        if (!reader.nextTrack()) break;
        const int32_t track = reader.currentTrackIndex();
        if (track >= static_cast<int32_t>(groupOfTrack.size())) break;
        const auto& row = groupOfTrack[track];

        int32_t tick = 0;
        while (reader.hasNextEvent()) {
            if (!reader.nextEvent(ev)) break;
            tick = addTicks(tick, ev.deltaTime);
            if (!ev.isChannelMessage()) continue;

            const int32_t opcode = ev.status & 0xF0;
            if (opcode != 0x90 || ev.data2 == 0) continue;
            if (ev.data1 >= kPitchCount) continue;

            const int32_t group = row[ev.status & 0x0F];
            if (group < 0) continue;

            const int32_t r = findRange(model.groupRanges[group], tick);
            if (r >= 0) ++model.groupRangeOn[group][r];
        }
    }
}

// ---------------------------------------------------------------- Pass 3：FIFO 配对

struct PendingQueue {
    std::vector<int32_t> ticks;
    std::vector<uint8_t> velocities;
    size_t head = 0;

    void push(int32_t tick, uint8_t velocity) {
        ticks.push_back(tick);
        velocities.push_back(velocity);
    }

    bool pop(int32_t& tick, uint8_t& velocity) {
        if (head >= ticks.size()) {
            reset();
            return false;
        }
        tick = ticks[head];
        velocity = velocities[head];
        ++head;
        if (head == ticks.size()) reset();
        return true;
    }

    void reset() {
        ticks.clear();
        velocities.clear();
        head = 0;
    }
};

/// (ppq << 2) >> shift，与 Kotlin 的移位语义一致
int32_t minDurationFor(const Model& model, int channel) {
    const int32_t shift = (channel == 9 ? model.drumShift : model.basicShift) & 31;
    const int32_t scaled = static_cast<int32_t>(static_cast<uint32_t>(model.ppq) << 2);
    return scaled >> shift;
}

void fillNotes(MidiReader& reader, Model& model) {
    std::vector<PendingQueue> queue(static_cast<size_t>(kChannelCount * kPitchCount));
    const auto groupOfTrack = buildGroupTable(model);

    int32_t minDuration[kChannelCount];
    for (int c = 0; c < kChannelCount; ++c) minDuration[c] = minDurationFor(model, c);

    MidiEventView ev{};
    while (reader.hasNextTrack()) {
        if (!reader.nextTrack()) break;
        const int32_t track = reader.currentTrackIndex();
        if (track >= static_cast<int32_t>(groupOfTrack.size())) break;
        const auto& row = groupOfTrack[track];

        // 换轨：上一轨没闭合的 ON 直接丢弃（对应 Kotlin 的 per-group 队列语义）
        for (auto& q : queue) q.reset();

        int32_t tick = 0;
        while (reader.hasNextEvent()) {
            if (!reader.nextEvent(ev)) break;
            tick = addTicks(tick, ev.deltaTime);
            if (!ev.isChannelMessage()) continue;

            const int32_t opcode = ev.status & 0xF0;
            if (opcode != 0x80 && opcode != 0x90) continue;

            const int32_t channel = ev.status & 0x0F;
            const int32_t pitch = ev.data1;
            if (pitch >= kPitchCount) continue;   // 等价于 Kotlin 的 pitch !in 0..127 提前返回

            PendingQueue& q = queue[static_cast<size_t>(channel) * kPitchCount + pitch];

            if (opcode == 0x90 && ev.data2 > 0) {
                q.push(tick, ev.data2);
                continue;
            }

            int32_t onTick = 0;
            uint8_t onVelocity = 0;
            if (!q.pop(onTick, onVelocity)) continue;

            int32_t duration = subTicks(tick, onTick);
            if (duration < minDuration[channel]) duration = minDuration[channel];
            if (duration <= 0) continue;

            const int32_t group = row[channel];
            if (group < 0) continue;

            const int32_t r = findRange(model.groupRanges[group], onTick);
            if (r < 0) continue;

            TrackPlan& plan = model.plans[model.planBase[group] + r];
            if (plan.count >= static_cast<int32_t>(plan.notes.size())) continue;

            plan.notes[plan.count++] = NoteRec{
                packPVC(pitch, onVelocity, channel),
                onTick,
                duration,
                model.noteSeq++
            };
        }
    }
}

// ---------------------------------------------------------------- 排序与 depth

/// (tick, 序号) 全序 => 与 Kotlin 稳定排序结果一致，且不需要任何额外内存
bool noteOrder(const NoteRec& a, const NoteRec& b) noexcept {
    if (a.tick != b.tick) return a.tick < b.tick;
    return a.depth < b.depth;
}

void sortPlans(Model& model) {
    for (auto& plan : model.plans) {
        std::sort(plan.notes.begin(), plan.notes.begin() + plan.count, noteOrder);
    }
}

/// 与 Parser.assignDepth 等价：白键优先 127→0 反序铺基数，再按 (tick, 轨道序) 全局归并
void assignDepth(Model& model) {
    int32_t base[kPitchCount];
    int32_t acc = 0;
    for (int p = kPitchCount - 1; p >= 0; --p) {
        if (!isBlackKey(p)) {
            base[p] = acc;
            acc += model.pitchOnCount[p];
        }
    }
    for (int p = kPitchCount - 1; p >= 0; --p) {
        if (isBlackKey(p)) {
            base[p] = acc;
            acc += model.pitchOnCount[p];
        }
    }

    struct Entry {
        int32_t tick;
        int32_t plan;
    };
    const auto greater = [](const Entry& a, const Entry& b) {
        if (a.tick != b.tick) return a.tick > b.tick;
        return a.plan > b.plan;
    };
    std::priority_queue<Entry, std::vector<Entry>, decltype(greater)> heap(greater);

    std::vector<int32_t> cursor(model.plans.size(), 0);
    for (int32_t i = 0; i < static_cast<int32_t>(model.plans.size()); ++i) {
        if (model.plans[i].count > 0) heap.push(Entry{model.plans[i].notes[0].tick, i});
    }

    while (!heap.empty()) {
        const Entry top = heap.top();
        heap.pop();

        TrackPlan& plan = model.plans[top.plan];
        NoteRec& note = plan.notes[cursor[top.plan]];
        note.depth = base[pitchOfPVC(note.pvc)]++;

        if (++cursor[top.plan] < plan.count) {
            heap.push(Entry{plan.notes[cursor[top.plan]].tick, top.plan});
        }
    }
}

// ---------------------------------------------------------------- JNI 物化

struct JniApi {
    jclass midi = nullptr;
    jclass midiTrack = nullptr;
    jclass noteList = nullptr;
    jclass ccTimeline = nullptr;
    jclass changeTimeline = nullptr;
    jclass simpleCcEvent = nullptr;
    jclass simpleChangeEvent = nullptr;
    jclass tempoEvent = nullptr;
    jclass signatureEvent = nullptr;
    jclass intRange = nullptr;
    jclass arrayList = nullptr;

    jobject ccCompanion = nullptr;   // MidiCCEvent.Companion 实例（全局引用）
    jobject pbCompanion = nullptr;   // MidiPBEvent.Companion 实例（全局引用）

    jmethodID midiCtor = nullptr;
    jmethodID trackCtor = nullptr;
    jmethodID noteListCtor = nullptr;
    jmethodID ccTimelineCtor = nullptr;
    jmethodID changeTimelineCtor = nullptr;
    jmethodID simpleCcCtor = nullptr;
    jmethodID simpleChangeCtor = nullptr;
    jmethodID tempoCtor = nullptr;
    jmethodID signatureCtor = nullptr;
    jmethodID rangeCtor = nullptr;
    jmethodID arrayListCtor = nullptr;
    jmethodID listAdd = nullptr;
    jmethodID ccOf = nullptr;
    jmethodID pbOf = nullptr;
};

jclass findClass(JNIEnv* env, const char* name) {
    jclass local = env->FindClass(name);
    if (local == nullptr) {
        env->ExceptionDescribe();
        env->ExceptionClear();
        return nullptr;
    }
    return local;
}

/// 取某个 Kotlin companion object 的实例
jobject findCompanion(JNIEnv* env, const char* ownerClass, const char* companionDescriptor) {
    jclass owner = findClass(env, ownerClass);
    if (owner == nullptr) return nullptr;
    const jfieldID field = env->GetStaticFieldID(owner, "Companion", companionDescriptor);
    jobject instance = field != nullptr ? env->GetStaticObjectField(owner, field) : nullptr;
    env->DeleteLocalRef(owner);
    if (instance == nullptr) {
        env->ExceptionDescribe();
        env->ExceptionClear();
    }
    return instance;
}

bool initApi(JNIEnv* env, JniApi& api) {
    api.midi = findClass(env, "mai_onsyn/open_rhythm/core/midi/Midi");
    api.midiTrack = findClass(env, "mai_onsyn/open_rhythm/core/midi/MidiTrack");
    api.noteList = findClass(env, "mai_onsyn/open_rhythm/core/midi/FlattenedNoteList");
    api.ccTimeline = findClass(env, "mai_onsyn/open_rhythm/core/midi/CCTimeline");
    api.changeTimeline = findClass(env, "mai_onsyn/open_rhythm/core/midi/SingleChangeTimeline");
    api.simpleCcEvent = findClass(env, "mai_onsyn/open_rhythm/core/midi/CCTimeline$SimpleCCEvent");
    api.simpleChangeEvent = findClass(env, "mai_onsyn/open_rhythm/core/midi/SingleChangeTimeline$SimpleChangeEvent");
    api.tempoEvent = findClass(env, "mai_onsyn/open_rhythm/core/midi/TempoEvent");
    api.signatureEvent = findClass(env, "mai_onsyn/open_rhythm/core/midi/TimeSignatureEvent");
    api.intRange = findClass(env, "kotlin/ranges/IntRange");
    api.arrayList = findClass(env, "java/util/ArrayList");

    if (!api.midi || !api.midiTrack || !api.noteList || !api.ccTimeline || !api.changeTimeline ||
        !api.simpleCcEvent || !api.simpleChangeEvent || !api.tempoEvent || !api.signatureEvent ||
        !api.intRange || !api.arrayList) {
        return false;
    }

    // Midi(name, ppq, totalTicks, tracks, tempoEvents, timeSignatureEvents,
    //      startTick, endTick, ccChangeTimeline, pcChangeTimeline, pbChangeTimeline, path)
    api.midiCtor = env->GetMethodID(api.midi, "<init>",
        "(Ljava/lang/String;IILjava/util/List;Ljava/util/List;Ljava/util/List;II"
        "[Lmai_onsyn/open_rhythm/core/midi/CCTimeline;"
        "[Lmai_onsyn/open_rhythm/core/midi/SingleChangeTimeline;"
        "[Lmai_onsyn/open_rhythm/core/midi/SingleChangeTimeline;"
        "Ljava/lang/String;)V");
    // MidiTrack(name, notes, controllerEvents, tickRange, trackInst, enable, visible)
    api.trackCtor = env->GetMethodID(api.midiTrack, "<init>",
        "(Ljava/lang/String;Ljava/util/List;Ljava/util/List;Lkotlin/ranges/IntRange;IZZ)V");
    api.noteListCtor = env->GetMethodID(api.noteList, "<init>", "([I)V");
    api.ccTimelineCtor = env->GetMethodID(api.ccTimeline, "<init>", "(Ljava/util/List;)V");
    api.changeTimelineCtor = env->GetMethodID(api.changeTimeline, "<init>", "(Ljava/util/List;)V");
    api.simpleCcCtor = env->GetMethodID(api.simpleCcEvent, "<init>", "(III)V");
    api.simpleChangeCtor = env->GetMethodID(api.simpleChangeEvent, "<init>", "(II)V");
    api.tempoCtor = env->GetMethodID(api.tempoEvent, "<init>", "(JD)V");
    api.signatureCtor = env->GetMethodID(api.signatureEvent, "<init>", "(JII)V");
    api.rangeCtor = env->GetMethodID(api.intRange, "<init>", "(II)V");
    api.arrayListCtor = env->GetMethodID(api.arrayList, "<init>", "()V");
    api.listAdd = env->GetMethodID(api.arrayList, "add", "(Ljava/lang/Object;)Z");

    if (!api.midiCtor || !api.trackCtor || !api.noteListCtor || !api.ccTimelineCtor ||
        !api.changeTimelineCtor || !api.simpleCcCtor || !api.simpleChangeCtor ||
        !api.tempoCtor || !api.signatureCtor || !api.rangeCtor || !api.arrayListCtor ||
        !api.listAdd) {
        return false;
    }

    api.ccCompanion = findCompanion(env, "mai_onsyn/open_rhythm/core/midi/MidiCCEvent",
                                    "Lmai_onsyn/open_rhythm/core/midi/MidiCCEvent$Companion;");
    api.pbCompanion = findCompanion(env, "mai_onsyn/open_rhythm/core/midi/MidiPBEvent",
                                    "Lmai_onsyn/open_rhythm/core/midi/MidiPBEvent$Companion;");
    if (!api.ccCompanion || !api.pbCompanion) return false;

    // MidiCCEvent.Companion.of(tick: Long, channel: Int, controller: Int, value: Int)
    jclass ccCompanionClass = findClass(env, "mai_onsyn/open_rhythm/core/midi/MidiCCEvent$Companion");
    jclass pbCompanionClass = findClass(env, "mai_onsyn/open_rhythm/core/midi/MidiPBEvent$Companion");
    if (!ccCompanionClass || !pbCompanionClass) return false;

    api.ccOf = env->GetMethodID(ccCompanionClass, "of", "(JIII)Lmai_onsyn/open_rhythm/core/midi/MidiCCEvent;");
    api.pbOf = env->GetMethodID(pbCompanionClass, "of", "(JII)Lmai_onsyn/open_rhythm/core/midi/MidiPBEvent;");
    env->DeleteLocalRef(ccCompanionClass);
    env->DeleteLocalRef(pbCompanionClass);
    return api.ccOf != nullptr && api.pbOf != nullptr;
}

jobject newList(JNIEnv* env, const JniApi& api) {
    return env->NewObject(api.arrayList, api.arrayListCtor);
}

void listAddLocal(JNIEnv* env, const JniApi& api, jobject list, jobject item) {
    if (item == nullptr) return;
    env->CallBooleanMethod(list, api.listAdd, item);
    env->DeleteLocalRef(item);
}

jobject makeCc(JNIEnv* env, const JniApi& api, int32_t tick, int channel, int controller, int value) {
    return env->CallObjectMethod(api.ccCompanion, api.ccOf,
                                 (jlong)tick, (jint)channel, (jint)controller, (jint)value);
}

jobject makePb(JNIEnv* env, const JniApi& api, int32_t tick, int channel, int value) {
    return env->CallObjectMethod(api.pbCompanion, api.pbOf, (jlong)tick, (jint)channel, (jint)value);
}

jobjectArray buildCcTimelines(JNIEnv* env, const JniApi& api, const Model& model) {
    jobjectArray array = env->NewObjectArray(kChannelCount, api.ccTimeline, nullptr);
    if (array == nullptr) return nullptr;

    for (int ch = 0; ch < kChannelCount; ++ch) {
        jobject list = newList(env, api);
        for (const auto& e : model.timelines[ch].cc) {
            listAddLocal(env, api, list,
                         env->NewObject(api.simpleCcEvent, api.simpleCcCtor,
                                        (jint)e.tick, (jint)e.controller, (jint)e.value));
        }
        jobject timeline = env->NewObject(api.ccTimeline, api.ccTimelineCtor, list);
        env->DeleteLocalRef(list);
        if (timeline != nullptr) {
            env->SetObjectArrayElement(array, ch, timeline);
            env->DeleteLocalRef(timeline);
        }
    }
    return array;
}

jobjectArray buildChangeTimelines(JNIEnv* env, const JniApi& api, const Model& model, bool usePb) {
    jobjectArray array = env->NewObjectArray(kChannelCount, api.changeTimeline, nullptr);
    if (array == nullptr) return nullptr;

    for (int ch = 0; ch < kChannelCount; ++ch) {
        const auto& source = usePb ? model.timelines[ch].pb : model.timelines[ch].pc;
        jobject list = newList(env, api);
        for (const auto& e : source) {
            listAddLocal(env, api, list,
                         env->NewObject(api.simpleChangeEvent, api.simpleChangeCtor,
                                        (jint)e.tick, (jint)e.value));
        }
        jobject timeline = env->NewObject(api.changeTimeline, api.changeTimelineCtor, list);
        env->DeleteLocalRef(list);
        if (timeline != nullptr) {
            env->SetObjectArrayElement(array, ch, timeline);
            env->DeleteLocalRef(timeline);
        }
    }
    return array;
}

/// 该轨道的 controllerEvents：先 CC7=100，再按 tick 归并 CC / PB（同 tick CC 在前）
jobject buildControllerEvents(JNIEnv* env, const JniApi& api, const Model& model, const TrackPlan& plan) {
    const GroupStat& group = model.groups[plan.group];
    jobject list = newList(env, api);
    if (list == nullptr) return nullptr;

    listAddLocal(env, api, list, makeCc(env, api, plan.first, group.channel, 7, 100));

    std::vector<CtrlEv> ccPart;
    std::vector<CtrlEv> pbPart;
    queryCc(model.timelines[group.channel].cc, plan.first, plan.last, ccPart);

    const std::vector<ChangeEv> pbEvents =
        queryChange(model.timelines[group.channel].pb, plan.first, plan.last);
    pbPart.reserve(pbEvents.size());
    for (const auto& e : pbEvents) pbPart.push_back(CtrlEv{e.tick, 0, e.value, true});

    size_t i = 0;
    size_t j = 0;
    while (i < ccPart.size() && j < pbPart.size()) {
        if (ccPart[i].tick <= pbPart[j].tick) {
            const CtrlEv& e = ccPart[i++];
            listAddLocal(env, api, list, makeCc(env, api, e.tick, group.channel, e.a, e.b));
        } else {
            const CtrlEv& e = pbPart[j++];
            listAddLocal(env, api, list, makePb(env, api, e.tick, group.channel, e.b));
        }
    }
    for (; i < ccPart.size(); ++i) {
        const CtrlEv& e = ccPart[i];
        listAddLocal(env, api, list, makeCc(env, api, e.tick, group.channel, e.a, e.b));
    }
    for (; j < pbPart.size(); ++j) {
        const CtrlEv& e = pbPart[j];
        listAddLocal(env, api, list, makePb(env, api, e.tick, group.channel, e.b));
    }
    return list;
}

jobject buildMidi(JNIEnv* env, const JniApi& api, Model& model,
                  const std::string& name, const std::string& path) {
    // 1) 音符：本地块 -> IntArray -> FlattenedNoteList，交出去后立刻归还本地块
    jobject tracks = newList(env, api);
    if (tracks == nullptr) return nullptr;

    jstring trackName = env->NewStringUTF("Unnumbered Track");

    for (auto& plan : model.plans) {
        const jsize length = static_cast<jsize>(plan.count) * 4;
        jintArray flat = env->NewIntArray(length);
        if (flat == nullptr) return nullptr;
        if (length > 0) {
            env->SetIntArrayRegion(flat, 0, length, reinterpret_cast<const jint*>(plan.notes.data()));
        }
        jobject notes = env->NewObject(api.noteList, api.noteListCtor, flat);
        env->DeleteLocalRef(flat);
        if (notes == nullptr) return nullptr;

        jobject controllers = buildControllerEvents(env, api, model, plan);
        if (controllers == nullptr) {
            env->DeleteLocalRef(notes);
            return nullptr;
        }

        jobject range = env->NewObject(api.intRange, api.rangeCtor, (jint)plan.first, (jint)plan.last);
        if (range == nullptr) {
            env->DeleteLocalRef(notes);
            env->DeleteLocalRef(controllers);
            return nullptr;
        }

        jobject track = env->NewObject(api.midiTrack, api.trackCtor, trackName, notes,
                                       controllers, range, (jint)plan.instrument,
                                       static_cast<jboolean>(JNI_TRUE),
                                       static_cast<jboolean>(JNI_TRUE));
        env->DeleteLocalRef(notes);
        env->DeleteLocalRef(controllers);
        env->DeleteLocalRef(range);
        if (track == nullptr) return nullptr;

        listAddLocal(env, api, tracks, track);

        // 归还本地缓冲，避免"本地 + Java"两份音符同时驻留
        std::vector<NoteRec>().swap(plan.notes);
        plan.count = 0;
    }

    // 2) tempo / 拍号
    jobject tempoList = newList(env, api);
    for (const auto& e : model.tempos) {
        listAddLocal(env, api, tempoList,
                     env->NewObject(api.tempoEvent, api.tempoCtor, (jlong)e.tick, (jdouble)e.bpm));
    }
    jobject signatureList = newList(env, api);
    for (const auto& e : model.signatures) {
        listAddLocal(env, api, signatureList,
                     env->NewObject(api.signatureEvent, api.signatureCtor,
                                    (jlong)e.tick, (jint)e.numerator, (jint)e.denominator));
    }

    // 3) 全局时间线
    jobjectArray ccArray = buildCcTimelines(env, api, model);
    jobjectArray pcArray = buildChangeTimelines(env, api, model, false);
    jobjectArray pbArray = buildChangeTimelines(env, api, model, true);
    if (ccArray == nullptr || pcArray == nullptr || pbArray == nullptr) return nullptr;

    jstring jName = env->NewStringUTF(name.c_str());
    jstring jPath = env->NewStringUTF(path.c_str());

    jobject midi = env->NewObject(api.midi, api.midiCtor, jName, (jint)model.ppq, (jint)model.lastTick,
                                  tracks, tempoList, signatureList, (jint)model.firstTick,
                                  (jint)model.lastTick, ccArray, pcArray, pbArray, jPath);
    env->DeleteLocalRef(jName);
    env->DeleteLocalRef(jPath);
    env->DeleteLocalRef(trackName);
    env->DeleteLocalRef(tracks);
    env->DeleteLocalRef(tempoList);
    env->DeleteLocalRef(signatureList);
    env->DeleteLocalRef(ccArray);
    env->DeleteLocalRef(pcArray);
    env->DeleteLocalRef(pbArray);
    return midi;
}

// ---------------------------------------------------------------- 主流程

bool parseNative(const uint8_t* bytes, size_t size, Model& model) {
    MidiHeader header{};
    {
        MidiReader probe(bytes, size);
        if (!probe.readHeader(header)) {
            std::printf("[open_rhythm_jni] not a valid MIDI header\n");
            return false;
        }
    }
    model.ppq = static_cast<int16_t>(header.division);
    if (model.ppq <= 0) {
        std::printf("[open_rhythm_jni] unsupported division: %d\n", static_cast<int>(header.division));
        return false;
    }

    // Pass 1：一次扫描搞定统计 / tempo / 时间线 / 每通道音符区间
    {
        MidiHeader ignored{};
        MidiReader reader(bytes, size);
        (void)reader.readHeader(ignored);
        collectCounts(reader, model);
    }

    // 时间线整理（排序 + simplify），顺序与 Parser.kt 一致
    for (auto& timeline : model.timelines) {
        stableSortByTick(timeline.cc);
        stableSortByTick(timeline.pb);
        stableSortByTick(timeline.pc);
        simplifyChange(timeline.pc, 0);
        simplifyChange(timeline.pb, 8192);
    }

    // 拆分逻辑区间 + 记录每 group 的 plan 起点
    model.groupRanges.resize(model.groups.size());
    model.groupRangeOn.resize(model.groups.size());
    model.planBase.resize(model.groups.size());
    for (size_t i = 0; i < model.groups.size(); ++i) {
        const GroupStat& group = model.groups[i];
        if (model.firstTick > group.firstTick) model.firstTick = group.firstTick;
        if (model.lastTick < group.lastTick) model.lastTick = group.lastTick;

        model.groupRanges[i] = splitRanges(model.timelines[group.channel].pc,
                                          group.firstTick, group.lastTick);
        model.groupRangeOn[i].assign(model.groupRanges[i].size(), 0);

        if (model.firstTick == kIntMax) model.firstTick = 0;   // 与 Kotlin 同位置的兜底
    }

    // Pass 2（按需）：只有被 PC 拆成多段时才需要精确统计每段 ON 数
    bool needExactCount = false;
    for (const auto& ranges : model.groupRanges) {
        if (ranges.size() > 1) {
            needExactCount = true;
            break;
        }
    }
    if (needExactCount) {
        MidiHeader ignored{};
        MidiReader reader(bytes, size);
        (void)reader.readHeader(ignored);
        countRangeOns(reader, model);
    } else {
        for (size_t i = 0; i < model.groups.size(); ++i) {
            model.groupRangeOn[i][0] = model.groups[i].onCount;
        }
    }

    // 分配输出轨道：每段一块缓冲，容量 = 该段 ON 数上界
    int32_t planCount = 0;
    for (size_t i = 0; i < model.groups.size(); ++i) {
        model.planBase[i] = planCount;
        planCount += static_cast<int32_t>(model.groupRanges[i].size());
    }
    model.plans.resize(static_cast<size_t>(planCount));

    int32_t cursor = 0;
    for (size_t i = 0; i < model.groups.size(); ++i) {
        for (size_t r = 0; r < model.groupRanges[i].size(); ++r) {
            TrackPlan& plan = model.plans[static_cast<size_t>(cursor++)];
            plan.group = static_cast<int32_t>(i);
            plan.first = model.groupRanges[i][r].first;
            plan.last = model.groupRanges[i][r].last;
            plan.instrument = model.groupRanges[i][r].instrument;
            const int32_t capacity = model.groupRangeOn[i][r];
            if (capacity > 0) plan.notes.resize(static_cast<size_t>(capacity));
        }
    }

    // Pass 3：FIFO 配对，直写轨道缓冲
    {
        MidiHeader ignored{};
        MidiReader reader(bytes, size);
        (void)reader.readHeader(ignored);
        fillNotes(reader, model);
    }

    sortPlans(model);
    assignDepth(model);
    return true;
}

#ifdef OR_JNI_SELFCHECK
// ---------------------------------------------------------------- 自检（默认关闭）
//  编译时定义 OR_JNI_SELFCHECK 才会编进来，不参与正常路径。
namespace selfcheck {

void run(const Model& model) {
    int32_t noteTotal = 0;
    int32_t bad = 0;

    int32_t base[kPitchCount];
    int32_t acc = 0;
    for (int p = kPitchCount - 1; p >= 0; --p) {
        if (!isBlackKey(p)) {
            base[p] = acc;
            acc += model.pitchOnCount[p];
        }
    }
    for (int p = kPitchCount - 1; p >= 0; --p) {
        if (isBlackKey(p)) {
            base[p] = acc;
            acc += model.pitchOnCount[p];
        }
    }

    std::array<int32_t, kPitchCount> seen{};
    for (const auto& plan : model.plans) {
        if (plan.count > static_cast<int32_t>(plan.notes.size())) ++bad;
        for (int32_t i = 0; i < plan.count; ++i) {
            const NoteRec& n = plan.notes[i];
            ++noteTotal;
            if (n.tick < plan.first || n.tick > plan.last) ++bad;
            if (pitchOfPVC(n.pvc) >= kPitchCount) ++bad;
            if (i > 0 && n.tick < plan.notes[i - 1].tick) ++bad;
            const int pitch = pitchOfPVC(n.pvc);
            if (n.depth < base[pitch] || n.depth >= base[pitch] + model.pitchOnCount[pitch]) ++bad;
            ++seen[pitch];
        }
    }

    for (int p = 0; p < kPitchCount; ++p) {
        if (seen[p] > model.pitchOnCount[p]) ++bad;
    }

    std::printf("[selfcheck] tracks=%zu notes=%d tempos=%zu sigs=%zu bad=%d\n",
                model.plans.size(), noteTotal, model.tempos.size(),
                model.signatures.size(), bad);
}

}  // namespace selfcheck
#endif

}  // namespace open_rhythm_jni

// ============================================================================
//  对外入口：与 JNIMainInterface.cpp 的调用保持同一签名
// ============================================================================
export jobject parseMidi(JNIEnv* env, const uint8_t* bytes, const size_t size,
                         const int drumNoteMiniumDuration, const int basicNoteMiniumDuration,
                         const std::string name, const std::string path) {
    using namespace open_rhythm_jni;

    // 每次调用现查符号（JNI 局部引用随帧自动释放）。开销是一次 FindClass，
    // 相对解析本身可以忽略；换来的是无全局引用泄漏、无静态初始化/线程问题。
    JniApi api{};
    if (!initApi(env, api)) {
        std::printf("[open_rhythm_jni] failed to resolve Kotlin symbols\n");
        return nullptr;
    }

    Model model;
    model.drumShift = drumNoteMiniumDuration;
    model.basicShift = basicNoteMiniumDuration;

    if (!parseNative(bytes, size, model)) return nullptr;

#ifdef OR_JNI_SELFCHECK
    selfcheck::run(model);
#endif

    return buildMidi(env, api, model, name, path);
}
