// Atributos efetivos, acerto, dano, projéteis, estados e magias.
// As contas de acerto e armadura seguem o jogo original (docs/REGRAS.md).
#include "sim/world.h"

const SpellInfo kSpellInfo[kSpellCount] = {
	{ 20, 0, 7, 20, false }, // cura
	{ 18, 10, 1, 8, true },  // raio
	{ 40, 6, 0, 60, true },  // convocação
	{ 25, 0, 7, 45, false }, // fúria
	{ 30, 0, 5, 90, false }, // retorno ao castelo
	{ 30, 9, 3, 45, true },  // pavor
	{ 28, 0, 4, 20, false }, // anel de fogo
	{ 35, 10, 3, 30, true }, // tempestade de gelo
	{ 25, 0, 8, 40, false }, // nuvem de veneno
	{ 35, 0, 7, 60, false }, // rajada psíquica
	{ 20, 0, 8, 45, false }, // assombro
	{ 30, 0, 7, 60, false }, // chama da alma
	{ 25, 0, 9, 45, false }, // poder da terra
	{ 45, 0, 10, 90, false }, // tomar minas
	{ 80, 6, 0, 150, true }, // portão demoníaco
	{ 55, 6, 0, 90, true },  // chamado das pedras
	{ 90, 6, 0, 240, true }, // chamado de Kargoth
	{ 100, 0, 12, 240, false }, // armagedom
};

namespace {
int bonusOf(const World &w, const Ent &e, Stat s)
{
	if (e.owner >= kNeutral) return 0;
	const Player &p = w.players[e.owner];
	return p.common[s] + (size_t(e.def) < p.bonus.size() ? p.bonus[size_t(e.def)][s] : 0);
}
} // namespace

int World::combatOf(const Ent &e) const
{
	if (e.kind == Kind::Building) return build(e).combat + (e.guests.empty() ? 0 : crewOf(e).combat);
	int c = unit(e).combat + e.level + bonusOf(*this, e, kStCombat) + bonusOf(*this, e, kStMorale);
	if (e.hero) c = 6 + e.level / 2 + e.attr[kDexterity] + bonusOf(*this, e, kStCombat) + heroBonus(e, hbCombat);
	if (e.owner < kNeutral && !e.hero) {
		// Comando do herói: quem luta perto dele luta melhor.
		const Ent *hero = get(players[e.owner].hero);
		if (hero && !hero->hidden && commands(*hero, e)) c += std::min(8, 2 + hero->attr[kCharisma] / 3) + std::clamp(heroBonus(*hero, hbMorale), -6, 12);
	}
	if (has(e, stFury)) c += 6;
	if (has(e, stDisease)) c -= 4;
	return std::max(1, c);
}

int World::speedOf(const Ent &e) const
{
	int s = unit(e).speed + bonusOf(*this, e, kStSpeed);
	if (e.hero) s = 9 + e.attr[kDexterity] / 3 + bonusOf(*this, e, kStSpeed) + heroBonus(e, hbSpeed);
	if (e.owner < kNeutral && !e.hero) {
		const Ent *hero = get(players[e.owner].hero);
		if (hero && !hero->hidden && commands(*hero, e)) s += 2;
	}
	if (has(e, stFury)) s += 4;
	if (has(e, stFear)) s -= 4;
	if (has(e, stDisease)) s -= 2;
	if (has(e, stAwe)) s /= 2;
	if (e.pace && !e.foe) s = std::min<int>(s, e.pace);
	return std::max(1, s);
}

int World::armorOf(const Ent &e) const
{
	if (e.kind == Kind::Building) return build(e).armor;
	int a = unit(e).armor + bonusOf(*this, e, kStArmor);
	if (e.hero) a += 5 + e.level / 3 + heroBonus(e, hbArmor);
	return std::max(0, a);
}

int World::damageOf(const Ent &e) const
{
	if (e.kind == Kind::Building) return (build(e).damage + (e.guests.empty() ? 0 : crewOf(e).damage)) * (e.tough ? 3 : 2) / 2;
	int d = unit(e).damage + e.level / 2 + bonusOf(*this, e, kStDamage);
	if (e.hero) d = 14 + e.level + e.attr[kStrength] * 2 + bonusOf(*this, e, kStDamage) + heroBonus(e, hbDamage);
	int mul = std::max(1, bonusOf(*this, e, kStMulDamage));
	if (has(e, stFear)) d /= 2;
	return std::max(1, d * mul);
}

