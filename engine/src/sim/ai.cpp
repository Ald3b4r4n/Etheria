#include "sim/ai.h"

namespace {
// Seis níveis, como no original: escudeiro, cavaleiro, lorde, príncipe, senhor da guerra e imperador.
constexpr int kTop = 5;
constexpr int kThinkEvery[kTop + 1] = { 90, 50, 30, 20, 15, 10 };     // passos entre decisões
constexpr int kWorkers[kTop + 1] = { 3, 5, 6, 8, 9, 10 };
constexpr int kWaveGap[kTop + 1] = { 240, 150, 100, 75, 65, 55 };     // segundos entre ataques
constexpr int kFirstWave[kTop + 1] = { 480, 330, 240, 200, 180, 160 };
constexpr int kFirstSize[kTop + 1] = { 5, 7, 9, 10, 11, 12 };
constexpr int kHelp[kTop + 1] = { 0, 0, 0, 2, 3, 4 };                 // renda de ajuda por decisão, em cada recurso
} // namespace

void Ai::order(Ent &e, Order o)
{
	Cmd c;
	c.player = u8(me);
	c.ids = { e.id };
	c.order = o;
	w.command(c);
}

Ent *Ai::nearest(int cx, int cy, const std::function<bool(const Ent &)> &ok)
{
	Ent *best = nullptr;
	int bestD = 1 << 30;
	for (int i : w.alive) {
		Ent &e = w.ents[size_t(i)];
		int d = (e.cx - cx) * (e.cx - cx) + (e.cy - cy) * (e.cy - cy);
		if (d < bestD && ok(e)) best = &e, bestD = d;
	}
	return best;
}

void Ai::think()
{
	Player &p = w.players[size_t(me)];
	const int level = std::clamp(p.level, 0, kTop);
	p.ai.nextThink = w.now + kThinkEvery[level] + w.rng.range(0, 10);
	if (!p.ai.nextWave) {
		p.ai.nextWave = secs(kFirstWave[level] + w.rng.range(-30, 60));
		p.ai.waveSize = kFirstSize[level];
	}
	// Nos níveis altos a IA recebe uma ajuda pequena de renda, como compensação pela tática.
	if (kHelp[level])
		for (i32 &r : p.res) r = std::max(r, std::min(w.stockLimit(me), r + kHelp[level]));

	if (p.mind == Mind::Still) return; // só se defende, e isso as tropas fazem sozinhas
	std::vector<Ent *> builders, army;
	for (int i : w.alive) {
		Ent &e = w.ents[size_t(i)];
		if (e.owner != me || e.kind != Kind::Unit || e.hidden || e.hero) continue;
		const UnitDef &u = w.unit(e);
		if ((u.abilities & kBuilder) && u.buildSkill >= 8 && u.life < 200) builders.push_back(&e);
		else army.push_back(&e);
	}
	if (p.mind == Mind::March) {
		march(army);
		return;
	}
	if (w.hasTech(me, "PTRA")) {
		auto lo = std::min_element(p.res.begin(), p.res.end()), hi = std::max_element(p.res.begin(), p.res.end());
		if (*lo < 150 && *hi > 700) {
			Cmd c;
			c.type = CmdType::Trade;
			c.player = u8(me);
			c.x = int(hi - p.res.begin()), c.y = int(lo - p.res.begin());
			w.command(c);
		}
	}
	workers(builders);
	produce();
	if (w.rng.chance(level == 0 ? 20 : 50)) research();
	if (Ent *hero = w.get(p.hero)) heroWork(*hero, int(army.size()));
	war(army);
}

/// Sem castelo não há o que construir: o exército e o herói vão atrás do inimigo mais próximo.
void Ai::march(std::vector<Ent *> &army)
{
	Player &p = w.players[size_t(me)];
	if (Ent *hero = w.get(p.hero)) army.push_back(hero);
	if (w.now < secs(w.script.castles ? 120 : 20)) return; // com castelo, o jogador tem tempo de se arrumar
	for (Ent *e : army) {
		if (e->order.act != Act::Idle || e->foe) continue;
		Ent *goal = nearest(e->cx, e->cy, [&](const Ent &t) { return w.hostile(me, t.owner) && t.owner != kWild && !t.hidden; });
		if (goal) order(*e, { Act::AttackMove, 0, goal->cx, goal->cy, {}, 0 });
	}
}

