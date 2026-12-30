#include "data/scenario.h"

namespace {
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

struct Ground {
	bool large = false;
	Bytes ter;
};
} // namespace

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
	Bytes d = vfs.read(file);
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
		auto *list = tag == "FTRH" ? &o.features : tag == "BLDH" ? &o.buildings : tag == "ARMH" ? &o.armies : nullptr;
		if (!list || n < 24) return;
		MapObject m;
		m.code = Code(std::string_view(reinterpret_cast<const char *>(b), 4));
		m.cx = i32(rd32(b + 16)) / kCellW;
		m.cy = i32(rd32(b + 20)) / kCellH;
		m.side = tag == "BLDH" ? rds16(b + 12) : tag == "ARMH" ? i32(rd32(b + 4)) : 0;
		list->push_back(m);
	});
	if (o.tiles.empty()) return false;

	o.cells.assign(size_t(o.w * o.h), kRock);
	std::unordered_map<Code, Ground> grounds;
	for (int ty = 0; ty < o.tilesH; ty++)
		for (int tx = 0; tx < o.tilesW; tx++) {
			MapTile &t = o.tiles[size_t(ty * o.tilesW + tx)];
			auto [it, fresh] = grounds.try_emplace(t.code);
			if (fresh) {
				it->second.ter = vfs.read(t.code.str() + ".TER");
				Bytes bmp = vfs.read(t.code.str() + ".BMP");
				it->second.large = bmp.size() > 26 && rd32(&bmp[18]) > u32(kTileW);
			}
			const Ground &g = it->second;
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
	std::unordered_map<Code, Bytes> feas;
	for (const MapObject &m : o.features) {
		auto [it, fresh] = feas.try_emplace(m.code);
		if (fresh) it->second = vfs.read(m.code.str() + ".FEA");
		const Bytes &f = it->second;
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
	return true;
}
