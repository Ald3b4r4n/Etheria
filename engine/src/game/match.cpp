#include "game/match.h"
#include "game/art.h"
#include "game/lang.h"

#include <atomic>
#include <filesystem>
#include <thread>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#ifdef __GNUC__
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "stb/stb_image_write.h"

namespace fs = std::filesystem;

Goal goalOf(const std::string &name)
{
	static const std::pair<const char *, Goal> all[] = { { "pitched battle", Goal::Pitched }, { "assassins", Goal::Assassins }, { "raze buildings", Goal::Raze },
		{ "kill armies", Goal::KillArmies }, { "fortress", Goal::Fortress }, { "razefest", Goal::RazeFest }, { "slugfest", Goal::SlugFest }, { "king of the castle", Goal::King },
		{ "merchants", Goal::Merchants }, { "against the horde", Goal::Horde }, { "battle of the titans", Goal::Titans }, { "capture the flag", Goal::Flags } };
	for (auto &[n, g] : all)
		if (lower(name) == n) return g;
	return Goal::Standard;
}

namespace {
/// "CÓDIGO:nível:experiência:marca:nome|CÓDIGO:..."
std::vector<Troop> readTroops(const std::string &s)
{
	std::vector<Troop> out;
	for (const std::string &part : split(s, "|")) {
		Troop t;
		size_t at = 0;
		std::string f[4];
		for (std::string &v : f) {
			size_t e = part.find(':', at);
			v = part.substr(std::min(at, part.size()), e == std::string::npos ? std::string::npos : e - at);
			at = e == std::string::npos ? part.size() : e + 1;
		}
		t.code = Code(f[0]), t.level = std::clamp(atoi(f[1].c_str()), 0, 20), t.xp = std::max(0, atoi(f[2].c_str())), t.tag = std::clamp(atoi(f[3].c_str()), 0, 999), t.name = part.substr(at);
		if (out.size() < 200) out.push_back(t);
	}
	return out;
}
} // namespace

void writeHero(Ini &i, const std::string &h, const HeroSetup &s, const Ent *now)
{
	auto list = [](const auto &all) {
		std::string t;
		for (auto v : all) t += (t.empty() ? "" : ",") + std::to_string(int(v));
		return t;
	};
	i.set(h + "level", now ? int(now->level) : s.level), i.set(h + "xp", now ? now->xp : s.xp), i.set(h + "points", now ? int(now->points) : s.points);
	for (size_t k = 0; k < kAttrs; k++) i.set(h + "attr" + std::to_string(k), now ? now->attr[k] : s.attr[k]);
	if (s.race >= 0 && size_t(s.race) < races().size()) i.set(h + "race", std::string(1, races()[size_t(s.race)].letter));
	if (s.cls >= 0) i.set(h + "class", HeroBook::get().ids[size_t(s.cls)]);
	i.set(h + "skills", writeSkills(s.skills)), i.set(h + "skillpoints", s.skillPoints); // as magias da trapaça (omni) ficam só na partida
	i.set(h + "worn", list(s.pack.worn)), i.set(h + "bag", list(s.pack.bag)), i.set(h + "potions", list(s.pack.potions));
}

void readHero(const Ini &i, const std::string &h, HeroSetup &s)
{
	s.name = i.str(h + "name");
	s.level = std::clamp(i.num(h + "level", 1), 1, kMaxHeroLevel);
	s.xp = std::max(0, i.num(h + "xp", 0));
	s.points = std::clamp(i.num(h + "points", 0), 0, 250), s.skillPoints = std::clamp(i.num(h + "skillpoints", 0), 0, 9999);
	for (size_t k = 0; k < kAttrs; k++) s.attr[k] = u8(std::clamp(i.num(h + "attr" + std::to_string(k), 0), 0, 99)); // zero: os da raça e da classe
	if (const std::string race = i.str(h + "race"); !race.empty()) s.race = raceOf(char(toupper(u8(race[0]))));
	const auto &ids = HeroBook::get().ids;
	if (const auto it = std::find(ids.begin(), ids.end(), i.str(h + "class")); it != ids.end()) s.cls = int(it - ids.begin());
	if (s.race >= 0) s.skills = HeroBook::get().skillsOf(races()[size_t(s.race)].letter, s.cls), readSkills(s.skills, i.str(h + "skills"));
	auto list = [&](const char *key, auto &all, int most) {
		size_t n = 0;
		for (const std::string &v : split(i.str(h + key), ","))
			if (n < all.size()) all[n++] = std::remove_reference_t<decltype(all[0])>(std::clamp(atoi(v.c_str()), 0, most));
	};
	const u8 fresh = s.pack.potions[kHealing]; // com quantas todo herói começa
	list("worn", s.pack.worn, 9999), list("bag", s.pack.bag, 9999), list("potions", s.pack.potions, 99);
	s.pack.potions[kHealing] = std::max(s.pack.potions[kHealing], fresh); // as que sobram ficam; as gastas voltam a cada batalha
	size_t b = 0;
	for (const std::string &v : split(i.str(h + "bonus"), ","))
		if (b < size_t(kHeroBonuses)) s.bonus[b++] = i16(std::clamp(atoi(v.c_str()), -500, 500));
	b = 0;
	for (const std::string &v : split(i.str(h + "gifts"), ",")) // "100:3": pontos de habilidade que a campanha deu
		if (int id = 0, points = 0; b < s.gifts.size() && sscanf(v.c_str(), "%d:%d", &id, &points) == 2 && id > 0 && id < kSkills) s.gifts[b++] = { u8(id), 1, u8(std::clamp(points, 0, kMaxSkill)) };
	s.omni = i.num(h + "omni", 0);
}

