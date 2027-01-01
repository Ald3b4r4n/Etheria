// Desenho do mundo: terreno, sprites em ordem de profundidade, efeitos e névoa.
#include "game/game.h"
#include "game/gametext.h"

#include <cmath>

namespace {
constexpr Color kWhite {};
/// Bola de fogo ou de magia (EMF*, EMM*): vira cometa. Flechas, pedras e machados seguem com o desenho do jogo.
bool magicShot(Code art, int type, Element &e)
{
	const std::string s = art.str();
	if (s.size() < 4 || s[1] != 'M' || (s[2] != 'F' && s[2] != 'M')) return false;
	e = type < 1 || type > 4 ? (s[3] == 'F' ? Element::Fire : Element::Holy) : Effects::elementOf(type);
	return true;
}
} // namespace

float Game::baseZoom() const
{
	const float H = float(r_.height());
	if (s_.video.height > 0) return H / float(s_.video.height); // como no original: mais linhas, mais mapa à vista
	if (s_.video.zoom > 0) return s_.video.zoom;
	// Automático: a altura mostra perto de 760 pixels de arte (600 no toque, com a tela menor).
	return std::clamp(H / (s_.touch ? 600.f : 760.f), 1.f, 4.f);
}

float Game::farthest() const
{
	const float W = float(r_.width()), H = float(r_.height());
	const float map = std::max(W / float(std::max(1, world.w * kCellW)), H / float(std::max(1, world.h * kCellH)));
	return std::max(map, std::max(W, H) / float(r_.maxView()));
}

float Game::zoom() const
{
	const float low = farthest();
	return std::clamp(zoomUser_ > 0 ? zoomUser_ : baseZoom(), low, std::max({ low, 4.f, float(r_.height()) / 270 }));
}

void Game::zoomTo(float z, float sx, float sy)
{
	float wx, wy;
	screenToWorld(sx, sy, wx, wy);
	zoomUser_ = std::max(z, std::max(farthest(), std::min(0.5f, baseZoom())));
	zoomUser_ = zoom();
	camX_ = wx - sx / zoom(), camY_ = wy - sy / zoom();
	clampCamera();
}

void Game::setLines(int lines)
{
	const float sx = float(r_.width()) / 2, sy = float(r_.height()) / 2;
	float wx, wy;
	screenToWorld(sx, sy, wx, wy);
	s_.video.height = lines, s_.video.zoom = 0, zoomUser_ = 0;
	camX_ = wx - sx / zoom(), camY_ = wy - sy / zoom();
	clampCamera();
	if (onResolution) onResolution();
}

void Game::clampCamera()
{
	float vw = float(r_.width()) / zoom(), vh = float(r_.height()) / zoom();
	float mw = float(world.w * kCellW), mh = float(world.h * kCellH);
	float pad = 60 * S / zoom();
	float bottom = 210 * S / zoom();
	camX_ = vw >= mw ? (mw - vw) / 2 : std::clamp(camX_, -pad, mw - vw + pad);
	camY_ = vh >= mh + bottom ? (mh - vh) / 2 : std::clamp(camY_, -pad, std::max(-pad, mh - vh + bottom));
}

void Game::centerOn(float px, float py)
{
	camX_ = px - float(r_.width()) / zoom() / 2;
	camY_ = py - float(r_.height()) / zoom() / 2 + 60 * S / zoom();
	clampCamera();
}

void Game::screenToWorld(float sx, float sy, float &wx, float &wy) const { wx = camX_ + sx / zoom(), wy = camY_ + sy / zoom(); }
void Game::worldToScreen(float wx, float wy, float &sx, float &sy) const { sx = (wx - camX_) * zoom(), sy = (wy - camY_) * zoom(); }

EntId Game::pick(float sx, float sy, bool friendlyFirst) const
{
	float wx, wy;
	screenToWorld(sx, sy, wx, wy);
	float slack = s_.touch ? 16.f : 5.f;
	EntId best = 0;
	float score = 1e9f;
	for (int i : world.alive) {
		const Ent &e = world.ents[size_t(i)];
		if (e.hidden || (!demo && !world.sees(me, e) && !(e.kind == Kind::Building && size_t(i) < looks_.size() && looks_[size_t(i)].id == e.id && looks_[size_t(i)].seen))) continue;
		float ex = float(e.x) / 256, ey = float(e.y) / 256;
		if (e.kind == Kind::Unit) {
			const UnitDef &u = world.unit(e);
			float tall = u.size == 'H' ? 62.f : u.cavalry || u.size == 'L' ? 46.f : 36.f, half = u.size == 'H' ? 34.f : u.cavalry || u.size == 'L' ? 24.f : 14.f;
			float up = u.layer == 1 ? 14.f : 0;
			if (wx < ex - half - slack || wx > ex + half + slack || wy < ey - tall - up - slack || wy > ey + 12 + slack) continue;
			float d = std::fabs(wx - ex) + std::fabs(wy - (ey - tall / 2 - up)) * 0.7f;
			if (friendlyFirst && e.owner != me) d += 40;
			if (d < score) score = d, best = e.id;
		} else {
			const BuildDef &b = world.build(e);
			float x0 = float(baseLeft(e.cx, b.w) * kCellW), y0 = float(e.cy * kCellH), w = float(b.w * kCellW), h = float(b.h * kCellH);
			if (wx < x0 || wx > x0 + w || wy < y0 - 40 || wy > y0 + h) continue;
			float d = 60 + std::fabs(wx - x0 - w / 2) * 0.2f + std::fabs(wy - y0 - h / 2) * 0.2f;
			if (d < score) score = d, best = e.id;
		}
	}
	return best;
}

void Game::addFx(const std::string &code, i32 x, i32 y, bool ground, int mode, int row, float fps)
{
	AnimSet a {};
	Bytes d = vfs_.read(code + ".ANI");
	if (d.empty() || !decodeAni(d, a) || fx_.size() > 400) return;
	const AnimInfo &s = a[kStand];
	Fx f { code, s.fw, s.fh, s.hotX, s.hotY, std::max(1, s.frames), 0, x, y };
	f.row = row, f.mode = mode, f.ground = ground, f.fps = fps;
	f.life = f.frames / fps;
	fx_.push_back(f);
	art_->want(code, s.fw, s.fh);
}

