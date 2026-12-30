// Texto com contorno suave na resolução da tela. Fontes livres (OFL) embutidas no executável.
#pragma once
#include "gfx/renderer.h"

enum class Font : u8 { Title, Body, Bold };
enum class Align : u8 { Left, Center, Right };

class Text {
public:
	bool init(Renderer &r);
	void shutdown();
	/// Desenha uma linha; y é o topo. Devolve a largura.
	float draw(Font f, float size, float x, float y, std::string_view s, Color c = {}, Align a = Align::Left, bool shadow = true);
	float width(Font f, float size, std::string_view s);
	/// Quebra em linhas que cabem na largura dada.
	std::vector<std::string> wrap(Font f, float size, std::string_view s, float width);
	/// Corta com reticências.
	std::string fit(Font f, float size, std::string_view s, float width);

private:
	struct Glyph {
		float u0, v0, u1, v1, w, h, ox, oy, advance;
	};
	const Glyph &glyph(Font f, int px, u32 cp);
	struct Face;
	Renderer *r_ = nullptr;
	std::array<std::shared_ptr<Face>, 3> faces_;
	std::unordered_map<u64, Glyph> glyphs_;
	TexId atlas_ = 0;
	int x_ = 1, y_ = 1, row_ = 0;
};
