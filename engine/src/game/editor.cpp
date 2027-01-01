// O miolo do editor de mapas: abrir e gravar, desfazer, as ferramentas e os ponteiros.
#include "game/editor.h"
#include "game/gametext.h"
#include "game/ids.h"

#include <SDL.h>
#include <cmath>
#include <ctime>

namespace {
constexpr size_t kUndos = 60;
constexpr Color kGood = rgb(0xB8F090), kWarn = rgb(0xFFC060);
/// Onde os lados novos começam, em doze avos do mapa.
constexpr int kCorners[][2] = { { 2, 2 }, { 10, 10 }, { 10, 2 }, { 2, 10 }, { 6, 2 }, { 6, 10 }, { 2, 6 }, { 10, 6 } };

bool sideRace(int r) { return r >= 0 && r < int(races().size()); }
} // namespace

EditOrder EditOrder::read(const Ini &m)
{
	EditOrder o;
	o.file = m.str("edit"), o.from = m.str("edit.from"), o.title = m.str("edit.title");
	static const int cells[] = { 64, 128, 192, 256 };
	o.cells = cells[std::clamp(m.num("edit.size", 1), 0, 3)];
	if (const std::string g = m.str("edit.ground", "G"); !g.empty() && kGrounds.find(g[0]) != kGrounds.npos) o.ground = g[0];
	return o;
}

Editor::Editor(const Vfs &vfs, const Rules &rules, Renderer &r, Text &text, Audio &audio, Settings &settings, const std::string &userDir)
	: Skin(r, text, settings), vfs_(vfs), rules_(rules), a_(audio), user_(userDir), pieces_(vfs), terrain_(pieces_)
{
	rng_.seed(u32(time(nullptr)) | 1);
}
Editor::~Editor() = default;

std::string Editor::path(const char *tail) const { return user_ + "/maps/" + order_.file.substr(1) + tail; }

bool Editor::own(const std::string &file, Scenario &out)
{
	const Bytes d = readFile(file);
	return !d.empty() && readScenario(vfs_, order_.file, d, out);
}

void Editor::dropDraft() { ::remove(path(".draft").c_str()); }

bool Editor::open(const EditOrder &o)
{
	if (!o.on() || o.file.find_first_of("/\\:", 1) != std::string::npos) return false;
	order_ = o;
	Scenario m;
	if (own(path(".draft"), m)) {
		map_ = std::move(m), dirty_ = true;
		say(tr("Recuperei o que não tinha sido gravado", "Recovered your unsaved work", "Recuperé lo que no se había guardado"), kGood);
	} else if (own(path(""), m)) map_ = std::move(m);
	else {
		if (o.from.empty()) {
			terrain_.fill(m, corners_, o.cells, o.ground, rng_);
			for (int i = 0; i < 2; i++) m.starts.push_back({ true, i, m.w * kCorners[i][0] / 12, m.h * kCorners[i][1] / 12, i });
		} else if (!loadScenario(vfs_, o.from, m)) return false;
		if (o.from.rfind("random:", 0) == 0)
			for (size_t i = 0; i < m.starts.size(); i++) m.starts[i].race = int(i), m.starts[i].team = int(i);
		// Nos mapas de escaramuça do jogo todos os lados vêm no mesmo time: quem escolhe é a tela da partida.
		if (m.triggers.empty() && std::all_of(m.starts.begin(), m.starts.end(), [&](const MapStart &s) { return s.team == m.starts[0].team; }))
			for (size_t i = 0; i < m.starts.size(); i++) m.starts[i].team = int(i % 6);
		if (!o.title.empty() || o.from.empty() || o.from.rfind("random:", 0) == 0) m.name = o.title.empty() ? tr("Mapa sem nome", "Untitled map", "Mapa sin nombre") : o.title;
		else m.name = gameName(m.name);
		map_ = std::move(m), dirty_ = true;
	}
	map_.file = order_.file;
	packSides(map_);
	for (MapStart &s : map_.starts)
		if (!sideRace(s.race)) s.race = rng_.range(0, 15); // o cenário deixava à sorte
	corners_ = terrain_.read(map_);
	wake();
	const MapStart first = map_.starts.empty() ? MapStart { true, 0, map_.w / 2, map_.h / 2 } : map_.starts[0];
	layout();
	centerOn(float(first.cx * kCellW), float(first.cy * kCellH));
	return true;
}

void Editor::wake()
{
	art_ = std::make_unique<Art>(vfs_, r_);
	art_->remade = s_.remade, art_->faces = s_.faces;
	tiles_.clear(), thumbs_.clear(), waterTex_ = miniTex_ = 0, waterSide_ = 0;
	buttons_.clear(), live_.clear(), fingers_.clear();
	gesture_ = gNone, leftDown_ = middle_ = miniDrag_ = rightDown_ = listDrag_ = false, stroking_ = grabbed_ = false, sliderId_ = 0;
	r_.setVsync(s_.video.vsync);
	a_.volumes(s_.effects, s_.voices, s_.music * 0.6f);
	a_.playlist({ "Ambient1.mp3", "Ambient2.mp3", "Ambient3.mp3", "Ambient4.mp3", "Ambient5.mp3", "Ambient6.mp3", "Ambient7.mp3" });
	groundChanged();
	entries();
}

void Editor::preload(const std::function<void(float)> &progress)
{
	size_t i = 0;
	const size_t n = map_.tiles.size();
	for (const MapTile &t : map_.tiles) {
		tile(t.code);
		if (++i % 64 == 0) progress(0.5f * float(i) / float(n));
	}
	const auto want = [&](Code art, const AnimInfo &a) {
		if (a.present) art_->want(sheetName(art, kStand), a.fw, a.fh);
	};
	for (const MapObject &m : map_.features) want(m.code, anims(m.code)[kStand]);
	for (const MapObject &m : map_.buildings)
		if (const int d = rules_.build(m.code); d >= 0) want(rules_.builds[size_t(d)].art, rules_.builds[size_t(d)].anims[kStand]);
	for (const MapObject &m : map_.armies)
		if (const int d = rules_.unit(m.code); d >= 0) want(rules_.units[size_t(d)].art, rules_.units[size_t(d)].anims[kStand]);
	const size_t total = std::max<size_t>(1, art_->pending());
	for (size_t left; (left = art_->pending()) > 0;) {
		progress(1 - 0.5f * float(left) / float(total));
		art_->sheet("", 0, 0);
	}
}

bool Editor::save()
{
	map_.players = sideCount();
	drawMinimap(pieces_, tones_, map_);
	const Bytes d = saveScenario(map_);
	if (!writeFile(path(""), d.data(), d.size())) {
		say(tr("Não consegui gravar o mapa: confira o espaço livre", "Could not save the map: check the free space", "No pude guardar el mapa: revisa el espacio libre"), rgb(0xFF7A5A));
		return false;
	}
	dropDraft();
	dirty_ = false;
	say(tr("Mapa gravado", "Map saved", "Mapa guardado"), kGood);
	return true;
}

void Editor::keep()
{
	draftAt_ = 0;
	if (!dirty_ || !order_.on()) return;
	map_.players = sideCount();
	const Bytes d = saveScenario(map_);
	writeFile(path(".draft"), d.data(), d.size());
}

MatchConfig Editor::trial(const HeroSetup &hero) const
{
	static const int money[] = { 100, 250, 500, 1000, 2000 };
	MatchConfig c;
	c.map = order_.file, c.guest = c.trial = true;
	c.setup.scripted = true; // cada lado no lugar dele, mesmo quando a partida de verdade sorteia
	c.setup.options.aiQuits = false;
	c.setup.seed = u32(time(nullptr));
	for (size_t i = 0; i < map_.starts.size() && i < c.setup.players.size(); i++) {
		const MapStart &s = map_.starts[i];
		PlayerSetup &p = c.setup.players[i];
		p.ctl = i ? Ctl::Ai : Ctl::Human;
		p.race = s.race, p.team = s.team, p.color = int(i), p.noHero = s.noHero;
		p.resources = money[std::clamp(s.resources, 0, 4)];
		p.level = std::clamp(s.ai == 7 ? 2 : s.ai - 1, 0, 5), p.mind = s.ai == 0 ? Mind::Still : s.ai == 7 ? Mind::March : Mind::Normal;
		p.name = raceTitle(races()[size_t(s.race)].letter, races()[size_t(s.race)].name);
		if (i == 0) p.hero = hero;
		else p.hero.level = 1 + p.level * 2;
	}
	return c;
}

