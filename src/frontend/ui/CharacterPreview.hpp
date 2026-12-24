#pragma once

#include <string>

#include "entity/Entity.hpp"
#include "raylib.h"

namespace warlock::fe {
class CharacterRenderer;
}

namespace warlock::fe::ui {

// Onde os pés pisam na prévia: fração da meia altura abaixo do centro (a tela desenha o pedestal ali).
inline constexpr float kChaoPrevia = 0.79f;

// Personagem vestido em 3D para o inventário: desenha o corpo da raça com as vestes pedidas numa textura
// transparente, com luz de estúdio (a mesma das miniaturas, para a cor da peça não mudar com a hora do dia).
// render() precisa de contexto OpenGL e roda fora de BeginDrawing (no update); texture() só devolve o resultado.
class CharacterPreview {
public:
    CharacterPreview() = default;
    ~CharacterPreview() { unload(); }
    CharacterPreview(const CharacterPreview&) = delete;
    CharacterPreview& operator=(const CharacterPreview&) = delete;

    // `altura` = altura da raça em metros; largura e alturaTex = tamanho da textura em pixels.
    void render(CharacterRenderer& personagens, const std::string& racaId, float altura, const Outfit& vestes,
                float yaw, float tempo, int largura, int alturaTex, bool correndo = false);
    const Texture2D* texture() const { return rt_.id > 0 ? &rt_.texture : nullptr; }
    void unload();

private:
    RenderTexture2D rt_{};
    Shader shader_{};
    bool shaderTentado_ = false;
};

} // namespace warlock::fe::ui
