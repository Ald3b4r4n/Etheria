#include "sim/world.h"
#include "sim/ai.h"

// ---------------------------------------------------------------- entidades

Ent *World::get(EntId id)
{
	size_t i = id & 0xFFFF;
	if (!id || i >= ents.size() || ents[i].id != id || ents[i].kind == Kind::None) return nullptr;
	return &ents[i];
}

Ent *World::alloc(Kind k)
{
	int i;
	if (!free_.empty()) {
		i = free_.back();
		free_.pop_back();
	} else {
		if (ents.size() >= kMaxEnts) return nullptr;
		i = int(ents.size());
		ents.emplace_back();
		gen_.push_back(0);
	}
	Ent &e = ents[size_t(i)];
	e = Ent {};
	e.id = u32(++gen_[size_t(i)]) << 16 | u32(i);
	e.kind = k;
	e.bornAt = now;
	alive.insert(std::lower_bound(alive.begin(), alive.end(), i), i);
	return &e;
}

void World::remove(Ent &e)
{
	int i = int(e.id & 0xFFFF);
	if (e.kind == Kind::Unit && !e.hidden) occupy(e, false);
	if (e.inside)
		if (Ent *b = get(e.inside)) std::erase(b->guests, e.id);
	alive.erase(std::lower_bound(alive.begin(), alive.end(), i));
	e.kind = Kind::None;
	free_.push_back(i);
}

void World::occupy(Ent &e, bool on)
{
	EntId &c = layerOf(e)[at(e.cx, e.cy)];
	if (on) c = e.id;
	else if (c == e.id) c = 0;
}

void World::blockBase(Ent &e, bool on)
{
	const BuildDef &b = build(e);
	int left = baseLeft(e.cx, b.w);
	for (int y = 0; y < b.h; y++)
		for (int x = 0; x < b.w; x++) {
			if (!b.blocks(x, y, turned(e)) || !in(left + x, e.cy + y)) continue;
			EntId &c = building[at(left + x, e.cy + y)];
			if (on) c = e.id;
			else if (c == e.id) c = 0;
		}
	regionDirty_ = true;
}

void World::emit(Ev t, const Ent *e, int player, Code c, int arg)
{
	events.push_back({ t, e ? e->id : 0, e ? e->x : 0, e ? e->y : 0, c, player, arg });
}

void World::setAnim(Ent &e, Anim a, bool restart)
{
	if (e.anim == a && !restart) return;
	e.anim = a;
	e.animStart = now;
}

Ent *World::spawnUnit(Code c, int player, int cx, int cy)
{
	int def = rules->unit(c);
	if (def < 0) return nullptr;
	Ent *e = alloc(Kind::Unit);
	if (!e) return nullptr;
	e->def = i16(def);
	e->owner = u8(player);
	e->race = i8(player < kNeutral ? players[size_t(player)].race : -1);
	e->hidden = true; // ainda não ocupa célula: vale qualquer região
	if (!nearestFree(*e, cx, cy, 40)) {
		remove(*e);
		return nullptr;
	}
	e->hidden = false;
	e->cx = i16(cx), e->cy = i16(cy);
	e->x = e->px = (cx * kCellW + kCellW / 2) << 8;
	e->y = e->py = (cy * kCellH + kCellH / 2) << 8;
	e->order.x = e->cx, e->order.y = e->cy;
	occupy(*e, true);
	e->dir = u8(rng.range(3, 5));
	season(*e, player < kNeutral ? trainingXp(player, unit(*e)) : 0);
	return e;
}

/// Quanta experiência a tropa já traz: pesquisas, a inteligência e as habilidades do herói.
int World::trainingXp(int player, const UnitDef &u) const
{
	const Player &p = players[size_t(player)];
	int xp = p.common[kStXp] + (p.bonus.empty() ? 0 : p.bonus[size_t(&u - rules->units.data())][kStXp]);
	if (const Ent *h = get(p.hero)) xp += h->attr[kIntelligence] / 2;
	const auto is = [&](std::initializer_list<const char *> codes) { return std::any_of(codes.begin(), codes.end(), [&](const char *c) { return u.code == Code(c); }); };
	const auto from = [&](char letter) { return u.race >= 0 && races()[size_t(u.race)].letter == letter; };
	const auto add = [&](int id, bool ok) {
		if (ok) xp += skillValue(player, id);
	};
	if (u.hero) return 0;
	add(skBarbarianKing, is({ "ABIX", "ABCX", "ABEX" }));
	add(skTaming, u.race < 0 && !u.mechanical && !u.dragon && !u.titan);
	add(skUndeadLegion, is({ "AUCX" }));
	add(skGuildmaster, is({ "AKJX" }));
	add(skBrewmaster, from('D') || from('A'));
	add(skKnightProtector, is({ "AHFX", "AHDX", "AHEX" }));
	add(skGuardianOak, is({ "AWJX", "AWKX" }));
	add(skRunicLore, is({ "ADOX" }));
	add(skElementalLore, is({ "AAEF", "AAEE", "AAEW", "AAEA" }));
	add(skMageKing, is({ "AHGR", "AHGW", "AHGB" }));
	add(skMemories, is({ "AUIX" }));
	add(skGate, from('V'));
	add(skDragonmaster, u.dragon);
	add(skAllSeeingEye, is({ "AGSP", "AGGZ", "AGFL", "AAEY" }));
	add(skSlimemaster, is({ "AGSL" }));
	add(skGolemMaster, is({ "AAIX", "AAJX", "AAGX" }));
	add(skGriffonmaster, is({ "AARI" }));
	return xp;
}

void World::season(Ent &e, int xp)
{
	e.xp += xp;
	while (e.level < 20 && e.xp >= levelXp(e.level + 1)) e.level++;
	refresh(e, true);
}

Ent *World::spawnBuilding(Code c, int player, int cx, int cy, bool done, bool turned)
{
	int def = rules->build(c);
	if (def < 0) return nullptr;
	Ent *e = alloc(Kind::Building);
	if (!e) return nullptr;
	e->def = i16(def);
	e->owner = u8(player);
	e->race = i8(player < kNeutral ? players[size_t(player)].race : -1);
	e->cx = i16(cx), e->cy = i16(cy);
	if (turned) e->dir = kTurned;
	e->x = e->px = (cx * kCellW + kCellW / 2) << 8;
	e->y = e->py = (cy * kCellH + kCellH / 2) << 8;
	e->work = std::max(1, rules->timeOf(std::max(0, int(e->race)), c) * kTicksPerSecond);
	if (player < kNeutral) e->work = std::max(1, e->work * (100 - std::min<int>(75, players[size_t(player)].common[kStBuildTime])) / 100);
	e->built = done;
	e->progress = done ? e->work : 0;
	e->tough = options().toughTowers && rules->builds[size_t(def)].tower;
	blockBase(*e, true);
	refresh(*e, true);
	if (!done) e->hp = std::max(1, e->maxHp / 10);
	// Quem estava parado no canteiro sai da frente.
	const BuildDef &b = build(*e);
	int left = baseLeft(cx, b.w);
	for (int y = 0; y < b.h; y++)
		for (int x = 0; x < b.w; x++) {
			if (!b.blocks(x, y, turned) || !in(left + x, cy + y)) continue;
			Ent *u = get(onGround[at(left + x, cy + y)]);
			if (!u) continue;
			int nx = u->cx, ny = u->cy;
			bool was = u->hidden;
			u->hidden = true;
			if (nearestFree(*u, nx, ny, 40)) {
				occupy(*u, false);
				u->cx = i16(nx), u->cy = i16(ny);
				occupy(*u, true);
				u->path.clear();
				u->moving = true;
			}
			u->hidden = was;
		}
	return e;
}

// ---------------------------------------------------------------- partida

int World::pointsOf(const UnitDef &u)
{
	int sum = u.cost[0] + u.cost[1] + u.cost[2] + u.cost[3];
	return std::clamp((sum + 30) / 60, 1, 12);
}

bool World::enlists(const UnitDef &u)
{
	// Quem não luta, os titãs e os dragões ficam de fora: um dragão vale bem mais que os 12 pontos do teto.
	return !u.hero && !u.titan && u.damage > 0 && !(u.abilities & kBuilder && u.buildSkill >= 8) && u.anims[kStand].present && u.cost[0] + u.cost[1] + u.cost[2] + u.cost[3] <= 1200;
}

void World::deploy(int i, const PlayerSetup &s)
{
	Player &p = players[size_t(i)];
	// Um sorteio por linha: a ordem dos argumentos de uma chamada muda de um compilador para outro, e o jogo em rede não perdoa.
	auto spread = [&](Code c) {
		const int x = p.startX + rng.range(-3, 3);
		const int y = p.startY + rng.range(0, 3);
		return spawnUnit(c, i, x, y);
	};
	for (const Troop &t : s.troops) {
		Ent *e = spread(t.code);
		if (!e) continue;
		season(*e, std::max({ 0, t.xp - e->xp, t.level > 0 ? levelXp(t.level) - e->xp : 0 }));
		e->tag = i16(t.tag);
		if (!t.name.empty()) titles.push_back(t.name), e->title = i16(titles.size());
	}
	// O computador gasta os pontos em tropas da raça, das simples às fortes.
	std::vector<std::pair<int, Code>> menu;
	for (int k : rules->troopsOf(p.race))
		if (const UnitDef &u = rules->units[size_t(k)]; enlists(u) && !u.mechanical) menu.emplace_back(pointsOf(u), u.code);
	std::sort(menu.begin(), menu.end());
	int left = std::min(s.points, 200);
	while (left > 0 && !menu.empty()) {
		std::vector<Code> can;
		for (auto &[cost, code] : menu)
			if (cost <= left && cost <= 8) can.push_back(code);
		if (can.empty()) break;
		Code c = can[size_t(rng.range(0, int(can.size()) - 1))];
		if (!spread(c)) break;
		left -= pointsOf(rules->units[size_t(rules->unit(c))]);
	}
}

