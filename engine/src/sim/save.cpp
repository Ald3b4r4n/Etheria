// Partida salva: o estado inteiro da simulação, campo a campo, com número de versão.
#include "sim/world.h"

namespace {
constexpr u32 kMagic = 0x53485445; // "ETHS"
// Ainda se leem a 1 (0.9.x, sem os campos da campanha), a 2 (0.10.x, sem o intervalo dos gatilhos), a 3 (até a 0.12, com seis magias)
// a 4 (0.13.x, sem inventário, missões, atitudes e opções da partida), a 5 (0.14.x, sem classes, habilidades e as magias de hoje)
// e a 6 (até a 0.17, com os baús que se abriam sozinhos).
constexpr u32 kVersion = 7;

struct Writer {
	Bytes &out;
	u32 version = kVersion;
	bool ok = true;
	template <class T> void raw(const T &v)
	{
		static_assert(std::is_trivially_copyable_v<T>);
		const u8 *p = reinterpret_cast<const u8 *>(&v);
		out.insert(out.end(), p, p + sizeof(T));
	}
	template <class T> void operator()(T &v) { raw(v); }
	template <class T> void operator()(std::vector<T> &v)
	{
		raw(u32(v.size()));
		if constexpr (std::is_same_v<T, bool>) {
			for (bool b : v) raw(u8(b));
		} else if constexpr (std::is_trivially_copyable_v<T>) {
			const u8 *p = reinterpret_cast<const u8 *>(v.data());
			out.insert(out.end(), p, p + v.size() * sizeof(T));
		} else
			for (T &e : v) visit(*this, e);
	}
	void operator()(std::string &s)
	{
		raw(u32(s.size()));
		out.insert(out.end(), s.begin(), s.end());
	}
};

struct Reader {
	const Bytes &in;
	u32 version = kVersion;
	size_t at = 0;
	bool ok = true;
	template <class T> void operator()(T &v)
	{
		static_assert(std::is_trivially_copyable_v<T>);
		if (at + sizeof(T) > in.size()) {
			ok = false;
			return;
		}
		memcpy(&v, &in[at], sizeof(T));
		at += sizeof(T);
	}
	template <class T> void operator()(std::vector<T> &v)
	{
		u32 n = 0;
		(*this)(n);
		if (!ok || n > in.size()) {
			ok = false;
			return;
		}
		v.clear();
		v.resize(n);
		if constexpr (std::is_same_v<T, bool>) {
			for (u32 i = 0; i < n && ok; i++) {
				u8 b = 0;
				(*this)(b);
				v[i] = b != 0;
			}
		} else if constexpr (std::is_trivially_copyable_v<T>) {
			if (at + size_t(n) * sizeof(T) > in.size()) {
				ok = false;
				return;
			}
			if (n) memcpy(v.data(), &in[at], size_t(n) * sizeof(T));
			at += size_t(n) * sizeof(T);
		} else
			for (u32 i = 0; i < n && ok; i++) visit(*this, v[i]);
	}
	void operator()(std::string &s)
	{
		u32 n = 0;
		(*this)(n);
		if (!ok || at + n > in.size()) {
			ok = false;
			return;
		}
		s.assign(reinterpret_cast<const char *>(in.data()) + at, n);
		at += n;
	}
};

template <class A> void visit(A &a, Ent &e)
{
	a(e.id), a(e.kind), a(e.owner), a(e.race), a(e.def), a(e.x), a(e.y), a(e.px), a(e.py), a(e.cx), a(e.cy), a(e.dir), a(e.hp), a(e.maxHp);
	a(e.xp), a(e.level), a(e.kills), a(e.order), a(e.queue), a(e.path), a(e.moving), a(e.hidden), a(e.stuck), a(e.waitUntil), a(e.goalX), a(e.goalY);
	a(e.foe), a(e.nextAttack), a(e.strikeAt), a(e.strikeTarget), a(e.anim), a(e.animStart);
	if (a.version > 5) a(e.until);
	else {
		std::array<i32, kFirstStatuses> first {};
		a(first);
		std::copy(first.begin(), first.end(), e.until.begin());
	}
	a(e.inside), a(e.hurtBy), a(e.hurtAt), a(e.bornAt);
	a(e.progress), a(e.work), a(e.built), a(e.items), a(e.guests), a(e.rally), a(e.convert), a(e.convertBy), a(e.bank);
	if (a.version > 1) a(e.tag), a(e.title);
	a(e.hero), a(e.attr), a(e.points), a(e.mana), a(e.maxMana);
	if (a.version > 5) a(e.spellReady), a(e.morph), a(e.fades), a(e.illusion);
	else { // a espera de cada uma das magias antigas
		std::array<i32, 18> gone {};
		for (int i = 0; i < (a.version > 3 ? 18 : 6); i++) a(gone[size_t(i)]);
	}
	if (a.version > 4) a(e.mood), a(e.pace), a(e.loop), a(e.mend), a(e.tough), a(e.home), a(e.carry), a(e.rest), a(e.owed), a(e.goods);
}

struct OldChest { // até a 0.17: quantos itens fossem, e poções
	i16 cx = 0, cy = 0;
	std::vector<i16> items;
	std::array<u8, 2> potions {};
	EntId leftBy = 0;
};
template <class A> void visit(A &a, OldChest &c) { a(c.cx), a(c.cy), a(c.items), a(c.potions), a(c.leftBy); }

template <class A> void visit(A &a, Player &p)
{
	a(p.ctl), a(p.race), a(p.team), a(p.color), a(p.level), a(p.name), a(p.heroSetup.name), a(p.heroSetup.level), a(p.heroSetup.xp), a(p.heroSetup.attr), a(p.heroSetup.points);
	a(p.res), a(p.techs), a(p.hero), a(p.heroBack), a(p.startX), a(p.startY), a(p.armies), a(p.limit), a(p.keepLevel), a(p.defeated);
	const auto bonuses = [&](HeroBonuses &b) {
		if (a.version > 5) return a(b);
		std::array<i16, hbAssassin> first {};
		a(first);
		std::copy(first.begin(), first.end(), b.begin());
	};
	if (a.version > 1) bonuses(p.heroSetup.bonus), a(p.heroFell), a(p.asleep), a(p.mind);
	if (a.version > 5) a(p.heroSetup.race), a(p.heroSetup.cls), a(p.heroSetup.skills), a(p.heroSetup.skillPoints), a(p.heroSetup.gifts), a(p.heroSetup.omni), a(p.power), a(p.gem), a(p.lesson), a(p.boost), a(p.boon), a(p.sight);
	else if (a.version > 3) {
		u32 spells = 0;
		a(spells);
		p.heroSetup.omni = spells >> 31;
	}
	a(p.kills), a(p.lost), a(p.made), a(p.razed), a(p.built), a(p.gathered), a(p.cheats), a(p.ai), a(p.lastAlarm);
	if (a.version > 4) a(p.heroSetup.pack), bonuses(p.gear), a(p.quest.house), a(p.quest.index), a(p.quest.ends), a(p.quest.count), a(p.quest.leader), a(p.markup), a(p.quests);
	else p.gear = p.heroSetup.bonus; // os itens vinham somados às bênçãos
}

template <class A> void visit(A &a, MapTrigger &t)
{
	a(t.side), a(t.cond), a(t.amount), a(t.radius), a(t.arg), a(t.code), a(t.needs), a(t.repeat), a(t.x), a(t.y);
	if (a.version > 2) a(t.every);
	else t.every = 0; // World::refit completa
	for (MapEffect &e : t.effects) a(e.on), a(e.who), a(e.side), a(e.type), a(e.p1), a(e.p2), a(e.p3), a(e.code), a(e.text), a(e.x), a(e.y);
}

template <class A> void visit(A &a, std::string &s) { a(s); }

template <class A> void visit(A &a, Script &s)
{
	a(s.triggers), a(s.state), a(s.tally), a(s.flags), a(s.counter), a(s.clockEnd), a(s.clockFlag), a(s.rain), a(s.night), a(s.counterOn), a(s.goal), a(s.castles), a(s.fog), a(s.deadline);
	if (a.version > 4) a(s.options), a(s.weatherAt), a(s.picked), a(s.arrowX), a(s.arrowY);
	else s.options.quests = s.options.aiQuits = false;
}
} // namespace

