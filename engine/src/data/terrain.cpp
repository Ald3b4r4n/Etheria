#include "data/terrain.h"

#include "data/sprite.h"

namespace {
/// Os pares de terrenos que têm peças de ligação; `cross`: também as de cantos opostos.
struct Link {
	char a, b;
	bool cross;
};
constexpr Link kLinks[] = {
	{ 'G', 'W', false }, { 'G', 'D', true }, { 'G', 'H', false }, { 'G', 'J', true }, { 'G', 'I', true }, { 'G', 'A', false }, { 'G', 'M', true },
	{ 'D', 'E', false }, { 'D', 'J', true }, { 'S', 'G', false }, { 'S', 'D', false }, { 'K', 'S', true }, { 'K', 'D', false }, { 'K', 'G', false },
	{ 'K', 'L', true }, { 'K', 'W', true }, { 'K', 'V', false }, { 'I', 'W', false }, { 'J', 'U', false }, { 'W', 'Y', true },
};
/// Que cantos são do segundo terreno (bits: cima-esquerda, cima-direita, baixo-esquerda, baixo-direita), pela letra final.
constexpr std::string_view kNames = "0123456789ABCDEFGHIJKL";
constexpr int kShapes[] = { 3, 10, 12, 5, 7, 11, 8, 4, 13, 14, 2, 1, 9, 6, 3, 10, 12, 5, 3, 10, 12, 5 };
/// Para onde a estrada e a mureta saem (bits: norte, leste, sul, oeste).
constexpr int kRoads[] = { 10, 10, 5, 5, 6, 12, 9, 3, 11, 7, 14, 13, 1, 2, 4, 8, 15, 0 };
constexpr int kWalls[] = { 10, 5, 10, 5, 6, 12, 6, 12, 3, 9, 3, 9, 1, 2, 4, 8, 1, 2, 4, 8 };
constexpr std::string_view kRoadGrounds = "DEGHIJS", kWallGrounds = "DGH";

int shapeOf(char a, char b, char name)
{
	const size_t i = kNames.find(name);
	if (i == kNames.npos) return -1;
	if (a == 'K' && b == 'D' && (i == 9 || i == 11)) return kShapes[20 - i]; // estas duas vieram trocadas
	return kShapes[i];
}
const Link *linkOf(char a, char b)
{
	for (const Link &l : kLinks)
		if ((l.a == a && l.b == b) || (l.a == b && l.b == a)) return &l;
	return nullptr;
}
/// Quantos passos separam dois terrenos, e qual é o primeiro no caminho.
struct Ways {
	int far[128][128] {};
	char next[128][128] {};
	Ways()
	{
		for (char a : kGrounds)
			for (char b : kGrounds) far[size_t(a)][size_t(b)] = a == b ? 0 : linkOf(a, b) ? 1 : 99, next[size_t(a)][size_t(b)] = b;
		for (char m : kGrounds)
			for (char a : kGrounds)
				for (char b : kGrounds)
					if (const int d = far[size_t(a)][size_t(m)] + far[size_t(m)][size_t(b)]; d < far[size_t(a)][size_t(b)]) far[size_t(a)][size_t(b)] = d, next[size_t(a)][size_t(b)] = next[size_t(a)][size_t(m)];
	}
};
const Ways &ways()
{
	static const Ways w;
	return w;
}
int far(char a, char b) { return ways().far[size_t(a)][size_t(b)]; }
char toward(char a, char b) { return ways().next[size_t(a)][size_t(b)]; }

/// A peça que tem estes cantos; vazia se não há.
std::string joint(const std::array<char, 4> &c, Rng &rng)
{
	char a = c[0], b = 0;
	for (char x : c)
		if (x != a) {
			if (b && x != b) return "";
			b = x;
		}
	if (!b) return Terrain::piece(a, rng);
	const Link *l = linkOf(a, b);
	if (!l) return "";
	int mask = 0;
	for (int i = 0; i < 4; i++) mask |= (c[size_t(i)] == l->b) << i;
	if ((mask == 9 || mask == 6) && !l->cross) return "";
	for (char n : kNames.substr(0, 14))
		if (shapeOf(l->a, l->b, n) == mask) return std::string("T") + l->a + l->b + n;
	return "";
}
std::array<int, 4> around(int tile, int tilesW)
{
	const int x = tile % tilesW, y = tile / tilesW, at = y * (tilesW + 1) + x;
	return { at, at + 1, at + tilesW + 1, at + tilesW + 2 };
}
std::array<char, 4> cornersAt(const std::string &c, int tile, int tilesW)
{
	const auto v = around(tile, tilesW);
	return { c[size_t(v[0])], c[size_t(v[1])], c[size_t(v[2])], c[size_t(v[3])] };
}
/// As peças em volta de um canto.
template <class F> void touching(int corner, int tilesW, int tilesH, F f)
{
	const int x = corner % (tilesW + 1), y = corner / (tilesW + 1);
	for (int ty = std::max(0, y - 1); ty <= std::min(tilesH - 1, y); ty++)
		for (int tx = std::max(0, x - 1); tx <= std::min(tilesW - 1, x); tx++) f(ty * tilesW + tx);
}
int linksOf(const MapTile &t, char kind)
{
	if (t.code[2] != kind) return -1;
	const size_t i = kNames.find(t.code[3]);
	return kind == 'R' ? (i < std::size(kRoads) ? kRoads[i] : -1) : i < std::size(kWalls) ? kWalls[i] : -1;
}
std::string pathPiece(char ground, char kind, int links, Rng &rng)
{
	const int *all = kind == 'R' ? kRoads : kWalls;
	const size_t n = kind == 'R' ? std::size(kRoads) : std::size(kWalls);
	if (kind == 'B') // a mureta não tem cruzamento: fica a reta
		for (int two : { 10, 5, 3, 6, 12, 9 })
			if (links != 10 && links != 5 && links != 3 && links != 6 && links != 12 && links != 9 && (links & two) == two) links = two;
	if (kind == 'B' && !links) links = 2;
	std::string fit;
	for (size_t i = 0; i < n; i++)
		if (all[i] == links) fit += kNames[i];
	if (fit.empty()) return "";
	return std::string("T") + ground + kind + (kind == 'B' ? fit[0] : fit[size_t(rng.range(0, int(fit.size()) - 1))]);
}
} // namespace

