#pragma once

#include "raylib.h"

namespace warlock::fe::ui {

// Fundo da pausa: captura um quadro da cena 3D numa RenderTexture e gera uma
// versão borrada (dois passes em meia resolução). Como a simulação fica
// congelada na pausa, a captura é feita uma vez só.
class ScreenBlur {
public:
    ScreenBlur() = default;
    ~ScreenBlur();
    ScreenBlur(const ScreenBlur&) = delete;
    ScreenBlur& operator=(const ScreenBlur&) = delete;

    void load();
    void unload();

    // Desenhe a cena entre beginCapture/endCapture (fora de BeginDrawing não é preciso).
    void beginCapture();
    void endCapture();  // aplica o borrão
    bool hasCapture() const { return captured_; }
    void invalidate() { captured_ = false; }

    // Desenha o resultado em tela cheia, escurecido por `escurecer` (0..1).
    void draw(float escurecer, float alpha = 1.0f) const;

private:
    void ensureSize();
    void blurPass(const RenderTexture2D& src, RenderTexture2D& dst, float raio) const;

    Shader shader_{};
    int texelLoc_ = -1;
    int raioLoc_ = -1;
    RenderTexture2D scene_{};
    RenderTexture2D a_{};
    RenderTexture2D b_{};
    int w_ = 0;
    int h_ = 0;
    bool loaded_ = false;
    bool captured_ = false;
};

} // namespace warlock::fe::ui
