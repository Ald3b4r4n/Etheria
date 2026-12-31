// Janelas da partida: menu, opções, trapaças, resultado, herói, salvar e carregar. E o que cada botão faz.
#include "game/game.h"
#include "game/gametext.h"
#include "game/ids.h"

#include <SDL.h>
#include <cmath>

namespace {
constexpr Color kAmber = rgb(0xD9B45B), kPale = rgb(0xF0E4C8), kDim = rgb(0xB0A286);
const char *const kSlots[] = { "1", "2", "3", "4", "5", "6", "rapido", "auto" };
} // namespace

// ---------------------------------------------------------------- ações

void Game::press(const Button &b)
{
	if (b.id != bNone && b.id != bAllyTip && b.id != bQueue) a_.play(b.enabled ? "Click1.wav" : "Error.wav", 0.5f);
	if (!b.enabled) {
		if (!b.tipText.empty()) {
			size_t at = b.tipText.rfind("\n!");
			if (at != std::string::npos) say(b.tipText.substr(at + 2), rgb(0xFFC060));
		}
		return;
	}
	if (b.id >= bBagFirst && b.id <= bBagLast) return pressBag(b);
	auto mode = [&](Mode m) { setMode(mode_ == m ? kNormal : m); };
	const auto mine = [&](Kind kind) {
		std::vector<EntId> ids;
		for (EntId id : selection_)
			if (const Ent *e = world.get(id); e && e->owner == me && e->kind == kind) ids.push_back(id);
		return ids;
	};
	auto cheat = [&](int id, int on = 0) {
		Cmd c;
		c.type = CmdType::Cheat, c.arg = id, c.x = on, c.ids = selection_;
		issue(c);
	};
	static const float speeds[] = { 0.5f, 1, 1.5f, 2, 3, 4 };
	auto step = [&](int d) {
		int at = 1;
		for (int i = 0; i < 6; i++)
			if (std::fabs(speeds[i] - speed_) < 0.01f) at = i;
		speed_ = speeds[std::clamp(at + d, 0, 5)];
	};
	switch (b.id) {
	case bMenu: panel_ = panel_ == kMenu ? kNoPanel : kMenu; break;
	case bPause: paused_ = !paused_; break;
	case bFaster: step(1); break;
	case bSlower: step(-1); break;
	case bCheatPanel: panel_ = panel_ == kCheats ? kNoPanel : kCheats; break;
	case bArmy: selectArmy(); break;
	case bIdle: selectIdleBuilder(); break;
	case bHeroKey: selectHero(false); break;
	case bBox:
		boxMode_ = !boxMode_;
		if (boxMode_) say(tr("Caixa: arraste o dedo em volta das tropas", "Box: drag your finger around the troops", "Caja: arrastra el dedo alrededor de las tropas"), rgb(0x9AD0FF));
		break;
	case bAdd:
		addMode_ = !addMode_;
		if (addMode_) say(tr("Somar: toque em mais tropas para juntá-las ao grupo; ordens dadas agora entram na fila", "Add: tap more troops to join them to the group; orders given now are queued", "Sumar: toca más tropas para unirlas al grupo; las órdenes dadas ahora van a la cola"), rgb(0x9AD0FF));
		else say(tr("Somar desligado", "Add turned off", "Sumar desactivado"), rgb(0x9AD0FF));
		break;
	case bDeselect: deselect(); break;
	case bCancel: setMode(kNormal); break;
	case bConfirm: place(false); break;
	case bMove: mode(kAimMove); break;
	case bAttack: mode(kAimAttack); break;
	case bPatrol: mode(kAimPatrol); break;
	case bRepair: mode(kAimRepair); break;
	case bConvertCmd:
		if (mode_ == kAimConvert) setMode(kNormal);
		else convertHere();
		break;
	case bRadius: radius_ = !radius_; break;
	case bTurn: turn(); break;
	case bEnterCmd: mode(kAimEnter); break;
	case bRally: mode(kAimRally); break;
	case bHold:
		if (Ent *e = lead()) unitOrder(Act::Hold, 0, e->cx, e->cy, false);
		break;
	case bBuildMenu: menu_ = kBuildMenu, setMode(kNormal); break;
	case bSpellMenu: menu_ = kSpellMenu, setMode(kNormal); break;
	case bBack: menu_ = kNoMenu, setMode(kNormal); break;
	case bHeroPanel: panel_ = kHero; break;
	case bFormMenu: menu_ = kFormMenu, setMode(kNormal); break;
	case bMoodMenu: menu_ = kMoodMenu, setMode(kNormal); break;
	case bForm: form_ = Form(b.arg), menu_ = kNoMenu; break;
	case bFormTurn: formTurn_ = u8((formTurn_ + 8 + b.arg) % 8); break;
	case bTogether: together_ = !together_; break;
	case bGuard: mode(kAimGuard); break;
	case bMood: {
		Cmd c;
		c.type = CmdType::Mood, c.arg = b.arg, c.ids = mine(Kind::Unit);
		issue(c);
		menu_ = kNoMenu;
		break;
	}
	case bLoop: {
		const Ent *e = lead();
		if (!e || !e->loop) {
			loopPick_ = !loopPick_;
			break;
		}
		Cmd c;
		c.type = CmdType::Loop, c.code = e->loop, c.ids = { e->id };
		issue(c);
		break;
	}
	case bMend: {
		const Ent *e = lead();
		Cmd c;
		c.type = CmdType::Mend, c.arg = e && e->mend == b.arg ? 0 : b.arg, c.ids = mine(Kind::Building);
		issue(c);
		break;
	}
	case bGive: {
		Cmd c;
		c.type = CmdType::Give, c.arg = b.arg % 4, c.x = b.arg / 4, c.y = 100;
		issue(c);
		break;
	}
	case bDemolish: {
		Cmd c;
		c.type = CmdType::Demolish;
		for (EntId id : selection_)
			if (const Ent *e = world.get(id); e && e->owner == me && !e->hero) c.ids.push_back(id);
		if (!c.ids.empty()) issue(c);
		break;
	}
	case bEject: {
		Cmd c;
		c.type = CmdType::Eject, c.ids = selection_;
		issue(c);
		break;
	}
	case bProduce: {
		// Com vários prédios iguais escolhidos, vai para a menor fila.
		Ent *best = nullptr;
		for (EntId id : selection_)
			if (Ent *e = world.get(id); e && e->owner == me && e->kind == Kind::Building && e->built && world.canMake(me, *e, b.code) != Why::Busy && (!best || e->items.size() < best->items.size())) best = e;
		if (!best) break;
		if (loopPick_ && rules_.unit(b.code) >= 0) {
			loopPick_ = false;
			Cmd c;
			c.type = CmdType::Loop, c.code = b.code, c.ids = { best->id };
			issue(c);
			break;
		}
		int times = SDL_GetModState() & KMOD_SHIFT && rules_.unit(b.code) >= 0 ? 5 : 1;
		for (int i = 0; i < times; i++) {
			Cmd c;
			c.type = CmdType::Produce, c.ids = { best->id }, c.code = b.code;
			issue(c);
		}
		break;
	}
	case bBuildItem: {
		placing_ = b.code;
		int d = rules_.build(placing_);
		setMode(d >= 0 && rules_.builds[size_t(d)].wall ? kAimWall : kPlace);
		if (s_.touch) mx_ = float(r_.width()) / 2, my_ = float(r_.height()) / 2 - 40 * S; // o dedo arrasta a partir daqui
		break;
	}
	case bSpell: {
		if (kSpellInfo[b.arg].needsPoint) {
			aimSpell_ = b.arg;
			mode(kAimSpell);
			break;
		}
		Cmd c;
		c.ids = { world.players[size_t(me)].hero };
		c.order.act = Act::Cast, c.order.arg = u8(b.arg);
		issue(c);
		break;
	}
	case bQueue: {
		Cmd c;
		c.type = CmdType::CancelItem, c.ids = { selection_.empty() ? 0 : selection_[0] }, c.arg = b.arg;
		a_.play("Click1.wav", 0.5f);
		issue(c);
		break;
	}
	case bOne:
		if (b.code) std::erase_if(selection_, [&](EntId id) { return !world.get(id) || world.codeOf(*world.get(id)) != b.code; });
		else if (addMode_ || (SDL_GetModState() & KMOD_SHIFT)) std::erase(selection_, EntId(b.arg));
		else selection_ = { EntId(b.arg) };
		menu_ = kNoMenu;
		break;
	case bKeep: // mensagem: vai até onde aconteceu
		if (size_t(b.arg) < messages_.size() && messages_[size_t(b.arg)].x >= 0) centerOn(float(messages_[size_t(b.arg)].x) / 256, float(messages_[size_t(b.arg)].y) / 256);
		break;
	case bTrade: {
		Cmd c;
		c.type = CmdType::Trade, c.x = b.arg / 4, c.y = b.arg % 4;
		issue(c);
		break;
	}
	case bClose:
		panel_ = kNoPanel;
		if (onSettings) onSettings();
		break;
	case bPanel:
		panel_ = b.arg, page_ = 0, dropAsk_ = -1;
		if (onSettings) onSettings();
		break;
	case bSaveSlot:
		if (saveSlot(kSlots[b.arg])) say(tr("Partida salva", "Game saved", "Partida guardada"), rgb(0xB8F090)), panel_ = kNoPanel;
		else say(tr("Não foi possível salvar", "Could not save", "No se pudo guardar"), rgb(0xFF7A5A));
		break;
	case bDropSlot:
		if (dropAsk_ != b.arg) {
			dropAsk_ = b.arg;
			break;
		}
		dropAsk_ = -1;
		for (const char *end : { ".sav", ".ini" }) remove((user_ + "/saves/" + kSlots[b.arg] + end).c_str());
		say(tr("Partida apagada", "Saved game deleted", "Partida borrada"), rgb(0xFFC060));
		break;
	case bLoadSlot:
		if (!loadSlot(kSlots[b.arg])) say(tr("Não foi possível carregar", "Could not load", "No se pudo cargar"), rgb(0xFF7A5A));
		break;
	case bNext: nextLine(false); break;
	case bSkip: nextLine(true); break;
	case bGoals: panel_ = panel_ == kGoals ? kNoPanel : kGoals; break;
	case bQuickSave: panel_ = kNoPanel, quickSave(); break;
	case bQuickLoad: panel_ = kNoPanel, quickLoad(); break;
	case bRestart: exit = Exit::Restart; break;
	case bResign: {
		panel_ = kNoPanel;
		Cmd c;
		c.type = CmdType::Resign;
		issue(c);
		break;
	}
	case bQuit:
		if (!resultShown_ && !demo) keep(), saveHero(false);
		exit = Exit::Quit;
		break;
	case bTab: tab_ = b.arg; break;
	case bPage: page_ = std::max(0, page_ + b.arg); break;
	case bChoice:
		if (b.arg < 10) s_.video.upscale = Upscale(b.arg);
		else if (b.arg >= 20) setLines(kLines[std::clamp(b.arg - 20, 0, int(std::size(kLines)) - 1)]);
		else {
			static const int fps[] = { 0, 30, 60, 90, 120 };
			s_.video.fps = fps[std::clamp(b.arg - 10, 0, 4)];
		}
		break;
	case bToggle:
		switch (b.arg) {
		case tSmooth: s_.video.smooth = !s_.video.smooth; break;
		case tVsync: s_.video.vsync = !s_.video.vsync, r_.setVsync(s_.video.vsync); break;
		case tWater: s_.video.water = !s_.video.water; break;
		case tDeband: s_.video.deband = s_.video.deband > 0 ? 0.f : 1.f; break;
		case tFps: s_.showFps = !s_.showFps; break;
		case tHealth: s_.healthBars = !s_.healthBars; break;
		case tEdge: s_.edgeScroll = !s_.edgeScroll; break;
		case tDragSelect: s_.dragSelects = !s_.dragSelects; break;
		case tRemade: s_.remade = !s_.remade; break;
		case tEffects: s_.newEffects = !s_.newEffects; break;
		default: break;
		}
		break;
	case bCheat: {
		const Cheats &c = world.players[size_t(me)].cheats;
		bool on = false;
		switch (b.arg) {
		case chInstant: on = c.instant; break;
		case chGod: on = c.god; break;
		case chOneHit: on = c.oneHit; break;
		case chReveal: on = c.reveal; break;
		case chFreeArmy: on = c.freeArmy; break;
		case chFreeCost: on = c.freeCost; break;
		case chAllTech: on = c.allTech; break;
		case chMana: on = c.mana; break;
		case chPassiveAi: on = world.passiveAi; break;
		case chSpells: on = world.players[size_t(me)].heroSetup.spells >> 31; break;
		default: break;
		}
		cheat(b.arg, !on);
		if (b.arg == chWin || b.arg == chLose) panel_ = kNoPanel;
		break;
	}
	case bSpawnRace: spawnRace_ = b.arg, page_ = 0; break;
	case bSpawnCount: spawnCount_ = b.arg; break;
	case bSpawnUnit:
		spawnCode_ = b.code;
		panel_ = kNoPanel;
		setMode(kAimSpawn);
		break;
	case bSpend: {
		Cmd c;
		c.type = CmdType::Spend, c.arg = b.arg;
		issue(c);
		break;
	}
	default: break;
	}
}

