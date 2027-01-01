#include "game/art.h"

#include <cmath>

const u32 kTeamRgb[kTeamColors] = { 0xE02828, 0x2C5CFF, 0x22C43A, 0xB040E8, 0xFF8C1A, 0xF2D82E, 0xE8E8E8, 0x18C8C8, 0x9A8C78 };

namespace {
u32 rgb565(u16 v)
{
	u32 r = v >> 11 & 31, g = v >> 5 & 63, b = v & 31;
	return (r << 3 | r >> 2) | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2) << 16 | 0xFF000000u;
}
/// Nas folhas dos mods (PNG), o verde puro marca o que leva a cor do time.
bool isTeam(u32 c) { return (c & 0xFF) < 12 && (c >> 16 & 0xFF) < 12 && (c >> 8 & 0xFF) >= 24; }
/// Nas folhas do jogo são as cores 224 a 239 da paleta: uma rampa de verde, de azul puro ou de vermelho puro.
constexpr size_t kTeamFirst = 224, kTeamLast = 239;
bool isTeamSlot(size_t i, u32 c)
{
	int r = int(c & 0xFF), g = int(c >> 8 & 0xFF), b = int(c >> 16 & 0xFF);
	if (i < kTeamFirst || i > kTeamLast) return false;
	return (g > r + 20 && g > b + 20) || (b > 20 && r * 4 < b && g * 4 < b) || (r > 20 && g * 4 < r && b * 4 < r);
}
u32 teamColor(u32 c, int team)
{
	u32 g = std::max({ c & 0xFF, c >> 8 & 0xFF, c >> 16 & 0xFF }), t = kTeamRgb[team], out = c & 0xFF000000u;
	for (int i = 0; i < 3; i++) {
		int v = int(t >> (16 - i * 8) & 0xFF) * int(g) / 235;
		if (g > 200) v += int(g - 200) / 2; // o brilho puxa para o branco
		out |= u32(std::min(255, v)) << (i * 8);
	}
	return out;
}
/// Paletas de pedra e de gelo a partir da normal.
u32 stateColor(u32 c, int state)
{
	const u32 a = c & 0xFF000000u;
	const int r = int(c & 255), g = int(c >> 8 & 255), b = int(c >> 16 & 255), l = (r * 77 + g * 150 + b * 29) >> 8;
	if (state == 1) return a | u32(l * 92 / 100) | u32(l * 90 / 100) << 8 | u32(l * 86 / 100) << 16;
	return a | u32((r + l * 2) / 5) | u32(std::min(255, (g + l * 2) / 4 + 45)) << 8 | u32(std::min(255, (b + l * 3) / 4 + 90)) << 16;
}
} // namespace

Art::Art(const Vfs &v, Renderer &r) : vfs(v), r_(r)
{
	int n = std::clamp(int(std::thread::hardware_concurrency()) - 2, 1, 4);
	for (int i = 0; i < n; i++) threads_.emplace_back([this] { work(); });
}

Art::~Art()
{
	{
		std::lock_guard g(lock_);
		stop_ = true;
	}
	wake_.notify_all();
	for (auto &t : threads_) t.join();
}

void Art::work()
{
	for (;;) {
		Job j;
		{
			std::unique_lock g(lock_);
			wake_.wait(g, [&] { return stop_ || !jobs_.empty(); });
			if (stop_) return;
			j = jobs_.front();
			jobs_.pop_front();
		}
		auto s = build(vfs, j);
		std::lock_guard g(lock_);
		done_.emplace_back(j.name, std::move(s));
	}
}

