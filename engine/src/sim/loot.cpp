// Itens, poções, baús, lojas, missões e covis (docs/REGRAS.md).
#include "sim/world.h"

namespace {
/// De que é feito cada covil: quem sai dele e quem manda.
struct Den {
	const char *lair, *pack[3], *boss;
};
constexpr Den kDens[] = {
	{ "BLGL", { "AMJX", "AMJX", "AMJX" }, "AMJX" }, // gnolls
	{ "BLBM", { "AUIX", "AUBX", "AUJX" }, "AUXX" }, // mortos-vivos
	{ "BLGH", { "AOSX", "AOBX", "AOSX" }, "AOKX" }, // goblins
	{ "BLHN", { "AAHA", "AAHA", "AAHA" }, "AAHA" }, // harpias
	{ "BSBS", { "AKKX", "AKLX", "AKOX" }, "AKOX" }, // aranhas e sacerdotisas
	{ "BSAL", { "AKJX", "AKJX", "AKJX" }, "AKJX" }, // assassinos
};
constexpr int kBrood = 6;      // bichos vivos por covil
constexpr int kLairReach = 45; // até onde as feras vão atrás de alguém, em células
constexpr size_t kMostChests = 200;

/// A letra do recurso (G, M, C ou S) na ordem de Res; -1 se não for uma delas.
int resOf(char c)
{
	const size_t at = std::string_view("GMCS").find(c);
	return at == std::string_view::npos ? -1 : int(at);
}
const Den &denOf(Code c)
{
	for (const Den &d : kDens)
		if (c == Code(d.lair)) return d;
	return kDens[0];
}
/// O mesmo prédio, ou um nível maior da mesma cadeia.
bool sameHouse(Code want, Code got)
{
	return want == got || ((want.v & 0xFFFFFF) == (got.v & 0xFFFFFF) && isdigit(u8(want[3])) && isdigit(u8(got[3])) && got[3] >= want[3]);
}
} // namespace

// ---------------------------------------------------------------- inventário

void World::dress(int i)
{
	Player &p = players[size_t(i)];
	Ent *h = get(p.hero);
	const Powers worn = loot().total(p.heroSetup.pack.worn);
	const int times = h && has(*h, stBroken) ? 0 : h && has(*h, stSpellforge) ? 2 : 1; // Disjunção cala os itens, Forja Mágica dobra
	for (size_t k = 0; k < p.gear.size(); k++) p.gear[k] = i16(std::clamp(worn.bonus[k] * times + p.heroSetup.bonus[k], -500, 500));
	const auto before = p.power;
	p.power.fill(0);
	for (const SkillSlot &s : p.heroSetup.skills)
		if (s.skill) p.power[s.skill] = i16(p.power[s.skill] + s.points);
	for (const SkillSlot &s : p.heroSetup.gifts)
		if (s.skill) p.power[s.skill] = i16(p.power[s.skill] + s.points);
	for (const SkillSlot &s : worn.skills) p.power[s.skill] = i16(std::min(kMaxSkill, p.power[s.skill] + s.points * times));
	if (h) setHeroStats(*h);
	// As habilidades que dão vida às construções e às tropas valem na hora.
	bool wide = p.power[skEngineer] != before[skEngineer];
	for (int k = skLifeRune; k <= skArcaneRune; k++) wide |= p.power[size_t(k)] != before[size_t(k)];
	for (size_t k = 0; wide && k < alive.size(); k++)
		if (Ent &e = ents[size_t(alive[k])]; e.owner == i && !e.hero && (e.kind == Kind::Unit || e.built)) refresh(e, false);
}