int World::rangeOf(const Ent &e) const
{
	if (e.kind == Kind::Building) return build(e).range + (e.owner < kNeutral ? players[e.owner].common[kStRange] : 0) + (e.guests.empty() || !build(e).range ? 0 : crewOf(e).range);
	int r = unit(e).range;
	if (r && has(e, stAwe)) return 0;
	return r ? r + bonusOf(*this, e, kStRange) : 0;
}

int World::viewOf(const Ent &e) const
{
	int v = e.kind == Kind::Building ? build(e).view : std::max(6, unit(e).view);
	if (e.owner < kNeutral) v += players[e.owner].common[kStView] + players[e.owner].gear[hbView];
	if (e.kind == Kind::Building && !e.built) v = 4;
	if (night()) v -= 2;
	return std::clamp(std::max(v, rangeOf(e) + 1), 4, 24);
}

int World::resistOf(const Ent &e) const
{
	if (e.kind == Kind::Building) return 20;
	return unit(e).resist + e.level / 2 + bonusOf(*this, e, kStResist) + (e.hero ? e.attr[kIntelligence] + heroBonus(e, hbResist) : 0);
}

int World::typeOf(const Ent &e) const
{
	if (e.kind != Kind::Building) return unit(e).damageType;
	// Atirador com outro tipo de ataque muda o da torre.
	for (EntId g : e.guests)
		if (const Ent *u = get(g); u && !u->hero && unit(*u).range > 0 && unit(*u).damageType != build(e).damageType) return unit(*u).damageType;
	return build(e).damageType;
}

int World::attackTicks(const Ent &e) const
{
	if (e.kind == Kind::Building) return std::max(10, (2500 - 60 * (combatOf(e) + (e.guests.empty() ? 0 : crewOf(e).speed))) * kTicksPerSecond / 1000 * (e.tough ? 2 : 3) / 3);
	const UnitDef &u = unit(e);
	int t = std::max(8, u.anims[kFight].frames) * 2 + 10;
	if (u.abilities & kFastAttack) t = t * 2 / 3;
	if (u.abilities & kSlowAttack) t = t * 3 / 2;
	if (int fast = heroBonus(e, hbAttackSpeed)) t = std::max(8, t * 10 / std::max(5, 10 + fast));
	return t;
}

bool World::canAttack(const Ent &a, const Ent &b) const
{
	if (a.id == b.id || b.hidden || b.hp <= 0) return false;
	int targets = 3;
	if (a.kind == Kind::Unit) {
		targets = unit(a).targets;
		if (!unit(a).damage) return false;
	} else if (!a.built || !build(a).damage || !build(a).range) return false;
	bool air = b.kind == Kind::Unit && unit(b).layer == 1;
	return targets & (air ? 2 : 1);
}

int World::rollDamage(const Ent &a, const Ent &t, bool &crit)
{
	int combatA = combatOf(a), combatD = combatOf(t);
	const bool far = distance(a, t) > 1;
	// Atiradores se defendem mal de quem chega até eles.
	if (!far && t.kind == Kind::Unit && !t.hero && unit(t).range > 0) combatD = std::max(1, combatD / 4);
	const u32 ab = a.kind == Kind::Unit ? unit(a).abilities : 0;
	int hitChance = combatA * 100 / std::max(1, combatA + combatD);
	int dmg = damageOf(a), roll = rng.range(1, 100), type = typeOf(a);
	int best = std::max(1, hitChance / 12), good = std::max(2, hitChance / 6);
	if (ab & kDoubleCrit) best *= 2, good *= 2;
	best += heroBonus(a, hbCrit) / 2, good += heroBonus(a, hbCrit);
	crit = false;
	bool quad = false;
	if (roll <= best && (!far || distance(a, t) <= 5)) dmg *= 4, crit = quad = true;
	else if (roll <= good) dmg *= 2, crit = true;
	else if (roll <= hitChance) {}
	else if (roll <= hitChance * 2) dmg /= 2;
	else dmg = 1;
	if (a.kind == Kind::Unit) {
		const UnitDef &u = unit(a);
		bool match = false;
		if (t.kind == Kind::Building) match = u.vs == kVsBuildings;
		else {
			const UnitDef &v = unit(t);
			switch (u.vs) {
			case kVsCavalry: match = v.cavalry; break;
			case kVsLarge: match = v.size == 'L' || v.size == 'H'; break;
			case kVsSmall: match = v.size == 'S'; break;
			case kVsHero: match = t.hero; break;
			case kVsEvil: match = v.align == 'E'; break;
			case kVsGood: match = v.align == 'G'; break;
			case kVsRace: match = v.race == u.vsRace; break;
			default: break;
			}
		}
		if (match) dmg *= u.vsMul;
	}
	if (dmg <= 1) return 1;
	int armor = armorOf(t);
	if ((ab & kIgnoreArmor) || (quad && type == 0)) armor = 0;
	if (far && t.kind == Kind::Unit && (unit(t).abilities & kResistMissile)) dmg = std::max(1, dmg / 2);
	if (t.hero) dmg = std::max(1, dmg * (100 - std::clamp(heroBonus(t, hbGuard + std::clamp(type, 0, 6)), -50, 80)) / 100);
	if (armor >= dmg * 4) dmg /= 5;
	else if (armor >= dmg * 3) dmg /= 4;
	else if (armor >= dmg * 2) dmg /= 3;
	else if (armor >= dmg) dmg /= 2;
	else dmg -= armor / 2;
	return std::max(1, dmg);
}

