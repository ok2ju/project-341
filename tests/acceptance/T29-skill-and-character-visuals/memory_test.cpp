#include "looks.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <new>
#include <vector>

using namespace p341;
using namespace looks;

// PLAN 11: this program replaces global `operator new` with a counting version. Every form that
// can reach `operator delete` below is replaced, so AddressSanitizer sees matching pairs.
namespace {

std::atomic<long> allocationCount{0};

void *countedAlloc(std::size_t size) noexcept {
    ++allocationCount;
    return std::malloc(size == 0 ? 1 : size);
}

void *countedAllocOrThrow(std::size_t size) {
    void *memory = countedAlloc(size);
    if (memory == nullptr) {
        throw std::bad_alloc();
    }
    return memory;
}

} // namespace

void *operator new(std::size_t size) { return countedAllocOrThrow(size); }
void *operator new[](std::size_t size) { return countedAllocOrThrow(size); }
void *operator new(std::size_t size, const std::nothrow_t & /*tag*/) noexcept {
    return countedAlloc(size);
}
void *operator new[](std::size_t size, const std::nothrow_t & /*tag*/) noexcept {
    return countedAlloc(size);
}
void operator delete(void *memory) noexcept { std::free(memory); }
void operator delete[](void *memory) noexcept { std::free(memory); }
void operator delete(void *memory, std::size_t /*size*/) noexcept { std::free(memory); }
void operator delete[](void *memory, std::size_t /*size*/) noexcept { std::free(memory); }
void operator delete(void *memory, const std::nothrow_t & /*tag*/) noexcept { std::free(memory); }
void operator delete[](void *memory, const std::nothrow_t & /*tag*/) noexcept { std::free(memory); }

// Criterion R13 (ADR 10). No check runs between the two reads of the count, because a failed
// check allocates its message.
TEST_CASE("memory: tickEffects and areaVolumes and playerModels allocate nothing with skill "
          "events") {
    const long counted = allocationCount.load();
    ::operator delete(::operator new(16));
    REQUIRE(allocationCount.load() == counted + 1); // the counter works

    WorldState state = tenPlayers();
    for (PlayerState &player : state.players) {
        player.character = skills::mast();
        player.shieldEffect = effectOf(skills::guard().id(), 9);
    }
    for (Area &area : state.areas) {
        area = skills::areaOf(kFrom, kViewer, 9);
    }
    const std::vector<std::uint8_t> ids = skillIds();
    std::vector<GameEvent> events;
    for (int i = 0; i < kMaxEvents; ++i) {
        events.push_back(skillUse(ids[static_cast<std::size_t>(i) % ids.size()], kFrom, kTo));
    }
    const auto effects = std::make_unique<Effects>();

    const long before = allocationCount.load();
    int volumes = 0;
    int models = 0;
    for (int tick = 0; tick < 3; ++tick) {
        tickEffects(*effects, events, state);
        volumes += areaVolumes(state).count;
        models += playerModels(state, state, 1.0f, kViewer).count;
    }
    const long allocations = allocationCount.load() - before;

    CHECK(allocations == 0);
    CHECK(volumes == 3 * kMaxAreas);
    CHECK(models == 3 * (kMaxPlayers - 1));
    CHECK_FALSE(effects->pool.particles().empty());
    CHECK(effects->pool.particles().size() <= static_cast<std::size_t>(kMaxParticles));
}
