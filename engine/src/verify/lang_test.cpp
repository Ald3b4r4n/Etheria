// Confere a tradução dos textos do jogo. Uso: lang_test <pasta do jogo> [listar]
// "listar" escreve o que ficou sem tradução, para virar entrada de scripts/gametext.py.
#include "data/rules.h"
#include "data/scenario.h"
#include "game/gametext.h"
#include "game/lang.h"

#include <set>

int main(int argc, char **argv)
{
	Vfs vfs;
	Rules r;
	if (argc < 2 || !vfs.open(argv[1]) || !r.load(vfs)) return printf("dados: %s%s\n", vfs.error.c_str(), r.error.c_str()), 1;
	std::set<std::string> seen, missing;
	auto one = [&](const std::string &s) {
		if (!s.empty() && seen.insert(s).second && !gameTextKnown(s)) missing.insert(s);
	};
	for (auto &u : r.units) one(u.name), one(u.desc), one(u.abilitiesText), one(u.targetText);
	for (auto &b : r.builds) one(b.name), one(b.desc), one(b.info), one(b.targetText);
	for (auto &t : r.techs) one(t.name), one(t.desc);
	for (auto &i : r.loot.items) one(i.name), one(i.desc);
	for (auto &s : r.loot.sets) one(s.name);
	for (auto &q : r.loot.quests) one(q.name), one(q.offer), one(q.now), one(q.waiting), one(q.done), one(q.summary);
	for (const std::string &f : vfs.withSuffix(".SCN"))
		if (Scenario m; loadScenarioHeader(vfs.read(f), m) && m.name.rfind("C_", 0) != 0) one(m.name);
	if (argc > 2)
		for (const std::string &s : missing) printf("%s\n", s.c_str());
	gLang = Lang::Pt;
	localize(r);
	int bad = 0;
	auto check = [&](const char *en, const char *pt) {
		if (const std::string got = gameName(en); got != pt) printf("%s: %s (esperado %s)\n", en, got.c_str(), pt), bad++;
	};
	check("MINOTAUR SHAMAN", "Xamã minotauro");
	check("nothing like this", "nothing like this");
	gLang = Lang::En;
	check("MINOTAUR SHAMAN", "Minotaur Shaman");
	printf("%d textos, %d sem tradução\n", int(seen.size()), int(missing.size()));
	return bad || !missing.empty();
}
