// O que o editor de mapas mostra: o mapa, as ferramentas, a paleta e o minimapa.
#include "game/editor.h"
#include "game/ids.h"

#include <cmath>

namespace {
constexpr Color kAmber = rgb(0xD9B45B), kPale = rgb(0xF0E4C8), kDim = rgb(0xB0A286);
constexpr Color kYes = rgb(0x4CFF5A, 90), kNo = rgb(0xFF4A3A, 110);
} // namespace

void Editor::layout()
{
	const float W = float(r_.width()), H = float(r_.height());
	S = std::max(0.45f, std::min(H / 1080, W / 1700) * s_.uiScale);
	const float k = s_.touch ? 1.22f : 1.f, side = float(s_.inset);
	top_ = { side, 0, W - side * 2, 60 * S * k };
	const float y = top_.h + 8 * S;
	tools_ = { side + 8 * S, y, 104 * S * k, H - y - 8 * S };
	const float w = 350 * S * k, mw = (w - 12 * S) * (s_.touch ? 0.76f : 1.f), mh = mw * 0.75f; // com o dedo, a lista precisa de mais lugar
	palette_ = { W - side - w - 8 * S, y, w, H - y - mh - 34 * S };
	mini_ = { palette_.x + (w - mw) / 2, H - mh - 14 * S, mw, mh };
}

float Editor::farthest() const
{
	const float W = float(r_.width()), H = float(r_.height());
	return std::max(std::min(W / float(map_.w * kCellW), H / float(map_.h * kCellH)) * 0.86f, std::max(W, H) / float(r_.maxView()));
}

float Editor::zoom() const
{
	const float H = float(r_.height()), low = farthest();
	return std::clamp(zoomUser_ > 0 ? zoomUser_ : H / (s_.touch ? 900.f : 1100.f), low, std::max(low, H / 320));
}

void Editor::zoomTo(float z, float sx, float sy)
{
	float wx, wy;
	toWorld(sx, sy, wx, wy);
	zoomUser_ = z, zoomUser_ = zoom();
	camX_ = wx - sx / zoom(), camY_ = wy - sy / zoom();
	clampCamera();
}

void Editor::clampCamera()
{
	// A área livre fica entre as ferramentas, a barra e a paleta: as bordas do mapa cabem nela.
	const float z = zoom(), vw = float(r_.width()) / z, vh = float(r_.height()) / z, mw = float(map_.w * kCellW), mh = float(map_.h * kCellH);
	const float left = (tools_.x + tools_.w + 24 * S) / z, right = (float(r_.width()) - palette_.x + 24 * S) / z, up = (top_.h + 24 * S) / z, down = 60 * S / z;
	camX_ = vw >= mw + left + right ? (mw - vw + right - left) / 2 : std::clamp(camX_, -left, mw - vw + right);
	camY_ = vh >= mh + up + down ? (mh - vh + down - up) / 2 : std::clamp(camY_, -up, mh - vh + down);
}

void Editor::centerOn(float px, float py)
{
	const float z = zoom();
	camX_ = px - (tools_.x + tools_.w + palette_.x) / 2 / z, camY_ = py - (top_.h + float(r_.height())) / 2 / z;
	clampCamera();
}

const Editor::Tile &Editor::tile(Code c)
{
	auto [it, fresh] = tiles_.try_emplace(c);
	if (fresh)
		if (const Image im = decodeImage(vfs_.read(c.str() + ".BMP"), false)) it->second = { r_.texture(im.w, im.h, Renderer::RGBA8, im.rgba.data(), true, false), im.w, im.h };
	return it->second;
}

/// A peça inteira, em miniatura; as que faltam vêm aos poucos, para a paleta não travar.
TexId Editor::thumb(Code c)
{
	if (const auto it = thumbs_.find(c); it != thumbs_.end()) return it->second;
	if (thumbsLeft_ <= 0) return 0;
	thumbsLeft_--;
	constexpr int w = 128, h = 96;
	const Image im = decodeImage(vfs_.read(c.str() + ".BMP"), false);
	TexId id = 0;
	if (im) {
		Bytes px(size_t(w * h * 4), 255);
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++) {
				u32 sum[3] {}, n = 0;
				for (int sy = y * im.h / h; sy < std::max(y * im.h / h + 1, (y + 1) * im.h / h); sy++)
					for (int sx = x * im.w / w; sx < std::max(x * im.w / w + 1, (x + 1) * im.w / w); sx++, n++)
						for (size_t k = 0; k < 3; k++) sum[k] += im.rgba[size_t(sy * im.w + sx) * 4 + k];
				for (size_t k = 0; k < 3; k++) px[size_t(y * w + x) * 4 + k] = u8(sum[k] / n);
			}
		id = r_.texture(w, h, Renderer::RGBA8, px.data(), true, false);
	}
	return thumbs_[c] = id;
}

const AnimSet &Editor::anims(Code c)
{
	auto [it, fresh] = anims_.try_emplace(c);
	if (fresh) it->second = {}, decodeAni(vfs_.read(c.str() + ".ANI"), it->second);
	return it->second;
}

void Editor::refreshMini()
{
	miniAt_ = -1;
	drawMinimap(pieces_, tones_, map_);
	Bytes px(128 * 128 * 4, 255);
	for (size_t i = 0; i < 128 * 128; i++)
		for (size_t c = 0; c < 3; c++) px[i * 4 + c] = map_.minimap[i * 3 + c];
	if (!miniTex_) miniTex_ = r_.texture(128, 128, Renderer::RGBA8, px.data(), true, false);
	else r_.update(miniTex_, 0, 0, 128, 128, px.data());
}