bool Ai::place(Ent &builder, Code c)
{
	Player &p = w.players[size_t(me)];
	const BuildDef &b = w.rules->builds[size_t(w.rules->build(c))];
	// Perto do castelo, deixando corredor entre os prédios.
	int best = 1 << 30, bx = 0, by = 0;
	for (int tries = 0; tries < 90; tries++) {
		int r = 7 + tries / 6;
		int x = p.startX + w.rng.range(-r, r), y = p.startY - 4 + w.rng.range(-r, r);
		if (!w.fits(c, x, y, me, builder.id)) continue;
		int left = baseLeft(x, b.w), tight = 0;
		for (int yy = y - 2; yy <= y + b.h + 1; yy++)
			for (int xx = left - 2; xx <= left + b.w + 1; xx++)
				if (!w.in(xx, yy) || w.building[w.at(xx, yy)] || w.ground[w.at(xx, yy)] != kFree) tight++;
		int d = (x - p.startX) * (x - p.startX) + (y - p.startY) * (y - p.startY) + tight * 40;
		if (b.tower) d = std::abs(d - 200);
		if (d < best) best = d, bx = x, by = y;
	}
	if (best == 1 << 30) return false;
	order(builder, { Act::Build, 0, i16(bx), i16(by), c, 0 });
	return true;
}

void Ai::construct(std::vector<Ent *> &idle)
{
	if (idle.empty()) return;
	Player &p = w.players[size_t(me)];
	const Rules &r = *w.rules;
	// Obras paradas primeiro.
	for (int i : w.alive) {
		Ent &e = w.ents[size_t(i)];
		if (idle.empty()) return;
		if (e.owner == me && e.kind == Kind::Building && !e.built && e.guests.empty()) {
			order(*idle.back(), { Act::Repair, e.id, 0, 0, {}, 0 });
			idle.pop_back();
		}
	}
	for (int i : w.alive) {
		const Ent &e = w.ents[size_t(i)];
		if (e.owner == me && e.kind == Kind::Unit && e.order.act == Act::Build) return; // uma obra por vez a caminho
	}
	std::map<u32, int> have;
	int prod = 0, towers = 0;
	for (int i : w.alive) {
		const Ent &e = w.ents[size_t(i)];
		if (e.owner != me || e.kind != Kind::Building) continue;
		const BuildDef &b = w.build(e);
		have[b.code.v & 0xFFFFFF]++;
		if (b.tower) towers++;
		if (const ProductList *l = r.products(b.code, p.race))
			for (const ProductItem &it : l->items)
				if (it.kind == kItemUnit && !(r.unit(it.code) >= 0 && r.units[size_t(r.unit(it.code))].buildSkill >= 8)) {
					prod++;
					break;
				}
	}
	Code pick;
	int bestScore = -1;
	for (const BuildOption &o : w.buildMenu(me)) {
		if (o.wall) continue;
		Why why = w.canBuild(me, o.code);
		if (why == Why::NeedsBuilding) continue;
		const BuildDef &b = r.builds[size_t(r.build(o.code))];
		int n = have[b.code.v & 0xFFFFFF], score = 0;
		if (b.keep) score = p.keepLevel < 0 && n == 0 ? 1000 : 0;
		else if (o.tower) score = towers < 1 + p.keepLevel + p.level ? 25 : 0;
		else {
			bool makesUnits = false, makesBuilder = false;
			if (const ProductList *l = r.products(o.code, p.race))
				for (const ProductItem &it : l->items) {
					int u = r.unit(it.code);
					if (u < 0) continue;
					if (r.units[size_t(u)].buildSkill >= 8) makesBuilder = true;
					else makesUnits = true;
				}
			if (n == 0) score = makesUnits ? (prod == 0 ? 400 : 120) : 60;
			else if (n < 2 && makesUnits && p.keepLevel >= 2) score = 20;
			if (makesBuilder && n == 0) score = 600;
			if (p.armies + 3 >= p.limit && b.armyLimit > 0 && n < 4) score += 45;
		}
		score = score * w.rng.range(80, 120) / 100;
		if (score > bestScore && score > 0) bestScore = score, pick = o.code;
	}
	if (!pick || w.canBuild(me, pick) != Why::Ok) return; // junta recursos para o que quer
	Ent *b = idle.back();
	if (place(*b, pick)) {
		idle.pop_back();
		if (!idle.empty() && idle.size() > 1) { // mais um para ajudar
			order(*idle.back(), b->order);
			idle.pop_back();
		}
	}
}

