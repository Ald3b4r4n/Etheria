// Imprime e confere as regras lidas dos dados do jogador. Uso: rules_test <pasta do jogo>
#include "data/rules.h"
#include "data/sprite.h"

int main(int argc, char **argv)
{
	Vfs vfs;
	if (argc < 2 || !vfs.open(argv[1])) return printf("vfs: %s\n", vfs.error.c_str()), 1;
	Rules r;
	if (!r.load(vfs)) return printf("regras: %s\n", r.error.c_str()), 1;
	int bad = 0;
	auto check = [&](bool ok, const char *what) { if (!ok) printf("FALHOU: %s\n", what), bad++; };
	printf("arquivos %zu, unidades %zu, predios %zu, pesquisas %zu\n", vfs.count(), r.units.size(), r.builds.size(), r.techs.size());
	auto &sword = r.units[size_t(r.unit("AHKX"))];
	check(sword.name == "SWORDSMAN" && sword.combat == 6 && sword.life == 40 && sword.damage == 10 && sword.cost[kMetal] == 20, "espadachim");
	check(r.builds[size_t(r.build("BKK0"))].cost[kStone] == 100, "castelo custa pedra");
	check(r.builds[size_t(r.build("BRG2"))].mine == kGold, "mina de ouro");
	check(r.costOf(raceOf('P'), "PTRA")[kGold] == 600, "excecao de custo do Imperio");
	for (int i = 0; i < int(races().size()); i++) {
		Code b = r.builderOf(i), k = r.keepOf(i), h = r.heroOf(i), t = r.towerOf(i);
		printf("%c %-13s construtor %s %-14s castelo %s heroi %s torre %s opcoes %zu\n", races()[size_t(i)].letter, races()[size_t(i)].name.c_str(), b.str().c_str(), r.nameOf(b).c_str(), k.str().c_str(), h.str().c_str(), t.str().c_str(), r.options(i).size());
		check(r.unit(b) >= 0 && r.build(k) >= 0 && r.unit(h) >= 0 && r.products(k, i) != nullptr, races()[size_t(i)].name.c_str());
		for (auto &o : r.options(i)) check(r.build(o.code) >= 0, o.code.str().c_str());
	}
	static const char *st[] = { "combate", "vel", "armadura", "dano", "alcance", "resist", "visao", "xp", "limite", "renda", "moral", "regen", "tprod", "tobra", "vobra", "conv", "xdano", "xpmorte" };
	int none = 0;
	for (auto &t : r.techs) {
		if (t.effects.empty()) none++;
		if (argc > 2) {
			printf("%s %-28s | %-60s |", t.code.str().c_str(), t.name.c_str(), t.desc.c_str());
			for (auto &e : t.effects) printf(" %s%+d(%d)", st[e.stat], e.value, e.units.empty() ? -1 : int(std::count(e.units.begin(), e.units.end(), true)));
			printf("\n");
		}
	}
	printf("pesquisas sem efeito numerico: %d\n", none);
	int sheets = 0, broken = 0;
	for (auto &n : vfs.withSuffix(".RLE")) {
		Sheet s;
		sheets++;
		if (!decodeRle(vfs.read(n), s)) broken++;
	}
	printf("folhas RLE %d, com erro %d\n", sheets, broken);
	check(broken == 0, "sprites");
	return bad != 0;
}
