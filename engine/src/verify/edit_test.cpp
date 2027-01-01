// O editor de mapas sozinho: usa as ferramentas ao acaso, desfaz e refaz, clica em tudo o que aparece, grava, reabre e
// joga o que fez. Uso: edit_test <pasta do jogo> <pasta para gravar> [semente] [cliques]
#include "game/editor.h"
#include "game/game.h"
#include "game/match.h"

#include <chrono>
#include <filesystem>
#define SDL_MAIN_HANDLED
#include <SDL.h>

namespace {
int bad = 0;
void check(bool ok, const std::string &what)
{
	if (!ok) bad++, printf("ERRO  %s\n", what.c_str());
}
double seconds()
{
	return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
/// O mapa como iria para o arquivo; o nome e o minimapa ficam de fora.
Bytes image(const Editor &e)
{
	Scenario m = e.map();
	m.minimap.assign(128 * 128 * 3, 0), m.players = int(m.starts.size());
	return saveScenario(m);
}
/// Diz onde dois mapas deixam de ser iguais.
bool equal(const Editor &e, const Bytes &was)
{
	const Bytes now = image(e);
	size_t i = 0;
	while (i < now.size() && i < was.size() && now[i] == was[i]) i++;
	if (now == was) return true;
	std::string block;
	for (size_t k = 0; k + 8 <= i && k + 8 <= was.size(); k += std::max<size_t>(8, rd32(&was[k + 4]))) block.assign(reinterpret_cast<const char *>(&was[k]), 4);
	printf("diferente no byte %zu de %zu (%zu), bloco %s\n", i, now.size(), was.size(), block.c_str());
	return false;
}
/// Nada pode apontar para fora do mapa nem para um lado que não existe.
void sound(const Editor &e, const std::string &when)
{
	const Scenario &m = e.map();
	const int sides = int(m.starts.size());
	bool ok = sides >= 1 && sides <= 6 && m.tiles.size() == size_t(m.tilesW * m.tilesH) && m.cells.size() == size_t(m.w * m.h);
	for (const auto *list : { &m.features, &m.buildings, &m.armies, &m.chests })
		for (const MapObject &o : *list) ok &= o.cx >= 0 && o.cy >= 0 && o.cx < m.w && o.cy < m.h && (o.side == kNoSide || (o.side >= 0 && o.side < sides));
	for (const MapStart &s : m.starts) ok &= s.active && s.cx >= 0 && s.cy >= 0 && s.cx < m.w && s.cy < m.h && s.race >= 0 && size_t(s.race) < races().size();
	for (const MapTile &t : m.tiles) ok &= bool(t.code);
	check(ok, when);
}
} // namespace

int main(int argc, char **argv)
{
	SDL_SetMainReady();
	SDL_Init(SDL_INIT_VIDEO);
	if (argc < 3) return 1;
	const std::string user = argv[2];
	const u32 seed = argc > 3 ? u32(atoi(argv[3])) : 1;
	const int most = argc > 4 ? atoi(argv[4]) : 1500;
	std::error_code ec;
	std::filesystem::create_directories(user + "/maps", ec);
	const std::string name = "ENSAIO" + std::to_string(seed) + ".SCN", file = user + "/maps/" + name;
	for (const char *tail : { "", ".draft" }) ::remove((file + tail).c_str());
	Vfs vfs;
	Rules rules;
	Renderer r;
	Text text;
	Audio audio;
	Settings set;
	if (!openData(vfs, argv[1], user) || !rules.load(vfs)) return printf("dados: %s\n", vfs.error.c_str()), 1;
	set.touch = seed % 2 == 0;
	if (!r.init(nullptr, set.touch ? 1356 : 960, set.touch ? 610 : 540, false) || !text.init(r)) return printf("video: %s\n", r.error.c_str()), 1;
	Rng rng;
	rng.seed(seed * 7919 + 1);
	EditOrder order;
	order.file = "@" + name, order.title = "Ensaio de São João";
	static const char *const froms[] = { "", "THE HILL.SCN", "", "random:1,2,1,1,1,3,9", "", "CAVERN WARS.SCN" };
	static const int sizes[] = { 64, 128, 192, 256 };
	order.from = froms[seed % 6], order.cells = sizes[seed / 2 % 4], order.ground = kGrounds[seed % kGrounds.size()];

	// As ferramentas ao acaso, e o caminho de volta.
	Editor ed(vfs, rules, r, text, audio, set, user);
	if (!ed.open(order)) return puts("ERRO  abrir"), 1;
	sound(ed, "recem-aberto");
	const Bytes first = image(ed);
	std::vector<Bytes> seen { first };
	std::vector<std::string> did { "" };
	double worst = 0;
	const double t0 = seconds();
	for (int i = 0; i < 50; i++) {
		const int tool = rng.range(0, Editor::kTools - 1), group = rng.range(0, 12), item = rng.range(0, 40), x = rng.range(0, ed.map().w - 1), y = rng.range(0, ed.map().h - 1);
		const bool erase = rng.range(0, 7) == 0;
		ed.use(tool, group, item);
		const double from = seconds();
		ed.click(x, y, erase);
		worst = std::max(worst, seconds() - from);
		sound(ed, "depois da ferramenta");
		if (Bytes now = image(ed); now != seen.back()) seen.push_back(std::move(now)), did.push_back(fmt("ferramenta %d/%d/%d em %d,%d%s", tool, group, item, x, y, erase ? ", apagando" : ""));
	}
	const auto key = [&](Editor &e, int sym, int mod = 0) {
		SDL_Event k {};
		k.type = SDL_KEYDOWN, k.key.keysym.sym = sym, k.key.keysym.mod = u16(mod), e.event(k);
		k.type = SDL_KEYUP, e.event(k);
	};
	const int changes = int(seen.size()) - 1;
	for (int i = changes; i > 0; i--) {
		key(ed, SDLK_z, KMOD_LCTRL);
		if (image(ed) != seen[size_t(i - 1)]) {
			check(false, fmt("desfazer a mudanca %d de %d: %s", i, changes, did[size_t(i)].c_str())), equal(ed, seen[size_t(i - 1)]);
			break;
		}
	}
	for (int i = 1; i <= changes; i++) {
		key(ed, SDLK_y, KMOD_LCTRL);
		if (image(ed) != seen[size_t(i)]) {
			check(false, fmt("refazer a mudanca %d de %d", i, changes));
			break;
		}
	}
	printf("%d mudancas em %.1f s, a mais demorada em %.0f ms\n", changes, seconds() - t0, worst * 1000);

	// Cliques, arrastos e teclas por toda a tela, com as janelas abrindo e fechando.
	const float W = float(r.width()), H = float(r.height());
	int left = 0, frames = 0;
	static const int conds[] = { trig::cTime, trig::cUnitAt, trig::cHeroAt, trig::cBuild, trig::cMake, trig::cKillUnit, trig::cKillUnitOf, trig::cRaze, trig::cRazeOf, trig::cConverted, trig::cSideOut, trig::cHeroDead, trig::cCounter };
	static const int effects[] = { trig::eScene, trig::eUnits, trig::eNamed, trig::eFlag, trig::eReveal, trig::eBlast, trig::eDamage, trig::eSound, trig::eRain, trig::eDay, trig::eClock, trig::eCounterOn, trig::eCounterSet, trig::eCounterAdd };
	for (const int cond : conds) { // um acontecimento de cada tipo, para os cliques mexerem
		MapTrigger t;
		t.cond = i16(cond), t.side = i16(rng.range(0, 1) ? 0 : kNoSide), t.amount = 1, t.arg = cond == trig::cKillUnitOf || cond == trig::cRazeOf || cond == trig::cSideOut ? 0 : -1, t.every = u16(rng.range(1, 40)), t.repeat = u16(rng.range(0, 2)), t.radius = 6, t.x = i16(rng.range(0, 60)), t.y = i16(rng.range(0, 60));
		for (MapEffect &e : t.effects) e.on = rng.range(0, 3) > 0, e.type = i16(effects[rng.range(0, int(std::size(effects)) - 1)]), e.p1 = i16(rng.range(0, 12)), e.p2 = 5, e.p3 = rng.range(0, 1), e.code = "AHSW", e.text = "Vigia: há fogo na ponte!|Corram", e.x = i16(rng.range(0, 60)), e.y = i16(rng.range(0, 60)), e.who = i16(rng.range(0, 4)), e.side = 0;
		ed.scenario().triggers.push_back(t);
	}
	const double t1 = seconds();
	for (int i = 0; i < most; i++) {
		if (rng.range(0, 14) == 0) ed.openPane(rng.range(0, 1) ? int(Editor::eEvent) : rng.range(0, Editor::eHelp), rng.range(0, std::max(0, int(ed.map().triggers.size()) - 1)));
		const int what = rng.range(0, 19), x = rng.range(0, int(W) - 1), y = rng.range(0, int(H) - 1), x2 = std::clamp(x + rng.range(-160, 160), 0, int(W) - 1), y2 = std::clamp(y + rng.range(-160, 160), 0, int(H) - 1);
		SDL_Event e {};
		if (what == 0) {
			static const int keys[] = { SDLK_g, SDLK_ESCAPE, SDLK_1, SDLK_2, SDLK_4, SDLK_5, SDLK_6, SDLK_7, SDLK_0, SDLK_DELETE, SDLK_RIGHTBRACKET, SDLK_LEFTBRACKET, SDLK_RETURN, SDLK_BACKSPACE };
			key(ed, keys[rng.range(0, int(std::size(keys)) - 1)]);
		} else if (what == 1) key(ed, rng.range(0, 1) ? SDLK_z : SDLK_y, KMOD_LCTRL);
		else if (what == 2) e.type = SDL_TEXTINPUT, snprintf(e.text.text, sizeof e.text.text, "%s", rng.range(0, 1) ? "ação | Rei: olá " : "x"), ed.event(e);
		else if (what == 3) e.type = SDL_MOUSEWHEEL, e.wheel.y = rng.range(0, 1) ? 1 : -1, ed.event(e);
		else if (set.touch) {
			const auto finger = [&](u32 type, i64 id, int fx, int fy) { e = {}, e.type = type, e.tfinger.fingerId = id, e.tfinger.x = float(fx) / W, e.tfinger.y = float(fy) / H, ed.event(e); };
			finger(SDL_FINGERDOWN, 1, x, y);
			if (what < 9) finger(SDL_FINGERMOTION, 1, x2, y2);
			if (what == 4) finger(SDL_FINGERDOWN, 2, y, x), finger(SDL_FINGERMOTION, 2, y2, x2), finger(SDL_FINGERUP, 2, y2, x2);
			finger(SDL_FINGERUP, 1, what < 9 ? x2 : x, what < 9 ? y2 : y);
		} else {
			const auto mouse = [&](u32 type, int mx, int my) { e = {}, e.type = type, type == SDL_MOUSEMOTION ? (e.motion.x = mx, e.motion.y = my) : (e.button.button = what == 5 ? SDL_BUTTON_RIGHT : what == 6 ? SDL_BUTTON_MIDDLE : SDL_BUTTON_LEFT, e.button.x = mx, e.button.y = my), ed.event(e); };
			mouse(SDL_MOUSEMOTION, x, y), mouse(SDL_MOUSEBUTTONDOWN, x, y);
			if (what < 9) mouse(SDL_MOUSEMOTION, x2, y2);
			mouse(SDL_MOUSEBUTTONUP, what < 9 ? x2 : x, what < 9 ? y2 : y);
		}
		if (ed.leave != Editor::Leave::No) left++, ed.back();
		ed.frame(0.03), frames++;
		if (i % 16 == 0) sound(ed, fmt("no clique %d", i));
	}
	printf("%d cliques em %.1f s (%.1f ms por quadro); %d enfeites, %d construcoes, %d tropas, %d baus, %d lados, %d acontecimentos; pediu para sair %d vezes\n", most, seconds() - t1, (seconds() - t1) * 1000 / frames,
		int(ed.map().features.size()), int(ed.map().buildings.size()), int(ed.map().armies.size()), int(ed.map().chests.size()), int(ed.map().starts.size()), int(ed.map().triggers.size()), left);

	// Rascunho, gravação e reabertura.
	key(ed, SDLK_ESCAPE);
	ed.openPane(Editor::eNone);
	ed.use(Editor::kDecor, 0, 0), ed.click(3, 3);
	const Bytes made = image(ed);
	ed.keep();
	check(std::filesystem::exists(file + ".draft"), "rascunho");
	{
		Editor other(vfs, rules, r, text, audio, set, user);
		check(other.open(order) && equal(other, made), "reabrir pelo rascunho");
	}
	check(ed.save() && !std::filesystem::exists(file + ".draft"), "gravar");
	{
		Editor other(vfs, rules, r, text, audio, set, user);
		check(other.open(order) && equal(other, made), "reabrir o gravado");
	}
	Vfs again;
	Scenario read;
	check(openData(again, argv[1], user) && again.has("@" + name) && loadScenario(again, "@" + name, read), "o mapa do jogador entre os do jogo");

	// A partida que sai dele: a de teste e a da escaramuça, com o computador em todos os lados.
	for (const bool test : { true, false }) {
		HeroSetup hero;
		hero.name = "Ensaio";
		MatchConfig c = ed.trial(hero);
		if (!test) c.setup.scripted = fixedSides(read);
		c.setup.players[0].ctl = Ctl::Ai;
		World w;
		const bool on = w.start(rules, test ? ed.map() : read, c.setup);
		check(on, "comecar a partida");
		int keeps = 0, scenes = 0;
		const int sides = int(ed.map().starts.size());
		for (int i : w.alive) keeps += on && w.ents[size_t(i)].kind == Kind::Building && w.ents[size_t(i)].owner < kNeutral && w.build(w.ents[size_t(i)]).keep;
		check(keeps >= sides, fmt("%d castelos para %d lados", keeps, sides));
		for (int i = 0; on && i < 1600 && w.winner < 0; i++) {
			w.tick();
			for (const Event &e : w.events) scenes += e.type == Ev::Scene;
			w.events.clear();
		}
		printf("%s: %d lados, %d castelos, %d recados, vencedor %d aos %d s\n", test ? "teste" : "escaramuca", sides, keeps, scenes, w.winner, w.now / kTicksPerSecond);
	}
	for (const char *tail : { "", ".draft" }) ::remove((file + tail).c_str());

	// Uma partida salva continua abrindo depois que o mapa dela some.
	{
		const std::string slot = "ensaio" + std::to_string(seed);
		MatchConfig c;
		c.map = "@" + name;
		for (size_t i = 0; i < 2; i++) c.setup.players[i].ctl = i ? Ctl::Ai : Ctl::Human, c.setup.players[i].team = int(i);
		check(ed.save(), "gravar de novo");
		Game a(again, rules, r, text, audio, set, user), b(again, rules, r, text, audio, set, user);
		check(a.startMatch(c) && a.saveSlot(slot), "salvar a partida do mapa");
		::remove(file.c_str());
		check(b.loadSlot(slot) && b.world.checksum() == a.world.checksum(), "carregar a partida sem o mapa");
		check(b.saveSlot(slot) && a.loadSlot(slot), "salvar outra vez o que foi carregado");
		// Uma partida de outra sessão abre de dentro do jogo, e a que estava em curso fica guardada na posição dela.
		MatchConfig d;
		d.map = "THE HILL.SCN", d.setup = c.setup, d.quest.token = "1:ACT:5", d.quest.slot = "ensaio";
		Game e(again, rules, r, text, audio, set, user);
		check(e.startMatch(d), "outra partida");
		e.openSlot(slot);
		check(e.exit == Exit::Load && e.next == slot && !readFile(user + "/saves/ensaio-auto.sav").empty(), "abrir a de outra sessao");
		check(a.loadSlot("ensaio-auto") && a.world.checksum() == e.world.checksum(), "voltar a que estava em curso");
		a.openSlot("ensaio-auto");
		check(a.exit == Exit::None, "a da mesma sessao abre no lugar");
		for (const char *tail : { ".sav", ".ini" }) ::remove((user + "/saves/ensaio-auto" + tail).c_str());
		for (const char *tail : { ".sav", ".ini", ".scn" }) check(::remove((user + "/saves/" + slot + tail).c_str()) == 0, std::string("o salvo tem ") + tail);
	}
	r.shutdown();
	printf("%d falhas\n", bad);
	return bad ? 1 : 0;
}