// ---------------------------------------------------------------- mudanças

void Editor::begin()
{
	undo_.push_back({ map_, corners_ });
	if (undo_.size() > kUndos) undo_.pop_front();
	stroking_ = true, moved_ = false, lastTile_ = -1;
}

void Editor::finish()
{
	if (!stroking_) return;
	stroking_ = grabbed_ = false;
	if (!moved_ || (!undo_.empty() && corners_ == undo_.back().corners && sameMap(map_, undo_.back().map))) { // apagar e pôr igual também não conta
		if (!undo_.empty()) undo_.pop_back();
		return;
	}
	redo_.clear(), dirty_ = true;
	miniAt_ = 0;
}

void Editor::cancel()
{
	if (!stroking_) return;
	stroking_ = grabbed_ = false;
	if (undo_.empty()) return;
	if (moved_) map_ = std::move(undo_.back().map), corners_ = std::move(undo_.back().corners), groundChanged();
	undo_.pop_back();
}

void Editor::undo(bool again)
{
	std::deque<Step> &from = again ? redo_ : undo_, &to = again ? undo_ : redo_;
	if (stroking_ || from.empty()) return;
	to.push_back({ std::move(map_), std::move(corners_) });
	map_ = std::move(from.back().map), corners_ = std::move(from.back().corners);
	from.pop_back();
	sel_ = {}, dirty_ = true;
	if (event_ >= int(map_.triggers.size())) event_ = 0;
	groundChanged();
	entries();
}

void Editor::groundChanged()
{
	buildCells(pieces_, map_);
	Bytes water(map_.cells.size());
	for (size_t i = 0; i < water.size(); i++) water[i] = map_.cells[i] == kWater ? 255 : 0;
	if (waterTex_ && waterSide_ != map_.w) r_.release(waterTex_), waterTex_ = 0;
	if (!waterTex_) waterTex_ = r_.texture(map_.w, map_.h, Renderer::R8, water.data(), true, false), waterSide_ = map_.w;
	else r_.update(waterTex_, 0, 0, map_.w, map_.h, water.data());
	if (miniAt_ < 0) miniAt_ = real_ + 0.25;
}

// ---------------------------------------------------------------- ferramentas

/// Verdadeiro para as que valem por onde o ponteiro passa; as outras põem uma coisa por vez.
bool Editor::sweeps()
{
	return tool_ == kGround || tool_ == kRoad || tool_ == kWall || tool_ == kErase || (tool_ == kDecor && spread_) || (tool_ == kPiece && !entries_.empty() && !pieces_.ground(entries_[size_t(item_[kPiece])].code).large);
}

void Editor::cellAt(float sx, float sy, int &cx, int &cy) const
{
	float wx, wy;
	toWorld(sx, sy, wx, wy);
	cx = int(std::floor(wx / kCellW)), cy = int(std::floor(wy / kCellH));
}

void Editor::stroke(float sx, float sy, bool first)
{
	float wx, wy;
	toWorld(sx, sy, wx, wy);
	const int tx = int(std::floor(wx / kTileW)), ty = int(std::floor(wy / kTileH));
	std::vector<int> changed;
	if (tool_ == kGround) {
		if (entries_.empty()) return;
		const float half = float(size_ - 1) / 2;
		const int x0 = int(std::floor(wx / kTileW - half + 0.5f)), y0 = int(std::floor(wy / kTileH - half + 0.5f)), key = (y0 + 64) * 256 + x0 + 64;
		if (key == lastTile_) return;
		lastTile_ = key;
		std::vector<int> spots;
		const char type = kGrounds[size_t(item_[kGround])];
		for (int y = y0; y < y0 + size_; y++)
			for (int x = x0; x < x0 + size_; x++)
				if (x >= 0 && y >= 0 && x <= map_.tilesW && y <= map_.tilesH && corners_[size_t(y * (map_.tilesW + 1) + x)] != type) spots.push_back(y * (map_.tilesW + 1) + x);
		if (spots.empty()) return;
		terrain_.paint(map_, corners_, spots, type, rng_, changed);
	} else if (tool_ == kRoad || tool_ == kWall) {
		if (tx < 0 || ty < 0 || tx >= map_.tilesW || ty >= map_.tilesH) return;
		const int at = ty * map_.tilesW + tx;
		if (at == lastTile_) return;
		const char kind = tool_ == kRoad ? 'R' : 'B';
		bool ok = true;
		if (first || lastTile_ < 0) ok = terrain_.path(map_, corners_, at, -1, kind, rng_, changed);
		else
			for (int from = lastTile_; from != at && ok;) { // o ponteiro pode pular peças: anda uma a uma
				const int x = from % map_.tilesW, y = from / map_.tilesW, next = std::abs(tx - x) >= std::abs(ty - y) ? from + (tx > x ? 1 : -1) : from + (ty > y ? map_.tilesW : -map_.tilesW);
				ok = terrain_.path(map_, corners_, next, from, kind, rng_, changed), from = next;
			}
		lastTile_ = at;
		if (!ok) say(kind == 'R' ? tr("Aqui não há estrada: ela só passa por um terreno inteiro de grama, terra, areia, neve ou selva", "No road here: it only runs over full grass, dirt, sand, snow or jungle", "Aquí no hay camino: solo pasa por un terreno entero de hierba, tierra, arena, nieve o selva")
								 : tr("Aqui não há mureta: ela só passa por um terreno inteiro de grama ou terra", "No low wall here: it only runs over full grass or dirt", "Aquí no hay muro bajo: solo pasa por un terreno entero de hierba o tierra"),
				 kWarn);
	} else if (tool_ == kPiece) {
		const int at = ty * 4096 + tx;
		if (at == lastTile_) return;
		lastTile_ = at;
		put(int(std::floor(wx / kCellW)), int(std::floor(wy / kCellH)));
		return;
	} else if (tool_ == kDecor) {
		if (!first && std::hypot(wx - sprinkled_[0], wy - sprinkled_[1]) < 30.f + 34.f * float(size_)) return;
		sprinkled_[0] = wx, sprinkled_[1] = wy;
		sprinkle(wx, wy);
		return;
	} else {
		wipe(sx, sy, first);
		return;
	}
	if (changed.empty()) return;
	moved_ = true;
	groundChanged();
}

void Editor::sprinkle(float wx, float wy)
{
	if (entries_.empty()) return;
	const Code chosen = entries_[size_t(item_[kDecor])].code;
	std::vector<Code> kin;
	for (const Entry &e : entries_)
		if (e.code == chosen || (mixed_ && e.code.str().substr(0, 3) == chosen.str().substr(0, 3))) kin.push_back(e.code);
	const float far = 40.f + 60.f * float(size_);
	const std::vector<u8> houses = taken();
	for (int n = amount_ * size_ * size_, tries = n * 4; n > 0 && tries > 0; tries--) {
		const float a = float(rng_.range(0, 6282)) / 1000, d = std::sqrt(float(rng_.range(0, 1000)) / 1000) * far;
		const int cx = int((wx + std::cos(a) * d) / kCellW), cy = int((wy + std::sin(a) * d * 0.75f) / kCellH);
		if (cx < 0 || cy < 0 || cx >= map_.w || cy >= map_.h) continue;
		const size_t at = size_t(cy * map_.w + cx);
		if (map_.cells[at] != kFree || houses[at]) continue; // não cai em cima de outra pedra nem dentro da água
		map_.features.push_back({ kin[size_t(rng_.range(0, int(kin.size()) - 1))], cx, cy, kNoSide });
		n--, moved_ = true;
	}
	groundChanged();
}

std::vector<u8> Editor::taken(int except) const
{
	std::vector<u8> out(size_t(map_.w * map_.h));
	for (size_t i = 0; i < map_.buildings.size(); i++) {
		const MapObject &m = map_.buildings[i];
		const int d = rules_.build(m.code);
		if (int(i) == except || d < 0) continue;
		const BuildDef &b = rules_.builds[size_t(d)];
		for (int y = 0; y < b.h; y++)
			for (int x = 0; x < b.w; x++)
				if (const int px = baseLeft(m.cx, b.w) + x, py = m.cy + y; b.blocks(x, y) && px >= 0 && py >= 0 && px < map_.w && py < map_.h) out[size_t(py * map_.w + px)] = 1;
	}
	return out;
}

