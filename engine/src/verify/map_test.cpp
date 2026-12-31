// Confere o que o editor de mapas grava e pinta. Uso: map_test <pasta do jogo> [repetições]
#include "data/terrain.h"
#include "sim/world.h"

#include <chrono>

namespace {
int bad = 0;
void check(bool ok, const std::string &what)
{
	if (!ok) bad++, printf("ERRO  %s\n", what.c_str());
}
bool same(const std::vector<MapObject> &a, const std::vector<MapObject> &b)
{
	return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const MapObject &x, const MapObject &y) { return x.code == y.code && x.cx == y.cx && x.cy == y.cy && x.side == y.side && x.name == y.name; });
}
bool same(const std::vector<MapTrigger> &a, const std::vector<MapTrigger> &b)
{
	return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const MapTrigger &x, const MapTrigger &y) {
		bool ok = x.side == y.side && x.cond == y.cond && x.amount == y.amount && x.radius == y.radius && x.arg == y.arg && x.code == y.code && x.needs == y.needs && x.repeat == y.repeat && x.every == y.every && x.x == y.x && x.y == y.y;
		for (size_t i = 0; i < 4; i++) {
			const MapEffect &e = x.effects[i], &f = y.effects[i];
			ok &= e.on == f.on && e.who == f.who && e.side == f.side && e.type == f.type && e.p1 == f.p1 && e.p2 == f.p2 && e.p3 == f.p3 && e.code == f.code && e.text == f.text && e.x == f.x && e.y == f.y;
		}
		return ok;
	});
}
std::array<char, 4> around(const Scenario &m, const std::string &c, int t)
{
	const int W = m.tilesW + 1, at = t / m.tilesW * W + t % m.tilesW;
	return { c[size_t(at)], c[size_t(at + 1)], c[size_t(at + W)], c[size_t(at + W + 1)] };
}
} // namespace