std::unique_ptr<SpriteSheet> Art::build(const Vfs &vfs, const Job &j)
{
	auto s = std::make_unique<SpriteSheet>();
	for (auto &a : s->row) a.fill(-1);
	if (j.anim) {
		const PackAnim &p = *j.anim;
		if (!decodePack(*j.art, p, s->pixels)) {
			s->failed = true;
			return s;
		}
		s->scale = j.art->scale, s->rgba = p.id == kIcon, s->team = !s->rgba;
		s->cols = p.cols, s->rows = p.rows, s->fw = p.fw, s->fh = p.fh, s->tw = p.tw, s->th = p.th;
		s->hotX = p.hotX, s->hotY = p.hotY, s->baseX = p.base.hotX, s->baseY = p.base.hotY, s->baseCols = p.base.frames;
		for (int i = 0; i < p.cols * p.rows; i++) {
			const u8 *f = p.frames + i * 12;
			s->frames.push_back({ rds16(f), rds16(f + 2), rds16(f + 4), rds16(f + 6), rds16(f + 8), rds16(f + 10) });
		}
		for (size_t i = 0; i < 256; i++) {
			const u32 c = rd32(j.art->pal + i * 4);
			for (size_t k = 0; k < 3; k++) s->pal[k][i] = k && c >> 24 == 255 ? stateColor(c, int(k)) : c;
		}
		return s;
	}
	Sheet raw;
	Image img;
	const bool icon = j.name.size() == 5 && j.name[4] == 'I', owned = !icon && (j.name[0] == 'A' || j.name[0] == 'B') && j.name != "BPRB"; // o arco-íris não tem dono
	int w = 0, h = 0;
	if (vfs.has(j.name + ".PNG")) {
		img = decodeImage(vfs.read(j.name + ".PNG"));
		w = img.w, h = img.h;
		s->rgba = true;
	} else if (decodeRle(vfs.read(j.name + ".RLE"), raw)) {
		if (icon) trimFringe(raw);
		w = raw.w, h = raw.h;
	}
	if (!w || !h) {
		s->failed = true;
		return s;
	}
	const int fw = j.fw > 0 ? std::min(j.fw, w) : w, fh = j.fh > 0 ? std::min(j.fh, h) : h;
	s->fw = fw, s->fh = fh, s->cols = std::max(1, w / fw), s->rows = std::max(1, h / fh);
	const size_t bpp = s->rgba ? 4 : 1;
	const u8 *src = s->rgba ? img.rgba.data() : raw.pix.data();
	auto clear = [&](int x, int y) { return s->rgba ? src[(size_t(y) * size_t(w) + size_t(x)) * 4 + 3] == 0 : src[size_t(y) * size_t(w) + size_t(x)] == kPixClear; };
	// Recorta o vazio de cada quadro e arruma os quadros em prateleiras.
	struct Cut {
		int sx, sy, w, h;
	};
	std::vector<Cut> cuts;
	size_t area = 0;
	int widest = 1;
	for (int r = 0; r < s->rows; r++)
		for (int c = 0; c < s->cols; c++) {
			int x0 = fw, y0 = fh, x1 = -1, y1 = -1;
			for (int y = 0; y < fh; y++)
				for (int x = 0; x < fw; x++)
					if (!clear(c * fw + x, r * fh + y)) x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
			FrameRect f;
			if (x1 >= 0) f.w = i16(x1 - x0 + 1), f.h = i16(y1 - y0 + 1), f.ox = i16(x0), f.oy = i16(y0);
			s->frames.push_back(f);
			cuts.push_back({ c * fw + (x1 >= 0 ? x0 : 0), r * fh + (x1 >= 0 ? y0 : 0), f.w, f.h });
			area += size_t(f.w + 1) * size_t(f.h + 1);
			widest = std::max(widest, int(f.w) + 1);
		}
	int tw = 64;
	while (tw < widest || size_t(tw) * size_t(tw) < area) tw *= 2;
	tw = std::min(tw, std::max(widest, 4096));
	std::vector<size_t> order(cuts.size());
	for (size_t i = 0; i < order.size(); i++) order[i] = i;
	std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return cuts[a].h != cuts[b].h ? cuts[a].h > cuts[b].h : a < b; });
	int x = 0, y = 0, shelf = 0;
	for (size_t i : order) {
		if (!cuts[i].w) continue;
		if (x + cuts[i].w > tw) x = 0, y += shelf + 1, shelf = 0;
		s->frames[i].x = i16(x), s->frames[i].y = i16(y);
		x += cuts[i].w + 1;
		shelf = std::max(shelf, cuts[i].h);
	}
	int th = std::max(1, y + shelf);
	s->tw = tw, s->th = th;
	s->pixels.assign(size_t(tw) * size_t(th) * bpp, s->rgba ? 0 : kPixClear);
	for (size_t i = 0; i < cuts.size(); i++)
		for (int k = 0; k < cuts[i].h; k++)
			memcpy(&s->pixels[(size_t(s->frames[i].y + k) * size_t(tw) + size_t(s->frames[i].x)) * bpp], src + (size_t(cuts[i].sy + k) * size_t(w) + size_t(cuts[i].sx)) * bpp, size_t(cuts[i].w) * bpp);
	if (!s->rgba) {
		static const int from[3] = { 0, 6, 7 };
		for (int p = 0; p < 3; p++) {
			for (int i = 0; i < 256; i++) {
				s->pal[size_t(p)][size_t(i)] = rgb565(raw.pal[size_t(from[p])][size_t(i)]);
				if (p == 0 && owned && isTeamSlot(size_t(i), s->pal[0][size_t(i)])) s->team = true;
			}
			for (size_t i = 0; i < 256; i++)
				if (raw.veil[i]) s->pal[size_t(p)][i] = raw.veil[i];
			s->pal[size_t(p)][kPixClear] = 0;
		}
	}
	return s;
}

