// Lê a configuração da partida (match.ini) e o herói do jogador (hero.ini).
#pragma once
#include "sim/world.h"

/// Batalha da campanha: quem cuida da campanha é o aplicativo; aqui fica o que volta para ele.
struct Mission {
	std::string token; // devolvido no result.ini
	std::string slot;  // começo do nome dos jogos salvos desta batalha
	std::string title, text; // nome da batalha e arquivo com os objetivos
	bool on() const { return !token.empty(); }
};
struct MatchConfig {
	std::string map, load;
	GameSetup setup;
	Mission quest;
	int me = 0;
	int portrait = -1; // retrato escolhido entre os do jogo; -1 = o da raça
	bool guest = false; // herói só desta partida: o do jogador fica como está
	int prize = 0;      // experiência a mais para o herói na vitória
	bool trial = false; // experiência do editor de mapas: nada dela fica guardado
	int port = 0;       // partida em rede: onde o aplicativo espera, neste aparelho, e a senha da vez
	std::string token;
};
/// O herói como vai em hero.ini, match.ini e result.ini; now: ele em campo, se estiver.
void writeHero(Ini &i, const std::string &prefix, const HeroSetup &h, const Ent *now);
void readHero(const Ini &i, const std::string &prefix, HeroSetup &h);
Goal goalOf(const std::string &name);
MatchConfig readMatch(const Ini &match, const Ini &hero);
/// Como a partida começa neste mapa: nos de jogador com lados certos (fixedSides), cada um no seu lugar e com os acontecimentos dele.
GameSetup setupOn(const Scenario &map, const MatchConfig &m);
/// Abre a pasta do jogo mais os mods de <user>/mods.
bool openData(Vfs &vfs, const std::string &data, const std::string &user);
/// Escreve em `out` o que o aplicativo mostra antes da partida: mapas, raças, imagens e sons.
bool exportCatalog(const std::string &data, const std::string &user, const std::string &out, std::string &error);
