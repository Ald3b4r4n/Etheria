// Gatilhos dos cenários e condições de vitória (docs/REGRAS.md).
#include "sim/world.h"

namespace {
constexpr int kSideWild = kNoSide; // nas condições, qualquer lado
constexpr i32 kForever = 0x3FFFFFFF;
constexpr int kMostTroops = 60, kMostHands = 6; // até onde um lado cresce com o que os gatilhos dão
} // namespace
using namespace trig;

void World::count(int player, int what, u32 key)
{
	if (script.triggers.empty()) return;
	for (Script::Tally &t : script.tally)
		if (t.player == player && t.what == what && t.key == key) {
			t.n++;
			return;
		}
	script.tally.push_back({ u8(player), u8(what), 0, key, 1 });
}

int World::tally(int side, int what, u32 key) const
{
	int n = 0;
	for (const Script::Tally &t : script.tally)
		if (t.what == what && (!key || t.key == key) && (side < 0 || side >= kSideWild || t.player == side)) n += t.n;
	return n;
}

/// A condição está de pé agora? `doer` recebe o lado que a cumpriu.
bool World::holds(MapTrigger &t, Script::State &s, int &doer)
{
	const bool any = t.side < 0 || t.side >= kSideWild;
	const int need = std::max<int>(1, t.amount);
	doer = any ? 0 : t.side;
	auto counted = [&](int what, u32 key) { return tally(t.side, what, key) - s.next >= need; };
	const u32 code = t.arg == -1 ? 0 : t.code.v;
	switch (t.cond) {
	case cTime: return now >= s.next;
	case cUnitAt: {
		std::array<int, kMaxPlayers> there {};
		for (int i : alive) {
			const Ent &e = ents[size_t(i)];
			if (e.kind != Kind::Unit || e.hidden || e.owner >= kNeutral || (!any && e.owner != t.side) || !near(e, t.x, t.y, t.radius)) continue;
			if (code && codeOf(e).v != code) continue;
			if (++there[e.owner] >= need) {
				doer = e.owner;
				return true;
			}
		}
		return false;
	}
	case cHeroAt:
		for (int i = 0; i < kMaxPlayers; i++) {
			if (!any && i != t.side) continue;
			const Ent *hero = get(players[size_t(i)].hero);
			if (hero && !hero->hidden && near(*hero, t.x, t.y, t.radius)) {
				doer = i;
				return true;
			}
		}
		return false;
	case cBuild:
	case cMake:
	case cKillUnit:
	case cRaze: return counted(t.cond, code);
	case cKillUnitOf:
	case cRazeOf: return counted(t.cond, u32(t.arg == kSideWild ? kWild : t.arg) + 1);
	case cSideOut: return t.arg >= 0 && t.arg < kMaxPlayers && players[size_t(t.arg)].ctl != Ctl::Closed && players[size_t(t.arg)].defeated;
	case cCounter: return script.counter >= t.amount;
	case cPickUnits:
	case cPickBuilding:
	case cDialog: { // o que a pessoa tem na tela agora
		int n = 0;
		for (const Script::Tally &p : script.picked)
			if (p.what == t.cond && (t.cond == cDialog ? p.n == t.arg : !code || p.key == code)) n += t.cond == cPickUnits ? p.n : need;
		return n >= need;
	}
	case cConverting:
	case cConverted: return counted(t.cond, code);
	case cHeroDead:
		for (int i = 0; i < kMaxPlayers; i++)
			if ((any || i == t.side) && players[size_t(i)].heroFell) {
				doer = i;
				return true;
			}
		return false;
	default: return false;
	}
}