Image Art::strip(const Vfs &vfs, Code c, const AnimSet &anims, bool remade)
{
	constexpr int kSteps = 8, kDirs = 8, kTall = 128;
	Image out;
	const Anim id = anims[kWalk].present ? kWalk : kStand;
	const AnimInfo &a = anims[id];
	Job j { upper(sheetName(c, id)), a.fw, a.fh };
	if (remade) {
		if (!(j.art = packArt(c)) || !(j.anim = j.art->find(id))) return out;
	} else if (!vfs.has(j.name + ".RLE")) return out;
	const std::unique_ptr<SpriteSheet> s = build(vfs, j);
	if (s->failed || s->rgba) return out;
	const int hotX = s->scale > 0 ? s->hotX : a.hotX, hotY = s->scale > 0 ? s->hotY : a.hotY;
	auto frame = [&](int dir, int step) -> const FrameRect & { return s->frames[size_t(dir % s->rows * s->cols + step * s->cols / kSteps)]; };
	int side = 1, up = 1, down = 1;
	for (int d = 0; d < kDirs; d++)
		for (int k = 0; k < kSteps; k++) {
			const FrameRect &f = frame(d, k);
			side = std::max({ side, hotX - f.ox, f.ox + f.w - hotX }), up = std::max(up, hotY - f.oy), down = std::max(down, f.oy + f.h - hotY);
		}
	const int tall = std::max((up * 100 + 84) / 85, (down * 100 + 14) / 15), foot = tall * 85 / 100, shrink = std::max(1, (tall + kTall / 2) / kTall);
	const int cw = (side * 2 + shrink - 1) / shrink, ch = (tall + shrink - 1) / shrink;
	out.w = cw * kSteps, out.h = ch * kDirs;
	std::vector<u32> sum(size_t(out.w) * size_t(out.h) * 4);
	for (int d = 0; d < kDirs; d++)
		for (int k = 0; k < kSteps; k++) {
			const FrameRect &f = frame(d, k);
			for (int y = 0; y < f.h; y++)
				for (int x = 0; x < f.w; x++) {
					const u8 v = s->pixels[size_t(f.y + y) * size_t(s->tw) + size_t(f.x + x)];
					u32 p = s->pal[0][v];
					if (v == kPixClear || !(p >> 24)) continue;
					if (s->team && isTeamSlot(v, p)) p = teamColor(p, 0);
					const int px = (side + f.ox + x - hotX) / shrink, py = (foot + f.oy + y - hotY) / shrink;
					if (px < 0 || py < 0 || px >= cw || py >= ch) continue;
					u32 *q = &sum[(size_t(d * ch + py) * size_t(out.w) + size_t(k * cw + px)) * 4];
					const u32 al = p >> 24;
					q[0] += (p & 255) * al, q[1] += (p >> 8 & 255) * al, q[2] += (p >> 16 & 255) * al, q[3] += al;
				}
		}
	out.rgba.assign(sum.size(), 0);
	for (size_t i = 0; i < sum.size(); i += 4)
		if (const u32 al = sum[i + 3]) {
			for (size_t n = 0; n < 3; n++) out.rgba[i + n] = u8(std::min(255u, sum[i + n] / al));
			out.rgba[i + 3] = u8(std::min(255u, al / u32(shrink * shrink)));
		}
	return out;
}

