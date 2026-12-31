// Atributos efetivos, acerto, dano, projéteis e estados. As magias estão em magic.cpp.
// As contas de acerto e armadura seguem o jogo original (docs/REGRAS.md).
#include "sim/world.h"

namespace {
int bonusOf(const World &w, const Ent &e, Stat s)
{
	if (e.owner >= kNeutral) return 0;
	const Player &p = w.players[e.owner];
	return p.common[s] + (size_t(e.def) < p.bonus.size() ? p.bonus[size_t(e.def)][s] : 0);
}

/// O dano a mais que as habilidades do herói dão contra este alvo.
int grudge(const World &w, const Ent &h, const Ent &t)
{
	if (t.kind == Kind::Building) return w.heroSkill(h, skDemolition);
	const UnitDef &u = w.unit(t);
	const char race = t.hero && t.race >= 0 ? races()[size_t(t.race)].letter : u.race >= 0 ? races()[size_t(u.race)].letter : ' ';
	int d = 0;
	switch (race) {
	case 'H': case 'B': case 'P': case 'X': d += w.heroSkill(h, skManslayer); break;
	case 'U': d += w.heroSkill(h, skDeathslayer); break;
	case 'V': d += w.heroSkill(h, skDaemonslayer); break;
	case 'D': case 'A': d += w.heroSkill(h, skDwarfslayer); break;
	case 'E': case 'W': case 'K': d += w.heroSkill(h, skElfslayer); break;
	case 'O': d += w.heroSkill(h, skOrcslayer); break;
	case 'L': d += w.heroSkill(h, skSerpentslayer); break;
	case 'M': d += w.heroSkill(h, skBullslayer); break;
	case ' ':
		if (!u.mechanical && !u.dragon) d += w.heroSkill(h, skBeastslayer);
		break;
	default: break;
	}
	if (u.dragon) d += w.heroSkill(h, skDragonslayer);
	if (u.size == 'L' || u.size == 'H') d += w.heroSkill(h, skReave);
	else if (u.infantry) d += w.heroSkill(h, skTrample);
	if (u.align == 'G') d += w.heroSkill(h, skSmiteGood);
	if (u.align == 'E') d += w.heroSkill(h, skSmiteEvil);
	return d;
}

/// A habilidade de runa que fortalece esta tropa; 0 = nenhuma.
int runeOf(const UnitDef &u)
{
	if (u.code == Code("AEDX")) return skLifeRune;
	if (u.code == Code("AWJX") || u.code == Code("AWKX")) return skForestRune;
	if (u.code == Code("AKJX")) return skDeathRune;
	if (u.code == Code("AENX") || u.code == Code("AEOX") || u.code == Code("AWNX") || u.code == Code("AKNX") || u.code == Code("AKOX")) return skArcaneRune;
	return u.layer == 1 ? skSkyRune : 0;
}
} // namespace

int World::soak(const Ent &t, int dmg, int type) const
{
	if (t.kind != Kind::Unit) return std::max(1, dmg);
	type = std::clamp(type, 0, 6);
	const bool physical = type == 0 || type >= 5, element = type >= 1 && type <= 3;
	int cut = 0;
	if (t.hero) {
		cut = heroBonus(t, hbGuard + type);
		if (type == 4) cut += heroSkill(t, skMagicGuard);
		if (element) cut += heroSkill(t, skElementGuard) + heroSkill(t, type == 1 ? skColdGuard : type == 2 ? skElectricGuard : skFireGuard);
	}
	if (type == 3 && has(t, stResistFire)) cut += 80;
	if ((type == 4 || element) && has(t, stResistMagic)) cut += type == 4 ? 80 : 40;
	if (physical && has(t, stEthereal)) cut += 50;
	return std::max(1, dmg * (100 - std::clamp(cut, -50, 90)) / 100);
}