MatchConfig readMatch(const Ini &m, const Ini &own)
{
	MatchConfig c;
	c.quest = { m.str("campaign"), m.str("slot"), m.str("title"), m.str("text") };
	c.guest = !c.quest.on() && m.num("guest", 0), c.prize = std::clamp(m.num("prize", 0), 0, 1000);
	const bool carried = c.quest.on() || c.guest; // na campanha o herói vem junto com a batalha
	c.port = m.num("net.port"), c.token = m.str("net.token");
	const Ini &hero = carried ? m : own;
	const std::string h = carried ? "hero." : "";
	c.map = m.str("map"), c.load = m.str("load"), c.portrait = std::clamp(m.num("portrait", -1), -1, 99);
	GameSetup &g = c.setup;
	g.resources = std::clamp(m.num("resources", 500), 0, 20000);
	g.heroes = m.num("heroes", 1), g.explored = m.num("explored", 0);
	g.seed = u32(m.num("seed", 1));
	g.wild = m.num("wild", 1), g.scripted = m.num("scripted", 0), g.castles = m.num("castles", 1), g.fog = m.num("fog", 1);
	g.goal = goalOf(m.str("victory"));
	Options &o = g.options;
	o.quests = m.num("quests", 1), o.chests = m.num("chests", 1), o.maxKeep = u8(std::clamp(m.num("maxkeep", 4), 0, 4)), o.bans = u8(std::clamp(m.num("bans", 0), 0, 63));
	o.toughTowers = m.num("toughtowers", 0), o.startTowers = m.num("starttowers", 0), o.toughStart = m.num("toughstart", 0), o.weather = m.num("weather", 0);
	o.aiQuits = m.num("aiquits", !c.quest.on()), o.target = std::clamp(m.num("target", o.target), 100, 20000);
	for (int i = 0; i < kMaxPlayers; i++) {
		PlayerSetup &p = g.players[size_t(i)];
		const std::string k = "p" + std::to_string(i) + ".";
		std::string ctl = m.str(k + "ctl", "closed");
		p.ctl = ctl == "human" ? Ctl::Human : ctl == "ai" ? Ctl::Ai : Ctl::Closed;
		std::string race = m.str(k + "race", "H");
		p.race = std::max(0, raceOf(char(toupper(u8(race.empty() ? 'H' : race[0])))));
		p.team = m.num(k + "team", i), p.color = std::clamp(m.num(k + "color", i), 0, 7), p.level = std::clamp(m.num(k + "level", 1), 0, 5);
		p.name = m.str(k + "name", raceTitle(races()[size_t(p.race)].letter, races()[size_t(p.race)].name));
		const std::string mind = m.str(k + "mind");
		p.mind = mind == "still" ? Mind::Still : mind == "march" ? Mind::March : Mind::Normal;
		p.noHero = m.num(k + "nohero", 0), p.resources = std::clamp(m.num(k + "resources", -1), -1, 20000), p.points = std::clamp(m.num(k + "points", 0), 0, 200);
		p.troops = readTroops(m.str(k + "troops"));
		if (p.ctl == Ctl::Ai) p.hero.level = std::clamp(m.num(k + "hero", 1 + p.level * 2), 1, kMaxHeroLevel), p.hero.name = m.str(k + "heroname");
		if (p.ctl != Ctl::Human) continue;
		if (c.port) { // em rede há vários: cada herói vem com o lado dele
			readHero(m, k + "hero.", p.hero);
			continue;
		}
		c.me = i;
		readHero(hero, h, p.hero);
	}
	if (c.port) c.me = std::clamp(m.num("net.me"), 0, kMaxPlayers - 1), g.scripted = false;
	return c;
}