void World::runScript()
{
	if (winner >= 0) return;
	if (script.clockEnd && now >= script.clockEnd) {
		script.clockEnd = 0;
		if (script.clockFlag >= 0) script.flags |= 1u << (script.clockFlag & 31);
	}
	for (size_t i = 0; i < script.triggers.size() && winner < 0; i++) {
		MapTrigger &t = script.triggers[i];
		Script::State &s = script.state[i];
		int doer = 0;
		if (s.over || now < s.rest || (script.flags & t.needs) != t.needs || !holds(t, s, doer)) continue;
		if (t.cond == cTime) s.next = now + secs(t.every);
		else if ((t.cond >= cBuild && t.cond <= cRazeOf) || t.cond == cConverting || t.cond == cConverted) s.next += std::max<int>(1, t.amount);
		else s.rest = now + secs(5); // quem fica parado no lugar não dispara a cada instante
		if (s.times < 0xFFFF) s.times++;
		if (t.repeat && s.times >= t.repeat) s.over = 1;
		for (size_t k = 0; k < t.effects.size(); k++)
			if (t.effects[k].on) apply(i, k, doer);
	}
}

void World::apply(size_t trigger, size_t effect, int doer)
{
	const MapEffect &e = script.triggers[trigger].effects[effect];
	const int arg = int(trigger * 4 + effect);
	auto aims = [&](int side) {
		switch (e.who) {
		case 1: return side == doer;
		case 2: return side != doer;
		case 3: return side == e.side;
		case 4: return side != e.side;
		default: return true;
		}
	};
	auto give = [&](Code c) -> Ent * {
		int side = e.who == 1 ? doer : e.side;
		if (side < 0 || side >= kSideWild) side = kWild;
		else if (players[size_t(side)].ctl == Ctl::Closed) return nullptr;
		if (rules->unit(c) < 0) c = Code("ALIX"); // código de sorteio: uma fera qualquer
		// Reforço sem fim não pode virar enxame: o lado para de receber enquanto não perder os que já tem.
		const auto worker = [&](const UnitDef &u) { return (u.abilities & kBuilder) != 0; };
		const bool hand = worker(rules->units[size_t(rules->unit(c))]);
		int crowd = 0;
		for (int i : alive)
			if (const Ent &t = ents[size_t(i)]; t.owner == side && t.kind == Kind::Unit && worker(unit(t)) == hand) crowd++;
		if (crowd >= (hand ? kMostHands : kMostTroops)) return nullptr;
		Ent *u = spawnUnit(c, side, std::clamp<int>(e.x, 0, w - 1), std::clamp<int>(e.y, 0, h - 1));
		if (u) emit(Ev::Summon, u, side, c);
		return u;
	};
	auto say = [&](Ev type, int what) {
		Event v { type };
		v.x = (e.x * kCellW + kCellW / 2) << 8, v.y = (e.y * kCellH + kCellH / 2) << 8;
		v.arg = what, v.player = doer;
		events.push_back(v);
	};
	switch (e.type) {
	case eDamage:
		for (int i : std::vector<int>(alive)) {
			Ent &t = ents[size_t(i)];
			if (t.kind == Kind::None || t.hidden || t.owner == kNeutral || !near(t, e.x, e.y, e.p2)) continue;
			if (t.owner < kNeutral ? aims(t.owner) : e.who == 0) hit(0, kNeutral, t, e.p1, std::clamp<int>(e.p3, 0, 6), false, 0);
		}
		break;
	case eFlag: script.flags |= 1u << (e.p1 & 31); break;
	case eWin:
		for (int i = 0; i < kMaxPlayers && winner < 0; i++)
			if (aims(i) && !players[size_t(i)].defeated) triumph(i);
		break;
	case eLose:
		for (int i = 0; i < kMaxPlayers; i++)
			if (aims(i) && !players[size_t(i)].defeated) defeat(i);
		break;
	case eUnits:
		for (int i = 0; i < std::clamp<int>(e.p1, 1, 40); i++) give(e.code);
		break;
	case eNamed:
		if (Ent *u = give(e.code); u && !e.text.empty()) titles.push_back(e.text), u->title = i16(titles.size());
		break;
	case eBlast: say(Ev::Blast, std::clamp<int>(e.p3, 0, 2) | (script.triggers[trigger].repeat == 1 ? 0 : 4)); break;
	case eSound: say(Ev::Sound, arg); break;
	case eScene:
	case eTell:
	case eTellFlag: // a marca só vale quando a pessoa fecha o texto (CmdType::Flag)
	case eTellPanel: say(Ev::Scene, arg); break;
	case eArrow: script.arrowX = e.x, script.arrowY = e.y; break;
	case eRain: script.rain = e.p1 <= 0 ? 0 : e.p1 >= 2 ? kForever : std::max(script.rain, now + secs(10)); break;
	case eDay: script.night = e.p3 ? 0 : e.p1 > 0 ? now + secs(e.p1) : kForever; break;
	case eReveal:
		for (int i = 0; i < kMaxPlayers; i++) {
			if (!aims(i)) continue;
			int r = std::max<int>(1, e.p1), ry = r * kCellW / kCellH;
			for (int y = std::max(0, e.y - ry); y <= std::min(h - 1, e.y + ry); y++)
				for (int x = std::max(0, e.x - r); x <= std::min(w - 1, e.x + r); x++) explored[at(x, y)] |= u16(1 << i);
		}
		break;
	case eClock: script.clockFlag = e.p1, script.clockEnd = now + secs(60 * std::max<int>(1, e.p2)); break;
	case eCounterOn: script.counterOn = e.p1 != 0; break;
	case eCounterSet: script.counter = e.p1; break;
	case eCounterAdd: script.counter += e.p1; break;
	default: break;
	}
}

