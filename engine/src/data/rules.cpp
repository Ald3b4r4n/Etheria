#include "data/rules.h"

#include "data/pack.h"

#include <bit>

std::vector<RaceInfo> &races()
{
	static std::vector<RaceInfo> all {
		{ 'H', "Knights", "Knight", {} }, { 'D', "Dwarves", "Dwarf", {} }, { 'U', "Undead", "Undead", {} }, { 'B', "Barbarians", "Barbarian", {} },
		{ 'M', "Minotaurs", "Minotaur", {} }, { 'O', "Orcs", "Orc", {} }, { 'E', "High Elves", "HighElf", {} }, { 'W', "Wood Elves", "WoodElf", {} },
		{ 'K', "Dark Elves", "DarkElf", {} }, { 'F', "Fey", "Fey", {} }, { 'A', "Dark Dwarves", "DarkDwarf", {} }, { 'V', "Daemons", "Daemon", {} },
		{ 'P', "The Empire", "Empire", "APHX" }, { 'L', "Ssrathi", "Ssrathi", {} }, { 'R', "The Swarm", "Swarm", {} }, { 'G', "Plaguelords", "Plaguelords", "AHH1" },
	};
	return all;
}

int raceOf(char letter)
{
	for (size_t i = 0; i < races().size(); i++)
		if (races()[i].letter == letter) return int(i);
	return -1;
}

namespace {
struct ResearchCost {
	const char *code;
	int cost[4];
	int time;
};
constexpr ResearchCost kResearch[] = {
#include "data/research_costs.inc"
};

u64 key(int race, Code c) { return u64(u32(race + 1)) << 32 | c.v; }

/// Corta "[NOME] ... [OUTRA]" de um .cfg e devolve as linhas sem comentário.
std::vector<std::string> section(const std::string &text, const char *name)
{
	std::vector<std::string> out;
	size_t at = text.find(std::string("[") + name + "]");
	if (at == std::string::npos) return out;
	at = text.find('\n', at);
	while (at != std::string::npos && ++at < text.size()) {
		size_t end = text.find('\n', at);
		std::string line = trim(std::string_view(text).substr(at, end == std::string::npos ? end : end - at));
		if (!line.empty() && line[0] == '[') break;
		if (!line.empty() && line.compare(0, 2, "//")) out.push_back(line);
		at = end;
	}
	return out;
}

bool contains(const std::string &s, const char *what) { return s.find(what) != std::string::npos; }

/// "KNIGHT LORDS" -> "KNIGHT LORD"; "DWARVES" -> "DWARF".
std::string singular(std::string w)
{
	auto ends = [&](const char *s) { size_t n = strlen(s); return w.size() > n && !w.compare(w.size() - n, n, s); };
	if (ends("DWARVES")) return w.substr(0, w.size() - 3) + "F";
	if (ends("SHAMEN")) return w.substr(0, w.size() - 3) + "MAN";
	if (ends("WOLFRIDERS")) return "WOLF RIDER";
	if (ends("PEGASI")) return w.substr(0, w.size() - 1) + "US";
	if (ends("SUCCUBI")) return w.substr(0, w.size() - 1) + "US";
	if (ends("LICHES")) return w.substr(0, w.size() - 1);
	if (w == "ZOMBIES" || w == "PIXES") return w == "PIXES" ? "PIXIE" : "ZOMBIE";
	if (w == "EYES" || ends(" EYES")) return w.substr(0, w.size() - 1);
	if (ends("IES")) return w.substr(0, w.size() - 3) + "Y";
	if (ends("XES")) return w.substr(0, w.size() - 2);
	if (ends("S") && !ends("SS")) return w.substr(0, w.size() - 1);
	return w;
}
} // namespace

std::string Rules::help(Code c, const char *field) const
{
	auto it = help_.find(c.str() + "_" + field);
	return it == help_.end() ? "" : it->second;
}

bool Rules::load(const Vfs &vfs)
{
	races().resize(16);
	std::string h = vfs.text("Help.cfg") + "\n" + vfs.modText("Help.cfg");
	size_t at = 0;
	while (at < h.size()) {
		size_t end = h.find('\n', at);
		if (end == std::string::npos) end = h.size();
		std::string_view line(h.data() + at, end - at);
		size_t close = line.find(']');
		if (!line.empty() && line[0] == '[' && close != std::string_view::npos && close == 10) {
			std::string k(line.substr(1, 9));
			for (int i = 0; i < 4; i++) k[size_t(i)] = char(toupper(k[size_t(i)]));
			help_[k] = latin1ToUtf8(trim(line.substr(close + 1)));
		}
		at = end + 1;
	}
	loadUnits(vfs);
	loadBuilds(vfs);
	loadTables(vfs);
	loadTechs();
	loadMods(vfs);
	// Raças cujo construtor sai de outro prédio ficariam sem saída se perdessem todos: o castelo
	// também os treina. É uma adaptação deste motor.
	for (int race = 0; race < int(races().size()); race++) {
		const Code worker = builderOf(race);
		if (!worker) continue;
		for (int level = 0; level < 5; level++) {
			auto it = products_.find(key(race, keepOf(race, level)));
			if (it == products_.end()) continue;
			auto &items = it->second.items;
			if (std::any_of(items.begin(), items.end(), [&](const ProductItem &i) { return i.code == worker; })) continue;
			items.push_back({ worker, kItemUnit, 9, false });
		}
	}
	sortTroops();
	loot.load(vfs);
	if (units.size() < 150 || builds.size() < 200 || techs.size() < 200) error = "tabelas de regras incompletas";
	return error.empty();
}

