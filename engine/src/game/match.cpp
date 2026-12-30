#include "game/match.h"
#include "game/art.h"
#include "game/lang.h"

#include <filesystem>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#ifdef __GNUC__
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "stb/stb_image_write.h"

namespace fs = std::filesystem;

MatchConfig readMatch(const Ini &m, const Ini &hero)
{
	MatchConfig c;
	c.map = m.str("map"), c.load = m.str("load");
	GameSetup &g = c.setup;
	g.resources = std::clamp(m.num("resources", 500), 0, 20000);
	g.heroes = m.num("heroes", 1), g.explored = m.num("explored", 0);
	g.seed = u32(m.num("seed", 1));
	for (int i = 0; i < kMaxPlayers; i++) {
		PlayerSetup &p = g.players[size_t(i)];
		const std::string k = "p" + std::to_string(i) + ".";
		std::string ctl = m.str(k + "ctl", "closed");
		p.ctl = ctl == "human" ? Ctl::Human : ctl == "ai" ? Ctl::Ai : Ctl::Closed;
		std::string race = m.str(k + "race", "H");
		p.race = std::max(0, raceOf(char(toupper(u8(race.empty() ? 'H' : race[0])))));
		p.team = m.num(k + "team", i), p.color = std::clamp(m.num(k + "color", i), 0, 7), p.level = std::clamp(m.num(k + "level", 1), 0, 3);
		p.name = m.str(k + "name", raceTitle(races()[size_t(p.race)].letter, races()[size_t(p.race)].name));
		if (p.ctl == Ctl::Ai) p.hero.level = 1 + p.level * 2;
		if (p.ctl != Ctl::Human) continue;
		c.me = i;
		p.hero.name = hero.str("name");
		p.hero.level = std::clamp(hero.num("level", 1), 1, kMaxHeroLevel);
		p.hero.xp = std::max(0, hero.num("xp", 0));
		p.hero.points = std::clamp(hero.num("points", 0), 0, 250);
		for (int a = 0; a < kAttrs; a++) p.hero.attr[size_t(a)] = u8(std::clamp(hero.num("attr" + std::to_string(a), 3), 1, 99));
	}
	return c;
}

bool openData(Vfs &vfs, const std::string &data, const std::string &user)
{
	if (!vfs.open(data)) return false;
	std::error_code ec;
	std::vector<std::string> mods;
	for (auto &d : fs::directory_iterator(fs::path(user + "/mods"), ec))
		if (d.is_directory(ec) && !fs::exists(d.path() / "desligado", ec)) mods.push_back(user + "/mods/" + d.path().filename().string());
	std::sort(mods.begin(), mods.end());
	for (auto &m : mods) vfs.addMod(m), logf("mod: %s", m.c_str());
	return true;
}

namespace {
std::string json(const std::string &s)
{
	std::string o = "\"";
	for (char c : s) {
		if (c == '"' || c == '\\') o += '\\', o += c;
		else if (u8(c) < 32) o += ' ';
		else o += c;
	}
	return o + "\"";
}
bool png(const std::string &path, int w, int h, const Bytes &rgba)
{
	int n = 0;
	unsigned char *p = stbi_write_png_to_mem(rgba.data(), w * 4, w, h, 4, &n);
	if (!p) return false;
	bool ok = writeFile(path, p, size_t(n));
	free(p);
	return ok;
}
/// O retrato grande de uma unidade, na cor do time 0.
bool portraitPng(const Vfs &vfs, Code art, const std::string &path)
{
	Sheet s;
	if (!decodeRle(vfs.read(art.str() + "I.RLE"), s)) return false;
	trimFringe(s);
	const int side = std::min({ art[0] == 'B' ? 140 : 144, s.w, s.h });
	Bytes out(size_t(side * side * 4));
	for (int y = 0; y < side; y++)
		for (int x = 0; x < side; x++) {
			u8 v = s.pix[size_t(y * s.w + x)];
			u16 c = s.pal[0][v];
			int r = (c >> 11 & 31) * 255 / 31, g = (c >> 5 & 63) * 255 / 63, b = (c & 31) * 255 / 31;
			if (r < 12 && b < 12 && g >= 24) { // cor do time
				int k = g;
				r = int(kTeamRgb[0] >> 16 & 255) * k / 235, g = int(kTeamRgb[0] >> 8 & 255) * k / 235, b = int(kTeamRgb[0] & 255) * k / 235;
			}
			u8 *p = &out[size_t(y * side + x) * 4];
			p[0] = u8(std::min(r, 255)), p[1] = u8(std::min(g, 255)), p[2] = u8(std::min(b, 255));
			p[3] = v == kPixClear || (s.shadowed && v >= kPixShadow) ? 0 : 255;
		}
	return png(path, side, side, out);
}
} // namespace