int main(int argc, char **argv)
{
	Vfs vfs;
	Rules rules;
	if (argc < 2 || !vfs.open(argv[1]) || !rules.load(vfs)) return printf("dados: %s\n", vfs.error.c_str()), 1;
	const int times = argc > 2 ? atoi(argv[2]) : 400;
	Pieces pieces(vfs);
	const Terrain land(pieces);
	Terrain reader(pieces);
	Rng rng;
	rng.seed(7);

	// Ida e volta: o mapa do jogo gravado por nós abre igual.
	int maps = 0, agree = 0, tiles = 0;
	std::map<std::string, int> odd;
	for (const std::string &f : vfs.withSuffix(".SCN")) {
		Scenario a, b;
		if (!loadScenario(vfs, f, a)) continue;
		check(readScenario(vfs, f, saveScenario(a), b), f + ": reabrir");
		bool ok = a.name == b.name && a.players == b.players && a.w == b.w && a.h == b.h && a.cells == b.cells && a.minimap == b.minimap && a.tiles.size() == b.tiles.size();
		for (size_t i = 0; ok && i < a.tiles.size(); i++) ok = a.tiles[i].code == b.tiles[i].code && a.tiles[i].qx == b.tiles[i].qx && a.tiles[i].qy == b.tiles[i].qy;
		for (size_t i = 0; ok && i < 6; i++) ok = a.starts[i].active == b.starts[i].active && (!a.starts[i].active || (a.starts[i].cx == b.starts[i].cx && a.starts[i].cy == b.starts[i].cy && a.starts[i].race == b.starts[i].race && a.starts[i].team == b.starts[i].team));
		ok = ok && same(a.features, b.features) && same(a.buildings, b.buildings) && same(a.armies, b.armies) && same(a.chests, b.chests) && same(a.effects, b.effects) && same(a.triggers, b.triggers);
		check(ok, f + ": ida e volta");
		maps++;
		// Os cantos que tiramos das peças têm de concordar entre peças vizinhas.
		const std::string c = reader.read(a);
		for (int t = 0; t < a.tilesW * a.tilesH; t++) {
			const bool fits = reader.cornersOf(a.tiles[size_t(t)]) == around(a, c, t);
			tiles++, agree += fits;
			if (!fits) odd[a.tiles[size_t(t)].code.str().substr(0, 3)]++;
		}
	}
	printf("mapas %d, pecas que concordam com as vizinhas %d de %d\n", maps, agree, tiles);
	std::vector<std::pair<int, std::string>> most;
	for (auto &[k, n] : odd) most.emplace_back(-n, k);
	std::sort(most.begin(), most.end());
	for (size_t i = 0; i < most.size() && i < 8; i++) printf("  %s %d\n", most[i].second.c_str(), -most[i].first);

	// Pintar ao acaso: toda peça trocada existe e encaixa.
	int left = 0, painted = 0;
	double slow = 0;
	for (const char *from : { "", "BRIDGES.SCN", "VOLCANIC PIT.SCN", "WINTER WONDERLAND.SCN", "THE HILL.SCN" }) {
		Scenario m;
		std::string c;
		if (*from) loadScenario(vfs, from, m), c = reader.read(m);
		else land.fill(m, c, 128, 'G', rng);
		for (int n = 0; n < times; n++) {
			const int W = m.tilesW + 1, H = m.tilesH + 1, x = rng.range(0, W - 1), y = rng.range(0, H - 1), size = rng.range(0, 3);
			std::vector<int> spots, changed;
			for (int dy = 0; dy <= size; dy++)
				for (int dx = 0; dx <= size; dx++)
					if (x + dx < W && y + dy < H) spots.push_back((y + dy) * W + x + dx);
			const char type = kGrounds[size_t(rng.range(0, int(kGrounds.size()) - 1))];
			const auto t0 = std::chrono::steady_clock::now();
			land.paint(m, c, spots, type, rng, changed);
			slow = std::max(slow, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
			for (int s : spots) check(c[size_t(s)] == type, "o canto pintado ficou com o terreno pedido");
			for (int t : changed) {
				painted++;
				const auto now = around(m, c, t);
				if (!Terrain::joins(now)) {
					left++;
					continue;
				}
				const MapTile &p = m.tiles[size_t(t)];
				check(vfs.has(p.code.str() + ".TER") && vfs.has(p.code.str() + ".BMP"), "existe a peca " + p.code.str());
				check(reader.cornersOf(p) == now, "a peca " + p.code.str() + " tem os cantos pintados");
			}
		}
	}
	printf("pinceladas: %d pecas trocadas, %d sem encaixe, a mais lenta %.1f ms\n", painted, left, slow);
	check(left * 200 <= painted, "quase todas encaixam");

	// Estradas e muretas: quem aponta para o vizinho é apontado por ele.
	for (char kind : { 'R', 'B' }) {
		Scenario m;
		std::string c;
		land.fill(m, c, 128, 'G', rng);
		std::vector<int> changed;
		for (int n = 0; n < times; n++) {
			int x = rng.range(0, 12), y = rng.range(0, 12), from = -1;
			for (int k = 0; k < 9; k++) {
				const int at = y * m.tilesW + x;
				check(land.path(m, c, at, from, kind, rng, changed), "a estrada passa na grama");
				from = at;
				(rng.chance(50) ? x : y) += rng.chance(50) ? 1 : -1;
				x = std::clamp(x, 0, 12), y = std::clamp(y, 0, 12);
				if (y * m.tilesW + x == from) break;
			}
			if (n % 5 == 0) land.clear(m, c, rng.range(0, 168), rng, changed);
		}
		for (const MapTile &t : m.tiles) check(vfs.has(t.code.str() + ".TER"), std::string("existe a peca ") + t.code.str());
	}

	// Um arquivo estragado (ou feito para estragar) não derruba o motor.
	Scenario whole;
	loadScenario(vfs, "BRIDGES.SCN", whole);
	whole.triggers.resize(2);
	whole.triggers[1].cond = trig::cUnitAt, whole.triggers[1].effects[0].on = true;
	const Bytes good = saveScenario(whole);
	int opened = 0;
	for (int n = 0; n < times / 4; n++) {
		Bytes d = good;
		for (int k = rng.range(1, 60); k > 0; k--) d[size_t(rng.range(0, int(d.size()) - 1))] = u8(rng.range(0, 255));
		if (rng.chance(20)) d.resize(size_t(rng.range(0, int(d.size()))));
		Scenario m;
		if (!readScenario(vfs, "@X.SCN", d, m)) continue;
		opened++;
		packSides(m);
		World w;
		GameSetup g;
		g.scripted = rng.chance(50);
		for (size_t i = 0; i < 3; i++) g.players[i].ctl = Ctl::Ai, g.players[i].team = int(i), g.players[i].race = int(i);
		if (w.start(rules, m, g))
			for (int k = 0; k < 200; k++) w.tick(), w.events.clear();
	}
	printf("arquivos estragados: %d abriram e jogaram\n", opened);
	puts(bad ? "FALHOU" : "tudo certo");
	return bad != 0;
}
