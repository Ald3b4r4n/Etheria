#include "game/game.h"
#include "net/online.h"
#include "game/ids.h"

#include <filesystem>
#include <SDL.h>
#include <cmath>
#include <ctime>

Lang gLang = Lang::Pt;

// ---------------------------------------------------------------- opções

void Settings::load(const Ini &i)
{
	std::string up = i.str("video.upscale", "fsr");
	video.upscale = up == "nearest" ? Upscale::Nearest : up == "sharp" ? Upscale::Sharp : up == "bicubic" ? Upscale::Bicubic : Upscale::Fsr;
	video.smooth = i.num("video.smooth", video.smooth);
	video.sharpness = i.real("video.sharpness", video.sharpness);
	video.glow = i.real("video.glow", video.glow);
	video.vibrance = i.real("video.vibrance", video.vibrance);
	video.contrast = i.real("video.contrast", video.contrast);
	video.gamma = std::clamp(i.real("video.gamma", video.gamma), 0.5f, 2.f);
	video.brightness = i.real("video.brightness", video.brightness);
	video.crt = i.real("video.crt", video.crt);
	video.vignette = i.real("video.vignette", video.vignette);
	video.deband = i.real("video.deband", video.deband);
	video.warmth = i.real("video.warmth", video.warmth);
	video.vsync = i.num("video.vsync", video.vsync);
	video.fps = std::clamp(i.num("video.fps", video.fps), 0, 240);
	video.water = i.num("video.water", video.water);
	video.height = std::clamp(i.num("video.height", video.height), 0, 4320);
	video.zoom = std::clamp(i.real("video.zoom", video.zoom), 0.f, 4.f);
	effects = i.real("audio.effects", effects), voices = i.real("audio.voices", voices), music = i.real("audio.music", music);
	uiScale = std::clamp(i.real("ui.scale", uiScale), 0.6f, 1.6f);
	touch = i.num("ui.touch", touch);
	dragSelects = i.str("touch.drag", dragSelects ? "select" : "pan") == "select";
	edgeScroll = i.num("ui.edge", edgeScroll), healthBars = i.num("ui.health", healthBars);
	cheatsAllowed = i.num("ui.cheats", cheatsAllowed), showFps = i.num("ui.fps", showFps);
	remade = i.str("video.heroes", remade ? "remade" : "original") != "original";
	faces = i.str("video.portraits", faces ? "remade" : "original") != "original";
	newEffects = i.str("video.effects", newEffects ? "new" : "original") != "original";
	scrollSpeed = std::clamp(i.num("ui.scroll", scrollSpeed), 20, 300);
	inset = std::clamp(i.num("ui.inset", inset), 0, 400);
	std::string l = lower(i.str("lang", "pt"));
	gLang = l.rfind("en", 0) == 0 ? Lang::En : l.rfind("es", 0) == 0 ? Lang::Es : Lang::Pt;
}

void Settings::save(Ini &i) const
{
	static const char *const up[] = { "fsr", "nearest", "sharp", "bicubic" };
	i.set("video.upscale", up[int(video.upscale)]);
	i.set("video.smooth", int(video.smooth));
	i.set("video.heroes", remade ? "remade" : "original");
	i.set("video.portraits", faces ? "remade" : "original");
	i.set("video.effects", newEffects ? "new" : "original");
	i.setReal("video.sharpness", video.sharpness);
	i.setReal("video.glow", video.glow);
	i.setReal("video.vibrance", video.vibrance);
	i.setReal("video.contrast", video.contrast);
	i.setReal("video.gamma", video.gamma);
	i.setReal("video.brightness", video.brightness);
	i.setReal("video.crt", video.crt);
	i.setReal("video.vignette", video.vignette);
	i.setReal("video.deband", video.deband);
	i.setReal("video.warmth", video.warmth);
	i.set("video.vsync", int(video.vsync));
	i.set("video.fps", video.fps);
	i.set("video.water", int(video.water));
	i.setReal("video.zoom", video.zoom);
	i.set("video.height", video.height);
	i.setReal("audio.effects", effects), i.setReal("audio.voices", voices), i.setReal("audio.music", music);
	i.setReal("ui.scale", uiScale);
	i.set("touch.drag", dragSelects ? "select" : "pan");
	i.set("ui.edge", int(edgeScroll)), i.set("ui.health", int(healthBars)), i.set("ui.fps", int(showFps)), i.set("ui.scroll", scrollSpeed);
	i.set("ui.cheats", int(cheatsAllowed));
}

// ---------------------------------------------------------------- partida

Game::Game(const Vfs &vfs, const Rules &rules, Renderer &r, Text &text, Audio &audio, Settings &settings, const std::string &userDir)
	: Skin(r, text, settings), vfs_(vfs), rules_(rules), a_(audio), user_(userDir), art_(std::make_unique<Art>(vfs, r))
{
	pickSeed_ = u32(time(nullptr));
	names_.load(vfs);
}
Game::~Game() = default;

void Game::bindMap()
{
	looks_.clear(), fx_.clear(), effects_.clear(), marks_.clear(), messages_.clear(), selection_.clear();
	for (auto &g : groups_) g.clear();
	fogV_.clear(), fogE_.clear();
	for (TexId *t : { &fogTex_, &waterTex_, &miniTex_ }) {
		if (*t) r_.release(*t);
		*t = 0;
	}
	scenes_.clear(), line_ = 0, ending_ = 0, flash_ = 0, rainAt_ = 0, hushed_.clear();
	lesson_.clear(), told_ = 0, slot_ = box_ = -1, met_.clear(), talk_ = {}, menu_ = kNoMenu, choosing_ = bookSchool_ = -1, waited_ = 1, loopPick_ = false, form_ = Form::Block, formTurn_ = 0, together_ = true;
	resultShown_ = false, themeIn_ = 0, panel_ = kNoPanel, paused_ = false, acc_ = 0, autoSave_ = 0;
	exit = Exit::None;
	if (tileSize_.empty()) tileSize_.resize(1);
	for (const MapTile &t : map_.tiles) {
		if (!t.code || tiles_.count(t.code)) continue;
		Image im = decodeImage(vfs_.read(t.code.str() + ".BMP"), false);
		TexId id = 0;
		if (im) id = r_.texture(im.w, im.h, Renderer::RGBA8, im.rgba.data(), true, false);
		tiles_[t.code] = id;
		if (size_t(id) >= tileSize_.size()) tileSize_.resize(size_t(id) + 1);
		if (im) tileSize_[size_t(id)] = { im.w, im.h };
	}
	Bytes mini(128 * 128 * 4, 255);
	for (size_t i = 0; i < 128 * 128 && i * 3 + 2 < map_.minimap.size(); i++)
		for (size_t c = 0; c < 3; c++) mini[i * 4 + c] = map_.minimap[i * 3 + c];
	miniTex_ = r_.texture(128, 128, Renderer::RGBA8, mini.data(), true, false);
	// Onde há água: máscara para o terreno animado.
	Bytes water(size_t(world.w * world.h));
	for (size_t i = 0; i < water.size(); i++) water[i] = world.ground[i] == kWater ? 255 : 0;
	waterTex_ = r_.texture(world.w, world.h, Renderer::R8, water.data(), true, false);
	r_.setVsync(s_.video.vsync);
	a_.volumes(s_.effects, s_.voices, s_.music);
	const size_t songs = a_.playlist({ "Ambient1.mp3", "Ambient2.mp3", "Ambient3.mp3", "Ambient4.mp3", "Ambient5.mp3", "Ambient6.mp3", "Ambient7.mp3" });
	if (!songs) say(tr("Sem música: falta a pasta Music na cópia do jogo", "No music: the Music folder is missing from your game copy", "Sin música: falta la carpeta Music en la copia del juego"), rgb(0xFFB060));
	layout();
	const Player &p = world.players[size_t(me)];
	centerOn(float(p.startX * kCellW), float(p.startY * kCellH));
}