void World::beginAttack(Ent &e, Ent &t)
{
	int cx = (t.x >> 8) - (e.x >> 8), cy = (t.y >> 8) - (e.y >> 8);
	if (t.kind == Kind::Building) cy += build(t).h * kCellH / 2;
	const int cycle = attackTicks(e);
	if (e.kind == Kind::Unit) {
		e.dir = u8(dirTo(cx, cy));
		const AnimInfo &a = unit(e).anims[kFight];
		setAnim(e, kFight, true);
		int lead = std::clamp(a.strike, 1, std::max(1, a.frames)) * 2;
		if (unit(e).abilities & kFastAttack) lead = lead * 2 / 3;
		e.strikeAt = now + lead;
	} else e.strikeAt = now + 1;
	e.strikeTarget = t.id;
	e.nextAttack = now + cycle;
	emit(Ev::Attack, &e, e.owner, codeOf(e));
}

void World::strike(Ent &e)
{
	e.strikeAt = 0;
	Ent *t = get(e.strikeTarget);
	if (!t || t->hidden || t->hp <= 0) return;
	int range = rangeOf(e), gap = distance(e, *t);
	const bool ranged = range > 0 && (gap > 1 || e.kind == Kind::Building);
	if (gap > std::max(1, range) + 2) return;
	bool crit = false;
	int dmg = rollDamage(e, *t, crit);
	u32 ab = e.kind == Kind::Unit ? unit(e).abilities : 0;
	int type = typeOf(e);
	if (!ranged) {
		hit(e.id, e.owner, *t, dmg, type, crit, ab);
		return;
	}
	Shot s;
	s.from = e.id, s.to = t->id, s.owner = e.owner;
	s.art = e.kind == Kind::Unit ? unit(e).projectile : build(e).projectile;
	s.x = e.x, s.y = e.y - ((e.kind == Kind::Building ? 90 : 22) << 8);
	if (e.kind == Kind::Building) s.y += (build(e).h * kCellH / 2) << 8;
	s.px = s.x, s.py = s.y;
	s.tx = t->x, s.ty = t->y - (12 << 8);
	s.speed = 480 * 256 / kTicksPerSecond;
	s.damage = dmg, s.type = type, s.crit = crit, s.abilities = ab;
	s.splash = (ab & kSplash) != 0;
	shots.push_back(s);
	emit(Ev::Shoot, &e, e.owner, codeOf(e));
}

void World::tickShots()
{
	for (size_t i = 0; i < shots.size();) {
		Shot &s = shots[i];
		if (Ent *t = get(s.to); t && !t->hidden) {
			s.tx = t->x, s.ty = t->y - (12 << 8);
			if (t->kind == Kind::Building) s.ty += (build(*t).h * kCellH / 2) << 8;
			else if (unit(*t).layer == 1) s.ty -= 20 << 8;
		}
		s.px = s.x, s.py = s.y;
		i64 dx = s.tx - s.x, dy = s.ty - s.y;
		i64 d2 = dx * dx + dy * dy;
		if (d2 > i64(s.speed) * s.speed) {
			i64 d = s.speed;
			while (d * d < d2) d += std::max<i64>(64, (d2 / d - d) / 2);
			s.x += i32(i64(s.tx - s.x) * s.speed / d);
			s.y += i32(i64(s.ty - s.y) * s.speed / d);
			i++;
			continue;
		}
		Shot done = s;
		shots.erase(shots.begin() + long(i));
		events.push_back({ Ev::Impact, done.to, done.tx, done.ty, done.art, done.owner, done.type + (done.splash ? 16 : 0) });
		if (Ent *t = get(done.to); t && !t->hidden) hit(done.from, done.owner, *t, done.damage, done.type, done.crit, done.abilities);
	}
}