void Game::preload(const std::function<void(float)> &progress)
{
	art_->remade = s_.remade, art_->faces = s_.faces;
	std::vector<std::tuple<std::string, int, int>> now;
	auto unit = [&](Code c, bool all) {
		int d = rules_.unit(c);
		if (d < 0) return;
		const UnitDef &u = rules_.units[size_t(d)];
		for (int a = 0; a < kAnims; a++) {
			if (!u.anims[size_t(a)].present || a == kIcon) continue;
			if (!all && a != kStand && a != kWalk) continue;
			if (art_->pose(u.art, Anim(a)) != a) continue;
			now.emplace_back(sheetName(u.art, Anim(a)), u.anims[size_t(a)].fw, u.anims[size_t(a)].fh);
		}
		now.emplace_back(u.art.str() + "I", 144, 144);
	};
	auto build = [&](Code c) {
		int d = rules_.build(c);
		if (d < 0) return;
		const BuildDef &b = rules_.builds[size_t(d)];
		now.emplace_back(sheetName(b.art, kStand), b.anims[kStand].fw, b.anims[kStand].fh);
		if (b.anims[kBuild].present) now.emplace_back(sheetName(b.art, kBuild), b.anims[kBuild].fw, b.anims[kBuild].fh);
		now.emplace_back(b.art.str() + "I", 140, 140);
	};
	for (int i = 0; i < kMaxPlayers; i++) {
		const Player &p = world.players[size_t(i)];
		if (p.ctl == Ctl::Closed) continue;
		unit(rules_.builderOf(p.race), true);
		unit(heroCode(p), true);
		build(rules_.keepOf(p.race));
		for (const BuildOption &o : rules_.options(p.race)) {
			if (i != me && o.keepLevel > 0) continue;
			build(o.code);
			if (const ProductList *l = rules_.products(o.code, p.race))
				for (const ProductItem &it : l->items)
					if (it.kind == kItemUnit && o.keepLevel == 0) unit(it.code, true);
		}
	}
	for (const MapObject &m : map_.features) {
		AnimSet a {};
		if (decodeAni(vfs_.read(m.code.str() + ".ANI"), a)) now.emplace_back(m.code.str(), a[kStand].fw, a[kStand].fh);
	}
	for (int i : world.alive)
		if (world.ents[size_t(i)].kind == Kind::Building) build(world.codeOf(world.ents[size_t(i)]));
	std::sort(now.begin(), now.end());
	now.erase(std::unique(now.begin(), now.end()), now.end());
	for (auto &[n, w, h] : now) art_->want(n, w, h);
	size_t total = std::max<size_t>(1, art_->pending());
	for (size_t left; (left = art_->pending()) > 0;) {
		progress(1 - float(left) / float(total));
		art_->sheet("", 0, 0); // sobe as que já ficaram prontas
	}
	progress(1);
}

void Game::drawBuilding(const SpriteSheet &s, const AnimInfo &a, const BuildDef &b, int cx, int cy, int col, int row, int team, Color c, bool turned)
{
	float x = float(cx * kCellW + kCellW / 2 - a.hotX);
	if (turned) x = float(baseLeft(cx, b.w) * 2 + b.w) * kCellW - x - float(a.fw); // espelha em volta do meio da base
	art_->draw(s, col, row, x, float(cy * kCellH + kCellH / 2 - a.hotY), team, c, 2, 0, turned);
}

void Game::drawEntity(const Ent &e, float alpha)
{
	float x = std::floor((float(e.px) + float(e.x - e.px) * alpha) / 256 + 0.5f), y = std::floor((float(e.py) + float(e.y - e.py) * alpha) / 256 + 0.5f);
	int team = e.owner >= kNeutral ? 8 : world.players[e.owner].color;
	double t = (world.now - e.animStart + alpha) / double(kTicksPerSecond);
	if (e.kind == Kind::Unit) {
		const UnitDef &u = world.unit(e);
		const bool converting = e.order.act == Act::Convert && (e.anim == kConvert || e.anim == kStand);
		Anim an = art_->pose(u.art, converting ? kConvert : e.anim);
		if (!u.anims[an].present) an = kStand;
		const AnimInfo *a = &u.anims[an];
		const SpriteSheet *s = art_->sheet(sheetName(u.art, an), a->fw, a->fh);
		if (!s && an != kStand) {
			an = kStand, a = &u.anims[an];
			s = art_->sheet(sheetName(u.art, an), a->fw, a->fh);
		}
		if (!s) return;
		const bool hd = s->scale > 0;
		int f = 0, n = std::max(1, hd ? a->frames : std::min(a->frames, s->cols));
		float at = 0; // o mesmo quadro, com a fração
		if (an == kWalk) {
			// O passo acompanha a velocidade.
			float px = 18 + 6.4f * float(world.speedOf(e));
			at = float(std::fmod(t * std::clamp(px / 4.2f, 10.f, 34.f), n)), f = int(at) % n;
		} else if (an == kFight || an == kSpell) {
			float rate = 10;
			if (u.abilities & kFastAttack) rate = 15;
			at = float(t * rate);
			if (converting) at = float(n) - std::abs(float(std::fmod(at, n * 2)) - float(n)); // o gesto vai e volta enquanto dura
			else if (e.order.act == Act::Repair) at = float(std::fmod(at, n));
			f = std::min(int(at), n - 1);
		} else at = float(std::fmod(t * 10, n)), f = int(at);
		if (hd) f = an == kStand ? int(clock_ * 5 + e.id * 0.7) % s->cols : s->col(at, an == kWalk);
		int state = world.has(e, stFrozen) ? 2 : 0;
		Color tint = kWhite;
		if (world.has(e, stPoison)) tint = rgb(0xB8FF9A);
		else if (world.has(e, stDisease)) tint = rgb(0xD8D090);
		else if (world.has(e, stFury)) tint = rgb(0xFFB0A0);
		else if (world.has(e, stBurning)) tint = rgb(0xFFC890);
		if (u.ghost || world.has(e, stEthereal)) tint.a = 200;
		if (world.has(e, stInvisible)) tint.a = 110; // quem não pode vê-lo nem chega aqui
		else if (e.illusion && (demo || world.allied(me, e.owner))) tint = rgb(0xB8D0FF, 170); // o inimigo não sabe
		art_->draw(*s, f, e.dir, x - float(a->hotX), y - float(a->hotY), team, tint, 2, state);
		if (s_.newEffects && world.has(e, stBurning)) {
			const float big = u.size == 'H' ? 26.f : u.cavalry || u.size == 'L' ? 20.f : 15.f;
			Effects::burning(r_, x - big * 0.35f, y - 2, big, e.id * 7), Effects::burning(r_, x + big * 0.4f, y + 2, big * 0.8f, e.id * 13);
		}
		return;
	}
	const BuildDef &b = world.build(e);
	if (!e.built && b.anims[kBuild].present) {
		const AnimInfo &a = b.anims[kBuild];
		if (const SpriteSheet *s = art_->sheet(sheetName(b.art, kBuild), a.fw, a.fh)) {
			int stages = std::max(1, s->cols * s->rows), f = std::min(stages - 1, int(i64(e.progress) * stages / std::max(1, e.work)));
			drawBuilding(*s, a, b, e.cx, e.cy, f % s->cols, f / s->cols, team, kWhite, World::turned(e));
			return;
		}
	}
	const AnimInfo &a = b.anims[kStand];
	const SpriteSheet *s = art_->sheet(sheetName(b.art, kStand), a.fw, a.fh);
	if (!s) return;
	int f = a.frames > 1 ? int(clock_ * 10) % std::min(a.frames, s->cols) : 0;
	drawBuilding(*s, a, b, e.cx, e.cy, f, 0, team, e.built ? kWhite : Color { 255, 255, 255, 190 }, World::turned(e));
	// Fogo em prédio muito ferido.
	if (e.built && e.hp < e.maxHp / 2 && s_.newEffects) {
		const int n = std::min(b.wall ? 1 : 5, (e.hp < e.maxHp / 4 ? 3 : 1) + b.w * b.h / 40);
		for (int pass = 0; pass < 2; pass++)
			for (int i = 0; i < n; i++) {
				const u32 h = (e.id + u32(i) * 77) * 2654435761u;
				const float fx = x + (float(h >> 8 & 255) / 255 - 0.5f) * float(b.w) * 20, fy = y + float(b.h * kCellH) * (0.2f + 0.5f * float(h >> 16 & 255) / 255), big = 20 + float(h >> 3 & 15);
				if (pass) Effects::burning(r_, fx, fy, big, h >> 7);
				else Effects::smoking(r_, fx, fy - big * 0.8f, big * 2.1f, h >> 9);
			}
	} else if (e.built && e.hp < e.maxHp / 2) {
		static const char *const fire[] = { "EF03", "EF02", "EF04" };
		int n = e.hp < e.maxHp / 4 ? 4 : 2;
		for (int i = 0; i < n; i++) {
			u32 h = (e.id + u32(i) * 77) * 2654435761u;
			AnimSet fa {};
			static std::unordered_map<std::string, AnimSet> cache;
			const char *code = fire[(h >> 5) % 3];
			auto it = cache.find(code);
			if (it == cache.end()) decodeAni(vfs_.read(std::string(code) + ".ANI"), fa), it = cache.emplace(code, fa).first;
			const AnimInfo &g = it->second[kStand];
			const SpriteSheet *fs = art_->sheet(code, g.fw, g.fh);
			if (!fs) continue;
			float fx = x + (float(h >> 8 & 255) / 255 - 0.5f) * float(b.w) * 20, fy = y + float(b.h * kCellH) * (0.2f + 0.5f * float(h >> 16 & 255) / 255);
			art_->draw(*fs, int(clock_ * 14 + (h & 15)) % std::max(1, fs->cols), 0, fx - float(g.hotX), fy - float(g.hotY), 8, { 255, 255, 255, 230 });
			r_.glow(fx, fy - 10, 60, 45, rgb(0xFF7020, 60));
		}
	}
}

