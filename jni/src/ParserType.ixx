module;
#include <cstdint>
export module ParserType;

export struct TempoEvent {
    int64_t tick;   // 对齐用memcmp
    double value;
};

export struct TimeSignatureEvent {
    int32_t tick;
    int16_t numerator;
    int16_t denominator;
};

export struct NoteEvent {
    int32_t tick;
    int16_t pitch;
    int16_t velocity;    // 0 = Note OFF
};

export struct CCEvent {
    int32_t tick;
    int16_t controller;
    int16_t value;
};

export struct SimpleEvent {
    int32_t tick;
    int32_t value;
};

export struct TrackRange {
    int32_t min = 2147483647;
    int32_t max = -1;
    int32_t pcValue = 0;
    int32_t originalTrackIdx = 0;
    int32_t channel = 0;
    uint32_t onCount = 0; // 被pc拆轨道的时候扫描填充，一般路径是复用第一次扫描的统计
    int32_t trackID = -1;
    int32_t noteCount = 0;
};