void World::hit(EntId from, int owner, Ent &t, int damage, int type, bool crit, u32 ab)
{
	events.push_back({ crit ? Ev::Crit : Ev::Hit, t.id, t.x, t.y, codeOf(t), owner, type });
	const i16 cx = t.cx, cy = t.cy;
	const EntId hitId = t.id;
	Ent *a = get(from);
	if (t.kind == Kind::Unit && a && a->kind == Kind::Unit) {
		int power = 8 + a->level;
		auto roll = [&](u32 bit, Status s, int seconds) {
			if ((ab & bit) && !has(t, s)) applyStatus(t, s, power, seconds);
		};
		roll(kTerror, stTerror, 6);
		roll(kFear, stFear, 45);
		roll(kAwe, stAwe, 30);
		roll(kChaos, stChaos, 15);
		roll(kPoison, stPoison, 60);
		roll(kDisease, stDisease, 60);
		if (crit && type == 3) applyStatus(t, stBurning, power + 10, 15);
		if (crit && type == 1) applyStatus(t, stFrozen, power + 10, 5);
		if (crit && type == 5) applyStatus(t, stStun, power + 10, 3);
		if (ab & kVampirism) a->hp = std::min(a->maxHp, a->hp + damage / 2);
		else if (int v = heroBonus(*a, hbVampire)) a->hp = std::min(a->maxHp, a->hp + damage * std::min(v, 8) / 10);
	}
	hurt(from, owner, t, damage);
	if (ab & kSplash) {
		for (int i : std::vector<int>(alive)) {
			Ent &o = ents[size_t(i)];
			if (o.id == hitId || o.kind != Kind::Unit || o.hidden || !hostile(owner, o.owner)) continue;
			if (std::max(std::abs(o.cx - cx), std::abs(o.cy - cy)) <= 1) hurt(from, owner, o, std::max(1, damage / 2));
		}
	}
}

void World::hurt(EntId from, int owner, Ent &t, int amount)
{
	if (t.hp <= 0 || t.kind == Kind::None) return;
	if (owner < kNeutral && players[size_t(owner)].cheats.oneHit) amount = std::max(amount, t.hp);
	if (t.owner < kNeutral && players[t.owner].cheats.god) amount = 0;
	t.hp -= amount;
	t.hurtBy = from;
	t.hurtAt = now;
	if (t.owner < kNeutral) {
		Player &p = players[t.owner];
		if (now - p.lastAlarm > secs(12)) {
			p.lastAlarm = now;
			emit(Ev::UnderAttack, &t, t.owner, codeOf(t));
		}
	} else if (t.kind == Kind::Building && t.hp > 0) {
		if (build(t).lair && t.owner == kWild) thinkLair(t, true);
		if (build(t).shop && owner < kNeutral) players[size_t(owner)].markup = std::max(players[size_t(owner)].markup, 25);
	}
	if (t.hp <= 0) kill(t, from, owner);
}

