#include "ui/CharacterCreation.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <limits>

#include "item/Inventory.hpp"
#include "player/PlayerName.hpp"
#include "race/Race.hpp"
#include "raymath.h"
#include "rlgl.h"

namespace warlock::fe::ui {
namespace {

// Fora da faixa dos ids do mundo: o estado de animação da prévia não colide com o jogo.
constexpr EntityId kIdPrevia = std::numeric_limits<EntityId>::max();
// A câmera enquadra sempre o mais alto (orc e robô): a diferença de altura entre as raças aparece.
constexpr float kAlturaQuadro = 2.1f;

// Iluminação de estúdio: luz principal quente, preenchimento frio e duas
// luzes de recorte (ciano e magenta) que desenham a silhueta.
const char* kPreviewVs = R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform mat4 matView;
out vec3 fragPos;
out vec2 fragTexCoord;
out vec3 fragNormal;
out vec3 camPos;
void main() {
    fragPos = vec3(matModel * vec4(vertexPosition, 1.0));
    fragTexCoord = vertexTexCoord;
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    camPos = -(transpose(mat3(matView)) * matView[3].xyz);
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

const char* kPreviewFs = R"(#version 330
in vec3 fragPos;
in vec2 fragTexCoord;
in vec3 fragNormal;
in vec3 camPos;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
out vec4 finalColor;
void main() {
    vec4 tex = texture(texture0, fragTexCoord) * colDiffuse;
    if (tex.a < 0.1) discard;
    vec3 n = normalize(fragNormal);
    if (!gl_FrontFacing) n = -n;
    vec3 v = normalize(camPos - fragPos);
    vec3 key = normalize(vec3(0.55, 0.75, 0.65));
    vec3 fill = normalize(vec3(-0.7, 0.2, 0.5));
    float dk = max(dot(n, key), 0.0);
    float df = max(dot(n, fill), 0.0);
    vec3 luz = vec3(0.16, 0.15, 0.26) + vec3(1.0, 0.92, 0.84) * dk * 0.95 + vec3(0.35, 0.45, 0.9) * df * 0.35;
    float rim = pow(1.0 - max(dot(n, v), 0.0), 2.6);
    float lado = n.x;
    vec3 rimCor = mix(vec3(1.0, 0.18, 0.78), vec3(0.0, 0.92, 1.0), smoothstep(-0.4, 0.4, lado));
    vec3 col = tex.rgb * luz + rimCor * rim * 0.75;
    // Reflexo do pedestal neon de baixo.
    col += vec3(0.0, 0.6, 0.8) * max(-n.y, 0.0) * 0.25 * (1.0 - clamp(fragPos.y, 0.0, 1.0));
    finalColor = vec4(col, 1.0);
}
)";

const char* kAtributos[6] = {"Força", "Agilidade", "Intelecto", "Vigor", "Tecnologia", "Magia"};

int attr(const Attributes& a, int i) {
    const int v[6] = {a.forca, a.agilidade, a.intelecto, a.vigor, a.tecnologia, a.magia};
    return v[i];
}

Color raceColor(const RaceDef& r) { return Color{r.cor[0], r.cor[1], r.cor[2], 255}; }

// Ajustes da classe que não aparecem nas barras nem nos blocos (vazio se não houver).
std::string ajustes(const ClassDef& c) {
    std::string out;
    char buf[64];
    const auto add = [&](const char* nome, float fracao) {
        if (std::fabs(fracao) < 0.005f) return;
        std::snprintf(buf, sizeof(buf), "%s %+.0f%%", nome, static_cast<double>(fracao * 100.0f));
        if (!out.empty()) out += "  ·  ";
        out += buf;
    };
    add("Dano", c.dano - 1.0f);
    add("Resist. física", c.resistencia("fisico"));
    add("Resist. energia", c.resistencia("energia"));
    add("Resist. arcana", c.resistencia("arcano"));
    return out;
}

} // namespace

CharacterCreation::~CharacterCreation() { unload(); }

void CharacterCreation::load() {
    if (loaded_) return;
    shader_ = LoadShaderFromMemory(kPreviewVs, kPreviewFs);
    loaded_ = true;
}

void CharacterCreation::unload() {
    if (!loaded_) return;
    UnloadShader(shader_);
    loaded_ = false;
}

void CharacterCreation::enter(const GameData& data, CharacterRenderer& personagens, const std::string& nomeInicial,
                              const std::string& racaInicial, const std::string& classeInicial, Modo modo,
                              const Progress& progresso) {
    load();
    personagens.setShader(shader_);
    nome_.reset(nomeInicial.empty() ? std::string(kNomePadrao) : nomeInicial);
    tempo_ = 0.0f;
    yaw_ = 0.4f;
    giroManual_ = 0.0f;
    arrastando_ = false;
    hoverVoltar_ = hoverComecar_ = erroPulso_ = 0.0f;
    const auto& racas = data.racas.all();
    hoverRaca_.assign(racas.size(), 0.0f);
    raca_ = 0;
    for (size_t i = 0; i < racas.size(); ++i) {
        if (racas[i].id == racaInicial) raca_ = static_cast<int>(i);
    }
    racaId_ = racas.empty() ? std::string() : racas[static_cast<size_t>(raca_)].id;
    trocaRaca_ = 0.0f;
    modo_ = modo;
    passo_ = 1;
    progresso_ = progresso;
    classeId_ = classeInicial;
    hoverClasse_.clear();
    if (modo_ == Modo::SoClasse) abrirClasses(data);
    for (float& b : barras_) b = 0.0f;
    for (float& f : ficha_) f = 0.0f;
    personagens_ = &personagens;
    previaChave_.clear();
    atualizarPrevia(data);
    while (GetCharPressed() > 0) {
    }  // descarta teclas digitadas antes de abrir a tela
}

void CharacterCreation::atualizarPrevia(const GameData& data) {
    // Passo 1 mostra a classe padrão da raça; passo 2, a escolhida. Quem só escolhe a classe de um
    // personagem antigo não recebe kit, então a prévia dele segue sem roupa nem arma.
    const ClassDef* c = nullptr;
    if (modo_ == Modo::Novo) {
        c = passo_ == 2 ? data.classes.findFor(racaId_, classeId_) : data.classes.defaultFor(racaId_);
    }
    const std::string chave = racaId_ + "|" + (c ? c->id : std::string());
    if (chave == previaChave_) return;
    previaChave_ = chave;
    previa_ = Entity{};
    previa_.id = kIdPrevia;
    previa_.racaId = racaId_;
    if (personagens_) personagens_->forget(kIdPrevia);
    const RaceDef* r = data.racas.find(racaId_);
    if (!r || !c) return;
    // O mesmo kit e a mesma regra de equipar do jogo novo (Game::newInventory).
    Inventory inv(&data.itens);
    inv.giveStarterKit(racaId_, c);
    Progress novo;
    inv.equiparVazios(EquipContext{racaId_, effectiveAttributes(*r, classTraits(data.classes, racaId_, c->id, 1), novo), 1});
    previa_.vestes = inv.outfit();
    const ItemStack& arma = inv.equipped(EquipSlot::Arma);
    if (const ItemDef* d = arma.empty() ? nullptr : data.itens.find(arma.id)) previa_.empunhada = d->visual;
}

std::string CharacterCreation::nome() const { return normalizeName(nome_.value()); }

bool CharacterCreation::voltarPasso() {
    if (passo_ != 2 || modo_ != Modo::Novo) return false;
    passo_ = 1;
    trocaRaca_ = 0.0f;
    return true;
}

void CharacterCreation::abrirClasses(const GameData& data) {
    const auto classes = data.classes.forRace(racaId_);
    if (classes.empty()) return;
    if (!data.classes.findFor(racaId_, classeId_)) {
        const ClassDef* padrao = data.classes.defaultFor(racaId_);
        classeId_ = padrao ? padrao->id : classes.front()->id;
    }
    hoverClasse_.assign(classes.size(), 0.0f);
    passo_ = 2;
    trocaRaca_ = 0.0f;
}

void CharacterCreation::selectClass(const GameData& data, int i, const UiSounds* sons) {
    const auto classes = data.classes.forRace(racaId_);
    if (classes.empty()) return;
    const int n = static_cast<int>(classes.size());
    const std::string& id = classes[static_cast<size_t>((i % n + n) % n)]->id;
    if (id == classeId_) return;
    classeId_ = id;
    trocaRaca_ = 0.0f;
    if (sons) sons->hover();
}

Attributes CharacterCreation::atributos(const GameData& data, const RaceDef& r) const {
    if (passo_ != 2) return r.atributos;
    return effectiveAttributes(r, classTraits(data.classes, r.id, classeId_, progresso_.nivel), progresso_);
}

DerivedStats CharacterCreation::ficha(const GameData& data, const RaceDef& r) const {
    if (passo_ != 2) return computeStats(r);
    return computeStats(r, classTraits(data.classes, r.id, classeId_, progresso_.nivel), progresso_, data.progressao);
}

CharacterCreation::Layout CharacterCreation::layout(size_t nRacas, size_t nClasses) const {
    const float s = uiScale();
    const float W = screenW();
    const float H = screenH();
    Layout l;
    const float topo = 132.0f * s;
    const float base = H - 120.0f * s;
    l.esquerda = Rectangle{56 * s, topo, 420 * s, base - topo};
    l.direita = Rectangle{W - 56 * s - 470 * s, topo, 470 * s, base - topo};
    l.campoNome = Rectangle{l.esquerda.x + 28 * s, l.esquerda.y + 64 * s, l.esquerda.width - 56 * s, 58 * s};
    const float y0 = l.campoNome.y + l.campoNome.height + 96 * s;
    const float disponivel = l.esquerda.y + l.esquerda.height - 24 * s - y0;
    const float passo = std::min(62.0f * s, disponivel / static_cast<float>(std::max<size_t>(nRacas, 1)));
    for (size_t i = 0; i < nRacas; ++i) {
        l.racas.push_back(Rectangle{l.esquerda.x + 28 * s, y0 + passo * static_cast<float>(i),
                                    l.esquerda.width - 56 * s, passo - 8 * s});
    }
    // Passo 2: nome e raça viram um resumo e as classes ocupam o resto.
    const float passoClasse = std::min(78.0f * s, (disponivel + 40.0f * s) / static_cast<float>(std::max<size_t>(nClasses, 1)));
    for (size_t i = 0; i < nClasses; ++i) {
        l.classes.push_back(Rectangle{l.esquerda.x + 28 * s, y0 - 40 * s + passoClasse * static_cast<float>(i),
                                      l.esquerda.width - 56 * s, passoClasse - 10 * s});
    }
    l.voltar = Rectangle{56 * s, H - 92 * s, 220 * s, 58 * s};
    l.comecar = Rectangle{W - 56 * s - 300 * s, H - 92 * s, 300 * s, 58 * s};
    l.palco = Rectangle{l.esquerda.x + l.esquerda.width, topo, l.direita.x - (l.esquerda.x + l.esquerda.width), base - topo};
    return l;
}

void CharacterCreation::selectRace(const GameData& data, int i, const UiSounds* sons) {
    const auto& racas = data.racas.all();
    if (racas.empty()) return;
    const int n = static_cast<int>(racas.size());
    i = (i % n + n) % n;
    if (i == raca_) return;
    raca_ = i;
    racaId_ = racas[static_cast<size_t>(i)].id;
    trocaRaca_ = 0.0f;
    if (sons) sons->hover();
}

CharacterCreation::Action CharacterCreation::update(float dt, const GameData& data, const UiSounds* sons) {
    tempo_ += dt;
    trocaRaca_ = std::min(1.0f, trocaRaca_ + dt / 0.55f);
    erroPulso_ = approach(erroPulso_, 0.0f, 6.0f, dt);
    const auto& racas = data.racas.all();
    const auto classes = data.classes.forRace(racaId_);
    const Layout l = layout(racas.size(), classes.size());

    if (passo_ == 1) nome_.update(dt, sons);
    const bool nomeOk = passo_ == 2 || validateName(nome()).ok;

    int passoSelecao = 0;
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN) || IsKeyPressed(KEY_RIGHT) || IsKeyPressedRepeat(KEY_RIGHT)) {
        passoSelecao = 1;
    }
    if (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP) || IsKeyPressed(KEY_LEFT) || IsKeyPressedRepeat(KEY_LEFT)) {
        passoSelecao = -1;
    }
    int classeAtual = 0;
    for (size_t i = 0; i < classes.size(); ++i) {
        if (classes[i]->id == classeId_) classeAtual = static_cast<int>(i);
    }
    if (passoSelecao != 0) {
        if (passo_ == 1) selectRace(data, raca_ + passoSelecao, sons);
        else selectClass(data, classeAtual + passoSelecao, sons);
    }

    const Vector2 m = GetMousePosition();
    const bool clique = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    if (passo_ == 1) {
        for (size_t i = 0; i < l.racas.size(); ++i) {
            const bool sobre = CheckCollisionPointRec(m, l.racas[i]);
            if (sobre && clique) selectRace(data, static_cast<int>(i), sons);
            const float alvo = static_cast<int>(i) == raca_ ? 1.0f : (sobre ? 0.45f : 0.0f);
            hoverRaca_[i] = approach(hoverRaca_[i], alvo, 14.0f, dt);
        }
    } else {
        for (size_t i = 0; i < l.classes.size() && i < hoverClasse_.size(); ++i) {
            const bool sobre = CheckCollisionPointRec(m, l.classes[i]);
            if (sobre && clique) selectClass(data, static_cast<int>(i), sons);
            const float alvo = classes[i]->id == classeId_ ? 1.0f : (sobre ? 0.45f : 0.0f);
            hoverClasse_[i] = approach(hoverClasse_[i], alvo, 14.0f, dt);
        }
    }

    // Arrastar no palco gira o personagem.
    if (clique && CheckCollisionPointRec(m, l.palco)) arrastando_ = true;
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) arrastando_ = false;
    if (arrastando_) {
        yaw_ += GetMouseDelta().x * 0.012f;
        giroManual_ = 2.5f;
    } else if (giroManual_ > 0.0f) {
        giroManual_ -= dt;
    } else {
        yaw_ += dt * 0.45f;
    }

    atualizarPrevia(data);
    if (personagens_) {
        previa_.yaw = yaw_;
        personagens_->update(previa_, dt);
    }

    if (const RaceDef* r = data.racas.find(racaId_)) {
        const Attributes at = atributos(data, *r);
        for (int i = 0; i < 6; ++i) barras_[i] = approach(barras_[i], static_cast<float>(attr(at, i)), 9.0f, dt);
        const DerivedStats st = ficha(data, *r);
        const float alvo[4] = {st.vidaMax, st.energiaMax, st.velocidade, st.forcaPulo};
        for (int i = 0; i < 4; ++i) ficha_[i] = approach(ficha_[i], alvo[i], 9.0f, dt);
    }

    const bool sobreVoltar = CheckCollisionPointRec(m, l.voltar);
    const bool sobreComecar = CheckCollisionPointRec(m, l.comecar);
    hoverVoltar_ = approach(hoverVoltar_, sobreVoltar ? 1.0f : 0.0f, 14.0f, dt);
    hoverComecar_ = approach(hoverComecar_, (sobreComecar || nomeOk) ? (sobreComecar ? 1.0f : 0.55f) : 0.0f, 14.0f, dt);

    if (clique && sobreVoltar) {
        if (sons) sons->back();
        return voltarPasso() ? Action::Nenhuma : Action::Voltar;
    }
    const bool pedirComecar = (clique && sobreComecar) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    if (pedirComecar) {
        if (nomeOk) {
            if (sons) sons->confirm();
            if (passo_ == 1 && !data.classes.forRace(racaId_).empty()) {
                abrirClasses(data);
                return Action::Nenhuma;
            }
            return Action::Comecar;
        }
        erroPulso_ = 1.0f;
        if (sons) sons->back();
    }
    return Action::Nenhuma;
}

