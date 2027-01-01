#include "data/sprite.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_BMP
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_TGA
#define STBI_NO_STDIO
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "stb/stb_image.h"
#pragma GCC diagnostic pop

bool decodeRle(const Bytes &d, Sheet &o)
{
	constexpr size_t kPal = 10, kTables = kPal + 8 * 512, kBody = kTables + 12;
	if (d.size() < kBody || d[0] != 'R' || (d[1] != 'S' && d[1] != 'L') || rd32(&d[2]) + kBody != d.size()) return false;
	const bool runs = d[1] == 'S'; // "RS": a sombra cheia também vem em trechos
	o.w = rd16(&d[6]);
	o.h = rd16(&d[8]);
	for (int p = 0; p < 8; p++)
		for (int i = 0; i < 256; i++) o.pal[size_t(p)][size_t(i)] = rd16(&d[kPal + size_t(p * 512 + i * 2)]);
	// 0xFA..0xFE são a sombra. Nas folhas "RL" (e em alguns índices antes dela) ela vem como tons de magenta
	// escuro sem verde; os tons de magenta cheio são o brilho em volta de anjos, fênix e magias.
	static const u8 shade[5] = { 120, 96, 70, 44, 22 };
	o.veil = {};
	for (size_t i = 239; i < kPixClear; i++) {
		const int r = o.pal[0][i] >> 11, g = o.pal[0][i] >> 5 & 63, b = o.pal[0][i] & 31;
		const bool dark = g <= 1 && abs(r - b) <= 1 && r >= 12;
		if (i >= kPixShadow && (runs || dark)) o.veil[i] = u32(shade[i - kPixShadow]) << 24;
		else if (dark) o.veil[i] = u32(255 - r * 255 / 31) << 24;
		else if (r == 31 && b == 31 && g < 56) o.veil[i] = u32(g * 255 / 63) << 24 | 0xFFFFFFu;
	}
	const u8 *body = &d[kBody], *end = d.data() + d.size();
	if (body + size_t(o.h) * 4 > end) return false;
	o.pix.assign(size_t(o.w) * size_t(o.h), kPixClear);
	for (int y = 0; y < o.h; y++) {
		u32 at = rd32(body + y * 4);
		if (at >= size_t(end - body)) return false;
		const u8 *p = body + at;
		u8 *row = &o.pix[size_t(y) * size_t(o.w)];
		int x = 0;
		if (p + 1 < end && p[0] == kPixClear && p[1] == kPixClear) continue;
		while (x < o.w && p < end) {
			u8 c = *p++;
			if (c == kPixClear || (c == kPixShadow && runs)) {
				if (p >= end) return false;
				int n = std::min<int>(*p++, o.w - x);
				if (c == kPixShadow) memset(row + x, kPixShadow, size_t(n));
				x += n;
				if (n == 0) return false;
			} else row[x++] = c;
		}
		if (x != o.w) return false;
	}
	return true;
}

void trimFringe(Sheet &s)
{
	bool magenta[256];
	for (int i = 0; i < 256; i++) {
		const u16 c = s.pal[0][size_t(i)];
		const int r = (c >> 11) * 255 / 31, g = (c >> 5 & 63) * 255 / 63, b = (c & 31) * 255 / 31;
		magenta[i] = std::min(r, b) - g >= 40 && abs(r - b) < 48 && !s.veil[size_t(i)];
	}
	for (int pass = 0; pass < 2; pass++) {
		const Bytes was = s.pix;
		auto clear = [&](int x, int y) { return x < 0 || y < 0 || x >= s.w || y >= s.h || was[size_t(y) * size_t(s.w) + size_t(x)] == kPixClear; };
		for (int y = 0; y < s.h; y++)
			for (int x = 0; x < s.w; x++) {
				u8 &p = s.pix[size_t(y) * size_t(s.w) + size_t(x)];
				if (p != kPixClear && magenta[p] && (clear(x - 1, y) || clear(x + 1, y) || clear(x, y - 1) || clear(x, y + 1))) p = kPixClear;
			}
	}
}

bool decodeAni(const Bytes &d, AnimSet &o)
{
	if (d.size() < 234) return false;
	for (int i = 0; i < kAnims; i++) {
		const u8 *p = &d[size_t(i) * 26];
		AnimInfo &a = o[size_t(i)];
		a.present = p[0] != 0;
		a.frames = p[1];
		a.hotX = rds16(p + 4);
		a.hotY = rds16(p + 6);
		a.fw = rds16(p + 8);
		a.fh = rds16(p + 10);
		a.ringX = rds16(p + 12);
		a.ringY = rds16(p + 14);
		a.ringW = rds16(p + 16);
		a.ringH = rds16(p + 18);
		a.strike = rds16(p + 24);
	}
	return true;
}

std::string sheetName(Code c, Anim a)
{
	static const char *suffix[kAnims] = { "", "W", "F", "D", "A", "Z", "C", "S", "I" };
	return c.str() + suffix[a];
}

int missileRow(float dx, float dy, int rows)
{
	if (rows < 8) return 0;
	const int n = rows >= 16 ? 16 : 8, turn = int(std::floor(std::atan2(dx, -dy) / 6.2831853f * float(n) + 0.5f) + float(n)) % n; // 0 = norte, no sentido horário
	// Com 16 direções, as oito principais vêm primeiro e as do meio (nor-nordeste, és-nordeste...) depois.
	return n == 8 ? turn : turn % 2 * 8 + turn / 2;
}

Image decodeImage(const Bytes &d, bool key)
{
	Image im;
	if (d.empty()) return im;
	int n;
	u8 *px = stbi_load_from_memory(d.data(), int(d.size()), &im.w, &im.h, &n, 4);
	if (!px) {
		im.w = im.h = 0;
		return im;
	}
	im.rgba.assign(px, px + size_t(im.w) * size_t(im.h) * 4);
	stbi_image_free(px);
	const bool clear = n == 4 && d[0] == 0x89; // só no PNG a transparência vale: nos BMP o quarto byte é resto
	for (size_t i = 0; i < im.rgba.size(); i += 4) {
		u8 *c = &im.rgba[i];
		if (!clear) c[3] = 255;
		if (key && c[0] > 246 && c[1] < 10 && c[2] > 246) c[0] = c[1] = c[2] = c[3] = 0;
	}
	return im;
}