void Rules::loadUnits(const Vfs &vfs)
{
	std::string cfg = vfs.text("Army.cfg");
	auto parse = [&](const char *sec, bool hero) {
		for (auto &line : section(cfg, sec)) {
			auto f = split(line);
			if (f.size() < 5 || f[1].size() != 4) continue;
			Bytes d = vfs.read(f[1] + ".ARM");
			if (d.size() < 0x10C) continue;
			UnitDef u;
			u.code = u.art = Code(f[1]);
			const std::string &st = f[2]; // tamanho, alinhamento, raça, "-", L/A/F, I/C, A(vançado), M(íssil)
			std::string s8 = st + "--------";
			u.size = s8[0];
			u.align = s8[1];
			u.race = raceOf(s8[2]);
			u.titan = s8[3] == 'T';
			u.infantry = s8[5] == 'I';
			u.cavalry = s8[5] == 'C';
			u.mechanical = s8[2] == 'C';
			u.advanced = s8[6] == 'A';
			u.missile = s8[7] == 'M';
			u.hero = hero;
			for (int i = 0; i < 16 && i < int(f[3].size()); i++)
				if (f[3][size_t(i)] != '-') u.cacheRaces |= 1u << i;
			if (f[4].size() == 6 && f[4][0] != '-') u.projectile = Code(std::string_view(f[4]).substr(2));
			u.general = f.size() > 8 && f[8] == "G";
			auto w = [&](int o) { return int(rds16(&d[size_t(o)])); };
			u.layer = d[5];
			u.time = std::max(1, w(0x1C));
			u.combat = w(0x1E);
			u.speed = w(0x20);
			u.resist = w(0x22);
			u.life = std::max(1, w(0x24));
			u.view = w(0x26);
			u.armor = w(0x28);
			u.damage = w(0x32);
			u.damageType = w(0x34);
			u.range = w(0x36);
			u.foot = std::max<int>(1, d[0x38]);
			u.cost = { w(0x5E), w(0x60), w(0x62), w(0x64) };
			u.buildSkill = w(0x6C);
			u.xpValue = std::max(1, w(0xCA));
			u.targets = w(0x100);
			u.name = help(u.code, "Name");
			if (u.name.empty()) {
				size_t dash = line.rfind(" - ");
				u.name = trim(dash == std::string::npos ? f[1] : line.substr(dash + 3));
			}
			u.dragon = u.xpValue >= 20 && !u.titan;
			u.ghost = u.name == "WRAITH" || u.name == "SHADOW";
			u.desc = help(u.code, "Desc");
			u.abilitiesText = help(u.code, "Lin2");
			u.targetText = help(u.code, "Lin3");
			std::string a = lower(u.abilitiesText);
			auto flag = [&](const char *t, u32 bit) { if (contains(a, t)) u.abilities |= bit; };
			flag("ignore armor", kIgnoreArmor);
			flag("ignores enemy armor", kIgnoreArmor);
			flag("causes terror", kTerror);
			flag("causes fear", kFear);
			flag("causes awe", kAwe);
			flag("causes chaos", kChaos);
			flag("poison", kPoison);
			flag("disease", kDisease);
			flag("splash", kSplash);
			flag("multiple enemies", kSplash);
			flag("convert", kConverter);
			flag("vampirism", kVampirism);
			flag("fast attack speed", kFastAttack);
			flag("slow attack speed", kSlowAttack);
			flag("critical hit", kDoubleCrit);
			flag("resistant to normal missiles", kResistMissile);
			flag("resistant to missiles", kResistMissile);
			flag("mines to increase", kMiner);
			if (contains(a, "build skill")) u.abilities |= kBuilder;
			if (u.general || hero) u.abilities |= kConverter;
			for (auto [word, mul] : { std::pair { "double damage vs", 2 }, { "triple damage vs", 3 }, { "quadruple damage vs", 4 } }) {
				size_t p = a.find(word);
				if (p == std::string::npos) continue;
				std::string who = a.substr(p + strlen(word));
				who = who.substr(0, who.find(','));
				u.vsMul = mul;
				if (contains(who, "building")) u.vs = kVsBuildings;
				else if (contains(who, "cavalry")) u.vs = kVsCavalry;
				else if (contains(who, "large")) u.vs = kVsLarge;
				else if (contains(who, "small")) u.vs = kVsSmall;
				else if (contains(who, "hero")) u.vs = kVsHero;
				else if (contains(who, "evil")) u.vs = kVsEvil;
				else if (contains(who, "good")) u.vs = kVsGood;
				else if (contains(who, "dwar")) u.vs = kVsRace, u.vsRace = 1;
				else if (contains(who, "ork") || contains(who, "orc")) u.vs = kVsRace, u.vsRace = 5;
				else u.vsMul = 1;
			}
			decodeAni(vfs.read(f[1] + ".ANI"), u.anims);
			if (u.life <= 1 && !u.hero) continue;
			if (unitIdx.count(u.code)) continue; // o Army.cfg repete o AOKX
			unitIdx[u.code] = int(units.size());
			units.push_back(std::move(u));
		}
	};
	parse("ARMIES", false);
	parse("HEROES", true);
}

