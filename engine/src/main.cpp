// Entrada do motor. O aplicativo escolhe a partida e chama:
//   etheria-engine --data PASTA --user PASTA [--config ARQUIVO] [--match ARQUIVO] [--set chave=valor]
//   etheria-engine --data PASTA --user PASTA --export-catalog PASTA
//   etheria-engine --data PASTA --user PASTA --theme VOLUME
#include "game/editor.h"
#include "game/game.h"
#include "game/gametext.h"
#include "game/match.h"
#include "net/online.h"

#include <SDL.h>
#include <SDL_main.h>

namespace {
struct App {
	SDL_Window *window = nullptr;
	Renderer r;
	Text text;
	Audio audio;
	Vfs vfs;
	Rules rules;
	Settings settings;
	Ini forced; // --set: vale por cima do config.ini
	std::string data, user, config, match, picture;
	bool active = true, quit = false;
	Game *game = nullptr;
	Editor *editor = nullptr;

	void loading(float k, const char *what)
	{
		SDL_Event e;
		while (SDL_PollEvent(&e)) handle(e);
		if (!active || !r.begin()) return;
		r.beginUi();
		const float W = float(r.width()), H = float(r.height()), S = H / 1080;
		static TexId bg = 0;
		static int bw = 0, bh = 0;
		if (!bg)
			if (Image im = decodeImage(vfs.read("NewLoadingScreen.bmp"), false)) bg = r.texture(im.w, im.h, Renderer::RGBA8, im.rgba.data(), true, true), bw = im.w, bh = im.h;
		r.rect(0, 0, W, H, rgb(0x0B0907));
		if (bg) {
			float z = std::max(W / float(bw), H / float(bh)), w = float(bw) * z, h = float(bh) * z;
			r.image(bg, (W - w) / 2, (H - h) / 2, w, h);
			r.gradient(0, H * 0.55f, W, H * 0.45f, rgb(0, 0), rgb(0, 220));
		}
		const float w = std::min(W * 0.6f, 1100 * S), x = (W - w) / 2, y = H - 120 * S;
		text.draw(Font::Title, 38 * S, W / 2, y - 60 * S, what, rgb(0xF0E4C8), Align::Center);
		r.rect(x - 3 * S, y - 3 * S, w + 6 * S, 22 * S, rgb(0x7D6538)), r.rect(x, y, w, 16 * S, rgb(0x0A0806));
		r.gradient(x, y, w * std::clamp(k, 0.f, 1.f), 16 * S, rgb(0xE8C060), rgb(0x9A6E20));
		r.end();
	}

	bool full() const { return SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP; }
	void toggleFull()
	{
		const bool was = full();
		SDL_SetWindowFullscreen(window, was ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
		if (was) fitWindow();
	}
	/// Em janela, a resolução também é o tamanho dela, até onde a tela deixar.
	bool windowSize(int &w, int &h) const
	{
		if (settings.video.height <= 0) return false;
		SDL_Rect most { 0, 0, w, h };
		SDL_GetDisplayUsableBounds(window ? std::max(0, SDL_GetWindowDisplayIndex(window)) : 0, &most);
		h = std::min({ settings.video.height, most.h - 40, most.w * 9 / 16 }), w = h * 16 / 9;
		return true;
	}
	void fitWindow()
	{
#ifndef __ANDROID__
		int w = 0, h = 0;
		if (full() || !windowSize(w, h)) return;
		SDL_RestoreWindow(window);
		SDL_SetWindowSize(window, w, h);
		SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED_DISPLAY(std::max(0, SDL_GetWindowDisplayIndex(window))), SDL_WINDOWPOS_CENTERED_DISPLAY(std::max(0, SDL_GetWindowDisplayIndex(window))));
#endif
	}

	void handle(const SDL_Event &e)
	{
		switch (e.type) {
		case SDL_QUIT: quit = true; return;
		case SDL_APP_WILLENTERBACKGROUND:
			if (game && game->exit == Exit::None && !game->demo) game->keep();
			if (game) game->onSettings();
			if (editor) editor->keep();
			audio.pause(true);
			r.suspend();
			active = false;
			return;
		case SDL_APP_DIDENTERFOREGROUND:
			active = r.resume(window);
			audio.pause(false);
			return;
		case SDL_WINDOWEVENT:
			if (e.window.event == SDL_WINDOWEVENT_MINIMIZED) audio.pause(true), active = false;
			else if (e.window.event == SDL_WINDOWEVENT_RESTORED && !active) audio.pause(false), active = r.resume(window);
			else if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) r.resized();
			return;
		case SDL_KEYDOWN:
			if (e.key.keysym.sym == SDLK_F11 || (e.key.keysym.sym == SDLK_RETURN && (e.key.keysym.mod & KMOD_ALT))) {
				toggleFull();
				return;
			}
			break;
		default: break;
		}
		if (game) game->event(e);
		else if (editor) editor->event(e);
	}

