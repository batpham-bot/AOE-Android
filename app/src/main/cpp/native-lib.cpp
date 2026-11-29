#include <jni.h>

extern "C"
JNIEXPORT jstring JNICALL
Java_com_batpham_aoe_MainActivity_nativeEngineStatus(JNIEnv *env, jclass) {
    return env->NewStringUTF(
        "Native C++ bridge ready. The upstream game engine is not integrated yet.");
}