void Ai::workers(std::vector<Ent *> &builders)
{
	Player &p = w.players[size_t(me)];
	std::vector<Ent *> idle;
	int total = 0;
	for (int i : w.alive)
		if (const Ent &e = w.ents[size_t(i)]; e.owner == me && e.kind == Kind::Unit && (w.unit(e).abilities & kBuilder) && w.unit(e).buildSkill >= 8) total++;
	for (Ent *b : builders)
		if (b->order.act == Act::Idle && b->queue.empty()) idle.push_back(b);

	// Fabrica construtores no prédio que souber fazê-los.
	const Code kind = w.rules->builderOf(p.race);
	if (total < kWorkers[std::clamp(p.level, 0, kTop)])
		for (int i : w.alive) {
			Ent &e = w.ents[size_t(i)];
			if (e.owner != me || e.kind != Kind::Building || !e.built || !e.items.empty()) continue;
			auto menu = w.menuOf(e);
			if (std::none_of(menu.begin(), menu.end(), [&](const ProductItem &m) { return m.code == kind; })) continue;
			Cmd c;
			c.type = CmdType::Produce;
			c.player = u8(me);
			c.ids = { e.id };
			c.code = kind;
			w.command(c);
			break;
		}

	construct(idle);
	// Conserta o que está quebrado; o resto trabalha nas minas.
	for (Ent *b : idle) {
		Ent *broken = nearest(b->cx, b->cy, [&](const Ent &e) { return e.owner == me && e.kind == Kind::Building && e.built && e.hp < e.maxHp * 3 / 4 && w.now - e.hurtAt > secs(6); });
		if (broken) {
			order(*b, { Act::Repair, broken->id, 0, 0, {}, 0 });
			continue;
		}
		if (total <= 2) continue; // guarda os últimos para obras
		// A mina do recurso que mais falta vem primeiro.
		int need = int(std::min_element(p.res.begin(), p.res.end()) - p.res.begin());
		auto open = [&](const Ent &e) { return e.owner == me && e.kind == Kind::Building && e.built && w.build(e).mine >= 0; };
		Ent *mine = nearest(b->cx, b->cy, [&](const Ent &e) { return open(e) && w.build(e).mine == need && e.guests.size() < 4; });
		if (!mine) mine = nearest(b->cx, b->cy, [&](const Ent &e) { return open(e) && e.guests.size() < 2; });
		if (mine && w.rng.chance(40)) order(*b, { Act::Enter, mine->id, 0, 0, {}, 0 });
	}
	// Com obra para fazer e ninguém livre, tira gente da mina.
	if (builders.empty() && total > 0 && w.rng.chance(35))
		for (int i : w.alive)
			if (Ent &e = w.ents[size_t(i)]; e.owner == me && e.kind == Kind::Building && w.build(e).mine >= 0 && !e.guests.empty()) {
				Cmd c;
				c.type = CmdType::Eject;
				c.player = u8(me);
				c.ids = { e.id };
				w.command(c);
				break;
			}
}