bool Editor::fits(Code c, int cx, int cy, const std::vector<u8> &used) const
{
	const int d = rules_.build(c);
	if (d < 0) return false;
	const BuildDef &b = rules_.builds[size_t(d)];
	for (int y = 0; y < b.h; y++)
		for (int x = 0; x < b.w; x++) {
			if (!b.blocks(x, y)) continue;
			const int px = baseLeft(cx, b.w) + x, py = cy + y;
			if (px < 1 || py < 1 || px >= map_.w - 1 || py >= map_.h - 1) return false;
			if (const size_t i = size_t(py * map_.w + px); map_.cells[i] != kFree || used[i]) return false;
		}
	return true;
}

/// Põe na célula o que a ferramenta tem na mão.
bool Editor::put(int cx, int cy)
{
	if (cx < 0 || cy < 0 || cx >= map_.w || cy >= map_.h) return false;
	const size_t at = size_t(cy * map_.w + cx);
	const auto entry = [&]() -> const Entry * { return entries_.empty() ? nullptr : &entries_[size_t(std::clamp(item_[size_t(tool_)], 0, int(entries_.size()) - 1))]; };
	switch (tool_) {
	case kPiece: {
		const Entry *e = entry();
		if (!e) return false;
		const int side = pieces_.ground(e->code).large ? 2 : 1, tx = cx / 10, ty = cy / 10;
		for (int y = 0; y < side; y++)
			for (int x = 0; x < side; x++) {
				if (tx + x >= map_.tilesW || ty + y >= map_.tilesH) continue;
				MapTile &t = map_.tiles[size_t((ty + y) * map_.tilesW + tx + x)];
				t = { e->code, u8(x), u8(y) };
				const auto c = terrain_.cornersOf(t);
				for (int k = 0; k < 4; k++) corners_[size_t((ty + y + (k >> 1)) * (map_.tilesW + 1) + tx + x + (k & 1))] = c[size_t(k)];
			}
		moved_ = true;
		groundChanged();
		return true;
	}
	case kDecor:
		if (const Entry *e = entry()) {
			map_.features.push_back({ e->code, cx, cy, kNoSide });
			moved_ = true;
			groundChanged();
			return true;
		}
		return false;
	case kHouse: {
		const Entry *e = entry();
		if (!e) return false;
		if (!fits(e->code, cx, cy, taken())) {
			say(tr("Não cabe aqui: a base precisa de chão livre", "It does not fit here: the base needs free ground", "No cabe aquí: la base necesita suelo libre"), kWarn);
			return false;
		}
		map_.buildings.push_back({ e->code, cx, cy, side_ });
		return moved_ = true;
	}
	case kTroop: {
		const Entry *e = entry();
		if (!e) return false;
		const int d = rules_.unit(e->code), layer = d < 0 ? 0 : rules_.units[size_t(d)].layer;
		if ((map_.cells[at] == kRock && layer != 1) || (map_.cells[at] == kWater && layer == 0) || (layer != 1 && taken()[at])) {
			say(tr("Esta tropa não fica aqui", "This troop cannot stand here", "Esta tropa no puede estar aquí"), kWarn);
			return false;
		}
		map_.armies.push_back({ e->code, cx, cy, side_ });
		return moved_ = true;
	}
	case kChest:
		if (map_.cells[at] != kFree || taken()[at]) {
			say(tr("O baú precisa de chão livre", "The chest needs free ground", "El cofre necesita suelo libre"), kWarn);
			return false;
		}
		map_.chests.push_back({ Code("IMAP"), cx, cy, kNoSide });
		return moved_ = true;
	case kSpot:
		if (const int i = item_[kSpot]; i < sideCount()) {
			map_.starts[size_t(i)].cx = cx, map_.starts[size_t(i)].cy = cy;
			moved_ = true;
			if (int bx, by; !startFits(i, bx, by)) say(tr("O castelo não cabe perto daqui", "The keep does not fit near here", "El castillo no cabe cerca de aquí"), kWarn);
			return true;
		}
		return false;
	default: return false;
	}
}

void Editor::place(float sx, float sy)
{
	int cx, cy;
	cellAt(sx, sy, cx, cy);
	if (tool_ == kHouse && !entries_.empty())
		if (const int d = rules_.build(entries_[size_t(item_[kHouse])].code); d >= 0) cy -= rules_.builds[size_t(d)].h / 2;
	const bool alone = !stroking_;
	if (alone) begin();
	if (put(cx, cy)) a_.play("Click1.wav", 0.4f);
	if (alone) finish();
}

MapObject *Editor::object(Ref r)
{
	auto *list = r.kind == kFeature ? &map_.features : r.kind == kBuilding ? &map_.buildings : r.kind == kArmy ? &map_.armies : r.kind == kBox ? &map_.chests : nullptr;
	return list && r.i >= 0 && size_t(r.i) < list->size() ? &(*list)[size_t(r.i)] : nullptr;
}

/// O que está debaixo do ponteiro; `kinds`: um bit por Kind.
Editor::Ref Editor::pick(float sx, float sy, int kinds) const
{
	float wx, wy;
	toWorld(sx, sy, wx, wy);
	const float slack = s_.touch ? 14.f : 4.f;
	Ref best;
	float score = 1e9f;
	const auto offer = [&](int kind, size_t i, float d) {
		if (d < score) score = d, best = { kind, int(i) };
	};
	if (kinds >> kArmy & 1)
		for (size_t i = 0; i < map_.armies.size(); i++) {
			const float ex = float(map_.armies[i].cx * kCellW + 16), ey = float(map_.armies[i].cy * kCellH + 12);
			if (std::fabs(wx - ex) < 17 + slack && wy > ey - 44 - slack && wy < ey + 12 + slack) offer(kArmy, i, std::fabs(wx - ex) + std::fabs(wy - ey + 18) * 0.7f);
		}
	if (kinds >> kBox & 1)
		for (size_t i = 0; i < map_.chests.size(); i++) {
			const float ex = float(map_.chests[i].cx * kCellW + 16), ey = float(map_.chests[i].cy * kCellH + 12);
			if (std::fabs(wx - ex) < 17 + slack && std::fabs(wy - ey) < 14 + slack) offer(kBox, i, std::fabs(wx - ex) + std::fabs(wy - ey));
		}
	if (kinds >> kStart & 1)
		for (size_t i = 0; i < map_.starts.size(); i++) {
			const float ex = float(map_.starts[i].cx * kCellW + 16), ey = float(map_.starts[i].cy * kCellH + 12);
			if (std::fabs(wx - ex) < 70 + slack && std::fabs(wy - ey) < 50 + slack) offer(kStart, i, 90 + std::fabs(wx - ex) + std::fabs(wy - ey));
		}
	if (kinds >> kBuilding & 1)
		for (size_t i = 0; i < map_.buildings.size(); i++) {
			const MapObject &m = map_.buildings[i];
			const int d = rules_.build(m.code);
			const int bw = d < 0 ? 2 : rules_.builds[size_t(d)].w, bh = d < 0 ? 2 : rules_.builds[size_t(d)].h;
			const float x0 = float(baseLeft(m.cx, bw) * kCellW), y0 = float(m.cy * kCellH), w = float(bw * kCellW), h = float(bh * kCellH);
			if (wx >= x0 && wx <= x0 + w && wy >= y0 - 40 && wy <= y0 + h) offer(kBuilding, i, 60 + (std::fabs(wx - x0 - w / 2) + std::fabs(wy - y0 - h / 2)) * 0.2f);
		}
	if (kinds >> kFeature & 1)
		for (size_t i = 0; i < map_.features.size(); i++) {
			const MapObject &m = map_.features[i];
			const auto it = anims_.find(m.code);
			const AnimInfo a = it == anims_.end() ? AnimInfo {} : it->second[kStand];
			const float ex = float(m.cx * kCellW + 16), ey = float(m.cy * kCellH + 12), half = std::clamp(float(a.fw) / 2, 16.f, 56.f), up = std::clamp(float(a.hotY), 14.f, 110.f);
			if (std::fabs(wx - ex) < half + slack && wy > ey - up - slack && wy < ey + 14 + slack) offer(kFeature, i, 20 + std::fabs(wx - ex) + std::fabs(wy - ey + 10) * 0.8f);
		}
	return best;
}

