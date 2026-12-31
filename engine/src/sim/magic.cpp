// As 130 magias dos heróis: quem sabe, quanto custam e o que fazem (docs/REGRAS.md). Todas saem em
// volta de quem conjura, até onde vai o raio de comando.
#include "sim/world.h"

namespace {
/// Quanto dura cada família de magia, em segundos, pelo nível.
enum Span : u8 { spMinutes, spMoment, spPortal, spStatue, spWall, spWay, spShort, spLong };
int lasting(Span s, int L)
{
	switch (s) {
	case spMinutes: return 60 * L;
	case spMoment: return 5 * L;
	case spPortal:
	case spWay: return 60 * (L + 1);
	case spStatue: return 120 * (L + 4);
	case spWall: return 600 * L;
	case spShort: return 30 * L;
	case spLong: return 120 * L;
	}
	return 60;
}
const char *const kKinds[kSchools] = {
	"HHBBHBAHBS", "SUBUSUUSCS", "SHCBSUASUS", "BCUCSSUSCB", "SSUSBUCSAS", "AUHBABBASA", "UUUSUUUCSB",
	"BUUUBAUBUS", "AUBUACUBUA", "UUUUUCUUAC", "BCSHBUASCS", "BBUUCUSBUC", "UUUUUUCUUA" };
const char *const kBeasts[] = { "ACSH", "ACGO", "ACPE", "ACCA", "ACCO" };
const char *const kElementals[] = { "AAEA", "AAEE", "AAEF", "AAEW" };
const char *const kChampions[] = { "AUXX", "AUMX", "AUGX", "AUAX" };
const char *const kDragons[] = { "AADR", "AADW", "AADB", "AADG" };
const char *const kSages[] = { "AHGW", "AHGR", "AHGB" };

/// A infantaria com que a Horda Espectral se parece.
Code phantomOf(char race)
{
	static const std::pair<char, const char *> all[] = { { 'U', "AUIX" }, { 'B', "ABIX" }, { 'M', "AMIX" }, { 'O', "AOIX" }, { 'E', "AEIX" }, { 'W', "AWIX" }, { 'K', "AKIX" }, { 'D', "ADSX" },
		{ 'F', "AFIX" }, { 'A', "AAIX" }, { 'V', "AVJX" }, { 'P', "AHIX" }, { 'G', "AGPC" }, { 'R', "ARJX" }, { 'L', "ALIX" }, { 'X', "AXKX" } };
	for (auto &[letter, code] : all)
		if (letter == race) return code;
	return "AHKX";
}
int worthOf(const UnitDef &u) { return u.cost[0] + u.cost[1] + u.cost[2] + u.cost[3]; }
} // namespace

// ---------------------------------------------------------------- o livro

char World::spellKind(int s) { return s >= 0 && s < kSpells ? kKinds[s / kSpellsPerSchool][s % kSpellsPerSchool] : 'U'; }

int World::choices(int s)
{
	return s == spWeather || s == spElementalism || s == spChampion || s == spTransmute || s == spMorphResources ? 4 : 0;
}

int World::schoolOf(const Ent &h, int school) const
{
	if (!h.hero || h.owner >= kNeutral) return 0;
	const Player &p = players[h.owner];
	return p.power[size_t(skSchools + school)] + (has(h, stIncrease) && p.boon == school ? p.boost : 0);
}

int World::spellLevel(const Ent &h, int s) const
{
	if (!h.hero || h.owner >= kNeutral || s < 0 || s >= kSpells) return 0;
	const int points = schoolOf(h, s / kSpellsPerSchool);
	const int level = std::min(kMaxGrade, points / 10 + (points % 10 > s % kSpellsPerSchool));
	return players[h.owner].heroSetup.omni ? std::max(3, level) : level;
}

int World::spellChance(const Ent &h, int, int grade) const
{
	if (h.owner >= kNeutral) return 0;
	const Player &p = players[h.owner];
	if (p.heroSetup.omni) return 100;
	return std::clamp((2 - grade) * 50 + 3 * h.attr[kIntelligence] + heroSkill(h, skRitual) + heroBonus(h, hbSpell) + p.gem + (has(h, stConcentration) ? 20 : 0), 0, 100);
}

