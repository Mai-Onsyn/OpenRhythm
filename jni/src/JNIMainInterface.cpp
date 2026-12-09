#include <print>
#include <string>

#include "include/mai_onsyn_open_rhythm_natives_NativeUtils.h"
import MidiParser;
import JNIApi;

std::string jstring2string(JNIEnv* env, const jstring jstr) {
    if (jstr == nullptr) {
        return "";
    }
    const auto cstr = env->GetStringUTFChars(jstr, nullptr);
    if (cstr == nullptr) {
        return "";
    }
    std::string result(cstr);
    env->ReleaseStringUTFChars(jstr, cstr);
    return result;
}

JNIEXPORT jobject JNICALL Java_mai_1onsyn_open_1rhythm_natives_NativeUtils_parseMidiNative(JNIEnv* env, jclass, jbyteArray bytes, jstring name, jstring path, jint dnmd, jint bnmd) {
    // jclass midiClass = env->FindClass("Lmai_onsyn/open_rhythm/core/midi/Midi;");
    // if (!midiClass) {
        // std::cerr << "Failed to find class" << std::endl;
        // return nullptr;
    // }
    // jobject midi = env->AllocObject(midiClass);

    auto api = createJNIApi(env);
    if (!api) {
        std::print("JVM environment not compatible!");
        return nullptr;
    }
    jboolean isCopy;
    auto* elements = static_cast<jbyte*>(env->GetPrimitiveArrayCritical(bytes, &isCopy));

    jobject resMidi = parseMidi(*api, reinterpret_cast<uint8_t*>(elements), env->GetArrayLength(bytes), dnmd, bnmd, jstring2string(env, name), jstring2string(env, path));

    env->ReleasePrimitiveArrayCritical(bytes, elements, 0);
    return resMidi;
}