float *Game::sliderValue(int id, float &lo, float &hi)
{
	static float scroll;
	lo = 0, hi = 1;
	switch (id) {
	case sSharp: return &s_.video.sharpness;
	case sGlow: return &s_.video.glow;
	case sVibrance: hi = 0.6f; return &s_.video.vibrance;
	case sContrast: lo = 0.8f, hi = 1.3f; return &s_.video.contrast;
	case sGamma: lo = 0.7f, hi = 1.5f; return &s_.video.gamma;
	case sBrightness: lo = -0.2f, hi = 0.2f; return &s_.video.brightness;
	case sCrt: return &s_.video.crt;
	case sVignette: hi = 0.6f; return &s_.video.vignette;
	case sWarmth: lo = -0.5f, hi = 0.5f; return &s_.video.warmth;
	case sZoom: hi = 4; return &s_.video.zoom;
	case sEffects: return &s_.effects;
	case sVoices: return &s_.voices;
	case sMusic: return &s_.music;
	case sScale: lo = 0.7f, hi = 1.5f; return &s_.uiScale;
	case sScroll: lo = 20, hi = 300, scroll = float(s_.scrollSpeed); return &scroll;
	default: return nullptr;
	}
}

void Game::adjust(int id, float t)
{
	float lo, hi;
	float *v = sliderValue(id, lo, hi);
	if (!v) return;
	*v = lo + (hi - lo) * std::clamp(t, 0.f, 1.f);
	if (id == sScroll) s_.scrollSpeed = int(*v);
	if (id == sZoom) {
		if (*v < 1) *v = 0; // automático
		else s_.video.height = 0; // vale a última escolha: a aproximação ou a resolução
		zoomUser_ = 0;
	}
	if (id == sEffects || id == sVoices || id == sMusic) a_.volumes(s_.effects, s_.voices, s_.music);
}