void Ai::produce()
{
	Player &p = w.players[size_t(me)];
	const Rules &r = *w.rules;
	const bool saving = p.armies >= p.limit;
	for (int i : std::vector<int>(w.alive)) {
		Ent &e = w.ents[size_t(i)];
		if (e.owner != me || e.kind != Kind::Building || !e.built || e.items.size() >= (p.level >= 2 ? 2u : 1u)) continue;
		Code pick;
		int bestScore = 0;
		for (const ProductItem &m : w.menuOf(e)) {
			if (w.canMake(me, e, m.code) != Why::Ok) continue;
			int score = 0;
			if (m.kind == kItemUpgrade) score = w.build(e).keep ? (p.armies + 2 >= p.limit ? 400 : 90) : 60;
			else if (m.kind == kItemUnit) {
				const UnitDef &u = r.units[size_t(r.unit(m.code))];
				if (u.buildSkill >= 8 || saving) continue;
				score = 40 + u.life / 4 + u.damage * 2 + u.combat * 4 + (u.range ? 25 : 0);
				if (u.general) score += 40;
				if (u.damage == 0) score = 0;
			}
			score = score * w.rng.range(50, 150) / 100;
			if (score > bestScore) bestScore = score, pick = m.code;
		}
		if (!pick) continue;
		Cmd c;
		c.type = CmdType::Produce;
		c.player = u8(me);
		c.ids = { e.id };
		c.code = pick;
		w.command(c);
	}
}

void Ai::research()
{
	Player &p = w.players[size_t(me)];
	std::vector<std::pair<EntId, Code>> can;
	for (int i : w.alive) {
		Ent &e = w.ents[size_t(i)];
		if (e.owner != me || e.kind != Kind::Building || !e.built || e.items.size() > 1) continue;
		for (const ProductItem &m : w.menuOf(e)) {
			int t = w.rules->tech(m.code);
			if (t < 0 || w.rules->techs[size_t(t)].effects.empty() || w.canMake(me, e, m.code) != Why::Ok) continue;
			// Só pesquisa com folga: tropa vem antes.
			Cost c = w.costOf(me, m.code);
			bool rich = true;
			for (size_t k = 0; k < kResCount; k++) rich &= !c[k] || p.res[k] >= c[k] + 150;
			if (rich) can.push_back({ e.id, m.code });
		}
	}
	if (can.empty()) return;
	auto [id, code] = can[size_t(w.rng.range(0, int(can.size()) - 1))];
	Cmd c;
	c.type = CmdType::Produce;
	c.player = u8(me);
	c.ids = { id };
	c.code = code;
	w.command(c);
}

/// Recados do herói: beber poção, abrir baú, cumprir missão.
bool Ai::errand(Ent &hero, int army)
{
	Player &p = w.players[size_t(me)];
	if (p.level < 1) return false;
	const auto far = [&](int x, int y) { return std::max(std::abs(x - hero.cx), std::abs(y - hero.cy)); };
	const auto &bag = p.heroSetup.pack.bag;
	const bool full = std::find(bag.begin(), bag.end(), i16(0)) == bag.end();
	for (const Chest &c : w.chests)
		if (!full && !c.empty() && far(c.cx, c.cy) < 28 && w.knows(me, c.cx, c.cy)) {
			order(hero, { Act::Move, 0, c.cx, c.cy, {}, 0 });
			return true;
		}
	if (!w.options().quests) return false;
	if (const QuestDef *q = w.questOf(me)) {
		const Ent *house = w.get(p.quest.house);
		if (!house || !w.questMet(me, *q)) return false;
		order(hero, { Act::Visit, house->id, house->cx, house->cy, {}, 0 });
		return true;
	}
	if (army < 4 || !w.rng.chance(12)) return false;
	const Ent *house = nearest(hero.cx, hero.cy, [&](const Ent &e) { return e.kind == Kind::Building && w.build(e).shrine && w.now >= e.rest && far(e.cx, e.cy) < 50; });
	if (house) order(hero, { Act::Visit, house->id, house->cx, house->cy, {}, 0 });
	return house != nullptr;
}

