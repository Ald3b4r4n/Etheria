#include "hal/text.h"

#include <cmath>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "stb/stb_truetype.h"
#pragma GCC diagnostic pop

#ifdef _WIN32
#define RODATA ".section .rdata,\"dr\"\n"
#define ENDDATA ".text\n"
#else
#define RODATA ".section .rodata\n"
#define ENDDATA ".text\n"
#endif
#define EMBED(name, file) \
	__asm__(RODATA ".global " #name "\n.balign 16\n" #name ":\n.incbin \"" file "\"\n.global " #name "_end\n" #name "_end:\n.byte 0\n.balign 16\n" ENDDATA); \
	extern "C" const unsigned char name[]; \
	extern "C" const unsigned char name##_end[];
EMBED(etheria_font_title, FONT_DIR "/Cinzel.ttf")
EMBED(etheria_font_body, FONT_DIR "/AlegreyaSans-Medium.ttf")
EMBED(etheria_font_bold, FONT_DIR "/AlegreyaSans-Bold.ttf")

namespace {
constexpr int kAtlas = 2048;

u32 nextChar(std::string_view s, size_t &i)
{
	u8 c = u8(s[i++]);
	if (c < 0x80) return c;
	int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
	u32 v = more == 3 ? c & 7 : more == 2 ? c & 15 : c & 31;
	while (more-- && i < s.size()) v = v << 6 | (u8(s[i++]) & 63);
	return v;
}
} // namespace

struct Text::Face {
	stbtt_fontinfo info;
	int ascent = 0, descent = 0;
};

bool Text::init(Renderer &r)
{
	r_ = &r;
	const unsigned char *data[] = { etheria_font_title, etheria_font_body, etheria_font_bold };
	for (size_t i = 0; i < 3; i++) {
		faces_[i] = std::make_shared<Face>();
		if (!stbtt_InitFont(&faces_[i]->info, data[i], 0)) return false;
		int gap;
		stbtt_GetFontVMetrics(&faces_[i]->info, &faces_[i]->ascent, &faces_[i]->descent, &gap);
	}
	Bytes none(kAtlas * kAtlas, 0);
	atlas_ = r.texture(kAtlas, kAtlas, Renderer::R8, none.data(), true, true);
	return atlas_ != 0;
}

void Text::shutdown()
{
	glyphs_.clear();
	r_ = nullptr;
}

const Text::Glyph &Text::glyph(Font f, int px, u32 cp)
{
	u64 key = u64(cp) << 24 | u64(px) << 8 | u64(f);
	auto it = glyphs_.find(key);
	if (it != glyphs_.end()) return it->second;
	Face &face = *faces_[size_t(f)];
	float scale = stbtt_ScaleForPixelHeight(&face.info, float(px));
	int g = stbtt_FindGlyphIndex(&face.info, int(cp));
	if (!g) g = stbtt_FindGlyphIndex(&face.info, '?');
	int adv, lsb, x0, y0, x1, y1;
	stbtt_GetGlyphHMetrics(&face.info, g, &adv, &lsb);
	stbtt_GetGlyphBitmapBox(&face.info, g, scale, scale, &x0, &y0, &x1, &y1);
	int w = x1 - x0, h = y1 - y0;
	Glyph out {};
	out.advance = float(adv) * scale;
	if (w > 0 && h > 0) {
		if (x_ + w + 2 > kAtlas) x_ = 1, y_ += row_ + 2, row_ = 0;
		if (y_ + h + 2 > kAtlas) { // atlas cheio: recomeça
			glyphs_.clear();
			x_ = y_ = 1, row_ = 0;
		}
		Bytes bmp(size_t(w * h));
		stbtt_MakeGlyphBitmap(&face.info, bmp.data(), w, h, w, scale, scale, g);
		Bytes pad(size_t((w + 2) * (h + 2)), 0);
		for (int y = 0; y < h; y++) memcpy(&pad[size_t((y + 1) * (w + 2) + 1)], &bmp[size_t(y * w)], size_t(w));
		r_->update(atlas_, x_ - 1, y_ - 1, w + 2, h + 2, pad.data());
		out.u0 = float(x_) / kAtlas, out.v0 = float(y_) / kAtlas, out.u1 = float(x_ + w) / kAtlas, out.v1 = float(y_ + h) / kAtlas;
		out.w = float(w), out.h = float(h), out.ox = float(x0), out.oy = float(y0) + float(face.ascent) * scale;
		x_ += w + 2;
		row_ = std::max(row_, h);
	}
	return glyphs_[key] = out;
}

float Text::width(Font f, float size, std::string_view s)
{
	float w = 0;
	int px = std::max(6, int(size + 0.5f));
	for (size_t i = 0; i < s.size();) w += glyph(f, px, nextChar(s, i)).advance;
	return w;
}

float Text::draw(Font f, float size, float x, float y, std::string_view s, Color c, Align a, bool shadow)
{
	int px = std::max(6, int(size + 0.5f));
	float w = a == Align::Left && !shadow ? 0 : width(f, size, s);
	if (a == Align::Center) x -= w / 2;
	if (a == Align::Right) x -= w;
	x = std::floor(x + 0.5f), y = std::floor(y + 0.5f);
	auto run = [&](float ox, float oy, Color col) {
		float cx = x + ox;
		for (size_t i = 0; i < s.size();) {
			const Glyph &g = glyph(f, px, nextChar(s, i));
			if (g.w > 0) r_->quad(atlas_, std::floor(cx + g.ox + 0.5f), y + oy + g.oy, g.w, g.h, g.u0, g.v0, g.u1, g.v1, col, 3);
			cx += g.advance;
		}
		return cx - x - ox;
	};
	float off = std::max(1.f, size / 18);
	if (shadow) run(off, off, { 0, 0, 0, u8(c.a * 3 / 4) });
	return run(0, 0, c);
}

std::vector<std::string> Text::wrap(Font f, float size, std::string_view s, float limit)
{
	std::vector<std::string> out;
	std::string line, word;
	auto put = [&] {
		if (word.empty()) return;
		std::string next = line.empty() ? word : line + " " + word;
		if (!line.empty() && width(f, size, next) > limit) out.push_back(line), line = word;
		else line = next;
		word.clear();
	};
	for (char c : s) {
		if (c == ' ' || c == '\n') {
			put();
			if (c == '\n') out.push_back(line), line.clear();
		} else word += c;
	}
	put();
	if (!line.empty()) out.push_back(line);
	return out;
}

std::string Text::fit(Font f, float size, std::string_view s, float limit)
{
	if (width(f, size, s) <= limit) return std::string(s);
	std::string t(s);
	while (!t.empty() && width(f, size, t + "…") > limit) {
		do t.pop_back();
		while (!t.empty() && (u8(t.back()) & 0xC0) == 0x80);
		if (!t.empty() && u8(t.back()) >= 0xC0) t.pop_back();
	}
	return t + "…";
}