void Rules::loadBuilds(const Vfs &vfs)
{
	std::string cfg = vfs.text("Building.cfg");
	for (auto &line : section(cfg, "BUILDINGS")) {
		auto f = split(line);
		if (f.size() < 10 || f[1].size() != 4) continue;
		Bytes d = vfs.read(f[1] + ".BUI");
		if (d.size() < 0x76) continue;
		BuildDef b;
		b.code = b.art = Code(f[1]);
		b.level = f[2].size() == 2 ? f[2][1] - '0' : 0;
		if (f[5].size() == 6 && f[5][0] != '-') b.projectile = Code(std::string_view(f[5]).substr(2));
		b.armyLimit = f[9] == "-" ? 0 : atoi(f[9].c_str());
		if (f.size() > 11) b.garrison = f[11] != "-";
		if (f.size() > 12) b.lair = f[12] != "-";
		if (f.size() > 13) b.shop = f[13] == "S";
		b.shrine = b.code == Code("BMSH") || b.code == Code("BZMA");
		b.temple = f[1][0] == 'B' && f[1][1] == 'T';
		b.flag = b.code == kFlag;
		b.eyrie = contains(upper(line), "EYRIE");
		auto w = [&](int o) { return int(rds16(&d[size_t(o)])); };
		b.time = std::max(1, w(0x1A));
		b.cost = { w(0x1C), w(0x1E), w(0x20), w(0x22) };
		b.combat = w(0x24);
		b.armor = w(0x28);
		b.life = std::max(1, w(0x2A));
		b.view = std::clamp(w(0x2C), 4, 14);
		b.convert = std::max(5, w(0x2E));
		b.damage = w(0x38);
		b.damageType = w(0x3A);
		b.range = w(0x3C);
		b.w = std::clamp<int>(d[0x3E], 1, 16);
		b.h = std::clamp<int>(d[0x3F], 1, 16);
		for (int i = 0; i < 16; i++) b.freeMask[size_t(i)] = rd16(&d[size_t(0x40 + i * 2)]);
		b.keep = f[1][0] == 'B' && f[1][1] == 'K';
		b.tower = b.damage > 0 && b.range > 0;
		b.wall = f[1].compare(0, 2, "BW") == 0 && !b.tower;
		b.name = help(b.code, "Name");
		if (b.name.empty()) b.name = help(b.code, "Lin1");
		b.name = b.name.substr(0, b.name.find("  ("));
		if (b.name.empty()) {
			std::vector<std::string> tail(f.begin() + std::min<long>(14, long(f.size())), f.end());
			for (auto &t : tail) b.name += (b.name.empty() ? "" : " ") + t;
		}
		b.desc = help(b.code, "Desc");
		b.info = help(b.code, "Lin2");
		b.targetText = help(b.code, "Lin3");
		if (f[1][0] == 'B' && f[1][1] == 'R' && strchr("GMSC", f[1][2]) && isdigit(u8(f[1][3]))) {
			b.mine = f[1][2] == 'G' ? kGold : f[1][2] == 'M' ? kMetal : f[1][2] == 'S' ? kStone : kCrystal;
			b.mineLevel = f[1][3] - '0';
		}
		decodeAni(vfs.read(f[1] + ".ANI"), b.anims);
		buildIdx[b.code] = int(builds.size());
		builds.push_back(std::move(b));
	}
}

void Rules::loadTables(const Vfs &vfs)
{
	readTables(vfs.text("Building.cfg"));
	readTables(vfs.modText("Building.cfg"));
}

void Rules::readTables(const std::string &cfg)
{
	for (auto &line : section(cfg, "PRODUCTION")) {
		auto f = split(line);
		int race = f.size() > 2 ? raceOf(f[1][0]) : -1;
		if (race < 0) continue;
		ProductList p;
		size_t i = 2;
		for (int slot = 0; i < f.size() && f[i] != "|"; i++, slot++) {
			if (f[i].size() != 6 || f[i][0] == '-') continue;
			ProductItem it;
			it.code = Code(std::string_view(f[i]).substr(2));
			it.slot = slot;
			it.titan = f[i][0] == 'L';
			it.kind = it.code[0] == 'B' ? kItemUpgrade : it.code[0] == 'P' ? kItemResearch : kItemUnit;
			p.items.push_back(it);
		}
		for (i++; i < f.size(); i++)
			if (f[i].size() == 4 && f[i][0] != '-') p.requires_.push_back(Code(f[i]));
		products_[key(race, Code(f[0]))] = p;
	}
	for (auto &line : section(cfg, "CONSTRUCTION")) {
		auto f = split(line);
		int race = f.size() > 1 && f[0].size() == 2 ? raceOf(f[0][0]) : -1;
		if (race < 0) continue;
		for (size_t i = 1; i < f.size(); i++) {
			if (f[i].size() != 6 || f[i][0] == '-') continue;
			BuildOption o;
			o.code = Code(std::string_view(f[i]).substr(2));
			o.tower = f[i][0] == 'T';
			o.wall = f[i][0] == 'W';
			o.keepLevel = isdigit(u8(f[i][0])) ? f[i][0] - '0' : 0;
			options_[size_t(race)].push_back(o);
		}
	}
	for (auto &line : section(cfg, "DEPENDENCIES")) {
		auto f = split(line);
		int race = f.size() > 3 && f[0].size() == 1 ? raceOf(f[0][0]) : -1;
		if (race < 0) continue;
		std::vector<Code> need;
		for (size_t i = 3; i < f.size(); i++)
			if (f[i].size() == 4 && f[i][0] != '-') need.push_back(Code(f[i]));
		deps_[key(race, Code(f[1]))] = need;
	}
	for (auto &line : section(cfg, "RULES")) {
		auto f = split(line);
		int race = f.size() > 6 && f[1].size() == 1 ? raceOf(f[1][0]) : -1;
		if (race < 0) continue;
		auto n = [&](size_t i) { return f[i][0] == '-' ? -1 : atoi(f[i].c_str()); };
		RaceRule r;
		// Só entram no lugar do valor padrão os campos preenchidos; um custo citado zera os demais.
		r.cost = { n(2), n(3), n(5), n(4) };
		if (std::any_of(r.cost.begin(), r.cost.end(), [](int v) { return v >= 0; }))
			for (int &c : r.cost) c = std::max(0, c);
		r.time = n(6);
		raceRules_[key(race, Code(f[0]))] = r;
	}
}