void Editor::remove(Ref r)
{
	if (r.kind == kStart) {
		if (sideCount() <= 1) return;
		const auto without = [&](int side) { return side == r.i ? kNoSide : side > r.i && side < kNoSide ? side - 1 : side; };
		for (auto *list : { &map_.buildings, &map_.armies })
			for (MapObject &m : *list) m.side = without(m.side);
		for (MapTrigger &t : map_.triggers) {
			t.side = i16(without(t.side));
			if (trig::argIsSide(t.cond)) t.arg = t.cond == trig::cSideOut && t.arg == r.i ? std::max(0, r.i - 1) : without(t.arg);
			for (MapEffect &e : t.effects) e.side = i16(without(e.side));
		}
		map_.starts.erase(map_.starts.begin() + r.i);
		item_[kSpot] = std::min(item_[kSpot], sideCount() - 1);
		if (side_ < kNoSide && side_ >= sideCount()) side_ = kNoSide;
	} else {
		auto *list = r.kind == kFeature ? &map_.features : r.kind == kBuilding ? &map_.buildings : r.kind == kArmy ? &map_.armies : r.kind == kBox ? &map_.chests : nullptr;
		if (!list || size_t(r.i) >= list->size()) return;
		list->erase(list->begin() + r.i);
	}
	moved_ = true, sel_ = {};
	if (r.kind == kFeature) groundChanged();
}

void Editor::wipe(float sx, float sy, bool first)
{
	float wx, wy;
	toWorld(sx, sy, wx, wy);
	// Primeiro o que está bem debaixo do ponteiro; com o pincel maior, tudo em volta.
	if (first || size_ == 1)
		if (const Ref r = pick(sx, sy, wipes_ & 15); r.kind != kNone) remove(r);
	bool trees = false;
	if (size_ > 1) {
		const float far = 26.f + 50.f * float(size_ - 1);
		const auto near = [&](const MapObject &m) { return std::hypot(float(m.cx * kCellW + 16) - wx, (float(m.cy * kCellH + 12) - wy) * 1.33f) < far; };
		std::vector<MapObject> *lists[] = { &map_.features, &map_.buildings, &map_.armies, &map_.chests };
		for (int k = 0; k < 4; k++)
			if (wipes_ >> k & 1)
				if (const size_t n = std::erase_if(*lists[k], near); n) moved_ = true, sel_ = {}, trees |= k == kFeature;
	}
	std::vector<int> changed;
	const int tx = int(std::floor(wx / kTileW)), ty = int(std::floor(wy / kTileH));
	if (wipes_ & 16 && tx >= 0 && ty >= 0 && tx < map_.tilesW && ty < map_.tilesH) terrain_.clear(map_, corners_, ty * map_.tilesW + tx, rng_, changed);
	if (!changed.empty()) moved_ = true;
	if (trees || !changed.empty()) groundChanged();
}

void Editor::sample(float sx, float sy)
{
	float wx, wy;
	toWorld(sx, sy, wx, wy);
	const int x = std::clamp(int(std::floor(wx / kTileW + 0.5f)), 0, map_.tilesW), y = std::clamp(int(std::floor(wy / kTileH + 0.5f)), 0, map_.tilesH);
	if (tool_ == kGround) {
		if (const size_t g = kGrounds.find(corners_[size_t(y * (map_.tilesW + 1) + x)]); g != kGrounds.npos) item_[kGround] = int(g);
		return;
	}
	const int tx = std::clamp(int(std::floor(wx / kTileW)), 0, map_.tilesW - 1), ty = std::clamp(int(std::floor(wy / kTileH)), 0, map_.tilesH - 1);
	const Code c = map_.tiles[size_t(ty * map_.tilesW + tx)].code;
	for (size_t g = 0; g < Terrain::sets().size(); g++)
		if (c.str().rfind(Terrain::sets()[g], 0) == 0) group_[kPiece] = int(g);
	entries();
	for (size_t i = 0; i < entries_.size(); i++)
		if (entries_[i].code == c) item_[kPiece] = int(i);
}

void Editor::moveTo(Ref r, int cx, int cy)
{
	cx = std::clamp(cx, 0, map_.w - 1), cy = std::clamp(cy, 0, map_.h - 1);
	if (r.kind == kStart) {
		MapStart &s = map_.starts[size_t(r.i)];
		if (s.cx == cx && s.cy == cy) return;
		s.cx = cx, s.cy = cy, moved_ = true;
		return;
	}
	MapObject *m = object(r);
	if (!m || (m->cx == cx && m->cy == cy)) return;
	if (r.kind == kBuilding && !fits(m->code, cx, cy, taken(r.i))) return;
	if ((r.kind == kArmy || r.kind == kBox) && map_.cells[size_t(cy * map_.w + cx)] == kRock) return;
	m->cx = cx, m->cy = cy, moved_ = true;
	if (r.kind == kFeature) groundChanged();
}

/// O encaixe do castelo mais perto do começo do lado, como a partida procura (World::start).
bool Editor::startFits(int side, int &bx, int &by) const
{
	const MapStart &s = map_.starts[size_t(side)];
	const Code keep = rules_.keepOf(s.race);
	const int d = rules_.build(keep);
	if (d < 0) return false;
	const BuildDef &b = rules_.builds[size_t(d)];
	const int kx = std::clamp(s.cx, b.w, std::max(b.w, map_.w - b.w - 1)), ky = std::clamp(s.cy - b.h / 2, 1, std::max(1, map_.h - b.h - 3));
	const std::vector<u8> used = taken();
	int best = 1 << 30;
	bx = kx, by = ky;
	for (int y = -14; y <= 14; y++)
		for (int x = -14; x <= 14; x++)
			if (x * x + y * y < best && fits(keep, kx + x, ky + y, used)) best = x * x + y * y, bx = kx + x, by = ky + y;
	return best < 1 << 30;
}

void Editor::setSides(int n)
{
	n = std::clamp(n, 1, 6);
	if (n == sideCount()) return;
	begin();
	while (sideCount() > n) remove({ kStart, sideCount() - 1 });
	while (sideCount() < n) {
		// O lugar mais longe de todos os outros onde o castelo cabe.
		const int i = sideCount();
		int best = -1, score = -1;
		std::array<bool, 8> team {};
		for (const MapStart &s : map_.starts) team[size_t(s.team & 7)] = true;
		int free = 0;
		while (free < 7 && team[size_t(free)]) free++;
		map_.starts.push_back({ true, i, 0, 0, free });
		for (int k = 0; k < 8; k++) {
			MapStart &s = map_.starts.back();
			s.cx = map_.w * kCorners[k][0] / 12, s.cy = map_.h * kCorners[k][1] / 12;
			int far = 1 << 20, bx, by;
			for (int j = 0; j < i; j++) far = std::min(far, std::abs(map_.starts[size_t(j)].cx - s.cx) + std::abs(map_.starts[size_t(j)].cy - s.cy));
			if (startFits(i, bx, by)) far += 1 << 20;
			if (far > score) score = far, best = k;
		}
		map_.starts.back().cx = map_.w * kCorners[best][0] / 12, map_.starts.back().cy = map_.h * kCorners[best][1] / 12;
		moved_ = true;
	}
	finish();
	item_[kSpot] = std::min(item_[kSpot], sideCount() - 1);
}