	bool open()
	{
		SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
		SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
		SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
		SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
		SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
		if (Ini m; m.load(match) && m.num("net.port")) SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0"); // em rede, a partida segue com o aplicativo de lado
		if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS) != 0 && SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) return fail(SDL_GetError());
		Ini c;
		c.load(config);
		for (auto &[k, v] : forced.kv) c.set(k, v);
#ifdef __ANDROID__
		settings.touch = true;
#endif
		settings.load(c);
		u32 flags = SDL_WINDOW_VULKAN | SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_RESIZABLE;
		int w = std::clamp(c.num("window.w", 1600), 800, 16000), h = std::clamp(c.num("window.h", 900), 480, 16000);
		if (c.str("window.mode", "full") == "full") flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
		else windowSize(w, h);
#ifdef __ANDROID__
		flags = SDL_WINDOW_VULKAN | SDL_WINDOW_FULLSCREEN;
#endif
		window = SDL_CreateWindow("Etheria", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, flags);
		if (!window) return fail(SDL_GetError());
		SDL_DisableScreenSaver();
		if (!r.init(window, 0, 0, settings.video.vsync)) return fail(r.error);
		logf("placa: %s, tela %dx%d", r.deviceName.c_str(), r.width(), r.height());
		if (!text.init(r)) return fail("texto");
		return true;
	}

	bool fail(const std::string &why)
	{
		logf("erro: %s", why.c_str());
		Ini e;
		e.set("error", why);
		e.save(user + "/result.ini");
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Etheria", why.c_str(), window);
		return false;
	}

	bool run()
	{
		if (!open()) return false;
		loading(0, tr("Abrindo os arquivos do jogo", "Opening game files", "Abriendo los archivos del juego"));
		if (!openData(vfs, data, user)) return fail(vfs.error);
		loading(0.05f, tr("Lendo as regras", "Reading the rules", "Leyendo las reglas"));
		if (!rules.load(vfs)) return fail(rules.error);
		localize(rules);
		audio.init(vfs);
		Ini m, hero;
		if (!m.load(match)) return fail(tr("Partida não configurada", "No match configured", "Partida no configurada"));
		if (const EditOrder order = EditOrder::read(m); order.on()) return edit(order);
		std::string slot = m.str("load");
		Online net;
		while (!quit) {
			hero.kv.clear();
			hero.load(user + "/hero.ini");
			MatchConfig mc = readMatch(m, hero);
			r.releaseMatch();
			Game g(vfs, rules, r, text, audio, settings, user);
			prepare(g);
			g.canRestart = !mc.map.empty() && !mc.port, g.portrait = mc.portrait;
			if (mc.port) {
				if (!net.open(mc.port, mc.token)) return fail(tr("Sem ligação com a sala", "No connection to the room", "Sin conexión con la sala"));
				g.net = &net;
			}
			loading(0.1f, tr("Preparando o mapa", "Preparing the map", "Preparando el mapa"));
			bool ok = slot.empty() ? g.startMatch(mc) : g.loadSlot(slot);
			if (!ok) return fail(slot.empty() ? tr("Não foi possível abrir o mapa", "Could not open the map", "No se pudo abrir el mapa") : tr("Não foi possível abrir a partida salva", "Could not open the saved game", "No se pudo abrir la partida guardada"));
			slot.clear();
			g.preload([&](float k) { loading(0.15f + 0.85f * k, tr("Reunindo os exércitos", "Gathering the armies", "Reuniendo los ejércitos")); });
			game = &g;
			g.netReady();
			play(g);
			game = nullptr;
			g.onSettings();
			if (g.exit == Exit::Load) { // outra partida salva, escolhida dentro do jogo
				slot = g.next, m.kv.clear(), m.set("load", slot), m.set("portrait", g.nextPortrait);
				continue;
			}
			if (g.exit != Exit::Restart) break;
			m.set("seed", m.num("seed", 1) + 1);
			remove((user + "/result.ini").c_str()); // tentar de novo desfaz o resultado
		}
		return true;
	}

	void prepare(Game &g)
	{
		g.onSettings = [this] {
			Ini c;
			c.load(config);
			settings.save(c);
			c.save(config);
		};
		g.onResolution = [this] { fitWindow(); };
	}

	/// Um quadro depois do outro, até `done`. Fora da tela, `away` anda no lugar de `frame`.
	void loop(const std::function<bool()> &done, const std::function<void(double)> &frame, const std::function<void(double)> &away)
	{
		const double freq = double(SDL_GetPerformanceFrequency());
		u64 last = SDL_GetPerformanceCounter();
		while (!quit && !done()) {
			SDL_Event e;
			while (SDL_PollEvent(&e)) handle(e);
			u64 now = SDL_GetPerformanceCounter();
			double dt = double(now - last) / freq;
			last = now;
			if (!active) {
				away(dt);
				continue;
			}
			frame(dt);
			if (settings.video.fps > 0) {
				double left = 1.0 / settings.video.fps - double(SDL_GetPerformanceCounter() - now) / freq;
				if (left > 0.001) SDL_Delay(u32(left * 1000));
			}
		}
	}

	/// O editor de mapas e as partidas de teste que saem dele.
	bool edit(const EditOrder &order)
	{
		const char *const reading = tr("Abrindo o mapa", "Opening the map", "Abriendo el mapa");
		Editor ed(vfs, rules, r, text, audio, settings, user);
		loading(0.1f, reading);
		if (!ed.open(order)) return fail(tr("Não foi possível abrir o mapa", "Could not open the map", "No se pudo abrir el mapa"));
		while (!quit) {
			ed.preload([&](float k) { loading(0.1f + 0.9f * k, reading); });
			editor = &ed;
			loop([&] { return ed.leave != Editor::Leave::No; }, [&](double dt) { ed.frame(dt); }, [](double) { SDL_Delay(50); });
			editor = nullptr;
			if (ed.leave != Editor::Leave::Test) break;
			Ini own;
			own.load(user + "/hero.ini");
			HeroSetup hero;
			readHero(own, "", hero);
			for (bool again = true; again && !quit;) {
				const MatchConfig mc = ed.trial(hero);
				r.releaseMatch();
				Game g(vfs, rules, r, text, audio, settings, user);
				prepare(g);
				g.portrait = std::clamp(own.num("portrait", -1), -1, 99);
				if (!g.startMap(ed.map(), mc)) break;
				g.preload([&](float k) { loading(k, tr("Reunindo os exércitos", "Gathering the armies", "Reuniendo los ejércitos")); });
				game = &g;
				play(g);
				game = nullptr;
				g.onSettings();
				again = g.exit == Exit::Restart;
			}
			r.releaseMatch();
			ed.wake();
			ed.back();
		}
		if (quit) ed.keep();
		return true;
	}

	void play(Game &g)
	{
		loop([&] { return g.exit != Exit::None; }, [&](double dt) { g.frame(dt); }, [&](double dt) {
			if (g.online()) g.netStep(std::min(dt, 0.25)); // os outros seguem jogando: aqui também anda, sem desenhar
			SDL_Delay(g.online() ? 15 : 50);
		});
		if (quit && g.exit == Exit::None && !g.demo) g.keep();
		if (g.online()) g.net->leave();
	}

	void close()
	{
		audio.shutdown();
		text.shutdown();
		r.shutdown();
		if (window) SDL_DestroyWindow(window);
		SDL_Quit();
	}
};