int World::spellGrade(const Ent &h, int s) const
{
	int g = spellLevel(h, s);
	while (g > 1 && spellChance(h, s, g) < 50) g--;
	return g;
}

int World::manaCost(const Ent &h, int s) const
{
	const int cut = std::min(75, heroBonus(h, hbThrift) + (has(h, stManaFlow) ? 25 : 0));
	return std::max(1, HeroBook::get().mana[size_t(s)] * (100 - std::max(-50, cut)) / 100);
}

int World::spellRadius(const Ent &h) const
{
	return commandRadius(h) * (100 + std::clamp(heroBonus(h, hbSpellRange), 0, 100) + (has(h, stCommand) ? 25 : 0)) / 100;
}

void World::castSpell(Ent &h, const Order &o)
{
	const int s = o.arg, grade = spellGrade(h, s);
	if (!grade) return;
	Player &p = players[h.owner];
	const bool endless = p.cheats.mana;
	const int price = manaCost(h, s), chance = spellChance(h, s, grade);
	if (h.spellReady > now || (h.mana < price && !endless)) return;
	if (!endless) h.mana -= price;
	// Uma espera só para todas: cresce com o mana, com a posição na escola e com o nível.
	h.spellReady = now + (endless ? secs(1) : 10 * (std::max(5, price) * (s % kSpellsPerSchool + 1) + (5 * grade + 50) * 2) * kTicksPerSecond / 1000);
	p.gem = 0;
	setAnim(h, unit(h).anims[kSpell].present ? kSpell : kFight, true);
	if (!rng.chance(chance)) return emit(Ev::Fizzle, &h, h.owner, {}, s);
	aim(h, s, grade, o.x);
}

void World::aim(Ent &h, int s, int grade, int choice)
{
	const int n = choices(s);
	emit(Ev::Cast, &h, h.owner, {}, s);
	if (const char k = spellKind(s); (k == 'A' || k == 'C') && has(h, stInvisible)) h.until[stInvisible] = 0;
	work(h, s, std::clamp(grade, 1, kMaxGrade), n ? std::clamp(choice, 0, n - 1) : 0);
}

// ---------------------------------------------------------------- ferramentas das magias

/// O que era de magia se desfaz, sem morte nem experiência.
void World::endMagic(Ent &e)
{
	emit(Ev::Vanish, &e, e.owner, codeOf(e));
	if (e.kind == Kind::Building) {
		blockBase(e, false);
		const auto guests = e.guests;
		e.guests.clear();
		for (EntId g : guests)
			if (Ent *u = get(g)) placeOut(*u, e);
	}
	remove(e);
}

/// A tropa vira outra, no mesmo lugar e do mesmo dono.
bool World::reshape(Ent &e, Code into)
{
	const int def = rules->unit(into);
	if (def < 0 || e.kind != Kind::Unit || e.hidden || e.hero) return false;
	int x = e.cx, y = e.cy;
	const i16 was = e.def;
	occupy(e, false);
	e.def = i16(def), e.hidden = true;
	const bool room = nearestFree(e, x, y, 12);
	if (!room) e.def = was, x = e.cx, y = e.cy;
	e.hidden = false;
	if (x != e.cx || y != e.cy) {
		e.cx = i16(x), e.cy = i16(y);
		e.x = e.px = (x * kCellW + kCellW / 2) << 8, e.y = e.py = (y * kCellH + kCellH / 2) << 8;
		e.moving = false;
	}
	occupy(e, true);
	if (!room) return false;
	e.path.clear(), e.foe = 0, e.strikeAt = 0, e.stuck = 0;
	e.anim = kStand, e.animStart = now;
	refresh(e, false);
	return true;
}

bool World::teleport(Ent &e, int x, int y)
{
	occupy(e, false);
	e.hidden = true;
	const bool ok = nearestFree(e, x, y, 40);
	if (ok) e.cx = i16(x), e.cy = i16(y);
	e.hidden = false;
	e.x = e.px = (e.cx * kCellW + kCellW / 2) << 8, e.y = e.py = (e.cy * kCellH + kCellH / 2) << 8;
	e.moving = false;
	occupy(e, true);
	e.queue.clear(), e.foe = 0, e.strikeAt = 0;
	stopMoving(e);
	e.order = {};
	e.order.x = e.cx, e.order.y = e.cy;
	return ok;
}