bool Game::startMatch(const MatchConfig &m)
{
	Scenario map;
	return loadScenario(vfs_, m.map, map) && startMap(map, m);
}

bool Game::startMap(const Scenario &map, const MatchConfig &m)
{
	map_ = map;
	mapFile_ = m.map, mapBytes_ = m.map[0] == '@' ? vfs_.read(m.map) : Bytes(), me = m.me, quest = m.quest, guest = m.guest, prize = m.prize, trial = m.trial;
	if (!quest.title.empty()) map_.name = quest.title;
	if (!world.start(rules_, map_, setupOn(map_, m))) return false;
	session_ = std::to_string(i64(std::time(nullptr)));
	bindMap();
	if (quest.on()) say(goalText(), rgb(0xFFE080));
	return true;
}

namespace {
constexpr u32 kSlotMagic = 0x47485445; // "ETHG"
void put32(Bytes &b, u32 v)
{
	for (int i = 0; i < 4; i++) b.push_back(u8(v >> (8 * i)));
}
std::string clockText(i64 seconds)
{
	return seconds >= 3600 ? fmt("%d:%02d:%02d", int(seconds / 3600), int(seconds / 60 % 60), int(seconds % 60)) : fmt("%d:%02d", int(seconds / 60), int(seconds % 60));
}
} // namespace

bool Game::saveSlot(const std::string &slot)
{
	if (resultShown_ || ending_ || net || trial) return false;
	Bytes out;
	put32(out, kSlotMagic), put32(out, 3), put32(out, u32(me));
	for (const std::string *s : { &mapFile_, &quest.token, &quest.slot, &quest.title, &quest.text }) {
		put32(out, u32(s->size()));
		out.insert(out.end(), s->begin(), s->end());
	}
	put32(out, guest), put32(out, u32(prize));
	world.save(out);
	// O mapa de um jogador pode mudar ou sumir: a partida guarda o dela.
	const std::string own = user_ + "/saves/" + slot + ".scn";
	if (const Bytes d = mapFile_[0] == '@' ? mapBytes_ : Bytes(); d.empty()) ::remove(own.c_str());
	else if (!writeFile(own, d.data(), d.size())) return false;
	if (!writeFile(user_ + "/saves/" + slot + ".sav", out.data(), out.size())) return false;
	Ini meta;
	meta.set("map", map_.name);
	meta.set("time", clockText(world.now / kTicksPerSecond));
	meta.set("race", std::string(1, races()[size_t(world.players[size_t(me)].race)].letter));
	meta.set("raceName", races()[size_t(world.players[size_t(me)].race)].name);
	std::time_t now = std::time(nullptr);
	char when[32] = "";
	std::strftime(when, sizeof when, "%d/%m/%Y %H:%M", std::localtime(&now));
	meta.set("when", when);
	meta.set("stamp", std::to_string(i64(now)));
	meta.set("session", session_);
	meta.set("portrait", portrait);
	savesRead_ = false;
	return meta.save(user_ + "/saves/" + slot + ".ini");
}

struct Game::Loaded {
	World world;
	Scenario map;
	std::string file, session;
	Bytes own;
	Mission quest;
	int me = 0, prize = 0;
	bool guest = false;
};

bool Game::readSlot(const std::string &slot, Loaded &l) const
{
	const Bytes in = readFile(user_ + "/saves/" + slot + ".sav");
	if (in.size() < 16 || rd32(&in[0]) != kSlotMagic) return false;
	const u32 version = rd32(&in[4]), who = rd32(&in[8]);
	if (version < 1 || version > 3) return false;
	if (who >= kMaxPlayers) return false;
	size_t at = 12;
	Mission &q = l.quest;
	for (std::string *s : { &l.file, &q.token, &q.slot, &q.title, &q.text }) {
		if (version == 1 && s != &l.file) break; // 0.9.x: só o mapa, ainda sem campanha
		if (at + 4 > in.size()) return false;
		const size_t n = rd32(&in[at]);
		at += 4;
		if (n > 4096 || at + n > in.size()) return false;
		s->assign(reinterpret_cast<const char *>(in.data()) + at, n);
		at += n;
	}
	if (version > 2) {
		if (at + 8 > in.size()) return false;
		l.guest = rd32(&in[at]) != 0, l.prize = int(std::min(rd32(&in[at + 4]), 1000u)), at += 8;
	}
	Bytes &own = l.own;
	if (l.file[0] == '@') own = readFile(user_ + "/saves/" + slot + ".scn");
	if (own.empty() ? !loadScenario(vfs_, l.file, l.map) : !readScenario(vfs_, l.file, own, l.map)) return false;
	if (!own.empty()) packSides(l.map);
	else if (l.file[0] == '@') own = vfs_.read(l.file);
	if (!q.title.empty()) l.map.name = q.title;
	if (!l.world.load(rules_, Bytes(in.begin() + long(at), in.end())) || l.world.w != l.map.w || l.world.h != l.map.h) return false;
	l.world.refit(l.map);
	l.me = int(who), l.session = readMeta(slot).session;
	return true;
}

void Game::put(Loaded &&l)
{
	world = std::move(l.world);
	map_ = std::move(l.map), mapFile_ = l.file, mapBytes_ = std::move(l.own), me = l.me, quest = l.quest, guest = l.guest, prize = l.prize;
	session_ = l.session.empty() ? std::to_string(i64(std::time(nullptr))) : l.session;
	bindMap();
}

bool Game::loadSlot(const std::string &slot)
{
	Loaded l;
	if (!readSlot(slot, l)) return false;
	put(std::move(l));
	return true;
}

/// Uma partida de outra sessão abre como se viesse do aplicativo, com a arte dela carregada; a que está em curso fica guardada antes.
void Game::openSlot(const std::string &slot)
{
	Loaded l;
	panel_ = kNoPanel;
	if (!readSlot(slot, l)) return say(tr("Não foi possível carregar", "Could not load", "No se pudo cargar"), rgb(0xFF7A5A));
	if (l.session == session_ && l.file == mapFile_ && l.quest.token == quest.token) return put(std::move(l));
	nextPortrait = readMeta(slot).portrait;
	if (const std::string mine = ownSlot("auto"); mine != slot) saveSlot(mine);
	next = slot, exit = Exit::Load;
}

Game::Saved Game::readMeta(const std::string &slot) const
{
	Ini m;
	Saved s;
	if (!m.load(user_ + "/saves/" + slot + ".ini")) return s;
	s.slot = slot, s.map = m.str("map"), s.race = raceTitle((m.str("race") + " ")[0], m.str("raceName")), s.time = m.str("time"), s.when = m.str("when"), s.session = m.str("session");
	s.stamp = atoll(m.str("stamp").c_str()), s.portrait = std::clamp(m.num("portrait", -1), -1, 99);
	return s;
}

std::vector<Game::Saved> Game::savedGames() const
{
	namespace fs = std::filesystem;
	std::vector<Saved> all;
	std::error_code ec;
	for (fs::directory_iterator it(user_ + "/saves", ec), end; !ec && it != end; it.increment(ec))
		if (it->path().extension() == ".sav")
			if (Saved s = readMeta(it->path().stem().string()); !s.slot.empty()) all.push_back(s);
	std::sort(all.begin(), all.end(), [](const Saved &a, const Saved &b) { return a.stamp != b.stamp ? a.stamp > b.stamp : a.slot < b.slot; });
	return all;
}

/// Onde esta partida guarda o rápido ou o automático dela: cada sessão tem o seu, e as três últimas ficam.
std::string Game::ownSlot(const std::string &base) const
{
	std::string oldest;
	i64 least = 0;
	for (int i = 1; i <= 3; i++) {
		const std::string name = slotName(base) + (i > 1 ? "~" + std::to_string(i) : "");
		const Saved s = readMeta(name);
		if (s.slot.empty() || s.session == session_) return name;
		if (oldest.empty() || s.stamp < least) oldest = name, least = s.stamp;
	}
	return oldest;
}