std::string Terrain::piece(char type, Rng &rng)
{
	const int n = type == 'I' || type == 'Y' || type == 'V' ? 1 : type == 'A' ? 5 : 4;
	int i = rng.range(0, n - 1);
	if (type == 'W' && rng.range(0, 3)) i = 0; // as outras têm manchas que se notam quando se repetem
	return std::string("T") + type + 'X' + char('0' + i);
}

bool Terrain::joins(const std::array<char, 4> &c)
{
	Rng any;
	return !joint(c, any).empty();
}

const std::vector<const char *> &Terrain::sets()
{
	static const std::vector<const char *> all { "TAA", "TAF", "TGF", "THF", "TDF", "TEF", "TSF", "TIF", "TUF", "TKF", "TCF", "TGW", "TGM", "TKW", "TGR", "THR", "TDR", "TER", "TSR", "TIR", "TJR",
		"TGB", "THB", "TDB", "TGA", "TGD", "TGH", "TGI", "TGJ", "TDE", "TDJ", "TSD", "TSG", "TIW", "TJU", "TKD", "TKG", "TKL", "TKS", "TKV", "TCV", "TWY",
		"TGX", "THX", "TDX", "TEX", "TSX", "TAX", "TIX", "TJX", "TUX", "TKX", "TLX", "TMX", "TWX", "TYX", "TVX" };
	return all;
}

std::array<char, 4> Terrain::cornersOf(const MapTile &t) const
{
	const auto ground = [](char c) { return c == 'C' ? 'K' : kGrounds.find(c) == kGrounds.npos ? 'G' : c; };
	const char a = ground(t.code[1]), second = t.code[2];
	std::array<char, 4> c { a, a, a, a };
	if (second == 'X' || second == 'F' || second == 'R' || second == 'B' || (t.code[1] == 'A' && second == 'A')) return c;
	const char b = ground(second);
	if (pieces_.ground(t.code).large) { // pontes: o canto é do segundo terreno se o chão dele é o de lá
		Rng any;
		const int there = pieces_.kind({ Code(piece(b, any)) }, 0, 0);
		for (int i = 0; i < 4; i++)
			if (pieces_.kind(t, i & 1 ? 9 : 0, i & 2 ? 9 : 0) == there) c[size_t(i)] = b;
		return c;
	}
	if (const int m = shapeOf(t.code[1], t.code[2], t.code[3]); m >= 0)
		for (int i = 0; i < 4; i++)
			if (m >> i & 1) c[size_t(i)] = b;
	return c;
}

