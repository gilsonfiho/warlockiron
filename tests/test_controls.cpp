#include <doctest/doctest.h>

#include "core/Controls.hpp"
#include "race/Race.hpp"

using namespace warlock;

TEST_CASE("Direção relativa à câmera") {
    // Câmera olhando para +Z: W anda para +Z, D anda para -X (direita da tela).
    Vec3 w = cameraRelativeMove(0.0f, 1.0f, 0.0f);
    CHECK(w.z == doctest::Approx(1.0f));
    CHECK(w.x == doctest::Approx(0.0f));
    Vec3 d = cameraRelativeMove(0.0f, 0.0f, 1.0f);
    CHECK(d.x == doctest::Approx(-1.0f));
    CHECK(d.z == doctest::Approx(0.0f));

    // Câmera virada 90 graus (olhando para +X): W anda para +X.
    Vec3 w90 = cameraRelativeMove(kPi * 0.5f, 1.0f, 0.0f);
    CHECK(w90.x == doctest::Approx(1.0f));
    CHECK(w90.z == doctest::Approx(0.0f).epsilon(1e-5));
    // ...e D anda para +Z (direita de quem olha para +X).
    Vec3 d90 = cameraRelativeMove(kPi * 0.5f, 0.0f, 1.0f);
    CHECK(d90.z == doctest::Approx(1.0f));

    // Diagonal não passa de módulo 1; sem input, vetor nulo.
    CHECK(lengthXZ(cameraRelativeMove(1.3f, 1.0f, 1.0f)) == doctest::Approx(1.0f));
    CHECK(lengthXZ(cameraRelativeMove(1.3f, 0.0f, 0.0f)) == doctest::Approx(0.0f));
    // Analógico parcial mantém o módulo.
    CHECK(lengthXZ(cameraRelativeMove(0.7f, 0.5f, 0.0f)) == doctest::Approx(0.5f));
}

TEST_CASE("Suavização exponencial e ângulos") {
    CHECK(smoothFactor(10.0f, 0.0f) == doctest::Approx(0.0f));
    CHECK(smoothFactor(10.0f, 1.0f) > 0.99f);
    // Dois passos de dt/2 equivalem a um passo de dt.
    const float a = smoothFactor(8.0f, 0.1f);
    const float h = smoothFactor(8.0f, 0.05f);
    CHECK(1.0f - a == doctest::Approx((1.0f - h) * (1.0f - h)));
    // lerpAngle cruza o -pi/pi pelo caminho curto.
    const float m = lerpAngle(kPi - 0.1f, -kPi + 0.1f, 0.5f);
    CHECK(std::fabs(angleDelta(m, kPi)) < 1e-4f);
}

TEST_CASE("Dados visuais das raças vêm do JSON") {
    RaceRegistry reg;
    std::string err;
    REQUIRE_MESSAGE(reg.loadFromFile(std::string(WARLOCK_TEST_ASSETS) + "/data/racas.json", &err), err);
    for (const RaceDef& r : reg.all()) {
        CHECK_MESSAGE(!r.modelo.empty(), r.id);
        CHECK_MESSAGE(!r.visual.anim.parado.empty(), r.id);
        CHECK_MESSAGE(!r.visual.anim.andar.empty(), r.id);
    }
    CHECK_FALSE(reg.find("orc")->visual.temTinta);
    CHECK_FALSE(reg.find("humano")->visual.temTinta);
    CHECK(reg.find("ia_holografica")->visual.holografico);
    CHECK(reg.find("humano")->visual.anim.correr == "Sprint_Loop");

    RaceRegistry semVisual;
    REQUIRE(semVisual.loadFromJson(Json::parse(R"({"racas":[{"id":"x"}]})")));
    CHECK(semVisual.find("x")->visual.escala == doctest::Approx(1.0f));
    CHECK(semVisual.find("x")->visual.anim.parado.empty());
}
