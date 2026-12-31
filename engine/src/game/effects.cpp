#include "game/effects.h"
#include "sim/world.h"

#include <cmath>

namespace {
constexpr float kTau = 6.2831853f;
constexpr size_t kMost = 900; // peças ao mesmo tempo; daí em diante, só o principal
constexpr float kFlat = 0.62f; // o chão é visto de cima e de frente: um círculo vira esta elipse

struct Look {
	Color tint, glow, smoke;
	u8 soot; // quanta fumaça a própria explosão solta
};
const Look kLooks[] = {
	{ rgb(0xFF6414), rgb(0xFF8A30), rgb(0x3A332E), 215 }, // fogo
	{ rgb(0x46B4FF), rgb(0x70D0FF), rgb(0xD8ECF8), 0 },   // gelo
	{ rgb(0x6A78FF), rgb(0x7C90FF), rgb(0x59607A), 0 },   // raio
	{ rgb(0xB050FF), rgb(0xB468FF), rgb(0x54406A), 0 },   // magia
	{ rgb(0x62C81E), rgb(0x86E03A), rgb(0x4E7A28), 90 },  // veneno
	{ rgb(0xFFC23C), rgb(0xFFD870), rgb(0xE0D2A8), 0 },   // luz
	{ rgb(0xB07C3C), rgb(0xD0A060), rgb(0x857460), 0 },   // poeira
	{ rgb(0x2FA83C), rgb(0x7CE070), rgb(0x3C6A34), 0 },   // mato
	{ rgb(0xA01830), rgb(0xE04048), rgb(0x2A1220), 200 }, // sombra
	{ rgb(0x20B8A0), rgb(0x68E8D0), rgb(0x2E5A58), 0 },   // mente
};
const Look &lookOf(Element e) { return kLooks[size_t(e)]; }
Color with(Color c, int a) { return c.a = u8(a), c; }
} // namespace

Element Effects::elementOf(int t)
{
	return t == 1 ? Element::Ice : t == 2 ? Element::Electric : t == 3 ? Element::Fire : t == 4 ? Element::Magic : Element::Holy;
}

float Effects::roll(float lo, float hi)
{
	dice_ ^= dice_ << 13, dice_ ^= dice_ >> 17, dice_ ^= dice_ << 5;
	return lo + (hi - lo) * float(dice_ >> 8) / 16777216.f;
}

Effects::Bit &Effects::add(Renderer::FxKind k, float x, float y, float w, float h, float life, Color c, float delay)
{
	Bit b {};
	b.kind = k, b.x = x, b.y = y, b.w0 = b.w1 = w, b.h0 = b.h1 = h, b.dx = 1, b.life = life, b.c = c, b.age = -delay;
	b.seed = u16(roll(0, 4095));
	bits_.push_back(b);
	return bits_.back();
}

void Effects::light(float x, float y, float size, Color c, float life, float delay) { add(Renderer::kLight, x, y, size, size * 0.8f, life, c, delay).fade = true; }

void Effects::sparks(float x, float y, int n, float speed, Color c, float delay, float up)
{
	if (bits_.size() > kMost) return;
	for (int i = 0; i < n; i++) {
		const float a = roll(0, kTau), v = speed * roll(0.35f, 1.f);
		Bit &b = add(Renderer::kSpark, x, y, roll(7, 15), roll(1.6f, 2.8f), roll(0.35f, 0.9f), c, delay);
		b.vx = std::cos(a) * v, b.vy = std::sin(a) * v * 0.75f - speed * up, b.fall = speed * 2.2f, b.fade = true;
	}
}

void Effects::puffs(float x, float y, float size, int n, Color c, float delay, float life)
{
	if (bits_.size() > kMost) return;
	for (int i = 0; i < n; i++) {
		const float a = roll(0, kTau), d = size * roll(0.1f, 0.65f), s = size * roll(0.45f, 0.75f);
		Bit &b = add(Renderer::kSmoke, x + std::cos(a) * d, y + std::sin(a) * d * 0.6f, s, s * 0.9f, life * roll(0.7f, 1.2f), c, delay + roll(0, 0.18f));
		b.w1 = s * roll(1.6f, 2.1f), b.h1 = b.w1 * 0.92f, b.vx = std::cos(a) * size * 0.25f, b.vy = -roll(14, 34);
	}
}

void Effects::bolt(float x0, float y0, float x1, float y1, float wide, Color c, float life, float delay)
{
	Bit &b = add(Renderer::kBolt, x0, y0, wide, wide, life, c, delay);
	b.dx = x1 - x0, b.dy = y1 - y0, b.fade = true;
}

