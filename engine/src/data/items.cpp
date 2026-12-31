#include "data/items.h"

namespace {
/// Leitura do XML do jogo: só o que o Items.xml usa, sem aninhamento da mesma etiqueta.
struct Tag {
	std::string_view head, body; // atributos e conteúdo
};
std::vector<Tag> tags(std::string_view s, const std::string &name)
{
	std::vector<Tag> out;
	const std::string open = "<" + name, close = "</" + name + ">";
	for (size_t p = 0; (p = s.find(open, p)) != s.npos;) {
		const size_t from = p + open.size(), end = s.find('>', from);
		if (end == s.npos) break;
		if (from < s.size() && isalnum(u8(s[from]))) { // "<Items" não é "<Item"
			p = from;
			continue;
		}
		if (s[end - 1] == '/') {
			out.push_back({ s.substr(from, end - 1 - from), {} });
			p = end + 1;
			continue;
		}
		const size_t stop = s.find(close, end);
		if (stop == s.npos) break;
		out.push_back({ s.substr(from, end - from), s.substr(end + 1, stop - end - 1) });
		p = stop + close.size();
	}
	return out;
}
std::string attr(std::string_view head, const char *name)
{
	const std::string key = std::string(name) + "=\"";
	const size_t p = head.find(key);
	if (p == head.npos) return "";
	const size_t from = p + key.size(), end = head.find('"', from);
	return std::string(head.substr(from, end == head.npos ? end : end - from));
}
int number(std::string_view head, const char *name, int otherwise = 0)
{
	const std::string v = attr(head, name);
	return v.empty() ? otherwise : atoi(v.c_str());
}
std::string words(std::string_view s, const char *name)
{
	auto t = tags(s, name);
	std::string in = t.empty() ? "" : trim(t[0].body), out;
	static const std::pair<const char *, char> marks[] = { { "&apos;", '\'' }, { "&quot;", '"' }, { "&amp;", '&' }, { "&lt;", '<' }, { "&gt;", '>' } };
	for (size_t i = 0; i < in.size();) {
		bool hit = false;
		for (auto &[m, c] : marks)
			if (!in.compare(i, strlen(m), m)) {
				out += c, i += strlen(m), hit = true;
				break;
			}
		if (!hit) out += in[i++];
	}
	return latin1ToUtf8(out);
}

/// Os poderes nas contas do Etheria: a mesma tabela de Gear.kt.
HeroBonuses powers(std::string_view body)
{
	HeroBonuses b {};
	auto add = [&](int k, int v) { b[size_t(k)] = i16(b[size_t(k)] + v); };
	static const std::unordered_map<std::string, HeroBonus> plain { { "crushing", hbDamage }, { "slashing", hbDamage }, { "piercing", hbDamage }, { "fire", hbDamage }, { "ice", hbDamage }, { "electricity", hbDamage },
		{ "armor", hbArmor }, { "combat", hbCombat }, { "speed", hbSpeed }, { "morale", hbMorale }, { "command", hbCommand }, { "resistance", hbResist }, { "life regen", hbLifeRegen }, { "mana regen", hbManaRegen },
		{ "speed attack", hbAttackSpeed }, { "vampirism", hbVampire }, { "critical hit", hbCrit }, { "assassin", hbCrit }, { "spell range", hbSpellRange }, { "mana discount", hbThrift }, { "vision", hbView } };
	for (const Tag &t : tags(body, "Power")) {
		const std::string kind = lower(attr(t.head, "type"));
		const int data = number(t.head, "data"), level = number(t.head, "level", 1);
		if (auto it = plain.find(kind); it != plain.end()) add(it->second, data);
		else if (kind == "slow") add(hbSpeed, -data);
		else if (kind == "slow attack") add(hbAttackSpeed, -data);
		// hbGuard segue a ordem dos tipos de dano: perfuração, gelo, eletricidade, fogo, magia…
		else if (kind == "cold resistance") add(hbGuard + 1, data);
		else if (kind == "electricity resistance") add(hbGuard + 2, data);
		else if (kind == "fire resistance") add(hbGuard + 3, data);
		else if (kind == "magic resistance") add(hbGuard + 4, data);
		else if (kind == "spell casting") add(hbSpell, (data + 4) / 5);
		else if (kind == "spell failure") add(hbSpell, data / 10);
		else if (kind == "cast spell") add(hbCrit, (number(t.head, "chance") + 1) / 2);
		else if (kind == "immunity poison") add(hbNoPoison, 1);
		else if (kind == "immunity disease") add(hbNoDisease, 1);
		else if (kind == "hero skill") {
			if (data == 2) add(hbLife, 10 * level);
			else if (data == 6) add(hbMana, 10 * level);
			else if (data >= 10 && data <= 23) add(hbSpell, (level + 1) / 2);
			else if (data == 24) add(hbResist, 2 * level);
			else if (data == 30) add(hbArmor, 2 * level);
			else if (data == 33) add(hbDamage, 2 * level);
			else if (data == 34 || data == 35) add(hbCombat, level);
			else if (data == 37 || data == 39 || data == 41 || (data >= 45 && data <= 47)) add(hbDamage, level);
			else add(hbMorale, (level + 1) / 2);
		}
	}
	return b;
}
} // namespace