void Art::upload(SpriteSheet &s)
{
	if (s.failed || s.tex || s.pixels.empty()) return;
	if (!s.rgba) {
		s.tex = r_.texture(s.tw, s.th, Renderer::R8, s.pixels.data(), false, false);
		if (!s.tex) s.failed = true;
		s.pixels = {};
	} else if (s.scale > 0) { // retrato recriado
		s.tex = r_.texture(s.tw, s.th, Renderer::RGBA8, s.pixels.data(), true, false);
		if (!s.tex) s.failed = true;
		s.pixels = {};
	} else s.tex = -1; // sobe por time, quando for desenhada
}

const SpriteSheet *Art::sheet(const std::string &nameIn, int fw, int fh, bool wait)
{
	std::string name = upper(nameIn);
	Job job { name, fw, fh };
	const bool found = name.size() >= 4 && (vfs.has(name + ".RLE") || vfs.has(name + ".PNG"));
	if (name.size() >= 4 && name.size() <= 5 && (remade || !found))
		if ((job.art = packArt(Code(std::string_view(name).substr(0, 4)))))
			for (int a = 0; a < kAnims && !job.anim; a++)
				if (sheetName(Code(std::string_view(name).substr(0, 4)), Anim(a)) == name) job.anim = job.art->find(Anim(a));
	if (job.anim) name = job.name = "*" + name;
	{
		std::lock_guard g(lock_);
		for (auto &[n, s] : done_) {
			upload(*s);
			sheets_[n] = std::move(s);
		}
		done_.clear();
	}
	auto it = sheets_.find(name);
	if (it != sheets_.end()) return it->second->failed ? nullptr : it->second.get();
	bool &asked = asked_[name];
	if (!found && !job.anim) return nullptr;
	if (wait) {
		auto s = build(vfs, job);
		upload(*s);
		asked = true;
		return (sheets_[name] = std::move(s))->failed ? nullptr : sheets_[name].get();
	}
	if (!asked) {
		asked = true;
		{
			std::lock_guard g(lock_);
			jobs_.push_back(job);
		}
		wake_.notify_one();
	}
	return nullptr;
}

Anim Art::pose(Code c, Anim a) const
{
	const PackArt *p = remade ? packArt(c) : nullptr;
	if (!p || p->find(a)) return a;
	return a == kConvert && p->find(kSpell) ? kSpell : kStand;
}

size_t Art::pending()
{
	std::lock_guard g(lock_);
	return jobs_.size();
}

void Art::draw(const SpriteSheet &cs, int col, int row, float x, float y, int team, Color c, int mode, int state, bool turned)
{
	SpriteSheet &s = const_cast<SpriteSheet &>(cs);
	col = std::clamp(col, 0, s.cols - 1), row = std::clamp(row, 0, s.rows - 1);
	const FrameRect &f = s.frames[size_t(row * s.cols + col)];
	if (!f.w) return;
	team = std::clamp(team, 0, kTeamColors - 1);
	const float k = s.scale > 0 ? 1 / s.scale : 1.f;
	if (s.scale > 0) x += float(s.baseX) - float(s.hotX) * k, y += float(s.baseY) - float(s.hotY) * k;
	x += k * (turned ? float(s.fw - f.ox - f.w) : float(f.ox)), y += k * float(f.oy);
	const float left = turned ? float(f.x + f.w) : float(f.x), right = turned ? float(f.x) : float(f.x + f.w);
	if (s.rgba) {
		TexId &t = s.tinted[size_t(team)];
		if (!t) {
			Bytes px = s.pixels;
			for (size_t i = 0; i + 3 < px.size(); i += 4) {
				u32 v;
				memcpy(&v, &px[i], 4);
				if (isTeam(v)) v = teamColor(v, team), memcpy(&px[i], &v, 4);
			}
			t = r_.texture(s.tw, s.th, Renderer::RGBA8, px.data(), false, false);
		}
		r_.image(t, x, y, f.w, f.h, c, left / float(s.tw), float(f.y) / float(s.th), right / float(s.tw), float(f.y + f.h) / float(s.th));
		return;
	}
	i16 &r = s.row[size_t(s.team ? team : 0)][size_t(state)];
	if (r < 0) {
		std::array<u32, 256> p = s.pal[size_t(state)];
		if (s.team)
			for (size_t i = kTeamFirst; i <= kTeamLast; i++)
				if (isTeamSlot(i, s.pal[0][i])) p[i] = teamColor(p[i], team);
		r = i16(r_.paletteRow(p.data()));
	}
	r_.quad(s.tex, x, y, float(f.w) * k, float(f.h) * k, left, f.y, right, f.y + f.h, c, s.scale > 0 && mode == 2 ? Renderer::kDetail : mode, r);
}

