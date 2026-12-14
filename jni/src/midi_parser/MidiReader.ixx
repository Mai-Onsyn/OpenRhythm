module;
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>
#include <optional>
export module MidiReader;

static_assert(std::endian::native == std::endian::little ||
              std::endian::native == std::endian::big,
              "mixed-endian platform not supported");

export struct MidiHeader {
    uint32_t length;
    uint16_t format;
    uint16_t numberOfTracks;
    uint16_t division;
};

export enum class MidiEventType : uint8_t {
    MidiChannel,   // 0x8n ~ 0xEn
    Meta,          // 0xFF
    SysEx          // 0xF0 / 0xF7
};

export struct MidiEventView {
    MidiEventType type;
    uint32_t deltaTime;

    uint8_t status;
    uint8_t data1 = 0;
    uint8_t data2 = 0;
    bool    hasData2 = false;

    uint8_t metaType = 0;
    std::span<const uint8_t> metaData;

    std::span<const uint8_t> sysExData;

    [[nodiscard]] constexpr bool isChannelMessage() const noexcept {
        return type == MidiEventType::MidiChannel;
    }
    [[nodiscard]] constexpr bool isMeta() const noexcept {
        return type == MidiEventType::Meta;
    }
    [[nodiscard]] constexpr bool isSysEx() const noexcept {
        return type == MidiEventType::SysEx;
    }
};

export class MidiReader {
    const uint8_t* data;
    const size_t size;

    uint32_t cursor = 0;
    uint32_t limit = 0;    // current readable limit
    uint32_t trackEnd = 0;

    int32_t trackIndex = -1;
    uint8_t runningStatus = 0;

    [[nodiscard]] bool canRead(const size_t n) const noexcept {
        return n <= static_cast<size_t>(limit - cursor);
    }

    [[nodiscard]] std::optional<uint8_t> readUInt8() noexcept {
        if (!canRead(1)) return std::nullopt;
        return data[cursor++];
    }

    [[nodiscard]] std::optional<uint16_t> readUInt16BE() noexcept {
        if (!canRead(2)) return std::nullopt;
        uint16_t v;
        std::memcpy(&v, data + cursor, sizeof(v));
        if constexpr (std::endian::native == std::endian::little)
            v = std::byteswap(v);
        cursor += 2;
        return v;
    }

    [[nodiscard]] std::optional<uint32_t> readUInt32BE() noexcept {
        if (!canRead(4)) return std::nullopt;
        uint32_t v;
        std::memcpy(&v, data + cursor, sizeof(v));
        if constexpr (std::endian::native == std::endian::little)
            v = std::byteswap(v);
        cursor += 4;
        return v;
    }

    [[nodiscard]] std::optional<uint32_t> readVLQ() noexcept {
        uint32_t value = 0;
        for (int i = 0; i < 4; ++i) {
            if (!canRead(1)) return std::nullopt;
            const uint8_t byte = data[cursor++];
            value = (value << 7) | (byte & 0x7F);
            if ((byte & 0x80) == 0) return value;
        }
        return std::nullopt;
    }

    [[nodiscard]] static constexpr int channelDataBytes(const uint8_t status) noexcept {
        if (status < 0x80) return -1;
        const uint8_t hi = status & 0xF0;
        if (hi == 0xC0 || hi == 0xD0) return 1;   // PC | CP 无data2
        if (hi >= 0x80 && hi <= 0xE0) return 2;
        return -1;
    }

    [[nodiscard]] bool readEventBody(MidiEventView& ev) noexcept {
        if (!canRead(1)) return false;

        if (const uint8_t status = data[cursor]; status < 0x80) {
            if (runningStatus == 0) return false;
            ev.type = MidiEventType::MidiChannel;
            ev.status = runningStatus;
        } else {
            cursor++;
            if (status == 0xFF) {
                runningStatus = 0;
                ev.type = MidiEventType::Meta;
                return readMetaBody(ev);
            }
            if (status == 0xF0 || status == 0xF7) {
                runningStatus = 0;
                ev.type = MidiEventType::SysEx;
                return readSysExBody(ev);
            }
            if (channelDataBytes(status) < 0) return false;
            runningStatus = status;
            ev.type = MidiEventType::MidiChannel;
            ev.status = status;
        }

        const int nData = channelDataBytes(ev.status);
        if (nData < 0) return false;

        const auto d1 = readUInt8();
        if (!d1) return false;
        ev.data1 = *d1;
        ev.hasData2 = nData == 2;
        if (ev.hasData2) {
            const auto d2 = readUInt8();
            if (!d2) return false;
            ev.data2 = *d2;
        }
        return true;
    }

