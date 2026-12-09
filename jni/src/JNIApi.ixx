module;
#include <jni.h>
#include <optional>
export module JNIApi;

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