void Game::drawWorld(double dt)
{
	const float z = zoom();
	const int vw = int(std::ceil(float(r_.width()) / z)), vh = int(std::ceil(float(r_.height()) / z));
	const float alpha = paused_ ? 1.f : std::clamp(float(acc_ * kTicksPerSecond), 0.f, 1.f);
	art_->remade = s_.remade, art_->faces = s_.faces;
	r_.beginWorld(camX_, camY_, vw, vh, world.w * kCellW, world.h * kCellH, float(std::fmod(clock_, 3600.0)), waterTex_, s_.video);
	const float x0 = camX_ - 2, y0 = camY_ - 2, x1 = camX_ + float(vw) + 2, y1 = camY_ + float(vh) + 2;

	// Terreno
	for (int ty = std::max(0, int(y0) / kTileH); ty < map_.tilesH && ty * kTileH < y1; ty++)
		for (int tx = std::max(0, int(x0) / kTileW); tx < map_.tilesW && tx * kTileW < x1; tx++) {
			const MapTile &t = map_.tiles[size_t(ty * map_.tilesW + tx)];
			auto it = tiles_.find(t.code);
			if (it == tiles_.end() || !it->second) continue;
			auto [tw, th] = tileSize_[size_t(it->second)];
			float w = float(std::min(kTileW, world.w * kCellW - tx * kTileW)), h = float(std::min(kTileH, world.h * kCellH - ty * kTileH));
			if (w <= 0 || h <= 0) continue;
			float u = float(t.qx * kTileW) / float(tw), v = float(t.qy * kTileH) / float(th);
			r_.quad(it->second, float(tx * kTileW), float(ty * kTileH), w, h, u, v, u + w / float(tw), v + h / float(th), kWhite, 8);
		}

	// Marcas no chão: destroços e corpos.
	auto drawFx = [&](Fx &f) {
		float fx = float(f.x) / 256, fy = float(f.y) / 256;
		if (fx < x0 - 200 || fx > x1 + 200 || fy < y0 - 200 || fy > y1 + 200) return;
		if (!demo && !world.knows(me, int(fx) / kCellW, int(fy) / kCellH)) return;
		const SpriteSheet *s = art_->sheet(f.sheet, f.fw, f.fh);
		if (!s) return;
		int col = s->scale > 0 ? s->col(std::min(float(f.age * f.fps), float(f.frames) - 0.01f), false) : std::min(int(f.age * f.fps), std::min(f.frames, s->cols) - 1);
		if (f.col) col = f.col;
		float left = float(f.life - f.age);
		Color c = kWhite;
		if (left < 1.5f && f.hold) c.a = u8(std::clamp(left / 1.5f, 0.f, 1.f) * 255);
		art_->draw(*s, col, f.row, std::floor(fx) - float(f.hx), std::floor(fy) - float(f.hy), f.team, c, f.mode);
	};
	for (Fx &f : fx_)
		if (f.ground) drawFx(f);
	effects_.draw(r_, true, x0, y0, x1, y1);

	// Anéis de seleção
	auto ringOf = [&](const Ent &e, Color c) {
		float x = (float(e.px) + float(e.x - e.px) * alpha) / 256, y = (float(e.py) + float(e.y - e.py) * alpha) / 256;
		if (e.kind == Kind::Unit) {
			const UnitDef &u = world.unit(e);
			const AnimInfo &a = u.anims[kStand];
			float rx = std::max(13.f, float(a.ringW) * 0.75f), ry = rx * 0.68f;
			r_.disc(x, y + 6, rx, ry, c.fade(0.14f));
			r_.ring(x, y + 6, rx, ry, 1.6f, c);
		} else {
			const BuildDef &b = world.build(e);
			float cx = float(baseLeft(e.cx, b.w) * kCellW) + float(b.w * kCellW) / 2, cy = float(e.cy * kCellH) + float(b.h * kCellH) / 2;
			r_.ring(cx, cy, float(b.w * kCellW) * 0.62f, float(b.h * kCellH) * 0.62f, 1.8f, c);
		}
	};
	for (EntId id : selection_)
		if (const Ent *e = world.get(id); e && !e->hidden) ringOf(*e, e->owner == me ? rgb(0x4CFF5A) : e->owner == kNeutral ? rgb(0xFFE35A) : world.allied(me, e->owner) ? rgb(0x58C8FF) : rgb(0xFF4A3A));

	// Tudo que tem altura, de trás para a frente.
	struct Item {
		float y;
		int kind, i;
	};
	static std::vector<Item> items;
	items.clear();
	for (size_t i = 0; i < map_.features.size(); i++) {
		const MapObject &m = map_.features[i];
		float x = float(m.cx * kCellW), y = float(m.cy * kCellH);
		if (x < x0 - 420 || x > x1 + 420 || y < y0 - 420 || y > y1 + 420) continue;
		if (!demo && !world.knows(me, m.cx, m.cy)) continue;
		items.push_back({ y + 13, 0, int(i) });
	}
	for (size_t i = 0; i < world.chests.size(); i++)
		if (const Chest &c = world.chests[i]; demo || world.knows(me, c.cx, c.cy)) items.push_back({ float(c.cy * kCellH + 12), 2, int(i) });
	if (looks_.size() < world.ents.size()) looks_.resize(world.ents.size());
	for (int i : world.alive) {
		const Ent &e = world.ents[size_t(i)];
		Look &l = looks_[size_t(i)];
		if (l.id != e.id) l = { e.id, false, 0 };
		bool now = demo || world.sees(me, e);
		if (now) l.seen = true;
		if (e.hidden || (!now && !(e.kind == Kind::Building && l.seen))) continue;
		float x = float(e.x) / 256, y = float(e.y) / 256;
		if (x < x0 - 320 || x > x1 + 320 || y < y0 - 320 || y > y1 + 320) continue;
		if (e.kind == Kind::Building) items.push_back({ y + float(world.build(e).h * kCellH) * 0.6f, 1, i });
		else items.push_back({ world.unit(e).layer == 1 ? y + 100000 : float(e.py + (e.y - e.py) * alpha) / 256, 1, i });
	}
	std::sort(items.begin(), items.end(), [](const Item &a, const Item &b) { return a.y != b.y ? a.y < b.y : a.i < b.i; });
	static std::unordered_map<Code, AnimSet> featAnims;
	for (const Item &it : items) {
		if (it.kind) {
			if (it.kind == 2) drawChest(world.chests[size_t(it.i)]);
			else drawEntity(world.ents[size_t(it.i)], alpha);
			continue;
		}
		const MapObject &m = map_.features[size_t(it.i)];
		auto fa = featAnims.find(m.code);
		if (fa == featAnims.end()) {
			AnimSet a {};
			decodeAni(vfs_.read(m.code.str() + ".ANI"), a);
			fa = featAnims.emplace(m.code, a).first;
		}
		const AnimInfo &a = fa->second[kStand];
		const SpriteSheet *s = art_->sheet(m.code.str(), a.fw, a.fh);
		if (!s) continue;
		int n = std::max(1, std::min(a.frames, s->cols)), f = n > 1 ? int(clock_ * 9 + it.i * 3) % n : 0;
		art_->draw(*s, f, 0, float(m.cx * kCellW + 16 - a.hotX), float(m.cy * kCellH + 12 - a.hotY), 8);
	}

	// Projéteis
	for (const Shot &s : world.shots) {
		float x = (float(s.px) + float(s.x - s.px) * alpha) / 256, y = (float(s.py) + float(s.y - s.py) * alpha) / 256;
		if (!demo && !world.sees(me, int(x) / kCellW, int(y) / kCellH)) continue;
		std::string code = s.art ? s.art.str() : "EMA0";
		if (Element el; s_.newEffects && magicShot(s.art, s.type, el)) {
			Effects::missile(r_, x, y, float(s.tx - s.px), float(s.ty - s.py), code[2] == 'F' ? 15.f : 9.f, el, u32(s.from) * 37 + u32(&s - world.shots.data()), float(clock_));
			continue;
		}
		static std::unordered_map<std::string, AnimSet> anims;
		auto it = anims.find(code);
		if (it == anims.end()) {
			AnimSet a {};
			decodeAni(vfs_.read(code + ".ANI"), a);
			it = anims.emplace(code, a).first;
		}
		const AnimInfo &a = it->second[kStand];
		const SpriteSheet *sh = art_->sheet(code, a.fw, a.fh);
		bool fire = s.type == 3 || s.type == 2 || s.type == 1;
		if (!sh) {
			r_.disc(x, y, 3, 3, rgb(0xFFE8B0));
			continue;
		}
		const int row = missileRow(float(s.tx - s.px), float(s.ty - s.py), sh->rows);
		int n = std::max(1, std::min(a.frames, sh->cols));
		art_->draw(*sh, int(clock_ * 14) % n, row, std::floor(x) - float(a.hotX), std::floor(y) - float(a.hotY), 8);
		if (fire) r_.glow(x, y, 46, 40, s.type == 3 ? rgb(0xFF8020, 90) : s.type == 2 ? rgb(0x5080FF, 90) : rgb(0x60D0FF, 80));
	}
	for (Fx &f : fx_)
		if (!f.ground) drawFx(f);
	effects_.draw(r_, false, x0, y0, x1, y1);

	drawFog(dt);
	drawOverlay();

	if (!paused_) {
		for (Fx &f : fx_) f.age += dt * std::max(0.25f, speed_);
		effects_.advance(float(dt) * std::max(0.25f, speed_));
	}
	std::erase_if(fx_, [](const Fx &f) { return f.age >= f.life; });
}