void CharacterCreation::drawStage(const GameData& data, const CharacterRenderer& personagens) const {
    const float W = screenW();
    const float H = screenH();
    ClearBackground(cor::Fundo);  // limpa também a profundidade do quadro anterior
    // Fundo: gradiente e um brilho radial atrás do pedestal.
    DrawRectangleGradientV(0, 0, static_cast<int>(W), static_cast<int>(H), Color{8, 8, 26, 255}, Color{3, 3, 10, 255});
    const RaceDef* r = data.racas.find(racaId_);
    const Color rc = r ? raceColor(*r) : cor::Ciano;
    DrawCircleGradient(static_cast<int>(W * 0.5f), static_cast<int>(H * 0.52f), H * 0.55f,
                       withAlpha(lerpColor(cor::Violeta, rc, 0.25f), 0.22f), withAlpha(cor::Fundo, 0.0f));

    Camera3D cam{};
    cam.fovy = 36.0f;
    cam.projection = CAMERA_PERSPECTIVE;
    cam.up = Vector3{0, 1, 0};
    cam.target = Vector3{0.0f, kAlturaQuadro * 0.50f, 0.0f};
    // Corpo largo (robô): afasta até caber no palco, entre os dois painéis.
    const Layout l = layout(data.racas.all().size(), 0);
    const float meiaLargura = personagens.previewHalfWidth(racaId_);
    const float porMetro = std::tan(cam.fovy * 0.5f * DEG2RAD) * l.palco.width / H;  // meia largura do palco a 1 m
    const float dist = std::max(kAlturaQuadro * 2.25f + 0.6f, meiaLargura / porMetro);
    cam.position = Vector3{0.0f, kAlturaQuadro * 0.62f + 0.35f, dist};

    BeginMode3D(cam);
    // Piso: grade neon que some com a distância.
    for (int i = -14; i <= 14; ++i) {
        const float f = static_cast<float>(i);
        const float a = 0.22f * (1.0f - std::fabs(f) / 14.0f);
        DrawLine3D(Vector3{f, 0.0f, -14.0f}, Vector3{f, 0.0f, 6.0f}, withAlpha(cor::Violeta, a));
        DrawLine3D(Vector3{-14.0f, 0.0f, f - 4.0f}, Vector3{14.0f, 0.0f, f - 4.0f}, withAlpha(cor::Ciano, a * 0.8f));
    }
    // Pedestal com anéis pulsando.
    const float pulso = 0.6f + 0.4f * std::sin(tempo_ * 3.0f);
    DrawCylinder(Vector3{0.0f, -0.16f, 0.0f}, 1.05f, 1.15f, 0.16f, 48, Color{18, 20, 36, 255});
    DrawCylinder(Vector3{0.0f, -0.005f, 0.0f}, 0.98f, 0.98f, 0.01f, 48, Color{12, 30, 48, 255});
    DrawCircle3D(Vector3{0.0f, 0.004f, 0.0f}, 1.02f, Vector3{1, 0, 0}, 90.0f, withAlpha(cor::Ciano, 0.9f));
    DrawCircle3D(Vector3{0.0f, 0.006f, 0.0f}, 0.80f, Vector3{1, 0, 0}, 90.0f, withAlpha(cor::Ciano, 0.35f * pulso));
    DrawCircle3D(Vector3{0.0f, -0.08f, 0.0f}, 1.12f, Vector3{1, 0, 0}, 90.0f, withAlpha(cor::Magenta, 0.8f));
    for (int k = 0; k < 3; ++k) {
        const float raio = std::fmod(tempo_ * 0.6f + static_cast<float>(k) / 3.0f, 1.0f);
        DrawCircle3D(Vector3{0.0f, 0.01f, 0.0f}, 1.0f + raio * 1.6f, Vector3{1, 0, 0}, 90.0f,
                     withAlpha(cor::Ciano, 0.35f * (1.0f - raio)));
    }

    if (!racaId_.empty()) personagens.draw(previa_);

    // Transparências sem gravar profundidade (não escondem o personagem nem a grade).
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    // Efeito de materializar ao trocar de raça: anel subindo e coluna de luz.
    if (trocaRaca_ < 1.0f) {
        const float t = easeOutCubic(trocaRaca_);
        const float altura = (r ? r->corpo.altura : 1.8f) * 1.08f;
        DrawCircle3D(Vector3{0.0f, altura * t, 0.0f}, 0.75f, Vector3{1, 0, 0}, 90.0f, withAlpha(cor::Magenta, 1.0f - t));
        DrawCircle3D(Vector3{0.0f, altura * t * 0.7f, 0.0f}, 0.65f, Vector3{1, 0, 0}, 90.0f, withAlpha(cor::Ciano, 1.0f - t));
        DrawCylinder(Vector3{0, 0, 0}, 0.85f, 0.85f, altura, 32, withAlpha(cor::Ciano, 0.16f * (1.0f - t)));
    }
    // Feixe suave permanente.
    BeginBlendMode(BLEND_ADDITIVE);
    DrawCylinder(Vector3{0, 0, 0}, 0.55f, 0.95f, 0.5f, 32, withAlpha(cor::Ciano, 0.05f + 0.03f * pulso));
    EndBlendMode();
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    EndMode3D();
}