void Editor::drawObject(Kind k, const MapObject &m, Color c)
{
	const float x = float(m.cx * kCellW + kCellW / 2), y = float(m.cy * kCellH + kCellH / 2);
	if (k == kBox) return art_->chest(x, y, false, c);
	AnimInfo a;
	Code art = m.code;
	int row = 0;
	if (k == kFeature) a = anims(m.code)[kStand];
	else if (k == kBuilding) {
		const int d = rules_.build(m.code);
		if (d >= 0) a = rules_.builds[size_t(d)].anims[kStand], art = rules_.builds[size_t(d)].art;
	} else {
		const int d = rules_.unit(m.code);
		if (d >= 0) a = rules_.units[size_t(d)].anims[kStand], art = rules_.units[size_t(d)].art, row = 4;
	}
	const SpriteSheet *s = a.present ? art_->sheet(k == kFeature ? art.str() : sheetName(art, kStand), a.fw, a.fh) : nullptr;
	if (!s) {
		if (!a.present) r_.rect(x - 14, y - 14, 28, 28, rgb(0x803020, 200)); // de um mod que não está aqui
		return;
	}
	const int n = std::max(1, std::min(a.frames, s->cols)), f = s->scale > 0 ? int(clock_ * 5) % s->cols : n > 1 ? int(clock_ * 9 + m.cx * 3) % n : 0;
	art_->draw(*s, f, row, x - float(a.hotX), y - float(a.hotY), k == kArmy || k == kBuilding ? colorOf(m.side) : 8, c);
}

void Editor::drawWorld()
{
	const float z = zoom();
	const int vw = int(std::ceil(float(r_.width()) / z)), vh = int(std::ceil(float(r_.height()) / z));
	const float mw = float(map_.w * kCellW), mh = float(map_.h * kCellH);
	VideoOptions video = s_.video;
	video.vignette = 0;
	r_.beginWorld(camX_, camY_, vw, vh, map_.w * kCellW, map_.h * kCellH, float(std::fmod(clock_, 3600.0)), waterTex_, video);
	const float x0 = camX_ - 2, y0 = camY_ - 2, x1 = camX_ + float(vw) + 2, y1 = camY_ + float(vh) + 2;
	for (int ty = std::max(0, int(y0) / kTileH); ty < map_.tilesH && float(ty * kTileH) < y1; ty++)
		for (int tx = std::max(0, int(x0) / kTileW); tx < map_.tilesW && float(tx * kTileW) < x1; tx++) {
			const MapTile &t = map_.tiles[size_t(ty * map_.tilesW + tx)];
			const Tile &p = tile(t.code);
			const float w = std::min(float(kTileW), mw - float(tx * kTileW)), h = std::min(float(kTileH), mh - float(ty * kTileH));
			if (!p.tex || w <= 0 || h <= 0) continue;
			const float u = float(t.qx * kTileW) / float(p.w), v = float(t.qy * kTileH) / float(p.h);
			r_.quad(p.tex, float(tx * kTileW), float(ty * kTileH), w, h, u, v, u + w / float(p.w), v + h / float(p.h), {}, 8);
		}
	const auto bright = [&](Kind k, size_t i) { return sel_ == Ref { k, int(i) } ? Color { 255, 255, 190, 255 } : Color {}; };
	const auto seen = [&](const MapObject &m) { return float(m.cx * kCellW) > x0 - 420 && float(m.cx * kCellW) < x1 + 420 && float(m.cy * kCellH) > y0 - 420 && float(m.cy * kCellH) < y1 + 420; };
	// Onde o castelo de cada lado vai ficar.
	for (size_t i = 0; i < map_.starts.size(); i++) {
		const MapStart &s = map_.starts[i];
		const float x = float(s.cx * kCellW + 16), y = float(s.cy * kCellH + 12);
		const Color c = rgb(kTeamRgb[i]);
		r_.disc(x, y, 150, 104, c.fade(0.16f)), r_.ring(x, y, 150, 104, sel_ == Ref { kStart, int(i) } ? 5.f : 2.5f, c);
	}
	if (const MapObject *m = object(sel_)) {
		const float x = float(m->cx * kCellW + 16), y = float(m->cy * kCellH + 12);
		const int d = sel_.kind == kBuilding ? rules_.build(m->code) : -1;
		if (d >= 0) {
			const BuildDef &b = rules_.builds[size_t(d)];
			r_.ring(float(baseLeft(m->cx, b.w) * kCellW) + float(b.w * kCellW) / 2, float(m->cy * kCellH) + float(b.h * kCellH) / 2, float(b.w * kCellW) * 0.62f, float(b.h * kCellH) * 0.62f, 3, rgb(0xFFE35A));
		} else r_.ring(x, y, 26, 18, 2.5f, rgb(0xFFE35A));
	}
	struct Item {
		float y;
		Kind kind;
		size_t i;
	};
	static std::vector<Item> items;
	items.clear();
	for (size_t i = 0; i < map_.features.size(); i++)
		if (seen(map_.features[i])) items.push_back({ float(map_.features[i].cy * kCellH + 13), kFeature, i });
	for (size_t i = 0; i < map_.chests.size(); i++)
		if (seen(map_.chests[i])) items.push_back({ float(map_.chests[i].cy * kCellH + 12), kBox, i });
	for (size_t i = 0; i < map_.armies.size(); i++)
		if (seen(map_.armies[i])) items.push_back({ float(map_.armies[i].cy * kCellH + 12), kArmy, i });
	for (size_t i = 0; i < map_.buildings.size(); i++)
		if (const MapObject &m = map_.buildings[i]; seen(m)) {
			const int d = rules_.build(m.code);
			items.push_back({ float(m.cy * kCellH + 12) + float((d < 0 ? 2 : rules_.builds[size_t(d)].h) * kCellH) * 0.6f, kBuilding, i });
		}
	for (size_t i = 0; i < map_.starts.size(); i++) items.push_back({ float(map_.starts[i].cy * kCellH + 12) + 90, kStart, i });
	std::sort(items.begin(), items.end(), [](const Item &a, const Item &b) { return a.y != b.y ? a.y < b.y : a.i < b.i; });
	for (const Item &it : items) {
		if (it.kind == kFeature) drawObject(kFeature, map_.features[it.i], bright(kFeature, it.i));
		else if (it.kind == kBox) drawObject(kBox, map_.chests[it.i], bright(kBox, it.i));
		else if (it.kind == kArmy) drawObject(kArmy, map_.armies[it.i], bright(kArmy, it.i));
		else if (it.kind == kBuilding) drawObject(kBuilding, map_.buildings[it.i], bright(kBuilding, it.i));
		else {
			const MapStart &s = map_.starts[it.i];
			const Code keep = rules_.keepOf(s.race);
			const int d = rules_.build(keep);
			drawObject(kBuilding, { keep, s.cx, s.cy - (d < 0 ? 0 : rules_.builds[size_t(d)].h / 2), int(it.i) }, { 255, 255, 255, 120 });
		}
	}
	if (grid_ == 2) // onde não se passa, linha a linha
		for (int y = std::max(0, int(y0) / kCellH); y < std::min(map_.h, int(y1) / kCellH + 1); y++)
			for (int x = std::max(0, int(x0) / kCellW), last = std::min(map_.w, int(x1) / kCellW + 1); x < last;) {
				const u8 c = map_.cells[size_t(y * map_.w + x)];
				int e = x + 1;
				while (e < last && map_.cells[size_t(y * map_.w + e)] == c) e++;
				if (c != kFree) r_.rect(float(x * kCellW), float(y * kCellH), float((e - x) * kCellW), float(kCellH), c == kWater ? rgb(0x3080FF, 90) : rgb(0xFF3020, 90));
				x = e;
			}
	if (grid_) {
		const float t = std::max(1.f, 1 / z);
		for (int x = 0; x <= map_.tilesW; x++) r_.rect(std::min(mw, float(x * kTileW)) - t / 2, 0, t, mh, rgb(0xFFFFFF, 60));
		for (int y = 0; y <= map_.tilesH; y++) r_.rect(0, std::min(mh, float(y * kTileH)) - t / 2, mw, t, rgb(0xFFFFFF, 60));
	}
	drawGhost();
	for (const Rect &r : { Rect { -9000, -9000, 9000, mh + 18000 }, Rect { mw, -9000, 9000, mh + 18000 }, Rect { 0, -9000, mw, 9000 }, Rect { 0, mh, mw, 9000 } }) r_.rect(r.x, r.y, r.w, r.h, rgb(0x0B0907));
	const float e = 3 / z;
	r_.rect(-e, -e, mw + e * 2, e, kAmber), r_.rect(-e, mh, mw + e * 2, e, kAmber), r_.rect(-e, 0, e, mh, kAmber), r_.rect(mw, 0, e, mh, kAmber);
}