std::string Game::slotTitle(const std::string &slot)
{
	const size_t dash = slot.find('-'), wave = slot.find('~');
	const std::string from = dash == std::string::npos ? "" : slot.substr(0, dash), base = slot.substr(from.empty() ? 0 : dash + 1, wave == std::string::npos ? wave : wave - (from.empty() ? 0 : dash + 1));
	std::string s = from.empty() ? "" : from == "tutorial" ? "Tutorial · " : fmt(tr("Campanha %d · ", "Campaign %d · ", "Campaña %d · "), atoi(from.c_str() + 4));
	s += base == "rapido" ? tr("Rápido", "Quick", "Rápido") : base == "auto" ? tr("Automático", "Automatic", "Automático") : fmt(tr("Posição %d", "Slot %d", "Ranura %d"), atoi(base.c_str()));
	return wave == std::string::npos ? s : s + " " + slot.substr(wave + 1);
}

void Game::dropSlot(const std::string &slot)
{
	for (const char *end : { ".sav", ".ini", ".scn" }) ::remove((user_ + "/saves/" + slot + end).c_str());
	savesRead_ = false;
}

void Game::quickSave()
{
	if (saveSlot(ownSlot("rapido"))) say(tr("Partida salva", "Game saved", "Partida guardada"), rgb(0xB8F090));
}

/// O rápido desta partida ou, se ela ainda não tem, o mais novo das outras.
void Game::quickLoad()
{
	if (net || trial || (resultShown_ && quest.on())) return;
	const Saved *best = nullptr;
	const std::vector<Saved> all = savedGames();
	for (const Saved &s : all)
		if (s.slot.rfind(slotName("rapido"), 0) == 0 && (!best || (s.session == session_ && best->session != session_))) best = &s;
	if (best) openSlot(best->slot);
	else say(tr("Não há jogo rápido salvo", "No quick save found", "No hay guardado rápido"), rgb(0xFFC060));
}

void Game::saveHero(bool won)
{
	if (heroSaved_ || demo || guest || trial || quest.on()) return; // na campanha o herói volta pelo result.ini
	const Player &p = world.players[size_t(me)];
	Ini h;
	h.load(user_ + "/hero.ini");
	writeHero(h, "", p.heroSetup, world.get(p.hero));
	if (!p.heroSetup.name.empty()) h.set("name", p.heroSetup.name);
	if (won && resultShown_) h.set("xp", h.num("xp") + prize);
	if (resultShown_) h.set(won ? "wins" : "losses", h.num(won ? "wins" : "losses") + 1), heroSaved_ = true;
	h.save(user_ + "/hero.ini");
}

void Game::finish(bool won)
{
	resultShown_ = true, won_ = won, ending_ = 0;
	panel_ = kResult;
	setMode(kNormal);
	a_.stopMusic();
	a_.play(won ? "Victory.wav" : "Defeat.wav", 1);
	themeIn_ = won ? 16.5 : 10; // a duração de cada vinheta
	saveHero(won);
	if (trial) return;
	Ini r;
	const Player &p = world.players[size_t(me)];
	r.set("won", int(won)), r.set("map", map_.name), r.set("seconds", world.now / kTicksPerSecond), r.set("kills", p.kills), r.set("lost", p.lost);
	if (quest.on()) {
		r.set("campaign", quest.token);
		writeHero(r, "hero.", p.heroSetup, world.get(p.hero));
		auto list = [&](const std::vector<Troop> &all, size_t most) {
			std::string s;
			for (size_t i = 0; i < all.size() && i < most; i++) s += fmt("%s%s:%d:%d:%d:", i ? "|" : "", all[i].code.str().c_str(), all[i].level, all[i].xp, all[i].tag) + all[i].name;
			return s;
		};
		r.set("retinue", list(won ? world.troopsOf(me, true) : p.survivors, 99));
		if (won) r.set("veterans", list(world.troopsOf(me, false), 12));
	}
	r.save(user_ + "/result.ini");
}

void Game::scrollStep(double dt)
{
	float dx = 0, dy = 0;
	const u8 *k = SDL_GetKeyboardState(nullptr);
	if (k && !(SDL_GetModState() & (KMOD_CTRL | KMOD_ALT))) {
		dx += float(k[SDL_SCANCODE_RIGHT]) - float(k[SDL_SCANCODE_LEFT]);
		dy += float(k[SDL_SCANCODE_DOWN]) - float(k[SDL_SCANCODE_UP]);
	}
	if (s_.edgeScroll && !s_.touch && !leftDown_ && !miniDrag_ && mx_ >= 0 && SDL_GetMouseFocus() && (SDL_GetWindowFlags(SDL_GetMouseFocus()) & SDL_WINDOW_INPUT_FOCUS)) {
		if (mx_ <= 2) dx -= 1;
		if (my_ <= 2) dy -= 1;
		if (mx_ >= float(r_.width()) - 3) dx += 1;
		if (my_ >= float(r_.height()) - 3) dy += 1;
	}
	if (dx == 0 && dy == 0) return;
	float v = 1100 * S * float(s_.scrollSpeed) / 100 / zoom() * float(dt);
	camX_ += dx * v, camY_ += dy * v;
	clampCamera();
}

void Game::frame(double dt)
{
	dt = std::min(dt, 0.25);
	real_ += dt;
	fps_ += (1 / std::max(dt, 0.0005) - fps_) * 0.05;
	if (themeIn_ > 0 && (themeIn_ -= dt) <= 0) a_.once(kThemeSong);
	layout();
	const bool live = online(); // em rede o tempo não para para ninguém
	bool stop = !live && (paused_ || panel_ != kNoPanel);
	a_.pause(false);
	if (live) clock_ += dt, netStep(dt);
	else if (!stop) {
		clock_ += dt * std::clamp(speed_, 0.5f, 2.f);
		acc_ += dt * speed_;
		for (int n = 0; acc_ >= 1.0 / kTicksPerSecond; n++) {
			if (n >= 10) {
				acc_ = 0;
				break;
			}
			acc_ -= 1.0 / kTicksPerSecond;
			world.tick();
			consumeEvents();
			if (!scenes_.empty() || ending_ || panel_ != kNoPanel) break;
		}
		autoSave_ += dt;
		if (autoSave_ > 300 && !demo) autoSave_ = 0, keep();
	}
	if (panel_ == kNoPanel && !scenes_.empty()) panel_ = kScene, lineAt_ = real_;
	if (panel_ == kNoPanel && ending_) finish(ending_ == 1);
	watchChests();
	if (panel_ == kNoPanel) scrollStep(dt);
	cleanSelection();
	tellLesson();
	// Segurar o dedo: caixa de seleção no mapa, explicação em cima de um botão.
	if (fingers_.size() == 1 && !longFired_) {
		double held = real_ - fingers_[0].t0;
		if (gesture_ == gTap && held > 0.32 && panel_ == kNoPanel && mode_ == kNormal) gesture_ = gBox, longFired_ = true;
		if (gesture_ == gUi && pressed_ && held > 0.45 && !candidate_.tipTitle.empty()) tip_ = candidate_, tipUntil_ = real_ + 60, longFired_ = true;
	}
	for (Mark &m : marks_) m.age += dt;
	std::erase_if(marks_, [](const Mark &m) { return m.age > 0.45; });

	if (!r_.begin()) return;
	clampCamera();
	drawWorld(stop ? 0 : dt);
	r_.beginUi();
	buttons_.clear(), solid_.clear();
	drawHud(dt);
	r_.end();
	live_.swap(buttons_);
}

// ---------------------------------------------------------------- seleção

