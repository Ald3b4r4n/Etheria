// Desenha uma partida sem janela e grava a imagem: para conferir a tela sem abrir o jogo.
#include "game/editor.h"
#include "game/game.h"
#include "game/gametext.h"
#include "game/lang.h"
#include "game/match.h"
#include "net/online.h"

#include <chrono>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "stb/stb_image_write.h"
#define SDL_MAIN_HANDLED
#include <SDL.h>

/// Joga o tutorial sozinho, fazendo o que cada instrução pede, até a instrução `until`. Devolve em quantas chegou.
static int playTutor(Game &g, int until, const std::function<void(int)> &told)
{
	using namespace trig;
	World &w = g.world;
	auto key = [&](SDL_Keycode k) {
		SDL_Event e {};
		e.type = SDL_KEYDOWN, e.key.keysym.sym = k;
		g.event(e), g.frame(0.02);
	};
	auto mine = [&](Code c, bool building, int most) {
		std::vector<EntId> out;
		for (int i : w.alive)
			if (const Ent &e = w.ents[size_t(i)]; e.owner == g.me && !e.hidden && (e.kind == Kind::Building) == building && (!c || w.codeOf(e) == c) && int(out.size()) < most) out.push_back(e.id);
		return out;
	};
	auto order = [&](const std::vector<EntId> &ids, Act act, EntId target, int x, int y) {
		Cmd c;
		c.ids = ids, c.order.act = act, c.order.target = target, c.order.x = i16(x), c.order.y = i16(y);
		g.issue(c);
	};
	std::vector<std::pair<std::string, size_t>> plan; // na ordem das instruções, que não é a dos gatilhos
	for (size_t i = 0; i < w.script.triggers.size(); i++) {
		std::string key = i == 9 ? "NewTut04z" : "z";
		for (const MapEffect &e : w.script.triggers[i].effects)
			if (e.text.rfind("NewTut", 0) == 0) key = e.text;
		plan.emplace_back(key, i);
	}
	std::sort(plan.begin(), plan.end());
	int last = -1, step = 0;
	for (int turn = 0; turn < 6000 && !g.over(); turn++) {
		g.frame(0.25);
		if (g.busy()) { // uma cena: passa adiante
			key(SDLK_ESCAPE);
			continue;
		}
		const Script &s = w.script;
		size_t at = s.triggers.size();
		for (const auto &[key, i] : plan) {
			const MapTrigger &t = s.triggers[i];
			if (s.state[i].over || (s.flags & t.needs) != t.needs || t.cond == cTime) continue;
			at = i;
			break;
		}
		if (at == s.triggers.size()) continue;
		if (int(at) != last) last = int(at), step = turn, told(int(at));
		if (int(at) >= until) return int(at);
		if (turn - step > 1200) {
			printf("parou no gatilho %d (condicao %d)\n", int(at), s.triggers[at].cond);
			for (int i : w.alive)
				if (const Ent &e = w.ents[size_t(i)]; e.owner == g.me) printf("  %s em %d,%d vida %d/%d pronto %d ordem %d fila %d\n", w.codeOf(e).str().c_str(), e.cx, e.cy, e.hp, e.maxHp, e.built, int(e.order.act), int(e.items.size()));
			if (const MapTrigger &t = s.triggers[at]; t.cond == cBuild) { // onde caberia
				int room = 0, seen = 0;
				for (int y = 0; y < w.h; y++)
					for (int x = 0; x < w.w; x++) seen += w.fits(t.code, x, y, g.me), room += w.fits(t.code, x, y, -1);
				printf("  lugares para %s: %d no mapa, %d no que ja foi visto\n", t.code.str().c_str(), room, seen);
			}
			return int(at);
		}
		if ((turn - step) % 20 != 2) continue; // uma ação a cada cinco segundos de jogo
		const MapTrigger &t = s.triggers[at];
		const Code code = t.arg == -1 ? Code() : t.code;
		const int need = std::max<int>(1, t.amount);
		Player &p = w.players[size_t(g.me)];
		const Ent *hero = w.get(p.hero);
		if (!hero) return puts("sem heroi"), int(at);
		const std::vector<EntId> all = mine({}, false, 40);
		if (t.cond == cPickUnits) g.select(!code && need == 1 ? std::vector<EntId> { p.hero } : mine(code, false, need));
		else if (t.cond == cUnitAt || t.cond == cHeroAt) g.select(all), order(all, Act::Move, 0, t.x, t.y);
		else if (t.cond == cConverting || t.cond == cConverted) {
			int far = 1 << 30;
			EntId best = 0;
			for (int i : w.alive)
				if (const Ent &e = w.ents[size_t(i)]; e.kind == Kind::Building && w.convertible(g.me, e) && w.distance(*hero, e) < far) far = w.distance(*hero, e), best = e.id;
			if (hero->order.act != Act::Convert) order({ p.hero }, Act::Convert, best, 0, 0);
		} else if (t.cond == cPickBuilding) g.select(mine(code, true, 1));
		else if (t.cond == cDialog && t.arg == 31) g.select(at >= 25 ? mine("ADBX", false, 1) : std::vector<EntId> { p.hero }), g.showBuild(), g.frame(0.25);
		else if (t.cond == cDialog) g.select(mine({}, true, 1));
		else if (t.cond == cBuild && !mine(code, true, 1).empty()) continue; // ainda em obra
		else if (t.cond == cBuild && code.str()[1] == 'K' && code.str()[3] != '0') {
			Cmd c;
			c.type = CmdType::Produce, c.code = code, c.ids = mine("BKD0", true, 1);
			g.issue(c);
		} else if (t.cond == cBuild) {
			const std::vector<EntId> smith = mine("ADBX", false, 1);
			const EntId who = smith.empty() ? p.hero : smith[0];
			const Ent &b = *w.get(who);
			Code missing;
			if (b.order.act == Act::Build) continue;
			if (const Why y = w.canBuild(g.me, code, &missing); y != Why::Ok) printf("  %s: motivo %d, falta %s; ouro %d metal %d pedra %d cristal %d\n", code.str().c_str(), int(y), missing.str().c_str(), p.res[0], p.res[1], p.res[2], p.res[3]);
			for (int r = 6; r < 30; r += 2) {
				bool done = false;
				for (int k = 0; k < 16 && !done; k++) {
					const int x = hero->cx + int(std::lround(std::cos(k * 0.3927) * r)), y = hero->cy + int(std::lround(std::sin(k * 0.3927) * r));
					if (!w.fits(code, x, y, g.me)) continue;
					Cmd c;
					c.ids = { who }, c.order.act = Act::Build, c.order.code = code, c.order.x = i16(x), c.order.y = i16(y);
					g.issue(c), done = true;
					printf("  obra de %s em %d,%d; heroi em %d,%d ordem %d; ouro %d metal %d pedra %d cristal %d; motivo %d\n", code.str().c_str(), x, y, hero->cx, hero->cy, int(b.order.act), p.res[0], p.res[1], p.res[2], p.res[3], int(w.canBuild(g.me, code)));
				}
				if (done) break;
			}
		} else if (t.cond == cMake) {
			for (int i : w.alive)
				if (const Ent &e = w.ents[size_t(i)]; e.kind == Kind::Building && e.owner == g.me && e.built && int(e.items.size()) < need)
					for (const ProductItem &it : w.menuOf(e))
						if (it.code == code) {
							Cmd c;
							c.type = CmdType::Produce, c.code = code, c.ids = { e.id };
							Code missing;
							if (const Why y = w.canMake(g.me, e, code, &missing); y != Why::Ok) printf("  %s: motivo %d, falta %s; exercito %d de %d\n", code.str().c_str(), int(y), missing.str().c_str(), p.armies, p.limit);
							g.issue(c);
						}
		} else if (t.cond == cKillUnit) {
			int far = 1 << 30;
			EntId best = 0;
			for (int i : w.alive)
				if (const Ent &e = w.ents[size_t(i)]; e.kind == Kind::Unit && e.owner != g.me && w.codeOf(e) == code && w.distance(*hero, e) < far) far = w.distance(*hero, e), best = e.id;
			if (const Ent *e = w.get(best)) order(all, Act::AttackMove, 0, e->cx, e->cy);
		}
	}
	const Ent *hero = w.get(w.players[size_t(g.me)].hero);
	printf("%.1f s, vencedor %d, aberto %d, tropas %d, heroi em %d,%d\n", w.now / 20.0, w.winner, g.busy(), int(mine({}, false, 99).size()), hero ? hero->cx : -1, hero ? hero->cy : -1);
	return g.over() && w.winner == g.me ? 1000 : last;
}