void CharacterCreation::drawRaceInfo(const Fonts& fonts, const GameData& data, const Layout& l) const {
    const float s = uiScale();
    const RaceDef* r = data.racas.find(racaId_);
    if (!r) return;
    const Rectangle p = l.direita;
    float y = p.y + 28 * s;
    const float x = p.x + 30 * s;
    const float w = p.width - 60 * s;
    const float aparece = easeOutCubic(trocaRaca_ * 1.6f);

    const ClassDef* c = passo_ == 2 ? data.classes.findFor(racaId_, classeId_) : nullptr;
    glowText(fonts.titulo, c ? c->nome : r->nome, Vector2{x + (1.0f - aparece) * 16 * s, y}, 38 * s,
             withAlpha(cor::Ciano, aparece), 0.9f);
    y += 54 * s;
    // Etiquetas: tipo e facção padrão.
    const std::string tipo = c ? r->nome : (r->sintetico ? "SINTÉTICO" : "ORGÂNICO");
    const Color ct = r->sintetico ? cor::Magenta : cor::Ok;
    const Vector2 mt = measure(fonts.negrito, tipo, 17 * s);
    const Rectangle tag{x, y, mt.x + 20 * s, 28 * s};
    DrawRectangleRec(tag, withAlpha(ct, 0.15f));
    DrawRectangleLinesEx(tag, 1.0f, withAlpha(ct, 0.8f));
    text(fonts.negrito, tipo, Vector2{x + 10 * s, y + 5 * s}, 17 * s, ct);
    if (const FactionDef* f = data.faccoes.find(r->faccaoPadrao)) {
        text(fonts.texto, "Facção: " + f->nome, Vector2{tag.x + tag.width + 14 * s, y + 4 * s}, 20 * s, cor::TextoFraco);
    }
    y += 46 * s;
    for (const std::string& linha : wrap(fonts.texto, c ? c->descricao : r->descricao, 22 * s, w)) {
        text(fonts.texto, linha, Vector2{x, y}, 22 * s, withAlpha(cor::Texto, 0.92f));
        y += 26 * s;
    }
    if (c) {
        const std::string extra = ajustes(*c);
        if (!extra.empty()) {
            for (const std::string& linha : wrap(fonts.negrito, extra, 19 * s, w)) {
                text(fonts.negrito, linha, Vector2{x, y + 4 * s}, 19 * s, cor::Magenta);
                y += 24 * s;
            }
        }
    }
    y += 16 * s;

    text(fonts.negrito, "ATRIBUTOS", Vector2{x, y}, 19 * s, cor::Ciano);
    DrawRectangleRec(Rectangle{x + 110 * s, y + 10 * s, w - 110 * s, 1}, withAlpha(cor::Ciano, 0.3f));
    y += 32 * s;
    char buf[32];
    const float linhaAttr = std::min(34.0f * s, (p.y + p.height - 190 * s - y) / 6.0f);
    const Attributes at = atributos(data, *r);
    for (int i = 0; i < 6; ++i) {
        text(fonts.texto, kAtributos[i], Vector2{x, y}, 21 * s, cor::Texto);
        segmentedBar(Rectangle{x + 130 * s, y + 5 * s, w - 180 * s, 13 * s}, barras_[i], 10.0f, 10,
                     i == 5 ? cor::Magenta : cor::Ciano);
        std::snprintf(buf, sizeof(buf), "%d", attr(at, i));
        const Vector2 mv = measure(fonts.negrito, buf, 21 * s);
        text(fonts.negrito, buf, Vector2{x + w - mv.x, y}, 21 * s, cor::Texto);
        y += linhaAttr;
    }
    y += 12 * s;
    text(fonts.negrito, "FICHA", Vector2{x, y}, 19 * s, cor::Ciano);
    DrawRectangleRec(Rectangle{x + 70 * s, y + 10 * s, w - 70 * s, 1}, withAlpha(cor::Ciano, 0.3f));
    y += 32 * s;
    // Quatro blocos: vida, energia, velocidade e pulo.
    const char* nomes[4] = {"Vida", "Energia", "Velocidade", "Impulso do pulo"};
    const char* fmt[4] = {"%.0f", "%.0f", "%.1f m/s", "%.1f m/s"};
    const Color cores[4] = {cor::Vida, cor::Energia, cor::Texto, cor::Texto};
    const float bw = (w - 12 * s) * 0.5f;
    const float bh = 62 * s;
    for (int i = 0; i < 4; ++i) {
        const Rectangle b{x + static_cast<float>(i % 2) * (bw + 12 * s), y + static_cast<float>(i / 2) * (bh + 10 * s), bw, bh};
        if (b.y + b.height > p.y + p.height - 8 * s) break;
        DrawRectangleRec(b, withAlpha(Color{16, 20, 44, 255}, 0.85f));
        DrawRectangleRec(Rectangle{b.x, b.y, 3 * s, b.height}, cores[i]);
        std::snprintf(buf, sizeof(buf), fmt[i], static_cast<double>(ficha_[i]));
        text(fonts.negrito, buf, Vector2{b.x + 14 * s, b.y + 6 * s}, 28 * s, cores[i]);
        text(fonts.texto, nomes[i], Vector2{b.x + 14 * s, b.y + 36 * s}, 18 * s, cor::TextoFraco);
    }
}