/// Escolhe a magia pela hora: curar quem precisa, ferir e amaldiçoar quem está perto, chamar ajuda na calma.
bool Ai::magic(Ent &hero, int army)
{
	if (hero.spellReady > w.now) return false;
	const Player &p = w.players[size_t(me)];
	const int radius = w.spellRadius(hero);
	int foes = 0, friends = 0, hurt = 0, mines = 0, broken = 0;
	for (int i : w.alive) {
		const Ent &e = w.ents[size_t(i)];
		if (e.hidden || e.id == hero.id || w.distance(hero, e) > radius) continue;
		if (e.kind == Kind::Building) mines += w.build(e).mine >= 0 && w.convertible(me, e), broken += e.owner == me && e.built && e.hp < e.maxHp / 2;
		else if (w.hostile(me, e.owner)) foes += w.sees(me, e);
		else if (w.allied(me, e.owner)) friends++, hurt += e.hp < e.maxHp * 2 / 3;
	}
	const bool weak = hero.hp < hero.maxHp / 2;
	int best = 0, pick = -1;
	for (int s = 0; s < kSpells; s++) {
		if (!w.spellGrade(hero, s) || w.manaCost(hero, s) > hero.mana) continue;
		int score = 0;
		switch (World::spellKind(s)) {
		case 'H': score = s == spHealSelf ? (weak ? 90 : 0) : (weak ? 60 : 0) + 15 * std::min(hurt, 5); break;
		case 'A': score = s == spDestruction ? 0 : foes >= 2 ? 40 + 8 * std::min(foes, 8) : foes ? 25 : 0; break;
		case 'C': score = foes >= 3 ? 35 + 5 * std::min(foes, 8) : 0; break;
		case 'S': score = s == spResurrection || s == spCallDead ? (w.bones.size() > 2 && foes ? 45 : 0) : s == spEyeOfOros ? 0 : foes ? 60 : hero.mana * 10 >= hero.maxMana * 8 && (p.armies < p.limit || army < 6) ? 45 : 0; break;
		case 'B': score = foes >= 2 && friends >= 2 ? 45 : 0; break;
		default: score = s == spAcquire ? 80 * std::min(mines, 1) : s == spEarthpower ? 60 * std::min(broken, 1) : s == spBrew && !p.heroSetup.pack.potions[kHealing] ? 40 : (s == spCreateItem || s == spRuneItem) && !foes && hero.mana == hero.maxMana ? 40 : 0; break;
		}
		if (!score) continue;
		score = score * w.rng.range(60, 140) / 100;
		if (score > best) best = score, pick = s;
	}
	// Com pouco em jogo, guarda o mana para depois.
	if (pick < 0 || !w.rng.chance(20 + 10 * p.level + best / 2)) return false;
	const int n = World::choices(pick);
	order(hero, { Act::Cast, 0, i16(n ? w.rng.range(0, n - 1) : 0), 0, {}, u8(pick) });
	return true;
}

void Ai::heroWork(Ent &hero, int army)
{
	Player &p = w.players[size_t(me)];
	if (p.level >= 1 && hero.order.act != Act::Cast && magic(hero, army)) return;
	if (hero.hp < hero.maxHp / 3 && p.heroSetup.pack.potions[kHealing] && p.level >= 1) {
		Cmd c;
		c.type = CmdType::Pack, c.player = u8(me), c.arg = paDrink, c.x = kHealing;
		w.command(c);
	}
	if (hero.hp < hero.maxHp / 3) {
		if (std::abs(hero.cx - p.startX) + std::abs(hero.cy - p.startY) > 8) order(hero, { Act::Move, 0, i16(p.startX), i16(p.startY), {}, 0 });
		return;
	}
	if (hero.order.act != Act::Idle || hero.foe) return;
	if (errand(hero, army)) return;
	// Toma as minas: as neutras primeiro, depois as do inimigo mal guardadas.
	Ent *mine = nearest(hero.cx, hero.cy, [&](const Ent &e) {
		if (e.kind != Kind::Building || w.build(e).mine < 0 || w.allied(e.owner, me)) return false;
		if (e.cx == p.ai.lastFailX && e.cy == p.ai.lastFailY) return false;
		int far = std::max(std::abs(e.cx - p.startX), std::abs(e.cy - p.startY));
		if (e.owner == kNeutral) return far < 60 + army * 6 || w.now > secs(600);
		return army >= 8 && far < 90;
	});
	if (mine && p.res[kGold] < 400) {
		// Sem ouro nada anda: vale a pena ir um pouco mais longe por ele.
		int d = std::max(std::abs(mine->cx - hero.cx), std::abs(mine->cy - hero.cy));
		Ent *gold = nearest(hero.cx, hero.cy, [&](const Ent &e) { return e.kind == Kind::Building && e.owner == kNeutral && w.build(e).mine == kGold; });
		if (gold && std::max(std::abs(gold->cx - hero.cx), std::abs(gold->cy - hero.cy)) < d * 2 + 10) mine = gold;
	}
	if (mine) {
		order(hero, { Act::Convert, mine->id, mine->cx, mine->cy, {}, 0 });
		p.ai.lastFailX = i16(w.rng.chance(20) ? mine->cx : -1);
		p.ai.lastFailY = mine->cy;
	}
}