void World::kill(Ent &t, EntId from, int owner)
{
	t.hp = 0;
	int value = 3;
	if (t.kind == Kind::Unit) value = t.hero ? std::max(5, int(t.level)) : unit(t).xpValue;
	else if (build(t).damage) value++;
	if (Ent *a = get(from); a && a->kind == Kind::Unit && hostile(a->owner, t.owner)) {
		int extra = a->owner < kNeutral ? bonusOf(*this, *a, kStKillXp) : 0;
		gainXp(*a, value + extra);
		a->kills++;
	}
	if (owner < kNeutral && hostile(owner, t.owner)) {
		Player &p = players[size_t(owner)];
		if (t.kind == Kind::Unit) p.kills++;
		else if (t.owner != kWild) p.razed++;
		// O herói aprende com o que o exército dele faz.
		if (Ent *hero = get(p.hero); hero && hero->id != from) gainXp(*hero, std::max(1, value / 2));
	}
	if (t.owner < kNeutral && t.kind == Kind::Unit) players[t.owner].lost++;
	const int doer = owner < kOwners ? owner : kNeutral;
	count(doer, t.kind == Kind::Unit ? 5 : 8, codeOf(t).v);
	count(doer, t.kind == Kind::Unit ? 6 : 9, u32(t.owner) + 1);
	feat(doer, t.kind == Kind::Unit ? QuestKind::Kill : QuestKind::Raze, codeOf(t), t.owner);
	if (t.hero) feat(doer, QuestKind::KillHero, codeOf(t), t.owner);
	if (t.kind == Kind::Building && build(t).temple && t.built) {
		// Um templo nunca some: fica sem dono, inteiro de novo.
		changeOwner(t, kNeutral);
		t.hp = t.maxHp;
		emit(Ev::BuildLost, &t, kNeutral, codeOf(t));
		return;
	}
	emit(Ev::Death, &t, t.owner, codeOf(t), t.dir);
	if (t.carry && t.kind == Kind::Unit) dropChest(t.cx, t.cy, { t.carry });
	if (t.hero && t.owner < kNeutral) {
		Player &p = players[t.owner];
		p.heroSetup.level = t.level;
		p.heroSetup.xp = t.xp;
		p.heroSetup.attr = t.attr;
		p.heroSetup.points = t.points;
		p.hero = 0;
		p.heroFell = true;
		p.heroBack = now + secs(40);
		// O que está vestido fica; a mochila e as poções caem num baú.
		Pack &k = p.heroSetup.pack;
		dropChest(t.cx, t.cy, std::vector<i16>(k.bag.begin(), k.bag.end()), k.potions);
		k.bag.fill(0), k.potions.fill(0);
	}
	if (t.kind == Kind::Building) {
		auto guests = t.guests;
		t.guests.clear();
		blockBase(t, false);
		for (EntId g : guests)
			if (Ent *u = get(g)) placeOut(*u, t);
		if (build(t).shop) {
			if (owner < kNeutral) players[size_t(owner)].markup = std::min(300, players[size_t(owner)].markup + 50);
			for (i16 id : t.goods)
				if (id) {
					dropChest(t.cx, t.cy + 1, { id }); // sobra uma coisa nos escombros
					break;
				}
		}
		if (build(t).lair && t.owner == kWild) lairFell(t, owner);
	}
	remove(t);
}

void World::gainXp(Ent &e, int xp)
{
	e.xp += xp;
	bool up = false;
	if (e.hero) {
		while (e.level < kMaxHeroLevel && e.xp >= heroXp(e.level)) {
			e.level++;
			e.points = u8(std::min(250, e.points + 2));
			up = true;
		}
	} else
		while (e.level < 20 && e.xp >= levelXp(e.level + 1)) e.level++, up = true;
	if (!up) return;
	refresh(e, false);
	emit(Ev::LevelUp, &e, e.owner, codeOf(e), e.level);
	if (e.hero && e.owner < kNeutral && players[e.owner].ctl == Ctl::Ai)
		while (e.points) e.attr[size_t(rng.range(0, 3))]++, e.points--;
	if (e.hero) setHeroStats(e);
}

void World::refresh(Ent &e, bool heal)
{
	i32 max = e.kind == Kind::Building ? build(e).life : unit(e).life + unit(e).life * e.level / 20;
	if (e.kind == Kind::Building && e.owner < kNeutral) max += max * players[e.owner].common[kStBuildLife] / 100;
	if (e.hero) max = 100 + 12 * e.level + 15 * e.attr[kStrength] + heroBonus(e, hbLife);
	if (e.tough) max = max * 3 / 2;
	if (heal) e.hp = max;
	else if (e.maxHp > 0 && max != e.maxHp) e.hp = std::max<i32>(1, i32(i64(e.hp) * max / e.maxHp));
	e.maxHp = max;
	e.hp = std::min(e.hp, max);
}

void World::setHeroStats(Ent &e)
{
	refresh(e, false);
	e.maxMana = 30 + 10 * e.attr[kIntelligence] + 2 * e.level + heroBonus(e, hbMana);
	e.mana = std::min(e.mana, e.maxMana);
}