/// Completa o que a partida não disse do herói: raça, classe, atributos e habilidades.
void World::prepareHero(int i, bool fights)
{
	Player &p = players[size_t(i)];
	HeroSetup &s = p.heroSetup;
	const HeroBook &book = HeroBook::get();
	if (!fights) s.skills = {}, s.pack.worn.fill(0), s.bonus = {};
	else {
		if (s.race < 0 || size_t(s.race) >= races().size()) s.race = p.race;
		const char blood = races()[size_t(s.race)].letter;
		const bool ai = p.ctl == Ctl::Ai;
		if (s.cls < 0 && ai) s.cls = callingOf(blood);
		if (std::all_of(s.attr.begin(), s.attr.end(), [](u8 v) { return !v; })) {
			s.attr = book.attributes(blood, s.cls);
			if (ai) s.points = s.level;
		}
		if (!s.skills[0].skill) {
			s.skills = book.skillsOf(blood, s.cls);
			if (ai) s.skillPoints = s.level;
		}
		if (ai) growHero(i);
		s.pack.potions[kEnergy] = u8(std::min(99, s.pack.potions[kEnergy] + book.valueOf(skPotionmaster, pointsIn(s.skills, skPotionmaster))));
	}
	dress(i);
}

/// Uma classe que combina com a raça, para o herói da máquina.
int World::callingOf(char race)
{
	static const std::pair<char, std::array<const char *, 4>> all[] = { { 'H', { "paladin", "warrior", "priest", "merchant" } }, { 'D', { "runemaster", "tinker", "warrior", "dragonslayer" } },
		{ 'U', { "necromancer", "deathknight", "lichelord", "warrior" } }, { 'B', { "chieftain", "warrior", "ranger", "shaman" } }, { 'M', { "chieftain", "warrior", "shaman", "dragonslayer" } },
		{ 'O', { "chieftain", "warrior", "shaman", "assassin" } }, { 'E', { "healer", "archmage", "icemage", "bard" } }, { 'W', { "druid", "ranger", "bard", "healer" } },
		{ 'K', { "summoner", "assassin", "archmage", "thief" } }, { 'F', { "illusionist", "bard", "druid", "archmage" } }, { 'A', { "alchemist", "tinker", "pyromancer", "warrior" } },
		{ 'V', { "pyromancer", "summoner", "warrior", "deathknight" } }, { 'P', { "warrior", "merchant", "sage", "archmage" } }, { 'L', { "sage", "ranger", "elementalist", "warrior" } },
		{ 'R', { "assassin", "defiler", "ranger", "necromancer" } }, { 'G', { "defiler", "lichelord", "necromancer", "archmage" } }, { 'X', { "daemonslayer", "ranger", "paladin", "priest" } } };
	const std::vector<std::string> &ids = HeroBook::get().ids;
	const int n = rng.range(0, 3);
	for (auto &[letter, names] : all)
		if (letter == race) return int(std::find(ids.begin(), ids.end(), names[size_t(n)]) - ids.begin());
	return rng.range(0, int(ids.size()) - 1);
}

/// Luta quem tem força; conjura quem tem escola de magia. A máquina concentra os pontos em poucas coisas.
void World::growHero(int i)
{
	Player &p = players[size_t(i)];
	HeroSetup &s = p.heroSetup;
	Ent *h = get(p.hero);
	auto &attr = h ? h->attr : s.attr;
	const int level = h ? h->level : s.level;
	int left = h ? h->points : s.points;
	const bool mage = std::any_of(s.skills.begin(), s.skills.begin() + 3, [](const SkillSlot &k) { return k.skill >= skSchools && k.skill < skSchools + kSchools; });
	for (; left > 0; left--) {
		const int roll = rng.range(1, 100), a = roll <= 50 ? (mage ? kIntelligence : kStrength) : roll <= 70 ? kDexterity : roll <= 90 ? kCharisma : (mage ? kStrength : kIntelligence);
		attr[size_t(a)] = u8(std::min(99, attr[size_t(a)] + 1));
	}
	if (h) h->points = 0;
	else s.points = 0;
	for (; s.skillPoints > 0; s.skillPoints--) {
		SkillSlot *best = nullptr;
		int score = -1;
		for (SkillSlot &k : s.skills) {
			if (!k.skill || k.opens > level || k.points >= kMaxSkill) continue;
			const bool school = k.skill >= skSchools && k.skill < skSchools + kSchools;
			const int mine = rng.range(0, 40) + (school ? (k.points < 20 ? 40 : 10) : k.points < 5 ? 25 : 5);
			if (mine > score) score = mine, best = &k;
		}
		if (!best) break;
		best->points++;
	}
}

