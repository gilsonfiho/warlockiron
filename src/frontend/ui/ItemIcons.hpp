#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>

#include "item/Item.hpp"
#include "raylib.h"

namespace warlock::fe::ui {

// Vertex shader das cenas pequenas da interface (miniaturas e prévia do personagem): normal no mundo.
extern const char* const kStudioVertexShader;

// Miniaturas 3D dos itens para o inventário: o próprio .glb da arma (visual.modelo) ou da roupa
// (models/outfits/<item>/<raça>.glb) é desenhado uma vez numa textura e guardado em cache. Itens sem
// modelo continuam com o ícone vetorial (drawItemIcon). prepare() precisa de contexto OpenGL e
// roda fora de BeginDrawing (no update); get() só consulta o cache, então pode ser chamado no draw.
class ItemIcons {
public:
    ItemIcons() = default;
    ~ItemIcons() { unload(); }
    ItemIcons(const ItemIcons&) = delete;
    ItemIcons& operator=(const ItemIcons&) = delete;

    void setAssetsDir(const std::string& dir) { assets_ = dir; }
    // Quantas miniaturas novas podem ser desenhadas por quadro (evita engasgo ao abrir o inventário).
    void beginFrame(int orcamento = 2) { orcamento_ = orcamento; }
    // Desenha a miniatura se ainda não existe (e houver orçamento). true = o item tem miniatura 3D.
    // `tintura` = cor aplicada na peça vestida (nullptr = a de fábrica).
    bool prepare(const ItemDef& d, const std::string& racaId, const std::array<uint8_t, 3>* tintura = nullptr);
    // Miniatura pronta ou nullptr (sem modelo, ainda não preparada ou falhou ao carregar).
    const Texture2D* get(const ItemDef& d, const std::string& racaId, const std::array<uint8_t, 3>* tintura = nullptr) const;
    void unload();

    // Caminho do modelo que ilustra o item para esta raça ("" = sem modelo 3D).
    std::string modelPath(const ItemDef& d, const std::string& racaId) const;

private:
    enum class Recorte { Inteiro, Lado, Canto };  // parte do modelo que a miniatura enquadra
    struct Entry {
        RenderTexture2D rt{};
        bool ok = false;
    };
    bool render(const std::string& path, bool arma, const std::array<uint8_t, 3>* tinta, Recorte recorte, Entry& out);
    void ensureShader();

    std::string assets_;
    std::unordered_map<std::string, Entry> cache_;
    Shader shader_{};
    bool shaderOk_ = false;
    int emissiveLoc_ = -1;
    int orcamento_ = 2;
};

} // namespace warlock::fe::ui