void CharacterCreation::drawRaceList(const Fonts& fonts, const GameData& data, const Layout& l) const {
    const float s = uiScale();
    const auto& racas = data.racas.all();
    text(fonts.negrito, "NOME", Vector2{l.campoNome.x, l.esquerda.y + 26 * s}, 20 * s, cor::Ciano);
    const NameCheck check = validateName(nome());
    nome_.draw(fonts, l.campoNome, check.ok);
    const float my = l.campoNome.y + l.campoNome.height + 10 * s;
    if (!check.ok) {
        const float tremida = std::sin(tempo_ * 50.0f) * 4.0f * s * erroPulso_;
        text(fonts.texto, check.mensagem, Vector2{l.campoNome.x + tremida, my}, 19 * s, cor::Erro);
    } else {
        text(fonts.texto, "Letras com acento valem. Backspace apaga.", Vector2{l.campoNome.x, my}, 19 * s, cor::TextoFraco);
    }
    text(fonts.negrito, "RAÇA", Vector2{l.campoNome.x, my + 38 * s}, 20 * s, cor::Ciano);

    for (size_t i = 0; i < racas.size() && i < l.racas.size(); ++i) {
        const RaceDef& r = racas[i];
        const Rectangle b = l.racas[i];
        const float h = hoverRaca_.empty() ? 0.0f : hoverRaca_[i];
        const bool sel = static_cast<int>(i) == raca_;
        fillChamfer(b, 8 * s, withAlpha(sel ? cor::Ciano : cor::Painel, sel ? 0.16f : 0.5f));
        if (h > 0.01f) strokeChamfer(b, 8 * s, std::max(1.0f, 1.3f * s), withAlpha(cor::Ciano, h));
        // Losango com a cor da raça.
        const Vector2 c{b.x + 22 * s, b.y + b.height * 0.5f};
        const float d = 8 * s + 2 * s * h;
        const Vector2 lz[4] = {{c.x, c.y - d}, {c.x + d, c.y}, {c.x, c.y + d}, {c.x - d, c.y}};
        fillConvex(lz, 4, raceColor(r));
        const float tam = std::min(26.0f * s, b.height * 0.55f);
        text(fonts.negrito, r.nome, Vector2{b.x + 44 * s + 6 * s * h, b.y + (b.height - tam) * 0.5f}, tam,
             lerpColor(cor::Texto, brighten(cor::Ciano, 0.6f), h));
        const std::string tipo = r.sintetico ? "sintético" : "orgânico";
        const Vector2 mt = measure(fonts.texto, tipo, 18 * s);
        text(fonts.texto, tipo, Vector2{b.x + b.width - mt.x - 14 * s, b.y + (b.height - 18 * s) * 0.5f}, 18 * s,
             r.sintetico ? withAlpha(cor::Magenta, 0.85f) : cor::TextoFraco);
    }
}