// ---------------------------------------------------------------- janelas

void Game::drawPanels()
{
	if (panel_ == kNoPanel) return;
	const float W = float(r_.width()), H = float(r_.height());
	struct Size {
		float w, h;
		const char *title;
	};
	Size z {};
	switch (panel_) {
	case kMenu: z = { 560, 720, tr("Menu", "Menu", "Menú") }; break;
	case kOptions: z = { 1080, 800, tr("Opções", "Options", "Opciones") }; break;
	case kCheats: z = { 1080, 760, tr("Trapaças", "Cheats", "Trucos") }; break;
	case kResult: z = { 1080, 700, won_ ? tr("Vitória", "Victory", "Victoria") : tr("Derrota", "Defeat", "Derrota") }; break;
	case kSpawn: z = { 1180, 800, tr("Criar tropas", "Create troops", "Crear tropas") }; break;
	case kHero: z = { 900, 640, tr("Herói", "Hero", "Héroe") }; break;
	case kHelp: z = { 1080, 800, tr("Atalhos", "Shortcuts", "Atajos") }; break;
	case kSave: z = { 900, 720, tr("Salvar partida", "Save game", "Guardar partida") }; break;
	case kGoals: z = { 900, 620, tr("Objetivos", "Objectives", "Objetivos") }; break;
	case kBagPanel: z = { 1240, 820, tr("Inventário", "Inventory", "Inventario") }; break;
	case kShop: z = { 1240, 840, tr("Loja", "Shop", "Tienda") }; break;
	case kQuest: z = { 980, 560, talk_.news == qnDone ? tr("Missão cumprida", "Quest fulfilled", "Misión cumplida") : tr("Missão", "Quest", "Misión") }; break;
	case kAllies: z = { 980, 660, tr("Aliados e inimigos", "Allies and enemies", "Aliados y enemigos") }; break;
	case kLoad: z = { 900, 720, tr("Carregar partida", "Load game", "Cargar partida") }; break;
	default: z = { 900, 560, tr("Comércio", "Trade", "Comercio") }; break;
	}
	r_.rect(0, 0, W, H, rgb(0x000000, 130));
	solid_.push_back({ 0, 0, W, H });
	buttons_.clear();
	if (panel_ == kScene) return panelScene();
	// As medidas das janelas usam S; no toque elas crescem até onde couber.
	const float keep = S;
	S = std::min({ keep * (s_.touch ? 1.32f : 1.f), H * 0.97f / z.h, (W - float(s_.inset) * 2) * 0.97f / z.w });
	Rect r { std::floor((W - z.w * S) / 2), std::floor((H - z.h * S) / 2), z.w * S, z.h * S };
	frameBox(r, true);
	t_.draw(Font::Title, 40 * S, r.x + r.w / 2, r.y + 16 * S, z.title, kAmber, Align::Center);
	r_.gradient(r.x + 30 * S, r.y + 74 * S, r.w - 60 * S, 2 * S, rgb(0x7D6538), rgb(0x7D6538));
	if (panel_ != kResult) {
		Rect x { r.x + r.w - 62 * S, r.y + 14 * S, 48 * S, 48 * S };
		bool back = panel_ != kMenu && panel_ != kCheats && panel_ != kHero && panel_ != kTrade && panel_ != kGoals && panel_ < kBagPanel;
		button(x, back ? bPanel : bClose, "X", false, true, panel_ == kSpawn ? kCheats : kMenu);
	}
	Rect in { r.x + 30 * S, r.y + 90 * S, r.w - 60 * S, r.h - 112 * S };
	switch (panel_) {
	case kMenu: panelMenu(in); break;
	case kOptions: panelOptions(in); break;
	case kCheats: panelCheats(in); break;
	case kResult: panelResult(in); break;
	case kSpawn: panelSpawn(in); break;
	case kHero: panelHero(in); break;
	case kHelp: panelKeys(in); break;
	case kGoals: panelGoals(in); break;
	case kBagPanel: panelBag(in); break;
	case kShop: panelShop(in); break;
	case kQuest: panelQuest(in); break;
	case kAllies: panelAllies(in); break;
	case kSave: panelSlots(in, true); break;
	case kLoad: panelSlots(in, false); break;
	default: panelTrade(in); break;
	}
	if (panel_ == kBagPanel || panel_ == kShop) drawTooltip();
	S = keep;
}