int Loot::placeOf(const ItemDef &i)
{
	static const u8 at[] = { 0, 0, 1, 2, 3, 4, 6, 6, 7, 8, 9 };
	return at[std::clamp(i.row, 0, 10)];
}

HeroBonuses Loot::total(const std::array<i16, kWorn> &worn) const
{
	HeroBonuses b {};
	auto add = [&](const HeroBonuses &o) {
		for (size_t i = 0; i < b.size(); i++) b[i] = i16(b[i] + o[i]);
	};
	for (i16 id : worn)
		if (const ItemDef *d = item(id)) add(d->bonus);
	for (const ItemSet &s : sets)
		if (!s.items.empty() && std::all_of(s.items.begin(), s.items.end(), [&](i16 id) { return std::find(worn.begin(), worn.end(), id) != worn.end(); })) add(s.bonus);
	return b;
}

bool Loot::inSet(int id) const
{
	return std::any_of(sets.begin(), sets.end(), [&](const ItemSet &s) { return std::find(s.items.begin(), s.items.end(), id) != s.items.end(); });
}

int Loot::roll(Rng &rng, int low, int high) const
{
	int sum = 0;
	for (const ItemDef &i : items)
		if (i.quality >= low && i.quality <= high) sum += i.rarity;
	if (sum <= 0) return 0;
	int at = rng.range(1, sum);
	for (const ItemDef &i : items)
		if (i.quality >= low && i.quality <= high && i.rarity > 0 && (at -= i.rarity) <= 0) return i.id;
	return 0;
}

void Loot::loadItems(const std::string &xml)
{
	static const char *const quality[] = { "cursed", "minor", "lesser", "greater", "artifact", "set" };
	const size_t cut = xml.find("<Sets>"); // depois daqui, <Item> é só o número
	const std::string_view all(xml), list = all.substr(0, cut), rest = cut == std::string::npos ? std::string_view() : all.substr(cut);
	for (const Tag &t : tags(list, "Item")) {
		ItemDef i;
		i.id = number(t.head, "id");
		i.name = words(t.body, "Name"), i.desc = words(t.body, "Description");
		if (i.id <= 0 || i.id > 4000 || i.name.empty()) continue;
		if (auto im = tags(t.body, "Image"); !im.empty()) i.row = number(im[0].head, "iconrow"), i.col = number(im[0].head, "iconcol");
		if (auto d = tags(t.body, "Data"); !d.empty()) {
			i.value = number(d[0].head, "value"), i.rarity = number(d[0].head, "rarity");
			const std::string level = attr(d[0].head, "level");
			for (int q = 0; q < 6; q++)
				if (level == quality[q]) i.quality = q;
		}
		i.bonus = powers(t.body);
		if (byId_.size() <= size_t(i.id)) byId_.resize(size_t(i.id) + 1, -1);
		byId_[size_t(i.id)] = int(items.size());
		items.push_back(std::move(i));
	}
	for (const Tag &t : tags(rest, "Set")) {
		ItemSet s;
		s.name = words(t.body, "Name"), s.bonus = powers(t.body);
		for (const Tag &i : tags(t.body, "Item")) s.items.push_back(i16(number(i.head, "id")));
		sets.push_back(std::move(s));
	}
}

