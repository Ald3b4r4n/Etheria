#include "data/heroes.h"
#include "hal/embed.h"

EMBED(etheria_heroes, SHARED_DIR "/heroes.txt")

HeroBook::HeroBook()
{
	const std::string all(reinterpret_cast<const char *>(etheria_heroes), size_t(etheria_heroes_end - etheria_heroes));
	const auto number = [](const std::vector<std::string> &f, size_t i) { return i < f.size() ? atoi(f[i].c_str()) : 0; };
	for (std::string line : split(all, "\n")) {
		if (const size_t cut = line.find("  # "); cut != line.npos) line.resize(cut);
		line = trim(line);
		if (line.empty() || line[0] == '#') continue;
		const std::vector<std::string> f = split(line, " ");
		const std::string &what = f[0];
		if (what == "race" || what == "class") {
			HeroKind k;
			size_t at = 2, n = 0;
			for (i8 &a : k.attr) a = i8(number(f, at++));
			if (what == "class") k.life = number(f, at), k.lifeUp = number(f, at + 1), k.mana = number(f, at + 2), k.armor = number(f, at + 3), at += 4;
			for (; at < f.size() && n < k.skills.size(); at++) {
				int id = 0, opens = 1, points = 0;
				if (sscanf(f[at].c_str(), "%d:%d:%d", &id, &opens, &points) == 3 && id > 0 && id < kSkills) k.skills[n++] = { u8(id), u8(opens), u8(points) };
			}
			if (what == "race") races_.emplace_back(f[1][0], k);
			else classes.push_back(k), ids.push_back(f[1]);
		} else if (what == "school") {
			const int s = number(f, 1) - skSchools;
			for (int i = 0; i < kSpellsPerSchool && s >= 0 && s < kSchools; i++) mana[size_t(s * kSpellsPerSchool + i)] = u8(number(f, size_t(i) + 2));
		} else if (what == "skill") {
			const int id = number(f, 1);
			if (id <= 0 || id >= kSkills || f.size() < 5) continue;
			SkillInfo &k = skills[size_t(id)];
			k.per = number(f, 2), k.base = number(f, 3);
			size_t at = 0;
			for (int skip = 0; skip < 4; skip++) at = line.find(' ', at) + 1;
			const size_t a = line.find('|', at), b = a == line.npos ? a : line.find('|', a + 1);
			if (b != line.npos) k.pt = line.substr(at, a - at), k.es = line.substr(a + 1, b - a - 1), k.en = line.substr(b + 1);
		}
	}
}

const HeroBook &HeroBook::get()
{
	static const HeroBook book;
	return book;
}

const HeroKind &HeroBook::race(char letter) const
{
	const HeroKind *any = &none_;
	for (const auto &[l, k] : races_) {
		if (l == letter) return k;
		if (l == '?') any = &k;
	}
	return *any;
}

std::array<u8, kAttrs> HeroBook::attributes(char letter, int c) const
{
	std::array<u8, kAttrs> out {};
	for (size_t i = 0; i < kAttrs; i++) out[i] = u8(std::max(1, 5 + race(letter).attr[i] + cls(c).attr[i]));
	return out;
}

SkillSet HeroBook::skillsOf(char letter, int c) const
{
	std::vector<SkillSlot> all;
	for (const SkillSlot &s : race(letter).skills)
		if (s.skill) all.push_back(s);
	for (const SkillSlot &s : cls(c).skills) {
		if (!s.skill) continue;
		auto same = std::find_if(all.begin(), all.end(), [&](const SkillSlot &o) { return o.skill == s.skill; });
		// A mesma nas duas abre no nível mais baixo, com os pontos de ambas e mais dois.
		if (same != all.end()) same->opens = std::min(same->opens, s.opens), same->points = u8(same->points + s.points + 2);
		else all.push_back(s);
	}
	std::stable_sort(all.begin(), all.end(), [](const SkillSlot &a, const SkillSlot &b) { return a.opens < b.opens; });
	SkillSet out {};
	std::copy_n(all.begin(), std::min(all.size(), out.size()), out.begin());
	return out;
}

int lordOf(int race)
{
	constexpr u8 last[] = { skLords + 15, skLords + 14, skLords + 13, skHunterLord }; // Ssrathi, Enxame, Peste e os Caçadores
	return race < 0 || race > 16 ? 0 : race < 13 ? skLords + race : last[race - 13];
}

namespace {
/// "[CHAVE]<tab>texto" de Game.txt, Spells.txt e XCIStrings.txt.
std::unordered_map<std::string, std::string> keyed(const std::string &text)
{
	std::unordered_map<std::string, std::string> out;
	for (const std::string &line : split(text, "\n")) {
		const size_t close = line.find(']');
		if (line.empty() || line[0] != '[' || close == line.npos) continue;
		out[line.substr(1, close - 1)] = latin1ToUtf8(trim(std::string_view(line).substr(close + 1)));
	}
	return out;
}
} // namespace

void HeroNames::load(const Vfs &vfs)
{
	const auto game = keyed(vfs.text("Game.txt")), magic = keyed(vfs.text("Spells.txt")), interface = keyed(vfs.text("XCIStrings.txt"));
	const auto find = [](const auto &m, const std::string &k, const std::string &otherwise) {
		const auto it = m.find(k);
		return it == m.end() || it->second.empty() ? otherwise : it->second;
	};
	const HeroBook &book = HeroBook::get();
	classes.clear(), skills.assign(1, ""), schools.clear(), spells.clear();
	for (size_t i = 0; i < book.classes.size(); i++) classes.push_back(find(interface, fmt("%04d.%d", 8 + int(i) / 8, int(i) % 8), book.ids[i]));
	for (int i = 1; i < kSkills; i++) skills.push_back(i == skHunterLord ? "Hunter Lord" : find(game, fmt("%04d", 759 + i), fmt("#%d", i)));
	for (int i = 0; i < kSchools; i++) schools.push_back(find(magic, fmt("SPELL_NAME_PLURAL_%d", i), fmt("#%d", i + 1)));
	for (int i = 0; i < kSpells; i++) spells.push_back({ find(magic, fmt("SPELL_NAME_%02d", i), fmt("#%d", i + 1)), find(magic, fmt("SPELL_DESC_%02d", i), "") });
}

std::string writeSkills(const SkillSet &s)
{
	std::string out;
	for (const SkillSlot &k : s)
		if (k.skill) out += (out.empty() ? "" : ",") + fmt("%d:%d", k.skill, k.points);
	return out;
}

void readSkills(SkillSet &s, const std::string &text)
{
	for (const std::string &part : split(text, ",")) {
		int id = 0, points = 0;
		if (sscanf(part.c_str(), "%d:%d", &id, &points) != 2) continue;
		for (SkillSlot &k : s)
			if (k.skill && k.skill == id) k.points = u8(std::clamp(points, 0, kMaxSkill));
	}
}
