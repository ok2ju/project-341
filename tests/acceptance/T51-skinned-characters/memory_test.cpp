#include "bodies.h"

#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <new>
#include <vector>

using namespace p341;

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

// Criterion R14 (ADR 10). No check runs between the two reads of the count, because a failed check
// allocates its message.
TEST_CASE("memory: tickBodies and playerBones and skinMatrices allocate nothing for ten players "
          "that change their state") {
    const long counted = allocationCount.load();
    ::operator delete(::operator new(16));
    REQUIRE(allocationCount.load() == counted + 1); // the counter works

    const Body &body = bodies::all().front();
    std::vector<WorldState> states;
    for (std::size_t tick = 0; tick < bodies::kStates.size(); ++tick) {
        WorldState state = bodies::tenPlayers();
        for (std::size_t slot = 0; slot < state.players.size(); ++slot) {
            bodies::setState(state.players[slot],
                             bodies::kStates[(tick + slot) % bodies::kStates.size()]);
        }
        states.push_back(state);
    }
    const auto motions = std::make_unique<BodyMotions>();

    const long before = allocationCount.load();
    float sum = 0.0f;
    for (const WorldState &state : states) {
        tickBodies(*motions, body, state);
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            const BoneMatrices bones = playerBones(body, *motions, state, slot, 0.5f);
            sum += skinMatrices(body.model, bones).bones[0][3][3];
        }
    }
    const long allocations = allocationCount.load() - before;

    CHECK(allocations == 0);
    CHECK(sum == static_cast<float>(states.size()) * static_cast<float>(kMaxPlayers));
}