int World::combatOf(const Ent &e) const
{
	if (e.kind == Kind::Building) return std::max(1, build(e).combat + e.morph[0] + (e.guests.empty() ? 0 : crewOf(e).combat));
	int c = unit(e).combat + e.level + bonusOf(*this, e, kStCombat) + bonusOf(*this, e, kStMorale);
	if (e.hero) {
		c = 4 + e.attr[kStrength] + bonusOf(*this, e, kStCombat) + heroBonus(e, hbCombat) + heroSkill(e, skFerocity);
		if (night()) c += heroSkill(e, skShadow);
		if (has(e, stShillelagh)) c += 8;
	} else if (e.owner < kNeutral) {
		// Comando do herói: quem luta perto dele luta melhor.
		const Ent *hero = get(players[e.owner].hero);
		if (hero && !hero->hidden && commands(*hero, e)) c += std::clamp(moraleOf(e.owner), -6, 20);
	}
	if (has(e, stFury)) c += 6;
	if (has(e, stDisease)) c -= has(e, stRot) ? 8 : 4;
	return std::max(1, c + e.morph[0]);
}

int World::moraleOf(int player) const
{
	if (player >= kNeutral) return 0;
	const Player &p = players[size_t(player)];
	const Ent *h = get(p.hero);
	if (!h) return 0;
	int m = h->attr[kCharisma] / 2 + heroSkill(*h, skLeadership) + heroBonus(*h, hbMorale) + (has(*h, stBlessing) ? 5 : 0);
	if (const int lord = lordOf(p.race)) m += heroSkill(*h, lord); // vale com o exército da raça, seja qual for a do herói
	return m;
}

int World::speedOf(const Ent &e) const
{
	int s = unit(e).speed + bonusOf(*this, e, kStSpeed) + e.morph[1];
	if (e.hero) s = 8 + (e.attr[kDexterity] + 1) / 2 + bonusOf(*this, e, kStSpeed) + heroBonus(e, hbSpeed) + heroSkill(e, skRunning);
	else if (e.owner < kNeutral) {
		const Ent *hero = get(players[e.owner].hero);
		if (hero && !hero->hidden && commands(*hero, e)) s += 2;
	}
	if (has(e, stFury)) s += 4;
	if (has(e, stSwift)) s += 5;
	if (has(e, stFear)) s -= 4;
	if (has(e, stDisease)) s -= has(e, stRot) ? 4 : 2;
	if (has(e, stAwe) || has(e, stSlow)) s /= 2;
	if (e.pace && !e.foe) s = std::min<int>(s, e.pace);
	return std::max(1, s);
}

int World::armorOf(const Ent &e) const
{
	if (e.kind == Kind::Building) return build(e).armor;
	int a = unit(e).armor + bonusOf(*this, e, kStArmor);
	if (e.hero) {
		a += e.attr[kDexterity] / 2 + HeroBook::get().cls(players[std::min<int>(e.owner, kWild)].heroSetup.cls).armor + heroBonus(e, hbArmor);
		if (has(e, stStoneskin)) a += 10;
		if (has(e, stDefenseLore)) a += 10;
		if (has(e, stIceArmor)) a += 5;
	}
	return std::max(0, a);
}

int World::damageOf(const Ent &e) const
{
	if (e.kind == Kind::Building) return std::max(1, (build(e).damage + e.morph[3] + (e.guests.empty() ? 0 : crewOf(e).damage)) * (e.tough ? 3 : 2) / 2);
	int d = unit(e).damage + e.level / 2 + bonusOf(*this, e, kStDamage);
	if (e.hero) d = 10 + e.attr[kStrength] + e.level / 2 + bonusOf(*this, e, kStDamage) + heroBonus(e, hbDamage) + heroSkill(e, skMightyBlow) + (has(e, stIceFloe) ? 10 : 0);
	int mul = std::max(1, bonusOf(*this, e, kStMulDamage));
	d += e.morph[3];
	if (has(e, stFear)) d /= 2;
	if (e.illusion) d /= 2;
	return std::max(1, d * mul);
}

int World::rangeOf(const Ent &e) const
{
	if (e.kind == Kind::Building) return build(e).range + (e.owner < kNeutral ? players[e.owner].common[kStRange] : 0) + (e.guests.empty() || !build(e).range ? 0 : crewOf(e).range);
	int r = unit(e).range;
	if (r && has(e, stAwe)) return 0;
	if (r) r += bonusOf(*this, e, kStRange);
	if (has(e, stFirebreath)) r = std::max(r, 5);
	if (has(e, stIceFloe)) r = std::max(r, 6);
	return r;
}

