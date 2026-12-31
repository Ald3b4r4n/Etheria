#include "game/gametext.h"
#include "data/rules.h"
#include "game/lang.h"
#include "hal/embed.h"

#include <algorithm>
#include <cstring>
#include <unordered_map>

EMBED(etheria_gametext, I18N_DIR "/gametext.tsv")

namespace {
struct Pair {
	std::string_view pt, es;
};

bool digit(char c) { return c >= '0' && c <= '9'; }
bool alpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
char low(char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; }

const std::unordered_map<u64, Pair> &table()
{
	static const std::unordered_map<u64, Pair> all = [] {
		std::unordered_map<u64, Pair> t;
		std::string_view s(reinterpret_cast<const char *>(etheria_gametext), size_t(etheria_gametext_end - etheria_gametext));
		while (!s.empty()) {
			const size_t n = std::min(s.find('\n'), s.size());
			const std::string_view line = s.substr(0, n);
			s.remove_prefix(std::min(n + 1, s.size()));
			const size_t a = line.find('\t'), b = a == line.npos ? a : line.find('\t', a + 1);
			if (b != line.npos) t[strtoull(std::string(line.substr(0, a)).c_str(), nullptr, 16)] = { line.substr(a + 1, b - a - 1), line.substr(b + 1) };
		}
		return t;
	}();
	return all;
}

/// A marca da frase, igual à de scripts/gametext.py: só letras, números e o sinal antes deles; cada número vale um #.
u64 mark(std::string_view s, std::vector<std::string_view> &numbers)
{
	u64 h = 0xCBF29CE484222325ull;
	auto put = [&](char c) { h = (h ^ u8(c)) * 0x100000001B3ull; };
	for (size_t i = 0; i < s.size(); i++) {
		if (digit(s[i])) {
			const size_t from = i;
			while (i + 1 < s.size() && digit(s[i + 1])) i++;
			numbers.push_back(s.substr(from, i + 1 - from));
			put('#');
		} else if (alpha(s[i])) put(low(s[i]));
		else if ((s[i] == '+' || s[i] == '-') && i + 1 < s.size() && digit(s[i + 1])) put(s[i]);
	}
	return h;
}

bool whole(std::string_view s, std::string &out)
{
	std::vector<std::string_view> numbers;
	const auto it = table().find(mark(s, numbers));
	if (it == table().end()) return false;
	out.clear();
	size_t n = 0;
	for (char c : gLang == Lang::Es ? it->second.es : it->second.pt)
		if (c == '#' && n < numbers.size()) out += numbers[n++];
		else out += c;
	return true;
}

std::string_view trim(std::string_view s)
{
	while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
	while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
	return s;
}

bool starts(std::string_view s, std::string_view head)
{
	return s.size() >= head.size() && std::equal(head.begin(), head.end(), s.begin(), [](char a, char b) { return low(a) == low(b); });
}

/// "Horde (II)", "Palace Level 3" e "LEVEL 2 PALACE": o nome é o mesmo, muda o grau.
bool graded(std::string_view s, std::string &out)
{
	if (whole(s, out)) return true;
	if (s.size() > 4 && s.back() == ')')
		if (const size_t p = s.rfind(" ("); p != s.npos && s.find_first_not_of("IVX", p + 2) == s.size() - 1 && whole(s.substr(0, p), out)) {
			out += s.substr(p);
			return true;
		}
	std::string_view name, level;
	if (starts(s, "level ") && s.size() > 8 && digit(s[6]) && s[7] == ' ') level = s.substr(6, 1), name = s.substr(8);
	else if (s.size() > 8 && digit(s.back()) && starts(s.substr(s.size() - 8), " level ")) level = s.substr(s.size() - 1), name = s.substr(0, s.size() - 8);
	if (name.empty() || !whole(name, out)) return false;
	out += std::string(tr(" (nível ", " (level ", " (nivel ")) + std::string(level) + ")";
	return true;
}

template<class F> void split(std::string_view s, std::string_view by, F f)
{
	for (size_t p; (p = s.find(by)) != s.npos; s.remove_prefix(p + by.size())) f(s.substr(0, p));
	f(s);
}

/// "Pikemen, Archers & Halberdiers": cada pedaço por si. Pedaço desconhecido fica em inglês.
bool list(std::string_view s, std::string &out)
{
	bool all = true, first = true;
	out.clear();
	split(s, ", ", [&](std::string_view part) {
		part = trim(part);
		std::string text;
		if (!graded(part, text)) {
			bool head = true;
			std::string joined;
			const std::string_view by = part.find(" & ") != part.npos ? " & " : " and ";
			split(part, by, [&](std::string_view one) {
				std::string t;
				if (!graded(trim(one), t)) t = std::string(one), all = false;
				joined += (head ? "" : std::string(" ") + tr("e", "and", "y") + " ") + t;
				head = false;
			});
			text = joined;
		}
		out += (first ? "" : ", ") + text;
		first = false;
	});
	return all;
}

bool find(const std::string &s, std::string &out)
{
	if (graded(trim(s), out)) return true;
	struct Label {
		const char *en, *pt, *es;
	};
	for (const Label &l : { Label { "Abilities:", "Habilidades:", "Habilidades:" }, Label { "Build:", "Produz:", "Produce:" }, Label { "Research:", "Pesquisa:", "Investiga:" }, Label { "Note:", "Nota:", "Nota:" }, Label { "Damage:", "Dano:", "Daño:" } })
		if (starts(s, l.en)) {
			const std::string_view rest = trim(std::string_view(s).substr(strlen(l.en)));
			std::string text;
			const bool known = graded(rest, text) || list(rest, text);
			out = std::string(tr(l.pt, l.en, l.es)) + (rest.empty() ? "" : " " + text);
			return known || rest.empty();
		}
	return s.find(", ") != s.npos || s.find(" & ") != s.npos ? list(s, out) : false;
}
} // namespace

bool gameTextKnown(const std::string &s)
{
	std::string out;
	return find(s, out);
}

std::string gameText(const std::string &s)
{
	std::string out;
	return gLang == Lang::En || s.empty() || !find(s, out) ? s : out;
}

std::string gameName(const std::string &s)
{
	std::string out = gameText(s);
	if (out != s || std::any_of(s.begin(), s.end(), [](char c) { return c >= 'a' && c <= 'z'; })) return out;
	for (size_t i = 0; i < out.size(); i++) {
		const size_t end = std::min(out.find(' ', i), out.size());
		const bool small = i && (out.compare(i, end - i, "OF") == 0 || out.compare(i, end - i, "THE") == 0);
		if ((i && out[i - 1] != ' ' && out[i - 1] != '-' && out[i - 1] != '(') || small) out[i] = low(out[i]);
	}
	return out;
}

void localize(Rules &r)
{
	for (UnitDef &u : r.units) u.name = gameName(u.name), u.desc = gameText(u.desc), u.abilitiesText = gameText(u.abilitiesText), u.targetText = gameText(u.targetText);
	for (BuildDef &b : r.builds) b.name = gameName(b.name), b.desc = gameText(b.desc), b.info = gameText(b.info), b.targetText = gameText(b.targetText);
	for (TechDef &t : r.techs) t.name = gameName(t.name), t.desc = gameText(t.desc);
	for (ItemDef &i : r.loot.items) i.name = gameName(i.name), i.desc = gameText(i.desc);
	for (ItemSet &s : r.loot.sets) s.name = gameName(s.name);
	for (QuestDef &q : r.loot.quests)
		for (std::string *s : { &q.name, &q.offer, &q.now, &q.waiting, &q.done, &q.summary }) *s = gameText(*s);
}