void World::save(Bytes &out) const
{
	World &me = const_cast<World &>(*this);
	Writer a { out };
	u32 magic = kMagic, version = kVersion, units = u32(rules->units.size()), builds = u32(rules->builds.size()), techs = u32(rules->techs.size());
	a(magic), a(version), a(units), a(builds), a(techs);
	a(me.w), a(me.h), a(me.now), a(me.rng), a(me.winner), a(me.passiveAi);
	a(me.ents), a(me.alive), a(me.gen_), a(me.free_), a(me.shots);
	for (Player &p : me.players) ::visit(a, p);
	::visit(a, me.script), a(me.titles), a(me.chests), a(me.bones), a(me.manaStill);
	a(me.ground), a(me.building), a(me.onGround), a(me.onAir), a(me.visible), a(me.explored);
}

bool World::load(const Rules &r, const Bytes &in)
{
	Reader a { in };
	u32 magic = 0, units = 0, builds = 0, techs = 0;
	a(magic), a(a.version), a(units), a(builds), a(techs);
	if (!a.ok || magic != kMagic || a.version < 1 || a.version > kVersion || units != r.units.size() || builds != r.builds.size() || techs != r.techs.size()) return false;
	World n;
	n.rules = &r;
	a(n.w), a(n.h), a(n.now), a(n.rng), a(n.winner), a(n.passiveAi);
	n.ents.reserve(kMaxEnts);
	a(n.ents), a(n.alive), a(n.gen_), a(n.free_), a(n.shots);
	for (Player &p : n.players)
		if (a.version > 1 || &p != &n.players[kWild]) ::visit(a, p);
	n.players[kWild].defeated = true;
	if (a.version > 1) ::visit(a, n.script), a(n.titles);
	std::vector<OldChest> old;
	if (a.version > 6) a(n.chests);
	else if (a.version > 4) a(old);
	if (a.version > 5) a(n.bones), a(n.manaStill);
	for (const Chest &c : n.chests)
		if (!n.in(c.cx, c.cy)) return false;
	a(n.ground), a(n.building), a(n.onGround), a(n.onAir), a(n.visible), a(n.explored);
	size_t cells = size_t(n.w) * size_t(n.h);
	if (!a.ok || n.w <= 0 || n.h <= 0 || n.ents.size() > kMaxEnts || n.gen_.size() != n.ents.size() || n.script.state.size() != n.script.triggers.size()) return false;
	for (size_t s : { n.ground.size(), n.building.size(), n.onGround.size(), n.onAir.size(), n.visible.size(), n.explored.size() })
		if (s != cells) return false;
	for (int i : n.alive)
		if (i < 0 || size_t(i) >= n.ents.size()) return false;
	for (const Ent &e : n.ents) {
		if (e.kind == Kind::None) continue;
		size_t limit = e.kind == Kind::Unit ? r.units.size() : r.builds.size();
		if (e.def < 0 || size_t(e.def) >= limit || e.owner >= kOwners || !n.in(e.cx, e.cy)) return false;
	}
	for (const OldChest &c : old) n.dropChest(c.cx, c.cy, c.items.empty() ? std::vector<i16> { n.treasure(1, 2, 1) } : c.items);
	n.events.clear();
	n.started_ = true;
	*this = std::move(n);
	ents.reserve(kMaxEnts);
	for (int i = 0; i < kMaxPlayers; i++)
		if (players[size_t(i)].techs.size() == r.techs.size()) rebuildBonus(i);
	if (a.version < 6) promote();
	return true;
}