bool Art::portrait(Code c, float x, float y, float size, int team, Color tint)
{
	// Guarda só a parte de cima da folha: o retrato grande.
	std::string name = c.str() + "I";
	int side = c[0] == 'B' ? 140 : 144;
	const SpriteSheet *s = sheet(name, side, side);
	if (!s) return false;
	const FrameRect &f = s->frames[0];
	if (!f.w) return false;
	float k = size / float(side);
	SpriteSheet &m = const_cast<SpriteSheet &>(*s);
	if (s->scale > 0) {
		r_.image(s->tex, x, y, size, size, tint);
		return true;
	}
	if (s->rgba) {
		draw(*s, 0, 0, x, y, team, tint);
		return true;
	}
	i16 &r = m.row[0][0];
	if (r < 0) r = i16(r_.paletteRow(s->pal[0].data()));
	r_.quad(s->tex, x + f.ox * k, y + f.oy * k, f.w * k, f.h * k, f.x, f.y, f.x + f.w, f.y + f.h, tint, 5, r);
	return true;
}

void Art::small(const SpriteSheet &s, float x, float y, float w, float h, int team, Color tint, size_t frame)
{
	const FrameRect &f = s.frames[std::min(frame, s.frames.size() - 1)];
	if (!f.w || !f.h) return;
	const float k = std::min({ w / float(f.w), h / float(f.h), 1.6f }), fw = float(f.w) * k, fh = float(f.h) * k;
	x += (w - fw) / 2, y += (h - fh) / 2;
	if (s.rgba || s.scale > 0) {
		draw(s, 0, 0, x, y, team, tint);
		return;
	}
	draw(s, 0, 0, -1e6f, -1e6f, team); // a primeira vez prepara a paleta do time
	r_.quad(s.tex, x, y, fw, fh, f.x, f.y, f.x + f.w, f.y + f.h, tint, 5, s.row[size_t(s.team ? std::clamp(team, 0, kTeamColors - 1) : 0)][0]);
}

// Na folha IMAP do original as quatro primeiras linhas são carroças de recursos, que nenhum mapa usa; a quinta é o baú.
namespace {
constexpr int kChestRow = 4, kChestW = 75, kChestH = 60, kChestX = 44, kChestY = 40;
// O baú recriado, em pixels do mapa: o quadro e o pé dele.
constexpr float kBoxW = 104, kBoxH = 88, kBoxX = 58, kBoxY = 60;
const char *chestFile(bool open) { return open ? "ChestOpen.png" : "Chest.png"; }
} // namespace

void Art::chest(float x, float y, bool open, Color tint)
{
	if (const Pic p = remade ? picture(chestFile(open), true, false) : Pic {}; p.tex) return r_.image(p.tex, x - kBoxX, y - kBoxY, kBoxW, kBoxH, tint);
	if (const SpriteSheet *s = sheet("IMAP", kChestW, kChestH)) draw(*s, open, kChestRow, x - kChestX, y - kChestY, 8, tint);
}