bool exportCatalog(const std::string &data, const std::string &user, const std::string &out, std::string &error)
{
	Vfs vfs;
	Rules rules;
	if (!openData(vfs, data, user)) {
		error = vfs.error;
		return false;
	}
	if (!rules.load(vfs)) {
		error = rules.error;
		return false;
	}
	std::error_code ec;
	fs::create_directories(fs::path(out + "/maps"), ec), fs::create_directories(fs::path(out + "/races"), ec), fs::create_directories(fs::path(out + "/art"), ec);
	std::string j = "{\n\"version\": 1,\n\"races\": [\n";
	bool first = true;
	for (size_t i = 0; i < races().size(); i++) {
		const RaceInfo &r = races()[i];
		Code hero = rules.heroOf(int(i)), keep = rules.keepOf(int(i));
		int h = rules.unit(hero), k = rules.build(keep);
		if (h < 0 || k < 0) continue;
		std::string id(1, r.letter);
		portraitPng(vfs, rules.units[size_t(h)].art, out + "/races/" + id + ".png");
		portraitPng(vfs, rules.builds[size_t(k)].art, out + "/races/" + id + "_keep.png");
		std::string army;
		int n = 0;
		for (const UnitDef &u : rules.units)
			if (u.race == int(i) && !u.hero && !(u.abilities & kBuilder) && n < 8) army += (n++ ? ", " : "") + json(u.name);
		j += std::string(first ? "" : ",\n") + "{\"id\": " + json(id) + ", \"name\": " + json(r.name) + ", \"hero\": " + json(rules.units[size_t(h)].name) + ", \"units\": [" + army + "]}";
		first = false;
	}
	j += "\n],\n\"maps\": [\n";
	first = true;
	std::vector<std::string> files = vfs.withSuffix(".SCN");
	std::sort(files.begin(), files.end());
	for (const std::string &f : files) {
		Scenario s;
		if (!loadScenarioHeader(vfs.read(f), s) || s.players < 2) continue;
		if (s.minimap.size() >= 128 * 128 * 3) {
			Bytes px(128 * 128 * 4, 255);
			for (size_t i = 0; i < 128 * 128; i++)
				for (size_t c = 0; c < 3; c++) px[i * 4 + c] = s.minimap[i * 3 + c];
			png(out + "/maps/" + f + ".png", 128, 128, px);
		}
		j += std::string(first ? "" : ",\n") + "{\"file\": " + json(f) + ", \"name\": " + json(s.name) + ", \"players\": " + std::to_string(s.players) + ", \"w\": " + std::to_string(s.w) + ", \"h\": " + std::to_string(s.h) + "}";
		first = false;
	}
	j += "\n]\n}\n";
	for (const char *n : { "MainMenu.bmp", "NewLoadingScreen.bmp" })
		if (Image im = decodeImage(vfs.read(n), false)) png(out + "/art/" + lower(std::string(n, strlen(n) - 4)) + ".png", im.w, im.h, im.rgba);
	return writeFile(out + "/catalog.json", j.data(), j.size());
}