bool World::start(const Rules &r, const Scenario &map, const GameSetup &setup)
{
	rules = &r;
	w = map.w, h = map.h, now = 0;
	ents.clear(), ents.reserve(kMaxEnts);
	alive.clear(), shots.clear(), events.clear(), free_.clear(), gen_.clear(), titles.clear(), chests.clear(), bones.clear(), manaStill = 0;
	ground = map.cells;
	size_t n = size_t(w * h);
	building.assign(n, 0), onGround.assign(n, 0), onAir.assign(n, 0);
	visible.assign(n, 0), explored.assign(n, 0);
	regionDirty_ = true;
	winner = -1;
	rng.seed(setup.seed * 2654435761u + 77);
	pathBudget_ = 1 << 30;
	script = {};
	script.goal = setup.goal, script.castles = setup.castles, script.fog = setup.fog, script.options = setup.options;
	script.options.target = std::min(script.options.target, 500 * (script.options.maxKeep + 2)); // o que cabe no castelo mais alto
	const Goal g = setup.goal;
	if (g == Goal::RazeFest || g == Goal::SlugFest) script.deadline = secs(1800);
	else if (g == Goal::Raze || g == Goal::KillArmies || g == Goal::Fortress) script.deadline = secs(300);
	if (setup.scripted) {
		script.triggers = map.triggers;
		for (const MapTrigger &t : script.triggers) script.state.push_back({ t.cond == trig::cTime ? secs(t.every) : 0 });
	}
	players[kNeutral] = {}, players[kWild] = {};
	players[kNeutral].defeated = players[kWild].defeated = true;

	std::vector<std::pair<EntId, int>> owned;
	for (const MapObject &m : map.buildings)
		if (Ent *b = spawnBuilding(m.code, kNeutral, m.cx, m.cy, true)) {
			if (setup.scripted && m.side >= 0 && m.side < kNoSide) owned.emplace_back(b->id, m.side);
			if (build(*b).lair && setup.wild) b->owner = kWild;
		}

	std::vector<int> spots;
	for (size_t i = 0; i < map.starts.size(); i++)
		if (map.starts[i].active && in(map.starts[i].cx, map.starts[i].cy)) spots.push_back(int(i));
	// Na escaramuça as posições iniciais são sorteadas, como no original.
	if (!setup.scripted)
		for (size_t i = spots.size(); i > 1; i--) std::swap(spots[i - 1], spots[size_t(rng.range(0, int(i) - 1))]);
	size_t next = 0;
	for (int i = 0; i < kMaxPlayers; i++) {
		Player &p = players[size_t(i)];
		const PlayerSetup &s = setup.players[size_t(i)];
		p = Player {};
		p.ctl = s.ctl;
		int spot = -1;
		if (setup.scripted) {
			if (std::find(spots.begin(), spots.end(), i) != spots.end()) spot = i;
		} else if (s.ctl != Ctl::Closed && next < spots.size()) spot = spots[next];
		if (s.ctl == Ctl::Closed || spot < 0) {
			p.ctl = Ctl::Closed;
			p.defeated = true;
			continue;
		}
		next++;
		p.race = std::clamp(s.race, 0, int(races().size()) - 1);
		p.team = s.team, p.color = s.color, p.level = s.level, p.name = s.name, p.heroSetup = s.hero, p.mind = s.mind;
		if (g == Goal::Horde) p.team = next > 1; // o primeiro lado é a horda; os outros se juntam contra ela
		if (g == Goal::Titans && p.ctl == Ctl::Ai) p.heroSetup.level = kMaxHeroLevel;
		prepareHero(i, setup.heroes && !s.noHero);
		p.res.fill(s.resources >= 0 ? s.resources : setup.resources);
		p.techs.assign(r.techs.size(), false);
		rebuildBonus(i);
		for (auto &[id, side] : owned)
			if (Ent *b = side == i ? get(id) : nullptr) changeOwner(*b, i), refresh(*b, true);
		const MapStart &at0 = map.starts[size_t(spot)];
		const Ent *own = nullptr; // o castelo que o mapa já dá ao lado
		for (auto &[id, side] : owned)
			if (const Ent *b = side == i && setup.castles ? get(id) : nullptr; b && !own && this->build(*b).keep) own = b;
		if (own) {
			const BuildDef &b = this->build(*own);
			p.startX = own->cx, p.startY = std::min(h - 2, own->cy + b.h + 1);
			for (int k = 0; k < 2 && p.mind != Mind::Still; k++) spawnUnit(r.builderOf(p.race), i, p.startX - 2 + k * 2, p.startY);
		} else if (setup.castles) {
			Code keep = r.keepOf(p.race);
			const BuildDef &b = r.builds[size_t(r.build(keep))];
			int kx = std::clamp(at0.cx, b.w, w - b.w - 1), ky = std::clamp(at0.cy - b.h / 2, 1, h - b.h - 3);
			// Procura o encaixe mais próximo do ponto marcado no mapa.
			int best = 1 << 30, bx = kx, by = ky;
			for (int y = -14; y <= 14; y++)
				for (int x = -14; x <= 14; x++)
					if (x * x + y * y < best && fits(keep, kx + x, ky + y, -1)) best = x * x + y * y, bx = kx + x, by = ky + y;
			spawnBuilding(keep, i, bx, by, true);
			p.startX = bx, p.startY = std::min(h - 2, by + b.h + 1);
			p.keepLevel = 0;
			if (p.mind != Mind::Still)
				for (int k = 0; k < 2; k++) spawnUnit(r.builderOf(p.race), i, bx - 2 + k * 2, p.startY);
		} else p.startX = at0.cx, p.startY = at0.cy;
		if (setup.heroes && !s.noHero) reviveHero(i);
		if (g == Goal::Flags) raiseFlag(i);
		PlayerSetup army = s;
		if (g == Goal::Horde && next == 1) army.points += 90, p.common[kStLimit] = i16(p.common[kStLimit] + 40);
		deploy(i, army);
		if (g == Goal::Titans)
			for (int k : r.troopsOf(p.race))
				if (r.units[size_t(k)].titan) {
					spawnUnit(r.units[size_t(k)].code, i, p.startX, p.startY + 2);
					break;
				}
		if (const Code t = r.towerOf(p.race); setup.options.startTowers && t)
			for (int side : { -9, 9 }) {
				// Uma torre de cada lado do castelo, no encaixe mais próximo.
				int best = 1 << 30, bx = 0, by = 0;
				for (int y = -8; y <= 8; y++)
					for (int x = -5; x <= 5; x++)
						if (x * x + y * y < best && fits(t, p.startX + side + x, p.startY + y, -1)) best = x * x + y * y, bx = p.startX + side + x, by = p.startY + y;
				if (best == 1 << 30) continue;
				if (Ent *e = spawnBuilding(t, i, bx, by, true)) e->tough |= setup.options.toughStart, refresh(*e, true);
			}
	}
	static const char *const beasts[] = { "ACSH", "ACGO", "ACPE", "ACTU", "ACSE", "ACCA", "ACCO", "AAIX" };
	for (const MapObject &m : map.armies) {
		const bool sided = setup.scripted && m.side >= 0 && m.side < kNoSide;
		if (sided ? players[size_t(m.side)].ctl == Ctl::Closed : !setup.wild) continue;
		Code c = m.code == Code("AXXX") ? Code(beasts[rng.range(0, 7)]) : m.code; // AXXX: o cenário deixa a fera à sorte
		if (r.unit(c) >= 0 && in(m.cx, m.cy)) spawnUnit(c, sided ? m.side : kWild, m.cx, m.cy);
	}
	scatter(map, setup.scripted);
	// O que não coube no mapa fica fora; minas vizinhas continuam neutras até alguém converter.
	if (setup.explored) std::fill(explored.begin(), explored.end(), u16(0xFFFF));
	recount();
	updateFog();
	events.clear();
	started_ = true;
	std::array<bool, kOwners> any {};
	for (int k : alive) any[ents[size_t(k)].owner] = true;
	for (int i = 0; i < kMaxPlayers; i++) players[size_t(i)].asleep = !players[size_t(i)].defeated && !any[size_t(i)];
	return next > 0;
}

/// Partidas salvas antes da 0.11 não guardavam o intervalo dos gatilhos de tempo.
void World::refit(const Scenario &map)
{
	if (script.triggers.size() != map.triggers.size()) return;
	for (size_t i = 0; i < script.triggers.size(); i++) {
		MapTrigger &t = script.triggers[i];
		if (t.cond != trig::cTime || t.every) continue;
		t.every = map.triggers[i].every;
		script.state[i].next = now + secs(t.every);
	}
}

/// A bandeira do lado, no lugar livre mais próximo de onde ele começa.
void World::raiseFlag(int player)
{
	const Player &p = players[size_t(player)];
	int best = 1 << 30, bx = 0, by = 0;
	for (int y = -14; y <= 14; y++)
		for (int x = -14; x <= 14; x++) {
			const int dx = x - 7, dy = y - 1, d = dx * dx + dy * dy; // ao lado do castelo, sem tapar a saída
			if (d < best && fits(kFlag, p.startX + x, p.startY + y, -1)) best = d, bx = p.startX + x, by = p.startY + y;
		}
	if (best < 1 << 30) spawnBuilding(kFlag, player, bx, by, true);
}

Ent *World::reviveHero(int i)
{
	Player &p = players[size_t(i)];
	const int blood = std::clamp(p.heroSetup.race < 0 ? p.race : p.heroSetup.race, 0, int(races().size()) - 1);
	Ent *e = spawnUnit(rules->heroOf(blood), i, p.startX, p.startY);
	if (!e) return nullptr;
	e->hero = true;
	e->race = i8(blood);
	e->level = i16(std::clamp(p.heroSetup.level, 1, kMaxHeroLevel));
	e->xp = std::max(p.heroSetup.xp, e->level > 1 ? heroXp(e->level - 1) : 0);
	e->attr = p.heroSetup.attr;
	e->points = u8(std::clamp(p.heroSetup.points, 0, 250));
	p.hero = e->id;
	p.heroBack = 0;
	dress(i);
	e->hp = e->maxHp;
	e->mana = e->maxMana;
	emit(Ev::UnitReady, e, i, codeOf(*e));
	return e;
}

void World::tick()
{
	now++;
	events.clear();
	pathBudget_ = 40000;
	for (size_t k = 0; k < alive.size(); k++) {
		size_t i = size_t(alive[k]);
		Ent &e = ents[i];
		EntId id = e.id;
		e.px = e.x, e.py = e.y;
		if (e.kind == Kind::Unit) think(e);
		else thinkBuilding(e);
		// Alguém pode ter sumido da lista durante o passo.
		if (k < alive.size() && ents[size_t(alive[k])].id != id) {
			size_t p = size_t(std::lower_bound(alive.begin(), alive.end(), int(i)) - alive.begin());
			k = p < alive.size() && alive[p] == int(i) ? p : p - 1;
		}
	}
	tickShots();
	while (!bones.empty() && now >= bones.front().until) bones.erase(bones.begin());
	if (now % 5 == 0) updateFog();
	if (now % 10 == 0) recount();
	for (int i = 0; i < kMaxPlayers; i++) {
		Player &p = players[size_t(i)];
		if (p.defeated) continue;
		if (p.heroBack && now >= p.heroBack && p.keepLevel >= 0) reviveHero(i);
		if (p.ctl == Ctl::Ai && now >= p.ai.nextThink && !passiveAi) Ai { *this, i }.think();
	}
	if (now % 10 == 0 && !script.triggers.empty()) runScript();
	if (now % kTicksPerSecond == 0) tickQuests(), weather(), wealth(), checkVictory();
}

