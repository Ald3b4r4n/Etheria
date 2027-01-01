#include "data/scenario.h"

namespace {
constexpr size_t kTriggerSize = 1196, kEffectSize = 284, kTriggers = 128; // bloco EVSH
template <class F> bool chunks(const Bytes &d, F f)
{
	size_t p = 0;
	while (p + 8 <= d.size()) {
		size_t n = rd32(&d[p + 4]);
		if (n < 8 || p + n > d.size()) return false;
		f(std::string_view(reinterpret_cast<const char *>(&d[p]), 4), &d[p] + 8, n - 8);
		p += n;
	}
	return p == d.size();
}

/// 128 registros; o primeiro repete os termos de vitória e fica de fora.
void readTriggers(const u8 *b, size_t n, std::vector<MapTrigger> &out)
{
	// Só valem os primeiros, tantos quantos estão marcados como em uso; o resto é sobra de edição.
	size_t used = 0;
	for (size_t i = 0; (i + 1) * kTriggerSize <= n; i++) used += b[i * kTriggerSize + 1193] == 1;
	for (size_t i = 1; i < used; i++) {
		const u8 *r = b + i * kTriggerSize;
		if (!rd32(r + 1152)) continue;
		MapTrigger t;
		t.side = rds16(r), t.cond = rds16(r + 2), t.amount = rds16(r + 4);
		t.arg = i32(rd32(r + 8)), t.code = Code(std::string_view(reinterpret_cast<const char *>(r + 8), 4));
		t.needs = rd16(r + 12), t.radius = rds16(r + 14), t.repeat = rd16(r + 1158), t.every = std::max<u16>(1, rd16(r + 1182));
		t.x = i16(rd32(r + 1184)), t.y = i16(rd32(r + 1188));
		for (size_t k = 0; k < 4; k++) {
			const u8 *e = r + 16 + k * kEffectSize;
			MapEffect &f = t.effects[k];
			f.on = rd16(e) != 0, f.who = rds16(e + 2), f.side = rds16(e + 4), f.type = rds16(e + 6), f.p1 = rds16(e + 8), f.p2 = rds16(e + 10);
			f.p3 = i32(rd32(e + 12)), f.code = Code(std::string_view(reinterpret_cast<const char *>(e + 12), 4));
			const char *s = reinterpret_cast<const char *>(e + 16);
			f.text = latin1ToUtf8(trim(std::string_view(s, strnlen(s, 260))));
			f.x = i16(rd32(e + 276)), f.y = i16(rd32(e + 280));
		}
		out.push_back(std::move(t));
	}
}

void put16(Bytes &b, size_t at, int v) { b[at] = u8(v), b[at + 1] = u8(v >> 8); }
void put32(Bytes &b, size_t at, i64 v)
{
	for (size_t i = 0; i < 4; i++) b[at + i] = u8(v >> (8 * i));
}
void putCode(Bytes &b, size_t at, Code c) { put32(b, at, c.v); }
void putText(Bytes &b, size_t at, size_t room, const std::string &s)
{
	const std::string all = utf8ToLatin1(s);
	const auto t = trim(trim(all).substr(0, room - 1)); // quem lê também tira os espaços das pontas
	for (size_t i = 0; i < t.size(); i++) b[at + i] = u8(t[i]);
}
void putChunk(Bytes &out, const char *tag, const Bytes &body)
{
	const size_t at = out.size();
	out.resize(at + 8);
	memcpy(&out[at], tag, 4);
	put32(out, at + 4, i64(body.size() + 8));
	out.insert(out.end(), body.begin(), body.end());
}
} // namespace

const Pieces::Ground &Pieces::ground(Code c)
{
	auto [it, fresh] = grounds_.try_emplace(c);
	if (fresh) {
		it->second.ter = vfs.read(c.str() + ".TER");
		const Bytes bmp = vfs.read(c.str() + ".BMP");
		it->second.large = bmp.size() > 26 && rd32(&bmp[18]) > u32(kTileW);
	}
	return it->second;
}

