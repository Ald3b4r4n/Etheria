// Ordens que mexem em construções (converter pelo raio de comando, construir virado) e as magias que se aprendem.
#include "sim/world.h"

#include <cstdio>

namespace {
int bad = 0;
void check(const char *what, bool ok)
{
	printf("%s %s\n", ok ? "ok   " : "FALHA", what);
	bad += !ok;
}
Cmd order(EntId who, Act act, Code code = {}, int x = 0, int y = 0, int arg = 0)
{
	Cmd c;
	c.ids = { who };
	c.order.act = act, c.order.code = code, c.order.x = i16(x), c.order.y = i16(y), c.order.arg = u8(arg);
	return c;
}
/// O lugar livre mais perto de (x, y) para a construção.
bool spot(const World &w, Code c, int x, int y, int &bx, int &by, bool turned = false)
{
	for (int r = 0; r < 60; r++)
		for (int dy = -r; dy <= r; dy++)
			for (int dx = -r; dx <= r; dx++)
				if (std::max(std::abs(dx), std::abs(dy)) == r && w.fits(c, x + dx, y + dy, -1, 0, turned)) return bx = x + dx, by = y + dy, true;
	return false;
}
} // namespace

int main(int argc, char **argv)
{
	if (argc < 2) return printf("order_test PASTA_DO_JOGO\n"), 2;
	Vfs vfs;
	Rules rules;
	if (!vfs.open(argv[1]) || !rules.load(vfs)) return printf("%s %s\n", vfs.error.c_str(), rules.error.c_str()), 1;
	Scenario map;
	if (!loadScenario(vfs, "THE HILL.SCN", map)) return printf("mapa ilegivel\n"), 1;
	GameSetup g;
	for (int i = 0; i < 2; i++) {
		PlayerSetup &p = g.players[size_t(i)];
		p.ctl = Ctl::Human, p.race = 0, p.team = i, p.color = i;
	}
	World w;
	if (!w.start(rules, map, g)) return printf("partida\n"), 1;
	auto run = [&](int seconds) {
		for (int i = 0; i < seconds * kTicksPerSecond; i++) w.tick();
	};
	Ent *hero = w.get(w.players[0].hero);
	if (!hero) return printf("sem heroi\n"), 1;
	const EntId id = hero->id;
	int hx = hero->cx, hy = hero->cy;

	// Duas construções neutras e uma torre no raio, e uma construção longe.
	Code tower;
	for (const BuildDef &b : rules.builds)
		if (b.tower && !tower) tower = b.code;
	auto put = [&](Code c, int x, int y) {
		int bx, by;
		return spot(w, c, x, y, bx, by) ? w.spawnBuilding(c, kNeutral, bx, by, true)->id : EntId(0);
	};
	const EntId a = put("BABA", hx + 2, hy + 1), b = put("BPFL", hx - 3, hy + 1), t = put(tower, hx, hy + 2), away = put("BABA", hx + 40, hy + 20);
	hero = w.get(id);
	hx = hero->cx, hy = hero->cy; // quem está no lugar de uma construção nova sai da frente
	int near = 0;
	for (EntId e : { a, b, t }) near += e && w.commands(*hero, *w.get(e));
	check("tres construcoes couberam no raio de comando", near == 3);
	check("a construcao distante esta fora do raio", away && !w.commands(*hero, *w.get(away)));
	check("torre nao se converte", !w.convertible(0, *w.get(t)));
	w.command(order(id, Act::Convert));
	run(2);
	check("as duas avancam ao mesmo tempo", w.get(a)->convert > 0 && w.get(b)->convert > 0);
	run(60);
	check("as duas foram convertidas", w.get(a)->owner == 0 && w.get(b)->owner == 0);
	check("a torre e a distante continuam neutras", w.get(t)->owner == kNeutral && w.get(away)->owner == kNeutral);
	check("o heroi nao saiu do lugar e terminou", w.get(id)->cx == hx && w.get(id)->cy == hy && w.get(id)->order.act == Act::Idle);

	const int before = w.commandRadius(*w.get(id));
	w.get(id)->attr[kCharisma] = u8(w.get(id)->attr[kCharisma] + 9);
	check("carisma aumenta o raio", w.commandRadius(*w.get(id)) == before + 3);

	// Construir virado, noutra partida: base espelhada, e continua assim depois de salvar e carregar.
	if (!w.start(rules, map, g)) return printf("partida\n"), 1;
	EntId builder = 0;
	for (int i : w.alive)
		if (const Ent &e = w.ents[size_t(i)]; e.owner == 0 && e.kind == Kind::Unit && (w.unit(e).abilities & kBuilder)) builder = e.id;
	const Code house = "BABA";
	const BuildDef &def = rules.builds[size_t(rules.build(house))];
	int bx = 0, by = 0;
	Cmd rich;
	rich.type = CmdType::Cheat, rich.arg = chFreeCost, rich.x = 1;
	w.command(rich), rich.arg = chAllTech, w.command(rich), rich.arg = chReveal, w.command(rich);
	w.tick();
	check("ha lugar e construtor", builder && spot(w, house, hx + 8, hy + 8, bx, by, true));
	w.command(order(builder, Act::Build, house, bx, by, 1));
	EntId site = 0;
	for (int i = 0; i < 60 * kTicksPerSecond && !site; i++) {
		w.tick();
		for (int k : w.alive)
			if (const Ent &e = w.ents[size_t(k)]; e.kind == Kind::Building && !e.built && e.cx == bx && e.cy == by) site = e.id;
	}
	check("a obra comecou virada", site && World::turned(*w.get(site)));
	auto base = [&](const World &v) {
		for (int y = 0; y < def.h; y++)
			for (int x = 0; x < def.w; x++)
				if ((v.building[size_t(v.at(baseLeft(bx, def.w) + x, by + y))] == site) != def.blocks(def.w - 1 - x, y)) return false;
		return true;
	};
	check("a base no chao esta espelhada", base(w));
	Bytes saved;
	w.save(saved);
	World v;
	check("carrega o jogo salvo", v.load(rules, saved));
	check("continua virada depois de carregar", v.get(site) && World::turned(*v.get(site)) && base(v));
	run(120);
	check("a obra termina", w.get(site) && w.get(site)->built);
	{ // o herói também constrói, menos torres e muros
		const EntId hero = w.players[0].hero;
		int x = 0, y = 0;
		check("ha lugar para a obra do heroi", spot(w, house, w.get(hero)->cx + 10, w.get(hero)->cy + 8, x, y, false));
		w.command(order(hero, Act::Build, house, x, y, 0));
		const Ent *b = nullptr;
		for (int i = 0; i < 200 * kTicksPerSecond && !(b && b->built); i++) {
			w.tick();
			if (const int at = w.building[size_t(w.at(x, y + def.h / 2))]; at && !b) b = w.get(EntId(at));
		}
		check("o heroi constroi", b && b->built && !w.get(hero)->hidden);
		const Code tower = rules.towerOf(w.players[0].race);
		w.command(order(hero, Act::Build, tower, x + 12, y, 0));
		check("o heroi nao ergue torre", tower && w.get(hero)->order.act != Act::Build);
	}

	// Magias: só as aprendidas; cada uma faz o que diz.
	GameSetup m = g;
	m.players[0].hero.spells = 1u << kSpellFireRing | 1u << kSpellRepair | 1u << kSpellAcquire | 1u << kSpellGolem | 1u << kSpellSpiders | 1u << kSpellIceStorm | 1u << kSpellArmageddon;
	m.players[0].hero.attr[kIntelligence] = 12;
	if (!w.start(rules, map, m)) return printf("partida\n"), 1;
	const EntId mage = w.players[0].hero;
	hx = w.get(mage)->cx, hy = w.get(mage)->cy;
	auto cast = [&](int spell, int x, int y) { // com a mana cheia e sem recarga
		Ent &h = *w.get(mage);
		h.mana = h.maxMana = 400, h.ready.fill(0);
		w.command(order(mage, Act::Cast, {}, x, y, spell));
		for (int i = 0; i < 6 * kTicksPerSecond && w.get(mage)->mana >= 390; i++) w.tick();
		return w.get(mage)->mana < 390;
	};
	auto count = [&](Code c, int owner) {
		int n = 0;
		for (int i : w.alive) n += w.ents[size_t(i)].kind == Kind::Unit && w.ents[size_t(i)].owner == owner && w.codeOf(w.ents[size_t(i)]) == c;
		return n;
	};
	check("as seis primeiras o heroi ja sabe", w.learned(*w.get(mage), kSpellHeal) && w.learned(*w.get(mage), kSpellFear));
	check("magia nao aprendida nao sai", !w.learned(*w.get(mage), kSpellDaemon) && !cast(kSpellDaemon, hx, hy) && !count("AADE", 0));
	auto foe = [&](int dx, int dy) { return w.spawnUnit("AHHX", 1, hx + dx, hy + dy)->id; };
	EntId f = foe(2, 0), far_ = foe(20, 0);
	w.get(f)->hp = w.get(f)->maxHp = w.get(far_)->hp = w.get(far_)->maxHp = 5000;
	check("anel de fogo", cast(kSpellFireRing, 0, 0) && w.get(f)->hp < 4950 && w.has(*w.get(f), stBurning) && w.get(far_)->hp == 5000);
	const int fx = w.get(f)->cx, fy = w.get(f)->cy;
	check("tempestade de gelo congela", cast(kSpellIceStorm, fx, fy) && w.has(*w.get(f), stFrozen));
	const EntId mine = put("BABA", hx + 3, hy + 3), house2 = put("BPFL", hx - 4, hy + 2);
	check("tomar minas: a mina muda de dono, o resto nao", cast(kSpellAcquire, 0, 0) && w.get(mine)->owner == (w.build(*w.get(mine)).mine >= 0 ? 0 : kNeutral) && w.get(house2)->owner == (w.build(*w.get(house2)).mine >= 0 ? 0 : kNeutral));
	EntId keep = 0;
	for (int i : w.alive)
		if (const Ent &e = w.ents[size_t(i)]; e.owner == 0 && e.kind == Kind::Building && w.build(e).keep) keep = e.id;
	w.get(keep)->hp = w.get(keep)->maxHp / 4;
	check("consertar", cast(kSpellRepair, 0, 0) && w.get(keep)->hp > w.get(keep)->maxHp / 3);
	check("elemental da terra", cast(kSpellGolem, hx, hy) && count("AAEE", 0) >= 1);
	check("aranhas e rainhas", cast(kSpellSpiders, hx, hy) && count("AKLX", 0) == 8 && count("AKKX", 0) == 8);
	const EntId wall = put("BPFL", hx + 6, hy - 4);
	w.get(wall)->owner = 1;
	const int wallHp = w.get(wall)->hp;
	const bool fell = cast(kSpellArmageddon, 0, 0);
	check("armagedom atinge construcoes", fell && (!w.get(wall) || w.get(wall)->hp < wallHp));
	saved.clear(), w.save(saved);
	World u;
	check("magias aprendidas continuam depois de carregar", u.load(rules, saved) && u.learned(*u.get(mage), kSpellSpiders) && !u.learned(*u.get(mage), kSpellDaemon));
	Cmd all;
	all.type = CmdType::Cheat, all.arg = chSpells, all.x = 1;
	w.command(all), w.tick();
	check("trapaca: todas as magias", w.learned(*w.get(mage), kSpellDaemon));
	all.x = 0, w.command(all), w.tick();
	check("desligar a trapaca deixa as aprendidas", !w.learned(*w.get(mage), kSpellDaemon) && w.learned(*w.get(mage), kSpellSpiders));
	return bad != 0;
}