/// O que a ferramenta vai fazer, debaixo do ponteiro.
void Editor::drawGhost()
{
	if (mx_ < 0 || panel_ != eNone || solid(mx_, my_) || (s_.touch && gesture_ != gDraw && gesture_ != gWait)) return;
	float wx, wy;
	toWorld(mx_, my_, wx, wy);
	const float line = std::max(1.5f, 2 / zoom());
	const auto box = [&](float x, float y, float w, float h, Color c) {
		r_.rect(x, y, w, h, c.fade(0.18f));
		r_.rect(x, y, w, line, c), r_.rect(x, y + h - line, w, line, c), r_.rect(x, y, line, h, c), r_.rect(x + w - line, y, line, h, c);
	};
	int cx, cy;
	cellAt(mx_, my_, cx, cy);
	if (aim_) {
		r_.ring(float(cx * kCellW + 16), float(cy * kCellH + 12), 22, 16, line, rgb(0xFFE35A));
		return;
	}
	const float tx = std::floor(wx / kTileW), ty = std::floor(wy / kTileH);
	const Code code = entries_.empty() ? Code() : entries_[size_t(std::clamp(item_[size_t(tool_)], 0, int(entries_.size()) - 1))].code;
	switch (tool_) {
	case kGround: {
		const float half = float(size_ - 1) / 2, x = std::floor(wx / kTileW - half + 0.5f), y = std::floor(wy / kTileH - half + 0.5f);
		box((x - 0.5f) * kTileW, (y - 0.5f) * kTileH, float(size_ * kTileW), float(size_ * kTileH), rgb(0xFFE35A));
		break;
	}
	case kRoad:
	case kWall: box(tx * kTileW, ty * kTileH, kTileW, kTileH, rgb(0xFFE35A)); break;
	case kPiece: {
		const float n = pieces_.ground(code).large ? 2 : 1;
		if (const TexId t = thumb(code)) r_.image(t, tx * kTileW, ty * kTileH, n * kTileW, n * kTileH, { 255, 255, 255, 170 });
		box(tx * kTileW, ty * kTileH, n * kTileW, n * kTileH, rgb(0xFFE35A));
		break;
	}
	case kDecor:
		if (spread_) r_.ring(wx, wy, 40.f + 60.f * float(size_), (40.f + 60.f * float(size_)) * 0.75f, line, rgb(0xFFE35A));
		else drawObject(kFeature, { code, cx, cy }, { 255, 255, 255, 170 });
		break;
	case kHouse:
		if (const int d = rules_.build(code); d >= 0) {
			const BuildDef &b = rules_.builds[size_t(d)];
			cy -= b.h / 2;
			const std::vector<u8> used = taken();
			for (int y = 0; y < b.h; y++)
				for (int x = 0; x < b.w; x++) {
					if (!b.blocks(x, y)) continue;
					const int px = baseLeft(cx, b.w) + x, py = cy + y;
					const bool ok = px >= 1 && py >= 1 && px < map_.w - 1 && py < map_.h - 1 && map_.cells[size_t(py * map_.w + px)] == kFree && !used[size_t(py * map_.w + px)];
					r_.rect(float(px * kCellW), float(py * kCellH), kCellW, kCellH, ok ? kYes : kNo);
				}
			drawObject(kBuilding, { code, cx, cy, side_ }, { 255, 255, 255, 170 });
		}
		break;
	case kTroop: drawObject(kArmy, { code, cx, cy, side_ }, { 255, 255, 255, 170 }); break;
	case kChest: drawObject(kBox, { Code("IMAP"), cx, cy }, { 255, 255, 255, 170 }); break;
	case kSpot:
		if (item_[kSpot] < sideCount()) r_.ring(float(cx * kCellW + 16), float(cy * kCellH + 12), 150, 104, 3, rgb(kTeamRgb[item_[kSpot]]));
		break;
	case kErase: {
		const float far = size_ > 1 ? 26.f + 50.f * float(size_ - 1) : 14.f;
		r_.ring(wx, wy, far, far * 0.75f, line, rgb(0xFF6A5A));
		break;
	}
	default: break;
	}
}