void Game::cleanSelection()
{
	std::erase_if(selection_, [&](EntId id) {
		const Ent *e = world.get(id);
		return !e || e->hidden || (e->owner != me && !demo && !world.sees(me, *e) && e->kind == Kind::Unit);
	});
	if (selection_.empty()) menu_ = kNoMenu;
	bool own = false;
	for (EntId id : selection_)
		if (const Ent *e = world.get(id); e && e->owner == me) own = true;
	if (!own && mode_ != kNormal && mode_ != kAimSpawn) setMode(kNormal);
	if (const Ent *e = loopPick_ ? lead() : nullptr; loopPick_ && (!e || e->kind != Kind::Building)) loopPick_ = false;
}

bool Game::ownUnits() const
{
	for (EntId id : selection_)
		if (const Ent *e = world.get(id); e && e->owner == me && e->kind == Kind::Unit) return true;
	return false;
}

Ent *Game::lead()
{
	Ent *best = nullptr;
	int score = -1;
	for (EntId id : selection_) {
		Ent *e = world.get(id);
		if (!e || e->owner != me) continue;
		int v = e->kind == Kind::Building ? 0 : e->hero ? 1000 : world.unit(*e).general ? 500 : 10 + world.unit(*e).combat;
		if (v > score) score = v, best = e;
	}
	return best;
}

void Game::boxSelect(Rect r, bool add)
{
	float x0, y0, x1, y1;
	screenToWorld(r.x, r.y, x0, y0);
	screenToWorld(r.x + r.w, r.y + r.h, x1, y1);
	std::vector<EntId> units, houses;
	for (int i : world.alive) {
		const Ent &e = world.ents[size_t(i)];
		if (e.owner != me || e.hidden) continue;
		float x = float(e.x) / 256, y = float(e.y) / 256;
		if (e.kind == Kind::Unit) {
			y -= 12;
			if (x > x0 - 8 && x < x1 + 8 && y > y0 - 10 && y < y1 + 14) units.push_back(e.id);
		} else if (x > x0 && x < x1 && y + 40 > y0 && y < y1) houses.push_back(e.id);
	}
	std::vector<EntId> &got = units.empty() ? houses : units;
	if (units.empty() && houses.size() > 1) { // prédios: só os do mesmo tipo do primeiro
		Code first = world.codeOf(*world.get(houses[0]));
		std::erase_if(houses, [&](EntId id) { return world.codeOf(*world.get(id)) != first; });
	}
	if (!add) selection_.clear();
	for (EntId id : got)
		if (std::find(selection_.begin(), selection_.end(), id) == selection_.end()) selection_.push_back(id);
	if (add && !units.empty()) std::erase_if(selection_, [&](EntId id) { return world.get(id)->kind == Kind::Building; });
	menu_ = kNoMenu, page_ = 0;
	if (const Ent *e = got.empty() ? nullptr : lead(); e) {
		if (e->kind == Kind::Unit) voice(world.codeOf(*e), "Select", 4, e->id);
		else a_.play(world.codeOf(*e).str().substr(0, 3) + std::string(1, world.codeOf(*e)[3]) + ".wav", 0.7f);
	}
}

void Game::clickSelect(float sx, float sy, bool add, bool twice)
{
	EntId id = pick(sx, sy, true);
	const Ent *e = world.get(id);
	menu_ = kNoMenu, page_ = 0;
	if (!e) {
		if (!add) selection_.clear();
		return;
	}
	if (twice && e->owner == me) {
		Code c = world.codeOf(*e);
		float x0, y0, x1, y1;
		screenToWorld(0, 0, x0, y0), screenToWorld(float(r_.width()), float(r_.height()), x1, y1);
		if (!add) selection_.clear();
		for (int i : world.alive) {
			const Ent &o = world.ents[size_t(i)];
			float x = float(o.x) / 256, y = float(o.y) / 256;
			if (o.owner == me && !o.hidden && world.codeOf(o) == c && x > x0 && x < x1 && y > y0 && y < y1 && std::find(selection_.begin(), selection_.end(), o.id) == selection_.end())
				selection_.push_back(o.id);
		}
		return;
	}
	if (add && e->owner == me) {
		auto it = std::find(selection_.begin(), selection_.end(), id);
		if (it != selection_.end()) selection_.erase(it);
		else {
			std::erase_if(selection_, [&](EntId o) { return !world.get(o) || world.get(o)->owner != me || world.get(o)->kind != e->kind; });
			selection_.push_back(id);
		}
	} else selection_ = { id };
	if (e->owner == me && e->kind == Kind::Unit) voice(world.codeOf(*e), "Select", 4, id);
	else if (e->kind == Kind::Building) {
		std::string code = world.codeOf(*e).str();
		if (!a_.play(code + ".wav", 0.7f, 0, 1)) a_.play(code.substr(0, 3) + "X.wav", 0.7f, 0, 1) || a_.play("Click1.wav", 0.6f);
	}
}

void Game::deselect()
{
	selection_.clear();
	setMode(kNormal);
	menu_ = kNoMenu, addMode_ = boxMode_ = false, page_ = 0;
}

void Game::selectArmy()
{
	selection_.clear();
	for (int i : world.alive) {
		const Ent &e = world.ents[size_t(i)];
		if (e.owner == me && e.kind == Kind::Unit && !e.hidden && !(world.unit(e).abilities & kBuilder)) selection_.push_back(e.id);
	}
	menu_ = kNoMenu;
	if (Ent *e = lead()) voice(world.codeOf(*e), "Select", 4);
}

void Game::selectIdleBuilder()
{
	std::vector<EntId> idle, all;
	for (int i : world.alive) {
		const Ent &e = world.ents[size_t(i)];
		if (e.owner != me || e.kind != Kind::Unit || e.hidden || !(world.unit(e).abilities & kBuilder)) continue;
		all.push_back(e.id);
		if (e.order.act == Act::Idle || e.order.act == Act::Hold) idle.push_back(e.id);
	}
	std::vector<EntId> &from = idle.empty() ? all : idle;
	if (from.empty()) {
		say(tr("Nenhum construtor livre", "No idle builder", "Ningún constructor libre"), rgb(0xFFC060));
		return;
	}
	auto it = selection_.size() == 1 ? std::find(from.begin(), from.end(), selection_[0]) : from.end();
	EntId next = it == from.end() || it + 1 == from.end() ? from[0] : *(it + 1);
	selection_ = { next };
	menu_ = kNoMenu;
	const Ent *e = world.get(next);
	centerOn(float(e->x) / 256, float(e->y) / 256);
	voice(world.codeOf(*e), "Select", 4);
}

void Game::selectHero(bool center)
{
	const Ent *e = world.get(world.players[size_t(me)].hero);
	if (!e) {
		int left = (world.players[size_t(me)].heroBack - world.now) / kTicksPerSecond;
		say(left > 0 ? fmt(tr("Seu herói volta em %d s", "Your hero returns in %d s", "Tu héroe vuelve en %d s"), left) : std::string(tr("Você está sem herói", "You have no hero", "No tienes héroe")), rgb(0xFFC060));
		return;
	}
	if (e->hidden) {
		say(tr("O herói está dentro de um prédio", "The hero is inside a building", "El héroe está dentro de un edificio"), rgb(0xFFC060));
		return;
	}
	bool already = selection_.size() == 1 && selection_[0] == e->id;
	selection_ = { e->id };
	menu_ = kNoMenu;
	if (center || already) centerOn(float(e->x) / 256, float(e->y) / 256);
	voice(world.codeOf(*e), "Select", 4);
}

// ---------------------------------------------------------------- ordens

void Game::issue(Cmd c)
{
	c.player = u8(me);
	if (online()) { // a ordem volta da sala no turno em que vale, para todos ao mesmo tempo
		if (net->started) net->order(c);
		return;
	}
	world.events.clear();
	world.command(c);
	consumeEvents();
	world.events.clear();
}

