// As peças da interface, comuns à partida e ao editor de mapas: molduras, botões, controles e explicações.
#pragma once
#include "hal/text.h"

struct Ini;

/// Resoluções oferecidas para desenhar o mundo, em linhas; 0 = a da tela.
constexpr int kLines[] = { 0, 360, 480, 540, 720, 900, 1080, 1440, 2160, 4320 };

struct Settings {
	VideoOptions video;
	float effects = 0.8f, voices = 0.9f, music = 0.45f;
	float uiScale = 1;
	bool touch = false;       // botões grandes e gestos
	bool dragSelects = false; // no toque: arrastar com um dedo seleciona em vez de rolar
	bool edgeScroll = true, healthBars = false, cheatsAllowed = true, showFps = false;
	bool remade = true; // heróis recriados; desligado = os originais
	bool faces = true;  // retratos da história recriados; desligado = os originais
	bool newEffects = true; // fogo, raios e explosões por fórmula; desligado = os desenhos do jogo
	int scrollSpeed = 100;
	int inset = 0; // furo da câmera: pixels livres nas laterais
	void load(const Ini &i);
	void save(Ini &i) const;
};

struct Rect {
	float x = 0, y = 0, w = 0, h = 0;
	bool has(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

/// Botão da interface: refeito a cada quadro, clicado no quadro seguinte.
struct Button {
	Rect r;
	int id = 0, arg = 0;
	Code code;
	std::string tipTitle, tipText;
	int hotkey = 0;
	bool enabled = true;
};

class Skin {
protected:
	Skin(Renderer &r, Text &t, Settings &s) : r_(r), t_(t), s_(s) {}
	void frameBox(Rect r, bool strong = false);
	void bar(Rect r, float k, Color c);
	bool button(Rect r, int id, const std::string &label, bool on = false, bool enabled = true, int arg = 0);
	Button &iconButton(Rect r, int id, int arg, bool enabled, bool on = false);
	void slider(Rect r, int id, const std::string &label, float value, float lo, float hi, const std::string &shown);
	void toggle(Rect r, int id, const std::string &label, bool on);
	/// A explicação de um botão, ao lado dele; `more`: a altura de uma faixa abaixo do título, que quem chama desenha.
	void drawTip(const Button &b, float more = 0, float least = 0, const std::function<void(float, float)> &extra = {});

	Renderer &r_;
	Text &t_;
	Settings &s_;
	float S = 1;              // escala da interface
	float mx_ = -1, my_ = -1; // negativo: o mouse ainda não se mexeu
	bool pressed_ = false;    // dedo em cima de um botão
	int sliderId_ = 0;
	Rect sliderRect_;
	std::vector<Button> buttons_, live_;
};