/// O lado sai do jogo: o que é dele some e as minas voltam a ser de ninguém.
void World::defeat(int player)
{
	Player &p = players[size_t(player)];
	if (p.defeated) return;
	p.defeated = true;
	emit(Ev::Lose, nullptr, player);
	p.survivors = troopsOf(player, true);
	for (int k : std::vector<int>(alive)) {
		Ent &e = ents[size_t(k)];
		if (e.owner != player || e.kind == Kind::None) continue;
		if (e.kind == Kind::Building && (build(e).mine >= 0 || build(e).flag)) changeOwner(e, kNeutral);
		else kill(e, 0, kNeutral);
	}
	p.heroBack = 0;
}

/// As tropas do lado que estão vivas: só as do séquito, ou só as outras, das mais experientes para as novatas.
std::vector<Troop> World::troopsOf(int player, bool retinue) const
{
	std::vector<Troop> out;
	for (int i : alive) {
		const Ent &e = ents[size_t(i)];
		if (e.kind != Kind::Unit || e.owner != player || e.hero || e.fades || (e.tag > 0) != retinue || (!retinue && (unit(e).abilities & kBuilder))) continue;
		const std::string *name = titleOf(e);
		out.push_back({ codeOf(e), e.level, e.xp, e.tag, name ? *name : "" });
	}
	if (retinue) std::stable_sort(out.begin(), out.end(), [](const Troop &a, const Troop &b) { return a.tag < b.tag; });
	else std::stable_sort(out.begin(), out.end(), [](const Troop &a, const Troop &b) { return a.xp > b.xp; });
	return out;
}

std::pair<int, int> World::flagsOf(int player) const
{
	int own = 0, all = 0;
	for (int i : alive)
		if (const Ent &e = ents[size_t(i)]; isFlag(e)) all++, own += e.owner < kNeutral && allied(e.owner, player);
	return { own, all };
}

void World::triumph(int player)
{
	if (winner >= 0) return;
	winner = players[size_t(player)].team;
	for (int i = 0; i < kMaxPlayers; i++)
		if (!players[size_t(i)].defeated && allied(i, player)) emit(Ev::Win, nullptr, i);
}