bool World::advance(int player, int slot)
{
	Player &p = players[size_t(player)];
	const Ent *h = get(p.hero);
	if (slot < 0 || slot >= kHeroSkills || p.heroSetup.skillPoints <= 0) return false;
	SkillSlot &k = p.heroSetup.skills[size_t(slot)];
	if (!k.skill || k.points >= kMaxSkill || k.opens > (h ? h->level : p.heroSetup.level)) return false;
	k.points++, p.heroSetup.skillPoints--;
	dress(player);
	return true;
}

bool World::take(int player, int id, bool wear)
{
	const ItemDef *d = loot().item(id);
	if (!d) return false;
	Pack &k = players[size_t(player)].heroSetup.pack;
	const int at = Loot::placeOf(*d), room = Loot::roomOf(at);
	for (int i = 0; wear && i < room; i++)
		if (i16 &slot = k.worn[size_t(at + i)]; !loot().item(slot)) {
			slot = i16(id);
			dress(player);
			return true;
		}
	for (i16 &b : k.bag)
		if (!b) {
			b = i16(id);
			return true;
		}
	return false;
}

/// Cada baú leva quatro coisas; o que passa disso vai para outro, ao lado.
void World::dropChest(int cx, int cy, std::vector<i16> items)
{
	std::erase(items, i16(0));
	if (items.empty() || !in(cx, cy)) return;
	size_t n = 0;
	for (int r = 0; r < 12 && n < items.size(); r++)
		for (int y = -r; y <= r && n < items.size(); y++)
			for (int x = -r; x <= r && n < items.size(); x++) {
				const int px = cx + x, py = cy + y;
				// Fora da água e das paredes: um lugar em que um herói chegue.
				if (std::max(std::abs(x), std::abs(y)) != r || !in(px, py) || !passable(0, px, py)) continue;
				auto c = std::find_if(chests.begin(), chests.end(), [&](const Chest &o) { return o.cx == px && o.cy == py; });
				if (c == chests.end()) {
					if (chests.size() >= kMostChests) { // sai primeiro um que já esvaziaram
						const auto old = std::find_if(chests.begin(), chests.end(), [](const Chest &o) { return o.empty(); });
						chests.erase(old == chests.end() ? chests.begin() : old);
					}
					chests.push_back({ i16(px), i16(py) }), c = chests.end() - 1;
				}
				for (i16 &slot : c->items)
					if (!slot && n < items.size()) slot = items[n++];
				Event e { Ev::Chest };
				e.x = (px * kCellW + kCellW / 2) << 8, e.y = (py * kCellH + kCellH / 2) << 8;
				events.push_back(e);
			}
}

/// Um item do original: entre as duas qualidades pedidas ou, em [luck] de cada 200 vezes, um artefato ou peça de conjunto.
i16 World::treasure(int low, int high, int luck) { return i16(rng.range(1, 200) <= luck ? loot().roll(rng, 4, 5) : loot().roll(rng, low, high)); }

bool World::reaches(int player, const Chest &c) const
{
	const Ent *h = get(players[size_t(player)].hero);
	return h && !h->hidden && std::max(std::abs(c.cx - h->cx), std::abs(c.cy - h->cy)) <= 1;
}

bool World::fitsSlot(int item, int slot) const
{
	const ItemDef *d = loot().item(item);
	if (!d) return false;
	if (slot >= kSlotBag) return slot < kSlotBag + kBag || (slot >= kSlotChest && slot < kSlotChest + int(Chest().items.size()));
	const int at = Loot::placeOf(*d);
	return slot >= at && slot < at + Loot::roomOf(at);
}