void Effects::explode(float x, float y, float size, Element e, float delay, bool mark)
{
	const Look &l = lookOf(e);
	const bool fire = e == Element::Fire;
	light(x, y, size * 2.4f, with(l.glow, 190), 0.55f, delay);
	if (mark) {
		Bit &r = add(Renderer::kShock, x, y + size * 0.15f, size * 1.7f, size * 1.7f * kFlat, 0.5f, with(l.tint, 150), delay);
		r.low = true;
		if (fire || e == Element::Ice) {
			Bit &s = add(Renderer::kScorch, x, y + size * 0.15f, size * 0.95f, size * 0.95f * kFlat, fire ? 16.f : 7.f, fire ? rgb(0x0C0907, 170) : rgb(0xD4F0FF, 150), delay + 0.05f);
			s.low = true, s.fade = true;
		}
	}
	Bit &m = add(Renderer::kBurst, x, y, size * 1.25f, size * 1.25f, 1.15f, with(l.tint, l.soot), delay);
	m.w1 = m.h1 = size * 1.75f, m.vy = -size * 0.35f;
	for (int i = 0; i < (size > 26 && bits_.size() < kMost ? 3 : 0); i++) { // bolas menores em volta: a borda não fica redonda
		const float a = roll(0, kTau), d = size * roll(0.45f, 0.9f), s = size * roll(0.5f, 0.8f);
		Bit &b = add(Renderer::kBurst, x + std::cos(a) * d, y + std::sin(a) * d * 0.7f, s, s, roll(0.65f, 0.95f), with(l.tint, l.soot), delay + roll(0.04f, 0.2f));
		b.w1 = b.h1 = s * 1.5f, b.vx = std::cos(a) * size * 0.4f, b.vy = std::sin(a) * size * 0.25f - size * 0.4f;
	}
	if (e == Element::Ice) {
		Bit &s = add(Renderer::kShards, x, y, size * 1.25f, size * 1.05f, 0.8f, l.tint, delay);
		s.w1 = s.w0 * 1.08f, s.h1 = s.h0 * 1.08f;
	}
	sparks(x, y, int(size * 0.32f), size * 3.2f, l.glow, delay, 0.45f);
	if (fire || e == Element::Ice || e == Element::Poison) puffs(x, y - size * 0.2f, size, size > 40 ? 5 : 3, with(l.smoke, e == Element::Ice ? 90 : 150), delay + 0.3f, 1.9f);
}

void Effects::strike(float x, float y, float size, float delay)
{
	const Look &l = lookOf(Element::Electric);
	const float x0 = x + roll(-90, 90), y0 = y - 520;
	bolt(x0, y0, x, y, 58, l.tint, 0.16f, delay);
	bolt(x0, y0, x, y, 58, with(l.tint, 150), 0.10f, delay + 0.13f);
	bolt(x0, y0, x, y, 58, l.tint, 0.26f, delay + 0.21f);
	light(x, y, size * 4, with(l.glow, 210), 0.5f, delay);
	light(x, y, size * 2.2f, rgb(0xFFFFFF, 160), 0.22f, delay + 0.2f);
	Bit &m = add(Renderer::kBurst, x, y - size * 0.1f, size * 0.55f, size * 0.55f, 0.5f, l.tint, delay);
	m.w1 = m.h1 = size * 0.9f;
	for (int i = 0; i < 6; i++) { // a descarga corre pelo chão
		const float a = kTau * (float(i) + roll(0, 0.8f)) / 6, d = size * roll(0.9f, 1.6f);
		bolt(x, y, x + std::cos(a) * d, y + std::sin(a) * d * kFlat, 13, l.tint, roll(0.14f, 0.3f), delay + roll(0, 0.22f));
	}
	Bit &r = add(Renderer::kShock, x, y, size * 1.6f, size * 1.6f * kFlat, 0.4f, with(l.tint, 210), delay);
	r.low = true;
	Bit &s = add(Renderer::kScorch, x, y, size * 0.6f, size * 0.6f * kFlat, 12, rgb(0x0A0A10, 170), delay);
	s.low = s.fade = true;
	sparks(x, y, int(size * 0.4f), size * 4, rgb(0xB8C8FF), delay, 0.6f);
	puffs(x, y, size * 0.5f, 2, with(l.smoke, 110), delay + 0.3f, 1.3f);
}

void Effects::shock(float x, float y, float size)
{
	const Look &l = lookOf(Element::Electric);
	light(x, y, size * 1.6f, with(l.glow, 170), 0.35f);
	for (int i = 0; i < 6; i++) {
		const float a = roll(0, kTau), d = size * roll(0.7f, 1.2f);
		bolt(x + roll(-4, 4), y + roll(-6, 6), x + std::cos(a) * d, y + std::sin(a) * d * 0.8f, 11, l.tint, roll(0.1f, 0.2f), float(i) * 0.05f);
	}
	sparks(x, y, 6, size * 3, rgb(0xB8C8FF), 0);
}