void World::recount()
{
	std::array<int, kMaxPlayers> extra {}, best;
	best.fill(-1);
	for (int i = 0; i < kMaxPlayers; i++) players[size_t(i)].armies = 0;
	for (int i : alive) {
		const Ent &e = ents[size_t(i)];
		if (e.owner >= kNeutral) continue;
		if (e.kind == Kind::Unit) {
			if (!e.hero && !e.fades) players[e.owner].armies++;
			continue;
		}
		if (!e.built) continue;
		const BuildDef &b = build(e);
		if (b.keep) best[e.owner] = std::max(best[e.owner], b.level);
		if (b.mine < 0) extra[e.owner] += b.armyLimit;
		for (const QueueItem &q : e.items)
			if (q.started && q.kind == kItemUnit) players[e.owner].armies++;
	}
	for (int i = 0; i < kMaxPlayers; i++) {
		Player &p = players[size_t(i)];
		p.keepLevel = best[size_t(i)];
		p.limit = extra[size_t(i)] + p.common[kStLimit];
		if (p.keepLevel >= 0) p.limit += 3 + 5 * p.keepLevel + (p.keepLevel >= 4 ? 5 : 0);
		if (const Ent *hero = get(p.hero)) p.limit += hero->attr[kCharisma] / 2;
		for (i32 &r : p.res) r = std::min(r, std::max(stockLimit(i), 1000));
	}
}

void World::updateFog()
{
	std::fill(visible.begin(), visible.end(), u16(0));
	std::array<u16, kOwners> share {};
	share[kWild] = 1 << kWild;
	for (int a = 0; a < kMaxPlayers; a++)
		for (int b = 0; b < kMaxPlayers; b++)
			if (allied(a, b)) share[size_t(a)] |= u16(1 << b);
	for (int i : alive) {
		const Ent &e = ents[size_t(i)];
		if (e.owner == kNeutral || (e.hidden && e.kind == Kind::Unit)) continue;
		int r = viewOf(e), cx = e.cx, cy = e.cy;
		if (e.kind == Kind::Building) cy += build(e).h / 2;
		u16 bits = share[e.owner];
		// Raio em pixels: as células são mais largas que altas.
		int ry = r * kCellW / kCellH;
		for (int y = std::max(0, cy - ry); y <= std::min(h - 1, cy + ry); y++) {
			int dy = (y - cy) * kCellH, half = -1, lim = r * kCellW;
			for (int x = r; x >= 0; x--)
				if (x * kCellW * x * kCellW + dy * dy <= lim * lim) {
					half = x;
					break;
				}
			if (half < 0) continue;
			size_t a = at(std::max(0, cx - half), y), b = at(std::min(w - 1, cx + half), y);
			for (size_t k = a; k <= b; k++) visible[k] |= bits;
		}
	}
	u16 all = 0;
	for (int i = 0; i < kMaxPlayers; i++)
		if (players[size_t(i)].cheats.reveal || (players[size_t(i)].techs.size() && hasTech(i, "PFAR"))) all |= u16(1 << i);
	u16 clear = 0;
	for (int i = 0; i < kMaxPlayers && !script.fog; i++)
		if (players[size_t(i)].ctl == Ctl::Human) clear |= u16(1 << i);
	for (size_t k = 0; k < visible.size(); k++) {
		visible[k] |= all;
		explored[k] |= visible[k];
		visible[k] |= explored[k] & clear;
	}
}

bool World::sees(int player, const Ent &e) const
{
	if (e.hidden) return false;
	if (e.owner < kNeutral && allied(player, e.owner)) return true;
	if (e.kind == Kind::Unit) return sees(player, e.cx, e.cy) && !unseen(player, e);
	int x0, y0, x1, y1;
	base(e, x0, y0, x1, y1);
	for (int y = y0; y <= y1; y++)
		for (int x = x0; x <= x1; x++)
			if (sees(player, x, y)) return true;
	return false;
}

bool World::unseen(int player, const Ent &e) const
{
	if (!has(e, stInvisible)) return false;
	for (int i = 0; i < kMaxPlayers; i++)
		if (const Ent *h = get(players[size_t(i)].hero); h && has(*h, stTrueSee) && (i == player || (player < kNeutral && allied(i, player)))) return false;
	return true;
}

// ---------------------------------------------------------------- economia e regras

Cost World::costOf(int player, Code item) const
{
	const Player &p = players[size_t(player)];
	Cost c = rules->costOf(p.race, item);
	const Ent *h = get(p.hero);
	int trade = skillValue(player, skMerchant) + p.gear[hbDiscount] + (h && has(*h, stCharm) ? 5 : 0);
	if (h) trade += h->attr[kCharisma] - 5;
	int part = 100 * 100 / (2 * std::max(0, trade) + 100); // quanto se paga, em %
	if (const int t = rules->tech(item); t >= 0) {
		if (h && has(*h, stStudy)) part /= 2;
		static const std::pair<const char *, int> runes[] = { { "vivos", skLifeRune }, { "arbos", skForestRune }, { "cielos", skSkyRune }, { "mortos", skDeathRune }, { "manos", skArcaneRune } };
		if (skill(player, skLifeRune) + skill(player, skForestRune) + skill(player, skSkyRune) + skill(player, skDeathRune) + skill(player, skArcaneRune) > 0) {
			const std::string name = lower(rules->techs[size_t(t)].name);
			for (auto &[word, id] : runes)
				if (name.find(word) != name.npos) part = part * (100 - std::min(75, skillValue(player, id))) / 100;
		}
	}
	for (int &v : c) v = v > 0 ? std::max(1, v * part / 100) : v;
	return c;
}

int World::tradeRate(int player) const
{
	const int skilled = std::min(90, skillValue(player, skTrade));
	return skilled ? skilled : hasTech(player, "PTRA") ? 50 : 0;
}

/// O que as habilidades do herói rendem por minuto, enquanto ele está de pé.
void World::wealth()
{
	const int t = now / kTicksPerSecond;
	for (int i = 0; i < kMaxPlayers; i++) {
		Player &p = players[size_t(i)];
		if (p.defeated || !get(p.hero)) continue;
		constexpr std::pair<int, Res> all[] = { { skWealth, kGold }, { skQuarrying, kStone }, { skSmelting, kMetal }, { skGemcutting, kCrystal } };
		for (auto &[id, res] : all)
			if (const int v = skillValue(i, id)) p.res[size_t(res)] += v * t / 60 - v * (t - 1) / 60;
	}
}

bool World::hasTech(int player, Code c) const
{
	int t = rules->tech(c);
	const auto &v = players[size_t(player)].techs;
	return t >= 0 && size_t(t) < v.size() && v[size_t(t)];
}

bool World::hasBuilding(int player, Code c) const
{
	for (int i : alive) {
		const Ent &e = ents[size_t(i)];
		if (e.owner != player || e.kind != Kind::Building || !e.built) continue;
		Code o = build(e).code;
		if (o == c) return true;
		if ((o.v & 0xFFFFFF) == (c.v & 0xFFFFFF) && isdigit(u8(c[3])) && isdigit(u8(o[3])) && o[3] >= c[3]) return true;
	}
	return false;
}

namespace {
bool satisfied(const World &w, int player, Code c)
{
	if (w.players[size_t(player)].cheats.allTech) return true;
	return c[0] == 'P' ? w.hasTech(player, c) : w.hasBuilding(player, c);
}
} // namespace

bool World::banned(Code c) const
{
	const Options &o = script.options;
	if (const int u = rules->unit(c); u >= 0) {
		const UnitDef &d = rules->units[size_t(u)];
		return (d.titan && (o.bans & banTitans)) || (d.dragon && (o.bans & banDragons));
	}
	if (const int b = rules->build(c); b >= 0) {
		const BuildDef &d = rules->builds[size_t(b)];
		return (d.keep && (d.level > o.maxKeep || (o.bans & banKeeps))) || (d.eyrie && (o.bans & banEyries)) || (d.tower && !d.keep && (o.bans & banTowers)) || (d.wall && (o.bans & banWalls));
	}
	return false;
}

Why World::canMake(int player, const Ent &b, Code item, Code *missing) const
{
	const Player &p = players[size_t(player)];
	if (b.owner != player || !b.built) return Why::Busy;
	if (banned(item)) return Why::Banned;
	if (b.items.size() >= kQueueMax) return Why::QueueFull;
	int tech = rules->tech(item), up = rules->build(item), def = rules->unit(item);
	if (tech < 0 && up < 0 && def < 0) return Why::Busy;
	if (tech >= 0 && hasTech(player, item)) return Why::Done;
	if (tech >= 0 || up >= 0) {
		for (const QueueItem &q : b.items)
			if (q.code == item || (up >= 0 && q.kind == kItemUpgrade)) return Why::Busy;
		if (tech >= 0) {
			for (int i : alive) {
				const Ent &e = ents[size_t(i)];
				if (e.owner != player || e.kind != Kind::Building) continue;
				for (const QueueItem &q : e.items)
					if (q.code == item) return Why::Busy;
			}
			Code before = rules->techs[size_t(tech)].replaces;
			if (before && rules->tech(before) >= 0 && !satisfied(*this, player, before)) {
				if (missing) *missing = before;
				return Why::NeedsBuilding;
			}
		}
	}
	if (def >= 0 && rules->units[size_t(def)].titan) // um titã por vez
		for (int i : alive)
			if (const Ent &e = ents[size_t(i)]; e.owner == player && e.kind == Kind::Unit && e.def == def) return Why::Done;
	for (Code c : rules->dependencies(p.race, item))
		if (!satisfied(*this, player, c)) {
			if (missing) *missing = c;
			return Why::NeedsBuilding;
		}
	Cost c = costOf(player, item);
	if (!p.cheats.freeCost)
		for (int i = 0; i < kResCount; i++)
			if (p.res[size_t(i)] < c[size_t(i)]) return Why::NeedsResources;
	if (def >= 0 && p.armies >= p.limit && !p.cheats.freeArmy) return Why::NeedsArmy;
	return Why::Ok;
}

Why World::canBuild(int player, Code c, Code *missing) const
{
	const Player &p = players[size_t(player)];
	if (banned(c) || script.goal == Goal::Pitched) return Why::Banned; // na batalha campal ninguém constrói
	if (const ProductList *l = rules->products(c, p.race))
		for (Code q : l->requires_)
			if (!satisfied(*this, player, q)) {
				if (missing) *missing = q;
				return Why::NeedsBuilding;
			}
	for (Code q : rules->dependencies(p.race, c))
		if (!satisfied(*this, player, q)) {
			if (missing) *missing = q;
			return Why::NeedsBuilding;
		}
	Cost cost = costOf(player, c);
	if (!p.cheats.freeCost)
		for (int i = 0; i < kResCount; i++)
			if (p.res[size_t(i)] < cost[size_t(i)]) return Why::NeedsResources;
	return Why::Ok;
}