void Editor::drawMarks()
{
	const float z = zoom(), size = 23 * S * (s_.touch ? 1.15f : 1.f);
	const auto label = [&](float wx, float wy, const std::string &s, Color c) {
		const float x = (wx - camX_) * z, y = (wy - camY_) * z, w = t_.width(Font::Bold, size, s) + 16 * S;
		if (x < -w || y < -40 || x > float(r_.width()) + w || y > float(r_.height()) + 40) return;
		r_.rect(x - w / 2, y - size * 0.75f, w, size * 1.5f, rgb(0x000000, 170)), r_.rect(x - w / 2, y + size * 0.7f, w, 3 * S, c);
		t_.draw(Font::Bold, size, x, y - size * 0.62f, s, kPale, Align::Center);
	};
	for (int i = 0; i < sideCount(); i++) label(float(map_.starts[size_t(i)].cx * kCellW + 16), float(map_.starts[size_t(i)].cy * kCellH + 100), sideName(i), rgb(kTeamRgb[i]));
	if (tool_ != kPick && !aim_) return;
	// Os lugares de que os acontecimentos falam.
	for (size_t i = 0; i < map_.triggers.size(); i++) {
		const MapTrigger &t = map_.triggers[i];
		if (t.cond == trig::cUnitAt || t.cond == trig::cHeroAt) {
			const float x = (float(t.x * kCellW + 16) - camX_) * z, y = (float(t.y * kCellH + 12) - camY_) * z;
			r_.ring(x, y, float(std::max<int>(1, t.radius) * kCellW) * z, float(std::max<int>(1, t.radius) * kCellW) * z, 2 * S, rgb(0x70D8FF, 200));
			label(float(t.x * kCellW + 16), float(t.y * kCellH + 12), fmt("%d", int(i) + 1), rgb(0x70D8FF));
		}
		for (const MapEffect &e : t.effects)
			if (e.on && (e.type == trig::eUnits || e.type == trig::eNamed || e.type == trig::eBlast || e.type == trig::eDamage || e.type == trig::eReveal)) label(float(e.x * kCellW + 16), float(e.y * kCellH + 12), fmt("%d", int(i) + 1), rgb(0xFFB060));
	}
}

// ---------------------------------------------------------------- barras

void Editor::drawTop()
{
	if (top_.x > 0) r_.rect(0, 0, float(r_.width()), top_.h, rgb(0x0E0B08));
	frameBox({ top_.x, -8 * S, top_.w, top_.h + 8 * S });
	solid_.push_back(top_);
	const float g = 8 * S, h = top_.h - 14 * S, y = 6 * S, unit = h * 1.02f;
	float x = top_.x + 10 * S;
	const auto add = [&](int id, const char *text, float w, bool on = false, bool enabled = true) {
		button({ x, y, w, h }, id, text, on, enabled);
		x += w + g;
	};
	if (aim_) {
		t_.draw(Font::Title, h * 0.52f, top_.x + top_.w / 2, y + h * 0.18f, tr("Escolha o lugar no mapa", "Pick the place on the map", "Elige el lugar en el mapa"), kAmber, Align::Center);
		add(edDone, tr("Voltar", "Back", "Volver"), unit * 3);
		return;
	}
	add(edMenu, tr("Menu", "Menu", "Menú"), unit * 2.3f);
	add(edUndo, tr("Desfazer", "Undo", "Deshacer"), unit * 2.9f, false, !undo_.empty());
	add(edRedo, tr("Refazer", "Redo", "Rehacer"), unit * 2.6f, false, !redo_.empty());
	add(edGrid, grid_ == 2 ? tr("Passagem", "Passable", "Paso") : tr("Grade", "Grid", "Cuadrícula"), unit * 2.9f, grid_ != 0);
	const float left = x;
	const float test = unit * 2.7f, save = unit * 2.7f;
	x = top_.x + top_.w - 10 * S - save;
	const float right = x - test - g * 2;
	add(edSave, tr("Gravar", "Save", "Guardar"), save, dirty_);
	x = right + g;
	add(edTest, tr("Testar", "Test", "Probar"), test);
	const std::string name = (map_.name.empty() ? std::string(tr("Mapa sem nome", "Untitled map", "Mapa sin nombre")) : map_.name) + (dirty_ ? " *" : "");
	const float z = h * 0.56f;
	t_.draw(Font::Title, z, (left + right) / 2, y + h * 0.16f, t_.fit(Font::Title, z, name, right - left - 20 * S), kPale, Align::Center);
}

