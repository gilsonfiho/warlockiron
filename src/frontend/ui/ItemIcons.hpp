#pragma once

#include <string>
#include <unordered_map>

#include "item/Item.hpp"
#include "raylib.h"

namespace warlock::fe::ui {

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
    bool prepare(const ItemDef& d, const std::string& racaId);
    // Miniatura pronta ou nullptr (sem modelo, ainda não preparada ou falhou ao carregar).
    const Texture2D* get(const ItemDef& d, const std::string& racaId) const;
    void unload();

    // Caminho do modelo que ilustra o item para esta raça ("" = sem modelo 3D).
    std::string modelPath(const ItemDef& d, const std::string& racaId) const;

private:
    struct Entry {
        RenderTexture2D rt{};
        bool ok = false;
    };
    bool render(const std::string& path, bool arma, Entry& out);
    void ensureShader();

    std::string assets_;
    std::unordered_map<std::string, Entry> cache_;
    Shader shader_{};
    bool shaderOk_ = false;
    int emissiveLoc_ = -1;
    int orcamento_ = 2;
};

} // namespace warlock::fe::ui