bool World::fits(Code c, int cx, int cy, int player, EntId ignore, bool turned) const
{
	int def = rules->build(c);
	if (def < 0) return false;
	const BuildDef &b = rules->builds[size_t(def)];
	int left = baseLeft(cx, b.w);
	for (int y = 0; y < b.h; y++)
		for (int x = 0; x < b.w; x++) {
			if (!b.blocks(x, y, turned)) continue;
			int px = left + x, py = cy + y;
			if (px < 1 || py < 1 || px >= w - 1 || py >= h - 1) return false;
			size_t i = at(px, py);
			if (ground[i] != kFree || building[i]) return false;
			if (player >= 0 && !(explored[i] >> player & 1)) return false;
			// Unidades paradas saem da frente; inimigas impedem a obra.
			const Ent *u = get(onGround[i]);
			if (u && u->id != ignore && player >= 0 && !allied(u->owner, player)) return false;
		}
	return true;
}

int World::commandRadius(const Ent &e) const
{
	return e.hero ? std::clamp(6 + std::min(13, e.attr[kCharisma] / 4) + heroBonus(e, hbCommand), 4, 19) : 6;
}

bool World::raises(const Ent &e, Code c) const
{
	if (e.kind != Kind::Unit) return false;
	if (unit(e).abilities & kBuilder) return true;
	const int def = c ? rules->build(c) : -1;
	return e.hero && (def < 0 || !(rules->builds[size_t(def)].tower || rules->builds[size_t(def)].wall));
}

int World::buildSkill(const Ent &e) const
{
	// O arquivo do herói traz zero: no original a conta sai dos atributos dele. A medida é nossa, perto da de um construtor.
	return e.hero ? std::clamp(7 + e.attr[kIntelligence] / 3, 7, 20) : unit(e).buildSkill;
}

bool World::commands(const Ent &leader, const Ent &e) const
{
	int x0, y0, x1, y1;
	base(e, x0, y0, x1, y1);
	const int dx = std::max({ x0 - leader.cx, leader.cx - x1, 0 }), dy = std::max({ y0 - leader.cy, leader.cy - y1, 0 }), r = commandRadius(leader);
	return dx * dx + dy * dy <= r * r;
}

bool World::convertible(int player, const Ent &b) const
{
	if (b.kind != Kind::Building || !b.built || allied(b.owner, player)) return false;
	const BuildDef &d = build(b);
	return !d.tower && !d.wall && !d.lair && !d.shop && !d.shrine && (b.owner == kNeutral || !d.keep);
}

std::vector<ProductItem> World::menuOf(const Ent &b) const
{
	std::vector<ProductItem> out;
	int race = b.owner < kNeutral ? players[b.owner].race : b.race;
	const ProductList *l = rules->products(build(b).code, race);
	if (!l) return out;
	for (const ProductItem &i : l->items)
		if ((rules->unit(i.code) >= 0 || rules->build(i.code) >= 0 || rules->tech(i.code) >= 0) && !banned(i.code)) out.push_back(i);
	return out;
}

std::vector<BuildOption> World::buildMenu(int player) const
{
	std::vector<BuildOption> out;
	bool wall = false;
	for (const BuildOption &o : rules->options(players[size_t(player)].race)) {
		if (rules->build(o.code) < 0 || (o.keepLevel == 0 && banned(o.code))) continue;
		if (o.wall) {
			if (wall) continue; // as três peças de muro são a mesma opção
			wall = true;
		}
		out.push_back(o);
	}
	return out;
}

int World::income(int player, int res) const
{
	int perTick = 0;
	for (int i : alive) {
		const Ent &e = ents[size_t(i)];
		if (e.owner != player || e.kind != Kind::Building || !e.built || build(e).mine != res) continue;
		perTick += (5 << build(e).mineLevel) + 2 * int(e.guests.size()) + 2 * players[size_t(player)].common[kStIncome];
	}
	return perTick * 6;
}

bool World::pay(int player, const Cost &c)
{
	Player &p = players[size_t(player)];
	if (p.cheats.freeCost) return true;
	for (size_t i = 0; i < kResCount; i++)
		if (p.res[i] < c[i]) return false;
	for (size_t i = 0; i < kResCount; i++) p.res[i] -= c[i];
	return true;
}

void World::refund(int player, const Cost &c, int percent)
{
	if (player >= kNeutral || players[size_t(player)].cheats.freeCost) return;
	for (size_t i = 0; i < kResCount; i++) players[size_t(player)].res[i] += c[i] * percent / 100;
}

void World::rebuildBonus(int player)
{
	Player &p = players[size_t(player)];
	p.bonus.assign(rules->units.size(), {});
	p.common.fill(0);
	for (size_t t = 0; t < p.techs.size(); t++) {
		if (!p.techs[t]) continue;
		const TechDef &d = rules->techs[t];
		// Numa série numerada só vale o maior nível.
		bool better = false;
		for (size_t o = 0; o < p.techs.size(); o++)
			if (p.techs[o] && rules->techs[o].replaces == d.code) better = true;
		if (!better) applyTech(p, d);
	}
}

void World::applyTech(Player &p, const TechDef &t)
{
	for (const TechEffect &e : t.effects) {
		if (e.units.empty() && !e.meleeOnly && !e.missileOnly) {
			p.common[e.stat] = i16(p.common[e.stat] + e.value);
			continue;
		}
		for (size_t u = 0; u < rules->units.size(); u++) {
			const UnitDef &d = rules->units[u];
			if (!e.units.empty() && !e.units[u]) continue;
			if (e.stat == kStDamage && e.meleeOnly && d.range > 0) continue;
			if (e.stat == kStDamage && e.missileOnly && d.range == 0) continue;
			p.bonus[u][e.stat] = i16(p.bonus[u][e.stat] + e.value);
		}
	}
}

// ---------------------------------------------------------------- comandos

void World::giveOrder(Ent &e, const Order &o, bool queued)
{
	if (queued && (e.order.act != Act::Idle || !e.queue.empty())) {
		if (e.queue.size() < 12) e.queue.push_back(o);
		return;
	}
	e.queue.clear();
	e.order = o;
	e.pace = 0;
	e.foe = 0;
	e.stuck = 0;
	e.path.clear();
	e.goalX = e.goalY = -1;
	e.waitUntil = now;
}

/// Quem anda solto escolhe outro lugar: o furioso onde pode haver inimigo, o batedor onde ninguém foi.
void World::roam(Ent &e)
{
	const int layer = unit(e).layer;
	int bx = -1, by = -1, best = -1;
	for (int i = 0; i < 16; i++) {
		const int x = std::clamp(e.cx + rng.range(-40, 40), 2, w - 3), y = std::clamp(e.cy + rng.range(-40, 40), 2, h - 3);
		if (!passable(layer, x, y) || (layer != 1 && !sameRegion(layer, e.cx, e.cy, x, y))) continue;
		const int far = std::abs(x - e.cx) + std::abs(y - e.cy), score = far + (e.owner < kNeutral && !(explored[at(x, y)] >> e.owner & 1) ? 200 : 0);
		if (score > best) best = score, bx = x, by = y;
	}
	if (best < 0) return;
	e.order = { e.mood == Mood::Rampant ? Act::AttackMove : Act::Move, 0, i16(bx), i16(by), {}, 0 };
	e.stuck = 0, e.path.clear(), e.goalX = e.goalY = -1;
}