void World::checkVictory()
{
	if (winner >= 0) return;
	std::array<bool, kMaxPlayers> house {}, keep {}, army {}, any {};
	for (int i : alive) {
		const Ent &e = ents[size_t(i)];
		if (e.owner >= kNeutral || e.fades || isFlag(e)) continue; // o que é de magia não segura ninguém no jogo, nem a bandeira
		any[e.owner] = true;
		if (e.kind == Kind::Unit) {
			army[e.owner] = true;
			continue;
		}
		const BuildDef &b = build(e);
		if (b.mine < 0 && !b.wall && !b.tower) house[e.owner] = true;
		if (b.keep) keep[e.owner] = true;
	}
	const Goal g = script.goal;
	const bool late = script.deadline && now >= script.deadline;
	if (options().aiQuits && script.triggers.empty() && now > secs(300)) {
		// A máquina sem saída se rende: sem herói, general, construtor ou prédio que treine alguém.
		std::array<int, kMaxPlayers> hope {}, men {};
		for (int i : alive) {
			const Ent &e = ents[size_t(i)];
			if (e.owner >= kNeutral) continue;
			if (e.kind == Kind::Unit) men[e.owner]++, hope[e.owner] += e.hero || unit(e).general || (unit(e).abilities & kBuilder);
			else if (e.built || !e.guests.empty())
				for (const ProductItem &m : menuOf(e)) hope[e.owner] += m.kind == kItemUnit;
		}
		for (int i = 0; i < kMaxPlayers; i++)
			if (Player &p = players[size_t(i)]; p.ctl == Ctl::Ai && !p.defeated && !p.asleep && !hope[size_t(i)] && men[size_t(i)] < 5) house[size_t(i)] = army[size_t(i)] = false;
	}
	bool someone = false;
	for (int i = 0; i < kMaxPlayers; i++) {
		Player &p = players[size_t(i)];
		if (p.defeated) continue;
		const size_t k = size_t(i);
		if (p.asleep) {
			p.asleep = !any[k];
			continue;
		}
		bool out = script.castles && g != Goal::Pitched ? !house[k] : !army[k] && !house[k];
		if (g == Goal::Assassins) out |= p.heroFell;
		if (late) out |= (g == Goal::Raze && !house[k]) || (g == Goal::KillArmies && !army[k]) || (g == Goal::Fortress && !keep[k]);
		if (!out) continue;
		someone = true;
		defeat(i);
	}
	if (g == Goal::King)
		for (int i = 0; i < kMaxPlayers; i++)
			if (!players[size_t(i)].defeated && players[size_t(i)].keepLevel >= std::min<int>(4, options().maxKeep)) return triumph(i);
	if (g == Goal::Merchants)
		for (int i = 0; i < kMaxPlayers; i++)
			if (!players[size_t(i)].defeated && goodsOf(i) >= options().target) return triumph(i);
	if (g == Goal::Flags && now > secs(5))
		for (int i = 0; i < kMaxPlayers; i++)
			if (const auto [own, all] = flagsOf(i); !players[size_t(i)].defeated && all && own == all) return triumph(i);
	if (late && (g == Goal::RazeFest || g == Goal::SlugFest)) {
		// Soma por time; empate estende o prazo.
		int best = -1, score = -1;
		bool tie = false;
		for (int i = 0; i < kMaxPlayers; i++) {
			if (players[size_t(i)].defeated) continue;
			int sum = 0;
			for (int k = 0; k < kMaxPlayers; k++)
				if (players[size_t(k)].ctl != Ctl::Closed && allied(i, k)) sum += g == Goal::RazeFest ? players[size_t(k)].razed : players[size_t(k)].kills;
			if (sum > score) score = sum, best = i, tie = false;
			else if (sum == score && !allied(i, best)) tie = true;
		}
		if (best >= 0 && !tie) return triumph(best);
		script.deadline = now + secs(300);
	}
	int first = -1, sides = 0;
	for (int i = 0; i < kMaxPlayers; i++) {
		const Player &p = players[size_t(i)];
		sides += p.ctl != Ctl::Closed;
		if (p.defeated) continue;
		if (first >= 0 && !allied(first, i)) return;
		if (first < 0) first = i;
	}
	if (first >= 0 && sides > 1 && (someone || now > secs(5))) triumph(first);
}
