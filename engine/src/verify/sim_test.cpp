// Partidas inteiras sem tela, IA contra IA. Uso: sim_test <pasta do jogo> <mapa> <minutos> [semente] [raças]
// Confere: ocupação coerente, mesma semente = mesmo resultado, salvar/carregar não muda nada.
#include "sim/world.h"
#include <chrono>

static int bad = 0;
static void check(bool ok, const char *what)
{
	if (ok) return;
	printf("FALHOU: %s\n", what);
	bad++;
}

static void invariants(const World &w)
{
	size_t ground = 0, air = 0;
	for (int i : w.alive) {
		const Ent &e = w.ents[size_t(i)];
		check(e.hp > 0 && e.hp <= e.maxHp, "vida fora da faixa");
		if (e.kind != Kind::Unit || e.hidden) continue;
		const auto &occ = w.unit(e).layer == 1 ? w.onAir : w.onGround;
		check(occ[w.at(e.cx, e.cy)] == e.id, "unidade sem a propria celula");
		(w.unit(e).layer == 1 ? air : ground)++;
	}
	check(ground == size_t(w.onGround.size() - size_t(std::count(w.onGround.begin(), w.onGround.end(), 0u))), "celulas de terra sobrando");
	check(air == size_t(w.onAir.size() - size_t(std::count(w.onAir.begin(), w.onAir.end(), 0u))), "celulas de ar sobrando");
}

int main(int argc, char **argv)
{
	if (argc < 4) return 2;
	Vfs vfs;
	Rules rules;
	if (!vfs.open(argv[1])) return printf("%s\n", vfs.error.c_str()), 1;
	if (!rules.load(vfs)) return printf("%s\n", rules.error.c_str()), 1;
	Scenario map;
	if (!loadScenario(vfs, argv[2], map)) return printf("mapa ilegivel\n"), 1;
	GameSetup g;
	g.seed = argc > 4 ? u32(atoi(argv[4])) : 1;
	std::string races = argc > 5 ? argv[5] : "HUOE";
	int n = 0;
	for (auto &s : map.starts) n += s.active;
	for (int i = 0; i < std::min(n, kMaxPlayers); i++) {
		auto &p = g.players[size_t(i)];
		p.ctl = Ctl::Ai, p.race = raceOf(races[size_t(i) % races.size()]), p.team = i, p.color = i, p.level = 2;
	}
	World w;
	if (!w.start(rules, map, g)) return printf("nao comecou\n"), 1;
	printf("%s: %dx%d, %d jogadores, livres %.0f%%\n", map.name.c_str(), map.w, map.h, n, 100.0 * double(std::count(map.cells.begin(), map.cells.end(), u8(kFree))) / double(map.cells.size()));
	int total = secs(atoi(argv[3]) * 60);
	std::map<int, int> ev;
	double worst = 0;
	auto t0 = std::chrono::steady_clock::now();
	Bytes mid;
	u32 midSum = 0;
	for (int t = 0; t < total && w.winner < 0; t++) {
		auto a = std::chrono::steady_clock::now();
		w.tick();
		worst = std::max(worst, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count());
		for (auto &e : w.events) ev[int(e.type)]++;
		if (t % 100 == 0) invariants(w);
		if (t == total / 2) w.save(mid), midSum = w.checksum();
		if (t % secs(300) == secs(300) - 1) {
			printf("%2d min:", (t + 1) / secs(60));
			for (int i = 0; i < n; i++) {
				auto &p = w.players[size_t(i)];
				int b = 0, m = 0;
				for (int k : w.alive)
					if (auto &e = w.ents[size_t(k)]; e.owner == i && e.kind == Kind::Building) (w.build(e).mine >= 0 ? m : b)++;
				printf("  %c%s k%d b%d m%d u%d/%d $%d/%d/%d/%d %d-%d", races[size_t(i) % races.size()], p.defeated ? "X" : "", p.keepLevel + 1, b, m, p.armies, p.limit, p.res[0], p.res[1], p.res[2], p.res[3], p.kills, p.lost);
			}
			printf("\n");
		}
	}
	double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
	printf("fim em %.1f min, vencedor %d, %.3f ms por passo (pior %.1f), %zu entidades\n", w.now / double(secs(60)), w.winner, ms / w.now, worst, w.alive.size());
	static const char *names[] = { "ataque", "tiro", "acerto", "critico", "morte", "obra", "pronta", "obra perdida", "unidade", "pesquisa", "melhoria", "conversao", "nivel", "magia" };
	for (auto &[k, c] : ev)
		if (k < 14) printf("%s %d, ", names[k], c);
	printf("\n");
	if (!mid.empty()) {
		World b;
		check(b.load(rules, mid), "carregar");
		check(b.checksum() == midSum, "carregado igual ao salvo");
		while (b.now < w.now) b.tick();
		check(b.checksum() == w.checksum(), "continuar do salvo da o mesmo resultado");
		Bytes cut(mid.begin(), mid.begin() + long(mid.size() / 2));
		World c;
		check(!c.load(rules, cut), "recusa salvo cortado");
	}
	printf(bad ? "%d FALHAS\n" : "ok\n", bad);
	return bad != 0;
}
