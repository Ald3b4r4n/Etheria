// Todos os mapas da campanha, sem tela. Uso: camp_test <pasta do jogo> <minutos> [filtro] [parte/partes]
// Confere: abre, os gatilhos disparam, há caminho para a vitória, salvar e continuar dá o mesmo resultado.
#include "sim/world.h"
#include <chrono>

namespace {
int bad = 0;
void fail(const std::string &map, const std::string &what) { printf("FALHOU %s: %s\n", map.c_str(), what.c_str()), bad++; }

std::string attr(const std::string &tag, const std::string &name, const std::string &d = "")
{
	size_t p = 0;
	while ((p = tag.find(name + "=\"", p)) != std::string::npos) {
		if (p && isalnum(u8(tag[p - 1]))) {
			p++;
			continue;
		}
		p += name.size() + 2;
		return tag.substr(p, tag.find('"', p) - p);
	}
	return d;
}
std::vector<std::string> tags(const std::string &x, const std::string &name)
{
	std::vector<std::string> o;
	for (size_t p = 0; (p = x.find("<" + name, p)) != std::string::npos; p++)
		if (!isalnum(u8(x[p + 1 + name.size()]))) o.push_back(x.substr(p, x.find('>', p) - p));
	return o;
}
} // namespace

int main(int argc, char **argv)
{
	if (argc < 3) return 2;
	Vfs vfs;
	Rules rules;
	if (!vfs.open(argv[1]) || !rules.load(vfs)) return printf("dados\n"), 1;
	const std::string only = argc > 3 ? upper(argv[3]) : "";
	int part = 0, parts = 1;
	if (argc > 4) sscanf(argv[4], "%d/%d", &part, &parts);
	int n = 0, done = 0;
	std::vector<std::string> files = vfs.withSuffix(".MAP");
	std::sort(files.begin(), files.end());
	for (const std::string &f : files) {
		const std::string x = vfs.text(f);
		std::string file = tags(x, "Name").empty() ? "" : attr(tags(x, "Name")[0], "file");
		if (file.empty() || (!only.empty() && upper(f).find(only) == std::string::npos)) continue;
		if (n++ % parts != part) continue;
		const std::string battle = tags(x, "Battle").empty() ? "" : tags(x, "Battle")[0];
		if (lower(file) == "random") {
			RandomMap r;
			const std::string d = tags(x, "RandomData").empty() ? "" : tags(x, "RandomData")[0];
			r.size = atoi(attr(d, "size", "1").c_str()), r.terrain = atoi(attr(d, "terrain", "0").c_str()), r.temples = atoi(attr(d, "temples", "0").c_str());
			r.animals = atoi(attr(d, "animals", "0").c_str()), r.resources = atoi(attr(d, "resources", "1").c_str()), r.players = int(tags(x, "Side").size()), r.seed = u32(n * 7 + 1);
			file = r.file();
		} else file = upper(file) + ".SCN";
		Scenario map;
		if (!loadScenario(vfs, file, map)) {
			fail(f, "mapa ilegivel " + file);
			continue;
		}
		GameSetup g;
		g.scripted = true, g.seed = u32(n);
		g.castles = attr(battle, "level", "5") != "0";
		for (size_t i = 0; i < map.starts.size() && i < kMaxPlayers; i++) {
			const MapStart &s = map.starts[i];
			if (!s.active) continue;
			PlayerSetup &p = g.players[i];
			p.ctl = Ctl::Ai, p.race = s.race, p.team = s.team ? s.team : 100 + int(i), p.color = int(i), p.level = 1;
			p.noHero = s.noHero, p.resources = 250;
			int ai = s.ai;
			for (const std::string &t : tags(x, "Side")) {
				if (attr(t, "id") != std::to_string(i)) continue;
				if (std::string v = attr(t, "race"); !v.empty()) p.race = atoi(v.c_str());
				if (std::string v = attr(t, "team"); !v.empty()) p.team = atoi(v.c_str()) ? atoi(v.c_str()) : 100 + int(i);
				if (std::string v = attr(t, "ai"); !v.empty()) ai = atoi(v.c_str());
				if (std::string v = attr(t, "nohero"); !v.empty()) p.noHero = v == "1";
				for (const std::string &h : tags(x, "Hero"))
					if (attr(h, "id") == std::to_string(i)) p.noHero = false;
				if (attr(t, "noretinue") != "1") p.points = atoi(attr(battle, "points", "0").c_str());
			}
			if (i == 0) ai = 7;
			if (p.race < 0 || p.race > 15) p.race = int(i) * 5 % 16;
			p.mind = ai == 0 ? Mind::Still : !g.castles || ai == 7 ? Mind::March : Mind::Normal;
			if (i == 0 && g.castles) p.mind = Mind::Normal, p.level = 3;
		}
		World w;
		if (!w.start(rules, map, g)) {
			fail(f, "nao comecou");
			continue;
		}
		done++;
		// Caminho para a vitória: um gatilho de vitória do jogador, ou inimigos que contam.
		bool path = false;
		for (const MapTrigger &t : w.script.triggers)
			for (const MapEffect &e : t.effects) path |= e.on && e.type == 3;
		std::string sides;
		bool sleeper = false;
		for (int i = 0; i < kMaxPlayers; i++) {
			const Player &p = w.players[size_t(i)];
			if (p.ctl == Ctl::Closed) continue;
			int units = 0, houses = 0;
			for (int k : w.alive)
				if (const Ent &e = w.ents[size_t(k)]; e.owner == i) (e.kind == Kind::Unit ? units : houses)++;
			sides += fmt(" %d%c:%du%dp%s", i, races()[size_t(p.race)].letter, units, houses, p.asleep ? "*" : "");
			if (i && !w.allied(0, i)) p.asleep ? sleeper = true : path = path || true;
			if (i == 0 && !units) fail(f, "jogador sem ninguem");
		}
		int wild = 0;
		for (int k : w.alive) wild += w.ents[size_t(k)].owner == kWild;
		if (!path) fail(f, "sem caminho para a vitoria");
		if (sleeper && w.script.triggers.empty()) fail(f, "inimigo que nunca acorda");
		// Corre a partida: o computador joga por todos.
		int fired = 0, scenes = 0;
		Bytes mid;
		u32 sum = 0;
		const int total = secs(int(atof(argv[2]) * 60));
		auto run = [&](World &v) {
			v.tick();
			for (const Event &e : v.events)
				if (e.type == Ev::Scene) {
					const MapEffect &m = v.script.triggers[size_t(e.arg / 4)].effects[size_t(e.arg % 4)];
					if (&v == &w) {
						scenes++;
						if (!vfs.has(m.text) && lower(m.text) != "c_khazmines.nis") fail(f, "cena que nao existe " + m.text); // esta falta no próprio jogo
					}
					for (const std::string &t : tags(vfs.text(m.text), "Flag")) {
						Cmd c;
						c.type = CmdType::Flag, c.arg = atoi(attr(t, "id", "0").c_str());
						v.command(c);
					}
				}
		};
		int most = 0;
		for (int t = 0; t < total && w.winner < 0; t++) {
			run(w);
			if (t % secs(30) == 0) {
				std::array<int, kOwners> n {};
				for (int k : w.alive) most = std::max(most, n[w.ents[size_t(k)].owner] += w.ents[size_t(k)].kind == Kind::Unit && w.ents[size_t(k)].owner < kNeutral);
			}
			if (t == total / 2) w.save(mid), sum = w.checksum();
		}
		for (const auto &s : w.script.state) fired += s.times > 0;
		// Um gatilho de tempo mal lido enche o mapa de inimigos.
		for (size_t i = 0; i < w.script.triggers.size(); i++)
			if (const MapTrigger &t = w.script.triggers[i]; t.cond == trig::cTime && w.script.state[i].times > w.now / secs(t.every) + 1) fail(f, fmt("gatilho %d adiantado: %d vezes", int(i), int(w.script.state[i].times)));
		if (most > 110) fail(f, fmt("enxame: %d tropas de um lado", most));
		if (!mid.empty()) {
			World b;
			if (!b.load(rules, mid) || b.checksum() != sum) fail(f, "salvo diferente");
			else {
				while (b.now < w.now) run(b);
				if (b.checksum() != w.checksum()) fail(f, "continuar do salvo mudou o resultado");
			}
		}
		printf("%-26s %-22s %3dx%-3d%s %s gat %d/%zu cenas %d feras %d maior %d fim %d em %d s\n", f.c_str(), file.c_str(), map.w, map.h, g.castles ? "" : " sem castelo", sides.c_str(), fired, w.script.triggers.size(), scenes, wild, most, w.winner, w.now / kTicksPerSecond);
	}
	printf("%d mapas, %d falhas\n", done, bad);
	return bad != 0;
}