bool World::sound() const
{
	const int cells = w * h, kinds = int(races().size());
	const auto fine = [](const Order &o) { return o.act <= Act::Visit && (o.act != Act::Cast || o.arg < kSpells); };
	for (const Ent &e : ents) {
		if (e.kind == Kind::None) continue;
		if (e.kind > Kind::Building || e.race < -1 || e.race >= kinds || e.convertBy >= kOwners || e.anim >= kAnims || e.level < 0 || e.mood >= Mood::kCount || !fine(e.order) || !fine(e.rally)) return false;
		if (e.x < 0 || e.y < 0 || e.x >= w * kCellW << 8 || e.y >= h * kCellH << 8 || (e.dir > 7 && e.dir != kTurned)) return false;
		for (const Order &o : e.queue)
			if (!fine(o)) return false;
		for (u32 c : e.path)
			if (int(c) >= cells || int(c) < 0) return false;
		for (const QueueItem &q : e.items)
			if (q.kind > kItemResearch || q.total < 1) return false;
	}
	for (const Player &p : players) {
		const HeroSetup &s = p.heroSetup;
		if (p.ctl > Ctl::Ai || p.race < 0 || p.race >= kinds || p.color < 0 || p.color > 7 || s.race < -1 || s.race >= kinds || s.cls < -1 || s.cls >= int(HeroBook::get().ids.size()) || p.boon > kSchools) return false;
		if (p.ctl != Ctl::Closed && p.techs.size() != rules->techs.size()) return false;
		for (const auto *list : { &s.skills, &s.gifts })
			for (const SkillSlot &k : *list)
				if (k.skill >= kSkills) return false;
	}
	for (const Shot &s : shots)
		if (s.owner >= kOwners) return false;
	for (const Bones &b : bones)
		if (b.owner >= kOwners || !in(b.cx, b.cy)) return false;
	return script.goal <= Goal::Flags && manaStill >= 0;
}