void Effects::impact(float x, float y, float size, Element e)
{
	const Look &l = lookOf(e);
	if (e == Element::Electric) return shock(x, y, size * 1.2f);
	light(x, y, size * 2, with(l.glow, 150), 0.35f);
	Bit &m = add(Renderer::kBurst, x, y, size * 0.8f, size * 0.8f, 0.55f, with(l.tint, e == Element::Fire ? 150 : 0));
	m.w1 = m.h1 = size * 1.25f, m.vy = -size * 0.5f;
	if (e == Element::Ice) add(Renderer::kShards, x, y, size * 1.1f, size, 0.5f, l.tint);
	sparks(x, y, int(4 + size * 0.2f), size * 4.5f, l.glow, 0);
}

void Effects::crit(int type, float x, float y)
{
	switch (type) {
	case 1: return explode(x, y, 30, Element::Ice, 0, false);
	case 2: return shock(x, y, 34);
	case 3: return explode(x, y, 32, Element::Fire, 0, false);
	case 4: return explode(x, y, 28, Element::Magic, 0, false);
	case 6: {
		Bit &b = add(Renderer::kSlash, x, y, 26, 26, 0.32f, rgb(0xFF5A3C));
		const float a = roll(-0.9f, 0.9f);
		b.dx = std::cos(a) * (roll(0, 1) < 0.5f ? -1.f : 1.f), b.dy = std::sin(a);
		return sparks(x, y, 5, 110, rgb(0xFFD0A0), 0);
	}
	default: {
		light(x, y, 40, rgb(0xFFE6B0, 150), 0.22f);
		Bit &b = add(Renderer::kShock, x, y, 26, 24, 0.3f, rgb(0xFFDCA0, 190));
		b.w1 = 32, b.h1 = 30;
		return sparks(x, y, 9, 150, rgb(0xFFDFA8), 0, 0.35f);
	}
	}
}

void Effects::collapse(float x, float y, float w, float h, bool wall)
{
	const Look &d = lookOf(Element::Dust);
	const float size = std::max(26.f, std::min(w, 260.f) * 0.5f);
	const int n = wall ? 1 : std::clamp(int(w * h / 5200), 2, 6);
	for (int i = 0; i < n; i++) explode(x + roll(-0.34f, 0.34f) * w, y + roll(-0.36f, 0.2f) * h, wall ? 26 : roll(34, 58), Element::Fire, float(i) * 0.13f, i == 0);
	for (int i = 0; i < (wall ? 3 : 4 + n * 2); i++) { // a poeira corre rente ao chão
		const float a = roll(0, kTau), s = size * roll(0.4f, 0.7f);
		Bit &b = add(Renderer::kSmoke, x + std::cos(a) * w * 0.3f, y + std::sin(a) * h * 0.28f, s, s * 0.7f, roll(1.7f, 2.9f), with(d.smoke, 150), roll(0.05f, 0.5f));
		b.w1 = s * 2, b.h1 = s * 1.45f, b.vx = std::cos(a) * size * 0.55f, b.vy = std::sin(a) * size * 0.3f - 8;
	}
	for (int i = 0; i < (wall ? 6 : 10 + n * 4) && bits_.size() < kMost; i++) { // pedras voando
		const float a = roll(0, kTau), s = roll(2, 5), v = roll(50, 170);
		Bit &b = add(Renderer::kChunk, x + roll(-0.3f, 0.3f) * w, y + roll(-0.4f, 0.1f) * h, s, s * roll(0.7f, 1), roll(0.7f, 1.2f), i % 3 ? rgb(0x7A6C5A) : rgb(0x54422E), roll(0, 0.35f));
		b.vx = std::cos(a) * v, b.vy = -roll(90, 230), b.fall = 420, b.fade = true, b.dx = std::cos(a), b.dy = std::sin(a);
	}
}

void Effects::rise(float x, float y, float size, Element e, int count)
{
	const Look &l = lookOf(e);
	for (int i = 0; i < count && bits_.size() < kMost; i++) {
		const float a = roll(0, kTau), d = size * std::sqrt(roll(0, 1));
		Bit &b = add(Renderer::kSpark, x + std::cos(a) * d, y + std::sin(a) * d * kFlat, roll(9, 20), roll(2, 3.4f), roll(0.8f, 1.6f), l.glow, roll(0, 0.7f));
		b.vy = -roll(35, 90), b.dx = 0, b.dy = -1, b.fade = true;
	}
}