void Editor::drawPicture(Kind k, Code c, Rect r, Color tint)
{
	r_.clip(r.x, r.y, r.w, r.h);
	if (k == kBox) art_->chestIn(r.x + 3 * S, r.y + 3 * S, r.w - 6 * S, r.h - 6 * S, false, tint);
	else if (k == kFeature) {
		const AnimInfo &a = anims(c)[kStand];
		if (const SpriteSheet *s = a.present ? art_->sheet(c.str(), a.fw, a.fh) : nullptr) art_->small(*s, r.x + 3 * S, r.y + 3 * S, r.w - 6 * S, r.h - 6 * S, 8, tint);
	} else {
		const int d = k == kArmy ? rules_.unit(c) : rules_.build(c);
		const float side = std::max(r.w, r.h);
		if (d >= 0) art_->portrait(k == kArmy ? rules_.units[size_t(d)].art : rules_.builds[size_t(d)].art, r.x + (r.w - side) / 2, r.y, side, colorOf(side_), tint);
	}
	r_.noClip();
}

void Editor::drawTools()
{
	if (s_.inset > 0) r_.rect(0, top_.h, tools_.x, float(r_.height()), rgb(0x0E0B08)), r_.rect(palette_.x + palette_.w, top_.h, float(r_.width()), float(r_.height()), rgb(0x0E0B08));
	frameBox(tools_);
	solid_.push_back(tools_);
	const char *const names[] = { tr("Terreno", "Ground", "Terreno"), tr("Estrada", "Road", "Camino"), tr("Mureta", "Low wall", "Muro bajo"), tr("Peças", "Pieces", "Piezas"), tr("Enfeites", "Decor", "Adornos"), tr("Construções", "Buildings", "Edificios"),
		tr("Tropas", "Troops", "Tropas"), tr("Baús", "Chests", "Cofres"), tr("Lados", "Sides", "Bandos"), tr("Mover", "Move", "Mover"), tr("Apagar", "Erase", "Borrar") };
	static const Code pictures[] = { "TGX0", "TGR0", "TGB0", "TGF0", "FTP0", "BABA", "AHKX", "IMAP" };
	const float pad = 7 * S, g = 5 * S, h = (tools_.h - pad * 2 - g * float(kTools - 1)) / float(kTools), w = tools_.w - pad * 2, z = std::min(h * 0.27f, 19 * S * (s_.touch ? 1.15f : 1.f));
	for (int i = 0; i < kTools; i++) {
		const Rect r { tools_.x + pad, tools_.y + pad + float(i) * (h + g), w, h };
		button(r, edTool, "", tool_ == i, true, i);
		const Rect in { r.x + 4 * S, r.y + 3 * S, w - 8 * S, h - z * 1.35f - 4 * S };
		const float cx = in.x + in.w / 2, cy = in.y + in.h / 2, u = in.h * 0.42f;
		if (i <= kPiece) {
			if (const TexId t = thumb(pictures[i])) r_.image(t, cx - in.h * 0.66f, in.y, in.h * 1.33f, in.h);
		} else if (i <= kChest) drawPicture(i == kDecor ? kFeature : i == kHouse ? kBuilding : i == kTroop ? kArmy : kBox, pictures[i], { cx - in.h / 2, in.y, in.h, in.h });
		else if (i == kSpot) {
			for (int k = 0; k < 3; k++) r_.disc(cx + float(k - 1) * u * 1.1f, cy + (k == 1 ? -u * 0.4f : u * 0.3f), u * 0.5f, u * 0.5f, rgb(kTeamRgb[k]));
		} else if (i == kPick) {
			for (int k = 0; k < 2; k++) { // cruz de setas
				const float t = 2.6f * S;
				r_.line(cx - (k ? 0 : u), cy - (k ? u : 0), cx + (k ? 0 : u), cy + (k ? u : 0), t, kPale);
				for (int s = -1; s <= 1; s += 2) {
					const float ex = cx + (k ? 0 : u * float(s)), ey = cy + (k ? u * float(s) : 0), q = u * 0.32f;
					r_.line(ex, ey, ex - (k ? q : q * float(s)), ey - (k ? q * float(s) : q), t, kPale), r_.line(ex, ey, ex + (k ? q : -q * float(s)), ey - (k ? q * float(s) : -q), t, kPale);
				}
			}
		} else r_.line(cx - u * 0.7f, cy - u * 0.7f, cx + u * 0.7f, cy + u * 0.7f, 4 * S, rgb(0xFF6A5A)), r_.line(cx - u * 0.7f, cy + u * 0.7f, cx + u * 0.7f, cy - u * 0.7f, 4 * S, rgb(0xFF6A5A));
		t_.draw(Font::Body, z, r.x + w / 2, r.y + h - z * 1.4f, t_.fit(Font::Body, z, names[i], w - 4 * S), tool_ == i ? rgb(0xFFF2CC) : kPale, Align::Center);
	}
}

