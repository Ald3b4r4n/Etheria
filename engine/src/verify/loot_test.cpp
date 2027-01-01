// Itens, missões, lojas, covis, atitudes, formações e opções da batalha avulsa. Uso: loot_test <pasta do jogo>
#include "sim/world.h"

#include <cstdio>
#include <set>

namespace {
int bad = 0;
void check(const char *what, bool ok)
{
	printf("%s %s\n", ok ? "ok   " : "FALHA", what);
	bad += !ok;
}
Cmd order(EntId who, Act act, EntId target = 0, int x = 0, int y = 0, int arg = 0)
{
	Cmd c;
	c.ids = { who };
	c.order = { act, target, i16(x), i16(y), {}, u8(arg) };
	return c;
}
Cmd bag(int act, int x, int y = -1)
{
	Cmd c;
	c.type = CmdType::Pack, c.arg = act, c.x = x, c.y = y;
	return c;
}
} // namespace

int main(int argc, char **argv)
{
	if (argc < 2) return printf("loot_test PASTA_DO_JOGO\n"), 2;
	Vfs vfs;
	Rules rules;
	if (!vfs.open(argv[1]) || !rules.load(vfs)) return printf("%s %s\n", vfs.error.c_str(), rules.error.c_str()), 1;
	const Loot &loot = rules.loot;
	Rng rng;
	rng.seed(5);

	// Os dados.
	int shrine = 0, tomb = 0, texts = 0, prizes = 0;
	for (const QuestDef &q : loot.quests) {
		(q.house == Code("BMSH") ? shrine : tomb)++;
		texts += !q.offer.empty() && !q.waiting.empty() && !q.done.empty() && !q.summary.empty();
		const bool code = q.kind == QuestKind::KillUnit ? rules.unit(q.code) >= 0 : q.kind == QuestKind::RazeBuilding || q.kind == QuestKind::Own ? rules.build(q.code) >= 0 : true;
		const bool pays = q.pay[0] || q.pay[1] || q.pay[2] || q.pay[3] || (q.leader && rules.unit(q.leader) >= 0) || (q.troop && q.troops && rules.unit(q.troop) >= 0) || q.tech || loot.item(q.item);
		if (!code || !pays) printf("  %s %d: codigo %s, lider %s, tropa %s x%d, item %d\n", q.house.str().c_str(), q.number, q.code.str().c_str(), q.leader.str().c_str(), q.troop.str().c_str(), q.troops, q.item);
		prizes += code && pays;
	}
	check("42 missoes de santuario e 44 de mausoleu", shrine == 42 && tomb == 44);
	check("toda missao tem texto, alvo e recompensa", texts == 86 && prizes == 86);
	check("225 itens e 8 conjuntos", loot.items.size() == 225 && loot.sets.size() == 8);
	int empty = 0;
	for (const ItemDef &i : loot.items) empty += i.powers.skills.empty() && i.powers.casts.empty() && std::all_of(i.powers.bonus.begin(), i.powers.bonus.end(), [](i16 v) { return !v; });
	check("todo item soma alguma coisa ao heroi", empty == 0);
	std::set<std::string> names;
	for (int i = 0; i < 16; i++)
		for (int k = 0; k < 5; k++) names.insert(loot.name(i, rng));
	check("nomes sorteados", names.size() > 60 && !names.count(""));

	Scenario map;
	if (!loadScenario(vfs, "THE HILL.SCN", map)) return printf("mapa ilegivel\n"), 1;
	GameSetup g;
	for (int i = 0; i < 2; i++) {
		PlayerSetup &p = g.players[size_t(i)];
		p.ctl = Ctl::Human, p.race = 0, p.team = i, p.color = i;
	}
	World w;
	auto run = [&](int seconds) {
		std::vector<Event> all;
		for (int i = 0; i < seconds * kTicksPerSecond; i++) {
			w.tick();
			all.insert(all.end(), w.events.begin(), w.events.end());
		}
		return all;
	};
	auto news = [&](const std::vector<Event> &all, int what) { return std::any_of(all.begin(), all.end(), [&](const Event &e) { return e.type == Ev::Quest && (e.arg & 255) == what; }); };
	auto begin = [&] { return w.start(rules, map, g); };
	auto put = [&](Code c, int owner, int dx, int dy) -> EntId {
		const Ent &h = *w.get(w.players[0].hero);
		for (int r = 0; r < 60; r++)
			for (int y = -r; y <= r; y++)
				for (int x = -r; x <= r; x++)
					if (std::max(std::abs(x), std::abs(y)) == r && w.fits(c, h.cx + dx + x, h.cy + dy + y, -1)) return w.spawnBuilding(c, owner, h.cx + dx + x, h.cy + dy + y, true)->id;
		return 0;
	};
	if (!begin()) return printf("partida\n"), 1;
	check("baus espalhados na batalha avulsa", w.chests.size() >= 3);

	// Inventário.
	Pack &k = w.players[0].heroSetup.pack;
	const EntId hero = w.players[0].hero;
	const ItemDef *helm = nullptr, *ring = nullptr;
	for (const ItemDef &i : loot.items) {
		if (Loot::placeOf(i) == 6 && i.powers.bonus[hbCombat] > 0 && !helm) helm = &i;
		if (Loot::placeOf(i) == 4 && i.powers.bonus[hbArmor] > 0 && !ring) ring = &i;
	}
	const int combat = w.combatOf(*w.get(hero));
	w.chests.clear();
	w.chests.push_back({ w.get(hero)->cx, w.get(hero)->cy, { i16(helm->id), i16(helm->id), i16(ring->id), i16(ring->id) } });
	run(1);
	check("o bau espera: o heroi de uma pessoa nao pega sozinho", w.chests.size() == 1 && !w.chests[0].empty() && !k.worn[6] && !k.bag[0]);
	const auto move = [&](int from, int to) {
		Cmd c = bag(paMove, from, to);
		c.order.x = w.chests[0].cx, c.order.y = w.chests[0].cy;
		w.command(c);
	};
	move(kSlotChest, kSlotWorn + 4);
	check("um elmo nao cabe no dedo", !k.worn[4] && w.chests[0].items[0] == helm->id);
	move(kSlotChest, kSlotWorn + 6), move(kSlotChest + 1, kSlotBag), move(kSlotChest + 2, kSlotWorn + 5), move(kSlotChest + 3, kSlotWorn + 4);
	check("do bau para o corpo e para a mochila", k.worn[6] == helm->id && k.worn[4] == ring->id && k.worn[5] == ring->id && k.bag[0] == helm->id);
	check("o bau vazio fica aberto no lugar", w.chests.size() == 1 && w.chests[0].empty());
	move(kSlotBag, kSlotChest + 2);
	check("devolver ao bau", w.chests[0].items[2] == helm->id && !k.bag[0]);
	move(kSlotWorn + 4, kSlotChest + 2);
	check("anel no lugar do elmo do bau: nao troca com o dedo", w.chests[0].items[2] == helm->id && k.worn[4] == ring->id);
	move(kSlotChest + 2, kSlotBag), move(kSlotWorn + 4, kSlotBag + 1);
	w.players[0].heroSetup.pack.bag[2] = i16(ring->id), move(kSlotBag + 2, kSlotWorn + 4);
	w.chests[0].cx = i16(w.chests[0].cx + 3), move(kSlotBag, kSlotChest);
	check("longe do bau nada muda", w.chests[0].empty() && k.bag[0] == helm->id);
	w.chests.clear();
	check("quatro pocoes no comeco", k.potions[kHealing] == 4 && !k.potions[kEnergy]);
	check("o que esta vestido vale", w.combatOf(*w.get(hero)) == combat + helm->powers.bonus[hbCombat] + 2 * ring->powers.bonus[hbCombat]);
	w.command(bag(paTakeOff, 6));
	check("tirar o elmo", !k.worn[6] && w.combatOf(*w.get(hero)) < combat + helm->powers.bonus[hbCombat] + 1);
	w.command(bag(paWear, 0));
	check("vestir de novo", k.worn[6] == helm->id && !k.bag[0]);
	w.get(hero)->hp = 40;
	w.command(bag(paDrink, kHealing));
	check("pocao de cura", w.get(hero)->hp >= 90 && k.potions[kHealing] == 3);
	w.command(bag(paDrop, 1));
	run(1);
	check("largar um item deixa um bau", w.chests.size() == 1 && w.chests[0].items[0] == ring->id && !k.bag[1]);
	w.players[0].ctl = Ctl::Ai;
	w.players[0].heroSetup.pack.worn[4] = 0;
	w.get(hero)->cx = w.chests[0].cx, w.get(hero)->cy = w.chests[0].cy;
	run(1);
	w.players[0].ctl = Ctl::Human;
	check("a maquina se serve sozinha", w.chests[0].empty() && k.worn[4] == ring->id);

	// Loja.
	w.players[0].res[kGold] = 1000;
	const EntId shop = put("BSFG", kNeutral, 3, 0);
	Ent &s = *w.get(shop);
	for (const ItemDef &i : loot.items)
		if (i.value < 100 && s.goods.size() < 3) s.goods.push_back(i16(i.id));
	w.command(order(hero, Act::Visit, shop));
	auto seen = run(20);
	check("o heroi chega a loja", std::any_of(seen.begin(), seen.end(), [&](const Event &e) { return e.type == Ev::Shop && e.ent == shop; }) && w.shopOf(0));
	const int price = w.priceOf(0, s.goods[0]), good = s.goods[0];
	w.command(bag(paBuy, 0));
	check("comprar", w.players[0].res[kGold] == 1000 - price && !s.goods[0] && (std::count(k.bag.begin(), k.bag.end(), i16(good)) || std::count(k.worn.begin(), k.worn.end(), i16(good))));
	w.command(bag(paBuyPotion, kEnergy));
	check("comprar pocao", k.potions[kEnergy] == 1 && w.players[0].res[kGold] == 1000 - price - w.potionPrice(0));
	k.bag[5] = i16(helm->id);
	const int gold = w.players[0].res[kGold];
	w.command(bag(paSell, 5));
	check("vender", !k.bag[5] && w.players[0].res[kGold] == gold + w.resaleOf(helm->id) && s.goods[0] == helm->id);
	check("loja, santuario e mausoleu nao se convertem", !w.convertible(0, s));

	// Missão: todas, uma por uma.
	const EntId house[2] = { put("BMSH", kNeutral, -6, 2), put("BZMA", kNeutral, 6, 6) };
	int done = 0, paid = 0, lost = 0;
	for (size_t i = 0; i < loot.quests.size(); i++) {
		const QuestDef &q = loot.quests[i];
		const EntId at = house[q.house == Code("BZMA")];
		Player &p = w.players[0];
		w.get(at)->rest = 0, w.get(at)->carry = i16(i + 1);
		p.res = { 0, 0, 0, 0 }, p.quest = {};
		k.bag.fill(0);
		const SkillSet knew = p.heroSetup.skills;
		Ent &h = *w.get(hero);
		h.hp = h.maxHp;
		w.players[1].hero = w.players[1].hero ? w.players[1].hero : 1;
		// A oferta pode mudar quando não dá para cumprir; aqui a resposta vai direto.
		w.command(order(hero, Act::Move, 0, w.get(at)->cx, w.get(at)->cy + w.build(*w.get(at)).h));
		run(i == 0 || i == 42 ? 25 : 2); // troca de lugar só entre um prédio e outro
		Cmd yes;
		yes.type = CmdType::Quest, yes.ids = { at }, yes.arg = 1;
		w.get(at)->carry = i16(i + 1);
		w.command(yes);
		if (w.questOf(0) != &q) {
			printf("  nao aceitou a %zu\n", i);
			continue;
		}
		if (q.kind == QuestKind::Bring) p.res[std::string_view("GMCS").find(q.code[0])] = q.amount;
		else {
			p.quest.count = 0;
			for (int n = 0; n < q.amount; n++) {
				if (q.kind == QuestKind::Kill) w.feat(0, QuestKind::Kill, "AHKX", 1);
				if (q.kind == QuestKind::KillUnit) w.feat(0, QuestKind::Kill, "XXXX", 1), w.feat(0, QuestKind::Kill, q.code, 1);
				if (q.kind == QuestKind::KillHero) w.feat(0, QuestKind::KillHero, "AHHX", 1);
				if (q.kind == QuestKind::Raze) w.feat(0, QuestKind::Raze, "BAAR", 1);
				if (q.kind == QuestKind::RazeBuilding) w.feat(0, QuestKind::Raze, q.code, 1);
				if (q.kind == QuestKind::Convert) w.feat(0, QuestKind::Convert, "BAAR", 1);
				if (q.kind == QuestKind::Own) w.feat(0, QuestKind::Own, q.code, kNeutral);
			}
		}
		const auto had = p.res;
		int men = 0, now = 0;
		for (int a : w.alive) men += w.ents[size_t(a)].owner == 0 && w.ents[size_t(a)].kind == Kind::Unit;
		w.command(order(hero, Act::Visit, at));
		const auto all = run(3);
		if (news(all, qnDone)) done++;
		else printf("  nao terminou a %zu (%d de %d)\n", i, p.quest.count, q.amount);
		for (int a : w.alive) now += w.ents[size_t(a)].owner == 0 && w.ents[size_t(a)].kind == Kind::Unit;
		bool ok = now == men + (q.leader ? 1 : 0) + (q.troop ? q.troops : 0);
		if (q.pay[0]) ok = ok && p.res[0] > had[0] - (q.kind == QuestKind::Bring && q.code[0] == 'G' ? q.amount : 0);
		if (q.item) ok = ok && (std::count(k.bag.begin(), k.bag.end(), i16(q.item)) || std::count(k.worn.begin(), k.worn.end(), i16(q.item)));
		if (q.tech) ok = ok && writeSkills(knew) != writeSkills(p.heroSetup.skills);
		if (!ok) printf("  recompensa errada na %zu: %d -> %d tropas\n", i, men, now);
		paid += ok;
		// As tropas ganhas saem, para caber a próxima.
		for (int a : std::vector<int>(w.alive))
			if (Ent &e = w.ents[size_t(a)]; e.owner == 0 && e.kind == Kind::Unit && !e.hero) {
				Cmd die;
				die.type = CmdType::Demolish, die.ids = { e.id };
				w.command(die);
			}
	}
	check("as 86 missoes se cumprem", done == 86);
	check("as 86 recompensas chegam", paid == 86);
	w.players[0].quest = { house[0], 4, w.now + secs(2), 0, "" };
	lost = news(run(4), qnLost);
	check("o prazo vence", lost && !w.questOf(0));

	// Missões pelas ações de verdade, e recusa.
	if (!begin()) return 1;
	const EntId h2 = w.players[0].hero, sh = put("BMSH", kNeutral, 4, 1);
	int kill12 = -1;
	for (size_t i = 0; i < loot.quests.size(); i++)
		if (loot.quests[i].house == Code("BMSH") && loot.quests[i].kind == QuestKind::Kill && loot.quests[i].amount == 12) kill12 = int(i);
	w.get(sh)->carry = i16(kill12 + 1);
	w.command(order(h2, Act::Visit, sh));
	check("a oferta aparece quando o heroi chega", news(run(15), qnOffer));
	Cmd say;
	say.type = CmdType::Quest, say.ids = { sh }, say.arg = 1;
	w.command(say);
	Cmd die;
	die.type = CmdType::Cheat, die.arg = chKill;
	for (int i = 0; i < 12; i++) die.ids.push_back(w.spawnUnit("AHKX", 1, w.get(h2)->cx + 12, w.get(h2)->cy)->id);
	w.tick();
	w.command(die);
	w.tick();
	check("matar doze inimigos conta para a missao", w.players[0].quest.count >= 12);
	Bytes saved;
	w.save(saved);
	World v;
	check("missao, inventario e baus continuam depois de carregar", v.load(rules, saved) && v.players[0].quest.count == w.players[0].quest.count && v.chests.size() == w.chests.size() && v.players[0].heroSetup.pack.potions[0] == 4 && v.checksum() == w.checksum());
	w.command(order(h2, Act::Visit, sh));
	check("cumprida", news(run(10), qnDone));
	w.command(order(h2, Act::Visit, sh));
	check("o santuario descansa depois", news(run(3), qnClosed));
	w.get(sh)->rest = 0;
	w.command(order(h2, Act::Visit, sh));
	run(3);
	say.arg = 0;
	w.command(say);
	check("recusar fecha o santuario por cinco minutos", w.get(sh)->rest > w.now + secs(290));

	// Covil.
	const EntId den = put("BLGL", kWild, 14, 6);
	w.get(den)->rest = w.now;
	run(2);
	auto gnolls = [&] { int n = 0; for (int i : w.alive) n += w.ents[size_t(i)].home == den; return n; };
	check("o covil solta um bando", gnolls() >= 2);
	die.ids = { den };
	w.command(die);
	EntId boss = 0;
	for (int i : w.alive)
		if (w.ents[size_t(i)].carry && w.ents[size_t(i)].kind == Kind::Unit) boss = w.ents[size_t(i)].id;
	check("o chefe sai do covil destruido", boss && w.get(boss)->level >= 10);
	const size_t before = w.chests.size();
	die.ids = { boss };
	w.command(die);
	check("o chefe deixa o item", w.chests.size() == before + 1);
	const EntId temple = put("BTEL", 1, -14, 6);
	die.ids = { temple };
	w.command(die);
	check("templo destruido volta a ser neutro", w.get(temple) && w.get(temple)->owner == kNeutral && w.get(temple)->hp == w.get(temple)->maxHp);
	w.players[0].heroSetup.pack.bag.fill(i16(helm->id));
	const auto worn = w.players[0].heroSetup.pack.worn;
	die.ids = { h2 };
	w.command(die);
	check("o heroi cai: a mochila cheia fica em tres baus, o vestido nao", !w.players[0].heroSetup.pack.bag[0] && w.players[0].heroSetup.pack.worn == worn && w.chests.size() == before + 4
		&& std::count_if(w.chests.end() - 3, w.chests.end(), [&](const Chest &c) { return std::count(c.items.begin(), c.items.end(), i16(helm->id)) == 4; }) == 3);

	// Atitudes e guarda.
	if (!begin()) return 1;
	const int hx = w.get(w.players[0].hero)->cx, hy = w.get(w.players[0].hero)->cy;
	for (int i : std::vector<int>(w.alive))
		if (Ent &e = w.ents[size_t(i)]; e.owner == kWild && e.kind == Kind::Unit) die.ids = { e.id }, w.command(die);
	auto mood = [&](EntId id, Mood m) { Cmd c; c.type = CmdType::Mood, c.ids = { id }, c.arg = int(m); w.command(c); };
	auto trial = [&](Mood m, int seconds) { // um soldado com o inimigo parado a seis células
		const EntId a = w.spawnUnit("AHKX", 0, hx + 14, hy)->id, b = w.spawnUnit("AHIX", 1, w.get(a)->cx + 5, w.get(a)->cy)->id;
		w.get(b)->hp = w.get(b)->maxHp = 9000;
		Cmd still = order(b, Act::Hold);
		still.player = 1;
		w.command(still);
		mood(a, m);
		const int x0 = w.get(a)->cx;
		w.get(a)->hp = w.get(a)->maxHp = 9000;
		run(seconds);
		const int moved = w.get(a)->cx - x0;
		die.ids = { a, b };
		w.command(die);
		return moved;
	};
	check("covarde foge", trial(Mood::Coward, 4) < -2);
	check("firme nao sai do lugar", trial(Mood::Stand, 4) == 0);
	check("padrao avanca", trial(Mood::Standard, 4) >= 3);
	const EntId scout = w.spawnUnit("AHKX", 0, hx, hy + 3)->id;
	const int sx = w.get(scout)->cx, sy = w.get(scout)->cy;
	mood(scout, Mood::Scout);
	run(12);
	check("batedor anda sozinho", w.get(scout) && (w.get(scout)->cx != sx || w.get(scout)->cy != sy));
	const EntId guard = w.spawnUnit("AHFX", 0, hx + 2, hy + 3)->id;
	w.command(order(guard, Act::Follow, scout, 0, 0, 1));
	run(15);
	check("guarda acompanha", w.get(guard) && w.get(scout) && w.get(guard)->order.act == Act::Follow && w.distance(*w.get(guard), *w.get(scout)) < 10);

	// Formações: cada tropa num lugar, na forma pedida.
	mood(scout, Mood::Standard);
	die.ids = { scout, guard };
	w.command(die);
	std::vector<EntId> squad;
	for (int i = 0; i < 9; i++) squad.push_back(w.spawnUnit(i < 6 ? "AHKX" : "APMX", 0, hx, hy + 4)->id);
	auto shape = [&](Form f) {
		Cmd c = order(squad[0], Act::Move, 0, hx + 3, hy + 6);
		c.ids = squad, c.form = f;
		w.command(c);
		int x0 = 999, x1 = -999, y0 = 999, y1 = -999;
		std::set<std::pair<int, int>> spots;
		for (EntId id : squad) {
			const Order &o = w.get(id)->order;
			spots.insert({ o.x, o.y });
			x0 = std::min<int>(x0, o.x), x1 = std::max<int>(x1, o.x), y0 = std::min<int>(y0, o.y), y1 = std::max<int>(y1, o.y);
		}
		return std::array<int, 3> { int(spots.size()), x1 - x0 + 1, y1 - y0 + 1 };
	};
	bool apart = true;
	for (int f = 0; f < int(Form::kCount); f++) {
		auto [n, a, b] = shape(Form(f));
		printf("  formacao %d: %d lugares, %dx%d\n", f, n, a, b);
		apart &= n == 9;
	}
	check("toda formacao da um lugar a cada um", apart);
	check("fila ampla e coluna sao diferentes", std::max(shape(Form::WideLine)[1], shape(Form::WideLine)[2]) >= 8);

	// Produção sem parar, conserto e regras proibidas.
	Cmd c;
	c.type = CmdType::Cheat, c.arg = chFreeCost, c.x = 1, w.command(c), c.arg = chFreeArmy, w.command(c), c.arg = chInstant, w.command(c);
	EntId keep = 0;
	for (int i : w.alive)
		if (const Ent &e = w.ents[size_t(i)]; e.owner == 0 && e.kind == Kind::Building && w.build(e).keep) keep = e.id;
	Cmd loop;
	loop.type = CmdType::Loop, loop.ids = { keep }, loop.code = rules.builderOf(0);
	w.command(loop);
	const int made = w.players[0].made;
	run(8);
	check("producao sem parar", w.players[0].made >= made + 4);
	w.command(loop);
	check("e para", !w.get(keep)->loop);
	w.get(keep)->hp = w.get(keep)->maxHp / 2;
	Cmd mend;
	mend.type = CmdType::Mend, mend.ids = { keep }, mend.arg = 2;
	w.command(mend);
	run(5);
	check("o predio se conserta", w.get(keep)->hp > w.get(keep)->maxHp / 2 + 10);
	g.options.bans = banTowers | banWalls | banTitans | banDragons;
	g.options.maxKeep = 1;
	if (!begin()) return 1;
	bool towers = false;
	for (const BuildOption &o : w.buildMenu(0)) towers |= o.tower || o.wall;
	check("sem torres nem muros", !towers);
	check("castelo limitado", w.banned("BKK2") && !w.banned("BKK1"));

	// Objetivos novos.
	g.options = {};
	g.goal = Goal::Merchants, g.options.target = 900;
	begin();
	run(2);
	check("antes de juntar ninguem vence", w.winner < 0);
	w.players[0].res.fill(900);
	run(2);
	check("mercadores", w.winner == 0);
	g.goal = Goal::Horde;
	begin();
	int men[2] {};
	for (int i : w.alive)
		if (const Ent &e = w.ents[size_t(i)]; e.owner < 2 && e.kind == Kind::Unit) men[e.owner]++;
	printf("  horda %d, outros %d\n", men[0], men[1]);
	check("a horda comeca com um exercito", men[0] > men[1] + 15);
	g.goal = Goal::Titans;
	begin();
	int titans = 0;
	for (int i : w.alive)
		if (const Ent &e = w.ents[size_t(i)]; e.kind == Kind::Unit) titans += w.unit(e).titan;
	check("um tita para cada lado", titans == 2);

	// Capturar a bandeira: uma de cada lado, que não cai, só muda de dono.
	g.goal = Goal::Flags;
	begin();
	EntId flags[2] {};
	for (int i : w.alive)
		if (const Ent &e = w.ents[size_t(i)]; w.isFlag(e) && e.owner < 2) flags[e.owner] = e.id;
	check("uma bandeira para cada lado", flags[0] && flags[1] && w.flagsOf(0) == std::pair(1, 2));
	Cmd raze;
	raze.type = CmdType::Demolish, raze.ids = { flags[0] };
	w.command(raze);
	raze.type = CmdType::Cheat, raze.arg = chKill, raze.ids = { flags[1] };
	w.command(raze);
	check("a bandeira nao cai", w.get(flags[0]) && w.get(flags[1]) && w.get(flags[1])->owner == 1);
	run(10);
	check("com uma bandeira ninguem vence", w.winner < 0);
	Ent *chief = w.get(w.players[0].hero), *flag = w.get(flags[1]);
	if (chief && flag) {
		Cmd cheat;
		cheat.type = CmdType::Cheat, cheat.arg = chGod, cheat.x = 1, w.command(cheat);
		cheat.arg = chInstant, w.command(cheat);
		Cmd take;
		take.ids = { chief->id }, take.order = { Act::Convert, flag->id, flag->cx, flag->cy, {}, 0 };
		w.command(take);
		for (int k = 0; k < 40 && w.winner < 0; k++) run(5);
	}
	printf("  bandeiras %d de %d aos %d s\n", w.flagsOf(0).first, w.flagsOf(0).second, w.now / kTicksPerSecond);
	check("com todas as bandeiras, vence", w.winner == 0 && w.flagsOf(0).first == 2);

	// Mapa sorteado com tudo.
	RandomMap r;
	r.size = 1, r.terrain = 0, r.temples = 3, r.extras = 3, r.animals = 1, r.seed = 77;
	Scenario m;
	check("mapa sorteado", loadScenario(vfs, r.file(), m));
	int kinds[4] {};
	for (const MapObject &b : m.buildings) {
		const int d = rules.build(b.code);
		if (d < 0) continue;
		const BuildDef &x = rules.builds[size_t(d)];
		kinds[0] += x.temple, kinds[1] += x.shrine, kinds[2] += x.shop, kinds[3] += x.lair;
	}
	printf("  templos %d, santuarios %d, lojas %d, covis %d\n", kinds[0], kinds[1], kinds[2], kinds[3]);
	check("com templos, santuarios, lojas e covis", kinds[0] == 3 && kinds[1] >= 2 && kinds[2] >= 1 && kinds[3] >= 2);
	g.goal = Goal::Standard, g.options.startTowers = g.options.toughStart = true;
	check("comeca", w.start(rules, m, g));
	int guns = 0;
	for (int i : w.alive)
		if (const Ent &e = w.ents[size_t(i)]; e.kind == Kind::Building && e.owner < 2 && w.build(e).tower && !w.build(e).keep) guns += e.tough;
	check("torres reforcadas no comeco", guns >= 2);
	run(60);
	printf(bad ? "%d FALHAS\n" : "tudo certo\n", bad);
	return bad != 0;
}