void Game::drawFog(double dt)
{
	size_t n = size_t(world.w * world.h);
	bool fresh = fogV_.size() != n;
	if (fresh) fogV_.assign(n, 0), fogE_.assign(n, 0);
	sinceFog_ += dt;
	if (sinceFog_ > 0.05 || fresh) {
		float k = fresh ? 1.f : std::min(1.f, float(sinceFog_) * 7);
		sinceFog_ = 0;
		static Bytes px;
		px.resize(n * 2);
		u16 bit = u16(1 << me);
		for (size_t i = 0; i < n; i++) {
			float v = demo || (world.visible[i] & bit) ? 1.f : 0.f, e = demo || (world.explored[i] & bit) ? 1.f : 0.f;
			fogV_[i] += (v - fogV_[i]) * k;
			fogE_[i] += (e - fogE_[i]) * k;
		}
		// Suaviza a borda com a média dos vizinhos.
		for (int y = 0; y < world.h; y++)
			for (int x = 0; x < world.w; x++) {
				float v = 0, e = 0;
				int c = 0;
				for (int dy = -1; dy <= 1; dy++)
					for (int dx = -1; dx <= 1; dx++) {
						int xx = std::clamp(x + dx, 0, world.w - 1), yy = std::clamp(y + dy, 0, world.h - 1), w = (dx ? 1 : 2) * (dy ? 1 : 2);
						size_t j = size_t(yy * world.w + xx);
						v += fogV_[j] * float(w), e += fogE_[j] * float(w), c += w;
					}
				size_t j = size_t(y * world.w + x) * 2;
				px[j] = u8(v / float(c) * 255), px[j + 1] = u8(e / float(c) * 255);
			}
		if (!fogTex_) fogTex_ = r_.texture(world.w, world.h, Renderer::RG8, px.data(), true, false);
		else r_.update(fogTex_, 0, 0, world.w, world.h, px.data());
	}
	if (!demo) r_.quad(fogTex_, 0, 0, float(world.w * kCellW), float(world.h * kCellH), 0, 0, 1, 1, kWhite, 4);
	// Fora do mapa, preto.
	float mw = float(world.w * kCellW), mh = float(world.h * kCellH);
	r_.rect(-2000, -2000, 2000, mh + 4000, rgb(0));
	r_.rect(mw, -2000, 4000, mh + 4000, rgb(0));
	r_.rect(-2000, -2000, mw + 4000, 2000, rgb(0));
	r_.rect(-2000, mh, mw + 4000, 4000, rgb(0));
}