void Editor::drawPalette()
{
	frameBox({ palette_.x, palette_.y, palette_.w, float(r_.height()) - palette_.y - 6 * S });
	solid_.push_back({ palette_.x, palette_.y, palette_.w, float(r_.height()) - palette_.y - 6 * S });
	const float k = s_.touch ? 1.15f : 1.f, pad = 10 * S, w = palette_.w - pad * 2, x = palette_.x + pad, row = (s_.touch ? 58 : 42) * S, g = 6 * S, z = 21 * S * k;
	float y = palette_.y + pad;
	const float end = palette_.y + palette_.h;
	const auto title = [&](const std::string &s) { t_.draw(Font::Bold, z, x, y, t_.fit(Font::Bold, z, s, w), kAmber), y += z * 1.4f; };
	const auto text = [&](const std::string &s, Color c = kDim) {
		for (const std::string &l : t_.wrap(Font::Body, z * 0.95f, s, w)) t_.draw(Font::Body, z * 0.95f, x, y, l, c), y += z * 1.2f;
		y += 6 * S;
	};
	const auto numbers = [&](const char *name, int id, int most, int now) {
		title(name);
		const float bw = (w - g * float(most - 1)) / float(most);
		for (int i = 0; i < most; i++) button({ x + float(i) * (bw + g), y, bw, row }, id, std::to_string(i + 1), now == i + 1, true, i + 1);
		y += row + g * 1.6f;
	};
	const auto owners = [&](int now) {
		title(tr("De quem é", "Owner", "De quién es"));
		const int n = sideCount() + 1;
		const float bw = (w - g * float(n - 1)) / float(n);
		for (int i = 0; i < n; i++) {
			const int side = i ? i - 1 : kNoSide;
			const Rect r { x + float(i) * (bw + g), y, bw, row };
			button(r, edSide, i ? std::to_string(i) : "–", now == side, true, side);
			r_.rect(r.x + 5 * S, r.y + r.h - 8 * S, r.w - 10 * S, 4 * S, rgb(kTeamRgb[colorOf(side)]));
		}
		y += row + g;
		text(now < kNoSide ? sideName(now) : tool_ == kTroop || (tool_ == kPick && sel_.kind == kArmy) ? tr("Fera: ataca quem chega perto", "Wild: attacks whoever comes near", "Fiera: ataca a quien se acerca") : tr("Sem dono: quem converter fica com ela", "Unowned: whoever converts it keeps it", "Sin dueño: se la queda quien la convierta"));
	};
	if (groups()) { // a família do que está na lista
		const float bw = row * 0.95f;
		button({ x, y, bw, row }, edGroup, "<", false, true, -1), button({ x + w - bw, y, bw, row }, edGroup, ">", false, true, 1);
		const std::string s = groupName(group_[size_t(tool_)]);
		float q = z;
		if (const float tw = t_.width(Font::Bold, q, s); tw > w - bw * 2 - 12 * S) q *= std::max(0.72f, (w - bw * 2 - 12 * S) / tw);
		t_.draw(Font::Bold, q, x + w / 2, y + (row - q * 1.2f) / 2, t_.fit(Font::Bold, q, s, w - bw * 2 - 8 * S), kPale, Align::Center);
		y += row + g * 1.6f;
	}
	switch (tool_) {
	case kGround: numbers(tr("Tamanho do pincel", "Brush size", "Tamaño del pincel"), edSize, 5, size_); break;
	case kRoad: text(tr("Passe o ponteiro por onde a estrada vai: ela se liga sozinha. Ela só corre por um terreno inteiro de grama, terra, areia, neve ou selva.", "Drag along the road's path: it joins up by itself. It only runs over full grass, dirt, sand, snow or jungle.", "Arrastra por donde irá el camino: se une solo. Solo corre por un terreno entero de hierba, tierra, arena, nieve o selva.")), text(s_.touch ? tr("Para tirar, use Apagar.", "Use Erase to remove it.", "Para quitarlo, usa Borrar.") : tr("O botão direito tira.", "Right-click removes it.", "El botón derecho lo quita.")); break;
	case kWall: text(tr("Passe o ponteiro por onde a mureta vai. Ela enfeita e fecha o caminho, mas ninguém a destrói. Só corre por grama ou terra.", "Drag along the wall's path. It decorates and blocks the way, and nobody can destroy it. It only runs over grass or dirt.", "Arrastra por donde irá el muro. Adorna y cierra el paso, y nadie lo destruye. Solo corre por hierba o tierra.")), text(s_.touch ? tr("Para tirar, use Apagar.", "Use Erase to remove it.", "Para quitarlo, usa Borrar.") : tr("O botão direito tira.", "Right-click removes it.", "El botón derecho lo quita.")); break;
	case kPiece: text(tr("Uma peça inteira de cada vez, sem acertar as vizinhas.", "One whole piece at a time, without matching its neighbours.", "Una pieza entera cada vez, sin ajustar las vecinas.")); break;
	case kDecor: {
		const float bw = (w - g) / 2;
		button({ x, y, bw, row }, edSpread, tr("Um a um", "One by one", "Uno a uno"), !spread_, true, 0), button({ x + bw + g, y, bw, row }, edSpread, tr("Espalhar", "Scatter", "Esparcir"), spread_, true, 1);
		y += row + g * 1.6f;
		if (!spread_) break;
		numbers(tr("Tamanho", "Size", "Tamaño"), edSize, 5, size_);
		numbers(tr("Quantidade", "Amount", "Cantidad"), edAmount, 5, amount_);
		toggle({ x, y, w, row }, 0, tr("Misturar parecidos", "Mix similar ones", "Mezclar parecidos"), mixed_);
		y += row + g;
		break;
	}
	case kHouse:
	case kTroop: owners(side_); break;
	case kChest: text(tr("Clique onde o baú fica. O que há dentro é sorteado a cada partida.", "Click where the chest goes. What is inside is drawn in every match.", "Haz clic donde va el cofre. Lo que hay dentro se sortea en cada partida.")), text(tr("Sem nenhum baú no mapa, a partida espalha alguns sozinha.", "With no chest on the map, the match scatters a few by itself.", "Sin ningún cofre en el mapa, la partida esparce algunos sola.")); break;
	case kSpot: {
		text(tr("Escolha o lado e clique onde o castelo dele começa.", "Pick a side and click where its keep starts.", "Elige el bando y haz clic donde empieza su castillo."));
		for (int i = 0; i < sideCount(); i++) {
			const Rect r { x, y, w, row };
			button(r, edItem, "", item_[kSpot] == i, true, i);
			r_.rect(r.x + 6 * S, r.y + 6 * S, 12 * S, r.h - 12 * S, rgb(kTeamRgb[i]));
			t_.draw(Font::Bold, z, r.x + 28 * S, r.y + (row - z * 1.2f) / 2, t_.fit(Font::Bold, z, sideName(i), w - 36 * S), kPale);
			y += row + g;
		}
		const float bw = (w - g) / 2;
		button({ x, y, bw, row }, edSides, tr("Mais um", "Add", "Añadir"), false, sideCount() < 6, 1), button({ x + bw + g, y, bw, row }, edSides, tr("Tirar o último", "Remove last", "Quitar el último"), false, sideCount() > 1, -1);
		y += row + g;
		button({ x, y, w, row }, edPane, tr("Raças, times e recursos", "Races, teams and resources", "Razas, equipos y recursos"), false, true, eSides);
		break;
	}
	case kPick: {
		const MapObject *m = object(sel_);
		if (!m && sel_.kind != kStart) {
			text(tr("Clique em alguma coisa do mapa para escolher e arraste para mudar de lugar. No chão vazio, arrastar move a vista.", "Click anything on the map to pick it and drag to move it. On empty ground, dragging moves the view.", "Haz clic en algo del mapa para elegirlo y arrástralo para moverlo. En el suelo vacío, arrastrar mueve la vista."));
			break;
		}
		if (sel_.kind == kStart) {
			title(sideName(sel_.i));
			text(tr("Onde o castelo deste lado começa.", "Where this side's keep starts.", "Donde empieza el castillo de este bando."));
			break;
		}
		const float ps = std::min(w * 0.55f, 170 * S * k);
		r_.gradient(x, y, ps, ps, rgb(0x3A3228), rgb(0x14100C));
		drawPicture(Kind(sel_.kind), m->code, { x, y, ps, ps });
		y += ps + g;
		title(sel_.kind == kFeature ? std::string(tr("Enfeite", "Decoration", "Adorno")) : sel_.kind == kBox ? std::string(tr("Baú", "Chest", "Cofre")) : codeName(m->code));
		if (sel_.kind == kBuilding || sel_.kind == kArmy) owners(m->side);
		button({ x, y, w, row }, edBrush, tr("Pôr mais destes", "Place more of these", "Poner más de estos")), y += row + g;
		button({ x, y, w, row }, edDelete, tr("Apagar", "Delete", "Borrar"));
		break;
	}
	default: {
		numbers(tr("Tamanho", "Size", "Tamaño"), edSize, 5, size_);
		title(tr("O que apagar", "What to erase", "Qué borrar"));
		const char *const names[] = { tr("Enfeites", "Decor", "Adornos"), tr("Construções", "Buildings", "Edificios"), tr("Tropas", "Troops", "Tropas"), tr("Baús", "Chests", "Cofres"), tr("Estradas e muretas", "Roads and low walls", "Caminos y muros bajos") };
		for (int i = 0; i < 5; i++) button({ x, y, w, row }, edWipe, names[i], (wipes_ >> i & 1) != 0, true, i), y += row + g;
		break;
	}
	}
	list_ = {};
	if (entries_.empty()) return;
	const float foot = tool_ == kGround ? row + g : 0;
	list_ = { x, y, w, end - y - foot };
	const bool named = tool_ == kGround || tool_ == kHouse || tool_ == kTroop, flat = tool_ == kGround || tool_ == kPiece;
	const int cols = 3;
	const float c = (w - g * 2) / float(cols), pic = flat ? c * 0.75f : c, small = z * 0.78f, tall = pic + (named ? small * 1.5f : 0) + g;
	const int rows = (int(entries_.size()) + cols - 1) / cols;
	most_ = std::max(0.f, float(rows) * tall - list_.h);
	scroll_ = std::clamp(scroll_, 0.f, most_);
	r_.clip(list_.x - 2 * S, list_.y, list_.w + 4 * S, list_.h);
	std::vector<std::pair<Rect, size_t>> shown;
	for (size_t i = 0; i < entries_.size(); i++) {
		const Rect r { x + float(int(i) % cols) * (c + g), list_.y - scroll_ + float(int(i) / cols) * tall, c, tall - g };
		if (r.y > list_.y + list_.h || r.y + r.h < list_.y) continue;
		shown.emplace_back(r, i);
		const bool on = item_[size_t(tool_)] == int(i);
		button(r, edItem, "", on, true, int(i));
		Rect &hit = buttons_.back().r; // a parte que passa da lista não recebe o clique
		const float lo = std::max(hit.y, list_.y), hi = std::min(hit.y + hit.h, list_.y + list_.h);
		hit.y = lo, hit.h = std::max(0.f, hi - lo);
		if (named) t_.draw(Font::Body, small, r.x + c / 2, r.y + pic - S, t_.fit(Font::Body, small, entries_[i].name, c - 4 * S), on ? rgb(0xFFF2CC) : kPale, Align::Center);
	}
	const float m = 3 * S;
	for (const auto &[r, i] : shown) {
		const Code code = entries_[i].code;
		if (flat) {
			if (const TexId t = thumb(code)) r_.image(t, r.x + m, r.y + m, c - m * 2, pic - m * 2);
			continue;
		}
		// O recorte da lista e o do quadro valem juntos.
		const float lo = std::max(r.y + m, list_.y), hi = std::min(r.y + pic - m, list_.y + list_.h);
		if (hi <= lo) continue;
		if (tool_ == kDecor) {
			const AnimInfo &a = anims(code)[kStand];
			if (const SpriteSheet *s = a.present ? art_->sheet(code.str(), a.fw, a.fh) : nullptr) art_->small(*s, r.x + m, r.y + m, c - m * 2, pic - m * 2, 8);
		} else {
			const int d = tool_ == kTroop ? rules_.unit(code) : rules_.build(code);
			if (d >= 0) art_->portrait(tool_ == kTroop ? rules_.units[size_t(d)].art : rules_.builds[size_t(d)].art, r.x + m, r.y + m, c - m * 2, colorOf(side_));
		}
	}
	r_.noClip();
	if (most_ > 0) {
		const float h = list_.h * list_.h / (list_.h + most_);
		r_.rect(list_.x + list_.w + 3 * S, list_.y + (list_.h - h) * scroll_ / most_, 4 * S, h, rgb(0xD9B45B, 150));
	}
	if (foot > 0) button({ x, end - row, w, row }, edFill, tr("Cobrir o mapa inteiro", "Fill the whole map", "Cubrir todo el mapa"));
}

