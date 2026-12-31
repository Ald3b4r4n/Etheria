// O pincel do editor de mapas: que peças do terreno encaixam entre os cantos pintados.
// Cada peça cobre 10x10 células, e o nome dela diz o que liga: "TGW3" é grama com água em parte dos cantos, "TGX0" é
// só grama, "TGR5" é grama com estrada e "TGB2" é grama com mureta.
#pragma once
#include "data/scenario.h"

/// Os terrenos que se pintam, pela letra deles no nome das peças.
constexpr std::string_view kGrounds = "GHDESAIJUKLMWYV";

class Terrain {
public:
	explicit Terrain(Pieces &p) : pieces_(p) {}
	/// O tipo de cada canto, (tilesW + 1) x (tilesH + 1), tirado das peças que estão no mapa.
	std::string read(const Scenario &m);
	/// Um mapa novo, todo do mesmo terreno.
	void fill(Scenario &m, std::string &corners, int cells, char type, Rng &rng) const;
	/// Pinta os cantos dados e acerta os vizinhos: entre dois terrenos que não se tocam entra o que os liga.
	/// As peças trocadas entram em `changed`.
	void paint(Scenario &m, std::string &corners, const std::vector<int> &spots, char type, Rng &rng, std::vector<int> &changed) const;
	/// Estrada (kind 'R') ou mureta ('B') na peça (x, y), ligada à peça de onde o traço vem (from, ou -1).
	bool path(Scenario &m, const std::string &corners, int at, int from, char kind, Rng &rng, std::vector<int> &changed) const;
	/// Tira a estrada ou a mureta da peça.
	bool clear(Scenario &m, const std::string &corners, int at, Rng &rng, std::vector<int> &changed) const;
	/// Os quatro cantos de uma peça: cima-esquerda, cima-direita, baixo-esquerda, baixo-direita.
	std::array<char, 4> cornersOf(const MapTile &t) const;
	/// Existe peça para estes cantos?
	static bool joins(const std::array<char, 4> &c);
	/// As peças com desenhos próprios (pontes, ruínas, montanhas), pelas três primeiras letras.
	static const std::vector<const char *> &sets();
	static std::string piece(char type, Rng &rng); // uma peça lisa
	Pieces &pieces() const { return pieces_; }

private:
	Pieces &pieces_;
};

/// O mapinha de 128x128, pela cor do chão. `tones` guarda a cor média de cada célula das peças já vistas.
struct GroundTones {
	std::unordered_map<Code, std::array<u32, 400>> seen;
	const std::array<u32, 400> &of(const Vfs &vfs, Code c);
};
void drawMinimap(Pieces &p, GroundTones &tones, Scenario &m);
