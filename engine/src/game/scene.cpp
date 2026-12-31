// O que os cenários da campanha mostram por cima da partida: conversas (.NIS), objetivos, relógio e clima.
#include "game/game.h"
#include "game/gametext.h"
#include "game/ids.h"

#include <cmath>

using namespace trig;

namespace {
constexpr Color kAmber = rgb(0xD9B45B), kPale = rgb(0xF0E4C8), kDim = rgb(0xB0A286);

std::string plain(std::string s)
{
	static const std::pair<const char *, const char *> all[] = { { "&apos;", "'" }, { "&quot;", "\"" }, { "&lt;", "<" }, { "&gt;", ">" }, { "&amp;", "&" }, { "\r", "" }, { "\n", " " }, { "\t", " " } };
	for (auto &[a, b] : all)
		for (size_t p = 0; (p = s.find(a, p)) != std::string::npos; p += strlen(b)) s.replace(p, strlen(a), b);
	return trim(s);
}
std::string attr(const std::string &tag, const std::string &name)
{
	size_t p = tag.find(" " + name + "=\"");
	if (p == std::string::npos) return "";
	p += name.size() + 3;
	return tag.substr(p, tag.find('"', p) - p);
}

/// Percorre os elementos: f(nome, a marca inteira, o texto até a próxima marca).
template <class F> void elements(const std::string &x, F f)
{
	for (size_t p = 0; (p = x.find('<', p)) != std::string::npos;) {
		size_t e = x.find('>', p);
		if (e == std::string::npos) return;
		const std::string tag = x.substr(p + 1, e - p - 1);
		const size_t n = std::min(tag.find_first_of(" \t\r\n/", 1), tag.size());
		p = x.find('<', e);
		if (!tag.empty() && tag[0] != '/' && tag[0] != '?' && tag[0] != '!') f(lower(tag.substr(0, n)), tag, x.substr(e + 1, p == std::string::npos ? std::string::npos : p - e - 1));
		if (p == std::string::npos) return;
	}
}

/// As falas mudam com quem é o herói: raça, índole e vocação (a classe).
bool heroIs(const std::string &what, char race, const HeroSetup &h)
{
	auto any = [&](const char *letters) { return strchr(letters, race) != nullptr; };
	static const std::pair<const char *, const char *> races[] = { { "knight", "H" }, { "dwarf", "D" }, { "undead", "U" }, { "barbarian", "B" }, { "minotaur", "M" }, { "orc", "O" },
		{ "highelf", "E" }, { "woodelf", "W" }, { "darkelf", "K" }, { "fey", "F" }, { "darkdwarf", "A" }, { "daemon", "V" }, { "empire", "P" }, { "ssrathi", "L" }, { "swarm", "R" }, { "plaguelord", "G" },
		{ "good", "HDEW" }, { "evil", "UOKAVRG" }, { "immortal", "UEWKFV" } };
	for (auto &[name, letters] : races)
		if (what == name) return any(letters);
	// Guerreiros, ladinos, sacerdotes e magos, na ordem das classes; o paladino é guerreiro e o funileiro, ladino.
	const int kind = h.cls < 0 ? -1 : h.cls < 6 || h.cls == 12 ? 0 : h.cls < 10 || h.cls == 11 ? 1 : h.cls < 19 ? 2 : 3;
	return (what == "warrior" && kind == 0) || (what == "rogue" && kind == 1) || (what == "priest" && kind == 2) || (what == "wizard" && kind == 3);
}
bool holds(const std::string &cond, char race, const HeroSetup &h)
{
	bool any = false, all = true, no = false;
	for (const std::string &w : split(lower(cond))) {
		if (w == "or") any |= all, all = true, no = false;
		else if (w == "and") no = false;
		else if (w == "not") no = true;
		else all &= heroIs(w, race, h) != no;
	}
	return any || all;
}
} // namespace

std::string Game::titleName(const Ent &e) const
{
	if (e.hero && e.owner < kNeutral && !world.players[e.owner].heroSetup.name.empty()) return world.players[e.owner].heroSetup.name;
	const std::string *t = world.titleOf(e);
	return t ? gameText(*t) + " (" + rules_.nameOf(world.codeOf(e)) + ")" : rules_.nameOf(world.codeOf(e));
}

// ---------------------------------------------------------------- conversas