void Game::unitOrder(Act a, EntId target, int cx, int cy, bool queued)
{
	Cmd c;
	c.order.act = a, c.order.target = target, c.order.x = i16(cx), c.order.y = i16(cy);
	c.order.arg = a == Act::Follow && mode_ == kAimGuard;
	c.queued = queued, c.form = form_, c.turn = formTurn_, c.together = together_;
	for (EntId id : selection_)
		if (const Ent *e = world.get(id); e && e->owner == me && e->kind == Kind::Unit) c.ids.push_back(id);
	if (c.ids.empty()) return;
	Color m = a == Act::Attack || a == Act::AttackMove ? rgb(0xFF5A40) : a == Act::Convert || a == Act::Enter || a == Act::Repair ? rgb(0xFFE070) : rgb(0x70FF80);
	const Ent *t = world.get(target);
	marks_.push_back({ t ? float(t->x) / 256 : float(cx * kCellW + 16), t ? float(t->y) / 256 + (t->kind == Kind::Building ? float(world.build(*t).h * 12) : 4) : float(cy * kCellH + 12), 0, m });
	issue(c);
	if (Ent *e = lead()) voice(world.codeOf(*e), "Order", 4);
}

void Game::smart(float sx, float sy, bool queued)
{
	float wx, wy;
	screenToWorld(sx, sy, wx, wy);
	int cx = std::clamp(int(std::floor(wx / kCellW)), 0, world.w - 1), cy = std::clamp(int(std::floor(wy / kCellH)), 0, world.h - 1);
	EntId id = pick(sx, sy, false);
	const Ent *t = world.get(id);
	if (!ownUnits()) {
		// Prédios: ponto de reunião.
		Cmd c;
		c.type = CmdType::Rally;
		for (EntId s : selection_)
			if (const Ent *e = world.get(s); e && e->owner == me && e->kind == Kind::Building) c.ids.push_back(s);
		if (c.ids.empty()) return;
		c.order.act = Act::Move, c.order.x = i16(cx), c.order.y = i16(cy);
		if (t && t->kind == Kind::Building && t->owner == me && world.build(*t).mine >= 0) c.order.act = Act::Enter, c.order.target = id;
		marks_.push_back({ wx, wy, 0, rgb(0xFFE070) });
		a_.play("Click1.wav", 0.6f);
		issue(c);
		return;
	}
	bool builder = false, raiser = false, converter = false;
	EntId hero = 0;
	for (EntId s : selection_)
		if (const Ent *e = world.get(s); e && e->owner == me && e->kind == Kind::Unit) {
			builder |= (world.unit(*e).abilities & kBuilder) != 0, raiser |= world.raises(*e);
			converter |= (world.unit(*e).abilities & kConverter) != 0;
			if (e->hero) hero = s;
		}
	const auto heroOnly = [&](Act act, EntId target, int x, int y) { // só o herói vai; o resto do grupo fica
		const std::vector<EntId> all = selection_;
		selection_ = { hero };
		unitOrder(act, target, x, y, queued);
		selection_ = all;
	};
	if (hero && !t)
		if (const Chest *c = chestNear(wx, wy)) {
			if (world.reaches(me, *c)) return openBox(*c);
			return heroOnly(Act::Move, 0, c->cx, c->cy);
		}
	if (t && std::find(selection_.begin(), selection_.end(), id) == selection_.end()) {
		if (t->kind == Kind::Building) {
			const BuildDef &b = world.build(*t);
			if (b.shrine || b.shop) {
				if (hero) return heroOnly(Act::Visit, id, cx, cy);
				say(b.shop ? tr("Só o herói faz compras", "Only the hero can shop", "Solo el héroe puede comprar") : tr("Só o herói recebe missões", "Only the hero takes quests", "Solo el héroe recibe misiones"), rgb(0xFFC060));
				return;
			}
			if (t->owner == me) {
				if (raiser && (!t->built || t->hp < t->maxHp)) return unitOrder(Act::Repair, id, cx, cy, queued);
				if ((builder && b.mine >= 0) || b.garrison) return unitOrder(Act::Enter, id, cx, cy, queued);
			} else if (b.mine >= 0 && !world.allied(me, t->owner)) {
				if (converter) return unitOrder(Act::Convert, id, cx, cy, queued);
				if (t->owner != kNeutral) return unitOrder(Act::Attack, id, cx, cy, queued);
				say(tr("Só heróis e generais convertem minas", "Only heroes and generals convert mines", "Solo héroes y generales convierten minas"), rgb(0xFFC060));
			} else if (t->owner == kNeutral) {
				if (converter && world.convertible(me, *t)) return unitOrder(Act::Convert, id, cx, cy, queued);
			}
		}
		if (!world.allied(me, t->owner) && (t->owner != kNeutral || (t->kind == Kind::Building && world.build(*t).lair))) return unitOrder(Act::Attack, id, cx, cy, queued);
		if (t->owner == me && t->kind == Kind::Unit && t->hero) return unitOrder(Act::Follow, id, cx, cy, queued);
	}
	unitOrder(Act::Move, 0, cx, cy, queued);
}

void Game::ghostCell(int &cx, int &cy) const
{
	float wx, wy;
	screenToWorld(mx_, my_, wx, wy);
	int def = rules_.build(placing_), h = def < 0 ? 1 : rules_.builds[size_t(def)].h;
	cx = int(std::floor(wx / kCellW)), cy = int(std::floor(wy / kCellH)) - h / 2;
}

void Game::place(bool keep)
{
	int cx, cy;
	ghostCell(cx, cy);
	if (mode_ == kAimWall) {
		if (!world.in(cx, cy)) return;
		if (wallFrom_ < 0) {
			wallFrom_ = int(world.at(cx, cy));
			a_.play("Click1.wav", 0.6f);
			return;
		}
		const std::vector<Piece> line = wallLine(cx, cy);
		Cmd c;
		for (EntId id : selection_)
			if (const Ent *e = world.get(id); e && e->owner == me && e->kind == Kind::Unit && (world.unit(*e).abilities & kBuilder)) c.ids.push_back(id);
		bool first = true;
		for (const Piece &p : line) {
			if (!world.fits(p.code, p.x, p.y, me)) continue;
			c.order.act = Act::Build, c.order.code = p.code, c.order.x = i16(p.x), c.order.y = i16(p.y);
			c.queued = !first;
			first = false;
			issue(c);
		}
		a_.play(first ? "Error.wav" : "Build.wav", 0.7f);
		if (keep) wallFrom_ = int(world.at(line.back().x, line.back().y));
		else setMode(kNormal);
		return;
	}
	if (!world.fits(placing_, cx, cy, me, 0, turned_)) {
		say(tr("Não há espaço para construir ali", "No room to build there", "No hay espacio para construir ahí"), rgb(0xFFC060));
		a_.play("Error.wav", 0.6f);
		return;
	}
	Cmd c;
	c.order.act = Act::Build, c.order.code = placing_, c.order.x = i16(cx), c.order.y = i16(cy), c.order.arg = turned_;
	c.queued = keep;
	for (EntId id : selection_)
		if (const Ent *e = world.get(id); e && e->owner == me && world.raises(*e, placing_)) c.ids.push_back(id);
	issue(c);
	a_.play("Build.wav", 0.7f);
	if (!keep) setMode(kNormal), menu_ = kNoMenu;
}