/// Toques do mouse: "x:y", com o botão direito "!x:y", arrastando "x:y>x:y>x:y", e a roda, "+x:y" ou "-x:y". Com `finger`, os do botão esquerdo são de um dedo.
template <class T> static void clicks(T &g, const std::string &list, bool finger, int W, int H)
{
	for (const std::string &s : split(list, ",")) {
		const bool wheel = s[0] == '+' || s[0] == '-', right = s[0] == '!';
		SDL_Event e {};
		e.type = SDL_MOUSEMOTION, e.motion.x = atoi(s.c_str() + (wheel || right)), e.motion.y = atoi(s.c_str() + s.find(':') + 1);
		if (finger && !wheel && !right) {
			SDL_Event f {};
			f.tfinger.x = float(e.motion.x) / float(W), f.tfinger.y = float(e.motion.y) / float(H);
			f.type = SDL_FINGERDOWN, g.event(f), g.frame(0.05);
			for (size_t to = s.find('>'); to != std::string::npos; to = s.find('>', to + 1)) {
				f.tfinger.x = float(atoi(s.c_str() + to + 1)) / float(W), f.tfinger.y = float(atoi(s.c_str() + s.find(':', to) + 1)) / float(H);
				f.type = SDL_FINGERMOTION, g.event(f), g.frame(0.05);
			}
			f.type = SDL_FINGERUP, g.event(f), g.frame(0.05);
			continue;
		}
		g.event(e), g.frame(0.05);
		SDL_Event b {};
		if (wheel) b.type = SDL_MOUSEWHEEL, b.wheel.y = s[0] == '+' ? 1 : -1, g.event(b);
		else {
			b.button.button = right ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT, b.button.x = e.motion.x, b.button.y = e.motion.y;
			b.type = SDL_MOUSEBUTTONDOWN, g.event(b), g.frame(0.05);
			for (size_t to = s.find('>'); to != std::string::npos; to = s.find('>', to + 1)) {
				b.button.x = e.motion.x = atoi(s.c_str() + to + 1), b.button.y = e.motion.y = atoi(s.c_str() + s.find(':', to) + 1);
				g.event(e), g.frame(0.05);
			}
			b.type = SDL_MOUSEBUTTONUP, g.event(b);
		}
		g.frame(0.05);
	}
}
template <class T> static void typeKeys(T &g, const std::string &list)
{
	for (std::string s : split(list, ",")) { // "esc", "sp", uma letra, ou "^z" com Ctrl
		SDL_Event e {};
		const bool ctrl = s.size() == 2 && s[0] == '^';
		e.type = SDL_KEYDOWN, e.key.keysym.sym = s == "esc" ? SDLK_ESCAPE : s == "sp" ? SDLK_SPACE : s == "del" ? SDLK_DELETE : s[size_t(ctrl)], e.key.keysym.mod = ctrl ? KMOD_LCTRL : 0;
		g.event(e), g.frame(0.2);
	}
}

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
	if (const EditOrder order = EditOrder::read(a); order.on()) { // o editor de mapas
		Editor ed(vfs, rules, r, t, audio, set, user);
		if (!ed.open(order)) return puts("mapa"), 1;
		ed.preload([](float) {});
		ed.use(a.num("tool", 0), a.num("group", 0), a.num("item", 0));
		for (const std::string &s : split(a.str("cells"), ",")) { // "x:y" usa a ferramenta na célula; "!x:y" apaga; "ferramenta/grupo/item" troca
			int x = 0, y = 0, k = 0;
			if (sscanf(s.c_str(), "%d/%d/%d", &k, &x, &y) == 3) ed.use(k, x, y);
			else if (const bool wipe = s[0] == '!'; sscanf(s.c_str() + wipe, "%d:%d", &x, &y) == 2) ed.click(x, y, wipe);
		}
		if (a.num("cx", -1) >= 0) ed.centerOn(float(a.num("cx") * kCellW), float(a.num("cy") * kCellH));
		if (a.num("pane", 0)) ed.openPane(a.num("pane"), a.num("event", 0));
		const auto run = [&](int n) {
			for (int i = 0; i < n; i++) ed.frame(0.03), SDL_Delay(2);
		};
		run(40);
		clicks(ed, a.str("click"), set.touch, r.width(), r.height());
		typeKeys(ed, a.str("keys"));
		if (const std::string s = a.str("type"); !s.empty()) {
			SDL_Event e {};
			e.type = SDL_TEXTINPUT, snprintf(e.text.text, sizeof e.text.text, "%s", s.c_str()), ed.event(e);
		}
		clicks(ed, a.str("click2"), set.touch, r.width(), r.height());
		if (a.num("mx", -1) >= 0) {
			SDL_Event e {};
			e.type = SDL_MOUSEMOTION, e.motion.x = a.num("mx"), e.motion.y = a.num("my"), ed.event(e);
		}
		run(a.num("settle", 60));
		const auto from = std::chrono::steady_clock::now();
		for (int i = 0; i < 60; i++) ed.frame(0.016);
		printf("quadro %.2f ms, %d chamadas, %d quads, %.1f MB; %d enfeites, %d construcoes, %d tropas, %d gatilhos, saida %d\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count() / 60, r.drawCalls, r.quads, double(r.textureBytes()) / 1048576,
			int(ed.map().features.size()), int(ed.map().buildings.size()), int(ed.map().armies.size()), int(ed.map().triggers.size()), int(ed.leave));
		r.capture([&](const Bytes &px, int w, int h) { stbi_write_png(out.c_str(), w, h, 4, px.data(), w * 4); });
		ed.frame(0.0001);
		if (a.num("save", 0)) ed.save();
		r.shutdown();
		return 0;
	}
	Ini hero;
	hero.set("name", "Aldebaran");
	hero.set("points", 3);
	for (const char *k : { "level", "race", "class", "skills", "skillpoints", "omni" }) // o herói: class=sage, skills=21:14, omni=1
		if (const std::string v = a.str("hero." + std::string(k)); !v.empty()) hero.set(k, v);
	MatchConfig m = readMatch(a, hero);
	if (m.map.empty()) m.map = "THE HILL.SCN";
	if (a.str("p0.ctl").empty() && m.load.empty()) {
		std::string all = a.str("races", "HODU");
		for (size_t i = 0; i < all.size() && i < 8; i++) {
			PlayerSetup &p = m.setup.players[i];
			p.ctl = i == 0 && !a.num("ai", 0) ? Ctl::Human : Ctl::Ai;
			p.race = raceOf(all[i]), p.team = int(i), p.color = int(i), p.level = 2, p.name = raceTitle(races()[size_t(p.race)].letter, races()[size_t(p.race)].name);
			if (i == 0) readHero(hero, "", p.hero);
		}
	}
	Game g(vfs, rules, r, t, audio, set, user);
	auto clock = [] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
	double t0 = clock();
	if (m.load.empty() ? !g.startMatch(m) : !g.loadSlot(m.load)) return puts("mapa"), 1;
	g.demo = a.num("demo", 0), g.portrait = m.portrait;
	Online net; // com net.port, a partida em rede de uma sala que já espera
	if (m.port) {
		if (!net.open(m.port, m.token)) return puts("sala"), 1;
		g.net = &net;
	}
	double t1 = clock();
	g.preload([](float) {});
	double t2 = clock();
	printf("mapa %.0f ms, arte %.0f ms, %.1f MB na placa, %d paletas\n", t1 - t0, t2 - t1, double(r.textureBytes()) / 1048576, r.paletteRows());
	if (g.net) g.netReady();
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
	Player &one = w.players[0];
	for (const std::string &s : split(a.str("place"), ",")) { // CODIGO:dx:dy, uma construção de ninguém perto do começo
		int dx = 0, dy = 0;
		sscanf(s.c_str() + 4, ":%d:%d", &dx, &dy);
		if (Ent *b = w.spawnBuilding(Code(s.substr(0, 4)), kNeutral, one.startX + dx, one.startY + dy, true); b && w.build(*b).shop)
			for (const ItemDef &i : w.loot().items)
				if (i.value > 40 && b->goods.size() < size_t(kMaxGoods)) b->goods.push_back(i16(i.id));
	}
	for (const std::string &s : split(a.str("chest"), ",")) { // dx:dy
		int dx = 0, dy = 0;
		sscanf(s.c_str(), "%d:%d", &dx, &dy);
		w.chests.push_back({ i16(one.startX + dx), i16(one.startY + dy), { 1 } });
	}
	{
		size_t n = 0;
		for (const std::string &s : split(a.str("worn"), ",")) one.heroSetup.pack.worn[n++ % kWorn] = i16(atoi(s.c_str()));
		n = 0;
		for (const std::string &s : split(a.str("bag"), ",")) one.heroSetup.pack.bag[n++ % kBag] = i16(atoi(s.c_str()));
	}
	if (const std::string s = a.str("potions"); !s.empty()) // cura,mana
		for (size_t i = 0; i < size_t(kPotions) && i < split(s, ",").size(); i++) one.heroSetup.pack.potions[i] = u8(atoi(split(s, ",")[i].c_str()));
	if (Ent *h = w.get(one.hero)) { // em porcentagem
		if (const int v = a.num("life", -1); v >= 0) h->hp = std::max(1, h->maxHp * v / 100);
		if (const int v = a.num("mana", -1); v >= 0) h->mana = h->maxMana * v / 100;
	}
	if (const int q = a.num("task", -1); q >= 0) { // uma missão em curso, de uma construção qualquer
		one.quest.index = i16(q), one.quest.ends = w.now + secs(300);
		for (int i : w.alive)
			if (const Ent &e = w.ents[size_t(i)]; e.kind == Kind::Building) one.quest.house = e.id;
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
	if (int until = a.num("tutor", 0)) {
		const int at = playTutor(g, until, [&](int n) { printf("%5.1f s gatilho %d\n", w.now / 20.0, n); });
		printf("tutorial: %s\n", at >= 1000 ? "terminou" : fmt("parou em %d", at).c_str());
		if (at < 1000 && at < until) shoot(out), r.shutdown(), exit(1);
		for (int i = 0; i < 40; i++) g.frame(0.02), SDL_Delay(4);
	}
	if (const std::string to = a.str("visit"); !to.empty()) { // o herói vai até a construção mais perto com este código
		Cmd c;
		int far = 1 << 30;
		for (int i : w.alive)
			if (const Ent &e = w.ents[size_t(i)]; e.kind == Kind::Building && w.codeOf(e) == Code(to) && w.distance(*w.get(one.hero), e) < far) far = w.distance(*w.get(one.hero), e), c.order.target = e.id;
		c.ids = { one.hero }, c.order.act = Act::Visit;
		if (const Ent *e = w.get(c.order.target)) const_cast<Ent *>(e)->carry = i16(a.num("quest", 0));
		g.issue(c);
		for (int k = 0; k < 3000 && !g.busy(); k++) g.frame(0.05);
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
	typeKeys(g, a.str("keys"));
	if (a.num("mx", -1) >= 0) {
		SDL_Event e {};
		e.type = SDL_MOUSEMOTION, e.motion.x = a.num("mx"), e.motion.y = a.num("my");
		g.event(e);
	}
	for (const std::string &s : split(a.str("spell"), ",")) { // conjura de verdade: "59" ou "28:2", com a escolha
		int n = 0, choice = 0;
		sscanf(s.c_str(), "%d:%d", &n, &choice);
		Ent *h = w.get(w.players[0].hero);
		if (!h) break;
		h->mana = h->maxMana, h->spellReady = 0;
		Cmd c;
		c.ids = { h->id }, c.order.act = Act::Cast, c.order.arg = u8(n), c.order.x = i16(choice);
		g.issue(c);
		for (int i = 0; i < a.num("wait", 12); i++) g.frame(0.05);
	}
	if (a.num("mode", 0)) g.hold(a.num("mode"), Code(a.str("item", "BABA")), a.num("turn", 0), a.num("from", -1) < 0 ? -1 : int(w.at(w.players[0].startX, w.players[0].startY)) + a.num("from"));
	if (a.num("panel", 0)) g.openPanel(a.num("panel", 0));
	for (int i = 0; i < 12; i++) g.frame(0.02), SDL_Delay(5);
	clicks(g, a.str("click"), false, r.width(), r.height());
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
			if (k == "cast") f.cast(n, x, y, (a.real("reach", 9) + 0.5f) * kCellW);
			else if (k == "touch") f.touch(n, x, y);
			else if (k == "explode") f.explode(x, y, a.real("size", 44), Element(n));
			else if (k == "impact") f.impact(x, y, a.real("size", 20), Element(n));
			else if (k == "crit") f.crit(n, x, y);
			else if (k == "strike") f.strike(x, y, 44);
			else if (k == "collapse") f.collapse(x, y, float(n) * kCellW, float(n) * kCellH, n < 3);
			else if (k == "level") f.level(x, y);
			else if (k == "meteor") f.meteor(x, y, 46, 0);
			else if (k == "missile")
				for (int i = 0; i < 16; i++) { // uma por direção; shot= escolhe a folha
					Shot sh;
					const float ang = float(i) * 0.3926991f;
					sh.art = Code(a.str("shot", n % 2 ? "EMF0" : "EMM0")), sh.type = n / 2, sh.speed = 1;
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
