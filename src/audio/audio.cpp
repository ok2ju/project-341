#include "audio/audio.h"

#include "core/log.h"

#include <miniaudio.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <utility>

namespace p341 {

namespace {

// Closes an object of miniaudio that its init function opened, then frees it.
struct Close {
    void operator()(ma_context *context) const {
        ma_context_uninit(context);
        delete context;
    }
    void operator()(ma_engine *mixer) const {
        ma_engine_uninit(mixer);
        delete mixer;
    }
    void operator()(ma_sound *sound) const {
        ma_sound_uninit(sound);
        delete sound;
    }
};
using ContextPtr = std::unique_ptr<ma_context, Close>;
using MixerPtr = std::unique_ptr<ma_engine, Close>;
using SoundPtr = std::unique_ptr<ma_sound, Close>;

// The log gets the cause, because the game runs on without sound.
void warnNotOpen(std::string_view cause) {
    logWarn("audio: the sound device does not open: " + std::string(cause));
}

// Null when the system has no sound.
ContextPtr openContext(AudioDevice device) {
    const ma_backend nullBackend = ma_backend_null;
    const bool wantsNull = device == AudioDevice::Null;
    auto context = std::make_unique<ma_context>();
    const ma_result result = ma_context_init(wantsNull ? &nullBackend : nullptr, wantsNull ? 1 : 0,
                                             nullptr, context.get());
    if (result != MA_SUCCESS) {
        warnNotOpen(ma_result_description(result));
        return nullptr;
    }
    ContextPtr opened(context.release());
    // With no other backend, miniaudio takes the null backend, which plays nothing.
    if (!wantsNull && opened->backend == ma_backend_null) {
        warnNotOpen("the system has no sound backend");
        return nullptr;
    }
    return opened;
}

// Null when the device does not open or does not start.
MixerPtr openMixer(ma_context &context) {
    ma_engine_config config = ma_engine_config_init();
    config.pContext = &context;
    // `ma_engine_init` does not clean up after a device that does not start, so it starts below.
    config.noAutoStart = MA_TRUE;
    auto mixer = std::make_unique<ma_engine>();
    if (const ma_result result = ma_engine_init(&config, mixer.get()); result != MA_SUCCESS) {
        warnNotOpen(ma_result_description(result));
        return nullptr;
    }
    MixerPtr opened(mixer.release());
    if (const ma_result result = ma_engine_start(opened.get()); result != MA_SUCCESS) {
        warnNotOpen(ma_result_description(result));
        return nullptr;
    }
    ma_engine_listener_set_world_up(opened.get(), 0, 0.0f, 0.0f, 1.0f);
    return opened;
}

// Null when the file is missing or is no sound. `path` is UTF-8.
SoundPtr loadSound(ma_engine &mixer, const std::string &path) {
    const std::filesystem::path file(std::u8string(path.begin(), path.end()));
    auto sound = std::make_unique<ma_sound>();
#ifdef _WIN32
    const ma_result result = ma_sound_init_from_file_w(&mixer, file.c_str(), MA_SOUND_FLAG_DECODE,
                                                       nullptr, nullptr, sound.get());
#else
    const ma_result result = ma_sound_init_from_file(&mixer, file.c_str(), MA_SOUND_FLAG_DECODE,
                                                     nullptr, nullptr, sound.get());
#endif
    if (result != MA_SUCCESS) {
        return nullptr;
    }
    return SoundPtr(sound.release());
}

} // namespace

// The members close in reverse order: a sound before the mixer, the mixer before the context.
struct Audio::Engine {
    ContextPtr context;
    MixerPtr mixer;
    std::array<SoundPtr, kSoundCount> sounds; // the loaded files, by SoundId. They never play
    std::array<SoundPtr, kMaxVoices> voices;  // a voice is null or a copy of a loaded sound
    bool ranLastTick = true;                  // so that a stop is logged once

    // False after the device stops, for example when it is unplugged. miniaudio starts it again in
    // some cases only (decision 329).
    bool isRunning() const {
        return ma_device_is_started(ma_engine_get_device(mixer.get())) == MA_TRUE;
    }