void Rules::loadTechs()
{
	for (auto &r : kResearch) {
		TechDef t;
		t.code = Code(r.code);
		t.name = help(t.code, "Name");
		t.desc = help(t.code, "Desc");
		if (t.name.empty()) continue;
		t.cost = { r.cost[0], r.cost[1], r.cost[2], r.cost[3] };
		t.time = std::max(1, r.time);
		// Séries numeradas ("Armorer (I)", "(II)"): o nível novo substitui o anterior.
		if (isdigit(u8(r.code[3])) && r.code[3] > '0') {
			std::string prev(r.code);
			prev[3]--;
			if (techIdx.count(Code(prev)) || contains(t.name, "(")) t.replaces = Code(prev);
		}
		parseEffects(t);
		techIdx[t.code] = int(techs.size());
		techs.push_back(std::move(t));
	}
}

std::vector<bool> Rules::whoIs(const std::string &whoIn) const
{
	std::string who = " " + upper(whoIn) + " ";
	std::vector<bool> v(units.size());
	auto each = [&](auto pred) {
		for (size_t i = 0; i < units.size(); i++)
			if (pred(units[i])) v[i] = true;
	};
	struct Group {
		const char *word;
		int race;
	};
	// Grupos citados pelo nome da raça.
	static const Group groups[] = { { " FAERIE UNITS", 9 }, { " SWARM TROOPS", 14 }, { " SSRATHI", 13 }, { " DAEMONS", 11 }, { " MINOTAURS", 4 } };
	for (auto &g : groups)
		if (contains(who, g.word)) each([&](const UnitDef &u) { return u.race == g.race; });
	if (contains(who, " CAVALRY")) each([](const UnitDef &u) { return u.cavalry; });
	if (contains(who, " INFANTRY")) each([](const UnitDef &u) { return u.infantry; });
	if (contains(who, " SIEGE WEAPONS")) each([](const UnitDef &u) { return u.mechanical; });
	if (contains(who, " ARCHERS") || contains(who, " ARROWS") || contains(who, " MISSILE UNITS")) each([](const UnitDef &u) { return u.missile && !u.mechanical; });
	if (contains(who, " DINOSAURS")) each([](const UnitDef &u) { return contains(u.name, "TRICERATOPS") || contains(u.name, "TYRANNOSAUR") || contains(u.name, "PTERODACTYL"); });
	if (contains(who, " FLOATING EYE")) each([](const UnitDef &u) { return u.name == "GAZER" || contains(u.name, "EYE OF"); });
	if (contains(who, " DOOMKNIGHTS")) each([](const UnitDef &u) { return u.name == "Doom Knight" || u.name == "Slayer Knight"; });
	if (contains(who, " GOLEMS")) each([](const UnitDef &u) { return contains(u.name, "GOLEM"); });
	if (contains(who, " KNIGHTS")) each([](const UnitDef &u) { return u.race == 0 && u.cavalry; });
	if (contains(who, " BARBARIANS")) each([](const UnitDef &u) { return u.race == 3; });
	if (contains(who, " TREANTS")) each([](const UnitDef &u) { return contains(u.name, "TREANT"); });
	// Nomes de unidade: "Pikemen & Halberdiers", "Riders/Pegasi/Warlords".
	std::string item;
	std::vector<std::string> names;
	for (char c : who + "/") {
		if (c == '/' || c == '&' || c == ',' || c == '(' || c == ')') {
			names.push_back(trim(item));
			item.clear();
		} else item += c;
	}
	for (std::string n : names) {
		for (const char *drop : { "ALL ", "THE ", "NEW ", "INCLUDES " })
			if (!n.compare(0, strlen(drop), drop)) n = trim(n.substr(strlen(drop)));
		std::string s = singular(n);
		if (contains(s, "MEN") && s.size() > 3 && !s.compare(s.size() - 3, 3, "MEN")) s = s.substr(0, s.size() - 3) + "MAN";
		if (s.size() < 3) continue;
		each([&](const UnitDef &u) {
			std::string un = upper(u.name);
			if (un == s || singular(un) == s) return true;
			// "Riders" cobre "Rider"; "Liches", "Lich King" etc. pela última palavra.
			size_t p = un.rfind(' ');
			return p != std::string::npos && un.substr(p + 1) == s;
		});
	}
	return v;
}