const Bytes &Pieces::feature(Code c)
{
	auto [it, fresh] = features_.try_emplace(c);
	if (fresh) it->second = vfs.read(c.str() + ".FEA");
	return it->second;
}

int Pieces::kind(const MapTile &t, int x, int y)
{
	const Ground &g = ground(t.code);
	const size_t at = 4 + size_t(((x + (g.large ? t.qx * 10 : 0)) * 20 + y + (g.large ? t.qy * 10 : 0)) * 4);
	return at + 4 > g.ter.size() ? -1 : rd16(&g.ter[at]) >> 8;
}

bool loadScenarioHeader(const Bytes &d, Scenario &o)
{
	bool head = false;
	bool ok = chunks(d, [&](std::string_view tag, const u8 *b, size_t n) {
		if (tag == "SCNH" && n >= 0x4C) {
			const char *s = reinterpret_cast<const char *>(b + 0x20);
			o.name = latin1ToUtf8(trim(std::string_view(s, strnlen(s, 0x20))));
			o.players = int(rd32(b + 0x40));
			o.w = int(rd32(b + 0x44));
			o.h = int(rd32(b + 0x48));
			head = o.w > 0 && o.h > 0 && o.w <= 512 && o.h <= 512;
		} else if (tag == "SIDH") {
			for (size_t i = 0; i + 44 <= n; i += 44) {
				MapStart s;
				s.active = rd16(b + i) != 0;
				s.race = rd16(b + i + 2);
				s.team = rds16(b + i + 8), s.noHero = rd16(b + i + 10) != 0, s.resources = rds16(b + i + 12);
				s.ai = rds16(b + i + 16), s.noRetinue = rd16(b + i + 18) != 0;
				s.cx = i32(rd32(b + i + 0x14));
				s.cy = i32(rd32(b + i + 0x18));
				s.active = s.active && s.cx >= 0 && s.cy >= 0; // o lado neutro vem com -1
				o.starts.push_back(s);
			}
		} else if (tag == "SM24" && n >= 128 * 128 * 3) {
			o.minimap.resize(128 * 128 * 3);
			for (size_t i = 0; i < 128 * 128; i++)
				for (size_t c = 0; c < 3; c++) o.minimap[i * 3 + c] = b[i * 3 + 2 - c];
		}
	});
	return ok && head;
}

bool loadScenario(const Vfs &vfs, const std::string &file, Scenario &o)
{
	if (RandomMap r; RandomMap::parse(file, r)) return buildRandomMap(vfs, r, o);
	if (!readScenario(vfs, file, vfs.read(file), o)) return false;
	if (file[0] == '@') packSides(o);
	return true;
}

