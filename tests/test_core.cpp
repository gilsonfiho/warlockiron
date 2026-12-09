#include <doctest/doctest.h>

#include "core/Math.hpp"
#include "core/Random.hpp"

using namespace warlock;

TEST_CASE("Random é determinístico para o mesmo seed") {
    Random a(42), b(42);
    for (int i = 0; i < 100; ++i) CHECK(a.nextU32() == b.nextU32());
}

TEST_CASE("Random respeita os limites") {
    Random r(7);
    for (int i = 0; i < 1000; ++i) {
        const float f = r.range(2.0f, 5.0f);
        CHECK(f >= 2.0f);
        CHECK(f < 5.0f);
        const int n = r.rangeInt(-3, 3);
        CHECK(n >= -3);
        CHECK(n <= 3);
    }
}

TEST_CASE("Vec3 operações básicas") {
    const Vec3 a{1, 2, 3}, b{4, 6, 3};
    CHECK(distance(a, b) == doctest::Approx(5.0f));
    CHECK(length(normalize(Vec3{0, 0, 9})) == doctest::Approx(1.0f));
    CHECK(angleDelta(3.0f, -3.0f) == doctest::Approx(2.0f * kPi - 6.0f));
}