void Editor::drawMini()
{
	if (!miniTex_) return;
	r_.rect(mini_.x - 2 * S, mini_.y - 2 * S, mini_.w + 4 * S, mini_.h + 4 * S, rgb(0x7D6538));
	r_.image(miniTex_, mini_.x, mini_.y, mini_.w, mini_.h);
	const float kx = mini_.w / float(map_.w), ky = mini_.h / float(map_.h);
	const auto dot = [&](int cx, int cy, float d, Color c) { r_.rect(mini_.x + float(cx) * kx - d / 2, mini_.y + float(cy) * ky - d / 2, d, d, c); };
	r_.clip(mini_.x, mini_.y, mini_.w, mini_.h);
	for (const MapObject &m : map_.buildings) dot(m.cx, m.cy, 6 * S, rgb(m.side < kNoSide ? kTeamRgb[colorOf(m.side)] : 0xFFE9A0));
	for (const MapObject &m : map_.armies) dot(m.cx, m.cy, 4 * S, rgb(m.side < kNoSide ? kTeamRgb[colorOf(m.side)] : 0xC87850));
	for (const MapObject &m : map_.chests) dot(m.cx, m.cy, 4 * S, rgb(0xFFD23C));
	for (int i = 0; i < sideCount(); i++) dot(map_.starts[size_t(i)].cx, map_.starts[size_t(i)].cy, 13 * S, rgb(0)), dot(map_.starts[size_t(i)].cx, map_.starts[size_t(i)].cy, 10 * S, rgb(kTeamRgb[i]));
	const float x = mini_.x + camX_ / kCellW * kx, y = mini_.y + camY_ / kCellH * ky, w = float(r_.width()) / zoom() / kCellW * kx, h = float(r_.height()) / zoom() / kCellH * ky, e = std::max(1.f, 1.6f * S);
	r_.rect(x, y, w, e, rgb(0xFFFFFF, 220)), r_.rect(x, y + h - e, w, e, rgb(0xFFFFFF, 220)), r_.rect(x, y, e, h, rgb(0xFFFFFF, 220)), r_.rect(x + w - e, y, e, h, rgb(0xFFFFFF, 220));
	r_.noClip();
}