void Game::panelMenu(Rect r)
{
	struct Row {
		int id, arg;
		const char *label;
		bool show;
	};
	const Row rows[] = {
		{ bClose, 0, tr("Voltar ao jogo", "Back to game", "Volver al juego"), true },
		{ bPanel, kGoals, tr("Objetivos", "Objectives", "Objetivos"), true },
		{ bPanel, kAllies, tr("Aliados", "Allies", "Aliados"), hasAllies() },
		{ bPanel, kSave, tr("Salvar", "Save", "Guardar"), !resultShown_ && !quest.on() },
		{ bPanel, kLoad, tr("Carregar", "Load", "Cargar"), !quest.on() },
		{ bQuickSave, 0, tr("Salvar", "Save", "Guardar"), !resultShown_ && quest.on() },
		{ bQuickLoad, 0, tr("Voltar ao salvo", "Load last save", "Volver a lo guardado"), !resultShown_ && quest.on() },
		{ bPanel, kOptions, tr("Opções", "Options", "Opciones"), true },
		{ bPanel, kCheats, tr("Trapaças", "Cheats", "Trucos"), s_.cheatsAllowed },
		{ bPanel, kHelp, tr("Atalhos", "Shortcuts", "Atajos"), true },
		{ bRestart, 0, tr("Recomeçar", "Restart", "Reiniciar"), canRestart },
		{ bResign, 0, tr("Desistir", "Resign", "Rendirse"), !resultShown_ },
		{ bQuit, 0, tr("Salvar e sair", "Save and quit", "Guardar y salir"), true },
	};
	int shown = 0;
	for (const Row &w : rows) shown += w.show;
	const float g = 9 * S, h = std::min(58 * S, (r.h + g) / float(shown) - g);
	float y = r.y;
	for (const Row &w : rows) {
		if (!w.show) continue;
		button({ r.x + 30 * S, y, r.w - 60 * S, h }, w.id, w.label, w.id == bClose, true, w.arg);
		y += h + g;
	}
}

void Game::panelOptions(Rect r)
{
	const char *tabs[] = { tr("Imagem", "Image", "Imagen"), tr("Som", "Sound", "Sonido"), tr("Interface", "Interface", "Interfaz"), tr("Atalhos", "Shortcuts", "Atajos") };
	const float tw = (r.w - 30 * S) / 4;
	for (int i = 0; i < 4; i++) button({ r.x + float(i) * (tw + 10 * S), r.y, tw, 50 * S }, bTab, tabs[i], tab_ == i, true, i);
	const float half = (r.w - 40 * S) / 2, top = r.y + 68 * S;
	auto line = [&](int col, float row, int id, const char *label, const std::string &shown) {
		float lo, hi;
		float *v = sliderValue(id, lo, hi);
		slider({ r.x + float(col) * (half + 40 * S), top + row * 62 * S, half, 56 * S }, id, label, *v, lo, hi, shown);
	};
	auto pct = [](float v) { return fmt("%d%%", int(std::lround(v * 100))); };
	auto flip = [&](int col, float row, int id, const char *label, bool on) { toggle({ r.x + float(col) * (half + 40 * S), top + row * 62 * S, half, 48 * S }, id, label, on); };
	if (tab_ == 3) return panelKeys({ r.x, top, r.w, r.y + r.h - top });
	if (tab_ == 0) {
		const VideoOptions &v = s_.video;
		t_.draw(Font::Body, 23 * S, r.x, top + 8 * S, tr("Ampliação", "Upscaling", "Escalado"), kPale);
		const char *ups[] = { "FSR 1.0", tr("Pixels nítidos", "Crisp pixels", "Píxeles nítidos"), tr("Suave nítido", "Sharp bilinear", "Bilineal nítido"), tr("Bicúbico", "Bicubic", "Bicúbico") };
		const float bw = (r.w - 170 * S - 30 * S) / 4;
		for (int i = 0; i < 4; i++) button({ r.x + 170 * S + float(i) * (bw + 10 * S), top, bw, 46 * S }, bChoice, ups[i], int(v.upscale) == i, true, i);
		line(0, 1, sSharp, tr("Nitidez (RCAS)", "Sharpness (RCAS)", "Nitidez (RCAS)"), pct(v.sharpness));
		line(1, 1, sGlow, tr("Brilho das luzes", "Light glow", "Resplandor"), pct(v.glow));
		line(0, 2, sVibrance, tr("Vibração das cores", "Vibrance", "Viveza"), pct(v.vibrance));
		line(1, 2, sContrast, tr("Contraste", "Contrast", "Contraste"), pct(v.contrast));
		line(0, 3, sGamma, "Gama", fmt("%.2f", double(v.gamma)));
		line(1, 3, sBrightness, tr("Luminosidade", "Brightness", "Luminosidad"), fmt("%+d%%", int(std::lround(v.brightness * 100))));
		line(0, 4, sWarmth, tr("Temperatura", "Warmth", "Temperatura"), fmt("%+d%%", int(std::lround(v.warmth * 100))));
		line(1, 4, sVignette, tr("Vinheta", "Vignette", "Viñeta"), pct(v.vignette));
		line(0, 5, sCrt, tr("Tela antiga (CRT)", "Old screen (CRT)", "Pantalla antigua (CRT)"), pct(v.crt));
		line(1, 5, sZoom, tr("Aproximação", "Zoom", "Acercamiento"), v.zoom <= 0 ? std::string(tr("automática", "automatic", "automático")) : fmt("%.1fx", double(v.zoom)));
		flip(0, 6.1f, tSmooth, tr("Contorno suave (2x)", "Smooth edges (2x)", "Contorno suave (2x)"), v.smooth);
		flip(1, 6.1f, tWater, tr("Água animada", "Animated water", "Agua animada"), v.water);
		flip(0, 7, tDeband, tr("Suavizar degradês", "Debanding", "Suavizar degradados"), v.deband > 0);
		flip(1, 7, tVsync, tr("Sincronia vertical", "V-sync", "Sincronía vertical"), v.vsync);
		flip(0, 7.9f, tFps, tr("Mostrar quadros por segundo", "Show frame rate", "Mostrar cuadros por segundo"), s_.showFps);
		const char *fps[] = { tr("Livre", "Free", "Libre"), "30", "60", "90", "120" };
		const int val[] = { 0, 30, 60, 90, 120 };
		float x = r.x + half + 40 * S, w = (half - 24 * S) / 5;
		for (int i = 0; i < 5; i++) button({ x + float(i) * (w + 6 * S), top + 7.9f * 62 * S, w, 46 * S }, bChoice, fps[i], v.fps == val[i], true, 10 + i);
		const float ly = top + 8.8f * 62 * S, n = float(std::size(kLines)), lw = (r.w - 170 * S) / n;
		t_.draw(Font::Body, 23 * S, r.x, ly + 8 * S, tr("Resolução", "Resolution", "Resolución"), kPale);
		for (size_t i = 0; i < std::size(kLines); i++) {
			const int l = kLines[i];
			button({ r.x + 170 * S + float(i) * lw, ly, lw - 6 * S, 46 * S }, bChoice, !l ? std::string("Auto") : l == 2160 ? "4K" : l == 4320 ? "8K" : fmt("%dp", l), v.height == l, true, 20 + int(i));
		}
		return;
	}
	if (tab_ == 1) {
		line(0, 0.4f, sEffects, tr("Efeitos", "Effects", "Efectos"), pct(s_.effects));
		line(0, 1.6f, sVoices, tr("Vozes", "Voices", "Voces"), pct(s_.voices));
		line(0, 2.8f, sMusic, tr("Música", "Music", "Música"), pct(s_.music));
		return;
	}
	line(0, 0.4f, sScale, tr("Tamanho da interface", "Interface size", "Tamaño de la interfaz"), pct(s_.uiScale));
	line(1, 0.4f, sScroll, tr("Velocidade da câmera", "Camera speed", "Velocidad de cámara"), fmt("%d%%", s_.scrollSpeed));
	flip(0, 1.8f, tHealth, tr("Sempre mostrar a vida", "Always show health", "Mostrar siempre la vida"), s_.healthBars);
	flip(1, 1.8f, tEdge, tr("Rolar nas bordas da tela", "Scroll at screen edges", "Desplazar en los bordes"), s_.edgeScroll);
	flip(0, 2.8f, tDragSelect, tr("No toque, arrastar seleciona", "Touch: drag selects", "Táctil: arrastrar selecciona"), s_.dragSelects);
	flip(1, 2.8f, tRemade, tr("Heróis recriados", "Remade heroes", "Héroes recreados"), s_.remade);
	flip(0, 3.8f, tEffects, tr("Efeitos novos (fogo, raios, explosões)", "New effects (fire, lightning, blasts)", "Efectos nuevos (fuego, rayos, explosiones)"), s_.newEffects);
}