GameSetup setupOn(const Scenario &map, const MatchConfig &m)
{
	GameSetup g = m.setup;
	g.scripted |= m.map[0] == '@' && fixedSides(map);
	return g;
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
	// Os mapas do jogador, e os que chegaram pela rede (a marca do arquivo é o nome deles).
	for (const auto &[dir, mark] : { std::pair { "/maps/", "@" }, { "/maps/net/", "@NET-" } })
		for (auto &d : fs::directory_iterator(fs::path(user + dir), ec))
			if (const std::string n = d.path().filename().string(); d.is_regular_file(ec) && n.size() > 4 && upper(n.substr(n.size() - 4)) == ".SCN") vfs.addOwn(mark + n, user + dir + n);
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
			p[3] = v == kPixClear || s.veil[v] ? 0 : 255;
		}
	return png(path, side, side, out);
}
} // namespace

namespace {
/// Folhas da campanha: o magenta do original vira transparência.
void sheetPng(const Vfs &vfs, const std::string &name, const std::string &path, bool key)
{
	Image im = decodeImage(vfs.read(name), key);
	if (im) png(path, im.w, im.h, im.rgba);
}
/// O herói andando, para o mapa da campanha.
void walkPng(const Vfs &vfs, const UnitDef &u, bool remade, const std::string &path)
{
	if (Image im = Art::strip(vfs, u.art, u.anims, remade); im) png(path, im.w, im.h, im.rgba);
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
	fs::create_directories(fs::path(out + "/units"), ec), fs::create_directories(fs::path(out + "/campaign"), ec);
	fs::create_directories(fs::path(out + "/portraits"), ec), fs::create_directories(fs::path(out + "/sounds"), ec);
	std::vector<std::pair<std::string, const UnitDef *>> walkers;
	std::string j = fmt("{\n\"version\": 4,\n\"mark\": \"%016llx\",\n\"races\": [\n", static_cast<unsigned long long>(rules.mark()));
	bool first = true;
	for (size_t i = 0; i < races().size(); i++) {
		const RaceInfo &r = races()[i];
		Code hero = rules.heroOf(int(i)), keep = rules.keepOf(int(i));
		int h = rules.unit(hero), k = rules.build(keep);
		if (h < 0 || k < 0) continue;
		std::string id(1, r.letter);
		portraitPng(vfs, rules.units[size_t(h)].art, out + "/races/" + id + ".png");
		portraitPng(vfs, rules.builds[size_t(k)].art, out + "/races/" + id + "_keep.png");
		walkers.emplace_back(id, rules.units.data() + h);
		std::string army;
		int n = 0;
		for (bool own : { true, false }) // primeiro as que levam a letra da raça
			for (int t : rules.troopsOf(int(i)))
				if (const UnitDef &u = rules.units[size_t(t)]; (u.race == int(i)) == own && World::enlists(u) && !(u.abilities & kBuilder) && n < 8) army += (n++ ? ", " : "") + json(u.name);
		j += std::string(first ? "" : ",\n") + "{\"id\": " + json(id) + ", \"name\": " + json(r.name) + ", \"hero\": " + json(rules.units[size_t(h)].name) + ", \"units\": [" + army + "]}";
		first = false;
	}
	// O que o herói pode ser: os nomes; os números o aplicativo lê de shared/heroes.txt.
	HeroNames names;
	names.load(vfs);
	const auto words = [&](const char *key, const std::vector<std::string> &all) {
		std::string t;
		for (const std::string &s : all) t += (t.empty() ? "" : ", ") + json(s);
		j += std::string("\n],\n\"") + key + "\": [" + t;
	};
	words("classes", names.classes), words("skills", names.skills), words("schools", names.schools);
	std::vector<std::string> title, text;
	for (const auto &s : names.spells) title.push_back(s.name), text.push_back(s.desc);
	words("spells", title), words("spelltexts", text);
	j += "\n],\n\"army\": [\n";
	// As folhas do herói andando são a parte demorada: saem em paralelo com o resto.
	std::atomic<size_t> next { 0 };
	std::vector<std::thread> crew;
	for (int n = std::clamp(int(std::thread::hardware_concurrency()) - 2, 1, 4); n > 0; n--)
		crew.emplace_back([&] {
			for (size_t i; (i = next++) < walkers.size() * 2;) {
				const auto &[race, u] = walkers[i / 2];
				walkPng(vfs, *u, i % 2, out + "/campaign/walk_" + race + (i % 2 ? "_new.png" : ".png"));
			}
		});
	first = true;
	for (const UnitDef &u : rules.units) {
		if (u.hero) continue;
		// Quem não luta e os titãs não entram no exército da campanha: ficam sem pontos.
		const bool fights = !u.titan && u.damage > 0 && !(u.abilities & kBuilder && u.buildSkill >= 8) && u.anims[kStand].present;
		std::string of; // as raças que podem levá-la
		for (size_t r = 0; World::enlists(u) && r < races().size(); r++)
			for (int t : rules.troopsOf(int(r)))
				if (rules.units.data() + t == &u) of += (of.empty() ? "" : ",") + std::to_string(r);
		portraitPng(vfs, u.art, out + "/units/" + u.code.str() + ".png");
		j += std::string(first ? "" : ",\n") + "{\"code\": " + json(u.code.str()) + ", \"name\": " + json(u.name) + ", \"races\": " + json(of) + ", \"points\": " + std::to_string(fights ? World::pointsOf(u) : 0) + "}";
		first = false;
	}
	j += "\n],\n\"maps\": [\n";
	first = true;
	std::vector<std::string> files = vfs.withSuffix(".SCN");
	std::erase_if(files, [](const std::string &f) { return f[0] == '@'; }); // os do jogador, o aplicativo lê sozinho
	std::sort(files.begin(), files.end());
	for (const std::string &f : files) {
		Scenario s;
		const Bytes raw = vfs.read(f);
		if (!loadScenarioHeader(raw, s) || s.players < 2) continue;
		Mark sum;
		sum(std::string_view(reinterpret_cast<const char *>(raw.data()), raw.size()));
		if (s.minimap.size() >= 128 * 128 * 3) {
			Bytes px(128 * 128 * 4, 255);
			for (size_t i = 0; i < 128 * 128; i++)
				for (size_t c = 0; c < 3; c++) px[i * 4 + c] = s.minimap[i * 3 + c];
			png(out + "/maps/" + f + ".png", 128, 128, px);
		}
		j += std::string(first ? "" : ",\n") + "{\"file\": " + json(f) + ", \"name\": " + json(s.name) + ", \"players\": " + std::to_string(s.players) + ", \"w\": " + std::to_string(s.w) + ", \"h\": " + std::to_string(s.h) + fmt(", \"mark\": \"%016llx\"", static_cast<unsigned long long>(sum.v));
		if (s.name.rfind("C_", 0) == 0 || f.rfind("C_", 0) == 0) {
			std::string seats;
			for (size_t i = 0; i < s.starts.size(); i++)
				if (const MapStart &p = s.starts[i]; p.active)
					seats += fmt("%s%d,%d,%d,%d,%d,%d,%d", seats.empty() ? "" : "|", int(i), p.race, p.team, p.resources, p.ai, int(p.noHero), int(p.noRetinue));
			j += ", \"seats\": " + json(seats);
		}
		j += "}";
		first = false;
	}
	j += "\n]\n}\n";
	for (const char *n : { "MainMenu.bmp", "NewLoadingScreen.bmp" })
		if (Image im = decodeImage(vfs.read(n), false)) png(out + "/art/" + lower(std::string(n, strlen(n) - 4)) + ".png", im.w, im.h, im.rgba);
	for (const char *n : { "WorldMap", "CampaignLocation", "CampaignMercenaries", "CampaignXP", "Items" })
		sheetPng(vfs, std::string(n) + ".bmp", out + "/campaign/" + lower(n) + ".png", strcmp(n, "WorldMap") != 0);
	for (std::thread &t : crew) t.join();
	for (int i = 0; i < 100; i++)
		if (const std::string n = fmt("Portrait%02d.bmp", i); vfs.has(n)) sheetPng(vfs, n, out + fmt("/portraits/%02d.png", i), false);
	// Os sons do mapa da campanha original.
	for (const char *n : { "Land", "Sail", "Ambush", "Merchant", "Tavern", "Message", "Battle", "Retinue", "XP" })
		if (const Bytes b = vfs.read(std::string(n) + ".wav"); !b.empty()) writeFile(out + "/sounds/" + lower(n) + ".wav", b.data(), b.size());
	return writeFile(out + "/catalog.json", j.data(), j.size());
}