bool readScenario(const Vfs &vfs, const std::string &file, const Bytes &d, Scenario &o)
{
	o = {};
	o.file = file;
	if (!loadScenarioHeader(d, o)) return false;
	chunks(d, [&](std::string_view tag, const u8 *b, size_t n) {
		if (tag == "MAPH") {
			int side = 0;
			while (size_t(side + 1) * size_t(side + 1) * 16 <= n) side++;
			o.tilesW = o.tilesH = side;
			for (size_t i = 0; i < size_t(side * side); i++) {
				const u8 *p = b + i * 16;
				int q = rd16(p + 6);
				o.tiles.push_back({ Code(std::string_view(reinterpret_cast<const char *>(p), 4)), u8(q & 1), u8(q >> 1 & 1) });
			}
			return;
		}
		if (tag == "EVSH") {
			readTriggers(b, n, o.triggers);
			return;
		}
		auto *list = tag == "FTRH" ? &o.features : tag == "BLDH" ? &o.buildings : tag == "ARMH" ? &o.armies : tag == "ITMH" ? &o.chests : tag == "EFFH" ? &o.effects : nullptr;
		if (list == &o.effects && n >= 28) { // o nome do efeito ocupa os 20 primeiros bytes
			const char *s = reinterpret_cast<const char *>(b);
			list->push_back({ Code(std::string_view(s, 4)), i32(rd32(b + 20)) / kCellW, i32(rd32(b + 24)) / kCellH, kNoSide, latin1ToUtf8(std::string_view(s, strnlen(s, 20))) });
			return;
		}
		if (!list || n < 24) return;
		MapObject m;
		m.code = Code(std::string_view(reinterpret_cast<const char *>(b), 4));
		const size_t at = tag == "ARMH" ? 8 : 16; // tropas guardam a posição noutro lugar
		m.cx = i32(rd32(b + at)) / kCellW;
		m.cy = i32(rd32(b + at + 4)) / kCellH;
		m.side = tag == "BLDH" && n >= 102 ? rds16(b + 100) : tag == "ARMH" && n >= 150 ? rds16(b + 148) : kNoSide;
		list->push_back(m);
	});
	if (o.tiles.empty()) return false;
	if (file[0] == '@') { // dos jogadores, e talvez de outro aparelho: o que estiver fora do mapa não entra
		for (auto *list : { &o.features, &o.buildings, &o.armies, &o.chests, &o.effects })
			std::erase_if(*list, [&](const MapObject &m) { return m.cx < 0 || m.cy < 0 || m.cx >= o.w || m.cy >= o.h; });
		for (MapStart &s : o.starts) s.active = s.active && s.cx < o.w && s.cy < o.h;
		o.starts.resize(std::min<size_t>(o.starts.size(), 6));
	}
	Pieces p(vfs);
	buildCells(p, o);
	return true;
}

/// O que é livre, água e pedra em cada célula, a partir do terreno e das decorações.
void buildCells(Pieces &p, Scenario &o)
{
	o.cells.assign(size_t(o.w * o.h), kRock);
	for (int ty = 0; ty < o.tilesH; ty++)
		for (int tx = 0; tx < o.tilesW; tx++) {
			MapTile &t = o.tiles[size_t(ty * o.tilesW + tx)];
			const Pieces::Ground &g = p.ground(t.code);
			if (!g.large) t.qx = t.qy = 0;
			for (int y = 0; y < 10; y++)
				for (int x = 0; x < 10; x++) {
					int cx = tx * 10 + x, cy = ty * 10 + y;
					if (cx >= o.w || cy >= o.h) continue;
					size_t at = 4 + size_t(((x + t.qx * 10) * 20 + y + t.qy * 10) * 4);
					if (at + 4 > g.ter.size()) continue;
					int kind = rd16(&g.ter[at]) >> 8, pass = rd16(&g.ter[at + 2]);
					bool liquid = kind == 3 || kind == 5 || kind == 9; // água, lava e abismo
					o.cells[size_t(cy * o.w + cx)] = liquid ? kWater : pass ? kFree : kRock;
				}
		}
	for (const MapObject &m : o.features) {
		const Bytes &f = p.feature(m.code);
		if (f.size() < 0x3C) continue;
		int w = f[0x18], h = f[0x19], left = baseLeft(m.cx, w);
		for (int y = 0; y < h && y < 16; y++) {
			u16 open = rd16(&f[size_t(0x1A + y * 2)]);
			for (int x = 0; x < w && x < 16; x++) {
				int cx = left + x, cy = m.cy + y;
				if (!(open >> x & 1) && cx >= 0 && cy >= 0 && cx < o.w && cy < o.h) o.cells[size_t(cy * o.w + cx)] = kRock;
			}
		}
	}
}

bool sameMap(const Scenario &a, const Scenario &b)
{
	return a.name == b.name && a.w == b.w && a.h == b.h && a.starts == b.starts && a.tiles == b.tiles && a.features == b.features && a.buildings == b.buildings && a.armies == b.armies && a.chests == b.chests && a.effects == b.effects && a.triggers == b.triggers;
}