void Game::drawOverlay()
{
	const float alpha = paused_ ? 1.f : std::clamp(float(acc_ * kTicksPerSecond), 0.f, 1.f);
	// Raio de comando: quem está dentro luta melhor, e o que está dentro pode ser convertido.
	for (int i : world.alive) {
		const Ent &e = world.ents[size_t(i)];
		if (e.kind != Kind::Unit || e.owner != me || e.hidden || !(world.unit(e).abilities & kConverter)) continue;
		const bool sel = std::find(selection_.begin(), selection_.end(), e.id) != selection_.end();
		if (!(radius_ && (sel || e.hero)) && !(sel && (mode_ == kAimConvert || e.order.act == Act::Convert))) continue;
		const float x = (float(e.px) + float(e.x - e.px) * alpha) / 256, y = (float(e.py) + float(e.y - e.py) * alpha) / 256, r = float(world.commandRadius(e)) + 0.5f;
		r_.disc(x, y, r * kCellW, r * kCellH, rgb(0xFFD870, 16));
		r_.ring(x, y, r * kCellW, r * kCellH, 3, rgb(0xFFD870, 200));
		for (int k : world.alive) {
			const Ent &b = world.ents[size_t(k)];
			if (!world.convertible(me, b) || !world.commands(e, b) || (!demo && !world.sees(me, b))) continue;
			const BuildDef &d = world.build(b);
			r_.ring(float(baseLeft(b.cx, d.w) * kCellW) + float(d.w * kCellW) / 2, float(b.cy * kCellH) + float(d.h * kCellH) / 2, float(d.w * kCellW) / 2 + 8, float(d.h * kCellH) / 2 + 6, 3, rgb(0x90F0FF, 220));
		}
	}
	// Barras de vida
	for (int i : world.alive) {
		const Ent &e = world.ents[size_t(i)];
		if (e.hidden || (!demo && !world.sees(me, e))) continue;
		bool sel = std::find(selection_.begin(), selection_.end(), e.id) != selection_.end();
		bool hurt = e.hp < e.maxHp && (world.now - e.hurtAt < secs(4));
		if (!sel && !hurt && !s_.healthBars && !e.convert && e.built) continue;
		if (e.kind == Kind::Building && !demo && !world.knows(me, e.cx, e.cy)) continue; // só a beirada foi vista: a barra ficaria solta no escuro
		float x = (float(e.px) + float(e.x - e.px) * alpha) / 256, y = (float(e.py) + float(e.y - e.py) * alpha) / 256;
		float w = 26, top = 40;
		if (e.kind == Kind::Unit) {
			const UnitDef &u = world.unit(e);
			top = float(u.anims[kStand].hotY) * 0.72f + 6;
			w = u.size == 'H' ? 52.f : u.cavalry || u.size == 'L' ? 36.f : 24.f;
			if (e.hero) w = 40;
		} else {
			const BuildDef &b = world.build(e);
			w = std::max(48.f, float(b.w) * 16);
			x = float(baseLeft(e.cx, b.w) * kCellW) + float(b.w * kCellW) / 2;
			top = 34;
		}
		float k = float(e.hp) / float(std::max(1, e.maxHp)), bx = std::floor(x - w / 2), by = std::floor(y - top);
		if (e.kind == Kind::Unit || e.hp < e.maxHp || sel) {
			r_.rect(bx - 1, by - 1, w + 2, 5, rgb(0x000000, 190));
			r_.rect(bx, by, std::max(1.f, std::floor(w * k)), 3, k > 0.6f ? rgb(0x3BD84A) : k > 0.3f ? rgb(0xF0C030) : rgb(0xE83828));
		}
		float line = by + 5;
		auto extra = [&](float v, Color c) {
			r_.rect(bx - 1, line, w + 2, 4, rgb(0, 190));
			r_.rect(bx, line, std::floor(w * std::clamp(v, 0.f, 1.f)), 3, c);
			line += 4;
		};
		if (e.hero && e.maxMana && (sel || e.owner == me)) extra(float(e.mana) / float(e.maxMana), rgb(0x4A7CFF));
		if (e.kind == Kind::Building && !e.built) extra(float(e.progress) / float(std::max(1, e.work)), rgb(0xE8C060));
		if (e.kind == Kind::Building && e.convert > 0) {
			float need = float(world.build(e).convert * kTicksPerSecond * 50);
			extra(float(e.convert) / need, e.convertBy < kNeutral ? rgb(kTeamRgb[world.players[e.convertBy].color]) : rgb(0xFFFFFF));
		}
		if (e.kind == Kind::Building && e.owner == me && !e.items.empty() && sel) extra(1 - float(e.items[0].left) / float(std::max(1, e.items[0].total)), rgb(0x60B0FF));
		if (e.level > 0 && e.kind == Kind::Unit && !e.hero && (sel || s_.healthBars))
			for (int s = 0; s < std::min(5, 1 + e.level / 3); s++) r_.rect(bx + float(s) * 4, by - 4, 3, 2, rgb(0xFFD84A));
	}

	// Pontos de reunião
	for (EntId id : selection_)
		if (const Ent *e = world.get(id); e && e->owner == me && e->kind == Kind::Building && e->rally.act != Act::Idle) {
			float x = float(e->x) / 256, y = float(e->y) / 256 + float(world.build(*e).h * kCellH), tx = float(e->rally.x * kCellW + 16), ty = float(e->rally.y * kCellH + 12);
			r_.line(x, y, tx, ty, 1.5f, rgb(0xFFE060, 150));
			r_.rect(tx, ty - 22, 2, 22, rgb(0xE0C080));
			r_.rect(tx + 2, ty - 22, 13, 9, rgb(kTeamRgb[world.players[size_t(me)].color]));
		}
	for (Mark &m : marks_) {
		float k = float(m.age / 0.45);
		r_.ring(m.x, m.y, 18 * (1 - k * 0.6f), 13 * (1 - k * 0.6f), 2, m.c.fade(1 - k));
	}

	if (world.script.arrowX >= 0) { // a seta do tutorial, em cima do lugar aonde ir
		const float x = float(world.script.arrowX * kCellW + kCellW / 2), y = float(world.script.arrowY * kCellH + kCellH / 2), up = 26 + 9 * float(std::sin(real_ * 4));
		r_.ring(x, y, 26, 19, 3, rgb(0xFFE060, 200));
		for (int pass = 0; pass < 2; pass++) {
			const float o = pass ? 0.f : 2.f;
			const Color c = pass ? rgb(0xFFE060) : rgb(0x201400, 200);
			for (float k = 0; k < 24; k++) r_.rect(x - (24 - k) * 0.8f - o, y - up - 24 + k - o, (24 - k) * 1.6f + o * 2, 1 + o * 2, c);
			r_.rect(x - 8 - o, y - up - 56 - o, 16 + o * 2, 32 + o * 2, c);
		}
	}
	// Prédio a construir
	if (mode_ == kPlace || (mode_ == kAimWall && placing_)) {
		float wx, wy;
		screenToWorld(mx_, my_, wx, wy);
		int def = rules_.build(placing_);
		if (def < 0) return;
		const BuildDef &b = rules_.builds[size_t(def)];
		int cx = int(std::floor(wx / kCellW)), cy = int(std::floor(wy / kCellH)) - b.h / 2;
		auto ghost = [&](Code code, int gx, int gy, bool turned) {
			const Code art = rules_.builds[size_t(rules_.build(code))].art;
			bool ok = world.fits(code, gx, gy, me, 0, turned);
			for (int y = 0; y < b.h; y++)
				for (int x = 0; x < b.w; x++)
					if (b.blocks(x, y, turned)) {
						int px = baseLeft(gx, b.w) + x, py = gy + y;
						bool cell = world.in(px, py) && world.ground[world.at(px, py)] == kFree && !world.building[world.at(px, py)] && world.knows(me, px, py);
						r_.rect(float(px * kCellW) + 1, float(py * kCellH) + 1, kCellW - 2, kCellH - 2, cell && ok ? rgb(0x40FF60, 70) : cell ? rgb(0xFFD040, 80) : rgb(0xFF3020, 110));
					}
			const AnimInfo &a = rules_.builds[size_t(rules_.build(code))].anims[kStand];
			if (const SpriteSheet *s = art_->sheet(sheetName(art, kStand), a.fw, a.fh)) drawBuilding(*s, a, b, gx, gy, 0, 0, world.players[size_t(me)].color, { 255, 255, 255, 170 }, turned);
		};
		if (mode_ == kAimWall)
			for (const Piece &p : wallLine(cx, cy)) ghost(p.code, p.x, p.y, false);
		else ghost(placing_, cx, cy, turned_);
	}
	if (menu_ == kSpellMenu || menu_ == kChoiceMenu) // até onde vão as magias
		if (const Ent *h = world.get(world.players[size_t(me)].hero); h && !h->hidden && std::find(selection_.begin(), selection_.end(), h->id) != selection_.end()) {
			const float r = float(world.spellRadius(*h)) + 0.5f;
			r_.ring((float(h->px) + float(h->x - h->px) * alpha) / 256, (float(h->py) + float(h->y - h->py) * alpha) / 256, r * kCellW, r * kCellH, 2, rgb(0x90B0FF, 190));
		}
}

