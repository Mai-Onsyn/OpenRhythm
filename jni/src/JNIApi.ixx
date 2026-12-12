module;
#include <jni.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <optional>
#include <string>
#include <vector>
#if defined(__ANDROID__)
#include <android/log.h>
#endif
export module JNIApi;
import ParserType;

using std::vector;

export void orLog(const char* msg) {
#if defined(__ANDROID__)
    __android_log_print(ANDROID_LOG_ERROR, "OpenRhythmJNI", "%s", msg);
#else
    std::fputs(msg, stderr);
    std::fputc('\n', stderr);
#endif
}

export struct JNIApi {
    JNIEnv* env = nullptr;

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

jobject findCompanion(JNIEnv* env, const char* ownerClass, const char* companionDescriptor) {
    jclass owner = findClass(env, ownerClass);
    if (owner == nullptr) return nullptr;
    jfieldID field = env->GetStaticFieldID(owner, "Companion", companionDescriptor);
    jobject instance = field != nullptr ? env->GetStaticObjectField(owner, field) : nullptr;
    env->DeleteLocalRef(owner);
    if (instance == nullptr) {
        env->ExceptionDescribe();
        env->ExceptionClear();
    }
    return instance;
}

export std::optional<JNIApi> createJNIApi(JNIEnv* env) {
    JNIApi api;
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
        return std::nullopt;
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
        return std::nullopt;
    }

    api.ccCompanion = findCompanion(env, "mai_onsyn/open_rhythm/core/midi/MidiCCEvent",
                                    "Lmai_onsyn/open_rhythm/core/midi/MidiCCEvent$Companion;");
    api.pbCompanion = findCompanion(env, "mai_onsyn/open_rhythm/core/midi/MidiPBEvent",
                                    "Lmai_onsyn/open_rhythm/core/midi/MidiPBEvent$Companion;");
    if (!api.ccCompanion || !api.pbCompanion) return std::nullopt;

    // MidiCCEvent.Companion.of(tick: Long, channel: Int, controller: Int, value: Int)
    jclass ccCompanionClass = findClass(env, "mai_onsyn/open_rhythm/core/midi/MidiCCEvent$Companion");
    jclass pbCompanionClass = findClass(env, "mai_onsyn/open_rhythm/core/midi/MidiPBEvent$Companion");
    if (!ccCompanionClass || !pbCompanionClass) return std::nullopt;

    api.ccOf = env->GetMethodID(ccCompanionClass, "of", "(JIII)Lmai_onsyn/open_rhythm/core/midi/MidiCCEvent;");
    api.pbOf = env->GetMethodID(pbCompanionClass, "of", "(JII)Lmai_onsyn/open_rhythm/core/midi/MidiPBEvent;");
    env->DeleteLocalRef(ccCompanionClass);
    env->DeleteLocalRef(pbCompanionClass);
    if (api.ccOf == nullptr || api.pbOf == nullptr) return std::nullopt;

    api.env = env;
    return api;
}