namespace {
/// Os lugares de uma formação, da frente para trás, em relação ao ponto pedido.
std::vector<std::pair<int, int>> places(Form form, int n, int dir)
{
	std::vector<std::pair<int, int>> out;
	const int f = dir & 7, r = (dir + 2) & 7; // para a frente e para a direita
	const auto put = [&](int side, int back) { out.emplace_back(kDirX[r] * side - kDirX[f] * back, kDirY[r] * side - kDirY[f] * back); };
	const auto rows = [&](int wide, int gap, int depth) {
		for (int i = 0; i < n; i++) {
			const int row = i / wide, k = i % wide; // do meio para as pontas: a fila fica centrada mesmo incompleta
			put((k + 1) / 2 * (k % 2 ? 1 : -1) * gap, row * depth);
		}
	};
	switch (form) {
	case Form::Line: rows(std::max(1, (n + 1) / 2), 1, 1); break;
	case Form::WideLine: rows(n, 1, 1); break;
	case Form::Column: rows(2, 1, 1); break;
	case Form::SingleFile: rows(1, 1, 1); break;
	case Form::Skirmish: {
		int wide = 1;
		while (wide * wide < n) wide++;
		rows(wide, 3, 3);
		break;
	}
	case Form::Wedge:
		for (int row = 0; int(out.size()) < n; row++) {
			put(-row, row);
			if (row && int(out.size()) < n) put(row, row);
		}
		break;
	case Form::Circle: {
		// Quem luta de perto faz a volta; o resto (o fim da lista) fica dentro.
		static const int sx[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, sy[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
		int ring = 1;
		while (8 * ring < n * 2 / 3) ring++;
		for (int i = 0; i < 8 * ring && int(out.size()) < n; i++) {
			const int leg = i % 8, step = i / 8, next = (leg + 1) & 7;
			out.emplace_back(sx[leg] * (ring - step) + sx[next] * step, sy[leg] * (ring - step) + sy[next] * step);
		}
		while (int(out.size()) < n) out.emplace_back(0, 0);
		break;
	}
	default: out.assign(size_t(n), { 0, 0 }); break;
	}
	return out;
}
} // namespace

void World::nextOrder(Ent &e)
{
	stopMoving(e);
	if (!e.queue.empty()) {
		e.order = e.queue.front();
		e.queue.erase(e.queue.begin());
		e.waitUntil = now;
		return;
	}
	e.order = {};
	e.pace = 0;
	e.order.x = e.cx, e.order.y = e.cy;
}

void World::command(const Cmd &c)
{
	if (c.player >= kNeutral) return;
	Player &p = players[c.player];
	switch (c.type) {
	case CmdType::Order: {
		std::vector<Ent *> who;
		for (EntId id : c.ids)
			if (Ent *e = get(id); e && e->owner == c.player && e->kind == Kind::Unit && !e->hidden) who.push_back(e);
		if (who.empty()) return;
		Order o = c.order;
		if (o.act == Act::Cast) {
			for (Ent *e : who)
				if (e->hero) giveOrder(*e, o, c.queued);
			return;
		}
		bool spread = o.act == Act::Move || o.act == Act::AttackMove || o.act == Act::Patrol;
		if (!spread) {
			for (Ent *e : who) {
				Order mine = o;
				const Ent *t = get(o.target);
				if (o.act == Act::Attack && t && !canAttack(*e, *t)) {
					mine = { Act::Move, 0, t->cx, t->cy, {}, 0 };
				}
				if ((o.act == Act::Build && !raises(*e, o.code)) || (o.act == Act::Repair && !raises(*e))) continue;
				if (o.act == Act::Convert && !t && !(unit(*e).abilities & kConverter)) continue; // só quem converte no raio
				if (o.act == Act::Convert && !(unit(*e).abilities & kConverter)) mine = { Act::AttackMove, 0, t->cx, i16(t->cy + build(*t).h), {}, 0 };
				if (o.act == Act::Hold || o.act == Act::Idle) mine.x = e->cx, mine.y = e->cy;
				if (o.act == Act::Follow && (!t || t->id == e->id)) continue;
				if (o.act == Act::Visit && !e->hero) {
					if (!t) continue;
					mine = { Act::Move, 0, t->cx, i16(std::min(h - 1, t->cy + build(*t).h)), {}, 0 };
				}
				giveOrder(*e, mine, c.queued);
			}
			return;
		}
		// Cada um recebe um lugar próprio em volta do ponto, corpo a corpo na frente.
		std::stable_sort(who.begin(), who.end(), [&](Ent *a, Ent *b) {
			int ra = unit(*a).range > 0, rb = unit(*b).range > 0;
			if (ra != rb) return ra < rb;
			int da = (a->cx - o.x) * (a->cx - o.x) + (a->cy - o.y) * (a->cy - o.y);
			int db = (b->cx - o.x) * (b->cx - o.x) + (b->cy - o.y) * (b->cy - o.y);
			return da != db ? da < db : a->id < b->id;
		});
		std::vector<u32> taken;
		int mx = 0, my = 0, slow = 255;
		for (const Ent *e : who) mx += e->cx, my += e->cy, slow = std::min(slow, speedOf(*e));
		mx = o.x - mx / int(who.size()), my = o.y - my / int(who.size());
		const auto spots = places(c.form, int(who.size()), (mx || my ? dirTo(mx, my) : 4) + c.turn);
		for (size_t n = 0; n < who.size(); n++) {
			Ent *e = who[n];
			int layer = unit(*e).layer;
			const int ox = std::clamp(o.x + spots[n].first, 0, w - 1), oy = std::clamp(o.y + spots[n].second, 0, h - 1);
			Order mine = o;
			bool done = false;
			for (int r = 0; r < 24 && !done; r++)
				for (int y = -r; y <= r && !done; y++)
					for (int x = -r; x <= r && !done; x++) {
						if (std::max(std::abs(x), std::abs(y)) != r) continue;
						int tx = ox + x, ty = oy + y;
						if (!passable(layer, tx, ty)) continue;
						u32 k = u32(at(tx, ty)) | (layer == 1 ? 1u << 31 : 0);
						if (std::find(taken.begin(), taken.end(), k) != taken.end()) continue;
						if (layer != 1 && !sameRegion(layer, o.x, o.y, tx, ty) && passable(layer, o.x, o.y)) continue;
						taken.push_back(k);
						mine.x = i16(tx), mine.y = i16(ty);
						done = true;
					}
			giveOrder(*e, mine, c.queued);
			if (c.together && who.size() > 1) e->pace = u8(slow);
		}
		return;
	}
	case CmdType::Produce: {
		Ent *b = get(c.ids.empty() ? 0 : c.ids[0]);
		if (!b || b->kind != Kind::Building || b->owner != c.player) return;
		Why why = canMake(c.player, *b, c.code);
		if (why == Why::NeedsResources) emit(Ev::NoResources, b, c.player, c.code);
		if (why == Why::NeedsArmy) emit(Ev::NoArmy, b, c.player, c.code);
		if (why != Why::Ok) return;
		QueueItem q;
		q.code = c.code;
		q.kind = rules->tech(c.code) >= 0 ? kItemResearch : rules->build(c.code) >= 0 ? kItemUpgrade : kItemUnit;
		q.paid = costOf(c.player, c.code);
		pay(c.player, q.paid);
		int cut = p.common[kStProdTime] + (q.kind == kItemUnit && rules->unit(c.code) >= 0 ? p.bonus[size_t(rules->unit(c.code))][kStProdTime] : 0);
		q.total = std::max(1, rules->timeOf(p.race, c.code) * kTicksPerSecond * (100 - std::min(75, cut)) / 100);
		q.left = q.total;
		b->items.push_back(q);
		if (!c.queued) emit(Ev::Ack, b, c.player, c.code); // a produção sem parar não avisa a cada tropa
		return;
	}
	case CmdType::CancelItem: {
		Ent *b = get(c.ids.empty() ? 0 : c.ids[0]);
		if (!b || b->owner != c.player || c.arg < 0 || size_t(c.arg) >= b->items.size()) return;
		refund(c.player, b->items[size_t(c.arg)].paid, 100);
		b->items.erase(b->items.begin() + c.arg);
		return;
	}
	case CmdType::Rally:
		for (EntId id : c.ids)
			if (Ent *b = get(id); b && b->owner == c.player && b->kind == Kind::Building) {
				b->rally = c.order;
				if (b->rally.act == Act::Idle) b->rally.act = Act::Move;
			}
		return;
	case CmdType::Eject:
		for (EntId id : c.ids)
			if (Ent *b = get(id); b && b->owner == c.player && b->kind == Kind::Building && b->built) {
				auto g = b->guests;
				b->guests.clear();
				for (EntId u : g)
					if (Ent *e = get(u)) placeOut(*e, *b);
			}
		return;
	case CmdType::Demolish:
		for (EntId id : c.ids)
			if (Ent *e = get(id); e && e->owner == c.player && !e->hidden) {
				if (e->kind == Kind::Building && build(*e).mine >= 0 && e->built) {
					// A mina volta a ser neutra e rende o que tinha à mão, uma vez a cada cinco minutos.
					if (now >= e->rest) p.res[size_t(build(*e).mine)] += 100 + 50 * build(*e).mineLevel, e->rest = now + secs(300);
					changeOwner(*e, kNeutral);
					continue;
				}
				if (e->kind == Kind::Building && !e->built) refund(c.player, costOf(c.player, build(*e).code), 75);
				kill(*e, 0, kNeutral);
			}
		return;
	case CmdType::Spend: // 0 a 3: atributo; de 10 em diante: habilidade; 100: o jogo distribui tudo
		if (c.arg >= 100) growHero(c.player), dress(c.player);
		else if (c.arg >= 10) advance(c.player, c.arg - 10);
		else if (Ent *e = get(p.hero); e && e->points && c.arg >= 0 && c.arg < kAttrs && e->attr[size_t(c.arg)] < 99) {
			e->points--;
			e->attr[size_t(c.arg)]++;
			dress(c.player);
		}
		return;
	case CmdType::Trade:
		// Mercado: 100 de um recurso por 50 de outro, ou mais com o herói mercador.
		if (const int rate = tradeRate(c.player); rate && c.x >= 0 && c.x < kResCount && c.y >= 0 && c.y < kResCount && c.x != c.y && p.res[size_t(c.x)] >= 100) {
			p.res[size_t(c.x)] -= 100;
			p.res[size_t(c.y)] += rate;
		}
		return;
	case CmdType::Resign:
		for (int k : std::vector<int>(alive)) {
			Ent &e = ents[size_t(k)];
			if (e.owner == c.player && e.kind == Kind::Building && build(e).mine < 0) kill(e, 0, kNeutral);
		}
		defeat(c.player);
		return;
	case CmdType::Flag: script.flags |= 1u << (c.arg & 31); return;
	case CmdType::Mood:
		for (EntId id : c.ids)
			if (Ent *e = get(id); e && e->owner == c.player && c.arg >= 0 && c.arg < int(Mood::kCount)) {
				e->mood = Mood(c.arg);
				if (e->kind == Kind::Unit && e->order.act == Act::Idle) e->order.x = e->cx, e->order.y = e->cy, e->foe = 0;
			}
		return;
	case CmdType::Loop:
		for (EntId id : c.ids)
			if (Ent *b = get(id); b && b->owner == c.player && b->kind == Kind::Building) b->loop = b->loop == c.code ? Code() : c.code;
		return;
	case CmdType::Mend:
		for (EntId id : c.ids)
			if (Ent *b = get(id); b && b->owner == c.player && b->kind == Kind::Building && b->built) b->mend = u8(std::clamp(c.arg, 0, 2)), b->owed = 0;
		return;
	case CmdType::Give:
		if (c.arg >= 0 && c.arg < kResCount && c.x >= 0 && c.x < kMaxPlayers && c.x != c.player && allied(c.player, c.x) && !players[size_t(c.x)].defeated) {
			i32 &from = p.res[size_t(c.arg)], &to = players[size_t(c.x)].res[size_t(c.arg)];
			const int n = std::clamp(c.y, 0, std::min<int>(from, std::max(0, std::max(stockLimit(c.x), 1000) - to)));
			from -= n, to += n;
			if (n) emit(Ev::Gift, nullptr, c.x, {}, n);
		}
		return;
	case CmdType::Pack: pack(c); return;
	case CmdType::Quest: answer(c.player, c.ids.empty() ? 0 : c.ids[0], c.arg != 0); return;
	case CmdType::Note:
		if (c.arg == 0) script.picked.clear();
		else if (script.picked.size() < 64) script.picked.push_back({ c.player, u8(c.arg), 0, c.code.v, c.x });
		return;
	case CmdType::Cheat: cheat(c); return;
	case CmdType::Seat:
		if (p.defeated || p.ctl == Ctl::Closed) return;
		p.ctl = c.arg ? Ctl::Ai : Ctl::Human;
		if (c.arg) p.level = 2, p.ai = {}, p.ai.nextThink = now + kTicksPerSecond, p.ai.nextWave = now + secs(120), p.ai.waveSize = 8;
		return;
	}
}

void World::cheat(const Cmd &c)
{
	Player &p = players[c.player];
	auto flip = [&](bool &b) { b = c.x != 0; };
	switch (c.arg) {
	case chResources: p.res.fill(stockLimit(c.player)); break;
	case chInstant: flip(p.cheats.instant); break;
	case chGod: flip(p.cheats.god); break;
	case chOneHit: flip(p.cheats.oneHit); break;
	case chReveal:
		flip(p.cheats.reveal);
		updateFog();
		break;
	case chFreeArmy: flip(p.cheats.freeArmy); break;
	case chFreeCost: flip(p.cheats.freeCost); break;
	case chAllTech: flip(p.cheats.allTech); break;
	case chMana: flip(p.cheats.mana); break;
	case chSpells: flip(p.heroSetup.omni); break;
	case chPoints:
		p.heroSetup.skillPoints += 10;
		if (Ent *e = get(p.hero)) e->points = u8(std::min(250, e->points + 10));
		break;
	case chPassiveAi: flip(passiveAi); break;
	case chHeroLevel:
		if (Ent *e = get(p.hero)) gainXp(*e, std::max(1, heroXp(std::min(kMaxHeroLevel - 1, e->level + 4)) - e->xp));
		break;
	case chSpawn:
		for (int i = 0; i < std::clamp(c.order.arg ? int(c.order.arg) : 1, 1, 20); i++)
			if (Ent *u = spawnUnit(c.code, c.player, c.x, c.y)) emit(Ev::Summon, u, c.player, c.code);
		break;
	case chHeal:
		for (int i : alive)
			if (Ent &e = ents[size_t(i)]; e.owner == c.player) {
				e.hp = e.maxHp;
				e.until.fill(0);
				if (e.hero) e.mana = e.maxMana, e.spellReady = 0;
			}
		break;
	case chKill:
		for (EntId id : c.ids)
			if (Ent *e = get(id)) kill(*e, 0, c.player);
		break;
	case chConvert:
		for (EntId id : c.ids)
			if (Ent *e = get(id)) {
				if (e->kind == Kind::Building) changeOwner(*e, c.player);
				else if (!e->hero) e->owner = c.player, e->foe = 0, e->order = {}, e->order.x = e->cx, e->order.y = e->cy;
			}
		break;
	case chWin:
		for (int i : std::vector<int>(alive))
			if (Ent &e = ents[size_t(i)]; e.kind == Kind::Building && hostile(e.owner, c.player)) kill(e, 0, c.player);
		triumph(c.player);
		break;
	case chLose: {
		Cmd r;
		r.type = CmdType::Resign;
		r.player = c.player;
		command(r);
		break;
	}
	default: break;
	}
}

void World::converted(Ent &b, int player)
{
	const int from = b.owner;
	const Code c = build(b).code;
	changeOwner(b, player);
	emit(Ev::Converted, &b, player, c);
	count(player, trig::cConverted, c.v);
	feat(player, QuestKind::Convert, c, from);
	feat(player, QuestKind::Own, c, from);
}

void World::changeOwner(Ent &b, int player)
{
	auto guests = b.guests;
	b.guests.clear();
	for (EntId g : guests)
		if (Ent *u = get(g)) placeOut(*u, b);
	for (const QueueItem &q : b.items) refund(b.owner, q.paid, 100);
	b.items.clear();
	b.owner = u8(player);
	b.race = i8(player < kNeutral ? players[size_t(player)].race : -1);
	b.convert = 0;
	b.convertBy = kNeutral;
	b.rally = {};
	b.loop = {}, b.mend = 0, b.mood = Mood::Standard;
	b.strikeAt = 0, b.foe = 0;
}

void World::placeOut(Ent &u, Ent &b)
{
	int x = b.cx, y = b.cy + (b.kind == Kind::Building ? build(b).h : 1);
	u.inside = 0;
	u.hidden = true;
	if (!nearestFree(u, x, y, 40)) return;
	u.hidden = false;
	u.cx = i16(x), u.cy = i16(y);
	u.x = u.px = (x * kCellW + kCellW / 2) << 8, u.y = u.py = (y * kCellH + kCellH / 2) << 8;
	u.moving = false;
	u.path.clear();
	u.foe = 0;
	occupy(u, true);
	nextOrder(u);
}

// ---------------------------------------------------------------- unidades

EntId World::findFoe(const Ent &e, int radius) const
{
	int best = 1 << 30;
	EntId found = 0;
	for (int i : alive) {
		const Ent &t = ents[size_t(i)];
		if (t.hidden || !hostile(e.owner, t.owner)) continue;
		int d = distance(e, t);
		if (d > radius || !canAttack(e, t)) continue;
		if (unseen(e.owner, t) || (!(visible[at(std::clamp<int>(t.cx, 0, w - 1), std::clamp<int>(t.cy, 0, h - 1))] >> e.owner & 1) && !sees(e.owner, t))) continue;
		int score = d * 10;
		if (t.kind == Kind::Building) score += build(t).damage ? 60 : 200;
		else {
			if (unit(t).damage == 0) score += 400;
			else if (unit(t).abilities & kBuilder) score += 25;
			if (t.id == e.hurtBy) score -= 15;
			score += std::min<int>(20, t.hp / 25);
		}
		if (score < best) best = score, found = t.id;
	}
	return found;
}

bool World::engage(Ent &e, Ent &t)
{
	int range = std::max(1, rangeOf(e)), gap = distance(e, t);
	if (gap <= range && !e.moving && (gap > 0 || t.kind == Kind::Unit || true)) {
		stopMoving(e);
		if (now >= e.nextAttack && !e.strikeAt) beginAttack(e, t);
		return true;
	}
	if (e.strikeAt) return true;
	if (e.order.act == Act::Hold) return gap <= range;
	int x0, y0, x1, y1;
	base(t, x0, y0, x1, y1);
	goTo(e, x0, y0, x1, y1, range);
	return e.stuck < 90;
}

void World::think(Ent &e)
{
	if (e.fades && now >= e.fades) return endMagic(e);
	if (e.hidden) {
		tickStatus(e);
		return;
	}
	tickStatus(e);
	if (e.kind == Kind::None || e.hp <= 0) return;
	const UnitDef &u = unit(e);
	if (e.strikeAt && now >= e.strikeAt) strike(e);
	if (e.kind == Kind::None) return;
	if (has(e, stStun) || has(e, stFrozen)) {
		e.strikeAt = 0;
		return;
	}
	if (has(e, stTerror)) {
		// Foge do que o assustou.
		e.strikeAt = 0;
		if (e.path.empty() && !e.moving && now >= e.waitUntil) {
			const Ent *a = get(e.hurtBy);
			int dx = a ? e.cx - a->cx : rng.range(-1, 1), dy = a ? e.cy - a->cy : rng.range(-1, 1);
			int len = std::max({ std::abs(dx), std::abs(dy), 1 });
			int tx = std::clamp(e.cx + dx * 8 / len + rng.range(-2, 2), 0, w - 1), ty = std::clamp(e.cy + dy * 8 / len + rng.range(-2, 2), 0, h - 1);
			findPath(e, tx, ty, tx, ty, 2);
			e.waitUntil = now + 10;
		}
		stepMove(e);
		setAnim(e, e.moving ? kWalk : kStand);
		return;
	}

	const bool fighter = u.damage > 0 && !(u.abilities & kBuilder && u.buildSkill >= 8 && !e.hero && u.life < 100);
	const bool look = (now + int(e.id & 0xFFFF)) % 8 == 0;
	if (e.hero && !chests.empty() && now % 5 == 0 && e.owner < kNeutral && players[e.owner].ctl == Ctl::Ai) pickUp(e);
	Ent *foe = get(e.foe);
	if (foe && (foe->hidden || !hostile(e.owner, foe->owner) || !sees(e.owner, *foe) || !canAttack(e, *foe))) foe = nullptr, e.foe = 0;

	switch (e.order.act) {
	case Act::Idle: {
		if (e.mood == Mood::Scout || (e.mood == Mood::Rampant && !foe && fighter)) {
			if (e.mood == Mood::Rampant && look) e.foe = findFoe(e, std::max(6, viewOf(e)));
			if (!e.foe && !e.strikeAt && now >= e.waitUntil) roam(e), e.waitUntil = now + 10;
			break;
		}
		int home = std::max(std::abs(e.cx - e.order.x), std::abs(e.cy - e.order.y));
		if (e.mood == Mood::Coward) {
			// Foge de quem chega perto e volta quando o perigo passa.
			e.foe = 0;
			if (look) {
				const Ent *near = nullptr;
				int best = 8;
				for (int i : alive)
					if (const Ent &t = ents[size_t(i)]; hostile(e.owner, t.owner) && !t.hidden && t.kind == Kind::Unit && unit(t).damage)
						if (int d = distance(e, t); d < best) best = d, near = &t;
				if (near) {
					const int dx = e.cx - near->cx, dy = e.cy - near->cy, len = std::max({ std::abs(dx), std::abs(dy), 1 });
					const int tx = std::clamp(e.cx + dx * 9 / len, 0, w - 1), ty = std::clamp(e.cy + dy * 9 / len, 0, h - 1);
					findPath(e, tx, ty, tx, ty, 3);
					e.goalX = e.goalY = -1;
					e.waitUntil = now + secs(3);
				}
			}
			if (home > 1 && e.path.empty() && now >= e.waitUntil) goTo(e, e.order.x, e.order.y, e.order.x, e.order.y, 1);
			break;
		}
		if (!fighter) break;
		const int leash = e.mood == Mood::Aggressive ? 1 << 20 : e.mood == Mood::Defensive ? 5 : e.mood == Mood::Stand ? 0 : viewOf(e) + 6;
		if (foe && (e.mood == Mood::Stand ? distance(e, *foe) > std::max(1, rangeOf(e)) : home > leash)) foe = nullptr, e.foe = 0, stopMoving(e);
		if (look && (!foe || foe->kind == Kind::Building || distance(e, *foe) > std::max(1, rangeOf(e)))) {
			EntId f = findFoe(e, e.mood == Mood::Stand ? std::max(1, rangeOf(e)) : e.mood == Mood::Defensive ? std::max(5, rangeOf(e)) : std::max(6, viewOf(e)));
			if (f) e.foe = f, foe = get(f);
		}
		if (foe) {
			if (!engage(e, *foe)) e.foe = 0, stopMoving(e);
			if (e.mood == Mood::Aggressive) e.order.x = e.cx, e.order.y = e.cy; // não volta
		} else if (home > (e.mood == Mood::Defensive ? 1 : 6) && !e.strikeAt) {
			goTo(e, e.order.x, e.order.y, e.order.x, e.order.y, 1);
			if (e.stuck > 60) e.order.x = e.cx, e.order.y = e.cy;
		}
		break;
	}
	case Act::Hold:
		if (!foe || distance(e, *foe) > std::max(1, rangeOf(e))) {
			foe = nullptr;
			if (look && u.damage) {
				e.foe = findFoe(e, std::max(1, rangeOf(e)));
				foe = get(e.foe);
			}
		}
		if (foe) engage(e, *foe);
		else e.path.clear();
		break;
	case Act::Move:
		if (goTo(e, e.order.x, e.order.y, e.order.x, e.order.y, 0) || e.stuck > 60) nextOrder(e);
		break;
	case Act::Follow: {
		Ent *t = get(e.order.target);
		if (!t || (t->hidden && !e.order.arg) || (e.order.arg && t->owner != e.owner && !allied(t->owner, e.owner))) {
			nextOrder(e);
			break;
		}
		if (e.order.arg && fighter) {
			// Guarda: luta por quem protege, sem se afastar dele.
			if (look && (!foe || distance(e, *foe) > std::max(1, rangeOf(e)))) {
				const EntId f = findFoe(e, std::max(7, viewOf(e)));
				const Ent *o = get(f);
				if (o && (t->hidden || distance(*t, *o) <= 10)) e.foe = f, foe = get(f);
			}
			if (foe && !t->hidden && distance(*t, *foe) > 13) foe = nullptr, e.foe = 0, stopMoving(e);
			if (foe) {
				if (!engage(e, *foe)) e.foe = 0, stopMoving(e);
				break;
			}
		}
		if (t->hidden) break;
		int x0, y0, x1, y1;
		base(*t, x0, y0, x1, y1);
		goTo(e, x0, y0, x1, y1, 2);
		break;
	}
	case Act::Visit: {
		Ent *t = get(e.order.target);
		if (!t || t->kind != Kind::Building || !e.hero || !(build(*t).shrine || build(*t).shop)) {
			nextOrder(e);
			break;
		}
		int x0, y0, x1, y1;
		base(*t, x0, y0, x1, y1);
		if (goTo(e, x0, y0, x1, y1, 1)) {
			nextOrder(e);
			visit(e, *t);
		} else if (e.stuck > 90) {
			emit(Ev::CantReach, &e, e.owner);
			nextOrder(e);
		}
		break;
	}
	case Act::AttackMove:
	case Act::Patrol:
		if (look && (!foe || foe->kind == Kind::Building || distance(e, *foe) > std::max(1, rangeOf(e)))) {
			EntId f = findFoe(e, std::max(6, viewOf(e)));
			if (f && f != e.foe) e.foe = f, foe = get(f), e.path.clear(), e.stuck = 0;
		}
		if (foe && fighter) {
			if (!engage(e, *foe)) e.foe = 0, stopMoving(e);
			break;
		}
		if (goTo(e, e.order.x, e.order.y, e.order.x, e.order.y, e.order.act == Act::Patrol ? 1 : 0) || e.stuck > 60) {
			if (e.order.act == Act::Patrol) {
				Order back = e.order;
				if (e.queue.empty()) {
					nextOrder(e);
					break;
				}
				nextOrder(e);
				if (e.queue.size() < 12) e.queue.push_back(back);
			} else nextOrder(e);
		}
		break;
	case Act::Attack: {
		Ent *t = get(e.order.target);
		if (!t || t->hidden || !canAttack(e, *t) || (allied(t->owner, e.owner) && t->owner != kNeutral)) {
			if (!e.strikeAt) nextOrder(e);
			break;
		}
		if (t->owner != kNeutral && !sees(e.owner, *t)) {
			// Perdeu de vista: vai até onde estava.
			Order go { Act::AttackMove, 0, t->cx, i16(std::min(h - 1, t->cy + (t->kind == Kind::Building ? build(*t).h : 0))), {}, 0 };
			e.order = go;
			break;
		}
		if (!engage(e, *t)) nextOrder(e);
		break;
	}
	case Act::Build: {
		const int def = rules->build(e.order.code);
		if (def < 0) {
			nextOrder(e);
			break;
		}
		const BuildDef &b = rules->builds[size_t(def)];
		int x0 = baseLeft(e.order.x, b.w), y0 = e.order.y;
		// Alguém já começou esta mesma obra: ajuda.
		if (Ent *site = get(building[at(std::clamp(e.order.x + 0, 0, w - 1), std::clamp(y0 + b.h / 2, 0, h - 1))]);
			site && !site->built && site->owner == e.owner && site->def == def && site->cx == e.order.x && site->cy == e.order.y) {
			e.order = { Act::Repair, site->id, site->cx, site->cy, {}, 0 };
			break;
		}
		if (goTo(e, x0, y0, x0 + b.w - 1, y0 + b.h - 1, 1)) {
			if (!fits(e.order.code, e.order.x, e.order.y, e.owner, e.id, e.order.arg)) {
				emit(Ev::NoRoom, &e, e.owner, e.order.code);
				nextOrder(e);
				break;
			}
			if (canBuild(e.owner, e.order.code) != Why::Ok || !pay(e.owner, costOf(e.owner, e.order.code))) {
				emit(Ev::NoResources, &e, e.owner, e.order.code);
				nextOrder(e);
				break;
			}
			Ent *site = spawnBuilding(e.order.code, e.owner, e.order.x, e.order.y, false, e.order.arg);
			if (!site) {
				nextOrder(e);
				break;
			}
			emit(Ev::BuildStart, site, e.owner, e.order.code);
			occupy(e, false);
			e.hidden = true;
			e.inside = site->id;
			site->guests.push_back(e.id);
		} else if (e.stuck > 90) {
			emit(Ev::CantReach, &e, e.owner, e.order.code);
			nextOrder(e);
		}
		break;
	}
	case Act::Repair: {
		Ent *t = get(e.order.target);
		if (!t || t->kind != Kind::Building || !allied(t->owner, e.owner) || (t->built && t->hp >= t->maxHp)) {
			nextOrder(e);
			break;
		}
		int x0, y0, x1, y1;
		base(*t, x0, y0, x1, y1);
		if (goTo(e, x0, y0, x1, y1, 1)) {
			if (!t->built) {
				if (t->owner != e.owner) {
					nextOrder(e);
					break;
				}
				occupy(e, false);
				e.hidden = true;
				e.inside = t->id;
				t->guests.push_back(e.id);
				break;
			}
			e.dir = u8(dirTo(t->cx - e.cx, t->cy + build(*t).h / 2 - e.cy));
			setAnim(e, u.anims[kFight].present ? kFight : kStand);
			if (now % 10 == 0) {
				// Consertar tudo custa um quarto do preço do prédio.
				int heal = std::max(1, t->maxHp * std::max(1, buildSkill(e)) / (20 * std::max(10, build(*t).time)));
				Cost c = costOf(e.owner, build(*t).code);
				int sum = c[0] + c[1] + c[2] + c[3];
				t->bank += sum * heal * 256 / (4 * t->maxHp);
				if (t->bank >= 256) {
					Cost bill {};
					bill[size_t(std::max_element(c.begin(), c.end()) - c.begin())] = t->bank >> 8;
					t->bank &= 255;
					if (!pay(e.owner, bill)) {
						emit(Ev::NoResources, &e, e.owner);
						nextOrder(e);
						break;
					}
				}
				t->hp = std::min(t->maxHp, t->hp + heal);
				if (now % 40 == 0) emit(Ev::Repair, t, e.owner);
			}
		} else if (e.stuck > 90) nextOrder(e);
		break;
	}
	case Act::Enter: {
		Ent *t = get(e.order.target);
		bool ok = t && t->kind == Kind::Building && t->owner == e.owner && t->built && t->guests.size() < (build(*t).tower ? 4 : 8) && u.layer != 1;
		if (ok && build(*t).mine >= 0) ok = (u.abilities & kBuilder) != 0;
		else if (ok) ok = build(*t).garrison && !u.cavalry && (!build(*t).tower || e.hero || u.size == 'S' || u.size == 'M');
		if (!ok) {
			nextOrder(e);
			break;
		}
		int x0, y0, x1, y1;
		base(*t, x0, y0, x1, y1);
		if (goTo(e, x0, y0, x1, y1, 1)) {
			occupy(e, false);
			e.hidden = true;
			e.inside = t->id;
			t->guests.push_back(e.id);
		} else if (e.stuck > 90) nextOrder(e);
		break;
	}
	case Act::Convert: {
		// Sem alvo, converte onde está; com alvo, vai até ele caber no raio. Nos dois casos converte
		// de uma vez tudo o que estiver dentro do raio de comando, como no original.
		const EntId target = e.order.target;
		if (target) {
			const Ent *t = get(target);
			if (!t || !convertible(e.owner, *t)) {
				nextOrder(e);
				break;
			}
			int x0, y0, x1, y1;
			base(*t, x0, y0, x1, y1);
			if (!goTo(e, x0, y0, x1, y1, std::max(1, commandRadius(e) * 7 / 10))) {
				if (e.stuck > 90) nextOrder(e);
				break;
			}
		} else if (!goTo(e, e.cx, e.cy, e.cx, e.cy, 0)) break;
		const Ent *face = nullptr;
		for (int i : std::vector<int>(alive)) {
			Ent &t = ents[size_t(i)];
			if (!convertible(e.owner, t) || !commands(e, t)) continue;
			if (!face || t.id == target) face = &t;
			if (t.convertBy != e.owner) t.convertBy = e.owner, t.convert = 0;
			if (!t.convert) count(e.owner, trig::cConverting, build(t).code.v);
			int rate = 100 + players[e.owner].common[kStConvert] + (e.hero ? 5 * e.attr[kDexterity] : 0);
			if (t.owner != kNeutral && build(t).mine < 0) rate /= 2;
			t.convert += rate;
			t.bank = now; // marca de quando alguém mexeu na conversão
			if (t.convert >= build(t).convert * kTicksPerSecond * 100 / 2 || players[e.owner].cheats.instant) {
				t.bank = 0;
				converted(t, e.owner);
				gainXp(e, 3);
				// O jogador segue com o que sobrou no raio; a máquina volta a decidir.
				if (t.id == target) e.order.target = 0;
			}
		}
		if (!face || (target && !e.order.target && players[e.owner].ctl != Ctl::Human)) {
			nextOrder(e);
			break;
		}
		e.dir = u8(dirTo(face->cx - e.cx, face->cy + build(*face).h / 2 - e.cy));
		setAnim(e, u.anims[kConvert].present ? kConvert : u.anims[kAmbient].present ? kAmbient : kStand);
		break;
	}
	case Act::Cast: {
		const Order o = e.order; // toda magia sai em volta de quem conjura
		nextOrder(e);
		if (e.hero) castSpell(e, o);
		break;
	}
	}
	if (e.kind == Kind::None || e.hidden) return;
	if (!e.strikeAt) stepMove(e);
	if (e.moving) setAnim(e, kWalk);
	else if (e.anim == kWalk) setAnim(e, kStand);
	else if ((e.anim == kFight || e.anim == kSpell) && now - e.animStart > u.anims[e.anim].frames * 2 && e.order.act != Act::Repair) setAnim(e, kStand);
	else if (e.anim == kConvert && e.order.act != Act::Convert) setAnim(e, kStand);
	else if (e.anim == kAmbient && e.order.act != Act::Convert && now - e.animStart > u.anims[kAmbient].frames * 2) setAnim(e, kStand);
	else if (e.anim == kStand && u.anims[kAmbient].present && now - e.animStart > secs(6) && rng.chance(1)) setAnim(e, kAmbient);
}

// ---------------------------------------------------------------- prédios

void World::thinkBuilding(Ent &e)
{
	if (e.fades && now >= e.fades) return endMagic(e);
	const BuildDef &b = build(e);
	if (e.owner >= kNeutral) {
		if (e.convert && now - e.bank > secs(3)) e.convert = 0, e.convertBy = kNeutral, e.bank = 0;
		if (e.hp < e.maxHp && now % 40 == 0 && now - e.hurtAt > secs(20)) e.hp++;
		if (b.lair && e.owner == kWild && now % 20 == int(e.id % 20)) thinkLair(e, false);
		return;
	}
	Player &p = players[e.owner];
	if (!e.built) {
		int skill = 0;
		for (EntId g : e.guests)
			if (const Ent *u = get(g)) skill += buildSkill(*u);
		if (const Ent *h = get(p.hero); h && has(*h, stDig)) skill *= 2;
		if (p.cheats.instant && skill) skill = 1 << 20;
		if (!skill) return;
		i64 before = i64(e.progress) * 9 / 10;
		e.bank += skill;
		int done = e.bank / 10;
		e.bank %= 10;
		e.progress = std::min(e.work, e.progress + done);
		i64 after = i64(e.progress) * 9 / 10;
		e.hp = std::min<i32>(e.maxHp, e.hp + i32(e.maxHp * after / e.work - e.maxHp * before / e.work));
		if (e.progress >= e.work) finishBuilding(e);
		return;
	}
	if (e.convert && b.mine < 0 && now - e.bank > secs(3)) e.convert = 0, e.convertBy = kNeutral, e.bank = 0;
	if (b.mine >= 0) {
		if (e.convertBy != kNeutral && e.convertBy != e.owner) {
			if (now % 20 == 0 && (e.convert -= 400) <= 0) e.convert = 0, e.convertBy = kNeutral, e.bank = 0;
		} else {
			e.bank += (5 << b.mineLevel) + 2 * int(e.guests.size()) + 2 * p.common[kStIncome];
			if (e.bank >= 200) {
				int got = e.bank / 200;
				e.bank %= 200;
				i32 &r = p.res[size_t(b.mine)];
				i32 cap = std::max(stockLimit(e.owner), 1000), was = r;
				r = std::min(cap, r + got);
				p.gathered += r - was;
			}
		}
	}
	// O castelo converte devagar o que é neutro em volta, como no original.
	if (b.keep && now % kTicksPerSecond == int(e.id % kTicksPerSecond)) {
		for (int i : std::vector<int>(alive)) {
			Ent &t = ents[size_t(i)];
			if (t.kind != Kind::Building || t.owner != kNeutral || !convertible(e.owner, t) || distance(e, t) > 12) continue;
			if (t.convertBy != e.owner && t.convertBy != kNeutral) continue; // alguém já está nela
			t.convertBy = e.owner, t.bank = now;
			t.convert += 16 * kTicksPerSecond + players[e.owner].common[kStConvert] * 4;
			if (t.convert >= build(t).convert * kTicksPerSecond * 100 / 2) t.bank = 0, converted(t, e.owner);
		}
	}
	// Conserto pago pelo próprio prédio: depressa custa o dobro.
	if (e.mend && now % 10 == 0) {
		if (e.hp >= e.maxHp) e.mend = 0;
		else {
			const int heal = std::max(1, e.maxHp * e.mend / (2 * std::max(10, b.time)));
			const Cost c = costOf(e.owner, b.code);
			Cost bill {};
			e.owed += (c[0] + c[1] + c[2] + c[3]) * heal * 256 / (4 * e.maxHp) * e.mend;
			bill[size_t(std::max_element(c.begin(), c.end()) - c.begin())] = e.owed >> 8;
			e.owed &= 255;
			if (pay(e.owner, bill)) e.hp = std::min(e.maxHp, e.hp + heal);
			else emit(Ev::NoResources, &e, e.owner), e.mend = 0;
			if (now % 40 == 0) emit(Ev::Repair, &e, e.owner);
		}
	}
	if (e.loop && e.items.empty() && now % 10 == 0 && canMake(e.owner, e, e.loop) == Why::Ok) {
		Cmd again;
		again.type = CmdType::Produce, again.player = e.owner, again.ids = { e.id }, again.code = e.loop, again.queued = true;
		command(again);
	}
	// Produção: um item por vez.
	if (!e.items.empty()) {
		QueueItem &q = e.items.front();
		if (!q.started) {
			if (q.kind == kItemUnit && p.armies >= p.limit && !p.cheats.freeArmy) {
				if (now % secs(10) == 0) emit(Ev::NoArmy, &e, e.owner, q.code);
			} else {
				q.started = true;
				if (q.kind == kItemUnit) p.armies++;
			}
		}
		if (q.started) {
			q.left -= p.cheats.instant ? q.total : 1;
			if (q.left <= 0) {
				QueueItem done = q;
				e.items.erase(e.items.begin());
				finishItem(e, done);
				if (e.kind == Kind::None) return;
			}
		}
	}
	// Torres e castelos armados.
	if (b.damage && b.range) {
		if (e.strikeAt && now >= e.strikeAt) strike(e);
		if (e.kind == Kind::None) return;
		if (now >= e.nextAttack && !e.strikeAt && (now + int(e.id & 0xFFFF)) % 4 == 0) {
			Ent *foe = get(e.foe);
			if (!foe || foe->kind == Kind::Building || !hostile(e.owner, foe->owner) || distance(e, *foe) > rangeOf(e) || !sees(e.owner, *foe)) {
				e.foe = findFoe(e, rangeOf(e));
				foe = get(e.foe);
				if (foe && foe->kind == Kind::Building) foe = nullptr, e.foe = 0;
			}
			if (foe && canAttack(e, *foe)) beginAttack(e, *foe);
		}
	}
	// Gente guardada em prédio comum se cura devagar (tickStatus cuida disso).
}

void World::finishBuilding(Ent &b)
{
	b.built = true;
	b.bank = 0;
	auto guests = b.guests;
	b.guests.clear();
	Player &p = players[b.owner];
	p.built++;
	count(b.owner, 3, build(b).code.v);
	feat(b.owner, QuestKind::Own, build(b).code, kNeutral);
	emit(Ev::BuildDone, &b, b.owner, build(b).code);
	for (EntId g : guests)
		if (Ent *u = get(g)) placeOut(*u, b);
	recount();
}

void World::finishItem(Ent &b, QueueItem q)
{
	const int owner = b.owner;
	Player &p = players[size_t(owner)];
	if (q.kind == kItemResearch) {
		int t = rules->tech(q.code);
		if (t < 0) return;
		p.techs[size_t(t)] = true;
		rebuildBonus(owner);
		for (int i : alive)
			if (Ent &e = ents[size_t(i)]; e.owner == owner) refresh(e, false);
		emit(Ev::ResearchDone, &b, owner, q.code);
		// Pesquisas que trazem gente na hora.
		struct Gift {
			const char *tech, *unit;
			int count;
		};
		static const Gift gifts[] = { { "PSLH", "ABBX", 10 }, { "PBRD", "AVBX", 8 }, { "PSWS", "AHLX", 3 } };
		for (const Gift &g : gifts)
			if (q.code == Code(g.tech))
				for (int i = 0; i < g.count; i++)
					if (Ent *u = spawnUnit(g.unit, owner, b.cx, b.cy + build(b).h)) emit(Ev::Summon, u, owner, codeOf(*u));
		static const char *const lesser[] = { "AHKX", "ADIX", "AUIX", "ABIX", "AMIX", "AOIX", "AEIX", "AWIX", "AKIX", "ARJX" };
		static const char *const strong[] = { "AHFX", "ADOX", "AUXX", "ABCX", "AOMX", "AECX", "AWCX", "AKJX", "ARCX", "ALCX" };
		static const char *const general[] = { "AHGX", "ADGX", "AUGX", "ABGX", "AMGX", "AEGX", "AWGX", "AKGX", "AVGX", "AFGX" };
		const char *const *pool = q.code == Code("POMA") ? lesser : q.code == Code("POMB") ? strong : q.code == Code("POMC") ? general : nullptr;
		if (pool) {
			if (Ent *u = spawnUnit(pool[rng.range(0, 9)], owner, b.cx, b.cy + build(b).h)) emit(Ev::Summon, u, owner, codeOf(*u));
			p.techs[size_t(t)] = false; // pode contratar de novo
		}
		if (q.code == Code("PSLH") || q.code == Code("PBRD")) p.techs[size_t(t)] = false;
		if (q.code == Code("PDKL"))
			if (Ent *hero = get(p.hero)) hero->attr[kCharisma] = u8(std::min(99, hero->attr[kCharisma] + 8)), dress(owner);
		return;
	}
	if (q.kind == kItemUpgrade) {
		int def = rules->build(q.code);
		if (def < 0) return;
		blockBase(b, false);
		b.def = i16(def);
		blockBase(b, true);
		refresh(b, false);
		feat(owner, QuestKind::Own, q.code, kNeutral);
		count(owner, trig::cBuild, q.code.v); // para o cenário, subir de nível também é construir
		emit(Ev::UpgradeDone, &b, owner, q.code);
		recount();
		return;
	}
	Ent *u = spawnUnit(q.code, owner, b.cx, b.cy + build(b).h);
	if (!u) {
		refund(owner, q.paid, 100);
		return;
	}
	if (const Ent *h = get(p.hero); h && has(*h, stTelepathy)) season(*u, p.lesson);
	p.made++;
	count(owner, 4, q.code.v);
	u->mood = b.mood;
	if (b.rally.act != Act::Idle) {
		Order o = b.rally;
		if (const Ent *t = get(o.target); o.target && t && o.act == Act::Follow) {
		} else if (o.target && t) {
			if (t->kind == Kind::Building && t->owner == owner && build(*t).mine >= 0 && (unit(*u).abilities & kBuilder)) o.act = Act::Enter;
			else o.act = Act::Move, o.x = t->cx, o.y = i16(std::min(h - 1, t->cy + (t->kind == Kind::Building ? build(*t).h : 1)));
		} else o.act = o.act == Act::Follow ? Act::Move : o.act, o.target = 0;
		int x = o.x, y = o.y;
		if (o.act == Act::Move && nearestFree(*u, x, y)) o.x = i16(x), o.y = i16(y);
		giveOrder(*u, o, false);
	}
	emit(Ev::UnitReady, u, owner, q.code);
}