std::vector<Editor::Problem> Editor::check() const
{
	std::vector<Problem> out;
	const auto add = [&](bool grave, const std::string &s, int cx = -1, int cy = -1) { out.push_back({ s, cx, cy, grave }); };
	bool ending = false;
	for (const MapTrigger &t : map_.triggers)
		for (const MapEffect &e : t.effects) ending |= e.on && (e.type == trig::eWin || e.type == trig::eLose);
	if (sideCount() < 2 && !ending) add(true, tr("Só há um lado e nenhum acontecimento dá a vitória: a partida nunca acaba", "There is only one side and no event grants victory: the match never ends", "Solo hay un bando y ningún acontecimiento da la victoria: la partida nunca acaba"));
	std::array<int, 8> teams {};
	for (const MapStart &s : map_.starts) teams[size_t(s.team & 7)]++;
	if (sideCount() > 1 && !ending && std::count_if(teams.begin(), teams.end(), [](int n) { return n > 0; }) < 2) add(true, tr("Todos os lados são do mesmo time", "Every side is on the same team", "Todos los bandos son del mismo equipo"));

	// Por terra, a partir de cada castelo.
	const std::vector<u8> used = taken();
	std::vector<int> region(map_.cells.size(), -1);
	const auto spread = [&](int from, int mark) {
		std::vector<int> open { from };
		region[size_t(from)] = mark;
		while (!open.empty()) {
			const int c = open.back(), x = c % map_.w, y = c / map_.w;
			open.pop_back();
			for (auto [dx, dy] : { std::pair { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }) {
				const int nx = x + dx, ny = y + dy, n = ny * map_.w + nx;
				if (nx < 0 || ny < 0 || nx >= map_.w || ny >= map_.h || region[size_t(n)] >= 0 || map_.cells[size_t(n)] != kFree || used[size_t(n)]) continue;
				region[size_t(n)] = mark, open.push_back(n);
			}
		}
	};
	std::vector<int> home(map_.starts.size(), -1);
	for (int i = 0; i < sideCount(); i++) {
		const MapStart &s = map_.starts[size_t(i)];
		int bx, by;
		if (!startFits(i, bx, by)) {
			add(true, fmt(tr("%s: o castelo não cabe perto do começo", "%s: the keep does not fit near the start", "%s: el castillo no cabe cerca del comienzo"), sideName(i).c_str()), s.cx, s.cy);
			continue;
		}
		const int h = rules_.builds[size_t(rules_.build(rules_.keepOf(s.race)))].h;
		int at = -1;
		for (int r = 0; r < 8 && at < 0; r++)
			for (int y = -r; y <= r && at < 0; y++)
				for (int x = -r; x <= r && at < 0; x++)
					if (const int cx = bx + x, cy = by + h + 1 + y; cx >= 0 && cy >= 0 && cx < map_.w && cy < map_.h && map_.cells[size_t(cy * map_.w + cx)] == kFree && !used[size_t(cy * map_.w + cx)]) at = cy * map_.w + cx;
		if (at < 0) {
			add(true, fmt(tr("%s: não há saída do castelo", "%s: there is no way out of the keep", "%s: no hay salida del castillo"), sideName(i).c_str()), s.cx, s.cy);
			continue;
		}
		if (region[size_t(at)] < 0) spread(at, i);
		home[size_t(i)] = region[size_t(at)];
		if (home[size_t(i)] != home[0] && home[0] >= 0) add(false, fmt(tr("%s não chega por terra até %s", "%s cannot reach %s by land", "%s no llega por tierra hasta %s"), sideName(i).c_str(), sideName(0).c_str()), s.cx, s.cy);
		// Minas ao alcance.
		int near = 0;
		for (const MapObject &m : map_.buildings)
			if (const int d = rules_.build(m.code); d >= 0 && rules_.builds[size_t(d)].mine >= 0 && std::hypot(m.cx - s.cx, (m.cy - s.cy) * 0.75) < 34) near |= 1 << rules_.builds[size_t(d)].mine;
		if (near != 15) {
			static const char *const pt[] = { "ouro", "metal", "cristal", "pedra" }, *const en[] = { "gold", "metal", "crystal", "stone" }, *const es[] = { "oro", "metal", "cristal", "piedra" };
			std::string miss;
			for (int k = 0; k < 4; k++)
				if (!(near >> k & 1)) miss += (miss.empty() ? "" : ", ") + std::string(tr(pt[k], en[k], es[k]));
			add(false, fmt(tr("%s começa longe de minas de: %s", "%s starts far from mines of: %s", "%s empieza lejos de minas de: %s"), sideName(i).c_str(), miss.c_str()), s.cx, s.cy);
		}
	}
	if (sideCount() > 1 && std::all_of(map_.starts.begin(), map_.starts.end(), [&](const MapStart &s) { return s.team == map_.starts[0].team; })) add(false, tr("Todos os lados estão no mesmo time: ninguém tem inimigo", "Every side is on the same team: nobody has an enemy", "Todos los bandos están en el mismo equipo: nadie tiene enemigos"));
	int stuck = 0;
	const MapObject *where = nullptr;
	for (size_t i = 0; i < map_.buildings.size(); i++)
		if (const MapObject &m = map_.buildings[i]; !fits(m.code, m.cx, m.cy, taken(int(i)))) stuck++, where = &m;
	if (stuck) add(false, fmt(tr("%d construções em cima de água, de pedra ou de outra construção", "%d buildings on top of water, rock or another building", "%d construcciones encima de agua, de roca o de otra construcción"), stuck), where->cx, where->cy);
	stuck = 0;
	for (const MapObject &m : map_.armies) {
		const int d = rules_.unit(m.code), layer = d < 0 ? 0 : rules_.units[size_t(d)].layer;
		const u8 c = map_.cells[size_t(m.cy * map_.w + m.cx)];
		if (layer != 1 && (c == kRock || (c == kWater && layer == 0))) stuck++, where = &m;
	}
	if (stuck) add(false, fmt(tr("%d tropas onde não dá para ficar: na partida elas vão para o lugar livre mais perto", "%d troops where they cannot stand: in the match they move to the nearest free spot", "%d tropas donde no pueden estar: en la partida van al lugar libre más cercano"), stuck), where->cx, where->cy);
	for (size_t i = 0; i < map_.triggers.size(); i++) {
		const MapTrigger &t = map_.triggers[i];
		bool any = false, ghost = (t.side >= 0 && t.side < kNoSide && t.side >= sideCount()) || (trig::argIsSide(t.cond) && t.arg >= sideCount() && t.arg < kNoSide);
		for (const MapEffect &e : t.effects) any |= e.on, ghost |= e.on && e.who >= 3 && e.side >= sideCount() && (e.side < kNoSide || e.type == trig::eWin || e.type == trig::eLose || e.type == trig::eReveal || e.type == trig::eScene);
		if (!any) add(false, fmt(tr("O acontecimento %d não faz nada", "Event %d does nothing", "El acontecimiento %d no hace nada"), int(i) + 1));
		if (ghost) add(true, fmt(tr("O acontecimento %d fala de um lado que não existe", "Event %d mentions a side that does not exist", "El acontecimiento %d habla de un bando que no existe"), int(i) + 1));
	}
	if (map_.name.empty()) add(false, tr("O mapa está sem nome", "The map has no name", "El mapa no tiene nombre"));
	std::stable_sort(out.begin(), out.end(), [](const Problem &a, const Problem &b) { return a.grave > b.grave; });
	return out;
}

// ---------------------------------------------------------------- paleta

namespace {
/// O que há de enfeite, pelas primeiras letras do código (docs/FORMATOS.md).
int decorOf(const std::string &c)
{
	const std::string k = c.substr(0, 3);
	const char n = c[3];
	if (k == "FDP" || k == "FPB" || k == "FTB" || k == "FTF" || k == "FTP" || (k == "FPM" && n >= '0' && n <= '8')) return 0;
	if (k == "FPM" || k == "FPP") return 1;
	if (k == "FRB" || k == "FRD" || k == "FRM" || k == "FRP" || k == "FRS" || (k == "FGM" && n >= '2' && n <= '8')) return 2;
	return 3;
}
} // namespace

int Editor::groups() const
{
	switch (tool_) {
	case kPiece: return int(Terrain::sets().size());
	case kDecor: return 4;
	case kHouse: return 4 + int(races().size());
	case kTroop: return 1 + int(races().size());
	default: return 0;
	}
}

std::string Editor::setName(const char *set) const
{
	const auto ground = [](char c) -> std::string {
		switch (c) {
		case 'G': return tr("Grama", "Grass", "Hierba");
		case 'H': return tr("Grama alta", "Tall grass", "Hierba alta");
		case 'D': return tr("Terra", "Dirt", "Tierra");
		case 'E': return tr("Terra seca", "Dry dirt", "Tierra seca");
		case 'S': return tr("Areia", "Sand", "Arena");
		case 'A': return tr("Montanha", "Mountain", "Montaña");
		case 'I': return tr("Neve", "Snow", "Nieve");
		case 'J': return tr("Selva", "Jungle", "Selva");
		case 'U': return tr("Ruínas", "Ruins", "Ruinas");
		case 'K': return tr("Rocha", "Rock", "Roca");
		case 'C': return tr("Caverna", "Cavern", "Caverna");
		case 'L': return tr("Lava", "Lava", "Lava");
		case 'M': return tr("Pântano", "Swamp", "Pantano");
		case 'W': return tr("Água", "Water", "Agua");
		case 'Y': return tr("Água funda", "Deep water", "Agua honda");
		default: return tr("Abismo", "Abyss", "Abismo");
		}
	};
	const std::string a = ground(set[1]);
	if (!set[2]) return a;
	switch (set[2]) {
	case 'X': return a;
	case 'R': return a + tr(": estrada", ": road", ": camino");
	case 'B': return a + tr(": mureta", ": low wall", ": muro bajo");
	case 'F': return a + tr(": com desenho", ": special", ": con dibujo");
	default: return set[1] == 'A' ? a + tr(": picos", ": peaks", ": picos") : a + " + " + lower(ground(set[2]));
	}
}

std::string Editor::groupName(int g) const
{
	switch (tool_) {
	case kPiece: return setName(Terrain::sets()[size_t(g)]);
	case kDecor: return g == 0 ? tr("Árvores", "Trees", "Árboles") : g == 1 ? tr("Plantas", "Plants", "Plantas") : g == 2 ? tr("Pedras", "Rocks", "Piedras") : tr("Ruínas e objetos", "Ruins and objects", "Ruinas y objetos");
	default: return rosterName(tool_ == kTroop, g);
	}
}

std::vector<Editor::Entry> Editor::roster(bool troops, int g) const
{
	std::vector<Entry> out;
	const auto has = [&](Code c) { return std::any_of(out.begin(), out.end(), [&](const Entry &e) { return e.code == c; }); };
	if (troops) {
		for (int u : g ? rules_.troopsOf(g - 1) : rules_.strays()) out.push_back({ rules_.units[size_t(u)].code, rules_.units[size_t(u)].name });
		if (!g) // os que também são de alguma raça, mas andam soltos nos mapas do jogo
			for (const char *c : { "ACSH", "AAIX", "ALIX", "AOMX", "AUMX", "ALMX", "ASPX", "AWOX", "ABEX" })
				if (const int d = rules_.unit(c); d >= 0 && !has(c)) out.push_back({ Code(c), rules_.units[size_t(d)].name });
		return out;
	}
	const auto add = [&](const BuildDef &b) {
		if (b.anims[kStand].present && !has(b.code)) out.push_back({ b.code, b.name });
	};
	const auto special = [](const BuildDef &b) { return b.lair || b.shop || b.shrine || b.temple || b.eyrie; };
	if (g >= 4) {
		for (int l = 0; l < 5; l++)
			if (const int d = rules_.build(rules_.keepOf(g - 4, l)); d >= 0) add(rules_.builds[size_t(d)]);
		for (const BuildOption &o : rules_.options(g - 4))
			if (const int d = rules_.build(o.code); d >= 0) add(rules_.builds[size_t(d)]);
		return out;
	}
	std::unordered_map<Code, bool> known;
	for (size_t r = 0; g == 3 && r < races().size(); r++)
		for (const BuildOption &o : rules_.options(int(r))) known[o.code] = true;
	for (const BuildDef &b : rules_.builds) {
		if (b.flag) continue; // só vale na partida das bandeiras, que as põe sozinha
		if (g == 0 ? b.mine >= 0 : g == 1 ? special(b) : g == 2 ? b.tower || b.wall : b.mine < 0 && !special(b) && !b.tower && !b.wall && !b.keep && !known.count(b.code)) add(b);
	}
	std::stable_sort(out.begin(), out.end(), [&](const Entry &a, const Entry &b) {
		const auto rank = [&](const Entry &e) {
			const BuildDef &d = rules_.builds[size_t(rules_.build(e.code))];
			return g == 0 ? d.mine * 4 + d.mineLevel : g == 2 ? int(d.wall) : 0;
		};
		return rank(a) < rank(b);
	});
	return out;
}

std::string Editor::rosterName(bool troops, int g)
{
	const auto race = [](int r) { return raceTitle(races()[size_t(r)].letter, races()[size_t(r)].name); };
	if (troops) return g ? race(g - 1) : tr("Feras e elementais", "Beasts and elementals", "Bestias y elementales");
	return g >= 4 ? race(g - 4) : g == 0 ? tr("Minas", "Mines", "Minas") : g == 1 ? tr("Lojas, templos e covis", "Shops, temples and lairs", "Tiendas, templos y guaridas") : g == 2 ? tr("Torres e muralhas", "Towers and walls", "Torres y murallas") : tr("Outras", "Others", "Otras");
}

void Editor::entries()
{
	entries_.clear(), scroll_ = 0;
	int &g = group_[size_t(tool_)];
	g = std::clamp(g, 0, std::max(0, groups() - 1));
	if (tool_ == kGround) {
		for (char c : kGrounds) {
			const char set[] = { 'T', c, 0, 0 };
			entries_.push_back({ Code(std::string("T") + c + (c == 'A' ? "F0" : "X0")), setName(set) });
		}
	} else if (tool_ == kPiece) {
		for (char n : std::string_view("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"))
			if (const std::string c = Terrain::sets()[size_t(g)] + std::string(1, n); vfs_.has(c + ".TER") && vfs_.has(c + ".BMP")) entries_.push_back({ Code(c), "" });
	} else if (tool_ == kDecor) {
		static std::vector<std::string> all;
		if (all.empty()) all = vfs_.withSuffix(".FEA"), std::sort(all.begin(), all.end());
		for (const std::string &f : all)
			if (f.size() == 8 && f[0] == 'F' && decorOf(f) == g && vfs_.has(f.substr(0, 4) + ".ANI")) entries_.push_back({ Code(f.substr(0, 4)), "" });
	} else if (tool_ == kHouse || tool_ == kTroop) entries_ = roster(tool_ == kTroop, g);
	int &i = item_[size_t(tool_)];
	if (tool_ != kSpot) i = std::clamp(i, 0, std::max(0, int(entries_.size()) - 1));
	for (const Entry &e : entries_)
		if (tool_ == kDecor) anims(e.code);
}

void Editor::use(int tool, int group, int item)
{
	tool_ = std::clamp(tool, 0, kTools - 1);
	if (group > 0) group_[size_t(tool_)] = group;
	if (item > 0) item_[size_t(tool_)] = item;
	entries();
}

void Editor::openPane(int pane, int event)
{
	panel_ = pane, event_ = event, page_ = pane == eEvents ? event / 8 : 0;
	if (pane == eCheck) problems_ = check();
}

void Editor::click(int cx, int cy, bool erase)
{
	const float sx = (float(cx * kCellW + 16) - camX_) * zoom(), sy = (float(cy * kCellH + 12) - camY_) * zoom();
	begin();
	if (erase) wipe(sx, sy, true);
	else if (sweeps()) stroke(sx, sy, true);
	else put(cx, cy);
	finish();
}

std::string Editor::sideName(int side, bool any) const
{
	if (side < 0 || side >= kNoSide) return any ? tr("qualquer lado", "any side", "cualquier bando") : tr("Sem dono", "Unowned", "Sin dueño");
	std::string s = fmt(tr("Lado %d", "Side %d", "Bando %d"), side + 1);
	if (side < sideCount())
		if (const int r = map_.starts[size_t(side)].race; sideRace(r)) s += " (" + raceTitle(races()[size_t(r)].letter, races()[size_t(r)].name) + ")";
	return s;
}

// ---------------------------------------------------------------- texto digitado

std::string *Editor::typed()
{
	if (typing_ == fiTitle) return &map_.name;
	const int k = typing_ / efEffect - 1;
	if (typing_ % efEffect != efText || k < 0 || k > 3 || event_ < 0 || size_t(event_) >= map_.triggers.size()) return nullptr;
	return &map_.triggers[size_t(event_)].effects[size_t(k)].text;
}

void Editor::startTyping(int what)
{
	typing_ = what;
	if (typed()) SDL_StartTextInput();
	else typing_ = 0;
}

void Editor::stopTyping()
{
	if (!typing_) return;
	typing_ = 0;
	SDL_StopTextInput();
}

bool Editor::typeEvent(const SDL_Event &e)
{
	std::string *s = typing_ ? typed() : nullptr;
	if (!s) return false;
	const size_t most = typing_ == fiTitle ? 31 : 259;
	if (e.type == SDL_TEXTINPUT) {
		if (utf8ToLatin1(*s + e.text.text).size() <= most) *s += e.text.text, dirty_ = true;
		return true;
	}
	if (e.type != SDL_KEYDOWN) return e.type == SDL_KEYUP;
	const int k = e.key.keysym.sym;
	if (k == SDLK_BACKSPACE) {
		while (!s->empty() && (u8(s->back()) & 0xC0) == 0x80) s->pop_back();
		if (!s->empty()) s->pop_back();
		dirty_ = true;
	} else if (k == SDLK_v && e.key.keysym.mod & KMOD_CTRL) {
		if (char *c = SDL_GetClipboardText()) {
			for (const char *p = c; *p; p++)
				if (u8(*p) >= 32 && utf8ToLatin1(*s).size() < most) *s += *p;
			SDL_free(c), dirty_ = true;
		}
	} else if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_ESCAPE || k == SDLK_AC_BACK) stopTyping();
	return true;
}