    // A voice that plays nothing, or null.
    SoundPtr *freeVoice() {
        for (SoundPtr &voice : voices) {
            if (!voice || ma_sound_at_end(voice.get()) == MA_TRUE) {
                return &voice;
            }
        }
        return nullptr;
    }

    // Returns false when no voice is free.
    bool play(const SoundCue &cue) {
        SoundPtr *voice = freeVoice();
        if (voice == nullptr) {
            return false;
        }
        voice->reset();

        ma_uint32 flags = MA_SOUND_FLAG_NO_PITCH;
        if (!cue.positional) {
            flags |= MA_SOUND_FLAG_NO_SPATIALIZATION;
        }
        const ma_sound *loaded = sounds[static_cast<std::size_t>(cue.sound)].get();
        auto copy = std::make_unique<ma_sound>();
        if (ma_sound_init_copy(mixer.get(), loaded, flags, nullptr, copy.get()) != MA_SUCCESS) {
            return false;
        }
        voice->reset(copy.release());
        if (cue.positional) {
            // The default attenuation is the inverse distance between these two limits.
            ma_sound_set_min_distance(voice->get(), kSoundMinDistance);
            ma_sound_set_max_distance(voice->get(), kSoundMaxDistance);
            ma_sound_set_position(voice->get(), cue.pos.x, cue.pos.y, cue.pos.z);
        }
        return ma_sound_start(voice->get()) == MA_SUCCESS;
    }
};

Audio::Audio() = default;
Audio::~Audio() = default;

AudioStart Audio::init(std::string_view assetDir, AudioDevice device) {
    if (device == AudioDevice::Fail) {
        return {.ok = true, .message = {}};
    }
    auto opened = std::make_unique<Engine>();
    opened->context = openContext(device);
    if (opened->context) {
        opened->mixer = openMixer(*opened->context);
    }
    if (!opened->mixer) {
        return {.ok = true, .message = {}};
    }
    for (const SoundRow &row : soundTable()) {
        const std::string path = std::string(assetDir) + "/" + std::string(row.file);
        SoundPtr sound = loadSound(*opened->mixer, path);
        if (!sound) {
            return {.ok = false, .message = "the sound does not load: " + path};
        }
        opened->sounds[static_cast<std::size_t>(row.id)] = std::move(sound);
    }
    engine = std::move(opened);
    setMasterVolume(volume);
    return {.ok = true, .message = {}};
}

bool Audio::deviceOpen() const { return engine != nullptr; }

void Audio::tick(std::span<const GameEvent> events, const WorldState &state, int viewSlot) {
    // A stopped device ends no voice, so new sounds would wait and then play all at once.
    if (!engine) {
        return;
    }
    const bool wasRunning = std::exchange(engine->ranLastTick, engine->isRunning());
    if (!engine->ranLastTick) {
        if (wasRunning) {
            logWarn("audio: the sound device stopped, sound is off");
        }
        return;
    }
    bool hitStarted = false;
    for (const GameEvent &event : events) {
        const std::optional<SoundCue> cue = soundCue(event, state, viewSlot);
        if (!cue || (cue->sound == SoundId::Hit && hitStarted)) {
            continue;
        }
        if (engine->play(*cue)) {
            ++startedCount;
            hitStarted = hitStarted || cue->sound == SoundId::Hit;
        }
    }
}

void Audio::setListener(glm::vec3 eye, glm::vec3 forward) {
    if (!engine) {
        return;
    }
    ma_engine_listener_set_position(engine->mixer.get(), 0, eye.x, eye.y, eye.z);
    ma_engine_listener_set_direction(engine->mixer.get(), 0, forward.x, forward.y, forward.z);
}

void Audio::setMasterVolume(int percent) {
    volume = std::clamp(percent, 0, kMaxMasterVolume);
    if (engine) {
        ma_engine_set_volume(engine->mixer.get(), masterGain(volume));
    }
}

int Audio::masterVolume() const { return volume; }

int64_t Audio::started() const { return startedCount; }

} // namespace p341