void packSides(Scenario &m)
{
	std::array<int, 7> now;
	now.fill(kNoSide);
	std::vector<MapStart> sides;
	for (size_t i = 0; i < m.starts.size() && i < 6; i++)
		if (m.starts[i].active) now[i] = int(sides.size()), sides.push_back(m.starts[i]);
	m.starts = std::move(sides), m.players = int(m.starts.size());
	const auto turn = [&](auto side) { return decltype(side)(side >= 0 && side < 6 ? now[size_t(side)] : side); };
	for (auto *list : { &m.buildings, &m.armies })
		for (MapObject &b : *list) b.side = b.side < 0 || b.side > kNoSide ? kNoSide : turn(b.side);
	for (MapTrigger &t : m.triggers) {
		t.side = turn(t.side);
		if (trig::argIsSide(t.cond)) t.arg = turn(t.arg);
		for (MapEffect &e : t.effects) e.side = turn(e.side);
	}
}

bool fixedSides(const Scenario &m)
{
	const auto owned = [](const MapObject &o) { return o.side >= 0 && o.side < kNoSide; };
	return !m.triggers.empty() || std::any_of(m.buildings.begin(), m.buildings.end(), owned) || std::any_of(m.armies.begin(), m.armies.end(), owned);
}

Bytes saveScenario(const Scenario &m)
{
	Bytes out, b(344);
	memcpy(b.data(), "WARLORDS 3.00", 13);
	putText(b, 0x20, 0x20, m.name);
	put32(b, 0x40, m.players), put32(b, 0x44, m.w), put32(b, 0x48, m.h);
	put16(b, 0x116, 0x100), put16(b, 0x11C, 0x100), put16(b, 0x126, 5), put16(b, 0x12C, 1), put16(b, 0x142, 0x100), put16(b, 0x144, 0x101);
	putChunk(out, "SCNH", b);
	b.assign(44 * 7, 0);
	for (size_t i = 0; i < 7; i++) {
		const MapStart s = i < m.starts.size() && i < 6 ? m.starts[i] : MapStart { false, 0, -1, -1 };
		const size_t at = i * 44;
		put16(b, at, s.active), put16(b, at + 2, s.race), put16(b, at + 8, s.team), put16(b, at + 10, s.noHero), put16(b, at + 12, s.resources);
		put16(b, at + 16, s.ai), put16(b, at + 18, s.noRetinue);
		put32(b, at + 0x14, s.active ? s.cx : -1), put32(b, at + 0x18, s.active ? s.cy : -1);
	}
	putChunk(out, "SIDH", b);
	b.assign(128 * 128 * 3, 0);
	for (size_t i = 0; i < 128 * 128 && i * 3 + 2 < m.minimap.size(); i++)
		for (size_t c = 0; c < 3; c++) b[i * 3 + 2 - c] = m.minimap[i * 3 + c];
	putChunk(out, "SM24", b);
	b.assign(m.tiles.size() * 16, 0);
	for (size_t i = 0; i < m.tiles.size(); i++) {
		const MapTile &t = m.tiles[i];
		putCode(b, i * 16, t.code), put16(b, i * 16 + 6, t.qx | t.qy << 1), put16(b, i * 16 + 8, 0x100);
	}
	putChunk(out, "MAPH", b);
	// Todos guardam a posição em pixels, no meio da célula.
	const auto spot = [&](size_t at, const MapObject &o) { put32(b, at, o.cx * kCellW + kCellW / 2), put32(b, at + 4, o.cy * kCellH + kCellH / 2); };
	for (const MapObject &o : m.features) b.assign(24, 0), putCode(b, 0, o.code), spot(16, o), putChunk(out, "FTRH", b);
	for (const MapObject &o : m.buildings) {
		b.assign(152, 0), putCode(b, 0, o.code), spot(16, o);
		put16(b, 0x1A, 1), put16(b, 0x44, 10), put16(b, 0x64, o.side), put32(b, 0x90, 0xFFFFFFFF);
		putChunk(out, "BLDH", b);
	}
	for (const MapObject &o : m.armies) {
		b.assign(152, 0), putCode(b, 0, o.code), spot(8, o);
		put16(b, 4, 6), put16(b, 0x18, 2), put16(b, 0x62, 1), put16(b, 0x64, 1), put16(b, 0x86, 1), put16(b, 0x94, o.side);
		putChunk(out, "ARMH", b);
	}
	for (const MapObject &o : m.chests) b.assign(104, 0), memcpy(b.data(), "IMAP", 4), put16(b, 8, 4), spot(16, o), putChunk(out, "ITMH", b);
	for (const MapObject &o : m.effects) {
		b.assign(28, 0);
		putText(b, 0, 20, o.name.empty() ? o.code.str() : o.name), spot(20, o);
		putChunk(out, "EFFH", b);
	}
	if (!m.triggers.empty()) {
		b.assign(kTriggers * kTriggerSize, 0);
		b[1193] = 1; // o primeiro é dos termos de vitória
		for (size_t i = 0; i + 1 < kTriggers && i < m.triggers.size(); i++) {
			const MapTrigger &t = m.triggers[i];
			const size_t r = (i + 1) * kTriggerSize;
			b[r + 1193] = 1, put32(b, r + 1152, 1);
			put16(b, r, t.side), put16(b, r + 2, t.cond), put16(b, r + 4, t.amount), put32(b, r + 8, t.arg);
			put16(b, r + 12, t.needs), put16(b, r + 14, t.radius), put16(b, r + 1158, t.repeat), put16(b, r + 1182, t.every);
			put32(b, r + 1184, t.x), put32(b, r + 1188, t.y);
			for (size_t k = 0; k < t.effects.size(); k++) {
				const MapEffect &f = t.effects[k];
				const size_t e = r + 16 + k * kEffectSize;
				put16(b, e, f.on), put16(b, e + 2, f.who), put16(b, e + 4, f.side), put16(b, e + 6, f.type), put16(b, e + 8, f.p1), put16(b, e + 10, f.p2);
				put32(b, e + 12, f.p3), putText(b, e + 16, 260, f.text), put32(b, e + 276, f.x), put32(b, e + 280, f.y);
			}
		}
		putChunk(out, "EVSH", b);
	}
	putChunk(out, "ENDX", {});
	return out;
}