// ---------------------------------------------------------------- botões

void Editor::press(const Button &b)
{
	if (!b.enabled) return;
	if (typing_ && b.id != edText && b.id != edTitle && b.id != edTyped) stopTyping();
	const auto tick = [&] { a_.play("Click1.wav", 0.5f); };
	switch (b.id) {
	case edTool: tool_ = b.arg, sel_ = {}, entries(); break;
	case edGroup: group_[size_t(tool_)] = (group_[size_t(tool_)] + b.arg + groups()) % std::max(1, groups()), item_[size_t(tool_)] = 0, entries(); break;
	case edItem: item_[size_t(tool_)] = b.arg; break;
	case edSize: size_ = b.arg; break;
	case edAmount: amount_ = b.arg; break;
	case edSpread: spread_ = b.arg != 0; break;
	case bToggle: mixed_ = !mixed_; break;
	case edSide:
		if (tool_ == kPick) {
			begin();
			if (MapObject *m = object(sel_); m && m->side != b.arg) m->side = b.arg, moved_ = true;
			finish();
		} else side_ = b.arg;
		break;
	case edGrid: grid_ = (grid_ + 1) % 3; break;
	case edUndo: undo(false); break;
	case edRedo: undo(true); break;
	case edMenu: panel_ = panel_ == eNone ? eMenu : eNone; break;
	case edTest: keep(), leave = Leave::Test; break;
	case edSave: save(); break;
	case edFill: {
		begin();
		const char g = kGrounds[size_t(item_[kGround])];
		terrain_.fill(map_, corners_, map_.w, g, rng_);
		moved_ = true;
		groundChanged();
		finish();
		break;
	}
	case edWipe: wipes_ = u8(wipes_ ^ 1 << b.arg); break;
	case edSides: setSides(sideCount() + b.arg); break;
	case edDelete:
		begin();
		remove(sel_);
		finish();
		break;
	case edBrush: // passa a pôr mais do mesmo
		if (const MapObject *m = object(sel_)) {
			const Code c = m->code;
			side_ = m->side;
			tool_ = sel_.kind == kFeature ? kDecor : sel_.kind == kBuilding ? kHouse : sel_.kind == kArmy ? kTroop : kChest;
			spread_ = false;
			for (int g = 0; g < std::max(1, groups()); g++) {
				group_[size_t(tool_)] = g, entries();
				const auto it = std::find_if(entries_.begin(), entries_.end(), [&](const Entry &e) { return e.code == c; });
				if (it == entries_.end()) continue;
				item_[size_t(tool_)] = int(it - entries_.begin());
				break;
			}
		}
		break;
	default: pressPane(b); break;
	}
	tick();
}

