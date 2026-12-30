// Lê a configuração da partida (match.ini) e o herói do jogador (hero.ini).
#pragma once
#include "sim/world.h"

struct MatchConfig {
	std::string map, load;
	GameSetup setup;
	int me = 0;
};
MatchConfig readMatch(const Ini &match, const Ini &hero);
/// Abre a pasta do jogo mais os mods de <user>/mods.
bool openData(Vfs &vfs, const std::string &data, const std::string &user);
/// Escreve em `out` o que o aplicativo mostra antes da partida: mapas, raças e imagens.
bool exportCatalog(const std::string &data, const std::string &user, const std::string &out, std::string &error);