Ent *World::conjure(Code c, int player, int cx, int cy, int seconds)
{
	const int def = rules->build(c);
	if (def < 0) return nullptr;
	const BuildDef &b = rules->builds[size_t(def)];
	int best = 1 << 30, bx = 0, by = 0;
	for (int y = -9; y <= 9; y++)
		for (int x = -9; x <= 9; x++)
			if (const int d = x * x + y * y; d < best && std::max(std::abs(x), std::abs(y)) > 1 && fits(c, cx + x, cy + y - b.h / 2, player)) best = d, bx = cx + x, by = cy + y - b.h / 2;
	if (best == 1 << 30) return nullptr;
	Ent *e = spawnBuilding(c, player, bx, by, true);
	if (e) e->fades = now + secs(seconds), emit(Ev::Summon, e, player, c);
	return e;
}

// ---------------------------------------------------------------- os efeitos

void World::work(Ent &h, int s, int L, int choice)
{
	const EntId me = h.id;
	const int owner = h.owner, cx = h.cx, cy = h.cy, radius = spellRadius(h);
	Player &p = players[size_t(owner)];
	const bool strong = has(h, stEmpower), twice = has(h, stExtend);
	const auto big = [&](int v) { return strong ? v * 3 / 2 : v; };
	const auto span = [&](Span k) { return secs(lasting(k, L) * (twice ? 2 : 1)); };

	// Quem está no raio agora: amigos, inimigos e prédios.
	std::vector<EntId> friends, foes, walls;
	for (int i : alive) {
		const Ent &t = ents[size_t(i)];
		if (t.hidden || t.id == me) continue;
		int x0, y0, x1, y1;
		base(t, x0, y0, x1, y1);
		const int dx = std::max({ x0 - cx, cx - x1, 0 }), dy = std::max({ y0 - cy, cy - y1, 0 });
		if (dx * dx + dy * dy > radius * radius) continue;
		if (t.kind == Kind::Building) walls.push_back(t.id);
		else if (allied(t.owner, owner)) friends.push_back(t.id);
		else if (hostile(t.owner, owner)) foes.push_back(t.id);
	}
	const auto each = [&](const std::vector<EntId> &who, auto &&what) {
		for (EntId id : who)
			if (Ent *t = get(id); t && !t->hidden) what(*t);
	};
	const auto near = [&](const Ent &t, int r) { return std::max(std::abs(t.cx - cx), std::abs(t.cy - cy)) <= r; };
	const auto mark = [&](const Ent &t) { emit(Ev::Struck, &t, owner, {}, s); };
	const auto mend = [&](Ent &t, int life) { // quem se cura também perde o veneno e a doença
		t.hp = std::min(t.maxHp, t.hp + big(life) + heroSkill(h, skElcor));
		t.until[stPoison] = t.until[stDisease] = t.until[stRot] = 0;
		mark(t);
	};
	const auto bless = [&](Status st, Span k) { h.until[st] = now + span(k); };
	const auto lend = [&](Status st, Span k, auto &&who) {
		each(friends, [&](Ent &t) {
			if (t.kind == Kind::Unit && who(t)) t.until[st] = now + span(k), mark(t);
		});
	};
	const auto anyone = [](const Ent &) { return true; };
	const auto wound = [&](Ent &t, int damage, int type) {
		mark(t);
		// A resistência segura parte da magia.
		hit(me, owner, t, soak(t, std::max(1, big(damage) * 100 / (100 + 3 * std::max(0, resistOf(t)))), type), type, false, 0);
	};
	const auto strikeAll = [&](int damage, int type, int reach = 99) {
		each(foes, [&](Ent &t) {
			if (near(t, reach)) wound(t, damage, type);
		});
	};
	const int will = 8 + 2 * L + h.attr[kIntelligence]; // contra a resistência de quem sofre
	const auto curse = [&](Status st, int ticks) {
		each(foes, [&](Ent &t) {
			applyStatus(t, st, will, ticks / kTicksPerSecond);
			if (has(t, st)) mark(t);
		});
	};
	/// Os de nível alto podem resistir a virar outra coisa.
	const auto yields = [&](const Ent &t) { return !t.hero && !unit(t).titan && rng.chance(std::clamp(70 + 15 * L - 6 * t.level - 2 * resistOf(t), 5, 95)); };
	const auto purge = [&](Ent &t, bool curses) {
		bool any = false;
		for (int k = 0; k < kStatuses; k++)
			if (isCurse(k) == curses && t.until[size_t(k)] > now) t.until[size_t(k)] = 0, any = true;
		if (t.hero && any && t.owner < kNeutral) dress(t.owner);
		return any;
	};
	const auto summon = [&](Code c, int n, int xpPerLevel, bool phantom = false, Span k = spLong) {
		int bonus = (L - 1) * xpPerLevel;
		const int def = rules->unit(c);
		if (def < 0) return;
		// O círculo e o portal por perto fortalecem quem chega.
		each(walls, [&](Ent &b) {
			const Code house = build(b).code;
			if (b.owner == owner && (house == Code("BMCP") || (house == Code("BMBP") && c[1] == 'U'))) bonus += 20;
		});
		for (int i = 0; i < n; i++) {
			int side = owner;
			bool tainted = false;
			for (int o = 0; o < kMaxPlayers && !phantom; o++) {
				const Ent *rival = get(players[size_t(o)].hero);
				if (!rival || !hostile(o, owner)) continue;
				if (has(*rival, stCorruption) && rng.chance(40)) side = o; // Corrupção: o recém-chegado muda de lado
				tainted |= has(*rival, stPoisonGate);
			}
			Ent *u = spawnUnit(c, side, cx, cy);
			if (!u) return;
			season(*u, bonus);
			if (phantom) u->illusion = true, u->fades = now + span(k);
			if (tainted) u->until[stPoison] = now + secs(120);
			emit(Ev::Summon, u, side, c);
		}
	};
	const auto item = [&] {
		const int id = loot().roll(rng, std::min(L, 3), std::clamp(L, 1, 4));
		if (!id) return;
		if (take(owner, id, true)) emit(Ev::Found, &h, owner, {}, id);
		else dropChest(cx, cy, { i16(id) });
	};
	const auto convertRes = [&](int rate) { // o que mais sobra vira o que se escolheu
		int from = choice == 0 ? 1 : 0;
		for (int r = 0; r < kResCount; r++)
			if (r != choice && p.res[size_t(r)] > p.res[size_t(from)]) from = r;
		const int n = std::min(300, p.res[size_t(from)]);
		p.res[size_t(from)] -= n, p.res[size_t(choice)] += n * std::clamp(rate, 10, 100) / 100;
	};
	const auto fence = [&](Code c) { // um pedaço de muro atravessado na frente do herói
		const int def = rules->build(c);
		if (def < 0) return;
		const BuildDef &b = rules->builds[size_t(def)];
		const int f = h.dir & 7, r = (h.dir + 2) & 7, n = 3 + 2 * L;
		for (int i = 0; i < n; i++) {
			const int side = (i + 1) / 2 * (i % 2 ? 1 : -1);
			const int x = cx + kDirX[f] * 3 + kDirX[r] * side * b.w, y = cy + kDirY[f] * 3 + kDirY[r] * side * b.h - b.h / 2;
			if (!fits(c, x, y, owner)) continue;
			if (Ent *w0 = spawnBuilding(c, owner, x, y, true)) w0->fades = now + span(spWall), emit(Ev::Summon, w0, owner, c);
		}
	};
	const auto morph = [&](int what, const std::vector<EntId> &who, bool towers) {
		each(who, [&](Ent &t) {
			if (towers ? t.owner != owner || !build(t).tower : t.owner != owner || t.hero) return;
			for (int k = 0; k < 4; k++)
				if (k == what || (towers && k != 1)) t.morph[size_t(k)] = i8(rng.range(-3 * L, 3 * L));
			refresh(t, false);
			mark(t);
		});
	};
	const auto guardian = [&](Span) { conjure(L >= 3 ? "BWGI" : L == 2 ? "BWGS" : "BWGC", owner, cx, cy, lasting(spStatue, L) * (twice ? 2 : 1)); };
	const auto portal = [&](Code c) { conjure(c, owner, cx, cy, lasting(spPortal, L) * (twice ? 2 : 1)); };

	switch (s) {
	// Cura
	case spHealSelf: mend(h, 50 * L); break;
	case spCure:
		mend(h, 10 * L);
		each(friends, [&](Ent &t) { mend(t, 10 * L); });
		break;
	case spBlessing: bless(stBlessing, spMinutes); break;
	case spWhiteWard:
		each(friends, [&](Ent &t) { t.until[stAwe] = t.until[stFear] = t.until[stTerror] = t.until[stChaos] = 0; });
		bless(stWard, spMinutes);
		lend(stWard, spMinutes, anyone);
		break;
	case spHealGroup:
	case spMajorHealing:
		mend(h, (s == spHealGroup ? 50 : 100) * L);
		each(friends, [&](Ent &t) { mend(t, (s == spHealGroup ? 50 : 100) * L); });
		break;
	case spInvigorate: lend(stSwift, spMinutes, anyone); break;
	case spPurify:
		each(foes, [&](Ent &t) {
			if (unit(t).align == 'E') wound(t, 20 * L + 30, 4);
		});
		script.night = script.rain = 0;
		break;
	case spLifeWard: bless(stLifeWard, spLong); break;
	case spResurrection: {
		// O mais valioso dos seus que caíram por perto.
		int best = -1, at0 = -1;
		for (size_t i = 0; i < bones.size(); i++)
			if (const Bones &b = bones[i]; b.owner == owner && std::max(std::abs(b.cx - cx), std::abs(b.cy - cy)) <= radius && rules->unit(b.code) >= 0)
				if (const int v = worthOf(rules->units[size_t(rules->unit(b.code))]) + b.xp; v > best) best = v, at0 = int(i);
		if (at0 < 0) break;
		const Bones b = bones[size_t(at0)];
		bones.erase(bones.begin() + at0);
		if (Ent *u = spawnUnit(b.code, owner, b.cx, b.cy)) season(*u, std::max(0, b.xp - u->xp)), emit(Ev::Summon, u, owner, b.code);
		break;
	}
	// Invocação
	case spQuasit: summon("AVBX", L, 5); break;
	case spCircle: portal("BMCP"); break;
	case spPhantomSteed: lend(stEthereal, spMinutes, [&](const Ent &t) { return unit(t).cavalry; }); break;
	case spBlink: {
		const int reach = 8 + 2 * L;
		for (int i = 0; i < 20; i++) {
			const int x = std::clamp(cx + rng.range(-reach, reach), 1, w - 2), y = std::clamp(cy + rng.range(-reach, reach), 1, World::h - 2);
			if (std::max(std::abs(x - cx), std::abs(y - cy)) < 4 || !passable(0, x, y) || !sameRegion(0, cx, cy, x, y)) continue;
			teleport(h, x, y);
			mark(h);
			break;
		}
		break;
	}
	case spImp: summon("AAIM", 1, 20); break;
	case spEyeOfOros:
		for (int i = 0; i <= L; i++)
			if (Ent *u = spawnUnit("AAEY", owner, cx, cy)) u->fades = now + span(spShort), emit(Ev::Summon, u, owner, codeOf(*u));
		break;
	case spHomePortal:
		teleport(h, p.startX, p.startY);
		mark(h);
		break;
	case spSoulharvest: summon("AVIX", L, 5); break;
	case spBanish:
	case spExpel:
		each(foes, [&](Ent &t) {
			const Code c = unit(t).code;
			const bool outsider = (unit(t).race >= 0 && races()[size_t(unit(t).race)].letter == 'V') || c == Code("AAAR") || std::any_of(std::begin(kElementals), std::end(kElementals), [&](const char *k) { return c == Code(k); });
			if (outsider && yields(t)) mark(t), kill(t, me, owner);
		});
		break;
	case spDaemongate: summon("AADE", 1, 50); break;
	// Natureza
	case spSprite: summon("AASP", 1, 20); break;
	case spGemberry:
		mend(h, 25 * L);
		each(friends, [&](Ent &t) {
			if (rng.chance(50)) mend(t, 25 * L);
		});
		break;
	case spEntangle:
	case spFreeze: curse(stSlow, span(spShort)); break;
	case spShillelagh: bless(stShillelagh, spMinutes); break;
	case spUnicorn: summon("AEDX", 1, 20); break;
	case spThorns: fence("BWBR"); break;
	case spCallLightning: strikeAll((5 * L + 10) * 4, 2); break;
	case spTreant: summon("AWJX", 1, 20); break;
	case spWeather:
		script.night = choice >= 2 ? now + secs(300) : 0;
		script.rain = choice & 1 ? now + secs(300) : 0;
		break;
	case spElementalism: summon(kElementals[choice], 1, 50); break;
	// Ilusão
	case spShadowform: bless(stEthereal, spMinutes); break;
	case spScare: curse(stFear, secs(45)); break;
	case spDarkness: script.night = night() ? 0 : now + secs(300); break;
	case spAwe: curse(stAwe, secs(30)); break;
	case spHorde: summon(phantomOf(races()[size_t(p.race)].letter), 2 * L + 4, 5, true); break;
	case spDragonfear:
		summon(kDragons[rng.range(0, 3)], 1, 5, true);
		curse(stTerror, secs(6));
		break;
	case spInvisibility: bless(stInvisible, spMinutes); break;
	case spCallShadow: summon("AUXX", 1, 20); break;
	case spMutate:
		each(foes, [&](Ent &t) {
			if (yields(t) && !unit(t).mechanical && reshape(t, kBeasts[rng.range(0, 4)])) mark(t);
		});
		break;
	case spTransform: {
		Ent *who = nullptr;
		each(friends, [&](Ent &t) {
			if (t.owner == owner && t.kind == Kind::Unit && !t.hero && !unit(t).titan && !t.fades && unit(t).damage > 0 && !(unit(t).abilities & kBuilder))
				if (!who || distance(h, t) < distance(h, *who)) who = &t;
		});
		if (!who) break;
		std::vector<Code> can;
		const int now0 = worthOf(unit(*who)), most = std::max(now0 * 2, now0 + 100) + 150 * (L - 1);
		for (int k : rules->troopsOf(p.race))
			if (const UnitDef &u = rules->units[size_t(k)]; !u.titan && !u.mechanical && !u.dragon && u.damage > 0 && !(u.abilities & kBuilder) && worthOf(u) > now0 && worthOf(u) <= most) can.push_back(u.code);
		if (can.empty() || !reshape(*who, can[size_t(rng.range(0, int(can.size()) - 1))])) gainXp(*who, big(10 * L));
		mark(*who);
		break;
	}
	// Necromancia
	case spSkeleton: summon("AUIX", L + 1, 5); break;
	case spZombie: summon("AUBX", L, 5); break;
	case spBlackPortal: portal("BMBP"); break;
	case spWight: summon("AUJX", 1, 20); break;
	case spVampirism: lend(stVampire, spMinutes, anyone); break;
	case spDarkstorm: script.night = script.rain = now + secs(300); break;
	case spStripFlesh:
		each(foes, [&](Ent &t) {
			const UnitDef &u = unit(t);
			if (u.infantry && !u.mechanical && !(u.race >= 0 && races()[size_t(u.race)].letter == 'U') && yields(t) && reshape(t, "AUIX")) mark(t);
		});
		break;
	case spCallDead: {
		int risen = 0;
		for (size_t i = 0; i < bones.size() && risen < 24;) {
			const Bones b = bones[i];
			if (std::max(std::abs(b.cx - cx), std::abs(b.cy - cy)) > radius) {
				i++;
				continue;
			}
			bones.erase(bones.begin() + long(i));
			if (Ent *u = spawnUnit("AUIX", owner, b.cx, b.cy)) season(*u, 20 * (L - 1)), emit(Ev::Summon, u, owner, codeOf(*u)), risen++;
		}
		break;
	}
	case spBoneRing:
	case spRingOfIce: strikeAll((5 * L + 5) * 5, 1, 4); break;
	case spChampion: summon(kChampions[choice], 1, 20); break;
	// Piromancia
	case spHandOfFlame: strikeAll((5 * L + 5) * 2, 3); break;
	case spSoulFlame:
		each(friends, [&](Ent &t) {
			if (t.owner == owner && !t.hero) gainXp(t, big(5 * L + 5)), mark(t);
		});
		break;
	case spCauterize:
		mend(h, 25 * L);
		each(friends, [&](Ent &t) { mend(t, 25 * L); });
		break;
	case spResistFire:
		bless(stResistFire, spMinutes);
		lend(stResistFire, spMinutes, anyone);
		break;
	case spRingOfFire: strikeAll((5 * L + 5) * 5, 3, 4); break;
	case spFirebreath: lend(stFirebreath, spMinutes, [&](const Ent &t) { return unit(t).damage > 0; }); break;
	case spBerserker:
		lend(stFury, spLong, [&](const Ent &t) { return unit(t).damage > 0; });
		each(friends, [&](Ent &t) { t.until[stBurning] = now + secs(5); });
		break;
	case spPillar: {
		// Um só inimigo: o que o herói enfrenta ou, sem ele, o mais forte do raio.
		Ent *who = get(h.foe ? h.foe : h.strikeTarget);
		if (who && (who->kind != Kind::Unit || !hostile(who->owner, owner) || distance(h, *who) > radius)) who = nullptr;
		if (!who)
			each(foes, [&](Ent &t) {
				if (!who || t.hp > who->hp) who = &t;
			});
		if (who) wound(*who, 40 * L + 60, 3);
		break;
	}
	case spFireElemental: summon("AAEF", 1, 50); break;
	case spArmageddon:
		strikeAll((5 * L + 5) * 10, 3);
		each(walls, [&](Ent &t) {
			if (hostile(t.owner, owner)) mark(t), hit(me, owner, t, big((5 * L + 5) * 10), 3, false, 0);
		});
		break;
	// Alquimia
	case spCreateItem:
	case spRuneItem: item(); break;
	case spTransmute: convertRes((5 * L + 20) * 2); break;
	case spMorphResources: convertRes((5 * L + 20) * 2 + rng.range(-10, 10)); break;
	case spCharm: bless(stCharm, spMinutes); break;
	case spStoneGolem: summon("AAIX", 1, 20); break;
	case spBrew: {
		u8 &n = p.heroSetup.pack.potions[kHealing];
		n = u8(std::min(99, n + L));
		emit(Ev::Found, &h, owner, {}, -1 - kHealing);
		break;
	}
	case spAcquire:
		each(walls, [&](Ent &t) {
			if (build(t).mine >= 0 && convertible(owner, t)) converted(t, owner);
		});
		break;
	case spGuardian:
	case spRuneGuardian: guardian(spStatue); break;
	case spDisjunction:
		each(foes, [&](Ent &t) {
			if (t.hero && t.owner < kNeutral) t.until[stBroken] = now + span(spShort), dress(t.owner), mark(t);
		});
		break;
	case spBronzeGolem: summon("AAGX", 1, 20); break;
	case spSpellforge:
		bless(stSpellforge, spMinutes);
		dress(owner);
		break;
	// Runas
	case spStoneskin: bless(stStoneskin, spMinutes); break;
	case spGem: p.gem = i16(big((5 * L + 5) * 2)); break;
	case spDig: bless(stDig, spLong); break;
	case spEarthpower:
		each(walls, [&](Ent &t) {
			if (t.built && allied(t.owner, owner)) t.hp = std::min(t.maxHp, t.hp + big(200 * L)), mark(t);
		});
		break;
	case spResistMagic: bless(stResistMagic, spMinutes); break;
	case spDoomstones: strikeAll(20 * L + 10, 5); break;
	case spResistMissile: bless(stResistMissile, spMinutes); break;
	case spStonecall: summon("AAEE", 1, 50); break;
	// Gelo
	case spHandOfIce: strikeAll((5 * L + 5) * 2, 1); break;
	case spStorm:
		script.rain = now + secs(120 * L + 60);
		if (L > 1) strikeAll(10 * L, 2);
		break;
	case spIceArmor: bless(stIceArmor, spMinutes); break;
	case spCalm:
		purge(h, true);
		each(friends, [&](Ent &t) {
			if (purge(t, true)) mark(t);
		});
		break;
	case spWallOfIce: fence("BWIC"); break;
	case spIceFloe: bless(stIceFloe, spShort); break;
	case spFreezeMagic: manaStill = now + span(spMinutes); break;
	case spIceStorm: strikeAll((5 * L + 5) * 10, 1); break;
	// Caos
	case spMorphCombat: morph(0, friends, false); break;
	case spMorphSpeed: morph(1, friends, false); break;
	case spMorphHealth: morph(2, friends, false); break;
	case spMorphDamage: morph(3, friends, false); break;
	case spMorphTower: morph(-1, walls, true); break;
	case spDrainMana:
		each(foes, [&](Ent &t) {
			if (t.hero) h.mana = std::min(h.maxMana, h.mana + t.mana), t.mana = 0, mark(t);
		});
		break;
	case spIncrease:
		p.boon = u8(rng.range(0, kSchools - 1)), p.boost = i16(3 * L);
		bless(stIncrease, spMinutes);
		break;
	case spWildfire: strikeAll(50 * L, 2); break;
	case spChaosPlague:
		each(foes, [&](Ent &t) {
			if (t.hero || unit(t).titan) return;
			t.hp = std::max(1, std::min(t.hp, t.hp * (53 - 3 * L) / 100));
			t.hurtBy = me, t.hurtAt = now;
			applyStatus(t, stDisease, will + 10, 60);
			mark(t);
		});
		break;
	// Veneno
	case spImmunity:
		bless(stImmune, spLong);
		h.until[stPoison] = h.until[stDisease] = h.until[stRot] = 0;
		break;
	case spPoisonCloud: curse(stPoison, secs(60)); break;
	case spWasp: summon("AAWA", L, 5); break;
	case spAntidote:
		h.until[stPoison] = h.until[stDisease] = h.until[stRot] = 0;
		each(friends, [&](Ent &t) { t.until[stPoison] = t.until[stDisease] = t.until[stRot] = 0, mark(t); });
		break;
	case spVenomTouch:
		bless(stVenom, spMinutes);
		lend(stVenom, spMinutes, [&](const Ent &t) { return unit(t).damage > 0; });
		break;
	case spPoisonGate: bless(stPoisonGate, spMinutes); break;
	case spSprayPoison:
		strikeAll((5 * L + 15) * 2, 0);
		curse(stPoison, secs(30));
		break;
	case spNaga: summon("ALGX", 1, 20); break;
	case spRot:
		each(foes, [&](Ent &t) {
			if (!yields(t)) return;
			t.until[stRot] = now + secs(60);
			applyStatus(t, stPoison, will + 10, 60), applyStatus(t, stDisease, will + 10, 60);
			mark(t);
		});
		break;
	case spKargoth: summon("AKLX", 8, 20), summon("AKKX", 8, 20); break;
	// Adivinhação
	case spElementalLore: bless(stElementalLore, spMinutes); break;
	case spDefenseLore: bless(stDefenseLore, spMinutes); break;
	case spSeeInvisible: bless(stTrueSee, spLong); break;
	case spTelepathy:
		p.lesson = i16(big(10 * L));
		bless(stTelepathy, spMinutes);
		break;
	case spComprehension: bless(stStudy, spMinutes); break;
	case spSage: summon(kSages[rng.range(0, 2)], 1, 20); break;
	case spMindLeech: lend(stMindLeech, spMinutes, [&](const Ent &t) { return unit(t).damage > 0 && !unit(t).range; }); break;
	case spTrueSight: p.sight = u8(std::max<int>(p.sight, 2 * L)); break;
	case spPsychicBlast: curse(stStun, span(spMoment)); break;
	// Arcano
	case spConcentration: bless(stConcentration, spWay); break;
	case spCommand: bless(stCommand, spWay); break;
	case spEnervate: bless(stEnervate, spWay); break;
	case spExtend: bless(stExtend, spWay); break;
	case spManaFlow: bless(stManaFlow, spWay); break;
	case spCorruption: bless(stCorruption, spWay); break;
	case spDispel:
		each(foes, [&](Ent &t) {
			if (t.fades) return endMagic(t);
			if (purge(t, false)) mark(t);
		});
		each(walls, [&](Ent &t) {
			if (t.fades && hostile(t.owner, owner)) endMagic(t);
		});
		break;
	case spManaLeech: bless(stManaLeech, spWay); break;
	case spEmpower: bless(stEmpower, spWay); break;
	case spDestruction: {
		const int damage = std::max(1, h.hp - 1);
		each(friends, [&](Ent &t) { mark(t), hit(me, owner, t, damage, 3, false, 0); });
		each(foes, [&](Ent &t) { mark(t), hit(me, owner, t, damage, 3, false, 0); });
		each(walls, [&](Ent &t) { mark(t), hit(me, owner, t, damage, 3, false, 0); });
		break;
	}
	default: break;
	}
}