void Art::chestIn(float x, float y, float w, float h, bool open, Color tint)
{
	if (const Pic p = remade ? picture(chestFile(open), true, false) : Pic {}; p.tex) {
		const float k = std::min(w / kBoxW, h / kBoxH) * (open ? 1.05f : 1.4f); // fechado, sobra muito em volta
		return r_.image(p.tex, x + w / 2 - (kBoxX - 4) * k, y + h * 0.5f - (open ? 44 : 50) * k, kBoxW * k, kBoxH * k, tint);
	}
	if (const SpriteSheet *s = sheet("IMAP", kChestW, kChestH)) small(*s, x, y, w, h, 8, tint, size_t(kChestRow * s->cols + open));
}

Art::Pic Art::picture(const std::string &name, bool lasting, bool key)
{
	auto it = pics_.find(upper(name));
	if (it != pics_.end()) return it->second;
	Image im = decodeImage(vfs.read(name), key);
	Pic p;
	if (im) p = { r_.texture(im.w, im.h, Renderer::RGBA8, im.rgba.data(), true, lasting), im.w, im.h };
	return pics_[upper(name)] = p;
}

Art::Pic Art::face(int n)
{
	if (const std::string own = fmt("Portrait%02d.jpg", n); faces && vfs.has(own))
		if (const Pic p = picture(own, true, false); p.tex) return p;
	return picture(fmt("Portrait%02d.bmp", n), true, false);
}