std::vector<Game::Piece> Game::wallLine(int cx, int cy) const
{
	const int def = rules_.build(placing_);
	if (def < 0) return {};
	const BuildDef &b = rules_.builds[size_t(def)];
	auto piece = [&](int k) {
		const std::string base = placing_.str();
		const Code c(base.substr(0, 3) + char('0' + k));
		const int d = base[3] == '0' ? rules_.build(c) : -1; // há raças com uma peça só
		return d >= 0 && rules_.builds[size_t(d)].wall ? c : placing_;
	};
	if (wallFrom_ < 0) return { { piece(wallPiece_), cx, cy } };
	const int sx = wallFrom_ % world.w, sy = wallFrom_ / world.w, dx = cx - sx, dy = cy - sy;
	const bool flat = std::abs(dx) >= std::abs(dy) * 2, tall = std::abs(dy) > std::abs(dx) * 2;
	const int n = std::min(30, flat ? std::abs(dx) / b.w : tall ? std::abs(dy) / b.h : std::max(std::abs(dx) / b.w, std::abs(dy) / b.h));
	if (!n) return { { piece(wallPiece_), sx, sy } };
	std::vector<Piece> out;
	for (int i = 0; i <= n; i++) {
		const int kind = i == 0 || i == n ? 0 : flat ? 1 : tall ? 2 : 0;
		out.push_back({ piece(kind), tall ? sx : sx + (dx < 0 ? -b.w : b.w) * i, flat ? sy : sy + (dy < 0 ? -b.h : b.h) * i });
	}
	return out;
}

void Game::turn()
{
	if (mode_ == kAimWall) wallPiece_ = (wallPiece_ + 1) % 3;
	else turned_ = !turned_;
	a_.play("Click1.wav", 0.6f);
}

void Game::convertHere()
{
	Cmd c;
	c.order.act = Act::Convert;
	std::vector<EntId> able;
	for (EntId id : selection_)
		if (const Ent *e = world.get(id); e && e->owner == me && e->kind == Kind::Unit && !e->hidden && (world.unit(*e).abilities & kConverter)) able.push_back(id);
	if (able.empty())
		if (const Ent *h = world.get(world.players[size_t(me)].hero); h && !h->hidden) able = selection_ = { h->id };
	if (able.empty()) return;
	for (EntId id : able)
		for (int i : world.alive)
			if (const Ent &b = world.ents[size_t(i)]; world.convertible(me, b) && world.commands(*world.get(id), b)) {
				c.ids.push_back(id);
				break;
			}
	if (c.ids.empty()) {
		say(tr("Nada para converter no raio: escolha um alvo", "Nothing to convert in the radius: pick a target", "Nada que convertir en el radio: elige un objetivo"), rgb(0xFFC060));
		setMode(kAimConvert);
		return;
	}
	setMode(kNormal);
	issue(c);
	a_.play("Click1.wav", 0.6f);
}

void Game::aimAt(float sx, float sy, bool queued)
{
	float wx, wy;
	screenToWorld(sx, sy, wx, wy);
	int cx = std::clamp(int(std::floor(wx / kCellW)), 0, world.w - 1), cy = std::clamp(int(std::floor(wy / kCellH)), 0, world.h - 1);
	EntId id = pick(sx, sy, mode_ == kAimRepair || mode_ == kAimEnter);
	const Ent *t = world.get(id);
	auto wrong = [&](const char *msg) {
		say(msg, rgb(0xFFC060));
		a_.play("Error.wav", 0.6f);
	};
	switch (mode_) {
	case kPlace:
	case kAimWall: place(queued); return;
	case kAimMove: unitOrder(Act::Move, 0, cx, cy, queued); break;
	case kAimAttack:
		if (t && t->owner != me) unitOrder(Act::Attack, id, cx, cy, queued);
		else unitOrder(Act::AttackMove, 0, cx, cy, queued);
		break;
	case kAimPatrol: unitOrder(Act::Patrol, 0, cx, cy, queued); break;
	case kAimGuard:
		if (!t || !world.allied(me, t->owner) || std::find(selection_.begin(), selection_.end(), id) != selection_.end()) return wrong(tr("Escolha outra tropa ou um prédio do seu lado", "Pick another troop or a building on your side", "Elige otra tropa o un edificio de tu bando"));
		unitOrder(Act::Follow, id, cx, cy, queued);
		menu_ = kNoMenu;
		break;
	case kAimRepair:
		if (!t || t->kind != Kind::Building || !world.allied(me, t->owner)) return wrong(tr("Escolha um prédio seu", "Pick one of your buildings", "Elige un edificio tuyo"));
		unitOrder(Act::Repair, id, cx, cy, queued);
		break;
	case kAimConvert:
		if (!t || !world.convertible(me, *t)) return wrong(tr("Escolha uma mina ou prédio que não seja seu; torres e muros não se convertem", "Pick a mine or building you don't own; towers and walls can't be converted", "Elige una mina o edificio ajeno; torres y muros no se convierten"));
		unitOrder(Act::Convert, id, cx, cy, queued);
		break;
	case kAimEnter:
		if (!t || t->kind != Kind::Building || t->owner != me) return wrong(tr("Escolha um prédio seu", "Pick one of your buildings", "Elige un edificio tuyo"));
		unitOrder(Act::Enter, id, cx, cy, queued);
		break;
	case kAimRally: {
		setMode(kNormal);
		Cmd c;
		c.type = CmdType::Rally;
		for (EntId s : selection_)
			if (const Ent *e = world.get(s); e && e->owner == me && e->kind == Kind::Building) c.ids.push_back(s);
		c.order.act = t && t->owner == me && t->kind == Kind::Building && world.build(*t).mine >= 0 ? Act::Enter : Act::Move;
		c.order.target = c.order.act == Act::Enter ? id : 0;
		c.order.x = i16(cx), c.order.y = i16(cy);
		marks_.push_back({ wx, wy, 0, rgb(0xFFE070) });
		issue(c);
		break;
	}
	case kAimSpawn: {
		Cmd c;
		c.type = CmdType::Cheat, c.arg = chSpawn, c.code = spawnCode_, c.x = cx, c.y = cy, c.order.arg = u8(spawnCount_);
		issue(c);
		return; // continua criando até cancelar
	}
	default: break;
	}
	if (!queued) setMode(kNormal);
}

// ---------------------------------------------------------------- entrada

bool Game::solid(float x, float y) const
{
	for (const Rect &r : solid_)
		if (r.has(x, y)) return true;
	return false;
}

bool Game::pressUi(float x, float y, bool)
{
	for (size_t i = live_.size(); i-- > 0;) {
		const Button b = live_[i];
		if (!b.r.has(x, y)) continue;
		if (b.id >= bSliderBase) {
			sliderId_ = b.id, sliderRect_ = b.r;
			adjust(b.id, (x - b.r.x) / b.r.w);
			return true;
		}
		press(b);
		return true;
	}
	return solid(x, y) && !mini_.has(x, y); // o clique no minimapa leva a câmera
}

void Game::miniClick(float x, float y, bool order)
{
	float k = std::clamp((x - mini_.x) / mini_.w, 0.f, 1.f), q = std::clamp((y - mini_.y) / mini_.h, 0.f, 1.f);
	float wx = k * float(world.w * kCellW), wy = q * float(world.h * kCellH);
	if (!order) {
		centerOn(wx, wy);
		return;
	}
	int cx = std::min(world.w - 1, int(wx / kCellW)), cy = std::min(world.h - 1, int(wy / kCellH));
	unitOrder(mode_ == kAimAttack ? Act::AttackMove : mode_ == kAimPatrol ? Act::Patrol : Act::Move, 0, cx, cy, false);
	setMode(kNormal);
}