void World::applyStatus(Ent &t, Status s, int power, int seconds)
{
	if (t.kind != Kind::Unit || t.hidden) return;
	if (t.owner < kNeutral && players[t.owner].cheats.god) return;
	if (t.owner < kNeutral && ((s == stPoison && players[t.owner].gear[hbNoPoison]) || (s == stDisease && players[t.owner].gear[hbNoDisease]))) return;
	int chance = std::clamp(((power - resistOf(t)) + 10) * 5, 5, 95);
	if (t.hero || unit(t).titan) chance /= 3;
	if (!rng.chance(chance)) return;
	t.until[s] = now + secs(seconds);
	if (s == stTerror) {
		t.foe = 0;
		t.path.clear();
	}
}

void World::tickStatus(Ent &e)
{
	if (now % kTicksPerSecond != int(e.id % kTicksPerSecond)) return;
	if (has(e, stPoison) && e.hp > e.maxHp / 8) hurt(0, kNeutral, e, 1);
	if (e.hp > 0 && has(e, stBurning)) hurt(0, kNeutral, e, 2);
	if (e.hp <= 0 || e.kind == Kind::None) return;
	int regen = e.owner < kNeutral ? players[e.owner].common[kStRegen] : 0;
	if (e.hp < e.maxHp && !has(e, stDisease) && !has(e, stPoison) && now - e.hurtAt > secs(8)) {
		int every = e.hero ? 1 : 4;
		if ((now / kTicksPerSecond) % every == 0) e.hp = std::min(e.maxHp, e.hp + 1 + e.maxHp / 200 + regen + heroBonus(e, hbLifeRegen) / 25);
	}
	if (e.hidden && e.hp < e.maxHp) e.hp = std::min(e.maxHp, e.hp + 2);
	if (e.hero) {
		bool endless = e.owner < kNeutral && players[e.owner].cheats.mana;
		if (endless) e.mana = e.maxMana;
		else if ((now / kTicksPerSecond) % 2 == 0) e.mana = std::min(e.maxMana, e.mana + 1 + e.attr[kIntelligence] / 5 + heroBonus(e, hbManaRegen) / 25);
	}
}