void Game::panelCheats(Rect r)
{
	const Cheats &c = world.players[size_t(me)].cheats;
	struct Row {
		int id;
		const char *label;
		int on; // -1: ação de uma vez
	};
	const Row rows[] = {
		{ chFreeCost, tr("Tudo de graça", "Everything free", "Todo gratis"), c.freeCost },
		{ chInstant, tr("Obras e tropas na hora", "Instant build and training", "Obras y tropas al instante"), c.instant },
		{ chGod, tr("Tropas e prédios invencíveis", "Invincible troops and buildings", "Tropas y edificios invencibles"), c.god },
		{ chOneHit, tr("Um golpe derruba", "One-hit kills", "Un golpe mata"), c.oneHit },
		{ chReveal, tr("Revelar o mapa", "Reveal the map", "Revelar el mapa"), c.reveal },
		{ chFreeArmy, tr("Exército sem limite", "Unlimited army", "Ejército sin límite"), c.freeArmy },
		{ chAllTech, tr("Liberar tudo", "Unlock everything", "Desbloquear todo"), c.allTech },
		{ chMana, tr("Mana infinita", "Infinite mana", "Maná infinito"), c.mana },
		{ chPassiveAi, tr("Inimigos parados", "Passive enemies", "Enemigos pasivos"), world.passiveAi },
		{ chSpells, tr("Todas as magias", "All spells", "Todos los hechizos"), int(world.players[size_t(me)].heroSetup.spells >> 31) },
	};
	const float half = (r.w - 50 * S) / 2, h = 56 * S;
	int n = 0;
	for (const Row &w : rows) {
		Rect q { r.x + float(n % 2) * (half + 50 * S), r.y + float(n / 2) * h, half, 48 * S };
		toggle(q, 0, w.label, w.on);
		buttons_.back().id = bCheat, buttons_.back().arg = w.id;
		n++;
	}
	float y = r.y + 5 * h + 14 * S;
	const Row acts[] = {
		{ chResources, tr("Encher os recursos", "Fill resources", "Llenar recursos"), -1 },
		{ chHeroLevel, tr("Herói +5 níveis", "Hero +5 levels", "Héroe +5 niveles"), -1 },
		{ chHeal, tr("Curar tudo", "Heal everything", "Curar todo"), -1 },
		{ chConvert, tr("Tomar a seleção", "Take over selection", "Tomar la selección"), -1 },
		{ chKill, tr("Destruir a seleção", "Destroy selection", "Destruir la selección"), -1 },
		{ chWin, tr("Vencer agora", "Win now", "Ganar ahora"), -1 },
	};
	const float third = (r.w - 24 * S) / 3;
	for (int i = 0; i < 6; i++) button({ r.x + float(i % 3) * (third + 12 * S), y + float(i / 3) * 68 * S, third, 58 * S }, bCheat, acts[i].label, false, true, acts[i].id);
	y += 2 * 68 * S + 8 * S;
	button({ r.x, y, r.w, 60 * S }, bPanel, tr("Criar tropas de qualquer raça", "Create troops of any race", "Crear tropas de cualquier raza"), true, true, kSpawn);
	t_.draw(Font::Body, 21 * S, r.x + r.w / 2, y + 74 * S, tr("As trapaças valem para a sua partida, contra o computador.", "Cheats apply to your own match against the computer.", "Los trucos valen para tu partida contra el ordenador."), kDim, Align::Center);
}

void Game::panelSpawn(Rect r)
{
	// Raças em cima; tropas da raça escolhida embaixo. A última é a das que não são de nenhuma.
	const int n = int(races().size()) + 1, cols = 9;
	const float g = 6 * S, w = (r.w - g * float(cols - 1)) / float(cols), h = 40 * S;
	for (int i = 0; i < n; i++)
		button({ r.x + float(i % cols) * (w + g), r.y + float(i / cols) * (h + g), w, h }, bSpawnRace, i < n - 1 ? raceTitle(races()[size_t(i)].letter, races()[size_t(i)].name) : (std::string)tr("Outras", "Others", "Otras"), spawnRace_ == i, true, i);
	float y = r.y + float((n + cols - 1) / cols) * (h + g) + 10 * S;
	const std::vector<int> &list = spawnRace_ == n - 1 ? rules_.strays() : rules_.troopsOf(spawnRace_);
	const float c = 122 * S;
	const int pc = int((r.w + g) / (c + g)), pr = 3, per = pc * pr;
	page_ = std::clamp(page_, 0, std::max(0, (int(list.size()) - 1) / per));
	for (int i = 0; i < per; i++) {
		size_t k = size_t(page_ * per + i);
		if (k >= list.size()) break;
		const UnitDef &u = rules_.units[size_t(list[k])];
		Rect q { r.x + float(i % pc) * (c + g), y + float(i / pc) * (c + g + 20 * S), c, c };
		iconButton(q, bSpawnUnit, 0, true);
		buttons_.back().code = u.code;
		drawIcon(u.code, { q.x + 3 * S, q.y + 3 * S, c - 6 * S, c - 6 * S }, true);
		t_.draw(Font::Body, 17 * S, q.x + c / 2, q.y + c, t_.fit(Font::Body, 17 * S, u.name, c), kPale, Align::Center);
	}
	const float by = r.y + r.h - 50 * S;
	t_.draw(Font::Body, 23 * S, r.x, by + 10 * S, tr("Quantas por toque", "How many per tap", "Cuántas por toque"), kPale);
	const int counts[] = { 1, 5, 10, 20 };
	for (int i = 0; i < 4; i++) button({ r.x + 220 * S + float(i) * 78 * S, by, 70 * S, 48 * S }, bSpawnCount, std::to_string(counts[i]), spawnCount_ == counts[i], true, counts[i]);
	if (int(list.size()) > per) {
		button({ r.x + r.w - 260 * S, by, 120 * S, 48 * S }, bPage, tr("Anterior", "Previous", "Anterior"), false, page_ > 0, -1);
		button({ r.x + r.w - 130 * S, by, 130 * S, 48 * S }, bPage, tr("Próxima", "Next", "Siguiente"), false, (page_ + 1) * per < int(list.size()), 1);
	}
}