void Rules::parseEffects(TechDef &t)
{
	std::string d = lower(t.desc);
	for (char &c : d)
		if (c == '\t') c = ' ';
	auto number = [&](size_t before) {
		// O número logo antes da palavra: "+10 Armor", "+ 4 Range", "25% faster".
		size_t p = before;
		while (p > 0 && !isdigit(u8(d[p - 1]))) {
			if (before - p > 9) return 0;
			p--;
		}
		size_t e = p;
		while (p > 0 && isdigit(u8(d[p - 1]))) p--;
		return e > p ? atoi(d.substr(p, e - p).c_str()) : 0;
	};
	std::string who;
	if (size_t p = d.find(" for "); p != std::string::npos) who = d.substr(p + 5);
	else if (size_t q = d.find(" to "); q != std::string::npos) who = d.substr(q + 4);
	for (const char *stop : { " & allows", " (fire", " go berserk", " do double", "." })
		if (size_t p = who.find(stop); p != std::string::npos) who.resize(p);
	if (contains(d, "infantry to go berserk")) who = "infantry";
	if (contains(d, "dragon knights get")) who = "dragon knights";
	if (contains(d, "wolfrider speed")) who = "wolfriders";
	if (contains(d, "bronze golems")) who = "bronze golem";
	bool all = who.empty() || contains(who, "all units") || contains(who, "viewing range") || contains(who, "army limit") || contains(d, "viewing range") || contains(who, "morale") || contains(who, "your") || contains(who, "melee damage") || contains(who, "resistance") || contains(who, "new units");
	std::vector<bool> units_;
	if (!all) {
		// "+3 to Combat for all Wights": o alvo vem depois do "for".
		units_ = whoIs(who);
		if (std::none_of(units_.begin(), units_.end(), [](bool b) { return b; })) {
			std::string subject = who;
			for (const char *st : { " speed", " combat", " damage", " range", " armor" })
				if (size_t p = subject.find(st); p != std::string::npos) subject = subject.substr(0, p);
			units_ = whoIs(subject);
		}
	}
	if (all && !contains(d, "all units")) {
		// Sujeito antes do atributo: "Wraith/Shadow Speed +3", "Unicorn damage +10".
		for (const char *st : { " speed", " combat", " damage +", " range +" })
			if (size_t p = d.find(st); p != std::string::npos && p > 2 && !isdigit(u8(d[p - 1])) && d[0] != '+') {
				auto v = whoIs(d.substr(0, p));
				if (std::any_of(v.begin(), v.end(), [](bool b) { return b; })) {
					units_ = v;
					all = false;
				}
				break;
			}
	}
	auto add = [&](Stat s, int v, bool melee = false, bool missile = false) {
		if (!v) return;
		t.effects.push_back({ s, v, all ? std::vector<bool> {} : units_, melee, missile });
	};
	struct Word {
		const char *w;
		Stat s;
	};
	static const Word words[] = { { "combat", kStCombat }, { "speed", kStSpeed }, { "armor", kStArmor }, { "range", kStRange },
		{ "resistance", kStResist }, { "army limit", kStLimit }, { "morale", kStMorale }, { "melee damage", kStDamage }, { "damage", kStDamage } };
	bool damageDone = false;
	for (auto &w : words) {
		size_t p = d.find(w.w);
		if (p == std::string::npos) continue;
		if (w.s == kStDamage && damageDone) continue;
		int v = 0;
		// "+5" depois da palavra ("damage by +5", "damage +5") ou antes ("+10 Damage").
		size_t a = d.find('+', p);
		if (a != std::string::npos && a - p < strlen(w.w) + 6) v = atoi(d.c_str() + a + 1 + (d[a + 1] == ' '));
		if (!v) v = number(p);
		if (contains(d, "increase by")) v = number(d.size());
		if (w.s == kStDamage && (contains(d, "double") || contains(d, "triple") || contains(d, "quadruple"))) v = 0;
		if (w.s == kStRange && contains(d, "view")) {
			add(kStView, v);
			continue;
		}
		if (w.s == kStDamage) damageDone = v != 0;
		add(w.s, v, contains(d, "melee"), contains(d, "missile") || contains(d, "arrow"));
	}
	if (contains(d, "viewing range")) t.effects = { { kStView, atoi(d.c_str()), {}, false, false } };
	if (contains(d, "wolfrider speed")) t.effects.clear(), add(kStSpeed, number(d.find("wolf")));
	if (contains(d, "infantry to go berserk")) t.effects.clear(), add(kStCombat, 3), add(kStSpeed, 2);
	if (contains(d, "all mines")) t.effects = { { kStIncome, number(d.find("from all")) ? number(d.find("from all")) : number(d.find("to income")), {}, false, false } };
	if (contains(d, "hp regeneration")) t.effects = { { kStRegen, atoi(d.c_str()), {}, false, false } };
	if (contains(d, "xp") && !contains(d, "quest") && !contains(d, "creature")) {
		t.effects.clear();
		if (contains(d, "all knights")) {
			units_ = whoIs("knights");
			all = false;
		}
		t.effects.push_back({ contains(d, "per kill") ? kStKillXp : kStXp, number(d.find("xp")), all ? std::vector<bool> {} : units_, false, false });
	}
	if (contains(d, "production") && (contains(d, "faster") || contains(d, "decreases"))) add(kStProdTime, number(d.find('%') + 1));
	if (contains(d, "faster building")) t.effects = { { kStBuildTime, 25, {}, false, false }, { kStBuildLife, 25, {}, false, false } };
	if (contains(d, "halves the build time")) t.effects = { { kStBuildTime, 50, {}, false, false } };
	if (contains(d, "faster conver")) t.effects = { { kStConvert, 25, {}, false, false } };
	if (contains(d, "do double damage") && !contains(d, " to all")) {
		units_ = whoIs(d.substr(0, d.find(" do ")));
		all = false;
		add(kStMulDamage, 2);
	}
}

std::string Rules::nameOf(Code c) const
{
	if (int i = unit(c); i >= 0) return units[size_t(i)].name;
	if (int i = build(c); i >= 0) return builds[size_t(i)].name;
	if (int i = tech(c); i >= 0) return techs[size_t(i)].name;
	return c.str();
}