void Game::openScene(const std::string &file)
{
	const std::string x = vfs_.text(file);
	if (x.empty()) return; // o jogo original cita uma cena que não existe
	const Player &p = world.players[size_t(me)];
	const char race = races()[size_t(p.heroSetup.race >= 0 ? p.heroSetup.race : p.race)].letter;
	const HeroSetup &hero = p.heroSetup;
	std::map<std::string, std::pair<std::string, int>> who;
	Scene s;
	elements(x, [&](const std::string &name, const std::string &tag, const std::string &body) {
		if (name == "character") who[attr(tag, "id")] = { gameText(latin1ToUtf8(plain(body))), atoi(attr(tag, "portrait").c_str()) };
		else if (name == "flag") {
			// As marcas valem já: a simulação está parada enquanto a conversa dura, e assim um jogo salvo aqui não se perde.
			Cmd c;
			c.type = CmdType::Flag, c.player = u8(me), c.arg = atoi(attr(tag, "id").c_str());
			net ? issue(c) : void(world.command(c));
		} else if (name == "message" && holds(attr(tag, "condition"), race, hero)) {
			Line l;
			l.text = gameText(latin1ToUtf8(plain(body)));
			const std::string id = attr(tag, "character");
			if (id == "0" || id.empty()) l.name = p.heroSetup.name.empty() ? rules_.nameOf(heroCode(p)) : p.heroSetup.name;
			else l.name = who[id].first, l.portrait = who[id].second;
			if (!l.text.empty()) s.lines.push_back(l);
		}
	});
	if (s.lines.empty()) return;
	if (scenes_.empty()) line_ = 0;
	scenes_.push_back(std::move(s));
	setMode(kNormal);
}

/// O recado de um mapa do jogador: "|" separa as páginas, e "Nome: " no começo de uma delas diz quem fala dali em diante.
void Game::speak(const MapEffect &e, int doer)
{
	const bool heard[] = { true, me == doer, me != doer, me == e.side, me != e.side };
	if (e.who >= 0 && e.who < 5 && !heard[e.who]) return;
	const Player &p = world.players[size_t(me)];
	const int portrait = e.type == eTellFlag ? -1 : std::clamp<int>(e.p1, 0, 100) - 1;
	std::string name = portrait >= 0 ? "" : p.heroSetup.name.empty() ? rules_.nameOf(heroCode(p)) : p.heroSetup.name;
	Scene s;
	for (std::string t : split(e.text, "|")) {
		if (const size_t at = t.find(": "); at != std::string::npos && at > 0 && at <= 28) name = t.substr(0, at), t.erase(0, at + 2);
		while (!t.empty() && t[0] == ' ') t.erase(0, 1);
		while (!name.empty() && name[0] == ' ') name.erase(0, 1);
		if (!t.empty()) s.lines.push_back({ t, name, portrait });
	}
	if (e.type == eTellFlag) s.flag = e.p1;
	if (s.lines.empty()) return;
	if (scenes_.empty()) line_ = 0;
	scenes_.push_back(std::move(s));
	setMode(kNormal);
}

void Game::nextLine(bool skip)
{
	if (scenes_.empty()) {
		panel_ = kNoPanel;
		return;
	}
	if (!skip && real_ - lineAt_ < 0.15) return; // dois toques no mesmo instante
	lineAt_ = real_;
	if (!skip && ++line_ < scenes_[0].lines.size()) return;
	line_ = 0;
	const int flag = scenes_[0].flag;
	scenes_.erase(scenes_.begin());
	if (scenes_.empty()) panel_ = kNoPanel;
	if (flag >= 0) {
		Cmd c;
		c.type = CmdType::Flag, c.arg = flag;
		issue(c);
	}
}

