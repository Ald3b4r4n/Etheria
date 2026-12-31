// Desenha uma partida sem janela e grava a imagem: para conferir a tela sem abrir o jogo.
#include "game/game.h"
#include "game/gametext.h"
#include "game/lang.h"
#include "game/match.h"

#include <chrono>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "stb/stb_image_write.h"
#define SDL_MAIN_HANDLED
#include <SDL.h>

int main(int argc, char **argv)
{
	SDL_SetMainReady();
	SDL_Init(SDL_INIT_VIDEO);
	Ini a;
	for (int i = 1; i < argc; i++) {
		std::string s = argv[i];
		size_t e = s.find('=');
		if (e != std::string::npos) a.set(s.substr(0, e), s.substr(e + 1));
	}
	const std::string data = a.str("data", "original_game/game"), user = a.str("user", "_local/user"), out = a.str("out", "_local/shot.png");
	if (std::string f = a.str("match"); !f.empty()) { // uma partida escrita pelo aplicativo
		Ini m;
		if (!m.load(f)) return puts("match"), 1;
		for (auto &[k, v] : m.kv) a.set(k, v);
	}
	Vfs vfs;
	Rules rules;
	if (!openData(vfs, data, user) || !rules.load(vfs)) return printf("dados: %s %s\n", vfs.error.c_str(), rules.error.c_str()), 1;
	Renderer r;
	Text t;
	Audio audio;
	Settings set;
	set.load(a);
	localize(rules);
	if (!r.init(nullptr, a.num("w", 1920), a.num("h", 1080), false)) return printf("video: %s\n", r.error.c_str()), 1;
	if (!t.init(r)) return puts("texto"), 1;
	printf("placa: %s\n", r.deviceName.c_str());
	Ini hero;
	hero.set("name", "Aldebaran");
	hero.set("points", 3);
	MatchConfig m = readMatch(a, hero);
	if (m.map.empty()) m.map = "THE HILL.SCN";
	if (a.str("p0.ctl").empty() && m.load.empty()) {
		std::string all = a.str("races", "HODU");
		for (size_t i = 0; i < all.size() && i < 8; i++) {
			PlayerSetup &p = m.setup.players[i];
			p.ctl = i == 0 && !a.num("ai", 0) ? Ctl::Human : Ctl::Ai;
			p.race = raceOf(all[i]), p.team = int(i), p.color = int(i), p.level = 2, p.name = raceTitle(races()[size_t(p.race)].letter, races()[size_t(p.race)].name);
			if (i == 0) p.hero.name = "Aldebaran", p.hero.points = 3;
		}
	}
	Game g(vfs, rules, r, t, audio, set, user);
	auto clock = [] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
	double t0 = clock();
	if (m.load.empty() ? !g.startMatch(m) : !g.loadSlot(m.load)) return puts("mapa"), 1;
	g.demo = a.num("demo", 0), g.portrait = m.portrait;
	double t1 = clock();
	g.preload([](float) {});
	double t2 = clock();
	printf("mapa %.0f ms, arte %.0f ms, %.1f MB na placa, %d paletas\n", t1 - t0, t2 - t1, double(r.textureBytes()) / 1048576, r.paletteRows());
	auto shoot = [&](const std::string &file) {
		r.capture([&](const Bytes &px, int w, int h) { stbi_write_png(file.c_str(), w, h, 4, px.data(), w * 4); });
		g.frame(0.0001);
	};
	World &w = g.world;
	if (a.num("rich", 0)) {
		Cmd c;
		c.type = CmdType::Cheat, c.arg = chResources, w.command(c);
		c.arg = chFreeCost, c.x = 1, w.command(c);
	}
	for (std::string s : split(a.str("spawn"), ",")) { // CODIGOxN, ou CODIGOxN:dx:dy para escolher o lugar
		Cmd c;
		int n = 1, dx = a.num("sx", 4), dy = a.num("sy", 3);
		sscanf(s.c_str() + 4, "x%d:%d:%d", &n, &dx, &dy);
		c.type = CmdType::Cheat, c.arg = chSpawn, c.code = Code(s.substr(0, 4)), c.x = w.players[0].startX + dx, c.y = w.players[0].startY + dy, c.order.arg = u8(n);
		w.command(c);
	}
	if (a.num("reveal", 0)) {
		Cmd c;
		c.type = CmdType::Cheat, c.arg = chReveal, w.command(c);
	}
	for (int i = 0; i < a.num("ticks", 40); i++) w.tick();
	int fightX = -1, fightY = -1;
	for (int i = 0, hits = 0; a.num("fight", 0) && i < 12000 && hits < a.num("fight", 0); i++) { // segue até uma briga grande
		w.events.clear(), w.tick();
		hits = 0;
		for (const Event &e : w.events) hits += e.type == Ev::Hit, fightX = e.type == Ev::Hit ? e.x : fightX, fightY = e.type == Ev::Hit ? e.y : fightY;
	}
	for (int i : w.alive) { // construções feridas e tropas em chamas
		Ent &e = w.ents[size_t(i)];
		if (int k = a.num("hurt", 0); k && e.kind == Kind::Building) e.hp = std::max(1, e.maxHp * k / 100);
		if (a.num("burn", 0) && e.kind == Kind::Unit) e.until[stBurning] = w.now + 100000;
	}
	std::vector<EntId> pick;
	std::string sel = a.str("sel");
	for (int i : w.alive) {
		const Ent &e = w.ents[size_t(i)];
		if (e.owner != 0 || e.hidden) continue;
		bool unit = e.kind == Kind::Unit;
		if ((sel == "builder" && unit && (w.unit(e).abilities & kBuilder)) || (sel == "hero" && e.hero) || (sel == "all" && unit) || (sel == "keep" && !unit && w.build(e).keep) || (sel.size() == 4 && w.codeOf(e) == Code(sel))) pick.push_back(e.id);
	}
	if (sel == "keep" || sel == "hero") pick.resize(std::min<size_t>(1, pick.size()));
	g.select(pick);
	if (a.num("queue", 0) && !pick.empty())
		for (const ProductItem &it : w.menuOf(*w.get(pick[0]))) {
			Cmd c;
			c.type = CmdType::Produce, c.ids = { pick[0] }, c.code = it.code;
			w.command(c), w.command(c);
		}
	if (a.num("cx", -1) >= 0) g.centerOn(float(a.num("cx") * kCellW), float(a.num("cy") * kCellH));
	if (fightX >= 0) g.centerOn(float(fightX) / 256, float(fightY) / 256);
	for (int i = 0; i < a.num("settle", 40); i++) g.frame(0.05), SDL_Delay(4); // névoa e folhas que faltam
	for (std::string s : split(a.str("keys"), ",")) {
		SDL_Event e {};
		e.type = SDL_KEYDOWN, e.key.keysym.sym = s == "esc" ? SDLK_ESCAPE : s == "sp" ? SDLK_SPACE : s[0];
		g.event(e), g.frame(0.2);
	}
	if (a.num("mx", -1) >= 0) {
		SDL_Event e {};
		e.type = SDL_MOUSEMOTION, e.motion.x = a.num("mx"), e.motion.y = a.num("my");
		g.event(e);
	}
	if (a.num("mode", 0)) g.hold(a.num("mode"), Code(a.str("item", "BABA")), a.num("turn", 0), a.num("from", -1) < 0 ? -1 : int(w.at(w.players[0].startX, w.players[0].startY)) + a.num("from"));
	g.openPanel(a.num("panel", 0));
	for (int i = 0; i < 12; i++) g.frame(0.02), SDL_Delay(5);
	for (const std::string &s : split(a.str("click"), ",")) { // toques do mouse, "x:y", com o botão direito, "!x:y", arrastando, "x:y>x:y", e a roda, "+x:y" ou "-x:y"
		const bool wheel = s[0] == '+' || s[0] == '-', right = s[0] == '!';
		SDL_Event e {};
		e.type = SDL_MOUSEMOTION, e.motion.x = atoi(s.c_str() + (wheel || right)), e.motion.y = atoi(s.c_str() + s.find(':') + 1);
		g.event(e), g.frame(0.05);
		SDL_Event b {};
		if (wheel) b.type = SDL_MOUSEWHEEL, b.wheel.y = s[0] == '+' ? 1 : -1, g.event(b);
		else {
			b.button.button = right ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT, b.button.x = e.motion.x, b.button.y = e.motion.y;
			b.type = SDL_MOUSEBUTTONDOWN, g.event(b), g.frame(0.05);
			if (size_t to = s.find('>'); to != std::string::npos) {
				b.button.x = e.motion.x = atoi(s.c_str() + to + 1), b.button.y = e.motion.y = atoi(s.c_str() + s.find(':', to) + 1);
				g.event(e), g.frame(0.05);
			}
			b.type = SDL_MOUSEBUTTONUP, g.event(b);
		}
		g.frame(0.05);
	}
	double f0 = clock();
	for (int i = 0; i < 60; i++) g.frame(0.016);
	printf("quadro %.2f ms, %d chamadas, %d quads\n", (clock() - f0) / 60, r.drawCalls, r.quads);
	if (std::string list = a.str("fx"); !list.empty()) { // efeitos: "cast6:dx:dy,explode0:dx:dy|outra cena...", e em after= os instantes a fotografar
		const bool there = a.num("cx", -1) >= 0;
		const float cx = float((there ? a.num("cx") : w.players[0].startX) * kCellW + 16), cy = float((there ? a.num("cy") : w.players[0].startY) * kCellH + 12);
		int scene = 0;
		for (const std::string &one : split(list, "|")) {
		g.effects().clear(), w.shots.clear();
		for (const std::string &s : split(one, ",")) {
			char what[32] {};
			int n = 0;
			float dx = 0, dy = 0;
			sscanf(s.c_str(), "%31[a-z]%d:%f:%f", what, &n, &dx, &dy);
			const float x = cx + dx, y = cy + dy;
			const std::string k = what;
			Effects &f = g.effects();
			if (k == "cast") f.cast(n, x, y, (float(kSpellInfo[n].radius) + 0.5f) * kCellW);
			else if (k == "explode") f.explode(x, y, a.real("size", 44), Element(n));
			else if (k == "impact") f.impact(x, y, a.real("size", 20), Element(n));
			else if (k == "crit") f.crit(n, x, y);
			else if (k == "strike") f.strike(x, y, 44);
			else if (k == "collapse") f.collapse(x, y, float(n) * kCellW, float(n) * kCellH, n < 3);
			else if (k == "level") f.level(x, y);
			else if (k == "meteor") f.meteor(x, y, 46, 0);
			else if (k == "missile")
				for (int i = 0; i < 8; i++) {
					Shot sh;
					const float ang = float(i) * 0.785398f;
					sh.art = Code(n % 2 ? "EMF0" : "EMM0"), sh.type = n / 2, sh.speed = 1;
					sh.x = sh.px = i32((x + std::cos(ang) * 60) * 256), sh.y = sh.py = i32((y + std::sin(ang) * 60) * 256);
					sh.tx = sh.x + i32(std::cos(ang) * 60000), sh.ty = sh.y + i32(std::sin(ang) * 60000);
					w.shots.push_back(sh);
				}
		}
		double at = 0;
		int n = 0;
		for (const std::string &s : split(a.str("after", "0.2"), ",")) {
			const double from = clock();
			int frames = 0;
			for (const double to = atof(s.c_str()); at < to; at += 0.02) g.frame(0.02), frames++;
			if (frames) printf("cena %d ate %s s: %.2f ms por quadro, %d efeitos\n", scene, s.c_str(), (clock() - from) / frames, int(g.effects().size()));
			shoot(out.substr(0, out.size() - 4) + fmt("%02d-%d.png", scene, n++));
		}
		scene++;
		}
		r.shutdown();
		return 0;
	}
	shoot(out);
	if (a.num("keep", 0)) g.keep();
	if (std::string end = a.str("end"); !end.empty()) { // termina a partida e grava o result.ini
		Cmd c;
		c.type = CmdType::Cheat, c.arg = end == "win" ? chWin : chLose, g.issue(c);
		SDL_Event e {};
		e.type = SDL_KEYDOWN, e.key.keysym.sym = SDLK_ESCAPE; // passa as cenas; na tela do resultado não há mais o que passar
		for (int i = 0; i < 400 && !g.over(); i++) g.event(e), g.frame(0.05);
	}
	r.shutdown();
	return 0;
}
