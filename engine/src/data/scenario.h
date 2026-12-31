// Mapas de escaramuça (.SCN) com terreno (.TER) e decorações (.FEA) já resolvidos.
#pragma once
#include "data/rules.h"

constexpr int kNoSide = 6; // lado das feras e das construções sem dono
struct MapObject {
	Code code;
	int cx = 0, cy = 0; // célula da âncora: meio da linha de cima da base
	int side = kNoSide;
	std::string name; // só dos efeitos: "Volcano2"
	bool operator==(const MapObject &) const = default;
};
struct MapTile {
	Code code;
	u8 qx = 0, qy = 0; // quadrante, nos terrenos de 640x480
	bool operator==(const MapTile &) const = default;
};
struct MapStart {
	bool active = false;
	int race = 0, cx = 0, cy = 0;
	int team = 0, resources = 2, ai = 2; // o que o cenário manda para o lado
	bool noHero = false, noRetinue = false;
	bool operator==(const MapStart &) const = default;
};
/// Gatilho do cenário (bloco EVSH, docs/FORMATOS.md): uma condição e até quatro efeitos.
struct MapEffect {
	bool on = false;
	i16 who = 0, side = 0, type = 0, p1 = 0, p2 = 0;
	i32 p3 = 0;
	Code code;
	std::string text;
	i16 x = 0, y = 0;
	bool operator==(const MapEffect &) const = default;
};
struct MapTrigger {
	i16 side = 0, cond = 0, amount = 0, radius = 0;
	i32 arg = 0;
	Code code;
	u16 needs = 0, repeat = 1; // marcas exigidas; repetições (0 = sem fim)
	u16 every = 1;             // condição de tempo: segundos entre uma vez e outra
	i16 x = 0, y = 0;
	std::array<MapEffect, 4> effects;
	bool operator==(const MapTrigger &) const = default;
};
/// Números das condições e dos efeitos nos arquivos de cenário (só os que a campanha e o editor usam).
namespace trig {
enum Cond { cTime, cUnitAt, cHeroAt, cBuild, cMake, cKillUnit, cKillUnitOf, cItem, cRaze, cRazeOf,
	cPickUnits = 24, cPickBuilding, cConverting, cConverted, cDialog = 32, // do tutorial
	cSideOut = 33, cCounter, cHeroDead };
enum Effect { eDamage = 0, eFlag = 2, eWin, eLose, eUnits, eBlast, eSound, eRain = 15, eDay = 17, eNamed = 20, eTell, eTellFlag, eArrow, eReveal = 25, eScene, eClock, eTellPanel = 29,
	eCounterOn = 31, eCounterSet = 33, eCounterAdd };
/// O campo `arg` da condição guarda um lado?
inline bool argIsSide(int cond) { return cond == cKillUnitOf || cond == cRazeOf || cond == cSideOut; }
} // namespace trig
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

/// As peças do terreno e dos enfeites, lidas uma vez só.
class Pieces {
public:
	struct Ground {
		Bytes ter;
		bool large = false; // 640x480: quatro quadrantes
	};
	explicit Pieces(const Vfs &v) : vfs(v) {}
	const Ground &ground(Code c);
	const Bytes &feature(Code c);
	/// O tipo do chão na célula (x, y) da peça, de 0 a 9; -1 se a peça não existe.
	int kind(const MapTile &t, int x, int y);
	const Vfs &vfs;

private:
	std::unordered_map<Code, Ground> grounds_;
	std::unordered_map<Code, Bytes> features_;
};
/// O que é livre, água e pedra em cada célula, a partir do terreno e das decorações.
void buildCells(Pieces &p, Scenario &o);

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
/// Lê o mapa inteiro. Os do jogador ("@...") já vêm com os lados em ordem (packSides).
bool loadScenario(const Vfs &vfs, const std::string &file, Scenario &out);
bool readScenario(const Vfs &vfs, const std::string &file, const Bytes &d, Scenario &out);
/// Os lados em ordem, sem buracos, e tudo que fala deles junto: o lado de um lugar da partida é o mesmo do mapa.
void packSides(Scenario &m);
/// O mapa conta com lados certos: tem acontecimentos, ou construções e tropas com dono. Nos outros, a partida sorteia os lugares.
bool fixedSides(const Scenario &m);
/// Os dois guardam o mesmo mapa; o que se tira do terreno (as células e o minimapa) não conta.
bool sameMap(const Scenario &a, const Scenario &b);
/// O mapa no formato do jogo (docs/FORMATOS.md). O nome fica em Latin-1, com até 31 letras.
Bytes saveScenario(const Scenario &m);
/// Coluna da esquerda da base de um objeto de largura w ancorado em cx.
inline int baseLeft(int cx, int w) { return cx - (w - 1) / 2; }