int World::viewOf(const Ent &e) const
{
	int v = e.kind == Kind::Building ? build(e).view : std::max(6, unit(e).view);
	if (e.owner < kNeutral) v += players[e.owner].common[kStView] + players[e.owner].gear[hbView] + players[e.owner].sight;
	if (e.kind == Kind::Building && !e.built) v = 4;
	if (night()) v -= 2;
	return std::clamp(std::max(v, rangeOf(e) + 1), 4, 24);
}

int World::resistOf(const Ent &e) const
{
	if (e.kind == Kind::Building) return 20;
	int r = unit(e).resist + e.level / 2 + bonusOf(*this, e, kStResist) + skillValue(e.owner, skWarding);
	if (e.hero) r += e.attr[kDexterity] + heroBonus(e, hbResist) + (has(e, stElementalLore) ? 10 : 0) + (has(e, stResistMagic) ? 10 : 0);
	return r;
}

int World::typeOf(const Ent &e) const
{
	if (e.kind != Kind::Building) return has(e, stFirebreath) ? 3 : has(e, stIceFloe) ? 1 : unit(e).damageType;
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
	if (e.hero) t = std::max(8, t * (100 - std::clamp(2 * e.attr[kDexterity] - 10, 0, 60)) / 100);
	if (int fast = heroBonus(e, hbAttackSpeed)) t = std::max(8, t * 10 / std::max(5, 10 + fast));
	return t;
}

bool World::canAttack(const Ent &a, const Ent &b) const
{
	if (a.id == b.id || b.hidden || b.hp <= 0 || isFlag(b)) return false;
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
	crit = false;
	if (a.hero) {
		const int sharp = heroBonus(a, hbCrit) + heroSkill(a, skWeaponmaster);
		best += sharp / 2, good += sharp;
		dmg += grudge(*this, a, t);
		if (t.kind == Kind::Unit && !t.hero && !unit(t).titan && rng.chance(std::min(50, heroSkill(a, skAssassin) + heroBonus(a, hbAssassin)))) {
			crit = true;
			return std::max<int>(1, t.hp);
		}
	}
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
	if (t.hero) armor += heroSkill(t, skInvulnerable) * (type == 0 || type >= 5) + (type == 0 ? heroSkill(t, skArmorer) : type == 5 ? heroSkill(t, skThickHide) : type == 6 ? heroSkill(t, skScales) : 0);
	if (a.hero) armor = std::max(0, armor - heroSkill(a, skIgnoreArmor));
	if ((ab & kIgnoreArmor) || (quad && type == 0)) armor = 0;
	if (far && t.kind == Kind::Unit) {
		if (has(t, stResistMissile)) return 1;
		if (unit(t).abilities & kResistMissile) dmg = std::max(1, dmg / 2);
	}
	dmg = soak(t, dmg, type);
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
	e.until[stInvisible] = 0; // quem ataca aparece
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
		hit(e.id, e.owner, *t, dmg, type, crit, ab, true);
		return;
	}
	Shot s;
	s.from = e.id, s.to = t->id, s.owner = e.owner;
	s.art = e.kind == Kind::Unit ? unit(e).projectile : build(e).projectile;
	if (e.kind == Kind::Unit && has(e, stFirebreath)) s.art = "EMF0";
	else if (e.kind == Kind::Unit && has(e, stIceFloe)) s.art = "EMIF", ab |= kSplash;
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
		if (Ent *t = get(done.to); t && !t->hidden) hit(done.from, done.owner, *t, done.damage, done.type, done.crit, done.abilities, true);
	}
}

