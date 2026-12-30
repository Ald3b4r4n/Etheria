// Mapas de escaramuça (.SCN) com terreno (.TER) e decorações (.FEA) já resolvidos.
#pragma once
#include "data/rules.h"

struct MapObject {
	Code code;
	int cx = 0, cy = 0; // célula da âncora: meio da linha de cima da base
	int side = 0;
};
struct MapTile {
	Code code;
	u8 qx = 0, qy = 0; // quadrante, nos terrenos de 640x480
};
struct MapStart {
	bool active = false;
	int race = 0, cx = 0, cy = 0;
};
enum CellKind : u8 { kFree, kWater, kRock };

struct Scenario {
	std::string file, name;
	int players = 0, w = 0, h = 0, tilesW = 0, tilesH = 0;
	std::vector<MapStart> starts;
	std::vector<MapTile> tiles;
	std::vector<MapObject> features, buildings, armies;
	std::vector<u8> cells;    // CellKind do terreno mais as decorações
	std::vector<u8> minimap;  // 128x128 RGB
};

/// Lê o cabeçalho (nome, tamanho, jogadores, minimapa).
bool loadScenarioHeader(const Bytes &d, Scenario &out);
/// Lê o mapa inteiro.
bool loadScenario(const Vfs &vfs, const std::string &file, Scenario &out);
/// Coluna da esquerda da base de um objeto de largura w ancorado em cx.
inline int baseLeft(int cx, int w) { return cx - (w - 1) / 2; }
