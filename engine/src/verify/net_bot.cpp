// O motor sem tela numa partida em rede: segue a sala como o jogo e sorteia ordens. Quem o usa é o teste da sala
// (core/src/test, com -Petheria.bot). Uso: net_bot <pasta do jogo> <match.ini> <segundos> <semente> [turno em que erra a conta] [pasta do jogador]
// Escreve "turno soma" de tempos em tempos: em todos os aparelhos têm de ser iguais.
#include "game/match.h"
#include "net/online.h"
#include "net/wire.h"
#include "verify/bot.h"
#define SDL_MAIN_HANDLED
#include <SDL.h>

int main(int argc, char **argv)
{
	if (argc < 5) return 2;
	setvbuf(stdout, nullptr, _IONBF, 0);
	Vfs vfs;
	Rules rules;
	Ini m;
	if (!openData(vfs, argv[1], argc > 6 ? argv[6] : "") || !rules.load(vfs) || !m.load(argv[2])) return printf("dados\n"), 1;
	const MatchConfig c = readMatch(m, Ini());
	Scenario map;
	World w;
	Online net;
	if (!net.open(c.port, c.token)) return printf("sem sala\n"), 1;
	if (!loadScenario(vfs, c.map, map) || !w.start(rules, map, setupOn(map, c))) return printf("mapa\n"), 1;
	net.ready(w.checksum());
	printf("pronto %08x\n", w.checksum());
	Rng dice;
	dice.seed(u32(atoi(argv[4])));
	const u32 spoil = argc > 5 ? u32(atoi(argv[5])) : 0;
	const u32 end = SDL_GetTicks() + u32(atoi(argv[3])) * 1000;
	u32 turn = 0, next = 0;
	const auto copy = [&] {
		Bytes b;
		w.save(b);
		net.state(turn, b), net.asked = false;
		printf("copia %u\n", turn);
	};
	while (SDL_GetTicks() < end && !net.alone) {
		net.poll();
		if (net.fresh) {
			World o;
			if (!o.load(rules, net.fresh->second) || !o.sound()) return printf("copia ruim\n"), 1;
			w = std::move(o), turn = net.fresh->first;
			net.fresh.reset();
			printf("carregou %u\n", turn);
		}
		if (net.asked) copy();
		for (int burst = net.turns.size() > 4 ? 40 : 1; burst > 0 && !net.turns.empty(); burst--) {
			Online::Turn t = std::move(net.turns.front());
			net.turns.pop_front();
			turn = t.n;
			for (Cmd &o : t.orders)
				if (o.type == CmdType::Seat || wire::fair(w, o)) w.command(o);
			w.events.clear();
			for (int i = 0; i < kTurnTicks; i++) w.tick();
			if (turn == spoil) w.players[0].res[0] += 100;
			if (turn % kProofTurns == 0) net.done(turn, w.checksum());
			if (turn % 20 == 0) printf("%u %08x\n", turn, w.checksum());
		}
		if (net.started && turn && SDL_GetTicks() > next) next = SDL_GetTicks() + 150, net.order(randomOrder(w, c.me, dice));
		SDL_Delay(10);
	}
	printf("fim %u%s\n", turn, net.alone ? " sozinho" : "");
	net.leave();
	return 0;
}