void Game::fingerDown(i64 id, float x, float y)
{
	fingers_.push_back({ id, x, y, x, y, real_ });
	if (fingers_.size() == 1) {
		mx_ = x, my_ = y;
		longFired_ = false, pressed_ = false, tipUntil_ = 0;
		for (size_t i = live_.size(); i-- > 0;)
			if (live_[i].r.has(x, y)) {
				candidate_ = live_[i];
				if (candidate_.id >= bSliderBase) {
					sliderId_ = candidate_.id, sliderRect_ = candidate_.r, gesture_ = gSlider;
					adjust(sliderId_, (x - sliderRect_.x) / sliderRect_.w);
				} else gesture_ = gUi, pressed_ = true;
				return;
			}
		if (mini_.has(x, y) && panel_ == kNoPanel) {
			gesture_ = gMini;
			if (mode_ == kAimAttack || mode_ == kAimMove || mode_ == kAimPatrol) miniClick(x, y, true), gesture_ = gUi;
			else miniClick(x, y, false);
			return;
		}
		if (panel_ != kNoPanel || solid(x, y)) {
			gesture_ = gUi;
			return;
		}
		if (mode_ == kPlace || mode_ == kAimWall) {
			gesture_ = gPlace;
			return;
		}
		gesture_ = boxMode_ ? gBox : gTap;
		return;
	}
	if (fingers_.size() == 2 && gesture_ != gUi && gesture_ != gSlider && gesture_ != gMini) {
		gesture_ = gPinch;
		pinch0_ = std::max(20.f, std::hypot(fingers_[0].x - fingers_[1].x, fingers_[0].y - fingers_[1].y));
		zoom0_ = zoom();
	}
}

void Game::fingerMove(i64 id, float x, float y)
{
	for (Finger &f : fingers_) {
		if (f.id != id) continue;
		float dx = x - f.x, dy = y - f.y;
		const bool first = &f == &fingers_[0];
		if (gesture_ == gPinch && fingers_.size() >= 2) {
			const float cx0 = (fingers_[0].x + fingers_[1].x) / 2, cy0 = (fingers_[0].y + fingers_[1].y) / 2;
			f.x = x, f.y = y;
			const float cx = (fingers_[0].x + fingers_[1].x) / 2, cy = (fingers_[0].y + fingers_[1].y) / 2;
			camX_ -= (cx - cx0) / zoom(), camY_ -= (cy - cy0) / zoom();
			float dist = std::max(20.f, std::hypot(fingers_[0].x - fingers_[1].x, fingers_[0].y - fingers_[1].y));
			zoomTo(zoom0_ * dist / pinch0_, cx, cy);
			return;
		}
		f.x = x, f.y = y;
		if (!first) return;
		mx_ = x, my_ = y;
		if (gesture_ == gTap && std::hypot(x - f.x0, y - f.y0) > 14 * S) {
			gesture_ = s_.dragSelects ? gBox : gPan;
			dx = x - f.x0, dy = y - f.y0;
		}
		if (gesture_ == gPan) camX_ -= dx / zoom(), camY_ -= dy / zoom(), clampCamera();
		else if (gesture_ == gMini) miniClick(x, y, false);
		else if (gesture_ == gSlider) adjust(sliderId_, (x - sliderRect_.x) / sliderRect_.w);
		else if (gesture_ == gUi && pressed_ && !candidate_.r.has(x, y)) pressed_ = false, tipUntil_ = 0;
		return;
	}
}

void Game::fingerUp(i64 id, float x, float y)
{
	auto it = std::find_if(fingers_.begin(), fingers_.end(), [&](const Finger &f) { return f.id == id; });
	if (it == fingers_.end()) return;
	const Finger f = *it;
	const bool first = it == fingers_.begin();
	fingers_.erase(it);
	if (!first && !fingers_.empty()) return;
	Gesture g = gesture_;
	if (!fingers_.empty()) {
		if (g == gPinch) gesture_ = gPan; // continua movendo com o dedo que ficou
		return;
	}
	gesture_ = gNone;
	tipUntil_ = 0;
	switch (g) {
	case gUi:
		if (pressed_ && !longFired_) press(candidate_);
		pressed_ = false;
		break;
	case gSlider: sliderId_ = 0; break;
	case gPlace:
		mx_ = x, my_ = y;
		// Um segundo toque no mesmo lugar confirma.
		if (std::hypot(x - lastX_, y - lastY_) < 40 * S && real_ - lastClick_ < 1.2 && std::hypot(x - f.x0, y - f.y0) < 14 * S) place(false), lastClick_ = -10;
		else lastClick_ = real_, lastX_ = x, lastY_ = y;
		break;
	case gBox: {
		Rect r { std::min(f.x0, x), std::min(f.y0, y), std::fabs(x - f.x0), std::fabs(y - f.y0) };
		boxMode_ = false;
		if (r.w > 10 * S || r.h > 10 * S) boxSelect(r, addMode_);
		break;
	}
	case gTap: {
		if (mode_ != kNormal) {
			aimAt(x, y, addMode_);
			break;
		}
		bool twice = real_ - lastClick_ < 0.35 && std::hypot(x - lastX_, y - lastY_) < 40 * S;
		lastClick_ = real_, lastX_ = x, lastY_ = y;
		EntId hit = pick(x, y, true);
		const Ent *e = world.get(hit);
		if (e && e->owner == me && twice) {
			clickSelect(x, y, addMode_, true);
			break;
		}
		bool units = ownUnits();
		if (e && e->owner == me && !addMode_ && units && e->kind == Kind::Building) {
			bool builder = false, raiser = false;
			for (EntId s : selection_)
				if (const Ent *u = world.get(s); u && u->kind == Kind::Unit) builder |= (world.unit(*u).abilities & kBuilder) != 0, raiser |= world.raises(*u);
			if ((raiser && !e->built) || (builder && (e->hp < e->maxHp || world.build(*e).mine >= 0))) {
				smart(x, y, false);
				break;
			}
		}
		if (e && e->owner == me) clickSelect(x, y, addMode_, false);
		else if (units) smart(x, y, addMode_);
		else clickSelect(x, y, false, false);
		break;
	}
	default: break;
	}
}

