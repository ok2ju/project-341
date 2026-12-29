#include <doctest/doctest.h>

#include "app/headless.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace p341;

// Criterion A2. Each row compares the whole text, so a missing key, an extra line and a wrong order
// fail. The first row is the example of PLAN 11.
TEST_CASE("report: the text has every key of PLAN 11 in order") {
    struct Row {
        std::string name;
        HeadlessReport report;
        std::string text;
    };
    const std::vector<Row> rows = {
        {"the example of PLAN 11",
         {.ticks = 75000,
          .hash = 0x0123456789abcdefU,
          .winners = "a",
          .rounds = {7, 5},
          .draws = 0,
          .kills = {41, 38},
          .stuck = 0,
          .invalid = 0,
          .tickMsP50 = 0.21,
          .tickMsP99 = 0.48,
          .tickMsMax = 0.90},
         "ticks=75000\nhash=0123456789abcdef\nmatches=1\nwinners=a\nrounds_a=7\nrounds_b=5\n"
         "draws=0\nkills_a=41\nkills_b=38\nstuck=0\ninvalid=0\ntick_ms_p50=0.21\n"
         "tick_ms_p99=0.48\ntick_ms_max=0.90\n"},
        {"three matches, another value in each field, times that need rounding",
         {.ticks = 123456,
          .hash = 0xfedcba9876543210U,
          .winners = "abb",
          .rounds = {15, 16},
          .draws = 4,
          .kills = {105, 97},
          .stuck = 6,
          .invalid = 1,
          .tickMsP50 = 0.014,
          .tickMsP99 = 0.376,
          .tickMsMax = 11.998},
         "ticks=123456\nhash=fedcba9876543210\nmatches=3\nwinners=abb\nrounds_a=15\nrounds_b=16\n"
         "draws=4\nkills_a=105\nkills_b=97\nstuck=6\ninvalid=1\ntick_ms_p50=0.01\n"
         "tick_ms_p99=0.38\ntick_ms_max=12.00\n"},
        {"no finished match, a hash with leading zeros",
         {.ticks = 1,
          .hash = 0xabcU,
          .winners = "",
          .rounds = {2, 3},
          .draws = 5,
          .kills = {7, 8},
          .stuck = 9,
          .invalid = 0,
          .tickMsP50 = 1.0,
          .tickMsP99 = 2.5,
          .tickMsMax = 100.0},
         "ticks=1\nhash=0000000000000abc\nmatches=0\nwinners=\nrounds_a=2\nrounds_b=3\ndraws=5\n"
         "kills_a=7\nkills_b=8\nstuck=9\ninvalid=0\ntick_ms_p50=1.00\ntick_ms_p99=2.50\n"
         "tick_ms_max=100.00\n"},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        CHECK(formatReport(row.report) == row.text);
    }
}

// Criterion R5: the value at place ceil(percent * n / 100), counted from 1. The value at place p of
// the list is 10 * p.
TEST_CASE("report: percentile is the value at the nearest rank") {
    struct Row {
        int size;
        int percent;
        std::int64_t place; // 0: the list is empty, and the value is 0
    };
    const std::vector<Row> rows = {
        {0, 50, 0},      {0, 99, 0},    {0, 100, 0},    {1, 1, 1},       {1, 50, 1},
        {1, 99, 1},      {1, 100, 1},   {2, 50, 1},     {2, 51, 2},      {2, 99, 2},
        {2, 100, 2},     {100, 1, 1},   {100, 7, 7},    {100, 50, 50},   {100, 99, 99},
        {100, 100, 100}, {101, 50, 51}, {101, 99, 100}, {101, 100, 101},
    };
    for (const Row &row : rows) {
        CAPTURE(row.size);
        CAPTURE(row.percent);
        std::vector<std::int64_t> values;
        for (int place = 1; place <= row.size; ++place) {
            values.push_back(10 * static_cast<std::int64_t>(place));
        }
        CHECK(percentile(values, row.percent) == 10 * row.place);
    }
}
