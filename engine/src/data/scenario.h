// Mapas de escaramuça (.SCN) com terreno (.TER) e decorações (.FEA) já resolvidos.
#pragma once
#include "data/rules.h"

constexpr int kNoSide = 6; // lado das feras e das construções sem dono
struct MapObject {
	Code code;
	int cx = 0, cy = 0; // célula da âncora: meio da linha de cima da base
	int side = kNoSide;
};
struct MapTile {
	Code code;
	u8 qx = 0, qy = 0; // quadrante, nos terrenos de 640x480
};
struct MapStart {
	bool active = false;
	int race = 0, cx = 0, cy = 0;
	int team = 0, resources = 2, ai = 2; // o que o cenário manda para o lado
	bool noHero = false, noRetinue = false;
};
/// Gatilho do cenário (bloco EVSH, docs/FORMATOS.md): uma condição e até quatro efeitos.
struct MapEffect {
	bool on = false;
	i16 who = 0, side = 0, type = 0, p1 = 0, p2 = 0;
	i32 p3 = 0;
	Code code;
	std::string text;
	i16 x = 0, y = 0;
};
struct MapTrigger {
	i16 side = 0, cond = 0, amount = 0, radius = 0;
	i32 arg = 0;
	Code code;
	u16 needs = 0, repeat = 1; // marcas exigidas; repetições (0 = sem fim)
	u16 every = 1;             // condição de tempo: segundos entre uma vez e outra
	i16 x = 0, y = 0;
	std::array<MapEffect, 4> effects;
};
enum CellKind : u8 { kFree, kWater, kRock };

struct Scenario {
	std::string file, name;
	int players = 0, w = 0, h = 0, tilesW = 0, tilesH = 0;
	std::vector<MapStart> starts;
	std::vector<MapTile> tiles;
	std::vector<MapObject> features, buildings, armies, chests;
	std::vector<MapObject> effects; // vulcões e outras animações do chão; o nome fica em code
	std::vector<u8> cells;    // CellKind do terreno mais as decorações
	std::vector<u8> minimap;  // 128x128 RGB
	std::vector<MapTrigger> triggers;
};

/// Mapa montado na hora com os blocos do RandomData.xcr. O nome do arquivo guarda a receita
/// ("random:tamanho,terreno,templos,feras,recursos,jogadores,semente" e, se houver, ",utilidades": santuários,
/// lojas e covis, de 0 a 3): a mesma receita dá o mesmo mapa.
struct RandomMap {
	int size = 1, terrain = 0, temples = 0, animals = 0, resources = 1, players = 2, extras = 0;
	u32 seed = 1;
	std::string file() const;
	static bool parse(const std::string &file, RandomMap &out);
};
bool buildRandomMap(const Vfs &vfs, const RandomMap &r, Scenario &out);

/// Lê o cabeçalho (nome, tamanho, jogadores, minimapa).
bool loadScenarioHeader(const Bytes &d, Scenario &out);
/// Lê o mapa inteiro.
bool loadScenario(const Vfs &vfs, const std::string &file, Scenario &out);
/// Coluna da esquerda da base de um objeto de largura w ancorado em cx.
inline int baseLeft(int cx, int w) { return cx - (w - 1) / 2; }