std::string Terrain::read(const Scenario &m)
{
	const int W = m.tilesW + 1, H = m.tilesH + 1;
	std::string out(size_t(W * H), 'G');
	std::vector<std::array<u8, 128>> votes(out.size());
	for (int i = 0; i < m.tilesW * m.tilesH; i++) {
		const auto c = cornersOf(m.tiles[size_t(i)]);
		const auto v = around(i, m.tilesW);
		for (size_t k = 0; k < 4; k++) votes[size_t(v[k])][size_t(c[k])]++;
	}
	for (size_t i = 0; i < out.size(); i++) {
		int best = 0;
		for (char g : kGrounds)
			if (votes[i][size_t(g)] > best) best = votes[i][size_t(g)], out[i] = g;
	}
	return out;
}

void Terrain::fill(Scenario &m, std::string &corners, int cells, char type, Rng &rng) const
{
	m.w = m.h = cells, m.tilesW = m.tilesH = (cells + 9) / 10;
	m.tiles.resize(size_t(m.tilesW * m.tilesH));
	for (MapTile &t : m.tiles) t = { Code(piece(type, rng)) };
	corners.assign(size_t((m.tilesW + 1) * (m.tilesH + 1)), type);
}

void Terrain::paint(Scenario &m, std::string &c, const std::vector<int> &spots, char type, Rng &rng, std::vector<int> &changed) const
{
	const int W = m.tilesW, H = m.tilesH, tiles = W * H;
	const std::string before = c;
	std::vector<u8> fixed(c.size()); // 2: pintado agora; 1: acertado por causa dele
	std::vector<int> open;
	for (int s : spots)
		if (s >= 0 && size_t(s) < c.size()) c[size_t(s)] = type, fixed[size_t(s)] = 2, open.push_back(s);
	// Para fora do que foi pintado: cada vizinho que não se liga vira o próximo terreno do caminho até o que ele era.
	for (size_t i = 0; i < open.size(); i++) {
		const int v = open[i];
		touching(v, W, H, [&](int t) {
			for (int w : around(t, W)) {
				if (fixed[size_t(w)] || far(c[size_t(v)], c[size_t(w)]) < 2) continue;
				c[size_t(w)] = toward(c[size_t(v)], c[size_t(w)]), fixed[size_t(w)] = 1, open.push_back(w);
			}
		});
	}
	// O que ainda não fecha (três terrenos na mesma peça, cantos opostos): troca o canto que resolve mais peças.
	const auto bad = [&](int t) { return !joins(cornersAt(c, t, W)); };
	std::vector<int> wrong, live;
	std::vector<u8> listed(static_cast<size_t>(tiles));
	const auto watch = [&](int corner) {
		touching(corner, W, H, [&](int t) {
			if (!listed[size_t(t)]) listed[size_t(t)] = 1, live.push_back(t);
		});
	};
	for (size_t i = 0; i < c.size(); i++)
		if (c[i] != before[i]) watch(int(i));
	for (int round = 0; round < 400; round++) {
		wrong.clear();
		for (int t : live)
			if (bad(t)) wrong.push_back(t);
		if (wrong.empty()) break;
		for (int t : wrong) {
			if (!bad(t)) continue;
			const auto v = around(t, W);
			std::string options;
			for (int k : v)
				for (int j : v)
					for (char x : { c[size_t(k)], toward(c[size_t(k)], c[size_t(j)]) })
						if (options.find(x) == options.npos) options += x;
			float best = 1e9f;
			int corner = -1;
			char to = 0;
			const bool wild = rng.chance(round / 10); // empacou: às vezes aceita uma troca pior para sair do lugar
			for (int k : v) {
				if (fixed[size_t(k)] == 2) continue;
				const char was = c[size_t(k)];
				for (char x : options) {
					if (x == was) continue;
					c[size_t(k)] = x;
					float cost = float(rng.range(0, 99)) / 200 + (fixed[size_t(k)] ? 0.3f : 0.f);
					if (!wild) touching(k, W, H, [&](int n) { cost += bad(n); });
					if (cost < best) best = cost, corner = k, to = x;
				}
				c[size_t(k)] = was;
			}
			if (corner >= 0) c[size_t(corner)] = to, watch(corner);
		}
	}
	for (int t : live) {
		const auto now = cornersAt(c, t, W);
		if (now == cornersAt(before, t, W)) continue;
		std::string p = joint(now, rng);
		if (p.empty()) p = piece(now[0], rng);
		m.tiles[size_t(t)] = { Code(p) };
		changed.push_back(t);
	}
}

