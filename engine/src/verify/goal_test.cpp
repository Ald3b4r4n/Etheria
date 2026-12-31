// Joga sozinho as batalhas avulsas que o aplicativo grava, uma por condição de vitória, e confere que terminam.
// Uso: goal_test <pasta do jogo> <minutos> <match.ini>...
#include "data/scenario.h"
#include "game/match.h"

int main(int argc, char **argv)
{
	if (argc < 4) return 2;
	Vfs vfs;
	Rules rules;
	if (!vfs.open(argv[1])) return printf("%s\n", vfs.error.c_str()), 1;
	if (!rules.load(vfs)) return printf("%s\n", rules.error.c_str()), 1;
	int bad = 0;
	for (int a = 3; a < argc; a++) {
		Ini match, own;
		match.load(argv[a]);
		MatchConfig c = readMatch(match, own);
		for (auto &p : c.setup.players)
			if (p.ctl == Ctl::Human) p.ctl = Ctl::Ai, p.level = 3;
		Scenario map;
		World w;
		if (!loadScenario(vfs, c.map, map) || !w.start(rules, map, c.setup)) {
			printf("FALHOU %s: %s nao comecou\n", argv[a], c.map.c_str()), bad++;
			continue;
		}
		const std::string name = std::string(argv[a]).substr(std::string(argv[a]).find_last_of("/\\") + 1);
		printf("%-26s %-34s", name.c_str(), c.map.c_str());
		for (int i = 0; i < kMaxPlayers; i++)
			if (const Player &p = w.players[size_t(i)]; p.ctl != Ctl::Closed) printf(" t%d:k%d,%d", p.team, p.keepLevel + 1, p.armies);
		const int total = secs(atoi(argv[2]) * 60);
		while (w.now < total && w.winner < 0) w.tick();
		printf("  fim %.1f min, vencedor %d;", w.now / double(secs(60)), w.winner);
		for (int i = 0; i < kMaxPlayers; i++)
			if (const Player &p = w.players[size_t(i)]; p.ctl != Ctl::Closed) printf(" %sk%d,%d,%d-%d", p.defeated ? "X" : "", p.keepLevel + 1, p.armies, p.kills, p.lost);
		printf("\n");
	}
	printf(bad ? "%d falhas\n" : "ok\n", bad);
	return bad != 0;
}