void Ai::war(std::vector<Ent *> &army)
{
	Player &p = w.players[size_t(me)];
	const int level = std::clamp(p.level, 0, kTop);
	// Defesa: alguém está batendo num prédio nosso.
	Ent *raided = nullptr;
	for (int i : w.alive) {
		Ent &e = w.ents[size_t(i)];
		if (e.owner == me && e.kind == Kind::Building && w.now - e.hurtAt < secs(5) && e.hurtBy) raided = &e;
	}
	if (raided) {
		for (Ent *e : army)
			if (e->order.act == Act::Idle && !e->foe) order(*e, { Act::AttackMove, 0, raided->cx, i16(std::min(w.h - 2, raided->cy + w.build(*raided).h + 1)), {}, 0 });
		return;
	}
	if (w.now < p.ai.nextWave || int(army.size()) < std::min(p.ai.waveSize, std::max(4, p.limit * 6 / 10))) {
		// Reúne quem ficou espalhado.
		for (Ent *e : army)
			if (e->order.act == Act::Idle && !e->foe && std::max(std::abs(e->cx - p.startX), std::abs(e->cy - p.startY)) > 22)
				order(*e, { Act::AttackMove, 0, i16(p.startX + w.rng.range(-5, 5)), i16(p.startY + w.rng.range(2, 7)), {}, 0 });
		return;
	}
	const bool flags = w.script.goal == Goal::Flags;
	Ent *goal = flags ? nearest(p.startX, p.startY, [&](const Ent &e) { return w.isFlag(e) && !w.allied(me, e.owner); }) : nullptr;
	const EntId flag = goal ? goal->id : 0;
	if (!goal || w.rng.chance(flags ? 25 : 0)) goal = nearest(p.startX, p.startY, [&](const Ent &e) { return e.kind == Kind::Building && w.hostile(me, e.owner) && (e.owner == kWild ? army.size() > 14 && w.rng.chance(6) : (w.build(e).mine < 0 && !w.isFlag(e)) || w.rng.chance(25)); });
	if (!goal) return;
	Cmd c;
	c.player = u8(me);
	for (Ent *e : army) c.ids.push_back(e->id);
	if (Ent *hero = w.get(p.hero); hero && hero->hp > hero->maxHp / 2 && hero->order.act != Act::Convert) c.ids.push_back(hero->id);
	c.order = { Act::AttackMove, 0, goal->cx, i16(std::min(w.h - 2, goal->cy + w.build(*goal).h + 1)), {}, 0 };
	w.command(c);
	if (goal->id == flag) { // quem converte toma a bandeira enquanto os outros limpam o caminho
		Cmd take = c;
		take.ids.clear(), take.queued = true;
		take.order = { Act::Convert, flag, goal->cx, goal->cy, {}, 0 };
		for (EntId id : c.ids)
			if (const Ent *e = w.get(id); e && (w.unit(*e).abilities & kConverter)) take.ids.push_back(id);
		if (!take.ids.empty()) w.command(take);
	}
	p.ai.nextWave = w.now + secs(kWaveGap[level] + w.rng.range(-15, 30));
	p.ai.waveSize = std::min(40, p.ai.waveSize + 2 + level);
}