/// O herói da máquina se serve sozinho do baú em que encosta: veste o que vale mais, deixando o antigo, e guarda o resto.
void World::pickUp(Ent &h)
{
	Pack &k = players[h.owner].heroSetup.pack;
	for (Chest &c : chests) {
		if (!reaches(h.owner, c)) continue;
		for (i16 &id : c.items) {
			const i16 got = id;
			const ItemDef *d = loot().item(id);
			if (!d) continue;
			const int at = Loot::placeOf(*d);
			i16 *to = nullptr;
			int least = d->value;
			for (int i = 0; i < Loot::roomOf(at); i++) {
				i16 &slot = k.worn[size_t(at + i)];
				const ItemDef *old = loot().item(slot);
				if (const int value = old ? old->value : -1; value < least) least = value, to = &slot;
			}
			if (to) std::swap(*to, id), dress(h.owner);
			if (id)
				if (const auto free = std::find(k.bag.begin(), k.bag.end(), i16(0)); free != k.bag.end()) std::swap(*free, id);
			if (id != got) emit(Ev::Found, &h, h.owner, {}, got);
		}
	}
}

int World::priceOf(int player, int id) const
{
	const ItemDef *d = loot().item(id);
	return d ? d->value * 4 * (100 + players[size_t(player)].markup) / 100 : 0;
}

int World::resaleOf(int id) const
{
	const ItemDef *d = loot().item(id);
	return d ? d->value * 2 : 0;
}

const Ent *World::shopOf(int player) const
{
	const Ent *h = get(players[size_t(player)].hero);
	if (!h || h->hidden) return nullptr;
	for (int i : alive)
		if (const Ent &e = ents[size_t(i)]; e.kind == Kind::Building && build(e).shop && distance(*h, e) <= 2) return &e;
	return nullptr;
}

void World::pack(const Cmd &c)
{
	Player &p = players[c.player];
	Pack &k = p.heroSetup.pack;
	Ent *h = get(p.hero);
	const auto bag = [&]() -> i16 * { return c.x >= 0 && c.x < kBag && k.bag[size_t(c.x)] ? &k.bag[size_t(c.x)] : nullptr; };
	Ent *shop = nullptr;
	if (const Ent *s = c.arg >= paBuy ? shopOf(c.player) : nullptr) shop = get(s->id);
	switch (c.arg) {
	case paWear: {
		i16 *b = bag();
		const ItemDef *d = b ? loot().item(*b) : nullptr;
		if (!d) return;
		const int at = Loot::placeOf(*d), room = Loot::roomOf(at);
		int to = at;
		for (int i = room - 1; i >= 0; i--)
			if (!loot().item(k.worn[size_t(at + i)])) to = at + i;
		if (c.y >= at && c.y < at + room) to = c.y;
		std::swap(*b, k.worn[size_t(to)]);
		dress(c.player);
		return;
	}
	case paTakeOff: {
		if (c.x < 0 || c.x >= kWorn || !k.worn[size_t(c.x)]) return;
		for (i16 &b : k.bag)
			if (!b) {
				std::swap(b, k.worn[size_t(c.x)]);
				dress(c.player);
				return;
			}
		emit(Ev::Bag, h, c.player);
		return;
	}
	case paDrop:
		if (i16 *b = bag(); b && h && !h->hidden) { // no baú ao lado ou, sem ele, num novo
			for (Chest &o : chests)
				if (reaches(c.player, o))
					for (i16 &slot : o.items)
						if (!slot) return std::swap(slot, *b);
			dropChest(h->cx, h->cy, { *b });
			*b = 0;
		}
		return;
	case paMove: {
		Chest *chest = nullptr;
		for (Chest &o : chests)
			if (o.cx == c.order.x && o.cy == c.order.y && reaches(c.player, o)) chest = &o;
		const auto slot = [&](int n) -> i16 * {
			if (n >= 0 && n < kWorn) return &k.worn[size_t(n)];
			if (n >= kSlotBag && n < kSlotBag + kBag) return &k.bag[size_t(n - kSlotBag)];
			return chest && n >= kSlotChest && n < kSlotChest + int(chest->items.size()) ? &chest->items[size_t(n - kSlotChest)] : nullptr;
		};
		i16 *from = slot(c.x), *to = slot(c.y);
		if (!from || !to || from == to || !fitsSlot(*from, c.y) || (*to && !fitsSlot(*to, c.x))) return;
		std::swap(*from, *to);
		dress(c.player);
		return;
	}
	case paDrink:
		if (c.x < 0 || c.x >= kPotions || !h || !k.potions[size_t(c.x)]) return;
		if (c.x == kHealing ? h->hp >= h->maxHp : h->mana >= h->maxMana) return;
		k.potions[size_t(c.x)]--;
		if (c.x == kHealing) h->hp = std::min(h->maxHp, h->hp + std::max(50, h->maxHp / 5));
		else h->mana = std::min(h->maxMana, h->mana + std::max(30, h->maxMana / 5));
		emit(Ev::Drink, h, c.player, {}, c.x);
		return;
	case paBuy: {
		if (!shop || c.x < 0 || size_t(c.x) >= shop->goods.size() || !shop->goods[size_t(c.x)]) return;
		i16 &good = shop->goods[size_t(c.x)];
		const int price = priceOf(c.player, good);
		if (p.res[kGold] < price && !p.cheats.freeCost) return emit(Ev::NoResources, h, c.player);
		if (!take(c.player, good, true)) return emit(Ev::Bag, h, c.player);
		if (!p.cheats.freeCost) p.res[kGold] -= price;
		emit(Ev::Found, h, c.player, {}, good);
		good = 0;
		return;
	}
	case paBuyPotion:
		if (!shop || c.x < 0 || c.x >= kPotions || k.potions[size_t(c.x)] >= 99) return;
		if (p.res[kGold] < potionPrice(c.player) && !p.cheats.freeCost) return emit(Ev::NoResources, h, c.player);
		if (!p.cheats.freeCost) p.res[kGold] -= potionPrice(c.player);
		k.potions[size_t(c.x)]++;
		emit(Ev::Found, h, c.player, {}, -1 - c.x);
		return;
	case paSell:
		if (i16 *b = bag(); b && shop) {
			p.res[kGold] += resaleOf(*b);
			for (i16 &g : shop->goods)
				if (!g) {
					g = *b;
					break;
				}
			*b = 0;
			emit(Ev::Ack, h, c.player);
		}
		return;
	default: return;
	}
}

