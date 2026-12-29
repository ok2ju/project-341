#pragma once

#include "audio/sounds.h"
#include "sim/game_event.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace p341 {

// Plays the sounds of the events (ADR 10). miniaudio mixes them on its own thread, and every call
// here comes from the main thread.

enum class AudioDevice : uint8_t {
    Default, // the sound device of the system
    Null,    // the null backend of miniaudio: the sound goes nowhere and needs no hardware
    Fail,    // acts as a device that does not open
};

struct AudioStart {
    bool ok = false;
    std::string message; // empty when ok
};

inline constexpr int kMaxVoices = 32;               // [tune], sounds at the same time
inline constexpr float kSoundMinDistance = 128.0f;  // [tune], full volume up to here
inline constexpr float kSoundMaxDistance = 2048.0f; // [tune], no quieter from here on

class Audio {
  public:
    Audio();
    ~Audio();
    Audio(const Audio &) = delete;
    Audio &operator=(const Audio &) = delete;

    // Opens the device and loads every file of `soundTable`. Call it once. `assetDir` is a UTF-8
    // path with no separator at its end. A device that does not open is no failure: the game then
    // runs with no sound, and no file is read. A file that does not load is one.
    AudioStart init(std::string_view assetDir, AudioDevice device);

    bool deviceOpen() const;

    // Starts the sounds of the events of one tick, but at most one `SoundId::Hit`: the pellets of a
    // shot would add up to one loud sound. A sound is dropped when no voice is free or while the
    // device is stopped.
    void tick(std::span<const GameEvent> events, const WorldState &state, int viewSlot);

    // The ears of the player, once per frame. `forward` has the length 1.
    void setListener(glm::vec3 eye, glm::vec3 forward);

    // `percent` is limited to 0 to 100.
    void setMasterVolume(int percent);
    int masterVolume() const;

    // The number of sounds that started since `init`.
    int64_t started() const;

  private:
    struct Engine; // hides miniaudio

    std::unique_ptr<Engine> engine; // null while no device is open
    int volume = kDefaultMasterVolume;
    int64_t startedCount = 0;
};

} // namespace p341