void World::castSpell(Ent &h, const Order &o)
{
	if (o.arg >= kSpellCount || !h.hero || !learned(h, o.arg)) return;
	const SpellInfo &s = kSpellInfo[o.arg];
	const bool endless = h.owner < kNeutral && players[h.owner].cheats.mana;
	const int price = manaCost(h, o.arg);
	if ((h.mana < price || h.ready[o.arg] > now) && !endless) return;
	const int power = h.attr[kIntelligence] + std::clamp(heroBonus(h, hbSpell), 0, 20);
	int cx = s.needsPoint ? o.x : h.cx, cy = s.needsPoint ? o.y : h.cy;
	if (const Ent *t = get(o.target); t && s.needsPoint) cx = t->cx, cy = t->cy;
	if (!endless) h.mana -= price;
	h.ready[o.arg] = now + (endless ? secs(1) : secs(s.cooldown));
	h.dir = u8(dirTo(cx - h.cx, cy - h.cy));
	setAnim(h, unit(h).anims[kSpell].present ? kSpell : kFight, true);
	events.push_back({ Ev::Cast, h.id, (cx * kCellW + 16) << 8, (cy * kCellH + 12) << 8, {}, h.owner, o.arg });
	std::vector<EntId> area, walls; // tropas e construções ao alcance
	for (int i : alive) {
		const Ent &t = ents[size_t(i)];
		if (t.kind == Kind::None || t.hidden) continue;
		if (t.kind == Kind::Building) {
			int x0, y0, x1, y1;
			base(t, x0, y0, x1, y1);
			if (std::max({ x0 - cx, cx - x1, y0 - cy, cy - y1 }) <= s.radius) walls.push_back(t.id);
		} else if (std::max(std::abs(t.cx - cx), std::abs(t.cy - cy)) <= s.radius) area.push_back(t.id);
	}
	const EntId caster = h.id;
	const int owner = h.owner;
	auto summon = [&](Code c, int n) {
		for (int i = 0; i < n; i++)
			if (Ent *u = spawnUnit(c, owner, cx, cy)) {
				u->level = i16(std::min(20, power / 3));
				refresh(*u, true);
				emit(Ev::Summon, u, owner, c);
			}
	};
	auto strikeAll = [&](int damage, int type) {
		for (EntId id : area)
			if (Ent *t = get(id); t && hostile(t->owner, owner)) hit(caster, owner, *t, damage, type, false, 0);
	};
	auto curse = [&](Status st, int seconds) { // resistir a uma magia do herói é mais difícil que a um golpe
		for (EntId id : area)
			if (Ent *t = get(id); t && hostile(t->owner, owner)) applyStatus(*t, st, 8 + 2 * power, seconds);
	};
	switch (o.arg) {
	case kSpellHeal:
		for (EntId id : area)
			if (Ent *t = get(id); t && allied(t->owner, h.owner)) {
				t->hp = std::min(t->maxHp, t->hp + 25 + 6 * power);
				t->until[stPoison] = t->until[stDisease] = 0;
			}
		break;
	case kSpellBolt: {
		if (Ent *t = get(o.target); t && t->kind == Kind::Building) hit(caster, owner, *t, 30 + 5 * power, 2, false, 0);
		strikeAll(30 + 8 * power, 2);
		break;
	}
	case kSpellSummon: {
		static const char *const good = "AHLX", *const evil = "AUIX", *const wild = "ABDX";
		char side = players[h.owner].race == 2 || players[h.owner].race == 11 || players[h.owner].race == 15 ? 'E' : players[h.owner].race == 3 || players[h.owner].race == 5 || players[h.owner].race == 4 ? 'W' : 'G';
		summon(side == 'E' ? evil : side == 'W' ? wild : good, 2 + power / 4);
		break;
	}
	case kSpellFury:
		for (EntId id : area)
			if (Ent *t = get(id); t && allied(t->owner, h.owner)) t->until[stFury] = now + secs(20 + 2 * power);
		break;
	case kSpellRecall: {
		const Player &p = players[h.owner];
		for (EntId id : area)
			if (Ent *t = get(id); t && t->owner == h.owner && unit(*t).layer != 1) {
				int x = p.startX, y = p.startY;
				occupy(*t, false);
				t->hidden = true;
				if (nearestFree(*t, x, y)) t->cx = i16(x), t->cy = i16(y);
				t->hidden = false;
				t->x = t->px = (t->cx * kCellW + 16) << 8, t->y = t->py = (t->cy * kCellH + 12) << 8;
				t->moving = false;
				occupy(*t, true);
				t->order = {}, t->queue.clear(), t->foe = 0;
				t->order.x = t->cx, t->order.y = t->cy;
				stopMoving(*t);
				emit(Ev::Summon, t, h.owner, codeOf(*t));
			}
		break;
	}
	case kSpellFear: curse(stTerror, 8 + power / 2); break;
	case kSpellFireRing:
		strikeAll(25 + 6 * power, 3);
		curse(stBurning, 15);
		break;
	case kSpellIceStorm:
		strikeAll(20 + 5 * power, 1);
		curse(stFrozen, 5 + power / 4);
		break;
	case kSpellPoison:
		curse(stPoison, 40 + 2 * power);
		curse(stDisease, 40 + 2 * power);
		break;
	case kSpellStun: curse(stStun, 4 + power / 4); break;
	case kSpellAwe: curse(stAwe, 20 + power); break;
	case kSpellLearn:
		for (EntId id : area)
			if (Ent *t = get(id); t && t->owner == owner && !t->hero) gainXp(*t, 4 + power / 2);
		break;
	case kSpellRepair:
		for (EntId id : walls)
			if (Ent *t = get(id); t && t->built && allied(t->owner, owner)) t->hp = std::min(t->maxHp, t->hp + t->maxHp * std::min(100, 20 + 2 * power) / 100);
		break;
	case kSpellAcquire:
		for (EntId id : walls)
			if (Ent *t = get(id); t && build(*t).mine >= 0 && convertible(owner, *t)) converted(*t, owner);
		break;
	case kSpellDaemon: summon("AADE", 1); break;
	case kSpellGolem: summon("AAEE", 1 + power / 15); break;
	case kSpellSpiders: summon("AKLX", 8), summon("AKKX", 8); break;
	case kSpellArmageddon:
		strikeAll(60 + 10 * power, 3);
		for (EntId id : walls)
			if (Ent *t = get(id); t && hostile(t->owner, owner)) hit(caster, owner, *t, 150 + 25 * power, 3, false, 0);
		break;
	default: break;
	}
}