namespace {
// ---------------------------------------------------------------- mapas aleatórios

/// Bloco de 3x3 quadrantes (30x30 células) com as decorações dele.
struct Chunk {
	std::array<MapTile, 9> tiles;
	std::vector<MapObject> features;
	std::array<std::array<u8, 30>, 4> edge {}; // cima, direita, baixo, esquerda: tipo do chão, +32 se bloqueia
	int open = 0;                              // células livres
	bool plain = false;                        // serve de lugar para um castelo
};
/// Quanto duas bordas vizinhas destoam.
int clash(const std::array<u8, 30> &a, const std::array<u8, 30> &b)
{
	int n = 0;
	for (size_t i = 0; i < 30; i++) n += (a[i] & 31) != (b[i] & 31) ? 3 : a[i] != b[i];
	return n;
}
const char *const *families(int terrain)
{
	static const char *const grass[] = { "grass", "clear", "clear", nullptr }, *const plains[] = { "clear", "grass", "HighGrass", nullptr }, *const high[] = { "HighGrass", "clear", nullptr };
	static const char *const desert[] = { "desert", "sand", "oasis", nullptr }, *const lava[] = { "lava", nullptr }, *const out[] = { "sand", "desert", nullptr };
	static const char *const cave[] = { "cavern", nullptr }, *const snow[] = { "snow", nullptr }, *const wet[] = { "water", "clear", nullptr }, *const jungle[] = { "Jungle", nullptr };
	static const char *const *const all[] = { grass, plains, high, desert, lava, out, cave, snow, wet, jungle };
	return all[std::clamp(terrain, 0, 9)];
}
} // namespace

std::string RandomMap::file() const
{
	return fmt("random:%d,%d,%d,%d,%d,%d,%u", size, terrain, temples, animals, resources, players, seed) + (extras ? fmt(",%d", extras) : "");
}