bool Editor::solid(float x, float y) const
{
	for (const Rect &r : solid_)
		if (r.has(x, y)) return true;
	return false;
}

bool Editor::pressUi(float x, float y)
{
	for (size_t i = live_.size(); i-- > 0;)
		if (live_[i].r.has(x, y)) {
			press(Button(live_[i]));
			return true;
		}
	return solid(x, y) && !(mini_.has(x, y) && panel_ == eNone);
}

// ---------------------------------------------------------------- ponteiros e teclado

/// O ponteiro desceu no mapa; `now`: a ferramenta já pode agir (no toque, ela espera saber se é um gesto de dois dedos).
void Editor::down(float x, float y, bool now)
{
	if (aim_) {
		int cx, cy;
		cellAt(x, y, cx, cy);
		setField(aim_, std::clamp(cy, 0, map_.h - 1) * 1024 + std::clamp(cx, 0, map_.w - 1));
		aim_ = 0, panel_ = eEvent;
		return;
	}
	if (tool_ == kPick) {
		sel_ = pick(x, y, 31);
		if (sel_.kind == kNone) return;
		int cx, cy;
		cellAt(x, y, cx, cy);
		const MapObject *m = object(sel_);
		grabX_ = cx - (m ? m->cx : map_.starts[size_t(sel_.i)].cx), grabY_ = cy - (m ? m->cy : map_.starts[size_t(sel_.i)].cy);
		begin(), grabbed_ = true;
	} else if (sweeps()) begin(), stroke(x, y, true);
	else if (now) place(x, y);
}

void Editor::drag(float x, float y, float dx, float dy)
{
	if (tool_ == kPick) {
		if (!grabbed_) {
			camX_ -= dx / zoom(), camY_ -= dy / zoom();
			return;
		}
		int cx, cy;
		cellAt(x, y, cx, cy);
		moveTo(sel_, cx - grabX_, cy - grabY_);
	} else if (stroking_) sweep(x, y, dx, dy, false);
}

void Editor::sweep(float x, float y, float dx, float dy, bool erase)
{
	const int n = tool_ == kRoad || tool_ == kWall ? 1 : std::clamp(int(std::hypot(dx, dy) / (90 * zoom())) + 1, 1, 60);
	for (int i = 1; i <= n; i++) {
		const float k = 1 - float(i) / float(n);
		erase ? wipe(x - dx * k, y - dy * k, false) : stroke(x - dx * k, y - dy * k, false);
	}
}

void Editor::miniClick(float x, float y)
{
	const float k = std::clamp((x - mini_.x) / mini_.w, 0.f, 1.f), q = std::clamp((y - mini_.y) / mini_.h, 0.f, 1.f);
	centerOn(k * float(map_.w * kCellW), q * float(map_.h * kCellH));
}

void Editor::fingerDown(i64 id, float x, float y)
{
	fingers_.push_back({ id, x, y, x, y });
	if (fingers_.size() == 1) {
		mx_ = x, my_ = y, pressed_ = false;
		const bool list = panel_ == eNone && list_.has(x, y);
		for (size_t i = live_.size(); i-- > 0;)
			if (live_[i].r.has(x, y)) {
				candidate_ = live_[i], gesture_ = list ? gList : gUi, pressed_ = true;
				return;
			}
		if (list) gesture_ = gList;
		else if (panel_ == eNone && mini_.has(x, y)) gesture_ = gMini, miniClick(x, y);
		else gesture_ = panel_ != eNone || solid(x, y) ? gUi : gWait;
		return;
	}
	if (fingers_.size() == 2 && (gesture_ == gWait || gesture_ == gDraw)) {
		if (gesture_ == gDraw) cancel();
		gesture_ = gPinch;
		pinch0_ = std::max(20.f, std::hypot(fingers_[0].x - fingers_[1].x, fingers_[0].y - fingers_[1].y)), zoom0_ = zoom();
	}
}

void Editor::fingerMove(i64 id, float x, float y)
{
	for (Finger &f : fingers_) {
		if (f.id != id) continue;
		float dx = x - f.x, dy = y - f.y;
		if (gesture_ == gPinch && fingers_.size() >= 2) {
			const float cx0 = (fingers_[0].x + fingers_[1].x) / 2, cy0 = (fingers_[0].y + fingers_[1].y) / 2;
			f.x = x, f.y = y;
			const float cx = (fingers_[0].x + fingers_[1].x) / 2, cy = (fingers_[0].y + fingers_[1].y) / 2;
			camX_ -= (cx - cx0) / zoom(), camY_ -= (cy - cy0) / zoom();
			zoomTo(zoom0_ * std::max(20.f, std::hypot(fingers_[0].x - fingers_[1].x, fingers_[0].y - fingers_[1].y)) / pinch0_, cx, cy);
			return;
		}
		f.x = x, f.y = y;
		if (&f != &fingers_[0]) return;
		mx_ = x, my_ = y;
		if (gesture_ == gWait && std::hypot(x - f.x0, y - f.y0) > 12 * S) {
			gesture_ = gDraw, dx = x - f.x0, dy = y - f.y0;
			if (!aim_) down(f.x0, f.y0, false);
		}
		if (gesture_ == gDraw) drag(x, y, dx, dy);
		else if (gesture_ == gMini) miniClick(x, y);
		else if (gesture_ == gList) {
			if (pressed_ && std::hypot(x - f.x0, y - f.y0) > 12 * S) pressed_ = false;
			if (!pressed_) scroll_ = std::clamp(scroll_ - dy, 0.f, most_);
		} else if (gesture_ == gUi && pressed_ && !candidate_.r.has(x, y)) pressed_ = false;
		return;
	}
}