// ---------------------------------------------------------------- missões

std::string World::hostOf(const Ent &house) const
{
	const QuestDef *q = offerOf(house);
	if (!q) return "";
	Rng r;
	r.seed(house.id * 2654435761u + u32(house.carry) * 977);
	return loot().name(q->names, r);
}

/// Só se oferece o que dá para cumprir nesta partida.
bool World::questFits(int me, const QuestDef &q) const
{
	const auto foe = [&](int side) { return side < kMaxPlayers && players[size_t(side)].ctl != Ctl::Closed && !players[size_t(side)].defeated && hostile(me, side); };
	const auto raises = [&](int side, Code house) {
		if (hasBuilding(side, house)) return true;
		for (const BuildOption &o : rules->options(players[size_t(side)].race))
			if (o.code == house || (o.code.v & 0xFFFFFF) == (house.v & 0xFFFFFF)) return true;
		return false;
	};
	bool any = false;
	for (int i = 0; i < kMaxPlayers; i++) any |= foe(i);
	switch (q.kind) {
	case QuestKind::Bring: return resOf(q.code[0]) >= 0 && q.amount <= std::max(stockLimit(me), 1000);
	case QuestKind::Kill:
	case QuestKind::Raze:
	case QuestKind::Convert: return any;
	case QuestKind::KillHero:
		for (int i = 0; i < kMaxPlayers; i++)
			if (foe(i) && (players[size_t(i)].hero || players[size_t(i)].heroBack)) return true;
		return false;
	case QuestKind::KillUnit: {
		const int def = rules->unit(q.code);
		int there = 0;
		for (int i : alive)
			if (const Ent &e = ents[size_t(i)]; e.kind == Kind::Unit && e.def == def && hostile(me, e.owner)) there++;
		if (def < 0 || there >= q.amount) return def >= 0;
		for (int i = 0; i < kMaxPlayers; i++)
			if (const auto &all = rules->troopsOf(players[size_t(i)].race); foe(i) && std::find(all.begin(), all.end(), def) != all.end()) return true;
		return false;
	}
	case QuestKind::RazeBuilding:
		for (int i = 0; i < kMaxPlayers; i++)
			if (foe(i) && raises(i, q.code)) return true;
		return false;
	case QuestKind::Own:
		if (raises(me, q.code)) return true;
		for (int i = 0; i < kMaxPlayers; i++)
			if (foe(i) && raises(i, q.code)) return true;
		return false;
	}
	return false;
}