    [[nodiscard]] bool readMetaBody(MidiEventView& ev) noexcept {
        const auto metaType = readUInt8();
        if (!metaType) return false;
        ev.metaType = *metaType;

        const auto len = readVLQ();
        if (!len) return false;

        if (!canRead(*len)) return false;
        ev.metaData = std::span(data + cursor, *len);
        cursor += *len;
        return true;
    }

    [[nodiscard]] bool readSysExBody(MidiEventView& ev) noexcept {
        const auto len = readVLQ();
        if (!len) return false;

        if (!canRead(*len)) return false;
        ev.sysExData = std::span(data + cursor, *len);
        cursor += *len;
        return true;
    }

public:
    MidiReader(const uint8_t* data, const size_t size) noexcept : data(data), size(size) {}

    [[nodiscard]] bool readHeader(MidiHeader& out) noexcept {
        cursor = 0;
        limit = static_cast<uint32_t>(size);
        trackIndex = -1;
        trackEnd = 0;
        runningStatus = 0;

        if (size < 14) return false;
        if (std::memcmp(data, "MThd", 4) != 0) return false;
        cursor = 4;

        const auto len = readUInt32BE();
        if (!len) return false;
        out.length = *len;
        if (out.length < 6) return false;
        if (out.length > size - 8) return false;

        out.format = *readUInt16BE();
        out.numberOfTracks = *readUInt16BE();
        out.division = *readUInt16BE();

        cursor = 8 + out.length;
        return true;
    }

    [[nodiscard]] bool hasNextTrack() const noexcept {
        uint32_t pos = cursor;
        if (trackIndex >= 0 && pos < trackEnd) pos = trackEnd;

        if (static_cast<size_t>(pos) + 8 > size) return false;
        return std::memcmp(data + pos, "MTrk", 4) == 0;
    }

    /// 进入下一条轨道 若当前轨道未读完 会自动跳到其末尾
    [[nodiscard]] bool nextTrack() noexcept {
        if (trackIndex >= 0 && cursor < trackEnd) cursor = trackEnd;

        limit = static_cast<uint32_t>(size);
        if (!canRead(8)) return false;
        if (std::memcmp(data + cursor, "MTrk", 4) != 0) return false;
        cursor += 4;

        const auto len = readUInt32BE();
        if (!len) return false;
        if (*len > size - cursor) return false;

        trackEnd = cursor + *len;
        limit = trackEnd;
        ++trackIndex;
        runningStatus = 0;
        return true;
    }

    [[nodiscard]] int32_t currentTrackIndex() const noexcept { return trackIndex; }

    [[nodiscard]] bool hasNextEvent() const noexcept {
        return cursor < trackEnd;
    }

    [[nodiscard]] bool atTrackEnd() const noexcept {
        return cursor >= trackEnd;
    }

    [[nodiscard]] bool nextEvent(MidiEventView& ev) noexcept {
        if (!hasNextEvent()) return false;

        const auto dt = readVLQ();
        if (!dt) return false;
        ev.deltaTime = *dt;

        return readEventBody(ev);
    }

    [[nodiscard]] uint32_t currentOffset() const noexcept { return cursor; }
    [[nodiscard]] uint32_t currentTrackEnd() const noexcept { return trackEnd; }
};

export template <typename F>
void forEachEvent(MidiReader& reader, MidiEventView& ev, F&& fn) {
    while (reader.hasNextTrack()) {
        if (!reader.nextTrack()) break;
        const int32_t trackIndex = reader.currentTrackIndex();
        uint32_t currentTick = 0;
        while (reader.hasNextEvent()) {
            if (!reader.nextEvent(ev)) break;
            currentTick += ev.deltaTime;
            fn(trackIndex, currentTick);
        }
    }
}