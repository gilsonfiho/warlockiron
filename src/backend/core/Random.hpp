#pragma once

#include <cstdint>

namespace warlock {

// Gerador determinístico (xoshiro128**). Mesmo seed gera o mesmo mundo em
// qualquer plataforma, o que é essencial para cidade por seed e para o
// futuro servidor.
class Random {
public:
    explicit Random(uint64_t seed = 0x5EEDu);

    void reseed(uint64_t seed);
    uint32_t nextU32();
    // [0, 1)
    float nextFloat();
    // [lo, hi)
    float range(float lo, float hi);
    // [lo, hi] inclusivo
    int rangeInt(int lo, int hi);
    bool chance(float probability);

private:
    uint32_t s_[4]{};
};

} // namespace warlock