/// Partida de antes das classes: o herói recebe a que combina com o atributo mais alto dele, com o nível que já tinha.
void World::promote()
{
	static const char *const by[kAttrs] = { "warrior", "ranger", "archmage", "bard" };
	const HeroBook &book = HeroBook::get();
	for (Ent &e : ents) {
		if (e.order.act == Act::Cast) e.order = {}, e.order.x = e.cx, e.order.y = e.cy;
		std::erase_if(e.queue, [](const Order &o) { return o.act == Act::Cast; });
	}
	for (int i = 0; i < kMaxPlayers; i++) {
		Player &p = players[size_t(i)];
		Ent *h = get(p.hero);
		HeroSetup &s = p.heroSetup;
		if (p.ctl == Ctl::Closed || (!h && !p.heroBack)) continue;
		const auto &was = h ? h->attr : s.attr;
		const size_t top = size_t(std::max_element(was.begin(), was.end()) - was.begin());
		s.race = p.race;
		s.cls = int(std::find(book.ids.begin(), book.ids.end(), by[top]) - book.ids.begin());
		if (h) s.level = h->level;
		const char blood = races()[size_t(p.race)].letter;
		s.attr = book.attributes(blood, s.cls), s.skills = book.skillsOf(blood, s.cls);
		s.points = s.skillPoints = s.level;
		if (h) h->attr = s.attr, h->points = u8(std::clamp(s.points, 0, 250)), h->race = i8(p.race);
		if (p.ctl == Ctl::Ai) growHero(i);
		dress(i);
		if (h) h->hp = std::max(1, h->hp), h->mana = h->maxMana;
	}
}

u32 World::checksum() const
{
	u32 c = 2166136261u;
	auto add = [&](u32 v) { c = (c ^ v) * 16777619u; };
	add(u32(now)), add(rng.s);
	for (int i : alive) {
		const Ent &e = ents[size_t(i)];
		add(e.id), add(u32(e.x)), add(u32(e.y)), add(u32(e.hp)), add(u32(e.order.act)), add(u32(e.progress)), add(u32(e.xp)), add(e.owner);
	}
	for (const Player &p : players)
		for (i32 r : p.res) add(u32(r));
	for (const Chest &x : chests) {
		add(u32(x.cx)), add(u32(x.cy));
		for (i16 id : x.items) add(u32(id));
	}
	add(script.flags), add(u32(script.counter));
	return c;
}