std::string Rules::descOf(Code c) const
{
	if (int i = unit(c); i >= 0) return units[size_t(i)].desc;
	if (int i = build(c); i >= 0) return builds[size_t(i)].desc;
	if (int i = tech(c); i >= 0) return techs[size_t(i)].desc;
	return "";
}

// O Army.cfg só marca com a letra da raça uma parte das tropas: o Império e os Senhores da Peste não têm
// nenhuma, e máquinas, dragões e titãs ficam sem dono. O que vale é o que os prédios da raça treinam.
void Rules::sortTroops()
{
	const int n = int(races().size());
	std::vector<u32> made(units.size());
	for (auto &[k, p] : products_)
		for (auto &it : p.items)
			if (int u = unit(it.code), race = int(k >> 32) - 1; u >= 0 && it.kind == kItemUnit && race >= 0 && race < n) made[size_t(u)] |= 1u << race;
	for (auto &t : troops_) t.clear();
	strays_.clear();
	for (size_t i = 0; i < units.size(); i++) {
		const UnitDef &u = units[i];
		if (u.hero || !u.anims[kStand].present) continue;
		u32 of = std::popcount(made[i]) * 2 > n ? 0 : made[i];
		// A segunda letra do código desempata: o Sacerdote da Peste (AGGX) está marcado como humano.
		const int named = raceOf(u.code[1]);
		if (u.race >= 0 && !(named >= 0 && named != u.race && of >> named & 1 && !(of >> u.race & 1))) of |= 1u << u.race;
		for (int r = 0; r < n; r++)
			if (of >> r & 1) troops_[size_t(r)].push_back(int(i));
		if (!of) strays_.push_back(int(i));
	}
	auto weight = [&](int i) {
		const UnitDef &u = units[size_t(i)];
		return std::pair(u.titan, u.cost[0] + u.cost[1] + u.cost[2] + u.cost[3]);
	};
	for (auto &t : troops_) std::stable_sort(t.begin(), t.end(), [&](int a, int b) { return weight(a) < weight(b); });
}

const ProductList *Rules::products(Code building, int race) const
{
	auto it = products_.find(key(race, building));
	return it == products_.end() ? nullptr : &it->second;
}

std::vector<Code> Rules::dependencies(int race, Code item) const
{
	auto it = deps_.find(key(race, item));
	return it == deps_.end() ? std::vector<Code> {} : it->second;
}

Cost Rules::costOf(int race, Code item) const
{
	Cost c {};
	if (int i = unit(item); i >= 0) c = units[size_t(i)].cost;
	else if (int j = build(item); j >= 0) c = builds[size_t(j)].cost;
	else if (int k = tech(item); k >= 0) c = techs[size_t(k)].cost;
	auto it = raceRules_.find(key(race, item));
	if (it != raceRules_.end() && it->second.cost[0] >= 0) c = it->second.cost;
	return c;
}

int Rules::timeOf(int race, Code item) const
{
	auto it = raceRules_.find(key(race, item));
	if (it != raceRules_.end() && it->second.time > 0) return it->second.time;
	if (int i = unit(item); i >= 0) return units[size_t(i)].time;
	if (int j = build(item); j >= 0) return builds[size_t(j)].time;
	if (int k = tech(item); k >= 0) return techs[size_t(k)].time;
	return 1;
}

Code Rules::keepOf(int race, int level) const
{
	for (auto &o : options_[size_t(race)])
		if (o.code[0] == 'B' && o.code[1] == 'K') {
			std::string s = o.code.str();
			s[3] = char('0' + level);
			return Code(s);
		}
	return {};
}

Code Rules::builderOf(int race) const
{
	// O construtor básico é a primeira unidade com "Build Skill" que os prédios da raça produzem.
	Code best;
	int cheapest = 1 << 30;
	for (auto &[k, p] : products_) {
		if (int(k >> 32) - 1 != race) continue;
		for (auto &it : p.items) {
			int u = unit(it.code);
			if (it.kind != kItemUnit || u < 0 || !(units[size_t(u)].abilities & kBuilder) || units[size_t(u)].layer == 1) continue;
			const Cost c = costOf(race, it.code);
			int total = (c[0] + c[1] + c[2] + c[3]) * 100 + units[size_t(u)].time;
			if (total < cheapest || (total == cheapest && it.code < best)) cheapest = total, best = it.code;
		}
	}
	return best;
}

Code Rules::heroOf(int race) const
{
	if (Code h = races()[size_t(race)].hero; unit(h) >= 0) return h;
	for (auto &u : units)
		if (u.hero && u.race == race && u.code[3] == 'X') return u.code;
	for (auto &u : units)
		if (u.hero && u.race == race) return u.code;
	return Code("AHHX");
}

Code Rules::towerOf(int race) const
{
	for (auto &o : options_[size_t(race)])
		if (o.tower) return o.code;
	return {};
}

// ---------------------------------------------------------------- mods
// Raças, unidades e prédios novos em arquivos de texto. Formato em docs/MODS.md.

