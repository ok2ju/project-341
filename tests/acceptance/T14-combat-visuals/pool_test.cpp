#include <doctest/doctest.h>

#include "visuals.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <new>
#include <span>
#include <string>
#include <vector>

using namespace p341;
using namespace shots;
using namespace weapons;
using namespace visuals;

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

namespace {

// Particle number `number` of the fill: no two have the same `pos.x`, and each lives one tick.
Particle numbered(int number) {
    const auto value = static_cast<float>(number);
    Particle particle;
    particle.pos = {value, 1.0f, 2.0f};
    particle.pos2 = {3.0f, value, 4.0f};
    particle.velocity = {5.0f, 6.0f, value};
    particle.color = {0.5f, 0.25f, 0.125f};
    particle.ticksLeft = 1;
    particle.kind = static_cast<ParticleKind>(number % 4);
    return particle;
}

// The particle that a full pool must refuse. No particle of the fill has its `pos.x`.
Particle refused() {
    Particle particle;
    particle.pos = {-1.0f, -1.0f, -1.0f};
    particle.pos2 = {-1.0f, -1.0f, -1.0f};
    particle.color = {1.0f, 0.0f, 0.0f};
    particle.ticksLeft = 7;
    particle.kind = ParticleKind::Spark;
    return particle;
}

} // namespace

// Criterion A1 (PLAN 10), and the worries "the pool passes 4096 or allocates", "a full pool
// corrupts a stored particle" and "a particle never leaves the pool". The pool lives on the heap:
// it is made before the count starts. No check runs between the two reads of the allocation count,
// because a failed check allocates its message.
TEST_CASE("pool: 4096 particles cause no allocation and the pool never passes its limit") {
    REQUIRE(kMaxParticles == 4096); // PLAN 10
    REQUIRE(kSparksPerImpact > 0);
    REQUIRE(kTracerTicks > 0);
    REQUIRE(kSparkTicks > 0);
    REQUIRE(kHitFlashTicks > 0);
    REQUIRE(kDeathBurstTicks > 0);
    const auto limit = static_cast<std::size_t>(kMaxParticles);

    PlayingWorld round;
    const WorldState state = round.world.state();

    // A full event list of shots that end on the map. Each shot has its own end point.
    std::vector<GameEvent> impacts;
    for (int i = 0; i < kMaxEvents; ++i) {
        GameEvent impact;
        impact.type = EventType::Impact;
        impact.player = static_cast<std::uint8_t>(kShooter);
        impact.other = kNone;
        impact.pos = {-512.0f, 0.0f, 50.0f};
        impact.pos2 = {-1024.0f, static_cast<float>(i), 50.0f};
        impacts.push_back(impact);
    }
    REQUIRE(impacts.size() == static_cast<std::size_t>(kMaxEvents));

    auto effects = std::make_unique<Effects>();
    ParticlePool &pool = effects->pool;
    REQUIRE(pool.particles().empty());
    std::vector<Particle> stored(limit);    // the full pool, copied without an allocation
    std::vector<int> timesStored(limit, 0); // per number of the fill
    const Particle extra = refused();

    const long allocationsBefore = allocationCount.load();

    // 1. Fill the pool, then offer 100 more particles.
    int accepted = 0;
    for (int i = 0; i < kMaxParticles; ++i) {
        accepted += pool.add(numbered(i)) ? 1 : 0;
    }
    const std::size_t sizeWhenFull = pool.particles().size();
    if (sizeWhenFull == limit) {
        std::copy(pool.particles().begin(), pool.particles().end(), stored.begin());
    }
    int acceptedWhenFull = 0;
    for (int i = 0; i < 100; ++i) {
        acceptedWhenFull += pool.add(extra) ? 1 : 0;
    }
    const std::size_t sizeAfterRefusals = pool.particles().size();
    int changedParticles = 0;
    if (sizeWhenFull == limit && sizeAfterRefusals == limit) {
        for (std::size_t i = 0; i < limit; ++i) {
            const Particle &particle = pool.particles()[i];
            changedParticles += sameParticle(particle, stored[i]) ? 0 : 1;
            const auto number = static_cast<int>(particle.pos.x);
            if (number >= 0 && number < kMaxParticles && sameParticle(particle, numbered(number))) {
                ++timesStored[static_cast<std::size_t>(number)];
            }
        }
    }

    // 2. A full event list on every tick. The first call removes the particles of the fill, which
    // live one tick.
    const int floodTicks = 2 * kSparkTicks;
    int ticksOverLimit = 0;
    std::size_t sizeAfterFlood = 0;
    for (int tick = 0; tick < floodTicks; ++tick) {
        tickEffects(*effects, impacts, state);
        sizeAfterFlood = pool.particles().size();
        ticksOverLimit += sizeAfterFlood > limit ? 1 : 0;
    }

    // 3. No events until the pool is empty.
    const int longestLife = std::max({kTracerTicks, kSparkTicks, kHitFlashTicks, kDeathBurstTicks});
    int drainCalls = 0;
    while (!pool.particles().empty() && drainCalls <= longestLife) {
        tickEffects(*effects, {}, state);
        ++drainCalls;
    }

    const long allocations = allocationCount.load() - allocationsBefore;

    CHECK(accepted == kMaxParticles);
    CHECK(sizeWhenFull == limit);
    CHECK(acceptedWhenFull == 0);
    CHECK(sizeAfterRefusals == limit);
    CHECK(changedParticles == 0);
    // Every particle of the fill is in the full pool once, with the values that it got.
    CHECK(std::count(timesStored.begin(), timesStored.end(), 1) == kMaxParticles);

    // Each call adds a tracer and the sparks of every event. A tracer lives `kTracerTicks` calls
    // and a spark `kSparkTicks`, so without a limit the pool would hold this many after the last
    // call. Once the pool is full it stays full: a call frees at most as many places as it fills.
    const long long withoutLimit =
        static_cast<long long>(kMaxEvents) *
        (std::min(floodTicks, kTracerTicks) +
         static_cast<long long>(kSparksPerImpact) * std::min(floodTicks, kSparkTicks));
    CAPTURE(withoutLimit);
    CHECK(ticksOverLimit == 0);
    CHECK(static_cast<long long>(sizeAfterFlood) ==
          std::min(withoutLimit, static_cast<long long>(kMaxParticles)));

    CAPTURE(longestLife);
    CHECK(drainCalls <= longestLife);
    CHECK(pool.particles().empty());

    CHECK(allocations == 0);
}

