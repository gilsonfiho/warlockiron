// [pilotar] Quem pilota a moto ou dirige um carro: parte da pose sentada da raça,
// encaixa a bacia no banco, inclina o tronco e leva mãos e pés ao guidão e às
// pedaleiras por cinemática inversa de dois ossos. Serve para qualquer raça com
// pernas e braços, sem clipe próprio por veículo.
#include "character/CharacterRenderer.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "character/PoseEditor.hpp"
#include "raymath.h"

namespace warlock::fe {
namespace {

constexpr float kBaciaSobreBanco = 0.06f;    // da superfície do banco ao osso da bacia, por m de altura
constexpr float kCabecaSobreBanco = 0.60f;  // do banco ao topo da cabeça sentado, por m de altura
constexpr float kTornozelo = 0.09f;          // m da pedaleira ao tornozelo (sola da bota)
constexpr float kPunhoAtras = 0.08f;         // m do punho até a manopla
constexpr float kPunhoAcima = 0.035f;
constexpr float kFolgaPatas = 0.12f;         // m das patas do robô ao asfalto
constexpr float kDobraDedo = 58.0f * DEG2RAD;
constexpr float kQuadrilAvancaMax = 0.30f;           // m: banco corre para a frente para braço curto
constexpr float kInclinaExtraMax = 36.0f * DEG2RAD;  // braço curto (anão): debruça mais até alcançar

// Ponto do veículo (z para a frente) girado pelo rumo.
Vector3 localToRider(Vector3 p, float yaw) {
    const float s = std::sin(yaw), c = std::cos(yaw);
    return Vector3{p.x * c + p.z * s, p.y, -p.x * s + p.z * c};
}

} // namespace

void CharacterRenderer::applyRider(const ModelAsset& a, const RiderPose& p) const {
    const LegRig& l = a.perna;
    const Model& m = a.model;
    if (!l.ok() || !l.esquerdaOk() || l.bacia < 0 || poseA_.size() < static_cast<size_t>(m.boneCount)) return;
    PoseEditor ed(m, poseA_);
    const Vector3 cima{0.0f, 1.0f, 0.0f};
    const Vector3 baixo{0.0f, -1.0f, 0.0f};
    const Vector3 frente = l.frente;
    const Vector3 eixoFrente = Vector3CrossProduct(cima, frente);  // gira "cima" para a frente

    ed.moveAll(Vector3Subtract(p.bacia, ed.pos(l.bacia)));

    // Tronco: um terço na bacia, o resto espalhado pela coluna.
    std::vector<int> coluna;
    for (int b = a.maos[0].clavicula >= 0 ? ed.parent(a.maos[0].clavicula) : l.tronco; b >= 0 && b != l.bacia; b = ed.parent(b)) {
        if (l.tronco >= 0 && !ed.under(b, l.tronco)) break;
        coluna.push_back(b);
    }
    auto inclinar = [&](float ang) {
        for (int b : coluna) ed.rotate(b, eixoFrente, ang / static_cast<float>(coluna.size()));
    };
    ed.rotate(l.bacia, eixoFrente, p.tronco / 3.0f);
    inclinar(p.tronco * 2.0f / 3.0f);

    // Punho um pouco atrás e acima da manopla, com os nós dos dedos sobre ela.
    Vector3 punho[2];
    float falta = 0.0f;
    float inclinado = p.tronco;
    auto medir = [&] {
        falta = 0.0f;
        for (int i = 0; i < 2; ++i) {
            punho[i] = Vector3Add(p.maos[i], Vector3Add(Vector3Scale(frente, -kPunhoAtras * p.metro), Vector3Scale(cima, p.carro ? 0.0f : kPunhoAcima * p.metro)));
            const HandRig& h = a.maos[i];
            if (h.mao < 0 || h.braco < 0) continue;
            const int ante = ed.parent(h.mao);
            const float braco = Vector3Distance(ed.pos(h.braco), ed.pos(ante)) + Vector3Distance(ed.pos(ante), ed.pos(h.mao));
            falta = std::max(falta, Vector3Distance(ed.pos(h.braco), punho[i]) - braco * 0.97f);
        }
    };
    medir();
    // Motorista: quem tem braço curto puxa o banco para a frente, sem debruçar.
    if (p.carro && falta > 0.0f) {
        ed.moveAll(Vector3Scale(frente, std::min(falta * 1.15f, kQuadrilAvancaMax * p.metro)));
        medir();
    }
    constexpr float kPasso = 3.0f * DEG2RAD;
    for (float extra = 0.0f; falta > 0.0f && extra < kInclinaExtraMax && !coluna.empty(); extra += kPasso) {
        inclinar(kPasso);
        inclinado += kPasso;
        medir();
    }
    ed.rotate(l.pescoco, eixoFrente, -inclinado * 0.8f);  // olha para a rua, não para o tanque

    for (int i = 0; i < 2; ++i) {
        const Vector3 fora = i == 0 ? l.lado : Vector3Negate(l.lado);
        // Perna: joelho para a frente e um pouco para fora, abraçando o tanque.
        const int coxa = i == 0 ? l.coxa : l.coxaE;
        const int canela = i == 0 ? l.canela : l.canelaE;
        const int pe = i == 0 ? l.pe : l.peE;
        const Vector3 tornozelo = Vector3Add(p.pes[i], Vector3Scale(cima, kTornozelo * p.metro));
        ed.reach(coxa, canela, pe, tornozelo,
                 Vector3Add(Vector3Add(frente, Vector3Scale(cima, p.carro ? 1.0f : 0.35f)),
                            Vector3Scale(fora, p.carro ? 0.1f : 0.22f)));
        // Sola apoiada: a ponta do pé para a frente, quase na horizontal.
        for (int b = 0; b < m.boneCount; ++b) {
            if (m.bones[b].parent != pe) continue;
            ed.align(pe, Vector3Subtract(ed.pos(b), ed.pos(pe)), Vector3Add(frente, Vector3Scale(baixo, 0.45f)));
            break;
        }
        // Braço: cotovelo para fora e para baixo.
        const HandRig& h = a.maos[i];
        if (h.mao < 0 || h.braco < 0) continue;
        const int ante = ed.parent(h.mao);
        if (ed.parent(ante) != h.braco) continue;
        ed.reach(h.braco, ante, h.mao, punho[i],
                 Vector3Add(Vector3Scale(fora, p.carro ? 0.45f : 1.0f), Vector3Scale(baixo, p.carro ? 1.0f : 0.75f)));
        if (!h.ok() || !ed.under(h.indicador, h.mao) || !ed.under(h.minimo, h.mao)) continue;
        // Mão. Moto: dedos para a frente por cima da manopla, palma para baixo.
        // Volante: mãos nas laterais do aro, polegar para cima e palma para dentro.
        const Vector3 dedos = Vector3Normalize(Vector3Add(frente, Vector3Scale(p.carro ? cima : baixo, 0.3f)));
        ed.align(h.mao, Vector3Subtract(ed.pos(h.medio), ed.pos(h.mao)), dedos);
        Vector3 nos = Vector3Subtract(ed.pos(h.indicador), ed.pos(h.minimo));
        nos = Vector3Subtract(nos, Vector3Scale(dedos, Vector3DotProduct(nos, dedos)));
        const Vector3 dentro = p.carro ? cima : Vector3Negate(fora);  // lado do polegar
        const float giro = std::atan2(Vector3DotProduct(Vector3CrossProduct(nos, dentro), dedos), Vector3DotProduct(nos, dentro));
        ed.rotate(h.mao, dedos, giro);
        // Dedos fechados em volta da manopla (o polegar fica como na pose de base).
        const Vector3 eixoDobra = Vector3CrossProduct(dedos, p.carro ? Vector3Negate(fora) : baixo);
        for (int b = 0; b < m.boneCount; ++b) {
            if (b == h.mao || !ed.under(b, h.mao)) continue;
            const std::string nome = m.bones[b].name;
            if (nome.rfind("thumb", 0) == 0) continue;
            ed.rotate(b, eixoDobra, kDobraDedo);
        }
    }
}

void CharacterRenderer::drawRider(const Entity& e, const RiderSeat& lugar, Vector3 pos, float tempo) const {
    const RaceVisualState* r = visualFor(e);
    if (!r) return;
    const float altura = r->def.corpo.altura;
    const ModelAsset* a = r->asset >= 0 ? &assets_[static_cast<size_t>(r->asset)] : nullptr;
    if (!a || !a->perna.ok() || !a->perna.esquerdaOk() || a->perna.bacia < 0 || r->clips[static_cast<int>(Clip::Parado)] < 0) {
        // Corpo sem pernas de gente (robô quadrúpede): fica de pé com as patas em
        // volta do veículo, um pouco acima do asfalto, e o casco sobre o banco.
        Entity em = e;
        const Vector3 p = localToRider(Vector3{lugar.assento.x, kFolgaPatas, lugar.assento.z * 0.5f}, e.yaw);
        em.pos = Vec3{pos.x + p.x, pos.y + p.y, pos.z + p.z};
        draw(em);
        return;
    }
    // Banco, guidão e pedais no espaço do modelo (a escala da raça não é igual nos três eixos).
    const Matrix inv = MatrixInvert(bodyTransform(*r, *a, Vector3{0, 0, 0}, 0.0f));
    auto local = [&](Vector3 v) { return Vector3Transform(v, inv); };
    RiderPose rp;
    // Carro fechado: cada raça senta na altura em que a cabeça cabe sob o teto e
    // aparece no vidro (o que desce além do banco fica escondido pela lataria).
    const float banco = lugar.teto > 0.0f ? lugar.teto - kCabecaSobreBanco * altura : lugar.assento.y;
    rp.bacia = local(Vector3{lugar.assento.x, banco + kBaciaSobreBanco * altura, lugar.assento.z});
    for (int i = 0; i < 2; ++i) {
        const float s = i == 0 ? -1.0f : 1.0f;  // x local cresce para a esquerda
        rp.maos[i] = local(Vector3{lugar.assento.x + s * lugar.mao.x, lugar.mao.y, lugar.mao.z});
        // No carro os pés acompanham o banco, que muda de altura conforme a raça.
        rp.pes[i] = local(Vector3{lugar.assento.x + s * lugar.pe.x, lugar.carro ? banco - lugar.pe.y : lugar.pe.y, lugar.pe.z});
    }
    rp.tronco = lugar.tronco;
    rp.carro = lugar.carro;
    rp.metro = Vector3Distance(local(Vector3{0, 1, 0}), local(Vector3{0, 0, 0}));
    PoseRequest p;
    p.animA = resolveClip(*r, Clip::Montado);
    p.timeA = tempo;
    p.piloto = &rp;
    drawModel(*r, p, pos, e.yaw, &e.vestes);
}

} // namespace warlock::fe
