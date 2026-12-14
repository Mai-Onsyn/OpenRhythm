#include <string>
#include "mai_onsyn_open_rhythm_natives_NativeUtils.h"
import MidiParser;
import JNIApi;
import CriticalArray;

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
    auto api = createJNIApi(env);
    if (!api) {
        orLog("JVM environment not compatible!");
        return nullptr;
    }
    CriticalArray arr{env, bytes};  // will be release in parseMidi, or call its destructor if parse failed

    jobject resMidi = parseMidi(*api, arr, dnmd, bnmd, jstring2string(env, name), jstring2string(env, path));

    return resMidi;
}