bool World::questMet(int me, const QuestDef &q) const
{
	const Player &p = players[size_t(me)];
	if (q.kind != QuestKind::Bring) return p.quest.count >= q.amount;
	const int r = resOf(q.code[0]);
	return r >= 0 && p.res[size_t(r)] >= q.amount;
}

void World::visit(Ent &h, Ent &b)
{
	const int me = h.owner;
	const Player &p = players[size_t(me)];
	const auto news = [&](int what) { emit(Ev::Quest, &b, me, {}, what); };
	if (build(b).shop) return emit(Ev::Shop, &b, me);
	if (const QuestDef *q = questOf(me)) {
		if (p.quest.house != b.id) return news(qnBusy);
		if (!questMet(me, *q)) return news(qnWaiting);
		return reward(me, b);
	}
	if (!options().quests || now < b.rest) return news(qnClosed);
	if (const QuestDef *q = offerOf(b); !q || !questFits(me, *q)) {
		std::vector<i16> can;
		const auto &all = loot().quests;
		for (size_t i = 0; i < all.size(); i++)
			if (all[i].house == build(b).code && questFits(me, all[i])) can.push_back(i16(i + 1));
		b.carry = can.empty() ? 0 : can[size_t(rng.range(0, int(can.size()) - 1))];
	}
	news(b.carry ? qnOffer : qnClosed);
	if (const QuestDef *q = offerOf(b); q && p.ctl == Ctl::Ai) // a máquina só dá o que lhe sobra
		answer(me, b.id, q->kind == QuestKind::Bring ? questMet(me, *q) && p.res[size_t(resOf(q->code[0]))] >= q->amount + 250 : true);
}

void World::answer(int me, EntId house, bool yes)
{
	Player &p = players[size_t(me)];
	Ent *b = get(house);
	const Ent *h = get(p.hero);
	const QuestDef *q = b && b->kind == Kind::Building && build(*b).shrine ? offerOf(*b) : nullptr;
	if (!q || !h || h->hidden || questOf(me) || now < b->rest || distance(*h, *b) > 6) return;
	if (!yes) {
		b->rest = now + secs(q->rest), b->carry = 0;
		return emit(Ev::Quest, b, me, {}, qnRefused);
	}
	p.quest = { b->id, i16(b->carry - 1), now + secs(q->limit), 0, hostOf(*b) };
	b->carry = 0;
	emit(Ev::Quest, b, me, {}, qnTaken | (p.quest.index + 1) << 8);
	if (q->kind == QuestKind::Bring && questMet(me, *q)) reward(me, *b);
}

/// O santuário ensina: um ponto numa habilidade que o herói já pode aprender.
void World::learnSomething(int me)
{
	Player &p = players[size_t(me)];
	const Ent *h = get(p.hero);
	std::vector<SkillSlot *> can;
	for (SkillSlot &k : p.heroSetup.skills)
		if (k.skill && k.points < kMaxSkill && k.opens <= (h ? h->level : p.heroSetup.level)) can.push_back(&k);
	if (can.empty()) {
		p.res[kCrystal] += 500;
		return;
	}
	SkillSlot &k = *can[size_t(rng.range(0, int(can.size()) - 1))];
	k.points++;
	dress(me);
	emit(Ev::Quest, h, me, {}, qnLearned | k.skill << 8);
}