void Rules::loadMods(const Vfs &vfs)
{
	auto ini = [&](const std::string &file) {
		Ini i;
		for (auto &line : split(vfs.text(file), "\r\n"))
			if (size_t eq = line.find('='); eq != std::string::npos && line[0] != '#') i.kv[lower(trim(line.substr(0, eq)))] = trim(line.substr(eq + 1));
		return i;
	};
	auto cost = [](const Ini &i, Cost c) {
		static const char *const n[] = { "gold", "metal", "crystal", "stone" };
		for (size_t r = 0; r < kResCount; r++) c[r] = i.num(n[r], c[r]);
		return c;
	};
	for (auto &file : vfs.withSuffix(".RACE")) {
		Ini i = ini(file);
		char letter = char(toupper(u8(i.str("letter", " ")[0])));
		if (!isalpha(u8(letter)) || raceOf(letter) >= 0 || races().size() >= kMaxRaces) continue;
		races().push_back({ letter, i.str("name", file.substr(0, file.size() - 5)), i.str("art", "Knight"), Code(i.str("hero", "AHHX")) });
	}
	for (auto &file : vfs.withSuffix(".UNIT")) {
		Ini i = ini(file);
		const int from = unit(Code(i.str("base")));
		if (from < 0 || file.size() != 9) continue;
		UnitDef u = units[size_t(from)];
		u.code = Code(file.substr(0, 4));
		if (i.kv.count("art")) u.art = Code(i.str("art"));
		if (vfs.has(u.code.str() + ".RLE") || vfs.has(u.code.str() + ".PNG") || packAnims(u.code, u.anims)) u.art = u.code;
		u.name = i.str("name", u.name), u.desc = i.str("description", u.desc), u.abilitiesText = i.str("info", u.abilitiesText);
		if (i.kv.count("race")) u.race = raceOf(char(toupper(u8((i.str("race") + " ")[0]))));
		u.life = i.num("life", u.life), u.combat = i.num("combat", u.combat), u.speed = i.num("speed", u.speed), u.view = i.num("view", u.view);
		u.armor = i.num("armor", u.armor), u.resist = i.num("resist", u.resist), u.damage = i.num("damage", u.damage), u.damageType = i.num("damagetype", u.damageType);
		u.range = i.num("range", u.range), u.time = std::max(1, i.num("time", u.time)), u.buildSkill = i.num("buildskill", u.buildSkill);
		u.xpValue = i.num("xp", u.xpValue);
		if (i.kv.count("versus")) { // "evil 2": dano dobrado contra os maus
			static const char *const names[] = { "none", "buildings", "cavalry", "large", "small", "hero", "evil", "good" };
			auto w = split(lower(i.str("versus")), " ");
			for (int k = 0; k < 8; k++)
				if (!w.empty() && w[0] == names[k]) u.vs = Versus(k), u.vsMul = w.size() > 1 ? std::clamp(atoi(w[1].c_str()), 1, 4) : 2;
			if (w.size() && w[0].size() == 1) u.vs = kVsRace, u.vsRace = raceOf(char(toupper(u8(w[0][0])))), u.vsMul = w.size() > 1 ? std::clamp(atoi(w[1].c_str()), 1, 4) : 2;
		}
		if (i.kv.count("abilities")) {
			static const std::pair<const char *, u32> words[] = { { "ignorearmor", kIgnoreArmor }, { "terror", kTerror }, { "fear", kFear }, { "awe", kAwe }, { "chaos", kChaos }, { "poison", kPoison }, { "disease", kDisease },
				{ "splash", kSplash }, { "converter", kConverter }, { "vampirism", kVampirism }, { "fastattack", kFastAttack }, { "slowattack", kSlowAttack }, { "critical", kDoubleCrit }, { "resistmissile", kResistMissile },
				{ "miner", kMiner }, { "builder", kBuilder } };
			u.abilities = 0;
			for (auto &w : split(lower(i.str("abilities")), ", "))
				for (auto &[name, bit] : words)
					if (w == name) u.abilities |= bit;
			u.general = i.num("general", u.general) != 0;
		}
		// As pesquisas que valem para a tropa de base valem também para a nova.
		for (TechDef &t : techs)
			for (auto &e : t.effects)
				if (!e.units.empty() && size_t(from) < e.units.size()) {
					const size_t at = size_t(unit(u.code) >= 0 ? unit(u.code) : int(units.size()));
					if (e.units.size() <= at) e.units.resize(at + 1);
					e.units[at] = e.units[size_t(from)];
				}
		if (i.kv.count("projectile")) u.projectile = Code(i.str("projectile"));
		u.cost = cost(i, u.cost);
		if (int old = unit(u.code); old >= 0) units[size_t(old)] = u;
		else unitIdx[u.code] = int(units.size()), units.push_back(u);
	}
	for (auto &file : vfs.withSuffix(".BUILD")) {
		Ini i = ini(file);
		const int from = build(Code(i.str("base")));
		if (from < 0 || file.size() != 10) continue;
		BuildDef b = builds[size_t(from)];
		b.code = Code(file.substr(0, 4));
		if (i.kv.count("art")) b.art = Code(i.str("art"));
		if (packAnims(b.code, b.anims)) b.art = b.code;
		b.name = i.str("name", b.name), b.desc = i.str("description", b.desc);
		b.life = i.num("life", b.life), b.armor = i.num("armor", b.armor), b.view = i.num("view", b.view), b.time = std::max(1, i.num("time", b.time));
		b.damage = i.num("damage", b.damage), b.range = i.num("range", b.range), b.combat = i.num("combat", b.combat);
		b.armyLimit = i.num("armylimit", b.armyLimit), b.level = i.num("level", b.level);
		b.cost = cost(i, b.cost);
		b.keep = i.num("keep", b.keep) != 0;
		b.tower = b.damage > 0 && b.range > 0;
		if (int old = build(b.code); old >= 0) builds[size_t(old)] = b;
		else buildIdx[b.code] = int(builds.size()), builds.push_back(b);
	}
	// A árvore da raça: o que ela constrói, o que cada prédio faz e o que cada coisa exige.
	for (auto &file : vfs.withSuffix(".RACE")) {
		Ini i = ini(file);
		const int race = raceOf(char(toupper(u8((i.str("letter") + " ")[0]))));
		if (race < 16) continue;
		for (auto &c : split(i.str("build"), ", ")) options_[size_t(race)].push_back({ Code(c), 0, false, false });
		for (auto &c : split(i.str("towers"), ", ")) options_[size_t(race)].push_back({ Code(c), 0, true, false });
		for (auto &c : split(i.str("walls"), ", ")) options_[size_t(race)].push_back({ Code(c), 0, false, true });
		for (auto &[k, v] : i.kv) {
			if (k.size() != 9 || (k.compare(0, 5, "make.") && k.compare(0, 5, "need."))) continue;
			Code c(k.substr(5));
			ProductList &p = products_[key(race, c)];
			int slot = 0;
			for (auto &item : split(v, ", ")) {
				Code o(item);
				if (k[0] == 'n') {
					if (build(c) >= 0) p.requires_.push_back(o);
					else deps_[key(race, c)].push_back(o);
				} else p.items.push_back({ o, build(o) >= 0 ? kItemUpgrade : tech(o) >= 0 ? kItemResearch : kItemUnit, slot++, false });
			}
		}
	}
}