void World::hit(EntId from, int owner, Ent &t, int damage, int type, bool crit, u32 ab, bool struck)
{
	events.push_back({ crit ? Ev::Crit : Ev::Hit, t.id, t.x, t.y, codeOf(t), owner, type });
	const i16 cx = t.cx, cy = t.cy;
	const EntId hitId = t.id;
	Ent *a = get(from);
	if (t.kind == Kind::Unit && a && a->kind == Kind::Unit) {
		int power = 8 + a->level + (ab & kDisease ? skillValue(owner, skContamination) : 0);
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
		if (has(*a, stVenom) && !has(t, stPoison)) applyStatus(t, stPoison, power + 6, 60);
		if ((ab & kVampirism) || has(*a, stVampire)) a->hp = std::min(a->maxHp, a->hp + damage / 2);
		else if (int v = heroBonus(*a, hbVampire)) a->hp = std::min(a->maxHp, a->hp + damage * std::min(v, 8) / 10);
		if (a->hero) a->hp = std::min(a->maxHp, a->hp + heroSkill(*a, skVampirism));
		if (has(*a, stMindLeech) && !t.hero && t.xp > 0) t.xp--, gainXp(*a, 1);
	}
	hurt(from, owner, t, damage);
	if (struck) itemMagic(from);
	if (ab & kSplash) {
		for (int i : std::vector<int>(alive)) {
			Ent &o = ents[size_t(i)];
			if (o.id == hitId || o.kind != Kind::Unit || o.hidden || !hostile(owner, o.owner)) continue;
			if (std::max(std::abs(o.cx - cx), std::abs(o.cy - cy)) <= 1) hurt(from, owner, o, std::max(1, damage / 2));
		}
	}
}

/// Os itens que soltam uma magia de vez em quando, a cada golpe do herói.
void World::itemMagic(EntId hero)
{
	Ent *h = get(hero);
	if (!h || !h->hero || h->hidden || h->owner >= kNeutral || has(*h, stBroken)) return;
	for (const ItemCast &c : loot().total(players[h->owner].heroSetup.pack.worn).casts)
		if (rng.chance(c.chance)) {
			const int n = choices(c.spell);
			aim(*h, c.spell, c.grade, n ? rng.range(0, n - 1) : 0);
			return;
		}
}

void World::hurt(EntId from, int owner, Ent &t, int amount)
{
	if (t.hp <= 0 || t.kind == Kind::None || isFlag(t)) return;
	if (owner < kNeutral && players[size_t(owner)].cheats.oneHit) amount = std::max(amount, t.hp);
	if (t.owner < kNeutral && players[t.owner].cheats.god) amount = 0;
	t.hp -= amount;
	if (t.hp <= 0 && t.hero && has(t, stLifeWard)) t.hp = std::max(1, t.maxHp / 4), t.until[stLifeWard] = 0, emit(Ev::Struck, &t, t.owner, {}, spLifeWard);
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
	if (isFlag(t)) return; // a bandeira não se destrói
	t.hp = 0;
	int value = 3;
	if (t.illusion) value = 0;
	else if (t.kind == Kind::Unit) value = t.hero ? std::max(5, int(t.level)) : unit(t).xpValue;
	else if (build(t).damage) value++;
	if (Ent *a = get(from); a && a->kind == Kind::Unit && hostile(a->owner, t.owner)) {
		int extra = a->owner < kNeutral ? bonusOf(*this, *a, kStKillXp) : 0;
		if (a->hero) {
			const int drained = heroSkill(*a, skLeech) + (has(*a, stManaLeech) ? 6 : 0);
			a->mana = std::min(a->maxMana, a->mana + drained);
		}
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
	if (t.illusion) return endMagic(t);
	emit(Ev::Death, &t, t.owner, codeOf(t), t.dir);
	if (t.kind == Kind::Unit && !t.hero && !unit(t).mechanical && !unit(t).titan) {
		if (bones.size() >= kMostBones) bones.erase(bones.begin());
		bones.push_back({ codeOf(t), t.owner, t.cx, t.cy, t.xp, now + secs(180) });
	}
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
			e.points = u8(std::min(250, e.points + 1));
			if (e.owner < kNeutral) players[e.owner].heroSetup.skillPoints++;
			up = true;
		}
	} else
		while (e.level < 20 && e.xp >= levelXp(e.level + 1)) e.level++, up = true;
	if (!up) return;
	refresh(e, false);
	emit(Ev::LevelUp, &e, e.owner, codeOf(e), e.level);
	if (e.hero && e.owner < kNeutral) {
		players[e.owner].heroSetup.level = e.level;
		if (players[e.owner].ctl == Ctl::Ai) growHero(e.owner);
		dress(e.owner);
	}
}