// Os ícones dos recursos são desenhados aqui, com polígonos: os do jogo são miniaturas das minas.
TexId Art::resourceIcon(int res)
{
	TexId &t = res_[size_t(res & 3)];
	if (t) return t;
	using P = std::pair<float, float>;
	struct Poly {
		u32 color;
		std::vector<P> pts;
	};
	std::vector<Poly> polys;
	auto oval = [&](float cx, float cy, float rx, float ry, u32 c) {
		Poly p { c, {} };
		for (int i = 0; i < 40; i++) p.pts.emplace_back(cx + rx * std::cos(float(i) * 0.15708f), cy + ry * std::sin(float(i) * 0.15708f));
		polys.push_back(p);
	};
	if (res == 0) { // moedas de ouro
		const float at[][2] = { { 0.36f, 0.74f }, { 0.36f, 0.62f }, { 0.36f, 0.50f }, { 0.66f, 0.78f }, { 0.66f, 0.66f }, { 0.52f, 0.36f } };
		for (auto &c : at) {
			oval(c[0], c[1] + 0.045f, 0.255f, 0.125f, 0x8A5A10), oval(c[0], c[1], 0.255f, 0.125f, 0xE8B030);
			oval(c[0], c[1] - 0.006f, 0.20f, 0.09f, 0xC88A1C), oval(c[0] - 0.01f, c[1] - 0.016f, 0.185f, 0.08f, 0xFFD860);
		}
	} else if (res == 1) { // lingotes
		auto bar = [&](float x, float y) {
			polys.push_back({ 0xD6E0EA, { { x + 0.10f, y }, { x + 0.46f, y }, { x + 0.40f, y + 0.12f }, { x + 0.04f, y + 0.12f } } });
			polys.push_back({ 0x8FA2B4, { { x + 0.04f, y + 0.12f }, { x + 0.40f, y + 0.12f }, { x + 0.44f, y + 0.30f }, { x, y + 0.30f } } });
			polys.push_back({ 0x5C6E80, { { x + 0.46f, y }, { x + 0.54f, y + 0.18f }, { x + 0.44f, y + 0.30f }, { x + 0.40f, y + 0.12f } } });
		};
		bar(0.02f, 0.52f), bar(0.45f, 0.52f), bar(0.23f, 0.22f);
	} else if (res == 2) { // cristal
		auto gem = [&](float x, float y, float w, float h) {
			polys.push_back({ 0x9CF0FF, { { x, y }, { x - w * 0.5f, y + h * 0.3f }, { x - w * 0.12f, y + h * 0.36f } } });
			polys.push_back({ 0x5CCBF0, { { x, y }, { x - w * 0.12f, y + h * 0.36f }, { x + w * 0.5f, y + h * 0.28f } } });
			polys.push_back({ 0x3FA4DC, { { x - w * 0.5f, y + h * 0.3f }, { x - w * 0.12f, y + h * 0.36f }, { x - w * 0.08f, y + h }, { x - w * 0.42f, y + h * 0.84f } } });
			polys.push_back({ 0x2468A8, { { x - w * 0.12f, y + h * 0.36f }, { x + w * 0.5f, y + h * 0.28f }, { x + w * 0.4f, y + h * 0.82f }, { x - w * 0.08f, y + h } } });
		};
		gem(0.24f, 0.38f, 0.34f, 0.50f), gem(0.78f, 0.34f, 0.34f, 0.54f), gem(0.52f, 0.08f, 0.46f, 0.84f);
	} else { // pedra
		auto rock = [&](float x, float y, float k) {
			polys.push_back({ 0xD8D0C2, { { x + 0.12f * k, y }, { x + 0.40f * k, y + 0.02f * k }, { x + 0.52f * k, y + 0.16f * k }, { x + 0.24f * k, y + 0.20f * k }, { x, y + 0.14f * k } } });
			polys.push_back({ 0xA59C8C, { { x, y + 0.14f * k }, { x + 0.24f * k, y + 0.20f * k }, { x + 0.26f * k, y + 0.46f * k }, { x + 0.02f * k, y + 0.38f * k } } });
			polys.push_back({ 0x736B5E, { { x + 0.24f * k, y + 0.20f * k }, { x + 0.52f * k, y + 0.16f * k }, { x + 0.52f * k, y + 0.38f * k }, { x + 0.26f * k, y + 0.46f * k } } });
		};
		rock(0.04f, 0.46f, 0.92f), rock(0.48f, 0.48f, 0.94f), rock(0.25f, 0.14f, 0.96f);
	}
	constexpr int n = 96, ss = 3;
	std::vector<u32> big(size_t(n * ss * n * ss), 0);
	for (const Poly &p : polys)
		for (int y = 0; y < n * ss; y++) {
			float fy = (float(y) + 0.5f) / float(n * ss);
			std::vector<float> hits;
			for (size_t i = 0; i < p.pts.size(); i++) {
				auto [x0, y0] = p.pts[i];
				auto [x1, y1] = p.pts[(i + 1) % p.pts.size()];
				if ((y0 <= fy) != (y1 <= fy)) hits.push_back(x0 + (x1 - x0) * (fy - y0) / (y1 - y0));
			}
			std::sort(hits.begin(), hits.end());
			for (size_t i = 0; i + 1 < hits.size(); i += 2)
				for (int x = std::max(0, int(hits[i] * n * ss)); x < std::min(n * ss, int(hits[i + 1] * n * ss)); x++) big[size_t(y * n * ss + x)] = 0xFF000000u | p.color;
		}
	Bytes px(size_t(n * n * 4));
	for (int y = 0; y < n; y++)
		for (int x = 0; x < n; x++) {
			int r = 0, g = 0, b = 0, a = 0, near = 0;
			for (int k = 0; k < ss * ss; k++) {
				u32 v = big[size_t((y * ss + k / ss) * n * ss + x * ss + k % ss)];
				if (v) r += int(v >> 16 & 255), g += int(v >> 8 & 255), b += int(v & 255), a++;
			}
			for (int dy = -3; dy <= 3; dy++) // contorno escuro
				for (int dx = -3; dx <= 3; dx++) {
					int xx = (x + dx) * ss + 1, yy = (y + dy) * ss + 1;
					if (dx * dx + dy * dy <= 10 && xx >= 0 && yy >= 0 && xx < n * ss && yy < n * ss && big[size_t(yy * n * ss + xx)]) near++;
				}
			int out = std::min(ss * ss, near) * 210 / (ss * ss), in = a * 255 / (ss * ss);
			u8 *p = &px[size_t(y * n + x) * 4];
			int alpha = std::max(in, out);
			if (!alpha) continue;
			auto mix = [&](int c) { return u8(((a ? c / a : 0) * in + 18 * (alpha - in)) / alpha); };
			p[0] = mix(r), p[1] = mix(g), p[2] = mix(b), p[3] = u8(alpha);
		}
	return t = r_.texture(n, n, Renderer::RGBA8, px.data(), true, false);
}