void Game::event(const SDL_Event &e)
{
	const float W = float(r_.width()), H = float(r_.height());
	if (typeEvent(e)) return;
	switch (e.type) {
	case SDL_FINGERDOWN: s_.touch = true; fingerDown(e.tfinger.fingerId, e.tfinger.x * W, e.tfinger.y * H); return;
	case SDL_FINGERMOTION: fingerMove(e.tfinger.fingerId, e.tfinger.x * W, e.tfinger.y * H); return;
	case SDL_FINGERUP: fingerUp(e.tfinger.fingerId, e.tfinger.x * W, e.tfinger.y * H); return;
	case SDL_MOUSEMOTION: {
		if (e.motion.which == SDL_TOUCH_MOUSEID) return;
		float x = float(e.motion.x), y = float(e.motion.y), dx = x - mx_, dy = y - my_;
		mx_ = x, my_ = y;
		if (sliderId_) adjust(sliderId_, (x - sliderRect_.x) / sliderRect_.w);
		else if (miniDrag_) miniClick(x, y, false);
		else if (middle_) camX_ -= dx / zoom(), camY_ -= dy / zoom(), clampCamera();
		else if (leftDown_ && !dragging_ && std::hypot(x - downX_, y - downY_) > 6 * S) dragging_ = true;
		return;
	}
	case SDL_MOUSEBUTTONDOWN: {
		if (e.button.which == SDL_TOUCH_MOUSEID) return;
		mx_ = float(e.button.x), my_ = float(e.button.y);
		const bool shift = SDL_GetModState() & KMOD_SHIFT;
		if (e.button.button == SDL_BUTTON_LEFT) {
			if (pressUi(mx_, my_, false)) return;
			if (panel_ != kNoPanel) return;
			if (mini_.has(mx_, my_)) {
				if (mode_ == kAimAttack || mode_ == kAimMove || mode_ == kAimPatrol) miniClick(mx_, my_, true);
				else miniDrag_ = true, miniClick(mx_, my_, false);
				return;
			}
			if (mode_ != kNormal) {
				aimAt(mx_, my_, shift);
				return;
			}
			leftDown_ = true, dragging_ = false, downX_ = mx_, downY_ = my_;
		} else if (e.button.button == SDL_BUTTON_RIGHT) {
			if (panel_ != kNoPanel) return;
			for (size_t i = live_.size(); i-- > 0;)
				if (live_[i].r.has(mx_, my_)) {
					if (live_[i].id == bQueue) press(Button(live_[i]));
					if (live_[i].id == bProduce && rules_.unit(live_[i].code) >= 0) loopPick_ = true, press(Button(live_[i]));
					return;
				}
			if (mini_.has(mx_, my_)) {
				if (ownUnits()) miniClick(mx_, my_, true);
				return;
			}
			if (solid(mx_, my_)) return;
			if (mode_ != kNormal) setMode(kNormal);
			else smart(mx_, my_, shift);
		} else if (e.button.button == SDL_BUTTON_MIDDLE) middle_ = true;
		return;
	}
	case SDL_MOUSEBUTTONUP: {
		if (e.button.which == SDL_TOUCH_MOUSEID) return;
		mx_ = float(e.button.x), my_ = float(e.button.y);
		if (e.button.button == SDL_BUTTON_MIDDLE) middle_ = false;
		if (e.button.button != SDL_BUTTON_LEFT) return;
		if (sliderId_ && onSettings) onSettings();
		sliderId_ = 0, miniDrag_ = false;
		if (!leftDown_) return;
		leftDown_ = false;
		const bool add = SDL_GetModState() & (KMOD_SHIFT | KMOD_CTRL);
		if (dragging_) boxSelect({ std::min(downX_, mx_), std::min(downY_, my_), std::fabs(mx_ - downX_), std::fabs(my_ - downY_) }, add);
		else {
			bool twice = real_ - lastClick_ < 0.32 && std::hypot(mx_ - lastX_, my_ - lastY_) < 12 * S;
			lastClick_ = real_, lastX_ = mx_, lastY_ = my_;
			clickSelect(mx_, my_, add, twice);
		}
		dragging_ = false;
		return;
	}
	case SDL_MOUSEWHEEL: {
		if (panel_ != kNoPanel) return;
		if (mx_ < 0) mx_ = float(r_.width()) / 2, my_ = float(r_.height()) / 2;
		zoomTo(zoom() * (e.wheel.y > 0 ? 1.12f : 1 / 1.12f), mx_, my_);
		return;
	}
	case SDL_KEYDOWN: key(e.key.keysym.sym, e.key.keysym.mod); return;
	default: return;
	}
}

void Game::key(int sym, int mods)
{
	const bool ctrl = mods & KMOD_CTRL, shift = mods & KMOD_SHIFT;
	if (panel_ == kScene) {
		if (sym == SDLK_ESCAPE || sym == SDLK_AC_BACK) nextLine(true);
		else if (sym == SDLK_SPACE || sym == SDLK_RETURN || sym == SDLK_KP_ENTER) nextLine(false);
		return;
	}
	if (sym == SDLK_ESCAPE || sym == SDLK_AC_BACK) {
		if (panel_ == kResult) return;
		if (panel_ == kNoPanel && mode_ != kNormal) setMode(kNormal);
		else if (panel_ == kNoPanel && loopPick_) loopPick_ = false;
		else if (panel_ == kNoPanel && menu_) menu_ = kNoMenu;
		else if (panel_ == kNoPanel && sym == SDLK_AC_BACK && !selection_.empty()) deselect(); // no celular, voltar primeiro solta a seleção
		else if (panel_ == kNoPanel) panel_ = kMenu;
		else if (panel_ == kMenu || panel_ == kCheats || panel_ == kHero || panel_ == kGoals || panel_ == kTrade || panel_ >= kBagPanel) panel_ = kNoPanel;
		else panel_ = panel_ == kSpawn ? kCheats : kMenu;
		if (onSettings) onSettings();
		return;
	}
	if (sym == SDLK_F10 && cheats() && panel_ != kResult) {
		panel_ = panel_ == kCheats ? kNoPanel : kCheats;
		return;
	}
	if (panel_ == kBagPanel || panel_ == kShop || panel_ == kGoals) { // as mesmas teclas fecham
		if ((panel_ == kGoals ? sym == SDLK_F4 : sym == SDLK_i)) panel_ = kNoPanel;
		else if (panel_ != kGoals && (sym == SDLK_h || sym == SDLK_m)) drink(sym == SDLK_h ? kHealing : kEnergy);
	}
	if ((panel_ == kHero && sym == SDLK_F6) || (panel_ == kBook && sym == SDLK_F7)) return void(panel_ = kNoPanel);
	if (panel_ == kQuest && (sym == SDLK_j || sym == SDLK_RETURN)) panel_ = kNoPanel;
	if (panel_ != kNoPanel) return;
	switch (sym) {
	case SDLK_F1: selectHero(false); return;
	case SDLK_r: // como no jogo original; com uma construção na mão, vira a construção
		if (mode_ == kPlace || mode_ == kAimWall) turn();
		else radius_ = !radius_;
		return;
	case SDLK_F4: panel_ = kGoals; return;
	case SDLK_F2: selectIdleBuilder(); return;
	case SDLK_F3: selectArmy(); return;
	case SDLK_RETURN:
	case SDLK_KP_ENTER:
		if (online()) startTyping();
		return;
	case SDLK_F5: quickSave(); return;
	case SDLK_F6: panel_ = kHero; return;
	case SDLK_F7: panel_ = kBook; return;
	case SDLK_F9:
		quickLoad();
		return;
	case SDLK_PAUSE:
	case SDLK_p: paused_ = !paused_ && !online(); return;
	case SDLK_SPACE:
		if (alarmX_ >= 0) centerOn(float(alarmX_) / 256, float(alarmY_) / 256);
		return;
	case SDLK_PLUS:
	case SDLK_EQUALS:
	case SDLK_KP_PLUS: press({ {}, bFaster, 0, {}, {}, {}, 0, true }); return;
	case SDLK_MINUS:
	case SDLK_KP_MINUS: press({ {}, bSlower, 0, {}, {}, {}, 0, true }); return;
	case SDLK_DELETE: press({ {}, bDemolish, 0, {}, {}, {}, 0, true }); return;
	default: break;
	}
	if (sym >= SDLK_0 && sym <= SDLK_9) {
		size_t g = size_t(sym - SDLK_0);
		if (ctrl) {
			groups_[g].clear();
			for (EntId id : selection_)
				if (const Ent *e = world.get(id); e && e->owner == me) groups_[g].push_back(id);
			return;
		}
		std::erase_if(groups_[g], [&](EntId id) { return !world.get(id) || world.get(id)->owner != me; });
		if (groups_[g].empty()) return;
		if (shift) {
			for (EntId id : groups_[g])
				if (std::find(selection_.begin(), selection_.end(), id) == selection_.end()) selection_.push_back(id);
		} else selection_ = groups_[g];
		menu_ = kNoMenu;
		if (lastGroup_ == int(g) && real_ - lastGroupAt_ < 0.4)
			if (const Ent *e = world.get(selection_[0])) centerOn(float(e->x) / 256, float(e->y) / 256);
		lastGroup_ = int(g), lastGroupAt_ = real_;
		return;
	}
	if (ctrl) {
		if (sym == SDLK_a) selectArmy();
		if (sym == SDLK_c) convertHere();
		return;
	}
	for (const Button &b : std::vector<Button>(live_))
		if (b.hotkey == sym) {
			press(b);
			return;
		}
	// As do jogo original, quando a grade não usa a letra.
	switch (sym) {
	case SDLK_h: drink(kHealing); return;
	case SDLK_m: drink(kEnergy); return;
	case SDLK_i: panel_ = kBagPanel, slot_ = box_ = -1; return;
	case SDLK_j: openQuest(); return;
	case SDLK_g:
		if (ownUnits()) setMode(mode_ == kAimGuard ? kNormal : kAimGuard);
		return;
	default: return;
	}
}