/// O aviso, por alguns segundos; sem ele, a posição do ponteiro.
void Editor::drawNote()
{
	const float size = 24 * S * (s_.touch ? 1.2f : 1.f), left = tools_.x + tools_.w + 16 * S, right = palette_.x - 16 * S, bottom = float(r_.height()) - 14 * S;
	const double age = real_ - noteAt_;
	if (!note_.empty() && age < 6) {
		const Color c = noteColor_.fade(age > 5 ? float(6 - age) : 1.f);
		const auto lines = t_.wrap(Font::Bold, size, note_, right - left - 40 * S);
		float w = 0;
		for (const std::string &l : lines) w = std::max(w, t_.width(Font::Bold, size, l));
		const float h = float(lines.size()) * size * 1.25f + 14 * S;
		float y = bottom - h;
		r_.rect((left + right - w) / 2 - 16 * S, y, w + 32 * S, h, rgb(0x000000, u8(170 * c.a / 255)));
		y += 6 * S;
		for (const std::string &l : lines) t_.draw(Font::Bold, size, (left + right) / 2, y, l, c, Align::Center), y += size * 1.25f;
		return;
	}
	if (s_.touch || mx_ < 0 || panel_ != eNone || solid(mx_, my_)) return;
	int cx, cy;
	cellAt(mx_, my_, cx, cy);
	if (cx < 0 || cy < 0 || cx >= map_.w || cy >= map_.h) return;
	const std::string s = fmt("%d, %d", cx, cy);
	const float w = t_.width(Font::Body, size * 0.85f, s) + 20 * S;
	r_.rect(left, bottom - size * 1.4f, w, size * 1.4f, rgb(0x000000, 140));
	t_.draw(Font::Body, size * 0.85f, left + 10 * S, bottom - size * 1.22f, s, kPale);
}