void Game::panelScene()
{
	if (scenes_.empty() || line_ >= scenes_[0].lines.size()) return;
	const Line &l = scenes_[0].lines[line_];
	const float W = float(r_.width()), H = float(r_.height()), k = S * (s_.touch ? 1.3f : 1.1f), side = float(s_.inset) + 20 * S;
	const float w = std::min(W - side * 2, 1240 * k), h = std::min(H * 0.46f, 300 * k);
	Rect r { (W - w) / 2, H - h - 26 * S, w, h };
	Button all;
	all.r = { 0, 0, W, H }, all.id = bNext;
	buttons_.push_back(all);
	frameBox(r, true);
	const float pad = 20 * k, ps = h - pad * 2;
	const bool own = l.portrait < 0;
	Rect face { own ? r.x + r.w - pad - ps : r.x + pad, r.y + pad, ps, ps };
	r_.rect(face.x - 2 * S, face.y - 2 * S, ps + 4 * S, ps + 4 * S, rgb(0x7D6538));
	r_.gradient(face.x, face.y, ps, ps, rgb(0x3A3228), rgb(0x14100C));
	if (own) {
		r_.clip(face.x, face.y, ps, ps);
		drawHeroFace(face);
		r_.noClip();
	} else if (Art::Pic p = art_->picture(fmt("Portrait%02d.bmp", l.portrait), true, false); p.tex) r_.image(p.tex, face.x, face.y, ps, ps);
	const float x = own ? r.x + pad : face.x + ps + pad, tw = w - ps - pad * 3;
	t_.draw(Font::Title, 33 * k, x, r.y + pad * 0.7f, l.name, kAmber);
	float size = 27 * k;
	std::vector<std::string> lines;
	const float room = h - pad * 2 - 40 * k - 34 * k;
	for (;; size *= 0.92f) {
		lines = t_.wrap(Font::Body, size, l.text, tw);
		if (float(lines.size()) * size * 1.28f <= room || size < 12 * k) break;
	}
	float y = r.y + pad * 0.7f + 46 * k;
	for (const std::string &s : lines) t_.draw(Font::Body, size, x, y, s, kPale), y += size * 1.28f;
	size_t total = scenes_[0].lines.size();
	t_.draw(Font::Body, 19 * k, x, r.y + h - pad - 14 * k, fmt("%zu/%zu   ", line_ + 1, total) + (s_.touch ? tr("toque para continuar", "tap to continue", "toca para continuar") : tr("clique ou espaço para continuar", "click or press space to continue", "clic o espacio para continuar")), kDim);
	const float bw = 150 * k, bh = 46 * k;
	button({ x + tw - bw, r.y + h - pad - bh + 8 * k, bw, bh }, bSkip, tr("Pular", "Skip", "Saltar"));
}

// ---------------------------------------------------------------- objetivos

std::string Game::goalText() const
{
	switch (world.script.goal) {
	case Goal::Pitched: return tr("Elimine todas as tropas inimigas", "Eliminate every enemy troop", "Elimina todas las tropas enemigas");
	case Goal::Assassins: return tr("Mate os heróis inimigos e proteja o seu", "Kill the enemy heroes and protect yours", "Mata a los héroes enemigos y protege al tuyo");
	case Goal::Raze: return tr("Destrua todas as construções inimigas", "Raze every enemy building", "Destruye todas las construcciones enemigas");
	case Goal::KillArmies: return tr("Depois do prazo, perde quem ficar sem tropas", "After the deadline, whoever has no troops loses", "Tras el plazo, pierde quien se quede sin tropas");
	case Goal::Fortress: return tr("Depois do prazo, perde quem ficar sem castelo", "After the deadline, whoever has no keep loses", "Tras el plazo, pierde quien se quede sin castillo");
	case Goal::RazeFest: return tr("Vence quem destruir mais construções até o fim do tempo", "Whoever razes the most buildings before time runs out wins", "Gana quien destruya más construcciones antes de que acabe el tiempo");
	case Goal::SlugFest: return tr("Vence quem matar mais tropas até o fim do tempo", "Whoever kills the most troops before time runs out wins", "Gana quien mate más tropas antes de que acabe el tiempo");
	case Goal::King: return fmt(tr("Vence quem tiver primeiro um castelo de nível %d", "The first to own a level %d keep wins", "Gana el primero que tenga un castillo de nivel %d"), world.options().maxKeep + 1);
	case Goal::Merchants: return fmt(tr("Vence quem juntar primeiro %d de cada recurso", "The first to gather %d of every resource wins", "Gana el primero que reúna %d de cada recurso"), int(world.options().target));
	case Goal::Horde:
		return world.players[size_t(me)].team ? tr("Todos os lados se uniram contra a horda: destrua as construções dela", "Every side has united against the horde: destroy its buildings", "Todos los bandos se unieron contra la horda: destruye sus construcciones")
											  : tr("Você é a horda: destrua as construções de todos os lados, unidos contra você", "You are the horde: destroy the buildings of every side united against you", "Eres la horda: destruye las construcciones de todos los bandos unidos contra ti");
	case Goal::Titans: return tr("Destrua as construções de todos os inimigos. Cada lado tem um titã, e os heróis deles estão no nível mais alto", "Destroy every enemy's buildings. Each side has a titan, and their heroes are at the highest level", "Destruye las construcciones de todos los enemigos. Cada bando tiene un titán y sus héroes están en el nivel más alto");
	case Goal::Flags: return tr("Converta todas as bandeiras do mapa. Elas não podem ser destruídas, e cada lado começa com uma", "Convert every flag on the map. Flags cannot be destroyed, and each side starts with one", "Convierte todas las banderas del mapa. No se pueden destruir, y cada bando empieza con una");
	default: return world.script.castles ? tr("Destrua as construções de todos os inimigos", "Destroy every enemy's buildings", "Destruye las construcciones de todos los enemigos") : tr("Derrote todas as tropas inimigas", "Defeat every enemy troop", "Derrota a todas las tropas enemigas");
	}
}

