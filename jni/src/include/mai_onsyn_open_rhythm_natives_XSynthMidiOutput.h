/* Hand-written JNI header for mai_onsyn.open_rhythm.natives.XSynthMidiOutput */
#include <jni.h>
/* Header for class mai_onsyn_open_rhythm_natives_XSynthMidiOutput */

#ifndef _Included_mai_onsyn_open_rhythm_natives_XSynthMidiOutput
#define _Included_mai_onsyn_open_rhythm_natives_XSynthMidiOutput
#ifdef __cplusplus
extern "C" {
#endif

/*
 * Class:     mai_onsyn_open_rhythm_natives_XSynthMidiOutput
 * Method:    create
 * Signature: ()J
 */
JNIEXPORT jlong JNICALL Java_mai_1onsyn_open_1rhythm_natives_XSynthMidiOutput_create
  (JNIEnv *, jobject);

/*
 * Class:     mai_onsyn_open_rhythm_natives_XSynthMidiOutput
 * Method:    destroy
 * Signature: (J)Z
 */
JNIEXPORT jboolean JNICALL Java_mai_1onsyn_open_1rhythm_natives_XSynthMidiOutput_destroy
  (JNIEnv *, jobject, jlong);

/*
 * Class:     mai_onsyn_open_rhythm_natives_XSynthMidiOutput
 * Method:    loadSoundFont
 * Signature: (JLjava/lang/String;)Z
 */
JNIEXPORT jboolean JNICALL Java_mai_1onsyn_open_1rhythm_natives_XSynthMidiOutput_loadSoundFont
  (JNIEnv *, jobject, jlong, jstring);

/*
 * Class:     mai_onsyn_open_rhythm_natives_XSynthMidiOutput
 * Method:    loadSoundFonts
 * Signature: (J[Ljava/lang/String;)Z
 */
JNIEXPORT jboolean JNICALL Java_mai_1onsyn_open_1rhythm_natives_XSynthMidiOutput_loadSoundFonts
  (JNIEnv *, jobject, jlong, jobjectArray);

/*
 * Class:     mai_onsyn_open_rhythm_natives_XSynthMidiOutput
 * Method:    sendEvent
 * Signature: (JI)Z
 */
JNIEXPORT jboolean JNICALL Java_mai_1onsyn_open_1rhythm_natives_XSynthMidiOutput_sendEvent
  (JNIEnv *, jobject, jlong, jint);

#ifdef __cplusplus
}
#endif
#endif
