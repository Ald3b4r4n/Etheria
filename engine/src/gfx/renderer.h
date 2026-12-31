// Renderizador 2D sobre Vulkan. O mundo é desenhado 1:1 fora da tela e ampliado com FSR 1.0 (ou
// outro filtro); a interface entra por cima, na resolução nativa.
#pragma once
#include "core/base.h"

struct SDL_Window;
using TexId = int; // 0 = nenhuma (branco)

struct Color {
	u8 r = 255, g = 255, b = 255, a = 255;
	Color fade(float k) const { return { r, g, b, u8(std::clamp(a * k, 0.f, 255.f)) }; }
};
constexpr Color rgb(u32 hex, int a = 255) { return { u8(hex >> 16), u8(hex >> 8), u8(hex), u8(a) }; }

enum class Upscale : u8 { Fsr, Nearest, Sharp, Bicubic };

struct VideoOptions {
	Upscale upscale = Upscale::Fsr;
	bool smooth = false;       // contorno suave antes da ampliação
	float sharpness = 0.6f;    // RCAS, 0..1
	float glow = 0.35f;        // brilho das luzes
	float vibrance = 0.12f, contrast = 1.03f, gamma = 1.0f, brightness = 0.0f;
	float crt = 0, vignette = 0.12f, deband = 1.0f, warmth = 0;
	bool vsync = true;
	int fps = 0; // 0 = sem limite
	bool water = true;
	float zoom = 0; // 0 = automático pelo tamanho da tela
	int height = 0; // resolução: quantas linhas do mapa a vista mostra; 0 = automático. A interface sempre usa as da tela
};

class Renderer {
public:
	Renderer();
	~Renderer();
	/// window nula = sem janela: desenha numa imagem do tamanho dado, para testes e capturas.
	bool init(SDL_Window *window, int w, int h, bool vsync);
	void shutdown();
	/// Troca de superfície: o Android destrói a janela quando o aplicativo sai da frente.
	void suspend();
	bool resume(SDL_Window *window);
	void setVsync(bool on);
	void resized(); // a janela mudou de tamanho

	int width() const { return width_; }
	int height() const { return height_; }
	int maxView() const { return maxView_; } // maior lado da vista do mundo que a placa aguenta
	std::string deviceName, error;

	enum Format : u8 { R8, RG8, RGBA8 };
	/// lasting = sobrevive a releaseMatch().
	TexId texture(int w, int h, Format f, const void *pixels, bool linear, bool lasting);
	void update(TexId t, int x, int y, int w, int h, const void *pixels);
	void release(TexId t);
	void releaseMatch(); // solta tudo o que é da partida
	int paletteRow(const u32 rgba[256]);
	int paletteRows() const { return nextRow_; }
	size_t textureBytes() const { return bytes_; }

	/// false = não há o que desenhar agora (minimizado ou superfície perdida).
	bool begin();
	/// Mundo: vista de w x h pixels de arte com o canto em (x, y) do mapa.
	void beginWorld(float x, float y, int w, int h, int mapW, int mapH, float time, TexId ground, const VideoOptions &o);
	void beginUi(); // amplia o mundo na tela e passa a desenhar em pixels da tela
	void end();
	/// Guarda a próxima imagem terminada (RGBA).
	void capture(std::function<void(const Bytes &, int, int)> done) { capture_ = std::move(done); }

	// Desenho. Coordenadas do mundo ou da tela, conforme o passe.
	void rect(float x, float y, float w, float h, Color c);
	void gradient(float x, float y, float w, float h, Color top, Color bottom);
	void image(TexId t, float x, float y, float w, float h, Color c = {}, float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1);
	void quad(TexId t, float x, float y, float w, float h, float u0, float v0, float u1, float v1, Color c, int mode, int param = 0);
	static constexpr int kDetail = 13; // modo dos sprites com mais pixels que o mapa: saem também na camada de detalhe
	void line(float x0, float y0, float x1, float y1, float thick, Color c);
	void ring(float cx, float cy, float rx, float ry, float thick, Color c);
	void disc(float cx, float cy, float rx, float ry, Color c);
	void glow(float cx, float cy, float rx, float ry, Color c);
	/// Efeito desenhado por fórmula (shaders/fx.frag), na resolução da tela: centro e os dois meios eixos do quadro.
	/// seed: 0 a 4095; more: a idade, de 0 a 1, ou o comprimento de um raio em meias larguras (até 511).
	enum FxKind { kBurst = 32, kFlame, kBolt, kComet, kSmoke, kPlume, kShock, kScorch, kSpark, kRune, kBeam, kShards, kLight, kChunk, kSlash };
	void fx(FxKind kind, float cx, float cy, float ax, float ay, float bx, float by, Color c, int seed = 0, float more = 0);
	void clip(float x, float y, float w, float h); // só na interface
	void noClip();
	int drawCalls = 0, quads = 0;

private:
	struct Impl;
	struct Vertex {
		float x, y, u, v;
		Color c;
		u32 mode;
	};
	struct Batch {
		TexId tex;
		u32 first, count;
		i32 clip[4];
		bool cut = false; // na camada de detalhe: só abre passagem para o mapa
		bool fx = false;  // outro sombreador, o dos efeitos
	};
	void push(TexId t, const Vertex v[4]);
	enum Layer { kUi, kWorld, kDetailLayer };
	void flush(Layer l);
	bool gatherDetail(std::vector<Vertex> &verts, std::vector<Batch> &batches) const;
	std::unique_ptr<Impl> d;
	int width_ = 0, height_ = 0, nextRow_ = 0, maxView_ = 4096;
	size_t bytes_ = 0;
	std::vector<Vertex> verts_;
	std::vector<Batch> batches_;
	i32 clip_[4] { 0, 0, 1 << 20, 1 << 20 };
	std::function<void(const Bytes &, int, int)> capture_;
	friend struct Impl;
};