void Game::panelGoals(Rect r)
{
	float y = r.y;
	auto line = [&](const std::string &s, Color c, float size, float gap) {
		for (const std::string &l : t_.wrap(Font::Body, size, s, r.w)) t_.draw(Font::Body, size, r.x, y, l, c), y += size * 1.28f;
		y += gap;
	};
	t_.draw(Font::Title, 30 * S, r.x + r.w / 2, y, t_.fit(Font::Title, 30 * S, gameName(map_.name), r.w), kPale, Align::Center);
	y += 52 * S;
	auto name = [&](int side) { return side >= 0 && side < kMaxPlayers ? world.players[size_t(side)].name : std::string("?"); };
	std::vector<std::string> list { goalText() };
	auto add = [&](const std::string &s) {
		if (std::find(list.begin(), list.end(), s) == list.end()) list.push_back(s);
	};
	for (const MapTrigger &t : world.script.triggers) {
		bool win = false, lose = false;
		const bool any = t.side < 0 || t.side >= kNoSide;
		for (const MapEffect &e : t.effects) {
			const bool hits[] = { true, any || t.side == me, any || t.side != me, e.side == me, e.side != me };
			const bool here = e.on && (e.who < 0 || e.who > 4 || hits[e.who]);
			win |= here && e.type == eWin, lose |= here && e.type == eLose;
		}
		const std::string what = t.arg == -1 || !t.code ? "" : rules_.nameOf(t.code);
		const auto count = [&](const char *of) { return fmt("%d × %s", std::max<int>(1, t.amount), what.empty() ? of : what.c_str()); };
		if (win) {
			if (t.cond == cSideOut) add(fmt(tr("Derrote %s", "Defeat %s", "Derrota a %s"), name(t.arg).c_str()));
			else if (t.cond == cHeroAt || t.cond == cUnitAt) add(tr("Leve o herói ao destino no mapa", "Bring your hero to the destination on the map", "Lleva al héroe a su destino en el mapa"));
			else if (t.cond == cHeroDead) add(fmt(tr("Mate o herói de %s", "Kill the hero of %s", "Mata al héroe de %s"), name(t.side).c_str()));
			else if (t.cond == cBuild) add(fmt(tr("Construa: %s", "Build: %s", "Construye: %s"), count(tr("qualquer construção", "any building", "cualquier construcción")).c_str()));
			else if (t.cond == cMake) add(fmt(tr("Treine: %s", "Train: %s", "Entrena: %s"), count(tr("qualquer tropa", "any troop", "cualquier tropa")).c_str()));
			else if (t.cond == cConverted) add(fmt(tr("Converta: %s", "Convert: %s", "Convierte: %s"), count(tr("qualquer construção", "any building", "cualquier construcción")).c_str()));
			else if (t.cond == cKillUnit && what.size()) add(fmt(tr("Mate: %s", "Kill: %s", "Mata: %s"), count("").c_str()));
			else if (t.cond == cRaze && what.size()) add(fmt(tr("Destrua: %s", "Raze: %s", "Destruye: %s"), count("").c_str()));
			else if (t.cond == cCounter) add(fmt(tr("Chegue a %d na contagem", "Reach a count of %d", "Llega a %d en el recuento"), t.amount));
		}
		if (lose) {
			if (t.cond == cHeroDead && t.side == me) add(tr("Seu herói não pode morrer", "Your hero must not die", "Tu héroe no puede morir"));
			else if (t.cond == cSideOut) add(fmt(tr("%s não pode cair", "%s must not fall", "%s no puede caer"), name(t.arg).c_str()));
			else if (t.cond == cRaze) add(fmt(tr("Não deixe destruírem: %s", "Do not let this be destroyed: %s", "No dejes que destruyan: %s"), rules_.nameOf(t.code).c_str()));
			else if (t.cond == cTime) add(tr("Termine antes que o relógio zere", "Finish before the clock runs out", "Termina antes de que el reloj llegue a cero"));
		}
	}
	for (const std::string &s : list) {
		r_.rect(r.x, y + 9 * S, 9 * S, 9 * S, kAmber);
		const float keep = r.x;
		r.x += 26 * S, r.w -= 26 * S;
		line(s, kPale, 25 * S, 8 * S);
		r.x = keep, r.w += 26 * S;
	}
	if (const std::string own = gameText(latin1ToUtf8(vfs_.text(quest.text))); !quest.text.empty() && !own.empty()) {
		y += 10 * S;
		for (const std::string &s : split(own, "\r\n")) line(s, kDim, 23 * S, 2 * S);
	}
}