// 返回 list 中 tick <= target 的最后一个下标，找不到返回 -1
static int32_t lastSimpleEventAtMost(const vector<SimpleEvent>& list, int32_t target) {
    int32_t lo = 0;
    int32_t hi = static_cast<int32_t>(list.size()) - 1;
    int32_t found = -1;
    while (lo <= hi) {
        const int32_t mid = lo + ((hi - lo) >> 1);
        if (static_cast<int32_t>(list[mid].tick) <= target) {
            found = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return found;
}

// 返回 list 中 tick <= target 的最后一个下标，找不到返回 -1
static int32_t lastCcEventAtMost(const vector<CCEvent>& list, int32_t target) {
    int32_t lo = 0;
    int32_t hi = static_cast<int32_t>(list.size()) - 1;
    int32_t found = -1;
    while (lo <= hi) {
        const int32_t mid = lo + ((hi - lo) >> 1);
        if (static_cast<int32_t>(list[mid].tick) <= target) {
            found = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return found;
}

static vector<SimpleEvent> querySimpleChange(
    const vector<SimpleEvent>& list, int32_t first, int32_t last) {
    vector<SimpleEvent> out;
    if (list.empty()) return out;

    const int32_t end = lastSimpleEventAtMost(list, last);
    if (end < 0) return out;

    const int32_t start = lastSimpleEventAtMost(list, first);
    if (start < 0) {
        out.reserve(static_cast<size_t>(end) + 1);
        for (int32_t i = 0; i <= end; ++i) {
            out.push_back(SimpleEvent{
                static_cast<int32_t>(list[i].tick),
                static_cast<int32_t>(list[i].value)});
        }
        return out;
    }

    out.reserve(static_cast<size_t>(end - start) + 1);
    out.push_back(SimpleEvent{first, static_cast<int32_t>(list[start].value)});
    for (int32_t i = start + 1; i <= end; ++i) {
        out.push_back(SimpleEvent{
            static_cast<int32_t>(list[i].tick),
            static_cast<int32_t>(list[i].value)});
    }
    return out;
}

static vector<CCEvent> queryCc(
    const vector<CCEvent>& list, int32_t first, int32_t last) {
    vector<CCEvent> out;

    int32_t state[128];
    std::fill(std::begin(state), std::end(state), -1);

    int32_t searchIndex = 0;
    for (int32_t i = 0; i < static_cast<int32_t>(list.size()); ++i) {
        if (static_cast<int32_t>(list[i].tick) > first) {
            searchIndex = i;
            break;
        }
        state[static_cast<int32_t>(list[i].controller) & 0x7F] =
            static_cast<int32_t>(list[i].value);
        if (i + 1 == static_cast<int32_t>(list.size())) searchIndex = i + 1;
    }

    for (int32_t c = 0; c < 128; ++c) {
        if (state[c] != -1) {
            out.push_back(CCEvent{first,
                                  static_cast<int16_t>(c),
                                  static_cast<int16_t>(state[c])});
        }
    }
    for (int32_t i = searchIndex; i < static_cast<int32_t>(list.size()); ++i) {
        if (static_cast<int32_t>(list[i].tick) > last) break;
        out.push_back(CCEvent{
            static_cast<int32_t>(list[i].tick),
            static_cast<int16_t>(list[i].controller),
            static_cast<int16_t>(list[i].value)});
    }
    return out;
}

export jobject buildMidi(
    const JNIApi& api,
    const std::string& name,
    const std::string& path,
    const int32_t ppq,
    int32_t** noteBuffers,
    const vector<TrackRange>& tracks,
    const vector<TempoEvent>& tempoEvents,
    const vector<TimeSignatureEvent>& signatureEvents,
    const vector<CCEvent>* ccTimelines,
    const vector<SimpleEvent>* pcTimelines,
    const vector<SimpleEvent>* pbTimelines)
{
    JNIEnv* env = api.env;
    if (env == nullptr) return nullptr;

    auto newList = [&]() -> jobject {
        return env->NewObject(api.arrayList, api.arrayListCtor);
    };

    auto addToList = [&](jobject list, jobject item) {
        if (list == nullptr || item == nullptr) return;
        env->CallBooleanMethod(list, api.listAdd, item);
        env->DeleteLocalRef(item);
    };

    auto makeCc = [&](int32_t tick, int32_t channel, int32_t controller, int32_t value) -> jobject {
        return env->CallObjectMethod(api.ccCompanion, api.ccOf,
                                     static_cast<jlong>(tick),
                                     static_cast<jint>(channel),
                                     static_cast<jint>(controller),
                                     static_cast<jint>(value));
    };

    auto makePb = [&](int32_t tick, int32_t channel, int32_t value) -> jobject {
        return env->CallObjectMethod(api.pbCompanion, api.pbOf,
                                     static_cast<jlong>(tick),
                                     static_cast<jint>(channel),
                                     static_cast<jint>(value));
    };

    auto buildControllerEvents = [&](const TrackRange& range) -> jobject {
        jobject list = newList();
        if (list == nullptr) return nullptr;

        addToList(list, makeCc(range.min, range.channel, 7, 100));

        const vector<CCEvent> ccPart =
            queryCc(ccTimelines[range.channel], range.min, range.max);
        const vector<SimpleEvent> pbPart =
            querySimpleChange(pbTimelines[range.channel], range.min, range.max);

        size_t i = 0;
        size_t j = 0;
        while (i < ccPart.size() && j < pbPart.size()) {
            if (ccPart[i].tick <= pbPart[j].tick) {
                const CCEvent& e = ccPart[i++];
                addToList(list, makeCc(e.tick, range.channel, e.controller, e.value));
            } else {
                const SimpleEvent& e = pbPart[j++];
                addToList(list, makePb(e.tick, range.channel, e.value));
            }
        }
        for (; i < ccPart.size(); ++i) {
            const CCEvent& e = ccPart[i];
            addToList(list, makeCc(e.tick, range.channel, e.controller, e.value));
        }
        for (; j < pbPart.size(); ++j) {
            const SimpleEvent& e = pbPart[j];
            addToList(list, makePb(e.tick, range.channel, e.value));
        }
        return list;
    };

    int32_t startTick = 0;
    int32_t endTick = 0;
    if (!tracks.empty()) {
        startTick = static_cast<int32_t>(tracks.front().min);
        endTick = static_cast<int32_t>(tracks.front().max);
        for (const TrackRange& range : tracks) {
            startTick = std::min(startTick, static_cast<int32_t>(range.min));
            endTick = std::max(endTick, static_cast<int32_t>(range.max));
        }
    }

    jobject trackList = newList();
    if (trackList == nullptr) return nullptr;

    jstring trackName = env->NewStringUTF("Unnumbered Track");
    if (trackName == nullptr) return nullptr;

    for (size_t i = 0; i < tracks.size(); ++i) {
        const TrackRange& range = tracks[i];

        const jsize length = static_cast<jsize>(range.noteCount) * 4;
        jintArray flat = env->NewIntArray(length);
        if (flat == nullptr) return nullptr;

        if (length > 0) {
            if (noteBuffers[i] == nullptr) {
                env->DeleteLocalRef(flat);
                return nullptr;
            }
            env->SetIntArrayRegion(flat, 0, length, noteBuffers[i]);
            delete[] noteBuffers[i];
        }
        jobject notes = env->NewObject(api.noteList, api.noteListCtor, flat);
        env->DeleteLocalRef(flat);
        if (notes == nullptr) return nullptr;

        // 控制器事件
        jobject controllers = buildControllerEvents(range);
        if (controllers == nullptr) {
            env->DeleteLocalRef(notes);
            return nullptr;
        }

        // tickRange
        jobject tickRange = env->NewObject(api.intRange, api.rangeCtor,
                                           static_cast<jint>(range.min),
                                           static_cast<jint>(range.max));
        if (tickRange == nullptr) {
            env->DeleteLocalRef(notes);
            env->DeleteLocalRef(controllers);
            return nullptr;
        }

        // MidiTrack(name, notes, controllers, tickRange, trackInst, enable, visible)
        jobject track = env->NewObject(api.midiTrack, api.trackCtor,
                                       trackName, notes, controllers, tickRange,
                                       static_cast<jint>(range.pcValue),
                                       static_cast<jboolean>(JNI_TRUE),
                                       static_cast<jboolean>(JNI_TRUE));
        env->DeleteLocalRef(notes);
        env->DeleteLocalRef(controllers);
        env->DeleteLocalRef(tickRange);
        if (track == nullptr) return nullptr;

        addToList(trackList, track);
    }

    jobject tempoList = newList();
    if (tempoList == nullptr) return nullptr;
    for (const TempoEvent& e : tempoEvents) {
        jobject item = env->NewObject(api.tempoEvent, api.tempoCtor,
                                      static_cast<jlong>(e.tick),
                                      static_cast<jdouble>(e.value));
        addToList(tempoList, item);
    }

    jobject signatureList = newList();
    if (signatureList == nullptr) return nullptr;
    for (const TimeSignatureEvent& e : signatureEvents) {
        jobject item = env->NewObject(api.signatureEvent, api.signatureCtor,
                                      static_cast<jlong>(e.tick),
                                      static_cast<jint>(e.numerator),
                                      static_cast<jint>(e.denominator));
        addToList(signatureList, item);
    }

    jobjectArray ccArray = env->NewObjectArray(16, api.ccTimeline, nullptr);
    jobjectArray pcArray = env->NewObjectArray(16, api.changeTimeline, nullptr);
    jobjectArray pbArray = env->NewObjectArray(16, api.changeTimeline, nullptr);
    if (ccArray == nullptr || pcArray == nullptr || pbArray == nullptr) return nullptr;

    for (int ch = 0; ch < 16; ++ch) {
        // CC 时间线
        {
            jobject list = newList();
            if (list == nullptr) return nullptr;
            for (const CCEvent& e : ccTimelines[ch]) {
                jobject item = env->NewObject(api.simpleCcEvent, api.simpleCcCtor,
                                              static_cast<jint>(e.tick),
                                              static_cast<jint>(e.controller),
                                              static_cast<jint>(e.value));
                addToList(list, item);
            }
            jobject timeline = env->NewObject(api.ccTimeline, api.ccTimelineCtor, list);
            env->DeleteLocalRef(list);
            if (timeline == nullptr) return nullptr;
            env->SetObjectArrayElement(ccArray, ch, timeline);
            env->DeleteLocalRef(timeline);
        }

        // PC 时间线
        {
            jobject list = newList();
            if (list == nullptr) return nullptr;
            for (const SimpleEvent& e : pcTimelines[ch]) {
                jobject item = env->NewObject(api.simpleChangeEvent, api.simpleChangeCtor,
                                              static_cast<jint>(e.tick),
                                              static_cast<jint>(e.value));
                addToList(list, item);
            }
            jobject timeline = env->NewObject(api.changeTimeline, api.changeTimelineCtor, list);
            env->DeleteLocalRef(list);
            if (timeline == nullptr) return nullptr;
            env->SetObjectArrayElement(pcArray, ch, timeline);
            env->DeleteLocalRef(timeline);
        }

        // PB 时间线
        {
            jobject list = newList();
            if (list == nullptr) return nullptr;
            for (const SimpleEvent& e : pbTimelines[ch]) {
                jobject item = env->NewObject(api.simpleChangeEvent, api.simpleChangeCtor,
                                              static_cast<jint>(e.tick),
                                              static_cast<jint>(e.value));
                addToList(list, item);
            }
            jobject timeline = env->NewObject(api.changeTimeline, api.changeTimelineCtor, list);
            env->DeleteLocalRef(list);
            if (timeline == nullptr) return nullptr;
            env->SetObjectArrayElement(pbArray, ch, timeline);
            env->DeleteLocalRef(timeline);
        }
    }

    jstring jName = env->NewStringUTF(name.c_str());
    jstring jPath = env->NewStringUTF(path.c_str());

    jobject midi = env->NewObject(api.midi, api.midiCtor,
                                  jName, static_cast<jint>(ppq),
                                  static_cast<jint>(endTick),
                                  trackList, tempoList, signatureList,
                                  static_cast<jint>(startTick),
                                  static_cast<jint>(endTick),
                                  ccArray, pcArray, pbArray, jPath);

    env->DeleteLocalRef(jName);
    env->DeleteLocalRef(jPath);
    env->DeleteLocalRef(trackName);
    env->DeleteLocalRef(trackList);
    env->DeleteLocalRef(tempoList);
    env->DeleteLocalRef(signatureList);
    env->DeleteLocalRef(ccArray);
    env->DeleteLocalRef(pcArray);
    env->DeleteLocalRef(pbArray);
    return midi;
}