bool Terrain::path(Scenario &m, const std::string &corners, int at, int from, char kind, Rng &rng, std::vector<int> &changed) const
{
	const auto c = cornersAt(corners, at, m.tilesW);
	const std::string_view where = kind == 'R' ? kRoadGrounds : kWallGrounds;
	if (where.find(c[0]) == where.npos || c != std::array { c[0], c[0], c[0], c[0] }) return false;
	const int W = m.tilesW, x = at % W, y = at / W;
	int links = std::max(0, linksOf(m.tiles[size_t(at)], kind));
	const auto join = [&](int other, int out) { // out: 0 norte, 1 leste, 2 sul, 3 oeste
		MapTile &o = m.tiles[size_t(other)];
		const auto oc = cornersAt(corners, other, W);
		const int old = linksOf(o, kind);
		if (old < 0) return;
		const std::string p = pathPiece(oc[0], kind, old | 1 << ((out + 2) & 3), rng);
		if (p.empty()) return;
		links |= 1 << out, o = { Code(p) };
		changed.push_back(other);
	};
	const int next[4] = { y > 0 ? at - W : -1, x + 1 < W ? at + 1 : -1, y + 1 < m.tilesH ? at + W : -1, x > 0 ? at - 1 : -1 };
	for (int d = 0; d < 4; d++) {
		if (next[d] < 0) continue;
		const int there = linksOf(m.tiles[size_t(next[d])], kind);
		// Liga com a peça de onde o traço vem e, no começo dele, com as pontas soltas em volta.
		if (next[d] == from || (from < 0 && there >= 0 && (there & (there - 1)) == 0)) join(next[d], d);
	}
	m.tiles[size_t(at)] = { Code(pathPiece(c[0], kind, links, rng)) };
	changed.push_back(at);
	return true;
}

bool Terrain::clear(Scenario &m, const std::string &corners, int at, Rng &rng, std::vector<int> &changed) const
{
	const char kind = m.tiles[size_t(at)].code[2];
	if (kind != 'R' && kind != 'B') return false;
	const int W = m.tilesW, x = at % W, y = at / W, next[4] = { y > 0 ? at - W : -1, x + 1 < W ? at + 1 : -1, y + 1 < m.tilesH ? at + W : -1, x > 0 ? at - 1 : -1 };
	for (int d = 0; d < 4; d++) {
		if (next[d] < 0) continue;
		MapTile &o = m.tiles[size_t(next[d])];
		const int links = linksOf(o, kind), back = 1 << ((d + 2) & 3);
		if (links < 0 || !(links & back)) continue;
		o = { Code(pathPiece(o.code[1], kind, links & ~back, rng)) };
		changed.push_back(next[d]);
	}
	m.tiles[size_t(at)] = { Code(piece(cornersAt(corners, at, W)[0], rng)) };
	changed.push_back(at);
	return true;
}

const std::array<u32, 400> &GroundTones::of(const Vfs &vfs, Code c)
{
	auto [it, fresh] = seen.try_emplace(c);
	if (!fresh) return it->second;
	it->second.fill(0);
	const Image im = decodeImage(vfs.read(c.str() + ".BMP"), false);
	for (int y = 0; im && y < 20; y++)
		for (int x = 0; x < 20; x++) {
			u32 r = 0, g = 0, b = 0, n = 0;
			for (int py = y * kCellH; py < std::min(im.h, (y + 1) * kCellH); py += 3)
				for (int px = x * kCellW; px < std::min(im.w, (x + 1) * kCellW); px += 3) {
					const u8 *p = &im.rgba[size_t(py * im.w + px) * 4];
					r += p[0], g += p[1], b += p[2], n++;
				}
			if (n) it->second[size_t(y * 20 + x)] = r / n << 16 | g / n << 8 | b / n;
		}
	return it->second;
}

void drawMinimap(Pieces &p, GroundTones &tones, Scenario &m)
{
	m.minimap.assign(128 * 128 * 3, 0);
	for (int y = 0; y < 128; y++)
		for (int x = 0; x < 128; x++) {
			const int cx = x * m.w / 128, cy = y * m.h / 128;
			const size_t at = size_t(cy / 10 * m.tilesW + cx / 10);
			if (at >= m.tiles.size()) continue;
			const MapTile &t = m.tiles[at];
			const u32 c = tones.of(p.vfs, t.code)[size_t((cy % 10 + t.qy * 10) * 20 + cx % 10 + t.qx * 10)];
			// O que não se atravessa fica mais escuro, como nos mapas do jogo.
			const u32 k = m.cells.empty() || m.cells[size_t(cy * m.w + cx)] != kRock ? 100 : 62;
			u8 *o = &m.minimap[size_t(y * 128 + x) * 3];
			o[0] = u8((c >> 16) * k / 100), o[1] = u8((c >> 8 & 255) * k / 100), o[2] = u8((c & 255) * k / 100);
		}
}