/// Só a música da abertura, para os menus do aplicativo. Cada linha que chega é o novo volume (0 a 1);
/// quando a entrada fecha, ela some aos poucos e o programa termina.
int playTheme(const std::string &data, const std::string &user, float volume)
{
	Vfs vfs;
	Audio a;
	if (!openData(vfs, data, user) || !vfs.has(kThemeSong)) return 2;
	if (SDL_Init(SDL_INIT_AUDIO) != 0 || !a.init(vfs)) return 3;
	a.volumes(0, 0, volume);
	a.once(kThemeSong);
	char line[64];
	while (fgets(line, sizeof line, stdin)) a.volumes(0, 0, std::clamp(float(atof(line)), 0.f, 1.f));
	a.volumes(0, 0, 0);
	SDL_Delay(700);
	a.shutdown();
	SDL_Quit();
	return 0;
}
} // namespace

int main(int argc, char **argv)
{
	std::string data, user = ".", config, match, catalog, theme;
	Ini forced;
	for (int i = 1; i + 1 < argc; i++) {
		std::string a = argv[i];
		if (a == "--set") {
			std::string kv = argv[++i];
			if (size_t e = kv.find('='); e != std::string::npos) forced.set(kv.substr(0, e), kv.substr(e + 1));
			continue;
		}
		std::string *to = a == "--data" ? &data : a == "--user" ? &user : a == "--config" ? &config : a == "--match" ? &match : a == "--export-catalog" ? &catalog : a == "--theme" ? &theme : nullptr;
		if (to) *to = argv[++i];
	}
	if (!catalog.empty()) {
		std::string error;
		if (exportCatalog(data, user, catalog, error)) return 0;
		Ini e;
		e.set("error", error);
		e.save(catalog + "/error.ini");
		return 2;
	}
	if (!theme.empty()) return playTheme(data, user, std::clamp(float(atof(theme.c_str())), 0.f, 1.f));
	// No Android o processo pode ser reaproveitado: nada fica em variáveis globais.
	logTo(user + "/log.txt");
	logf("Etheria %s", ETHERIA_VERSION);
	auto app = std::make_unique<App>();
	app->data = data, app->user = user, app->forced = forced;
	app->config = config.empty() ? user + "/config.ini" : config, app->match = match.empty() ? user + "/match.ini" : match;
	bool ok = app->run();
	app->close();
	return ok ? 0 : 1;
}