void Loot::loadQuests(const Vfs &vfs, const char *file, Code house, const std::unordered_map<std::string, std::string> &texts)
{
	constexpr size_t kHead = 208, kRecord = 102;
	const Bytes d = vfs.read(file);
	if (d.size() < kHead) return;
	auto code = [](const u8 *p) { return Code(std::string_view(reinterpret_cast<const char *>(p), 4)); };
	auto real = [](Code c) { return isalnum(u8(c[0])) && isalnum(u8(c[1])) ? c : Code(); };
	const size_t count = std::min<size_t>(rd16(&d[6]), (d.size() - kHead) / kRecord);
	for (size_t n = 0; n < count; n++) {
		const u8 *r = &d[kHead + n * kRecord];
		auto text = [&](const char *what) {
			auto it = texts.find(fmt("%s_%03d_%s", house.str().c_str(), int(n), what));
			return it == texts.end() ? std::string() : it->second;
		};
		QuestDef q;
		q.house = house, q.number = int(n);
		q.name = text("NAME"), q.offer = text("NEWQ");
		if (!d[8 + n] || q.name.empty() || q.offer.empty()) continue;
		q.now = text("INST"), q.waiting = text("CONT"), q.done = text("CMPL"), q.summary = text("REPT");
		if (q.now.empty()) q.now = q.offer;
		if (q.done.empty()) q.done = q.summary;
		q.limit = std::clamp<int>(rd16(r), 60, 3600), q.rest = std::clamp<int>(rd16(r + 2), 0, 3600);
		q.portrait = code(r + 4), q.names = r[9];
		q.kind = QuestKind(rd16(r + 10)), q.amount = std::max<int>(1, rd16(r + 12)), q.code = code(r + 14);
		if (r[30])
			for (size_t i = 0; i < 4; i++) q.pay[i] = rd16(r + 36 + 2 * i); // ouro, metal, cristal e pedra, como em Res
		if (r[31]) q.leader = real(code(r + 44)), q.leaderXp = rd16(r + 50);
		if (r[32]) q.troops = std::min<int>(40, rd16(r + 52)), q.troop = real(code(r + 54)), q.troopXp = rd16(r + 60), q.named = r[62] != 0, q.troopNames = r[63];
		if (r[33]) q.tech = real(code(r + 64));
		if (r[34]) q.item = rd16(r + 78);
		quests.push_back(std::move(q));
	}
}

void Loot::load(const Vfs &vfs)
{
	*this = {};
	loadItems(vfs.text("Items.xml"));
	std::unordered_map<std::string, std::string> texts;
	for (const std::string &line : split(vfs.text("Quest.cfg"), "\r\n"))
		if (line[0] == '[')
			if (const size_t end = line.find(']'); end != std::string::npos) texts[line.substr(1, end - 1)] = latin1ToUtf8(trim(std::string_view(line).substr(end + 1)));
	loadQuests(vfs, "Bmsh.dat", "BMSH", texts);
	loadQuests(vfs, "Bzma.dat", "BZMA", texts);
	static const char *const files[] = { "Standard", "GenericEvil", "KnightlyMale", "KnightlyFemale", "HumanMale", "HumanFemale", "ElvenMale", "ElvenFemale", "DwarvenMale", "DwarvenFemale",
		"WizardMale", "WizardFemale", "BarbarianMale", "BarbarianFemale", "Draconic", "Fey" };
	for (size_t i = 0; i < names_.size(); i++) {
		std::string now;
		for (const std::string &raw : split(vfs.text(std::string(files[i]) + ".nam"), "\r\n")) {
			const std::string line = trim(raw);
			if (line.empty() || !line.compare(0, 2, "//")) continue;
			// "[RULES]" abre uma lista; "[TITLE] [SYL1]" já é uma regra.
			if (line[0] == '[' && line.find(']') == line.size() - 1) now = line;
			else if (now == "[RULES]") {
				if (const size_t p = line.find('['); p != std::string::npos) names_[i].rules.emplace_back(atoi(line.c_str()), line.substr(p));
			} else names_[i].parts[now].push_back(raw);
		}
	}
}

std::string Loot::name(int set, Rng &rng) const
{
	const Names &n = names_[size_t(std::clamp(set, 0, 15))];
	if (n.rules.empty()) return "";
	const int at = rng.range(1, 100);
	const std::string *rule = &n.rules.back().second;
	for (auto &[limit, text] : n.rules)
		if (at <= limit) {
			rule = &text;
			break;
		}
	std::string out;
	for (size_t p = 0; (p = rule->find('[', p)) != std::string::npos;) {
		const size_t end = rule->find(']', p);
		if (end == std::string::npos) break;
		if (auto it = n.parts.find(rule->substr(p, end + 1 - p)); it != n.parts.end()) {
			std::string part = it->second[size_t(rng.range(0, int(it->second.size()) - 1))];
			std::erase(part, '\t');
			out += part;
		}
		p = end + 1;
	}
	return latin1ToUtf8(trim(out));
}