void Effects::level(float x, float y)
{
	add(Renderer::kBeam, x, y - 62, 24, 62, 1.1f, lookOf(Element::Holy).tint);
	Bit &b = add(Renderer::kShock, x, y, 42, 42 * kFlat, 0.7f, lookOf(Element::Holy).tint);
	b.low = true;
	light(x, y - 16, 60, with(lookOf(Element::Holy).glow, 130), 0.8f);
	rise(x, y, 20, Element::Holy, 12);
}

void Effects::circle(float x, float y, float size, Element e, float life)
{
	static const u8 star[] = { 2, 1, 1, 1, 3, 0, 4, 3, 2, 0 }; // a estrela de cada elemento
	Bit &b = add(Renderer::kRune, x, y, size, size * kFlat, life, lookOf(e).tint);
	b.seed = u16(b.seed / 5 * 5 % 4090 + star[size_t(e)]);
	b.low = true, b.w1 = size * 1.06f, b.h1 = b.w1 * kFlat;
	light(x, y, size * 1.3f, with(lookOf(e).glow, 110), life * 0.7f);
}

void Effects::meteor(float x, float y, float size, float delay)
{
	constexpr float time = 0.62f, dx = 230, dy = 560;
	Bit &b = add(Renderer::kComet, x + dx, y - dy, size * 1.9f, size * 0.62f, time, lookOf(Element::Fire).tint, delay);
	b.vx = -dx / time, b.vy = dy / time, b.dx = -dx, b.dy = dy;
	Bit &s = add(Renderer::kLight, x + dx, y - dy, size * 2, size * 2, time, rgb(0xFF8A30, 120), delay);
	s.vx = b.vx, s.vy = b.vy;
	later_.push_back({ delay + time, x, y, size, Element::Fire });
}

namespace {
/// De que é feita a magia: quase sempre, da matéria da escola.
Element matterOf(int s)
{
	switch (s) {
	case spCallLightning:
	case spStorm:
	case spWildfire:
	case spDarkstorm: return Element::Electric;
	case spBoneRing: return Element::Ice;
	case spFireElemental:
	case spDaemongate:
	case spBerserker: return Element::Fire;
	case spDestruction: return Element::Shadow;
	default: break;
	}
	static constexpr Element all[kSchools] = { Element::Holy, Element::Magic, Element::Nature, Element::Electric, Element::Shadow, Element::Fire, Element::Holy, Element::Dust, Element::Ice, Element::Magic, Element::Poison, Element::Mind,
		Element::Magic };
	return all[std::clamp(s / kSpellsPerSchool, 0, kSchools - 1)];
}
} // namespace

void Effects::fizzle(float x, float y)
{
	puffs(x, y, 20, 4, rgb(0x6A6470, 170), 0, 1.1f);
	sparks(x, y, 7, 80, rgb(0xB0A0D0), 0, 0.3f);
}

void Effects::vanish(float x, float y)
{
	light(x, y - 10, 46, rgb(0xB0C8FF, 130), 0.5f);
	puffs(x, y - 8, 22, 4, rgb(0xA8B8E0, 110), 0, 1);
	rise(x, y, 18, Element::Electric, 8);
}

void Effects::touch(int s, float x, float y)
{
	const Element e = matterOf(s);
	const Look &l = lookOf(e);
	const float wait = roll(0, 0.35f); // todos no mesmo instante pareceriam um só
	if (bits_.size() > kMost) return light(x, y - 10, 40, with(l.glow, 140), 0.5f);
	switch (s) {
	case spCallLightning: return strike(x, y, 30, wait);
	case spWildfire: // o relâmpago negro
		bolt(x + roll(-120, 120), y - roll(90, 220), x, y - 8, 30, rgb(0x6A30E0), 0.3f, wait);
		return explode(x, y - 6, 20, Element::Magic, wait, false);
	case spDoomstones: { // a pedra cai do céu
		constexpr float time = 0.45f;
		const float big = roll(10, 16);
		Bit &b = add(Renderer::kChunk, x + 60, y - 380, big, big * 0.85f, time, rgb(0x7A6C5A), wait);
		b.vx = -60 / time, b.vy = 380 / time, b.dx = 0.8f, b.dy = 0.6f;
		return later_.push_back({ wait + time, x, y, 26, Element::Dust });
	}
	case spPillar:
		add(Renderer::kBeam, x, y - 170, 38, 170, 1.2f, l.tint);
		for (int i = 0; i < 5; i++) {
			const float h = roll(40, 70);
			add(Renderer::kFlame, x + roll(-22, 22), y - h * 0.8f, h * 0.7f, h, roll(0.9f, 1.5f), l.tint, roll(0, 0.4f)).fade = true;
		}
		return explode(x, y - 10, 52, Element::Fire, 0.05f);
	case spPurify:
		add(Renderer::kBeam, x, y - 90, 16, 90, 0.8f, l.tint, wait);
		return explode(x, y - 8, 18, Element::Holy, wait, false);
	case spPsychicBlast: return light(x, y - 16, 34, rgb(0xB080FF, 170), 0.6f);
	case spEarthpower: return sparks(x, y, 9, 130, rgb(0xFFD080), wait, 0.7f), light(x, y - 14, 46, rgb(0xFFC060, 150), 0.4f, wait);
	default: break;
	}
	switch (World::spellKind(s)) {
	case 'A': return explode(x, y - 6, 24, s == spSprayPoison ? Element::Poison : e, wait, e == Element::Fire || e == Element::Ice);
	case 'C': // a maldição gruda: fumaça da cor da escola e um anel no chão
		puffs(x, y - 10, 20, 3, with(l.smoke, 150), wait, 1.4f);
		return void(add(Renderer::kShock, x, y + 2, 26, 26 * kFlat, 0.6f, with(l.tint, 190), wait).low = true);
	default: break;
	}
	light(x, y - 12, 38, with(l.glow, 120), 0.7f, wait);
	rise(x, y, 14, e, 7);
}

