#include <iostream>
#include <string>

#include "include/mai_onsyn_open_rhythm_natives_NativeUtils.h"
import MidiParser;

JNIEXPORT jobject JNICALL Java_mai_1onsyn_open_1rhythm_natives_NativeUtils_parseMidiNative(JNIEnv* env, jclass, jbyteArray bytes) {
    // jclass midiClass = env->FindClass("Lmai_onsyn/open_rhythm/core/midi/Midi;");
    // if (!midiClass) {
        // std::cerr << "Failed to find class" << std::endl;
        // return nullptr;
    // }
    // jobject midi = env->AllocObject(midiClass);

    jboolean isCopy;
    auto* elements = static_cast<jbyte*>(env->GetPrimitiveArrayCritical(bytes, &isCopy));

    jobject resMidi = parseMidi(reinterpret_cast<uint8_t*>(elements), env->GetArrayLength(bytes), 0, 0);

    env->ReleasePrimitiveArrayCritical(bytes, elements, 0);
    return resMidi;
}