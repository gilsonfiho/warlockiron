#include "core/Random.hpp"

namespace warlock {
namespace {

uint64_t splitmix64(uint64_t& state) {
    uint64_t z = (state += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

uint32_t rotl(uint32_t x, int k) { return (x << k) | (x >> (32 - k)); }

} // namespace

Random::Random(uint64_t seed) { reseed(seed); }

void Random::reseed(uint64_t seed) {
    uint64_t st = seed;
    const uint64_t a = splitmix64(st);
    const uint64_t b = splitmix64(st);
    s_[0] = static_cast<uint32_t>(a);
    s_[1] = static_cast<uint32_t>(a >> 32);
    s_[2] = static_cast<uint32_t>(b);
    s_[3] = static_cast<uint32_t>(b >> 32);
    if ((s_[0] | s_[1] | s_[2] | s_[3]) == 0) s_[0] = 1;
}

uint32_t Random::nextU32() {
    const uint32_t result = rotl(s_[1] * 5u, 7) * 9u;
    const uint32_t t = s_[1] << 9;
    s_[2] ^= s_[0];
    s_[3] ^= s_[1];
    s_[1] ^= s_[2];
    s_[0] ^= s_[3];
    s_[2] ^= t;
    s_[3] = rotl(s_[3], 11);
    return result;
}

float Random::nextFloat() {
    return static_cast<float>(nextU32() >> 8) * (1.0f / 16777216.0f);
}

float Random::range(float lo, float hi) { return lo + (hi - lo) * nextFloat(); }

int Random::rangeInt(int lo, int hi) {
    if (hi <= lo) return lo;
    const uint32_t span = static_cast<uint32_t>(hi - lo) + 1u;
    return lo + static_cast<int>(nextU32() % span);
}

bool Random::chance(float probability) { return nextFloat() < probability; }

} // namespace warlock