void Game::drawClock()
{
	const Script &s = world.script;
	const bool race = s.goal == Goal::RazeFest || s.goal == Goal::SlugFest;
	if (!lesson_.empty()) return;
	const int end = s.clockEnd ? s.clockEnd : s.deadline && world.now < s.deadline ? s.deadline : 0;
	float y = (s_.touch ? 74 : 58) * S;
	const float z = (s_.touch ? 34 : 28) * S, W = float(r_.width());
	auto box = [&](const std::string &t, Color c) {
		const float w = t_.width(Font::Bold, z, t) + 36 * S;
		r_.rect(W / 2 - w / 2, y, w, z * 1.45f, rgb(0x000000, 150));
		t_.draw(Font::Bold, z, W / 2, y + z * 0.12f, t, c, Align::Center);
		y += z * 1.6f;
	};
	if (end && (s.clockEnd || race || quest.on())) {
		const int left = std::max(0, end - world.now) / kTicksPerSecond;
		box(fmt("%d:%02d", left / 60, left % 60), left < 60 && int(real_ * 2) % 2 ? rgb(0xFF6A4A) : kPale);
	}
	if (s.goal == Goal::Merchants) box(fmt(tr("Menor recurso: %d / %d", "Lowest resource: %d / %d", "Recurso más bajo: %d / %d"), world.goodsOf(me), int(s.options.target)), rgb(0xFFE080));
	if (s.goal == Goal::Flags) {
		const auto [own, all] = world.flagsOf(me);
		box(fmt(tr("Bandeiras: %d / %d", "Flags: %d / %d", "Banderas: %d / %d"), own, all), rgb(0xFFE080));
	}
	if (s.counterOn) {
		int goal = 0;
		for (const MapTrigger &t : s.triggers)
			if (t.cond == cCounter) goal = std::max<int>(goal, t.amount);
		box(goal ? fmt("%d / %d", s.counter, goal) : std::to_string(s.counter), rgb(0xFFE080));
	}
}

// ---------------------------------------------------------------- clima

void Game::drawWeather(double dt)
{
	const float W = float(r_.width()), H = float(r_.height());
	if (world.night()) r_.rect(0, 0, W, H, rgb(0x060C28, 118));
	if (world.now < world.script.rain) {
		const float len = 34 * S, thick = std::max(1.f, 1.4f * S);
		const int drops = s_.touch ? 170 : 260;
		for (int i = 0; i < drops; i++) {
			const float speed = 1500 + float(i * 37 % 500), t = float(std::fmod(real_ * double(speed) * S + i * 7919 % 4096, double(H + len * 2)));
			const float x = float(std::fmod(i * 6151.0 + double(int(real_ * double(speed) * S / (H + len * 2)) * 389 % 997), double(W + H * 0.2f)));
			r_.line(x - t * 0.18f, t - len, x - (t + len) * 0.18f, t, thick, rgb(0xB8C8E0, 70));
		}
		if (panel_ == kNoPanel && !paused_) {
			if (real_ >= rainAt_) rainAt_ = real_ + 6.9, a_.play("Rain.wav", 0.35f);
			if ((thunder_ -= dt) < 0) {
				thunder_ = 7 + double(u32(real_ * 1000) % 11);
				flash_ = 0.35;
				a_.play("LightningL1.wav", 0.4f);
			}
		}
	}
	if (flash_ > 0) {
		r_.rect(0, 0, W, H, rgb(0xE8F0FF, u8(std::clamp(flash_ * 420, 0.0, 150.0))));
		flash_ -= dt;
	}
}