void Game::panelHero(Rect r)
{
	const Player &p = world.players[size_t(me)];
	const Ent *e = world.get(p.hero);
	if (!e) {
		t_.draw(Font::Body, 26 * S, r.x + r.w / 2, r.y + r.h * 0.4f, p.heroBack ? tr("O herói ainda não voltou.", "The hero has not returned yet.", "El héroe aún no ha vuelto.") : tr("Você está sem herói nesta partida.", "You have no hero in this match.", "No tienes héroe en esta partida."), kDim, Align::Center);
		return;
	}
	const float ps = 230 * S;
	r_.gradient(r.x, r.y, ps, ps, rgb(0x3A3228), rgb(0x14100C));
	drawHeroFace({ r.x, r.y, ps, ps });
	float y = r.y + ps + 14 * S;
	t_.draw(Font::Title, 27 * S, r.x + ps / 2, y, t_.fit(Font::Title, 27 * S, p.heroSetup.name.empty() ? rules_.nameOf(world.codeOf(*e)) : p.heroSetup.name, ps + 30 * S), kAmber, Align::Center);
	y += 40 * S;
	t_.draw(Font::Body, 23 * S, r.x + ps / 2, y, fmt(tr("Nível %d", "Level %d", "Nivel %d"), e->level), kPale, Align::Center);
	y += 34 * S;
	int need = world.heroXp(e->level), from = e->level > 1 ? world.heroXp(e->level - 1) : 0;
	bar({ r.x, y, ps, 16 * S }, need > from ? float(e->xp - from) / float(need - from) : 1, rgb(0xE8C040));
	t_.draw(Font::Body, 20 * S, r.x + ps / 2, y + 20 * S, fmt("%d / %d", e->xp, need), kDim, Align::Center);
	const char *names[] = { tr("Força", "Strength", "Fuerza"), tr("Destreza", "Dexterity", "Destreza"), tr("Inteligência", "Intelligence", "Inteligencia"), tr("Carisma", "Charisma", "Carisma") };
	const char *what[] = { tr("vida e dano", "life and damage", "vida y daño"), tr("combate e velocidade", "combat and speed", "combate y velocidad"), tr("mana e força das magias", "mana and spell power", "maná y poder de los hechizos"), tr("exército, raio de comando e conversão", "army, command radius and conversion", "ejército, radio de mando y conversión") };
	float x = r.x + ps + 44 * S, w = r.x + r.w - x;
	y = r.y;
	t_.draw(Font::Bold, 25 * S, x, y, fmt(tr("Pontos para distribuir: %d", "Points to spend: %d", "Puntos por repartir: %d"), e->points), e->points ? rgb(0xFFE080) : kDim);
	y += 48 * S;
	for (int i = 0; i < kAttrs; i++) {
		t_.draw(Font::Bold, 27 * S, x, y, names[i], kPale);
		t_.draw(Font::Body, 20 * S, x, y + 32 * S, what[i], kDim);
		t_.draw(Font::Title, 36 * S, x + w - 100 * S, y + 6 * S, std::to_string(e->attr[size_t(i)]), kAmber, Align::Right);
		button({ x + w - 72 * S, y, 72 * S, 58 * S }, bSpend, "+", false, e->points > 0, i);
		y += 82 * S;
	}
	t_.draw(Font::Body, 20 * S, r.x + r.w / 2, r.y + r.h - 30 * S, tr("O progresso do herói fica guardado para as próximas partidas.", "Hero progress is kept for your next matches.", "El progreso del héroe se guarda para las próximas partidas."), kDim, Align::Center);
}

void Game::panelResult(Rect r)
{
	t_.draw(Font::Body, 26 * S, r.x + r.w / 2, r.y - 2 * S, fmt("%s   %02d:%02d", gameName(map_.name).c_str(), world.now / kTicksPerSecond / 60, world.now / kTicksPerSecond % 60), kPale, Align::Center);
	const char *heads[] = { tr("Tropas", "Troops", "Tropas"), tr("Abates", "Kills", "Bajas"), tr("Perdas", "Losses", "Pérdidas"), tr("Obras", "Built", "Obras"), tr("Arrasados", "Razed", "Arrasados"), tr("Recursos", "Resources", "Recursos") };
	const float first = 290 * S, col = (r.w - first) / 6;
	float y = r.y + 46 * S;
	for (int i = 0; i < 6; i++) t_.draw(Font::Bold, 21 * S, r.x + first + col * (float(i) + 0.5f), y, heads[i], kAmber, Align::Center);
	y += 36 * S;
	for (int i = 0; i < kMaxPlayers; i++) {
		const Player &p = world.players[size_t(i)];
		if (p.ctl == Ctl::Closed) continue;
		if (i == me) r_.rect(r.x, y - 4 * S, r.w, 40 * S, rgb(0xFFE0A0, 22));
		r_.rect(r.x + 6 * S, y + 5 * S, 20 * S, 20 * S, rgb(kTeamRgb[p.color]));
		t_.draw(Font::Bold, 23 * S, r.x + 38 * S, y, t_.fit(Font::Bold, 23 * S, p.name, first - 44 * S), p.defeated ? kDim : kPale);
		const i64 v[] = { p.made, p.kills, p.lost, p.built, p.razed, p.gathered };
		for (int k = 0; k < 6; k++) t_.draw(Font::Body, 23 * S, r.x + first + col * (float(k) + 0.5f), y, std::to_string(v[k]), p.defeated ? kDim : kPale, Align::Center);
		y += 42 * S;
	}
	const float w = (r.w - 40 * S) / 3, by = r.y + r.h - 62 * S;
	button({ r.x, by, w, 60 * S }, bClose, tr("Ver o mapa", "View the map", "Ver el mapa"));
	button({ r.x + w + 20 * S, by, w, 60 * S }, bRestart, quest.on() ? tr("Tentar de novo", "Try again", "Intentar de nuevo") : tr("Jogar de novo", "Play again", "Jugar de nuevo"), false, canRestart && !(quest.on() && won_));
	button({ r.x + (w + 20 * S) * 2, by, w, 60 * S }, bQuit, quest.on() && quest.slot != "tutorial" ? tr("Continuar a campanha", "Continue the campaign", "Continuar la campaña") : tr("Voltar ao início", "Back to menu", "Volver al inicio"), true);
}