void Effects::cast(int s, float x, float y, float R)
{
	const Element main = matterOf(s);
	auto spot = [&](float k, float &px, float &py) {
		const float a = roll(0, kTau), d = R * k * std::sqrt(roll(0.02f, 1));
		px = x + std::cos(a) * d, py = y + std::sin(a) * d * kFlat;
	};
	auto wave = [&](Element e, float size, float life, float delay) {
		Bit &b = add(Renderer::kShock, x, y, size, size * kFlat, life, lookOf(e).tint, delay);
		b.low = true;
	};
	auto beam = [&](float px, float py, float w, float h, Element e, float life, float delay) { add(Renderer::kBeam, px, py - h, w, h, life, lookOf(e).tint, delay); };
	auto stain = [&](float size, float life, Color c, float delay) {
		Bit &b = add(Renderer::kScorch, x, y, size, size * kFlat, life, c, delay);
		b.low = b.fade = true;
	};
	auto cloud = [&](int n, Color a, Color b0, float lo, float hi) {
		for (int i = 0; i < n; i++) {
			float px, py;
			spot(0.95f, px, py);
			const float z = roll(lo, hi);
			Bit &b = add(Renderer::kSmoke, px, py, z, z * 0.7f, roll(2, 3.4f), i % 3 ? a : b0, roll(0, 0.6f));
			b.w1 = z * 1.7f, b.h1 = z * 1.2f, b.vy = -9;
		}
	};
	// Duas voltas de chamas ou de gelo, de dentro para fora.
	auto ring = [&](Element e) {
		const float r0 = std::min(R, 4.5f * 32);
		light(x, y, r0 * 1.7f, with(lookOf(e).glow, 170), 1.4f);
		wave(e, r0 * 1.25f, 0.7f, 0);
		for (int k = 0; k < 2; k++)
			for (int i = 0, n = k ? 26 : 13; i < n; i++) {
				const float a = kTau * (float(i) + roll(-0.2f, 0.2f)) / float(n), d = r0 * (k ? 0.92f : 0.5f), h = roll(34, 58), px = x + std::cos(a) * d, py = y + std::sin(a) * d * kFlat, at = 0.08f + 0.16f * float(k);
				if (e == Element::Fire) {
					Bit &b = add(Renderer::kFlame, px, py - h * 0.8f, h * 0.72f, h, roll(1.1f, 1.9f), lookOf(e).tint, at);
					b.fade = true, b.h1 = h * 0.7f;
				} else {
					Bit &b = add(Renderer::kShards, px, py - h * 0.5f, h * 0.7f, h * 0.7f, roll(0.8f, 1.3f), lookOf(e).tint, at);
					b.h1 = h * 0.8f;
				}
			}
		stain(r0 * 1.1f, 12, e == Element::Fire ? rgb(0x0C0907, 130) : rgb(0xC4E8FF, 130), 0.2f);
		sparks(x, y, 30, r0 * 1.9f, lookOf(e).glow, 0.1f, 0.4f);
	};
	// A terra se abre: pedras saltam e caem.
	auto quarry = [&] {
		circle(x, y, 74, Element::Dust, 1.8f);
		for (int i = 0; i < 26; i++) {
			const float a = roll(0, kTau), z = roll(3, 9);
			Bit &b = add(Renderer::kChunk, x + std::cos(a) * roll(0, 34), y + std::sin(a) * roll(0, 20), z, z * roll(0.7f, 1), roll(0.8f, 1.3f), i % 3 ? rgb(0x7A6C5A) : rgb(0x5A4630), roll(0, 0.5f));
			b.vx = std::cos(a) * roll(20, 90), b.vy = -roll(150, 330), b.fall = 520, b.fade = true, b.dx = std::cos(a), b.dy = std::sin(a);
		}
		puffs(x, y, 80, 10, with(lookOf(Element::Dust).smoke, 150), 0, 1.8f);
		wave(Element::Dust, 150, 0.7f, 0), wave(Element::Dust, 120, 0.7f, 0.25f);
	};
	float px, py;
	switch (s) {
	case spCallLightning:
	case spStorm:
		for (int i = 0; i < 3; i++) spot(0.9f, px, py), strike(px, py, 30, 0.1f + float(i) * 0.14f);
		return wave(Element::Electric, R, 0.7f, 0);
	case spDarkstorm:
	case spDarkness: {
		cloud(18, rgb(0x14121E, 170), rgb(0x2C2440, 150), 50, 90);
		if (s == spDarkstorm) spot(0.7f, px, py), strike(px, py, 30, 0.4f);
		return wave(Element::Shadow, R, 1, 0);
	}
	case spBerserker:
		wave(Element::Fire, R, 0.7f, 0), wave(Element::Fire, R * 0.8f, 0.7f, 0.18f);
		return circle(x, y, 80, Element::Fire);
	case spHomePortal:
	case spBlink:
		circle(x, y, 74, Element::Electric);
		beam(x, y, 60, 190, Element::Electric, 1.1f, 0);
		return rise(x, y, 60, Element::Electric, 26);
	case spScare:
	case spDragonfear:
		wave(Element::Magic, R * 1.1f, 0.9f, 0);
		for (int i = 0; i < 16; i++) { // sombra densa, com fogo roxo por dentro
			spot(0.9f, px, py);
			const float z = roll(34, 52);
			Bit &b = add(Renderer::kSmoke, px, py - 8, z, z * 0.9f, roll(1.6f, 2.6f), rgb(0x2A1840, 200), roll(0, 0.4f));
			b.w1 = z * 1.6f, b.h1 = z * 1.45f, b.vy = -22;
		}
		for (int i = 0; i < 9; i++) {
			spot(0.8f, px, py);
			const float h = roll(34, 58);
			add(Renderer::kFlame, px, py - h * 0.8f, h * 0.6f, h, roll(1, 1.8f), rgb(0x8A2CFF), roll(0.05f, 0.6f)).fade = true;
		}
		return light(x, y, R * 1.5f, rgb(0x7030C0, 170), 1.6f);
	case spRingOfFire: return ring(Element::Fire);
	case spRingOfIce:
	case spBoneRing: return ring(Element::Ice);
	case spIceStorm:
		wave(Element::Ice, R * 1.1f, 0.9f, 0);
		light(x, y, R * 1.6f, rgb(0x60C0FF, 110), 2);
		stain(R * 1.1f, 9, rgb(0xC4E8FF, 130), 0.3f);
		for (int i = 0; i < 24; i++) {
			spot(1, px, py);
			const float at = float(i) * 0.05f, time = 0.34f, dx = 60, dy = 430;
			Bit &b = add(Renderer::kSpark, px + dx, py - dy, 46, 7, time, rgb(0xC8F0FF), at);
			b.vx = -dx / time, b.vy = dy / time, b.dx = -dx, b.dy = dy;
			later_.push_back({ at + time, px, py, roll(20, 34), Element::Ice });
		}
		return cloud(7, rgb(0xD8ECF8, 90), rgb(0xD8ECF8, 90), 40, 60);
	case spFreeze:
	case spFreezeMagic:
		stain(R, 7, rgb(0xC4E8FF, 120), 0);
		cloud(12, rgb(0xD8ECF8, 90), rgb(0xA0D0F0, 90), 40, 64);
		return wave(Element::Ice, R, 0.9f, 0);
	case spPoisonCloud:
	case spRot:
	case spChaosPlague:
		wave(Element::Poison, R, 1.1f, 0);
		cloud(30, rgb(0x5C9626, 120), s == spPoisonCloud ? rgb(0x9CC83A, 100) : rgb(0x3A2C40, 140), 50, 80);
		light(x, y, R * 1.3f, rgb(0x70D030, 80), 2.4f);
		return rise(x, y, R * 0.8f, Element::Poison, 20);
	case spPsychicBlast:
	case spWildfire:
		wave(Element::Magic, R, 0.5f, 0), wave(Element::Electric, R, 0.6f, 0.1f), wave(Element::Magic, R, 0.7f, 0.22f);
		for (int i = 0; i < 10; i++) {
			const float a = kTau * float(i) / 10 + roll(-0.2f, 0.2f);
			bolt(x, y - 16, x + std::cos(a) * R * 0.85f, y - 16 + std::sin(a) * R * 0.85f * kFlat, 16, rgb(s == spWildfire ? 0x5020C0 : 0xB070FF), 0.22f, roll(0, 0.2f));
		}
		return light(x, y, R * 1.3f, rgb(0xB080FF, 170), 0.6f);
	case spAwe:
	case spPurify:
		beam(x, y, 80, 240, Element::Holy, 1.8f, 0);
		wave(Element::Holy, R, 1.2f, 0), wave(Element::Holy, R, 1.2f, 0.4f);
		return rise(x, y, 60, Element::Holy, 24);
	case spSoulFlame:
		circle(x, y, std::min(R, 130.f), Element::Fire, 1.8f);
		for (int i = 0; i < 8; i++) spot(0.8f, px, py), beam(px, py, 14, 90, Element::Fire, 1.1f, roll(0, 0.5f));
		return;
	case spEarthpower:
	case spDig:
		circle(x, y, std::min(R, 130.f), Element::Dust, 1.6f);
		for (int i = 0; i < 9; i++) spot(0.85f, px, py), sparks(px, py - 14, 9, 130, rgb(0xFFD080), roll(0, 0.6f), 0.7f), light(px, py - 14, 46, rgb(0xFFC060, 150), 0.3f, roll(0, 0.6f));
		return wave(Element::Holy, R, 0.8f, 0);
	case spAcquire:
		wave(Element::Holy, R, 1, 0), wave(Element::Holy, R * 0.8f, 1, 0.2f);
		circle(x, y, 120, Element::Holy, 2);
		return beam(x, y, 70, 200, Element::Holy, 1.5f, 0);
	case spDaemongate:
	case spFireElemental:
		circle(x, y, 90, Element::Fire, 2.2f);
		explode(x, y - 20, 66, Element::Fire, 0.35f);
		for (int i = 0; i < 9; i++) {
			const float a = kTau * float(i) / 9, h = 40;
			Bit &b = add(Renderer::kFlame, x + std::cos(a) * 76, y + std::sin(a) * 76 * kFlat - h * 0.8f, h * 0.7f, h, 2, lookOf(Element::Fire).tint, 0.1f);
			b.fade = true;
		}
		return;
	case spStoneGolem:
	case spBronzeGolem:
	case spDoomstones:
	case spStonecall: return quarry();
	case spKargoth:
		circle(x, y, 110, Element::Poison, 2.2f);
		rise(x, y, 100, Element::Poison, 30);
		return puffs(x, y, 100, 12, rgb(0x2C3A1C, 150), 0.1f, 2);
	case spArmageddon:
		light(x, y, R * 1.6f, rgb(0xFF6A20, 80), 3.8f);
		for (int i = 0; i < 30; i++) spot(1, px, py), meteor(px, py, roll(34, 58), float(i) * 0.095f);
		return;
	case spDestruction:
		explode(x, y - 10, 110, Element::Shadow);
		wave(Element::Shadow, R * 1.2f, 0.8f, 0), wave(Element::Fire, R, 0.9f, 0.15f);
		for (int i = 0; i < 12; i++) spot(1, px, py), explode(px, py, roll(30, 54), i % 2 ? Element::Fire : Element::Shadow, roll(0.1f, 0.8f), false);
		return light(x, y, R * 1.8f, rgb(0xFF5030, 160), 1.6f);
	default: break;
	}
	// As outras: o jeito é da família; a cor, da escola.
	switch (World::spellKind(s)) {
	case 'H':
		circle(x, y, std::min(R, 120.f), main);
		wave(main, R, 0.9f, 0);
		return rise(x, y, R * 0.7f, main, 24);
	case 'A': wave(main, R, 0.6f, 0), wave(main, R * 0.7f, 0.6f, 0.15f); return light(x, y, R * 1.3f, with(lookOf(main).glow, 130), 0.7f);
	case 'S':
		circle(x, y, 74, main, 2);
		beam(x, y, 44, 90, main, 1.1f, 0.1f);
		if (main == Element::Shadow) puffs(x, y, 60, 8, with(lookOf(main).smoke, 160), 0, 1.7f);
		return rise(x, y, 60, main, 18);
	case 'C':
		wave(main, R, 0.9f, 0);
		return circle(x, y, 74, main, 1.4f);
	case 'B': // a bênção sobe por quem conjura
		circle(x, y, 56, main, 1.8f);
		beam(x, y, 26, 80, main, 1.2f, 0.05f);
		return rise(x, y, 30, main, 18);
	default:
		circle(x, y, 80, main, 1.8f);
		wave(main, R, 0.9f, 0.1f);
		return rise(x, y, 50, main, 20);
	}
}

