// Sprites RLE e as medidas de animação ANI.
#pragma once
#include "data/vfs.h"

constexpr u8 kPixShadow = 0xFA; // sombra cheia; 0xFB..0xFE: borda da sombra
constexpr u8 kPixClear = 0xFF;

/// Uma folha de quadros: colunas = quadros, linhas = direções.
struct Sheet {
	int w = 0, h = 0;
	std::array<std::array<u16, 256>, 8> pal {}; // 8 estados (normal, escuro, ..., pedra, gelo)
	std::array<u32, 256> veil {}; // cor pronta (ABGR) dos índices translúcidos: sombra e brilho; 0 = opaco
	Bytes pix;
};
bool decodeRle(const Bytes &d, Sheet &out);
/// Os retratos têm restos da cor-chave (magenta) na borda: apaga até dois pixels dela.
void trimFringe(Sheet &s);

enum Anim : u8 { kStand, kWalk, kFight, kDie, kAmbient, kBuild, kConvert, kSpell, kIcon, kAnims };

struct AnimInfo {
	bool present = false;
	int frames = 0, hotX = 0, hotY = 0, fw = 0, fh = 0;
	int ringX = 0, ringY = 0, ringW = 0, ringH = 0; // elipse de seleção
	int strike = 0;                                // quadro do golpe
};
using AnimSet = std::array<AnimInfo, kAnims>;
bool decodeAni(const Bytes &d, AnimSet &out);
/// Nome da folha de cada animação, sem extensão: "AHKX", "AHKXw", ...
std::string sheetName(Code c, Anim a);
/// A linha de uma folha de projétil para quem voa em (dx, dy), com y para baixo.
int missileRow(float dx, float dy, int rows);

/// Imagem RGBA. Os BMPs do jogo usam magenta puro como transparência.
struct Image {
	int w = 0, h = 0;
	Bytes rgba;
	explicit operator bool() const { return w > 0; }
};
Image decodeImage(const Bytes &d, bool key = true);
