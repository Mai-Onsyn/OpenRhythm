module;
#include <cstdint>
#include <iostream>
#include <jni.h>
export module MidiParser;

export jobject parseMidi(uint8_t* bytes, size_t size, int drumNoteMiniumDuration, int basicNoteMiniumDuration) {
    std::cout << size << "\n";
    return nullptr;
}