void Effects::advance(float dt)
{
	for (Bit &b : bits_) {
		b.age += dt;
		if (b.age <= 0) continue;
		b.x += b.vx * dt, b.y += b.vy * dt, b.vy += b.fall * dt;
		if (b.kind == Renderer::kSpark && b.fall > 0) b.dx = b.vx, b.dy = b.vy;
		else if (b.kind == Renderer::kSmoke) b.vx *= 1 - std::min(1.f, dt * 1.4f);
	}
	std::erase_if(bits_, [](const Bit &b) { return b.age >= b.life; });
	for (size_t i = 0; i < later_.size();) {
		if ((later_[i].in -= dt) > 0) {
			i++;
			continue;
		}
		const Later l = later_[i];
		later_.erase(later_.begin() + long(i));
		explode(l.x, l.y, l.size, l.e);
	}
}

void Effects::draw(Renderer &r, bool low, float x0, float y0, float x1, float y1) const
{
	for (const Bit &b : bits_) {
		if (b.low != low || b.age < 0) continue;
		const float t = std::clamp(b.age / b.life, 0.f, 1.f), w = b.w0 + (b.w1 - b.w0) * t, h = b.h0 + (b.h1 - b.h0) * t;
		float ax = w, ay = 0, bx = 0, by = h, cx = b.x, cy = b.y, more = t;
		Color c = b.c;
		if (b.kind == Renderer::kBolt) { // de (x, y) até (x + dx, y + dy)
			const float len = std::max(1.f, std::hypot(b.dx, b.dy));
			cx += b.dx / 2, cy += b.dy / 2, ax = b.dx / 2, ay = b.dy / 2, bx = -b.dy / len * w, by = b.dx / len * w;
			more = len / w;
			c = c.fade(t < 0.45f ? 1 : (1 - t) / 0.55f);
		} else {
			const float len = std::hypot(b.dx, b.dy);
			if (len > 0.001f && (b.dx != 1 || b.dy != 0)) ax = b.dx / len * w, ay = b.dy / len * w, bx = -b.dy / len * h, by = b.dx / len * h;
			if (b.fade) c = c.fade(b.kind == Renderer::kLight ? (1 - t) * (1 - t) : t < 0.6f ? 1 : (1 - t) / 0.4f);
		}
		const float reach = std::fabs(ax) + std::fabs(bx), tall = std::fabs(ay) + std::fabs(by);
		if (cx + reach < x0 || cx - reach > x1 || cy + tall < y0 || cy - tall > y1) continue;
		r.fx(b.kind, cx, cy, ax, ay, bx, by, c, b.seed, more);
	}
}