void Game::panelSlots(Rect r, bool save)
{
	const int first = 0, n = save ? 6 : 8;
	const float h = (r.h - float(n - 1) * 8 * S) / float(n);
	for (int i = first; i < n; i++) {
		Ini meta;
		const std::string slot = kSlots[i];
		bool has = meta.load(user_ + "/saves/" + slot + ".ini");
		const float cut = has ? 190 * S : 0; // o botão de apagar ao lado
		Rect q { r.x, r.y + float(i) * (h + 8 * S), r.w - cut, h };
		if (has) button({ q.x + q.w + 8 * S, q.y, cut - 8 * S, h }, bDropSlot, dropAsk_ == i ? tr("Confirmar?", "Sure?", "¿Confirmar?") : tr("Apagar", "Delete", "Borrar"), dropAsk_ == i, true, i);
		button(q, save ? bSaveSlot : bLoadSlot, "", false, save || has, i);
		std::string label = i == 6 ? tr("Rápido", "Quick", "Rápido") : i == 7 ? tr("Automático", "Automatic", "Automático") : fmt(tr("Posição %d", "Slot %d", "Ranura %d"), i + 1);
		const float z = std::min(h * 0.4f, 25 * S), ty = q.y + (h - z * 1.2f) / 2;
		t_.draw(Font::Bold, z, q.x + 18 * S, ty, label, kAmber);
		if (!has) {
			t_.draw(Font::Body, z, q.x + 200 * S, ty, tr("vazia", "empty", "vacía"), kDim);
			continue;
		}
		t_.draw(Font::Body, z, q.x + 200 * S, ty, t_.fit(Font::Body, z, meta.str("map") + "  -  " + meta.str("raceName") + "  " + meta.str("time"), q.w - 440 * S), kPale);
		t_.draw(Font::Body, z * 0.9f, q.x + q.w - 18 * S, ty, meta.str("when"), kDim, Align::Right);
	}
}

void Game::panelTrade(Rect r)
{
	const char *names[] = { tr("Ouro", "Gold", "Oro"), tr("Metal", "Metal", "Metal"), tr("Cristal", "Crystal", "Cristal"), tr("Pedra", "Stone", "Piedra") };
	const Player &p = world.players[size_t(me)];
	t_.draw(Font::Body, 24 * S, r.x + r.w / 2, r.y, tr("Entregue 100 de um recurso e receba 50 de outro.", "Give 100 of one resource and get 50 of another.", "Entrega 100 de un recurso y recibe 50 de otro."), kPale, Align::Center);
	const float w = (r.w - 200 * S) / 4, h = 72 * S;
	for (int to = 0; to < 4; to++) t_.draw(Font::Bold, 23 * S, r.x + 200 * S + w * (float(to) + 0.5f), r.y + 44 * S, names[to], kAmber, Align::Center);
	for (int from = 0; from < 4; from++) {
		float y = r.y + 84 * S + float(from) * (h + 10 * S);
		resIcon(from, r.x, y + 10 * S, 50 * S);
		t_.draw(Font::Bold, 24 * S, r.x + 62 * S, y + 18 * S, fmt("%s %d", names[from], p.res[size_t(from)]), kPale);
		for (int to = 0; to < 4; to++)
			if (to != from) button({ r.x + 200 * S + w * float(to) + 5 * S, y, w - 10 * S, h }, bTrade, "+50", false, p.res[size_t(from)] >= 100, from * 4 + to);
	}
}