void CharacterCreation::drawClassList(const Fonts& fonts, const GameData& data, const Layout& l) const {
    const float s = uiScale();
    const RaceDef* r = data.racas.find(racaId_);
    const float x = l.campoNome.x;
    text(fonts.negrito, nome(), Vector2{x, l.esquerda.y + 26 * s}, 30 * s, cor::Texto);
    if (r) text(fonts.texto, r->nome, Vector2{x, l.esquerda.y + 62 * s}, 22 * s, raceColor(*r));
    if (l.classes.empty()) return;
    text(fonts.negrito, "CLASSE", Vector2{x, l.classes.front().y - 34 * s}, 20 * s, cor::Ciano);

    const auto classes = data.classes.forRace(racaId_);
    for (size_t i = 0; i < classes.size() && i < l.classes.size(); ++i) {
        const Rectangle b = l.classes[i];
        const float h = i < hoverClasse_.size() ? hoverClasse_[i] : 0.0f;
        const bool sel = classes[i]->id == classeId_;
        fillChamfer(b, 8 * s, withAlpha(sel ? cor::Ciano : cor::Painel, sel ? 0.16f : 0.5f));
        if (h > 0.01f) strokeChamfer(b, 8 * s, std::max(1.0f, 1.3f * s), withAlpha(cor::Ciano, h));
        const float tam = std::min(28.0f * s, b.height * 0.55f);
        text(fonts.negrito, classes[i]->nome, Vector2{b.x + 22 * s + 6 * s * h, b.y + (b.height - tam) * 0.5f}, tam,
             lerpColor(cor::Texto, brighten(cor::Ciano, 0.6f), h));
    }
}