// ---------------------------------------------------------------- eventos da simulação

void Game::soundAt(const std::string &name, i32 x, i32 y, float vol)
{
	float sx, sy;
	worldToScreen(float(x) / 256, float(y) / 256, sx, sy);
	float w = float(r_.width()), h = float(r_.height());
	if (sx < -w * 0.3f || sx > w * 1.3f || sy < -h * 0.3f || sy > h * 1.3f) return;
	bool off = sx < 0 || sx > w || sy < 0 || sy > h;
	a_.play(name, vol * (off ? 0.35f : 1), std::clamp((sx / w - 0.5f) * 1.2f, -0.7f, 0.7f));
}

void Game::voice(Code c, const char *kind, int variants, EntId)
{
	std::string base = c.str();
	int d = rules_.unit(c);
	if (d >= 0) base = rules_.units[size_t(d)].art.str();
	pickSeed_ = pickSeed_ * 1103515245 + 12345;
	variants = std::max(1, variants);
	int start = int(pickSeed_ >> 16) % variants;
	// raças novas podem falar três línguas: AXHXSelect1_pt.wav, _es, _en; sem a da vez, vale a inglesa
	for (const char *tail : { tr("_pt", "_en", "_es"), "", "_en" })
		for (int i = 0; i < variants; i++)
			if (a_.play(base + kind + (variants > 1 ? std::to_string((start + i) % variants + 1) : "") + tail + ".wav", 1, 0, 1)) return;
}

/// Um gatilho sem fim pode pedir o mesmo som a cada segundo, como a tempestade da Fenda, e um trovão dura dez: ele só
/// volta depois de terminar, e os compridos ainda esperam um tempo sorteado.
bool Game::hushed(const std::string &name)
{
	double &until = hushed_[upper(name)];
	if (real_ < until) return true;
	const double long_ = a_.seconds(name);
	pickSeed_ = pickSeed_ * 1103515245 + 12345;
	until = real_ + long_ * (long_ > 4 ? 1 + double(pickSeed_ >> 16 & 1023) / 1023 : 1);
	return false;
}

void Game::say(const std::string &s, Color c, i32 x, i32 y)
{
	if (!messages_.empty() && messages_.back().text == s && messages_.back().age < 3) return;
	messages_.push_back({ s, c, 0, x, y });
	if (messages_.size() > 6) messages_.erase(messages_.begin());
}

