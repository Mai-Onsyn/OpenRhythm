module;
#include <chrono>
#include <map>
#include <cstdint>
#include "xsynth.h"
#include "force_inline.h"
export module XSynthHandler;

using std::string;
using std::map;
using std::chrono::steady_clock;

int64_t randomHandle() {
    static uint64_t state = static_cast<uint64_t>(steady_clock::now().time_since_epoch().count());

    state += 0x9E3779B97F4A7C15ULL;
    uint64_t z = state;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    z ^= z >> 31;

    return static_cast<int64_t>((z & 0x7FFFFFFFFFFFFFFFULL) | 1);
}

struct XSynthObject {
    XSynth_RealtimeSynth synthHandle;
    XSynth_Soundfont* soundfonts;
    size_t soundfontsSize;
};

export class XSynthHandler {
    map<int64_t, XSynthObject> pool{};
public:

    FORCE_INLINE int64_t create() {
        XSynth_RealtimeConfig config = XSynth_GenDefault_RealtimeConfig();
        XSynth_RealtimeSynth synth = XSynth_Realtime_Create(config);

        if (synth.synth == nullptr) return -1;

        int64_t handle;
        while (true) {
            handle = randomHandle();
            if (!pool.contains(handle)) break;
        }
        pool[handle] = { synth };
        return handle;
    }

    FORCE_INLINE bool destroy(const int64_t handle) {
        if (!pool.contains(handle)) return false;

        const XSynthObject& object = pool[handle];

        if (object.synthHandle.synth != nullptr) {
            if (object.soundfonts != nullptr) {
                XSynth_Realtime_ClearSoundfonts(object.synthHandle);
                for (int i = 0; i < object.soundfontsSize; i++) {
                    XSynth_Soundfont_Remove(object.soundfonts[i]);
                }
                delete[] object.soundfonts;
            }
            XSynth_Realtime_Drop(object.synthHandle);
        }
        pool.erase(handle);
        return true;
    }

    FORCE_INLINE bool loadSoundFont(const int64_t handle, const string& path) {
        if (!pool.contains(handle)) return false;

        XSynthObject& object = pool[handle];
        XSynth_RealtimeSynth& synth = object.synthHandle;

        XSynth_SoundfontOptions sf_opts = XSynth_GenDefault_SoundfontOptions();
        sf_opts.stream_params = XSynth_Realtime_GetStreamParams(synth);

        XSynth_Soundfont sf = XSynth_Soundfont_LoadNew(path.c_str(), sf_opts);
        if (sf.soundfont == nullptr) return false;

        XSynth_Realtime_SetSoundfonts(synth, &sf, 1);
        object.soundfonts = &sf;
        object.soundfontsSize = 1;
        return true;
    }

    FORCE_INLINE bool loadSoundFonts(const int64_t handle, const string* paths, const size_t count) {
        if (!pool.contains(handle)) return false;

        XSynthObject& object = pool[handle];
        XSynth_RealtimeSynth& synth = object.synthHandle;

        XSynth_SoundfontOptions sf_opts = XSynth_GenDefault_SoundfontOptions();
        sf_opts.stream_params = XSynth_Realtime_GetStreamParams(synth);

        auto soundfonts = new XSynth_Soundfont[count];
        size_t loaded = 0;
        for (int i = 0; i < count; i++) {
            XSynth_Soundfont sf = XSynth_Soundfont_LoadNew(paths[i].c_str(), sf_opts);
            if (sf.soundfont != nullptr) {
                soundfonts[loaded++] = sf;
            }
        }

        XSynth_Realtime_SetSoundfonts(synth, soundfonts, loaded);
        object.soundfonts = soundfonts;
        object.soundfontsSize = loaded;
        return true;
    }

    FORCE_INLINE bool sendEvent(const int64_t handle, const uint32_t rawData) {
        if (!pool.contains(handle)) return false;
        XSynth_Realtime_SendEventU32(pool[handle].synthHandle, rawData);
        return true;
    }
};