void Effects::burning(Renderer &r, float x, float y, float size, u32 seed)
{
	r.fx(Renderer::kLight, x, y - size * 0.5f, size * 2, 0, 0, size * 1.6f, rgb(0xFF7A24, 90));
	r.fx(Renderer::kFlame, x, y - size * 0.86f, size * 0.8f, 0, 0, size, lookOf(Element::Fire).tint, int(seed & 4095));
}

void Effects::smoking(Renderer &r, float x, float y, float size, u32 seed)
{
	r.fx(Renderer::kPlume, x, y - size, size * 0.62f, 0, 0, size, rgb(0x37302C, 190), int(seed & 4095));
}

void Effects::missile(Renderer &r, float x, float y, float dx, float dy, float size, Element e, u32 seed, float time)
{
	const Look &l = lookOf(e);
	const float len = std::max(0.001f, std::hypot(dx, dy)), ux = dx / len, uy = dy / len, a = size * 2.6f;
	r.fx(Renderer::kLight, x, y, size * 3.4f, 0, 0, size * 3, with(l.glow, 120));
	r.fx(Renderer::kComet, x - ux * a * 0.62f, y - uy * a * 0.62f, ux * a, uy * a, -uy * size, ux * size, l.tint, int(seed & 4095));
	if (e == Element::Electric) // faíscas que mudam quinze vezes por segundo
		for (int i = 0; i < 2; i++) {
			const u32 k = (u32(time * 15) + seed + u32(i) * 71) * 2654435761u;
			const float g = float(k >> 20) / 4096 * kTau, d = size * (1.4f + float(k >> 8 & 255) / 255);
			const float ex = std::cos(g) * d, ey = std::sin(g) * d;
			r.fx(Renderer::kBolt, x + ex / 2, y + ey / 2, ex / 2, ey / 2, -ey / d * size * 0.8f, ex / d * size * 0.8f, l.tint, int(k >> 4 & 4095), d / (size * 0.8f));
		}
}
