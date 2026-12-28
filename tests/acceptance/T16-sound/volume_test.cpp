#include <doctest/doctest.h>

#include "cues.h"

#include <string>
#include <vector>

using namespace p341;

// Criterion R4 (PLAN 10 "Settings": master volume 0 to 100, default 80; choice 9 of plan.md), and
// the worry "the gain of 80 is not 0.8 or a value outside 0 to 100 is not limited". The numbers
// are the requirement. A gain is `percent / 100` as a float, so the comparison is exact.
TEST_CASE("volume: the gain is the percent over 100 limited to 0 to 100 (table: 7 values)") {
    CHECK(kDefaultMasterVolume == 80);

    struct Row {
        int percent;
        float gain;
    };
    const std::vector<Row> rows = {
        {0, 0.0f}, {1, 0.01f}, {50, 0.5f}, {80, 0.8f}, {100, 1.0f}, {-5, 0.0f}, {250, 1.0f},
    };
    for (const Row &row : rows) {
        CAPTURE(row.percent);
        CHECK(masterGain(row.percent) == row.gain);
    }
}

// Criterion R4: the control of `Audio`, with the null device and with the device that does not
// open. Each step differs from the value before it, so a `setMasterVolume` that does nothing shows.
TEST_CASE("volume: the master volume of the audio keeps a value from 0 to 100 with and "
          "without a device (table: 2 devices and 5 steps)") {
    struct Device {
        std::string name;
        AudioDevice device;
        bool isOpen;
    };
    const std::vector<Device> devices = {
        {"Null", AudioDevice::Null, true},
        {"Fail", AudioDevice::Fail, false},
    };
    struct Step {
        int set;
        int expected;
    };
    const std::vector<Step> steps = {{0, 0}, {55, 55}, {100, 100}, {-1, 0}, {101, 100}};

    for (const Device &device : devices) {
        CAPTURE(device.name);
        Audio audio;
        CHECK(audio.masterVolume() == kDefaultMasterVolume); // before `init`
        const AudioStart start = audio.init(P341_ASSET_DIR, device.device);
        CAPTURE(start.message);
        REQUIRE(start.ok);
        REQUIRE(audio.deviceOpen() == device.isOpen);

        for (const Step &step : steps) {
            CAPTURE(step.set);
            audio.setMasterVolume(step.set);
            CHECK(audio.masterVolume() == step.expected);
        }
    }
}
