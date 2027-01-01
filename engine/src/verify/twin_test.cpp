// A mesma partida em dois compiladores tem de dar os mesmos números: é o que segura o jogo em rede entre
// Windows e Android. Uso: twin_test <pasta do jogo> <minutos> <mapa>... e comparar as saídas dos dois.
// Os dois primeiros lados recebem ordens sorteadas, que passam pelos bytes da rede; os outros são da máquina.
// No meio, a partida é salva e carregada, como na volta de quem caiu: a soma não pode mudar.
#include "net/wire.h"
#include "verify/bot.h"

int main(int argc, char **argv)
{
	if (argc < 4) return 2;
	Vfs vfs;
	Rules rules;
	if (!vfs.open(argv[1]) || !rules.load(vfs)) return printf("dados\n"), 1;
	int bad = 0;
	for (int a = 3; a < argc; a++) {
		Scenario map;
		if (!loadScenario(vfs, argv[a], map)) return printf("mapa ilegivel: %s\n", argv[a]), 1;
		GameSetup g;
		g.seed = 77 + u32(a), g.wild = true, g.options.weather = true;
		if (a % 3 == 1) g.goal = Goal::Flags;
		const std::string races = a % 2 ? "HUOEDWKA" : "XVPRLGMFB";
		int n = 0;
		for (auto &s : map.starts) n += s.active;
		for (int i = 0; i < std::min(n, kMaxPlayers); i++) {
			auto &p = g.players[size_t(i)];
			p.ctl = i < 2 ? Ctl::Human : Ctl::Ai, p.race = raceOf(races[size_t(i) % races.size()]), p.team = i, p.color = i, p.level = 2 + i % 4, p.points = 20;
			p.hero.level = 5 + 9 * i, p.hero.omni = i == 1;
		}
		World w;
		if (!w.start(rules, map, g)) return printf("nao comecou\n"), 1;
		printf("%s inicio %08x\n", argv[a], w.checksum());
		Rng dice;
		dice.seed(g.seed * 31);
		int sent = 0, refused = 0, moved = 0;
		const int total = secs(atoi(argv[2]) * 60);
		for (int t = 1; t <= total && w.winner < 0; t++) {
			if (t % secs(10) == 0) // um baú ao lado de cada herói, para as ordens terem o que trocar
				for (int who = 0; who < 2; who++)
					if (const Ent *h = w.get(w.players[size_t(who)].hero)) w.chests.push_back({ i16(h->cx + 1), h->cy, { i16(dice.range(1, 40)), i16(dice.range(1, 40)) } });
			if (t % 6 == 0)
				for (int who = 0; who < 2; who++) {
					if (w.players[size_t(who)].defeated) continue;
					const Cmd c = randomOrder(w, who, dice);
					Bytes b;
					wire::put(b, c);
					Cmd back;
					if (!wire::get(b.data(), b.size(), back)) return printf("FALHA ordem ilegivel tipo %d\n", int(c.type)), 1;
					if (b.size() > 1 && wire::get(b.data(), b.size() - 1, back)) printf("FALHA ordem cortada aceita\n"), bad++;
					wire::get(b.data(), b.size(), back);
					back.player = u8(who);
					sent++;
					const auto was = w.chests;
					if (wire::fair(w, back)) w.command(back);
					else refused++;
					for (size_t i = 0; i < was.size() && i < w.chests.size(); i++) moved += was[i].items != w.chests[i].items;
				}
			w.tick();
			if (t == total / 2) {
				Bytes b;
				w.save(b);
				World o;
				if (!o.load(rules, b) || !o.sound() || o.checksum() != w.checksum()) printf("FALHA copia da partida\n"), bad++;
				w = std::move(o);
			}
			if (t == total / 3) { // o primeiro lado cai, a máquina assume, e ele volta mais tarde
				Cmd c;
				c.type = CmdType::Seat, c.arg = 1, w.command(c);
			}
			if (t == total * 2 / 3) {
				Cmd c;
				c.type = CmdType::Seat, c.arg = 0, w.command(c);
			}
			if (t % secs(15) == 0) printf("%s %d s %08x\n", argv[a], t / kTicksPerSecond, w.checksum());
		}
		printf("%s ordens %d, recusadas %d, baus mexidos %d, vencedor %d\n", argv[a], sent, refused, moved, w.winner);
	}
	return bad != 0;
}