void World::reward(int me, Ent &house)
{
	Player &p = players[size_t(me)];
	const QuestDef &q = *questOf(me);
	const std::string leader = p.quest.leader;
	const int index = p.quest.index, x = house.cx, y = house.cy + build(house).h + 1;
	const EntId at = house.id;
	house.rest = now + secs(std::max(60, q.rest));
	p.quest.index = -1, p.quest.house = 0, p.quests++;
	if (q.kind == QuestKind::Bring && !p.cheats.freeCost) p.res[size_t(resOf(q.code[0]))] -= q.amount;
	for (size_t i = 0; i < kResCount; i++) p.res[i] += q.pay[i];
	const auto join = [&](Code c, int xp, const std::string &name) {
		Ent *u = spawnUnit(c, me, x, y);
		if (!u) return;
		season(*u, std::max(0, xp - u->xp));
		if (!name.empty()) titles.push_back(name), u->title = i16(titles.size());
		emit(Ev::Summon, u, me, c);
	};
	if (q.leader) join(q.leader, q.leaderXp, q.offer.find("~NAME~") != std::string::npos ? leader : "");
	for (int i = 0; q.troop && i < q.troops; i++) join(q.troop, q.troopXp, q.named ? loot().name(q.troopNames, rng) : "");
	if (q.tech == Code("PSPR")) learnSomething(me);
	else if (int t = rules->tech(q.tech); t >= 0) {
		p.techs[size_t(t)] = true;
		rebuildBonus(me);
	}
	if (q.item) {
		Ent *h = get(p.hero);
		if (take(me, q.item, true)) emit(Ev::Found, h, me, {}, q.item);
		else dropChest(x, y, { i16(q.item) });
	}
	if (Ent *h = get(p.hero)) gainXp(*h, 10);
	emit(Ev::Quest, get(at), me, {}, qnDone | (index + 1) << 8);
}

void World::feat(int me, QuestKind what, Code c, int victim)
{
	if (me < 0 || me >= kMaxPlayers) return;
	const QuestDef *q = questOf(me);
	if (!q || (what != QuestKind::Own && !hostile(me, victim))) return;
	bool ok = q->kind == what;
	if (what == QuestKind::Kill && q->kind == QuestKind::KillUnit) ok = q->code == c;
	else if (what == QuestKind::Raze && q->kind == QuestKind::RazeBuilding) ok = sameHouse(q->code, c);
	else if (what == QuestKind::Own) ok = ok && sameHouse(q->code, c);
	if (!ok) return;
	Quest &mine = players[size_t(me)].quest;
	if (++mine.count == q->amount) emit(Ev::Quest, get(mine.house), me, {}, qnReady | (mine.index + 1) << 8);
}

void World::tickQuests()
{
	for (int i = 0; i < kMaxPlayers; i++) {
		Quest &q = players[size_t(i)].quest;
		const QuestDef *d = questOf(i);
		Ent *b = d ? get(q.house) : nullptr;
		if (!d || (b && now < q.ends)) continue;
		if (b) b->rest = now + secs(d->rest);
		const int index = q.index;
		q.index = -1, q.house = 0;
		emit(Ev::Quest, b, i, {}, qnLost | (index + 1) << 8);
	}
}

// ---------------------------------------------------------------- lojas, baús e covis

void World::stockShop(Ent &shop)
{
	shop.goods.clear();
	for (int tries = 0; tries < 60 && shop.goods.size() < size_t(kMaxGoods); tries++) {
		const int id = tries < 2 ? loot().roll(rng, 3, 4) : loot().roll(rng, 1, 3);
		if (id && std::find(shop.goods.begin(), shop.goods.end(), i16(id)) == shop.goods.end()) shop.goods.push_back(i16(id));
	}
}

void World::scatter(const Scenario &map, bool scripted)
{
	for (int i : alive) {
		Ent &e = ents[size_t(i)];
		if (e.kind != Kind::Building) continue;
		if (build(e).shop) stockShop(e);
		if (build(e).lair && e.owner == kWild) e.rest = secs(90 + rng.range(0, 60));
	}
	const auto fill = [&](int cx, int cy) { dropChest(cx, cy, { treasure(1, 2, 1) }); };
	for (const MapObject &c : map.chests) fill(c.cx, c.cy);
	if (scripted || !options().chests || !map.chests.empty()) return;
	// Batalha avulsa: baús em lugares alcançáveis, longe dos castelos.
	const Player *any = nullptr;
	for (const Player &p : players)
		if (p.ctl != Ctl::Closed && !any) any = &p;
	if (!any) return;
	const size_t want = size_t(std::clamp(w * h / 2600, 3, 14));
	for (int tries = 0; tries < 400 && chests.size() < want; tries++) {
		const int x = rng.range(4, w - 5), y = rng.range(4, h - 5);
		bool ok = passable(0, x, y) && sameRegion(0, any->startX, any->startY, x, y);
		for (const Player &p : players) ok = ok && (p.ctl == Ctl::Closed || std::max(std::abs(p.startX - x), std::abs(p.startY - y)) > 18);
		for (const Chest &c : chests) ok = ok && std::max(std::abs(c.cx - x), std::abs(c.cy - y)) > 12;
		if (ok) fill(x, y);
	}
}

