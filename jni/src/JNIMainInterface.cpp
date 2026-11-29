#include <iostream>

#include "include/mai_onsyn_open_rhythm_natives_NativeUtils.h"

JNIEXPORT jobject JNICALL Java_mai_1onsyn_open_1rhythm_natives_NativeUtils_parseMidiNative(JNIEnv* env, jclass, jbyteArray bytes) {
    jclass midiClass = env->FindClass("Lmai_onsyn/open_rhythm/core/midi/Midi;");
    if (!midiClass) {
        std::cerr << "Failed to find class" << std::endl;
        return nullptr;
    }
    jobject midi = env->AllocObject(midiClass);

    return midi;
}