// The rule of `ParticlePool::advance` in plan.md, and the worry "a particle never leaves the
// pool": a particle added with `ticksLeft` n is in the pool after n - 1 calls and not after n. A
// tracer keeps its line. A particle is known here by its kind and its ticks.
TEST_CASE("pool: a particle leaves the pool after its ticks and the others keep their values "
          "(table: 6 particles)") {
    struct Row {
        ParticleKind kind;
        std::int32_t ticks;
    };
    const std::vector<Row> rows = {
        {ParticleKind::Tracer, 1},   {ParticleKind::Tracer, 2}, {ParticleKind::Spark, 3},
        {ParticleKind::HitFlash, 4}, {ParticleKind::Tracer, 5}, {ParticleKind::DeathBurst, 5},
    };
    // The line of the tracer that was added with `ticks`.
    const auto lineStart = [](std::int32_t ticks) {
        return glm::vec3(static_cast<float>(ticks), 20.0f, 30.0f);
    };
    const auto lineEnd = [](std::int32_t ticks) {
        return glm::vec3(100.0f, static_cast<float>(ticks) * 7.0f, 40.0f);
    };
    const auto listed = [](std::vector<std::string> entries) {
        std::sort(entries.begin(), entries.end());
        std::string list;
        for (const std::string &entry : entries) {
            list += list.empty() ? entry : ", " + entry;
        }
        return list;
    };

    auto pool = std::make_unique<ParticlePool>();
    std::int32_t longest = 0;
    for (const Row &row : rows) {
        Particle particle;
        particle.kind = row.kind;
        particle.ticksLeft = row.ticks;
        if (row.kind == ParticleKind::Tracer) {
            particle.pos = lineStart(row.ticks);
            particle.pos2 = lineEnd(row.ticks);
        } else {
            particle.pos = {1.0f, 2.0f, 3.0f};
            particle.velocity = {50.0f, 0.0f, 25.0f};
        }
        REQUIRE(pool->add(particle));
        longest = std::max(longest, row.ticks);
    }

    for (std::int32_t calls = 0; calls <= longest; ++calls) {
        CAPTURE(calls);
        if (calls > 0) {
            pool->advance();
        }
        std::vector<std::string> expected;
        for (const Row &row : rows) {
            if (row.ticks > calls) {
                expected.push_back(std::string(kindName(row.kind)) + " with " +
                                   std::to_string(row.ticks - calls) + " left");
            }
        }
        std::vector<std::string> actual;
        int movedTracers = 0;
        for (const Particle &particle : pool->particles()) {
            actual.push_back(std::string(kindName(particle.kind)) + " with " +
                             std::to_string(particle.ticksLeft) + " left");
            if (particle.kind == ParticleKind::Tracer) {
                const std::int32_t ticks = particle.ticksLeft + calls;
                const bool keepsLine =
                    particle.pos == lineStart(ticks) && particle.pos2 == lineEnd(ticks);
                movedTracers += keepsLine ? 0 : 1;
            }
        }
        CHECK(listed(actual) == listed(expected));
        CHECK(movedTracers == 0);
    }
    CHECK(pool->particles().empty());
}
