// Explosões, raios, chamas e magias feitas de peças desenhadas por fórmula (shaders/fx.frag).
// Só enfeite: não sabe nada da simulação. Posições em pixels do mapa, tempo em segundos.
#pragma once
#include "gfx/renderer.h"

/// De que é feito o efeito: dá a cor e o que sobra depois (fumaça, névoa, poeira).
enum class Element : u8 { Fire, Ice, Electric, Magic, Poison, Holy, Dust, Nature, Shadow, Mind };

class Effects {
public:
	void clear() { bits_.clear(), later_.clear(); }
	void advance(float dt);
	/// low = o que fica no chão, por baixo das tropas.
	void draw(Renderer &r, bool low, float x0, float y0, float x1, float y1) const;
	size_t size() const { return bits_.size() + later_.size(); }

	// size = até onde vai a bola de fogo, em pixels.
	void explode(float x, float y, float size, Element e, float delay = 0, bool mark = true);
	void strike(float x, float y, float size, float delay = 0); // raio que cai do céu
	void shock(float x, float y, float size);                    // descarga em volta de um alvo
	void impact(float x, float y, float size, Element e);        // projétil que chegou
	void crit(int type, float x, float y);                       // golpe crítico, pelo tipo de dano
	void collapse(float x, float y, float w, float h, bool wall); // construção que cai
	void rise(float x, float y, float size, Element e, int sparks); // luz e centelhas subindo
	void level(float x, float y); // subiu de nível
	void circle(float x, float y, float size, Element e, float life = 1.6f);
	void cast(int spell, float x, float y, float radius); // em volta de quem conjurou
	void touch(int spell, float x, float y);               // em cada um que a magia alcançou
	void fizzle(float x, float y);                         // a magia falhou
	void vanish(float x, float y);                         // o que era de magia se desfez
	void meteor(float x, float y, float size, float delay);

	// Contínuos: desenhados a cada quadro por quem está queimando ou voando.
	static void burning(Renderer &r, float x, float y, float size, u32 seed);
	static void smoking(Renderer &r, float x, float y, float size, u32 seed);
	static void missile(Renderer &r, float x, float y, float dx, float dy, float size, Element e, u32 seed, float time);
	static Element elementOf(int damageType);

private:
	struct Bit {
		Renderer::FxKind kind;
		bool low;
		float x, y, vx, vy, fall; // pixels, pixels/s e pixels/s²
		float w0, h0, w1, h1;     // meia largura e meia altura, no começo e no fim
		float dx, dy;             // direção do eixo maior; raio: a outra ponta, a partir de (x, y)
		Color c;
		float age, life; // idade negativa: ainda não começou
		u16 seed;
		bool fade; // some aos poucos (as peças que não têm a própria idade)
	};
	struct Later {
		float in, x, y, size;
		Element e;
	};
	Bit &add(Renderer::FxKind k, float x, float y, float w, float h, float life, Color c, float delay = 0);
	void sparks(float x, float y, int n, float speed, Color c, float delay, float up = 0.5f);
	void light(float x, float y, float size, Color c, float life, float delay = 0);
	void puffs(float x, float y, float size, int n, Color c, float delay, float life);
	void bolt(float x0, float y0, float x1, float y1, float wide, Color c, float life, float delay);
	float roll(float lo, float hi);
	std::vector<Bit> bits_;
	std::vector<Later> later_;
	u32 dice_ = 0x9E3779B9u;
};