void Game::panelKeys(Rect r)
{
	struct Row {
		const char *key, *text;
	};
	std::vector<Row> rows;
	if (s_.touch) {
		rows = {
			{ tr("Um dedo", "One finger", "Un dedo"), tr("arrasta o mapa", "drags the map", "arrastra el mapa") },
			{ tr("Dois dedos", "Two fingers", "Dos dedos"), tr("aproximam, afastam e movem", "zoom and move", "acercan, alejan y mueven") },
			{ tr("Minimapa", "Minimap", "Minimapa"), tr("tocar ou arrastar nele leva a câmera até lá", "tap or drag on it to move the camera there", "tocar o arrastrar en él lleva la cámara hasta allí") },
			{ tr("Segurar e arrastar", "Hold and drag", "Mantener y arrastrar"), tr("seleciona as tropas dentro da caixa", "selects the troops inside the box", "selecciona las tropas dentro de la caja") },
			{ tr("Tocar numa tropa", "Tap a unit", "Tocar una tropa"), tr("seleciona; toque duplo pega todas do mesmo tipo na tela", "selects it; double tap takes every one of its kind on screen", "la selecciona; doble toque toma todas las de su tipo en pantalla") },
			{ tr("Tocar no chão", "Tap the ground", "Tocar el suelo"), tr("manda as tropas selecionadas para lá", "sends the selected troops there", "envía allí las tropas seleccionadas") },
			{ tr("Tocar num inimigo", "Tap an enemy", "Tocar un enemigo"), tr("ataca", "attacks it", "lo ataca") },
			{ tr("Tocar numa mina", "Tap a mine", "Tocar una mina"), tr("o herói converte; construtores entram e rendem mais", "the hero converts it; builders go inside and raise income", "el héroe la convierte; los constructores entran y aumentan la renta") },
			{ tr("Tocar num baú", "Tap a chest", "Tocar un cofre"), tr("o herói abre; em santuário ou loja, ele vai até a porta", "the hero opens it; at a shrine or shop, he goes to the door", "el héroe lo abre; en un santuario o tienda, va hasta la puerta") },
			{ tr("Poções e bolsa", "Potions and bag", "Pociones y bolsa"), tr("acima do minimapa: beber, inventário e a missão em curso", "above the minimap: drink, inventory and the current quest", "sobre el minimapa: beber, inventario y la misión en curso") },
			{ tr("Formação e Atitude", "Formation and Attitude", "Formación y Actitud"), tr("como o grupo se arruma ao chegar, como reage e quem ele guarda", "how the group lines up, how it reacts and whom it guards", "cómo se ordena el grupo, cómo reacciona y a quién protege") },
			{ tr("Botão da espiral", "Spiral button", "Botón de la espiral"), tr("o prédio treina a tropa escolhida sem parar", "the building trains the chosen troop nonstop", "el edificio entrena la tropa elegida sin parar") },
			{ tr("Botão Converter", "Convert button", "Botón Convertir"), tr("o herói converte tudo o que está no raio de comando", "the hero converts everything inside the command radius", "el héroe convierte todo lo que está en el radio de mando") },
			{ tr("Botão do anel", "Ring button", "Botón del anillo"), tr("mostra o raio de comando do herói", "shows the hero's command radius", "muestra el radio de mando del héroe") },
			{ tr("Botão Girar", "Turn button", "Botón Girar"), tr("vira o prédio antes de construir; no muro, troca a peça", "turns the building before placing it; on walls, changes the piece", "gira el edificio antes de construir; en el muro, cambia la pieza") },
			{ tr("Segurar um botão", "Hold a button", "Mantener un botón"), tr("mostra a explicação e o custo", "shows what it does and the cost", "muestra la explicación y el costo") },
			{ tr("Botão + à esquerda", "+ button on the left", "Botón + a la izquierda"), tr("soma tropas à seleção e enfileira ordens", "adds troops to the selection and queues orders", "suma tropas a la selección y encola órdenes") },
			{ tr("X da seleção, ou voltar", "X on the selection, or back", "X de la selección, o atrás"), tr("solta o herói ou as tropas selecionadas", "lets go of the selected hero or troops", "suelta al héroe o las tropas seleccionadas") },
		};
	} else {
		rows = {
			{ tr("Botão esquerdo", "Left button", "Botón izquierdo"), tr("seleciona; arrastar faz a caixa; duplo pega todas do tipo", "selects; drag for a box; double-click takes every one of its kind", "selecciona; arrastrar hace la caja; doble toma todas las del tipo") },
			{ tr("Botão direito", "Right button", "Botón derecho"), tr("move, ataca, converte, repara ou entra, conforme o alvo", "moves, attacks, converts, repairs or enters, depending on the target", "mueve, ataca, convierte, repara o entra, según el objetivo") },
			{ tr("Direito na grade", "Right-click the grid", "Derecho en la cuadrícula"), tr("numa tropa, o prédio a treina sem parar; de novo, para", "on a troop, the building trains it nonstop; again, it stops", "en una tropa, el edificio la entrena sin parar; otra vez, se detiene") },
			{ "Shift", tr("enfileira ordens, soma à seleção, treina de 5 em 5", "queues orders, adds to selection, trains five at a time", "encola órdenes, suma a la selección, entrena de 5 en 5") },
			{ tr("Setas, bordas, meio", "Arrows, edges, middle", "Flechas, bordes, centro"), tr("movem a câmera; a roda aproxima", "move the camera; the wheel zooms", "mueven la cámara; la rueda acerca") },
			{ tr("Minimapa", "Minimap", "Minimapa"), tr("clicar ou arrastar nele leva a câmera até lá; o botão direito manda as tropas", "click or drag on it to move the camera there; right-click sends the troops", "clic o arrastrar en él lleva la cámara hasta allí; el botón derecho envía las tropas") },
			{ "R", tr("mostra o raio de comando do herói; construindo, gira o prédio", "shows the hero's command radius; while building, turns the building", "muestra el radio de mando del héroe; al construir, gira el edificio") },
			{ "Ctrl+C", tr("o herói converte tudo o que está no raio de comando", "the hero converts everything inside the command radius", "el héroe convierte todo lo que está en el radio de mando") },
			{ "QWETYUI ASDFGHJ ZXCVBNM", tr("botões da grade de comandos, na ordem em que aparecem", "command grid buttons, in the order they appear", "botones de la cuadrícula, en el orden en que aparecen") },
			{ "I  J", tr("inventário do herói e a missão em curso", "the hero's inventory and the current quest", "inventario del héroe y la misión en curso") },
			{ "H  M", tr("bebe a poção de vida e a de mana", "drinks the life and the mana potion", "bebe la poción de vida y la de maná") },
			{ "G", tr("guarda: o grupo acompanha a tropa ou o prédio escolhido", "guard: the group follows the chosen troop or building", "proteger: el grupo acompaña a la tropa o edificio elegido") },
			{ "Ctrl+A", tr("seleciona o exército inteiro", "selects the whole army", "selecciona todo el ejército") },
			{ "Ctrl+0..9", tr("cria um grupo; o número chama; duas vezes centraliza", "makes a group; the number recalls it; twice centers it", "crea un grupo; el número lo llama; dos veces lo centra") },
			{ "F1  F2  F3", tr("herói, construtor livre, exército inteiro", "hero, idle builder, whole army", "héroe, constructor libre, todo el ejército") },
			{ "F4", tr("objetivos da batalha", "battle objectives", "objetivos de la batalla") },
			{ "F5  F9", tr("salvar e carregar rápido", "quick save and quick load", "guardado y carga rápida") },
			{ "P  +  -", tr("pausa e velocidade do jogo", "pause and game speed", "pausa y velocidad del juego") },
			{ tr("Espaço", "Space", "Espacio"), tr("vai até o último ataque sofrido; nas cenas, passa a fala", "jumps to the last attack on you; in scenes, next line", "va al último ataque sufrido; en las escenas, pasa el texto") },
			{ "Delete", tr("dispensa tropas ou demole o prédio selecionado", "dismisses troops or demolishes the selected building", "despide tropas o demuele el edificio seleccionado") },
			{ "Esc", tr("cancela a ordem ou abre o menu", "cancels the order or opens the menu", "cancela la orden o abre el menú") },
			{ "F10  F11", tr("trapaças e tela cheia", "cheats and full screen", "trucos y pantalla completa") },
		};
	}
	const float h = std::min(58 * S, r.h / float(rows.size())), z = std::min(23 * S, h * 0.56f), left = 300 * S;
	for (size_t i = 0; i < rows.size(); i++) {
		const float y = r.y + float(i) * h;
		if (i % 2) r_.rect(r.x - 8 * S, y, r.w + 16 * S, h, rgb(0xFFFFFF, 8));
		const float kz = std::min(z, z * left * 0.95f / std::max(1.f, t_.width(Font::Bold, z, rows[i].key))), tz = std::min(z, z * (r.w - left) / std::max(1.f, t_.width(Font::Body, z, rows[i].text)));
		t_.draw(Font::Bold, kz, r.x, y + (h - kz * 1.3f) / 2, rows[i].key, kAmber);
		t_.draw(Font::Body, tz, r.x + left, y + (h - tz * 1.3f) / 2, rows[i].text, kPale);
	}
}
