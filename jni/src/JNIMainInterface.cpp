#include <string>
#include <thread>

#include "mai_onsyn_open_rhythm_natives_NativeUtils.h"
#include "mai_onsyn_open_rhythm_natives_XSynthMidiOutput.h"
#include "xsynth.h"
import MidiParser;
import JNIApi;
import CriticalArray;
import XSynthHandler;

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

static std::string* jStringArrayToStdStringArray(JNIEnv* env, jobjectArray jarr, size_t& outCount) {
    outCount = 0;
    if (jarr == nullptr) return nullptr;

    jsize len = env->GetArrayLength(jarr);
    if (len == 0) return nullptr;

    auto* result = new std::string[len];

    for (jsize i = 0; i < len; ++i) {
        auto js = static_cast<jstring>(env->GetObjectArrayElement(jarr, i));
        if (js == nullptr) {
            result[i] = "";
            continue;
        }

        const char* utf = env->GetStringUTFChars(js, nullptr);
        if (utf == nullptr) {
            env->DeleteLocalRef(js);
            delete[] result;
            outCount = 0;
            return nullptr;
        }

        result[i].assign(utf);
        env->ReleaseStringUTFChars(js, utf);
        env->DeleteLocalRef(js);
    }

    outCount = len;
    return result;
}

JNIEXPORT jobject JNICALL Java_mai_1onsyn_open_1rhythm_natives_NativeUtils_parseMidiNative(
    JNIEnv* env,
    jclass,
    jbyteArray bytes,
    jstring name,
    jstring path,
    jint dnmd,
    jint bnmd
) {
    auto api = createJNIApi(env);
    if (!api) {
        orLog("JVM environment not compatible!");
        return nullptr;
    }
    CriticalArray arr{env, bytes};  // will be release in parseMidi, or call its destructor if parse failed
    return parseMidi(
        *api, arr,
        dnmd, bnmd,
        jstring2string(env, name), jstring2string(env, path)
    );
}

XSynthHandler GLOBAL_XSYNTH{};

JNIEXPORT jlong JNICALL Java_mai_1onsyn_open_1rhythm_natives_XSynthMidiOutput_create(JNIEnv*, jobject) {
    return GLOBAL_XSYNTH.create();
}

JNIEXPORT jboolean JNICALL Java_mai_1onsyn_open_1rhythm_natives_XSynthMidiOutput_destroy(JNIEnv*, jobject, jlong h) {
    return GLOBAL_XSYNTH.destroy(h);
}

JNIEXPORT jboolean JNICALL Java_mai_1onsyn_open_1rhythm_natives_XSynthMidiOutput_loadSoundFont(JNIEnv* env, jobject, jlong h, jstring path) {
    return GLOBAL_XSYNTH.loadSoundFont(h, jstring2string(env, path));
}

JNIEXPORT jboolean JNICALL Java_mai_1onsyn_open_1rhythm_natives_XSynthMidiOutput_loadSoundFonts(JNIEnv* env, jobject, jlong h, jobjectArray arr) {
    size_t len;
    auto strs = jStringArrayToStdStringArray(env, arr, len);
    bool success = GLOBAL_XSYNTH.loadSoundFonts(h, strs, len);
    delete[] strs;
    return success;
}

JNIEXPORT jboolean JNICALL Java_mai_1onsyn_open_1rhythm_natives_XSynthMidiOutput_sendEvent(JNIEnv*, jobject, jlong h, jint e) {
    return GLOBAL_XSYNTH.sendEvent(h, e);
}