void Editor::fingerUp(i64 id, float x, float y)
{
	const auto it = std::find_if(fingers_.begin(), fingers_.end(), [&](const Finger &f) { return f.id == id; });
	if (it == fingers_.end()) return;
	const bool first = it == fingers_.begin();
	fingers_.erase(it);
	if (gesture_ == gPinch) {
		if (fingers_.empty()) gesture_ = gNone;
		return; // o dedo que ficou não pinta: só o próximo toque
	}
	if (!first || !fingers_.empty()) return;
	const Gesture g = gesture_;
	gesture_ = gNone;
	if (g == gUi || g == gList) {
		if (pressed_) press(Button(candidate_));
		pressed_ = false;
	} else if (g == gWait) {
		down(x, y, true);
		finish();
	} else if (g == gDraw) {
		mx_ = x, my_ = y;
		if (aim_ || (tool_ != kPick && !sweeps())) down(x, y, true); // o que se põe um a um cai onde o dedo solta
		finish();
	}
	mx_ = my_ = -1;
}

void Editor::event(const SDL_Event &e)
{
	const float W = float(r_.width()), H = float(r_.height());
	if (typeEvent(e)) return;
	switch (e.type) {
	case SDL_FINGERDOWN: s_.touch = true; fingerDown(e.tfinger.fingerId, e.tfinger.x * W, e.tfinger.y * H); return;
	case SDL_FINGERMOTION: fingerMove(e.tfinger.fingerId, e.tfinger.x * W, e.tfinger.y * H); return;
	case SDL_FINGERUP: fingerUp(e.tfinger.fingerId, e.tfinger.x * W, e.tfinger.y * H); return;
	case SDL_MOUSEMOTION: {
		if (e.motion.which == SDL_TOUCH_MOUSEID) return;
		const float x = float(e.motion.x), y = float(e.motion.y), dx = x - mx_, dy = y - my_;
		mx_ = x, my_ = y;
		if (miniDrag_) miniClick(x, y);
		else if (middle_) camX_ -= dx / zoom(), camY_ -= dy / zoom();
		else if (leftDown_) drag(x, y, dx, dy);
		else if (rightDown_ && stroking_) sweep(x, y, dx, dy, true);
		return;
	}
	case SDL_MOUSEBUTTONDOWN: {
		if (e.button.which == SDL_TOUCH_MOUSEID) return;
		mx_ = float(e.button.x), my_ = float(e.button.y);
		if (e.button.button == SDL_BUTTON_LEFT) {
			if (pressUi(mx_, my_) || panel_ != eNone) return;
			if (mini_.has(mx_, my_)) {
				miniDrag_ = true, miniClick(mx_, my_);
				return;
			}
			leftDown_ = true;
			down(mx_, my_, true);
		} else if (e.button.button == SDL_BUTTON_RIGHT) {
			if (panel_ != eNone || solid(mx_, my_) || stroking_) return;
			if (aim_) aim_ = 0, panel_ = eEvent;
			else if (tool_ == kGround || tool_ == kPiece) sample(mx_, my_);
			else if (tool_ == kPick) sel_ = {};
			else begin(), rightDown_ = true, wipe(mx_, my_, true);
		} else if (e.button.button == SDL_BUTTON_MIDDLE) middle_ = true;
		return;
	}
	case SDL_MOUSEBUTTONUP:
		if (e.button.which == SDL_TOUCH_MOUSEID) return;
		if (e.button.button == SDL_BUTTON_MIDDLE) middle_ = false;
		else if (e.button.button == SDL_BUTTON_RIGHT) {
			if (rightDown_) rightDown_ = false, finish();
		} else if (e.button.button == SDL_BUTTON_LEFT) {
			miniDrag_ = false;
			if (leftDown_) leftDown_ = false, finish();
		}
		return;
	case SDL_MOUSEWHEEL:
		if (panel_ != eNone) {
			if (panel_ == eEvents || panel_ == eCode || panel_ == eCheck) page_ = std::max(0, page_ + (e.wheel.y > 0 ? -1 : 1));
		} else if (palette_.has(mx_, my_)) scroll_ = std::clamp(scroll_ - float(e.wheel.y) * 90 * S, 0.f, most_);
		else zoomTo(zoom() * (e.wheel.y > 0 ? 1.12f : 1 / 1.12f), mx_, my_);
		return;
	case SDL_KEYDOWN: key(e.key.keysym.sym, e.key.keysym.mod); return;
	case SDL_KEYUP: arrow(e.key.keysym.sym, false); return;
	default: return;
	}
}

bool Editor::arrow(int sym, bool on)
{
	const int arrows[] = { SDLK_LEFT, SDLK_RIGHT, SDLK_UP, SDLK_DOWN };
	for (int i = 0; i < 4; i++)
		if (sym == arrows[i]) return keys_[i] = on, true;
	return false;
}

void Editor::key(int sym, int mods)
{
	const bool ctrl = mods & KMOD_CTRL;
	if (ctrl) {
		if (sym == SDLK_z) undo((mods & KMOD_SHIFT) != 0);
		else if (sym == SDLK_y) undo(true);
		else if (sym == SDLK_s) save();
		return;
	}
	if (sym == SDLK_ESCAPE || sym == SDLK_AC_BACK) {
		if (aim_) aim_ = 0, panel_ = eEvent;
		else if (panel_ == eCode) panel_ = codeBack_;
		else if (panel_ == eEvent) panel_ = eEvents, page_ = event_ / 8;
		else if (panel_ == eNone && sel_.kind != kNone) sel_ = {};
		else panel_ = panel_ == eNone ? eMenu : panel_ == eMenu ? eNone : eMenu;
		return;
	}
	if (panel_ != eNone) return;
	if (arrow(sym, true)) return;
	switch (sym) {
	case SDLK_g: grid_ = (grid_ + 1) % 3; break;
	case SDLK_t: keep(), leave = Leave::Test; break;
	case SDLK_LEFTBRACKET:
	case SDLK_MINUS: size_ = std::max(1, size_ - 1); break;
	case SDLK_RIGHTBRACKET:
	case SDLK_EQUALS: size_ = std::min(5, size_ + 1); break;
	case SDLK_DELETE:
	case SDLK_BACKSPACE:
		if (sel_.kind == kNone) break;
		begin();
		remove(sel_);
		finish();
		break;
	default:
		if (sym >= SDLK_1 && sym <= SDLK_9) use(sym - SDLK_1);
		else if (sym == SDLK_0) use(kPick);
		break;
	}
}

void Editor::pan(double dt)
{
	if (panel_ != eNone) return;
	const float d = float(dt) * 900 * float(s_.scrollSpeed) / 100 / zoom();
	camX_ += d * float(keys_[1] - keys_[0]), camY_ += d * float(keys_[3] - keys_[2]);
}

void Editor::frame(double dt)
{
	dt = std::min(dt, 0.25);
	real_ += dt, clock_ += dt, draftAt_ += dt;
	if (draftAt_ > 60 && !stroking_) keep();
	layout();
	a_.pause(false);
	pan(dt);
	if (!r_.begin()) return;
	thumbsLeft_ = 6;
	clampCamera();
	if (miniAt_ >= 0 && real_ >= miniAt_) refreshMini();
	drawWorld();
	r_.beginUi();
	buttons_.clear(), solid_.clear();
	drawMarks();
	if (!aim_) drawTools(), drawPalette(), drawMini();
	drawTop();
	drawNote();
	drawPanes();
	r_.end();
	live_.swap(buttons_);
}
