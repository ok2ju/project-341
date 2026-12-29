#include <doctest/doctest.h>

#include "app/headless.h"
#include "app/options.h"

#include <ostream>
#include <sstream>
#include <streambuf>

using namespace p341;

namespace {

// Takes every character and fails when it has to pass them on, as stdout does on a full disk.
class FullDisk : public std::streambuf {
  protected:
    int_type overflow(int_type character) override { return traits_type::not_eof(character); }
    int sync() override { return -1; }
};

} // namespace

// Decision 441.
TEST_CASE("headless: a report that the stream does not take gives exit code 1") {
    Options options;
    options.map = "arena01";
    options.teamSize = 1;
    options.ticks = 0;
    std::ostringstream text;
    REQUIRE(headlessMain(options, P341_ASSET_DIR, 1, text) == 0); // the run itself is valid
    FullDisk disk;
    std::ostream out(&disk);
    CHECK(headlessMain(options, P341_ASSET_DIR, 1, out) == 1);
}