u64 Rules::mark() const
{
	Mark m;
	const auto cost = [&](const Cost &c) { for (i32 v : c) m(v); };
	const auto anims = [&](const AnimSet &all) {
		for (const AnimInfo &a : all) m(a.present ? a.frames : -1);
	};
	const auto powers = [&](const Powers &p) {
		for (i16 b : p.bonus) m(b);
		for (const SkillSlot &s : p.skills) m(s.skill), m(s.points);
		for (const ItemCast &c : p.casts) m(c.spell), m(c.chance), m(c.grade);
	};
	/// As tabelas sem ordem certa entram pela ordem das chaves.
	const auto sorted = [&](const auto &table, auto each) {
		std::vector<u64> keys;
		for (const auto &row : table) keys.push_back(row.first);
		std::sort(keys.begin(), keys.end());
		for (u64 k : keys) m(i64(k)), each(table.at(k));
	};
	for (const RaceInfo &r : races()) m(r.letter), m(r.hero.v);
	for (const UnitDef &u : units) {
		m(u.code.v), m(u.race), m(u.size), m(u.align), m(u.layer);
		m(u.infantry | u.cavalry << 1 | u.advanced << 2 | u.missile << 3 | u.general << 4 | u.hero << 5 | u.titan << 6 | u.mechanical << 7 | u.dragon << 8);
		for (int v : { u.time, u.combat, u.speed, u.resist, u.life, u.view, u.armor, u.damage, u.damageType, u.range, u.targets, u.xpValue, u.foot, u.buildSkill, u.mana, int(u.abilities), int(u.vs), u.vsRace, u.vsMul }) m(v);
		cost(u.cost), m(u.projectile.v), anims(u.anims);
	}
	for (const BuildDef &b : builds) {
		m(b.code.v), cost(b.cost), m(b.projectile.v), anims(b.anims);
		for (int v : { b.level, b.time, b.combat, b.armor, b.life, b.view, b.convert, b.damage, b.damageType, b.range, b.w, b.h, b.armyLimit, b.mine, b.mineLevel }) m(v);
		for (u16 v : b.freeMask) m(v);
		m(b.keep | b.tower << 1 | b.wall << 2 | b.lair << 3 | b.garrison << 4 | b.shop << 5 | b.shrine << 6 | b.temple << 7 | b.eyrie << 8 | b.flag << 9);
	}
	for (const TechDef &t : techs) {
		m(t.code.v), cost(t.cost), m(t.time), m(t.replaces.v);
		for (const TechEffect &e : t.effects) {
			m(e.stat), m(e.value), m(e.meleeOnly | e.missileOnly << 1);
			for (bool b : e.units) m.byte(b);
		}
	}
	sorted(products_, [&](const ProductList &p) {
		for (const ProductItem &i : p.items) m(i.code.v), m(i.kind);
		for (Code c : p.requires_) m(c.v);
	});
	sorted(deps_, [&](const std::vector<Code> &all) { for (Code c : all) m(c.v); });
	sorted(raceRules_, [&](const RaceRule &r) { cost(r.cost), m(r.time); });
	for (const auto &all : options_)
		for (const BuildOption &o : all) m(o.code.v), m(o.keepLevel);
	for (const auto &all : troops_)
		for (int i : all) m(i);
	for (const ItemDef &i : loot.items) m(i.id), m(i.row), m(i.value), m(i.quality), m(i.rarity), powers(i.powers);
	for (const ItemSet &s : loot.sets) {
		for (i16 i : s.items) m(i);
		powers(s.powers);
	}
	for (const QuestDef &q : loot.quests) {
		m(q.house.v), m(q.number), m(q.limit), m(q.rest), m(q.names), m(int(q.kind)), m(q.amount), m(q.code.v), m(q.leader.v), m(q.troop.v), m(q.tech.v);
		for (int v : { q.leaderXp, q.troops, q.troopXp, q.troopNames, q.item, q.pay[0], q.pay[1], q.pay[2], q.pay[3] }) m(v);
	}
	return m.v;
}