void CharacterCreation::draw(const Fonts& fonts, const GameData& data, const CharacterRenderer& personagens) const {
    const float s = uiScale();
    const float W = screenW();
    const float H = screenH();
    const auto& racas = data.racas.all();
    const Layout l = layout(racas.size(), data.classes.forRace(racaId_).size());
    const float entrada = easeOutCubic(tempo_ / 0.5f);

    drawStage(data, personagens);
    drawScanlines(Rectangle{0, 0, W, H}, 0.35f);

    // Cabeçalho.
    const bool soClasse = modo_ == Modo::SoClasse;
    const std::string olho = soClasse ? "SEU PERSONAGEM AINDA NÃO TEM CLASSE"
                                      : "NOVO PERSONAGEM  //  PASSO " + std::to_string(passo_) + " DE 2";
    text(fonts.negrito, olho, Vector2{56 * s, 40 * s}, 18 * s, withAlpha(cor::Magenta, entrada));
    glowText(fonts.titulo, soClasse ? "ESCOLHA A CLASSE" : "CRIAÇÃO DE PERSONAGEM", Vector2{56 * s, 62 * s}, 42 * s,
             withAlpha(cor::Ciano, entrada), 0.9f);

    // Painel esquerdo: nome e raças (passo 1) ou classes (passo 2).
    Rectangle esq = l.esquerda;
    esq.x -= (1.0f - entrada) * 40 * s;
    drawPanel(esq, cor::Ciano, entrada);
    if (passo_ == 1) drawRaceList(fonts, data, l);
    else drawClassList(fonts, data, l);

    // Painel direito: descrição, atributos e ficha.
    Rectangle dir = l.direita;
    dir.x += (1.0f - entrada) * 40 * s;
    drawPanel(dir, cor::Magenta, entrada);
    drawRaceInfo(fonts, data, l);

    // Dica do palco.
    textCentered(fonts.texto, "Arraste para girar", l.palco.x + l.palco.width * 0.5f, l.palco.y + l.palco.height - 10 * s,
                 18 * s, withAlpha(cor::TextoFraco, 0.8f));

    // Botões.
    drawButton(fonts, l.voltar, "Voltar", hoverVoltar_, true, cor::Ciano, entrada);
    Rectangle comecar = l.comecar;
    comecar.x += std::sin(tempo_ * 60.0f) * 6.0f * s * erroPulso_;
    const char* acao = passo_ == 1 ? "Avançar" : (soClasse ? "Confirmar" : "Começar");
    const bool podeSeguir = passo_ == 2 || validateName(nome()).ok;
    drawButton(fonts, comecar, acao, hoverComecar_, podeSeguir, cor::Magenta, entrada);
    float x = l.voltar.x + l.voltar.width + 40 * s;
    const float fy = H - 72 * s;
    x += keyHint(fonts.texto, "Setas", passo_ == 1 ? "trocar raça" : "trocar classe", Vector2{x, fy}, 19 * s) + 26 * s;
    x += keyHint(fonts.texto, "Enter", passo_ == 1 ? "avançar" : (soClasse ? "confirmar" : "começar"), Vector2{x, fy}, 19 * s) + 26 * s;
    keyHint(fonts.texto, "Esc", "voltar", Vector2{x, fy}, 19 * s);
}

} // namespace warlock::fe::ui