bool RandomMap::parse(const std::string &f, RandomMap &r)
{
	if (f.rfind("random:", 0) != 0) return false;
	auto v = split(std::string_view(f).substr(7), ",");
	if (v.size() < 7) return false;
	auto num = [&](size_t i, int lo, int hi) { return std::clamp(atoi(v[i].c_str()), lo, hi); };
	r.size = num(0, 0, 3), r.terrain = num(1, 0, 9), r.temples = num(2, 0, 4), r.animals = num(3, 0, 3), r.resources = num(4, 0, 3), r.players = num(5, 1, 6);
	r.seed = u32(strtoul(v[6].c_str(), nullptr, 10));
	r.extras = v.size() > 7 ? num(7, 0, 3) : 0;
	return true;
}

bool buildRandomMap(const Vfs &vfs, const RandomMap &r, Scenario &o)
{
	std::vector<Chunk> set;
	Pieces pieces(vfs);
	for (const char *const *fam = families(r.terrain); *fam; fam++)
		for (int i = 0; i < 90; i++) {
			Bytes d = vfs.read(std::string(*fam) + std::to_string(i) + ".GOM");
			if (d.size() < 376) continue;
			Chunk c;
			bool ok = true;
			for (int k = 0; k < 9; k++) {
				int q = rd16(&d[size_t(40 + k * 2)]);
				MapTile &t = c.tiles[size_t(k)];
				t = { Code(std::string_view(reinterpret_cast<const char *>(&d[size_t(4 + k * 4)]), 4)), u8(q & 1), u8(q >> 1 & 1) };
				const auto &[ter, large] = pieces.ground(t.code);
				if (!large) t.qx = t.qy = 0;
				for (int y = 0; y < 10 && ok; y++)
					for (int x = 0; x < 10 && ok; x++) {
						size_t at = 4 + size_t(((x + t.qx * 10) * 20 + y + t.qy * 10) * 4);
						if (at + 4 > ter.size()) {
							ok = false;
							break;
						}
						int kind = rd16(&ter[at]) >> 8, pass = rd16(&ter[at + 2]), px = k % 3 * 10 + x, py = k / 3 * 10 + y;
						bool free = pass && kind != 3 && kind != 5 && kind != 9;
						u8 v = u8((kind & 31) | (free ? 0 : 32));
						c.open += free;
						if (py == 0) c.edge[0][size_t(px)] = v;
						if (px == 29) c.edge[1][size_t(py)] = v;
						if (py == 29) c.edge[2][size_t(px)] = v;
						if (px == 0) c.edge[3][size_t(py)] = v;
					}
			}
			for (size_t p = 376; p + 8 <= d.size();) {
				size_t n = rd32(&d[p + 4]);
				if (n < 8 || p + n > d.size()) break;
				if (rd32(&d[p]) == Code("FTRH").v && n >= 32) {
					const u8 *b = &d[p + 8];
					c.features.push_back({ Code(std::string_view(reinterpret_cast<const char *>(b), 4)), i32(rd32(b + 16)) / kCellW, i32(rd32(b + 20)) / kCellH, 0 });
				}
				p += n;
			}
			c.plain = c.open >= 880 && c.features.size() < 26;
			if (ok) set.push_back(std::move(c));
		}
	if (set.empty() || std::none_of(set.begin(), set.end(), [](const Chunk &c) { return c.plain; })) return false;

	static const int kSide[] = { 3, 4, 6, 8 };
	int side = kSide[r.size];
	if (r.players > 2) side = std::max(side, r.players > 4 ? 6 : 4);
	Rng rng;
	rng.seed(r.seed * 2654435761u + 4099);
	for (int tries = 0; tries < 60; tries++) {
		o = {};
		o.file = r.file(), o.name = "Etheria", o.players = r.players;
		o.tilesW = o.tilesH = side * 3, o.w = o.h = side * 30;
		// Os castelos ficam espalhados pela volta do mapa.
		std::vector<std::pair<int, int>> homes;
		const int ring = 4 * (side - 1), first = rng.range(0, ring - 1);
		for (int i = 0; i < r.players; i++) {
			int at = (first + i * ring / r.players) % ring, leg = at / (side - 1), k = at % (side - 1);
			homes.push_back(leg == 0 ? std::pair { k, 0 } : leg == 1 ? std::pair { side - 1, k } : leg == 2 ? std::pair { side - 1 - k, side - 1 } : std::pair { 0, side - 1 - k });
		}
		std::vector<int> grid(size_t(side * side), -1);
		for (int y = 0; y < side; y++)
			for (int x = 0; x < side; x++) {
				const bool home = std::find(homes.begin(), homes.end(), std::pair { x, y }) != homes.end();
				std::vector<int> cost(set.size(), 1 << 20), good;
				for (size_t i = 0; i < set.size(); i++) {
					const Chunk &c = set[i];
					if (home && !c.plain) continue;
					cost[i] = c.open < 300 ? 14 : 0;
					if (x) cost[i] += clash(set[size_t(grid[size_t(y * side + x - 1)])].edge[1], c.edge[3]);
					if (y) cost[i] += clash(set[size_t(grid[size_t((y - 1) * side + x)])].edge[2], c.edge[0]);
				}
				// Qualquer um entre os que quase não destoam dos vizinhos.
				const int best = *std::min_element(cost.begin(), cost.end());
				for (size_t i = 0; i < set.size(); i++)
					if (cost[i] <= best + 3) good.push_back(int(i));
				grid[size_t(y * side + x)] = good[size_t(rng.range(0, int(good.size()) - 1))];
			}
		o.tiles.resize(size_t(o.tilesW * o.tilesH));
		for (int y = 0; y < side; y++)
			for (int x = 0; x < side; x++) {
				const Chunk &c = set[size_t(grid[size_t(y * side + x)])];
				for (int k = 0; k < 9; k++) o.tiles[size_t((y * 3 + k / 3) * o.tilesW + x * 3 + k % 3)] = c.tiles[size_t(k)];
				for (MapObject m : c.features) {
					// O miolo das bases fica limpo.
					if (std::find(homes.begin(), homes.end(), std::pair { x, y }) != homes.end() && m.cx > 5 && m.cx < 25 && m.cy > 5 && m.cy < 25) continue;
					m.cx += x * 30, m.cy += y * 30;
					o.features.push_back(m);
				}
			}
		buildCells(pieces, o);
		for (auto [x, y] : homes) o.starts.push_back({ true, 0, x * 30 + 15, y * 30 + 15 });

		// Todos precisam se alcançar por terra.
		std::vector<u8> seen(o.cells.size());
		std::vector<int> open { o.starts[0].cy * o.w + o.starts[0].cx };
		seen[size_t(open[0])] = 1;
		while (!open.empty()) {
			int c = open.back(), x = c % o.w, y = c / o.w;
			open.pop_back();
			for (auto [dx, dy] : { std::pair { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }) {
				int nx = x + dx, ny = y + dy;
				if (nx < 0 || ny < 0 || nx >= o.w || ny >= o.h) continue;
				size_t i = size_t(ny * o.w + nx);
				if (seen[i] || o.cells[i] != kFree) continue;
				seen[i] = 1, open.push_back(int(i));
			}
		}
		bool joined = true;
		for (const MapStart &s : o.starts) joined &= seen[size_t(s.cy * o.w + s.cx)] != 0;
		if (!joined && tries < 59) continue;

		// Minas, covis e feras.
		std::vector<u8> used(o.cells.size());
		auto put = [&](const char *code, int cx, int cy, int far) {
			for (int n = 0; n < 200; n++) {
				int d = far + n / 12, x = cx + rng.range(-d, d), y = cy + rng.range(-d, d);
				if (std::max(std::abs(x - cx), std::abs(y - cy)) < std::min(far - 4, 8)) continue;
				bool ok = x >= 5 && y >= 2 && x + 5 < o.w && y + 8 < o.h;
				for (int yy = -1; yy <= 5 && ok; yy++)
					for (int xx = -4; xx <= 4 && ok; xx++) ok = seen[size_t((y + yy) * o.w + x + xx)] && !used[size_t((y + yy) * o.w + x + xx)];
				if (!ok) continue;
				for (int yy = -1; yy <= 5; yy++)
					for (int xx = -4; xx <= 4; xx++) used[size_t((y + yy) * o.w + x + xx)] = 1;
				o.buildings.push_back({ Code(code), x, y, kNoSide });
				return;
			}
		};
		for (const MapStart &s : o.starts)
			for (int y = -6; y <= 9; y++)
				for (int x = -7; x <= 7; x++) used[size_t((s.cy + y) * o.w + s.cx + x)] = 1;
		static const char *const mines[] = { "BRG", "BRM", "BRC", "BRS" };
		for (const MapStart &s : o.starts)
			for (const char *m : mines) put((std::string(m) + (r.resources > 1 ? "2" : "1")).c_str(), s.cx, s.cy, 13);
		// Um sorteio por linha: a ordem dos argumentos de uma chamada muda de um compilador para outro.
		for (int i = 0; i < side * side * (1 + r.resources) / 4; i++) {
			std::string mine = mines[rng.range(0, 3)];
			mine += std::to_string(rng.range(0, 2));
			const int x = rng.range(10, o.w - 10);
			const int y = rng.range(10, o.h - 10);
			put(mine.c_str(), x, y, 8);
		}
		static const char *const wild[] = { "ACSH", "ACGO", "ACPE", "ACTU", "ALIX", "ACSE", "ACCA", "ACCO", "AAIX", "AOMX", "AUMX", "ALMX" };
		for (int i = 0; i < side * side * r.animals / 2; i++) {
			int x = rng.range(4, o.w - 5), y = rng.range(4, o.h - 5);
			bool near = false;
			for (const MapStart &s : o.starts) near |= std::max(std::abs(s.cx - x), std::abs(s.cy - y)) < 20;
			if (near || !seen[size_t(y * o.w + x)]) continue;
			const char *code = wild[rng.range(0, 11)];
			for (int k = rng.range(1, 3); k > 0; k--) o.armies.push_back({ Code(code), x + k, y, kNoSide });
		}
		// Por último o que as receitas antigas não tinham, para que elas continuem dando o mesmo mapa.
		const auto afar = [&](const char *code) {
			const int x = rng.range(12, o.w - 12);
			const int y = rng.range(12, o.h - 12);
			put(code, x, y, 10);
		};
		static const char *const temples[] = { "BTEL", "BTDR", "BTCE", "BTIN" }, *const lairs[] = { "BLGL", "BLBM", "BLGH", "BLHN", "BSBS", "BSAL" };
		for (int i = 0; i < r.temples; i++) afar(temples[rng.range(0, 3)]);
		if (r.extras) {
			const int some = std::max(1, side * r.extras / 4);
			for (int i = 0; i < some; i++) afar(i % 2 ? "BZMA" : "BMSH"), afar(lairs[rng.range(0, 5)]);
			for (int i = 0; i < 1 + r.extras / 2; i++) afar("BSFG");
		}
		break;
	}
	// Miniatura pela cor do chão.
	o.minimap.resize(128 * 128 * 3);
	for (int y = 0; y < 128; y++)
		for (int x = 0; x < 128; x++) {
			int cx = x * o.w / 128, cy = y * o.h / 128;
			const MapTile &t = o.tiles[size_t(cy / 10 * o.tilesW + cx / 10)];
			const int kind = std::max(0, pieces.kind(t, cx % 10, cy % 10));
			static const u32 tone[] = { 0x4E6B2A, 0x8A6A40, 0xC0A060, 0x2C5A86, 0x5A5048, 0xC04818, 0x55503C, 0x3C5A28, 0xDCE4EC, 0x100C10 };
			u32 c = tone[std::clamp(kind, 0, 9)];
			int k = o.cells[size_t(cy * o.w + cx)] == kRock ? 65 : 100;
			u8 *p = &o.minimap[size_t(y * 128 + x) * 3];
			p[0] = u8(int(c >> 16 & 255) * k / 100), p[1] = u8(int(c >> 8 & 255) * k / 100), p[2] = u8(int(c & 255) * k / 100);
		}
	return true;
}