void Game::consumeEvents()
{
	for (const Event &e : world.events) {
		const bool mine = e.player == me;
		int cx = (e.x >> 8) / kCellW, cy = (e.y >> 8) / kCellH;
		bool seen = demo || world.sees(me, cx, cy);
		const Ent *ent = world.get(e.ent);
		const bool neu = s_.newEffects;
		const float x = float(e.x) / 256, y = float(e.y) / 256;
		switch (e.type) {
		case Ev::Attack:
			if (seen) {
				int u = rules_.unit(e.code);
				if (u >= 0) {
					const UnitDef &d = rules_.units[size_t(u)];
					int size = d.size == 'S' ? 0 : d.size == 'M' ? 1 : d.size == 'L' ? 2 : 3;
					std::string n = fmt("Attack%d%d.wav", std::max(0, d.damageType), size);
					if (!a_.has(n)) n = fmt("Attack%d0.wav", std::max(0, d.damageType));
					if (d.range == 0) soundAt(n, e.x, e.y, 0.5f);
				}
			}
			break;
		case Ev::Shoot:
			if (seen) {
				int u = rules_.unit(e.code), type = u >= 0 ? rules_.units[size_t(u)].damageType : 0;
				static const int bank[] = { 0, 15, 16, 18, 22, 24, 25 };
				std::string n = fmt("Missile%d.wav", bank[std::clamp(type, 0, 6)]);
				soundAt(a_.has(n) ? n : "Missile0.wav", e.x, e.y, 0.5f);
			}
			break;
		case Ev::Hit:
			if (seen && ent && ent->kind == Kind::Unit && (world.now & 1)) addFx("EDBL", e.x, e.y - (14 << 8), false, 2, int(e.x & 1), 16);
			break;
		case Ev::Crit:
			if (seen) {
				static const char *const fx[] = { "EZ19", "EZ60", "EZ61", "EX02", "EZ51", "EZ19", "EZ62" };
				static const char *const snd[] = { "PiercingCrit.wav", "IceCrit.wav", "ElectricCrit.wav", "Fire.wav", "Poison.wav", "CrushCrit.wav", "SlashCrit.wav" };
				int t = std::clamp(e.arg, 0, 6);
				if (neu) effects_.crit(t, x, y - 16);
				else addFx(fx[t], e.x, e.y - (16 << 8), false, 2, 0, 18);
				soundAt(snd[t], e.x, e.y, 0.7f);
			}
			break;
		case Ev::Death:
			if (int u = rules_.unit(e.code); u >= 0) {
				if (!seen) break;
				const UnitDef &d = rules_.units[size_t(u)];
				const AnimInfo &a = d.anims[kDie];
				if (a.present) {
					Fx f { sheetName(d.art, kDie), a.fw, a.fh, a.hotX, a.hotY, std::max(1, a.frames), 0, e.x, e.y };
					f.row = e.arg;
					f.team = e.player >= 0 && e.player < kMaxPlayers ? world.players[size_t(e.player)].color : 8;
					f.fps = 13, f.life = f.frames / f.fps + 14, f.hold = true, f.ground = true;
					fx_.push_back(f);
				}
				std::string cry = d.art.str() + "Deathblow.wav";
				soundAt(a_.has(cry) && (world.now % 3 == 0) ? cry : fmt("Death%d.wav", 1 + world.now % 13), e.x, e.y, 0.6f);
			} else if (int b = rules_.build(e.code); b >= 0) {
				if (!seen && !mine) break;
				const BuildDef &d = rules_.builds[size_t(b)];
				i32 my = e.y + ((d.h * kCellH / 2) << 8);
				if (neu) effects_.collapse(x, float(my) / 256, float(d.w * kCellW), float(d.h * kCellH), d.wall);
				else for (int i = 0; i < std::min(9, 2 + d.w * d.h / 8); i++) {
					i32 ox = ((i * 37 % 17) - 8) * d.w * 256 * 2, oy = ((i * 53 % 13) - 6) * d.h * 256 * 2;
					addFx("EX01", e.x + ox, my + oy, false, 2, 0, 9.f + float(i % 4));
				}
				AnimSet a {};
				if (decodeAni(vfs_.read("EDB2.ANI"), a)) {
					Fx f { d.wall ? "EDB0" : "EDB2", a[kStand].fw, a[kStand].fh, a[kStand].hotX, a[kStand].hotY, 1, 0, e.x, my };
					f.life = 40, f.hold = true, f.ground = true;
					fx_.push_back(f);
				}
				soundAt("Boom.wav", e.x, e.y, 1);
				if (mine) say(fmt(tr("Perdemos: %s", "Lost: %s", "Perdido: %s"), rules_.nameOf(e.code).c_str()), rgb(0xFF7A5A), e.x, e.y);
			}
			break;
		case Ev::BuildStart:
			if (mine) soundAt("Build.wav", e.x, e.y, 0.8f);
			break;
		case Ev::BuildDone:
			if (mine) {
				say(fmt(tr("Pronto: %s", "%s complete", "Listo: %s"), rules_.nameOf(e.code).c_str()), rgb(0xB8F090), e.x, e.y);
				a_.play("Clank.wav", 0.6f);
			}
			break;
		case Ev::UpgradeDone:
			if (mine) {
				say(fmt(tr("Pronto: %s", "%s complete", "Listo: %s"), rules_.nameOf(e.code).c_str()), rgb(0xB8F090), e.x, e.y);
				if (neu) effects_.circle(x, y + 40, 90, Element::Holy, 2), effects_.rise(x, y + 40, 90, Element::Holy, 40);
				else addFx("EZ12", e.x, e.y + (40 << 8));
				a_.play("GainedLevel.wav", 0.7f);
			}
			break;
		case Ev::ResearchDone:
			if (mine) {
				say(fmt(tr("Pesquisa: %s", "Researched: %s", "Investigado: %s"), rules_.nameOf(e.code).c_str()), rgb(0x9AD0FF), e.x, e.y);
				a_.play("Magic.wav", 0.6f);
			}
			break;
		case Ev::UnitReady:
			if (mine && ent) voice(e.code, "Ready", 1);
			break;
		case Ev::Converted:
			if (mine) {
				say(fmt(tr("%s é nossa", "%s is ours", "%s es nuestra"), rules_.nameOf(e.code).c_str()), rgb(0xFFE080), e.x, e.y);
				a_.play("KeepConversion.wav", 0.7f);
				if (neu) effects_.circle(x, y + 30, 70, Element::Holy), effects_.rise(x, y + 30, 60, Element::Holy, 26);
				else addFx("EZ28", e.x, e.y + (30 << 8));
			} else if (e.code == kFlag && e.player >= 0) say(fmt(tr("%s tomou uma bandeira", "%s took a flag", "%s tomó una bandera"), world.players[size_t(e.player)].name.c_str()), rgb(0xFFC060), e.x, e.y);
			break;
		case Ev::LevelUp:
			if (seen && neu) effects_.level(x, y + 4);
			else if (seen) addFx("EZ14", e.x, e.y, false, 2, 0, 16);
			if (mine && ent && ent->hero) {
				say(fmt(tr("Seu herói chegou ao nível %d", "Your hero reached level %d", "Tu héroe llegó al nivel %d"), e.arg), rgb(0xFFE080), e.x, e.y);
				a_.play("HeroLevelUp.wav", 0.8f);
			} else if (mine) soundAt("GainedLevel.wav", e.x, e.y, 0.35f);
			break;
		case Ev::Cast:
		case Ev::Fizzle: {
			if (mine && ent && ent->hero) waited_ = std::max(1, ent->spellReady - world.now);
			if (!seen || e.arg < 0 || e.arg >= kSpells) break;
			if (e.type == Ev::Fizzle) {
				if (neu) effects_.fizzle(x, y - 18);
				soundAt("Fade.wav", e.x, e.y, 0.8f);
				if (mine) say(fmt(tr("A magia falhou: %s", "The spell failed: %s", "El hechizo falló: %s"), spellName(e.arg).c_str()), rgb(0xFFC060), e.x, e.y);
				break;
			}
			const float reach = ent && ent->hero ? float(world.spellRadius(*ent)) : 8;
			if (neu) effects_.cast(e.arg, x, y, (reach + 0.5f) * kCellW);
			else addFx(spellSheet(e.arg), e.x, e.y, false, 2, 0, 14);
			soundAt(spellSound(e.arg), e.x, e.y, 0.9f);
			if (mine && ent && ent->hero) {
				voice(world.codeOf(*ent), "Spell", 3);
				if (e.arg == spIncrease) say(fmt(tr("Mais forte por um tempo: %s", "Stronger for a while: %s", "Más fuerte por un tiempo: %s"), gameName(names_.schools[size_t(world.players[size_t(me)].boon)]).c_str()), rgb(0x9AD0FF), e.x, e.y);
			}
			break;
		}
		case Ev::Struck:
			if (!seen || e.arg < 0 || e.arg >= kSpells) break;
			if (neu) effects_.touch(e.arg, x, y);
			else if (strchr("AC", World::spellKind(e.arg))) addFx(spellSheet(e.arg), e.x, e.y, false, 2, 0, 14);
			break;
		case Ev::Vanish:
			if (seen && neu) effects_.vanish(x, y);
			else if (seen) addFx("EZ66", e.x, e.y, true, 2, 0, 14);
			break;
		case Ev::Summon:
			if (seen && neu) effects_.circle(x, y + 4, 30, Element::Electric, 1.2f), effects_.rise(x, y, 20, Element::Electric, 9);
			else if (seen) addFx("EZ66", e.x, e.y, true, 2, 0, 14);
			break;
		case Ev::UnderAttack:
			if (mine) {
				say(tr("Estamos sob ataque!", "We are under attack!", "¡Nos atacan!"), rgb(0xFF7A5A), e.x, e.y);
				alarmX_ = e.x, alarmY_ = e.y;
				float sx, sy;
				worldToScreen(float(e.x) / 256, float(e.y) / 256, sx, sy);
				if (sx < 0 || sy < 0 || sx > float(r_.width()) || sy > float(r_.height())) a_.play("ambush.wav", 0.6f);
			}
			break;
		case Ev::NoResources:
			if (mine) say(tr("Recursos insuficientes", "Not enough resources", "Recursos insuficientes"), rgb(0xFFC060)), a_.play("Error.wav", 0.6f);
			break;
		case Ev::NoArmy:
			if (mine) say(tr("Limite do exército atingido: melhore o castelo ou construa mais", "Army limit reached: upgrade your keep or build more", "Límite del ejército alcanzado: mejora el castillo o construye más"), rgb(0xFFC060));
			break;
		case Ev::NoRoom:
			if (mine) say(tr("Não há espaço para construir ali", "No room to build there", "No hay espacio para construir ahí"), rgb(0xFFC060)), a_.play("Error.wav", 0.6f);
			break;
		case Ev::CantReach:
			if (mine) say(tr("Não dá para chegar lá", "Can't get there", "No se puede llegar"), rgb(0xFFC060));
			break;
		case Ev::Repair:
			if (seen) soundAt("Clank.wav", e.x, e.y, 0.35f);
			break;
		case Ev::Win:
			if (mine && !resultShown_ && !ending_) ending_ = 1;
			break;
		case Ev::Lose:
			if (mine && !resultShown_ && !ending_) ending_ = 2;
			else if (!mine && e.player >= 0) say(fmt(tr("%s foi derrotado", "%s has been defeated", "%s ha sido derrotado"), world.players[size_t(e.player)].name.c_str()), rgb(0xFFE080));
			break;
		case Ev::Scene: tell(world.script.triggers[size_t(e.arg / 4)].effects[size_t(e.arg % 4)], e.player); break;
		case Ev::Sound: {
			const MapTrigger &t = world.script.triggers[size_t(e.arg / 4)];
			std::string n = t.effects[size_t(e.arg % 4)].text;
			n = n.substr(n.find_last_of("\\/") + 1);
			if (n == "QuickFanfare") n = "HeroLevelUp.wav"; // o tutorial cita um som que não veio no jogo
			if (!a_.has(n) && lower(n).rfind("lightning", 0) == 0) n = "LightningH1.wav";
			if (t.repeat == 1) a_.play(n, 0.9f);
			else if (!hushed(n)) a_.play(n, 0.5f);
			break;
		}
		case Ev::Impact:
			if (Element el; seen && neu) {
				if (magicShot(e.code, e.arg & 15, el)) {
					if (e.arg & 16) effects_.explode(x, y + 6, 30, el);
					else effects_.impact(x, y, e.code.str()[2] == 'F' ? 20.f : 12.f, el);
				} else if (e.code.str().substr(0, 3) == "EMC") effects_.impact(x, y + 6, 15, Element::Dust);
			}
			break;
		case Ev::Blast: {
			static const char *const fx[] = { "EX02", "EZ60", "EZ61" };
			static const char *const snd[] = { "Boom.wav", "IceCrit.wav", "LightningM1.wav" };
			const int k = e.arg & 3;
			const bool again = e.arg & 4; // de um gatilho sem fim: o raio cai sempre, o estrondo e o clarão só de vez em quando
			float sx, sy;
			worldToScreen(x, y, sx, sy);
			const bool here = sx > 0 && sy > 0 && sx < float(r_.width()) && sy < float(r_.height()), loud = !again || !hushed(snd[k]);
			if (k == 2 && seen && loud && (here || !again)) flash_ = 0.3;
			for (int i = 0; i < 4; i++) {
				const int ox = i * 53 % 70 - 35, oy = i * 37 % 50 - 25;
				if (!neu) addFx(fx[k], e.x + (ox << 8), e.y + (oy << 8), false, 2, 0, float(11 + i * 2));
				else if (k == 2) effects_.strike(x + float(ox), y + float(oy), 40, float(i) * 0.12f);
				else effects_.explode(x + float(ox), y + float(oy), 48, k ? Element::Ice : Element::Fire, float(i) * 0.12f, i == 0);
			}
			if (loud) soundAt(snd[k], e.x, e.y, again && k == 2 ? 0.6f : 1);
			break;
		}
		case Ev::Quest:
			if (mine && !demo) questNews(e);
			break;
		case Ev::Shop:
			if (mine && !demo) panel_ = kShop, slot_ = -1, setMode(kNormal), a_.play("merchant.wav", 0.7f);
			break;
		case Ev::Found:
			if (mine) {
				const ItemDef *d = rules_.loot.item(e.arg);
				say(fmt(tr("O herói pegou: %s", "The hero got: %s", "El héroe obtuvo: %s"), d ? d->name.c_str() : e.arg == -1 - kHealing ? tr("poção de cura", "healing potion", "poción de curación") : tr("poção de mana", "mana potion", "poción de maná")), rgb(0xFFE080), e.x, e.y);
				if (neu) effects_.rise(x, y, 26, Element::Holy, 12);
				a_.play("Sparkles.wav", 0.6f);
			}
			break;
		case Ev::Drink:
			if (seen && neu) effects_.rise(x, y + 4, 24, e.arg == kHealing ? Element::Holy : Element::Electric, 18);
			if (mine) a_.play("DwarvenBrew.wav", 0.7f);
			break;
		case Ev::Bag:
			if (mine) say(tr("A mochila está cheia", "The bag is full", "La mochila está llena"), rgb(0xFFC060)), a_.play("Error.wav", 0.5f);
			break;
		case Ev::Gift:
			if (mine) say(fmt(tr("Um aliado mandou %d de um recurso", "An ally sent %d of a resource", "Un aliado envió %d de un recurso"), e.arg), rgb(0xB8F090));
			else if (e.player >= 0 && e.player < kMaxPlayers && world.allied(me, e.player)) say(fmt(tr("%d mandados para %s", "%d sent to %s", "%d enviados a %s"), e.arg, world.players[size_t(e.player)].name.c_str()), rgb(0xB8F090));
			break;
		default: break;
		}
	}
}