void World::refresh(Ent &e, bool heal)
{
	i32 max = e.kind == Kind::Building ? build(e).life : unit(e).life + unit(e).life * e.level / 20;
	if (e.kind == Kind::Building && e.owner < kNeutral) max += max * players[e.owner].common[kStBuildLife] / 100 + skillValue(e.owner, skEngineer);
	if (e.hero) {
		const HeroKind &k = HeroBook::get().cls(e.owner < kNeutral ? players[e.owner].heroSetup.cls : -1);
		max = k.life + k.lifeUp * (e.level - 1) + 3 * e.attr[kStrength] + heroSkill(e, skConstitution) + heroBonus(e, hbLife);
	} else if (e.kind == Kind::Unit && e.owner < kNeutral) {
		if (const int rune = runeOf(unit(e))) max += max * skillValue(e.owner, rune) / 100;
	}
	max = std::max(1, max + 5 * e.morph[2]);
	if (e.tough) max = max * 3 / 2;
	if (heal) e.hp = max;
	else if (e.maxHp > 0 && max != e.maxHp) e.hp = std::max<i32>(1, i32(i64(e.hp) * max / e.maxHp));
	e.maxHp = max;
	e.hp = std::min(e.hp, max);
}

void World::setHeroStats(Ent &e)
{
	refresh(e, false);
	e.maxMana = std::max(0, 3 * e.attr[kIntelligence] + HeroBook::get().cls(e.owner < kNeutral ? players[e.owner].heroSetup.cls : -1).mana + heroSkill(e, skLore) + heroBonus(e, hbMana));
	e.mana = std::min(e.mana, e.maxMana);
}

void World::applyStatus(Ent &t, Status s, int power, int seconds)
{
	if (t.kind != Kind::Unit || t.hidden) return;
	if (t.owner < kNeutral && players[t.owner].cheats.god) return;
	if (t.owner < kNeutral && ((s == stPoison && players[t.owner].gear[hbNoPoison]) || (s == stDisease && players[t.owner].gear[hbNoDisease]))) return;
	if ((s == stPoison || s == stDisease) && has(t, stImmune)) return;
	if ((s == stAwe || s == stFear || s == stTerror || s == stChaos) && has(t, stWard)) return;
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
	const bool rot = has(e, stRot);
	if (has(e, stPoison) && (rot || e.hp > e.maxHp / 8)) hurt(0, kNeutral, e, rot ? 3 : 1);
	if (e.hp > 0 && has(e, stBurning)) hurt(0, kNeutral, e, soak(e, 2, 3));
	if (e.hp <= 0 || e.kind == Kind::None) return;
	int regen = e.owner < kNeutral ? players[e.owner].common[kStRegen] : 0;
	if (e.hp < e.maxHp && !has(e, stDisease) && !has(e, stPoison) && now - e.hurtAt > secs(8)) {
		int every = e.hero ? 1 : 4;
		if ((now / kTicksPerSecond) % every == 0) e.hp = std::min(e.maxHp, e.hp + (1 + e.maxHp / 200 + regen) * (100 + heroBonus(e, hbLifeRegen) + heroSkill(e, skRegeneration)) / 100);
	}
	if (e.hidden && e.hp < e.maxHp) e.hp = std::min(e.maxHp, e.hp + 2);
	if (!e.hero || e.owner >= kNeutral) return;
	if (players[e.owner].cheats.mana) e.mana = e.maxMana;
	else if (now >= manaStill && e.mana < e.maxMana) {
		// No original, um ponto a cada 20 s / (2 + INT / 10); aqui, no dobro da pressa. A fração fica em bank.
		e.bank += (2 + e.attr[kIntelligence] / 10) * (100 + heroBonus(e, hbManaRegen) + heroSkill(e, skEnergy)) * (has(e, stEnervate) ? 2 : 1);
		e.mana = std::min(e.maxMana, e.mana + e.bank / 1000), e.bank %= 1000;
	}
	// Quando acabam, os itens voltam a valer o que valiam.
	bool over = false;
	for (Status s : { stBroken, stSpellforge })
		if (e.until[s] && e.until[s] <= now) e.until[s] = 0, over = true;
	if (over) dress(e.owner);
}
