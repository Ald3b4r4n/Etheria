#include "game/skin.h"
#include "game/ids.h"

#include <cmath>

namespace {
constexpr Color kAmber = rgb(0xD9B45B), kPale = rgb(0xF0E4C8), kEdge = rgb(0x7D6538), kBad = rgb(0xFF7A5A);
}

void Skin::frameBox(Rect r, bool strong)
{
	const float e = std::max(1.f, std::round(1.5f * S));
	r_.rect(r.x - e * 2, r.y - e * 2, r.w + e * 4, r.h + e * 4, rgb(0x000000, 120));
	r_.gradient(r.x, r.y, r.w, r.h, strong ? rgb(0x2A2119, 250) : rgb(0x241C15, 226), strong ? rgb(0x120E0A, 252) : rgb(0x0F0C09, 236));
	r_.rect(r.x, r.y, r.w, e, kEdge), r_.rect(r.x, r.y + r.h - e, r.w, e, kEdge);
	r_.rect(r.x, r.y, e, r.h, kEdge), r_.rect(r.x + r.w - e, r.y, e, r.h, kEdge);
	r_.rect(r.x + e * 2, r.y + e * 2, r.w - e * 4, std::max(1.f, e * 0.6f), rgb(0xFFE8B0, 26));
	const float c = 7 * S;
	for (int i = 0; i < 4; i++) {
		float x = i & 1 ? r.x + r.w - c + e : r.x - e, y = i & 2 ? r.y + r.h - c + e : r.y - e;
		r_.rect(x, y, c, c, rgb(0x3A2C18)), r_.rect(x + e, y + e, c - e * 2, c - e * 2, kAmber);
	}
}

void Skin::bar(Rect r, float k, Color c)
{
	k = std::clamp(k, 0.f, 1.f);
	r_.rect(r.x, r.y, r.w, r.h, rgb(0x050403, 220));
	float e = std::max(1.f, S);
	Color dark { u8(c.r * 0.55f), u8(c.g * 0.55f), u8(c.b * 0.55f), c.a };
	if (k > 0) r_.gradient(r.x + e, r.y + e, std::max(1.f, (r.w - e * 2) * k), r.h - e * 2, c, dark);
}

bool Skin::button(Rect r, int id, const std::string &label, bool on, bool enabled, int arg)
{
	Button b;
	b.r = r, b.id = id, b.arg = arg, b.enabled = enabled;
	bool hot = enabled && r.has(mx_, my_) && (!s_.touch || pressed_);
	float e = std::max(1.f, std::round(1.2f * S));
	r_.rect(r.x, r.y, r.w, r.h, on ? kAmber : hot ? rgb(0xC09A4C) : rgb(0x5C4A2A));
	r_.gradient(r.x + e, r.y + e, r.w - e * 2, r.h - e * 2, on ? rgb(0x6B4E1E) : hot ? rgb(0x4A3820) : rgb(0x33281B), on ? rgb(0x3E2C10) : rgb(0x1B150E));
	if (!label.empty()) {
		float size = std::min(r.h * 0.5f, 27 * S * (s_.touch ? 1.25f : 1.f));
		float w = t_.width(Font::Bold, size, label);
		if (w > r.w - 12 * S) size *= (r.w - 12 * S) / w;
		t_.draw(Font::Bold, size, r.x + r.w / 2, r.y + (r.h - size * 1.2f) / 2, label, enabled ? (on ? rgb(0xFFF2CC) : kPale) : rgb(0x7A7060), Align::Center);
	}
	buttons_.push_back(b);
	return hot;
}

Button &Skin::iconButton(Rect r, int id, int arg, bool enabled, bool on)
{
	button(r, id, "", on, true, arg);
	buttons_.back().enabled = enabled;
	return buttons_.back();
}

void Skin::slider(Rect r, int id, const std::string &label, float value, float lo, float hi, const std::string &shown)
{
	float size = r.h * 0.42f;
	t_.draw(Font::Body, size, r.x, r.y, label, kPale);
	t_.draw(Font::Bold, size, r.x + r.w, r.y, shown, kAmber, Align::Right);
	float y = r.y + r.h * 0.72f, th = std::max(2.f, 5 * S), k = std::clamp((value - lo) / (hi - lo), 0.f, 1.f);
	r_.rect(r.x, y - th / 2, r.w, th, rgb(0x050403)), r_.rect(r.x, y - th / 2, r.w * k, th, kAmber);
	float d = r.h * 0.19f;
	r_.disc(r.x + r.w * k, y, d + 2 * S, d + 2 * S, rgb(0x1A130A)), r_.disc(r.x + r.w * k, y, d, d, sliderId_ == id ? rgb(0xFFE9A8) : rgb(0xE8C878));
	Button b;
	b.r = { r.x, r.y + r.h * 0.4f, r.w, r.h * 0.6f }, b.id = id;
	buttons_.push_back(b);
}

void Skin::toggle(Rect r, int id, const std::string &label, bool on)
{
	Button b;
	b.r = r, b.id = bToggle, b.arg = id;
	buttons_.push_back(b);
	float size = std::min(r.h * 0.55f, 25 * S * (s_.touch ? 1.2f : 1.f)), h = r.h * 0.56f, w = h * 1.9f, x = r.x + r.w - w, y = r.y + (r.h - h) / 2;
	t_.draw(Font::Body, size, r.x, r.y + (r.h - size * 1.2f) / 2, t_.fit(Font::Body, size, label, r.w - w - 10 * S), kPale);
	r_.rect(x, y, w, h, on ? kAmber : rgb(0x5C4A2A)), r_.rect(x + S * 1.5f, y + S * 1.5f, w - S * 3, h - S * 3, on ? rgb(0x4F6B24) : rgb(0x17120C));
	r_.disc(on ? x + w - h / 2 : x + h / 2, y + h / 2, h * 0.36f, h * 0.36f, on ? rgb(0xF4FFD8) : rgb(0x8C7C60));
}

void Skin::drawTip(const Button &b, float more, float least, const std::function<void(float, float)> &extra)
{
	const float big = (s_.touch ? 29 : 24) * S, mid = (s_.touch ? 24 : 20) * S, W = float(r_.width()), H = float(r_.height());
	const float width = (s_.touch ? 560 : 430) * S;
	std::vector<std::pair<std::string, Color>> lines;
	for (const std::string &part : split(b.tipText, "\n")) {
		bool bad = part[0] == '!';
		for (std::string &l : t_.wrap(Font::Body, mid, bad ? part.substr(1) : part, width)) lines.emplace_back(l, bad ? kBad : kPale);
	}
	float w = std::max(t_.width(Font::Title, big, b.tipTitle), more > 0 ? least : 0.f);
	for (auto &l : lines) w = std::max(w, t_.width(Font::Body, mid, l.first));
	w += 28 * S;
	const float h = big * 1.4f + float(lines.size()) * mid * 1.25f + more + 18 * S;
	float x = std::clamp(b.r.x + b.r.w / 2 - w / 2, 8 * S, std::max(8 * S, W - w - 8 * S)), y = b.r.y - h - 12 * S;
	if (y < 8 * S) y = std::min(H - h - 8 * S, b.r.y + b.r.h + 12 * S);
	frameBox({ x, y, w, h }, true);
	x += 14 * S, y += 8 * S;
	t_.draw(Font::Title, big, x, y, b.tipTitle, kAmber);
	y += big * 1.4f;
	if (more > 0) extra(x, y), y += more;
	for (auto &l : lines) t_.draw(Font::Body, mid, x, y, l.first, l.second), y += mid * 1.25f;
}