void World::thinkLair(Ent &e, bool raided)
{
	if (raided ? now < e.nextAttack : now < e.rest) return;
	e.nextAttack = now + secs(20);
	if (!raided) e.rest = now + secs(90) + rng.range(0, secs(20));
	int brood = 0;
	for (int i : alive) brood += ents[size_t(i)].home == e.id;
	const bool story = !script.triggers.empty();
	const int size = std::min((story ? 1 : 2) + std::min(2, now / secs(480)), kBrood - brood);
	const Den &den = denOf(build(e).code);
	// Saem atrás de quem estiver mais perto; sem ninguém por ali, ficam na porta.
	const Ent *prey = nullptr;
	int best = kLairReach;
	for (int i : alive)
		if (const Ent &t = ents[size_t(i)]; t.owner < kNeutral && !t.hidden)
			if (int d = distance(e, t); d < best) best = d, prey = &t;
	const EntId lair = e.id;
	const int x = e.cx, y = e.cy + build(e).h, px = prey ? prey->cx : 0, py = prey ? prey->cy + (prey->kind == Kind::Building ? build(*prey).h : 0) : 0;
	for (int i = 0; i < size; i++) {
		Ent *u = spawnUnit(den.pack[rng.range(0, 2)], kWild, x, y);
		if (!u) return;
		u->home = lair;
		u->level = i16(std::min(8, now / secs(300)));
		refresh(*u, true);
		if (prey) giveOrder(*u, { Act::AttackMove, 0, i16(px), i16(std::min(h - 2, py)), {}, 0 }, false);
	}
}

void World::lairFell(const Ent &e, int owner)
{
	const Den &den = denOf(build(e).code);
	Ent *u = spawnUnit(den.boss, kWild, e.cx, e.cy + 1);
	if (!u) return;
	u->level = i16(std::min(20, 10 + now / secs(300)));
	u->xp = levelXp(u->level);
	u->carry = treasure(1, 4, 2);
	if (std::string n = loot().name(1, rng); !n.empty()) titles.push_back(n), u->title = i16(titles.size());
	refresh(*u, true);
	if (const Ent *t = owner < kNeutral ? get(players[size_t(owner)].hero) : nullptr; t && !t->hidden) u->foe = t->id;
	emit(Ev::Summon, u, kWild, codeOf(*u));
}

int World::goodsOf(int player) const
{
	const auto &r = players[size_t(player)].res;
	return *std::min_element(r.begin(), r.end());
}

World::Crew World::crewOf(const Ent &t) const
{
	Crew c;
	int seats = 4;
	for (EntId g : t.guests) {
		const Ent *u = get(g);
		if (!u || !seats--) continue;
		const UnitDef &d = unit(*u);
		if (u->hero) c.combat += 6, c.speed += 2, c.damage += 20, c.range += 2;
		else if (d.missile || d.range > 0) {
			c.damage += d.advanced || d.mana ? 20 : 10;
			c.range++;
		} else if (d.damage > 0) c.combat += d.advanced ? 6 : 3, c.speed += d.advanced ? 2 : 1;
	}
	c.range = std::min(c.range, 3);
	return c;
}

void World::weather()
{
	if (!options().weather || now < script.weatherAt) return;
	const int lasts = secs(rng.range(60, 150)), roll = rng.range(1, 100);
	script.weatherAt = now + lasts;
	if (now < secs(5)) return; // começa com tempo bom
	if (roll <= 35) script.rain = now + lasts;
	else if (roll <= 65) script.night = now + lasts;
}
