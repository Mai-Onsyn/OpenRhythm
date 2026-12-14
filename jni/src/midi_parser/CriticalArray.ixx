module;
#include <cstdint>
#include <jni.h>
export module CriticalArray;

export class CriticalArray {
    JNIEnv *env;
    jbyteArray jba;

    uint8_t* data = nullptr;
public:

    CriticalArray(JNIEnv *env, jbyteArray jarr): env(env), jba(jarr) {}
    CriticalArray(const CriticalArray&) = delete;
    CriticalArray& operator=(const CriticalArray&) = delete;

    ~CriticalArray() {
        if (data) env->ReleasePrimitiveArrayCritical(jba, data, JNI_ABORT);
    }

    uint8_t* pinned() {
        data = static_cast<uint8_t*>(env->GetPrimitiveArrayCritical(jba, nullptr));
        return data;
    }

    size_t length() const {
        return env->GetArrayLength(jba);
    }

    void release() {
        if (data) {
            env->ReleasePrimitiveArrayCritical(jba, data, JNI_ABORT);
            data = nullptr;
        }
    }
};